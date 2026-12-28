// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Bench3.h"
using namespace db; using namespace spice; using namespace solid;
using P = juce::Point<float>; using R = juce::Rectangle<float>;

namespace dbui
{
static constexpr float U = 7.5f, kMm = 0.7f, kAir = 3.3f;      // pixels of the flat bench to a step; steps to a millimetre of a part; how high above the copper it is all soldered
static constexpr float kTall = 0.27f, kPitch = 1.0f;      // kTall: how much the eye takes in. kPitch: how steeply it looks down at first
static constexpr int kColumns = 8, kRows = 32, kPartLive = kLive / 2;
static constexpr V3 X { 1, 0, 0 }, Y { 0, 1, 0 }, Z { 0, 0, 1 };
static V3 of (P flat) { return { flat.x, 0, flat.y }; }                                         // a direction
V3 Bench3::at (P flat, float high) const { return { (flat.x - midX) / U, high, (flat.y - midY) / U }; }
P Bench3::flatOf (V3 p) const { return { p.x * U + midX, p.z * U + midY }; }
static V3 colour (juce::Colour c) { return ink (c.getARGB() & 0xffffff); }
static const V3 kCream = ink (0xf2e4c8), kWhite = ink (0xe6e8e2), kDarkInk = ink (0x2a120a);

Bench3::Bench3 (Rig& p, Bench& b) : proc (p), bench (b)
{
    gl.setOpenGLVersionRequired (juce::OpenGLContext::openGL3_2); gl.setRenderer (this); gl.setComponentPaintingEnabled (true); gl.setContinuousRepainting (false);
}
Bench3::~Bench3() { tick = nullptr; gl.detach(); }
void Bench3::visibilityChanged()
{
    if (isVisible()) { if (! gl.isAttached()) gl.attachTo (*this); first = true; warm = 0; waiting = last = 0; dirty = true; tick = std::make_unique<juce::VBlankAttachment> (this, [this] { frame(); }); } else { tick = nullptr; hand = Nothing; gl.detach(); }
}

// ------------------------------------------------------------------ the drawing thread
void Bench3::newOpenGLContextCreated() { gl.setSwapInterval (0); const bool ok = renderer.start(); { const std::lock_guard<std::mutex> l (wordsLock); problem = ok ? "" : renderer.trouble(); } haveDrawn = false; drawing = ok; }
void Bench3::openGLContextClosing() { drawing = false; renderer.stop(); }
void Bench3::renderOpenGL()
{
    bool isNew = false; { const std::lock_guard<std::mutex> l (handover); if (fresh) { std::swap (drawn, ready); fresh = false; isNew = haveDrawn = true; } } GLint port[4] {}; juce::gl::glGetIntegerv (juce::gl::GL_VIEWPORT, port); const int w = port[2], h = port[3]; const bool sized = std::exchange (drawnWide, w) == w && std::exchange (drawnHigh, h) == h; juce::OpenGLHelpers::clear (col::desk);
    if (haveDrawn && drawing.load()) { if (isNew || ! sized) renderer.draw (drawn, w, h); else renderer.again (w, h); if (*renderer.trouble() != 0) { const std::lock_guard<std::mutex> l (wordsLock); problem = renderer.trouble(); } if (onDrawn) onDrawn (w, h, renderer.copy (w, h)); }
}
juce::String Bench3::trouble() const { const std::lock_guard<std::mutex> l (wordsLock); return problem.isNotEmpty() ? problem : waiting > 4 && ! drawing.load() ? juce::String ("The graphics card doesn't answer") : juce::String(); }

// ------------------------------------------------------------------ the eye
void Bench3::view (Frame& f) const
{
    const V3 way { std::sin (now.yaw) * std::cos (now.pitch), std::sin (now.pitch), std::cos (now.yaw) * std::cos (now.pitch) }, up { -std::sin (now.yaw) * std::sin (now.pitch), std::cos (now.pitch), -std::cos (now.yaw) * std::sin (now.pitch) };
    f.middle = now.to; f.eye = now.to + way * now.away; f.view = M4::look (f.eye, f.middle, up); f.lens = M4::lens (kTall, (float) juce::jmax (1, getWidth()) / (float) juce::jmax (1, getHeight()), 1.f, now.away * 3 + 700);
}
P Bench3::onScreen (V3 p) const { Frame f; view (f); const auto q = (f.lens * f.view) (p); const float w = std::abs (q[3]) < 1e-6f ? 1e-6f : q[3]; return { (q[0] / w * 0.5f + 0.5f) * (float) getWidth(), (0.5f - q[1] / w * 0.5f) * (float) getHeight() }; }
std::pair<V3, V3> Bench3::ray (P px) const { Frame f; view (f); const float a = (px.x / (float) juce::jmax (1, getWidth()) * 2 - 1) / f.lens.at (0, 0), b = (1 - px.y / (float) juce::jmax (1, getHeight()) * 2) / f.lens.at (1, 1); const auto row = [&] (int i) { return V3 { f.view.at (i, 0), f.view.at (i, 1), f.view.at (i, 2) }; }; return { f.eye, unit (row (0) * a + row (1) * b - row (2)) }; }
P Bench3::onPlane (P px, float height) const { const auto [from, way] = ray (px); const float t = way.y < -1e-3f ? (height - from.y) / way.y : 1e4f; return flatOf (from + way * juce::jmin (t, 1e4f)); }
Bench3::Eye Bench3::home (float pitch) const      // so that the whole board fits
{
    Eye e; e.pitch = pitch; const float aspect = (float) juce::jmax (1, getWidth()) / (float) juce::jmax (1, getHeight()), s = std::sin (pitch), c = std::cos (pitch); float lo = 20, hi = 600;
    for (int i = 0; i < 40; ++i)
    {
        const float d = 0.5f * (lo + hi); float side = 0, top = -9, bottom = 9; for (float x : { -wide, wide }) for (float z : { -deep, deep }) for (float y : { 0.f, 5.f }) { const float depth = d - z * c - y * s; if (depth < 1) { side = 9; continue; } side = std::max (side, std::abs (x) / (depth * kTall * aspect)); const float v = (y * c - z * s) / (depth * kTall); top = std::max (top, v); bottom = std::min (bottom, v); }
        if (side < 0.985f && top - bottom < 1.97f) { hi = d; e.to = { 0, 0, -(top + bottom) * 0.5f * d * kTall / std::max (0.3f, s) }; } else lo = d;
    }
    e.away = hi; return e;
}
void Bench3::glance (const Eye& e) { goal = e; goal.pitch = juce::jlimit (0.10f, 1.5f, goal.pitch); goal.away = juce::jlimit (14.f, 2.2f * home (kPitch).away, goal.away); goal.to = { juce::jlimit (-wide, wide, goal.to.x), juce::jlimit (0.f, 8.f, goal.to.y), juce::jlimit (-deep, deep, goal.to.z) }; dirty = true; }
void Bench3::look (float yaw, float pitch, float closer) { auto e = home (pitch); e.yaw = yaw; e.away /= closer; glance (e); now = goal; first = false; used = true; dirty = true; }
void Bench3::settle() { warm = 1; now = goal; first = false; dirty = true; last = 0; }      // last: the next sync makes a picture at once

void Bench3::frame()
{
    if (! isShowing() || getWidth() < 10) return; const double t = juce::Time::getMillisecondCounterHiRes() * 0.001; const float dt = last > 0 ? (float) juce::jlimit (0.0, 0.1, t - last) : 0; last = t; if (! drawing.load()) waiting += dt; clock += dt;
    if (first) { first = false; now = home (1.48f); glance (home (kPitch)); }      // starts from straight above, where the flat one looks from
    const float k = 1 - std::exp (-dt * (hand == Nothing ? 6.f : 22.f)); const auto go = [&] (float& a, float b, float least) { if (std::abs (b - a) > least) { a += (b - a) * k; dirty = true; } }; go (now.yaw, goal.yaw, 1e-4f); go (now.pitch, goal.pitch, 1e-4f); go (now.away, goal.away, 1e-2f); go (now.to.x, goal.to.x, 1e-3f); go (now.to.y, goal.to.y, 1e-3f); go (now.to.z, goal.to.z, 1e-3f);
    if (warm < 1) { warm = juce::jmin (1.f, warm + dt / 2.5f); dirty = true; } if (! dirty) return; dirty = false; compose(); { const std::lock_guard<std::mutex> l (handover); std::swap (ready, next); fresh = true; } gl.triggerRepaint();
}
void Bench3::sync() { if (! isVisible()) return; dirty = true; repaint(); if (juce::Time::getMillisecondCounterHiRes() * 0.001 - last > 0.1) frame(); }      // where nobody says when the screen is drawn, this has to do

// ------------------------------------------------------------------ what stays where it is
static void wire (std::vector<Strand>& out, const std::vector<V3>& path, float radius, int sides, V3 col, float metal, float rough, int live)
{
    std::vector<Corner> c; tube (c, path, radius, sides); out.reserve (out.size() + c.size()); for (const auto& q : c) out.push_back ({ q.at, q.n, col.x, col.y, col.z, metal, rough, (float) live });
}
static const V3 kTin = ink (0xceccc6), kBrass = ink (0xd8a848);
static bool isChip (const Part& p) { return p.kind == 'U' || p.kind == 'O' || p.kind == 'N' || p.kind == 'H'; }
static bool standsLow (const Part& p) { return isChip (p) || p.n.size() == 4 || (p.kind == 'V' && p.n[1] == 0); }      // reaches down to the copper
static bool isCan (const std::string& m) { return m == "AC127" || m == "AC128" || m == "BC109C"; }

void Bench3::route (std::vector<Strand>& out) const      // brass rods: in the air where nothing is in the way, otherwise underneath
{
    struct Run { P a, b; int node; float level; }; std::vector<Run> laid; const float levels[] { kAir, 1.35f, 0.75f, 2.0f }; const auto crosses = [] (P a, P b, P c, P d) { const auto s = [] (P p, P q, P r) { return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x); }; return s (a, b, c) * s (a, b, d) < -1e-3f && s (c, d, a) * s (c, d, b) < -1e-3f; };
    const auto touches = [] (P a, P b, R r) { return r.intersects (R (a, b).expanded (0.5f)); };
    for (const auto& w : bench.wires)
    {
        const std::pair<P, P> legs[] { { w.a, w.elbow }, { w.elbow, w.b } }; float best = 1e9f, level = kAir; for (float l : levels)
        {
            float bad = l == kAir ? 0.f : 1.f + 0.1f * std::abs (l - 1.35f); for (const auto& [a, b] : legs) { if (a.getDistanceFrom (b) < 1) continue; for (const auto& r : laid) if (r.node != w.node && std::abs (r.level - l) < 0.55f && crosses (a, b, r.a, r.b)) bad += 4;
                for (const auto& it : bench.items) { const auto& p = bench.base.parts[(size_t) it.part]; const auto body = it.body.reduced (standsLow (p) ? 1.f : 4.f); if ((l == kAir || standsLow (p)) && touches (a, b, body)) bad += 6; if (l == kAir) for (const auto& pin : it.pins) if (pin.node != w.node && crosses (a, b, pin.at, { it.x * U, it.y * U })) bad += 3; } }
            if (bad < best) { best = bad; level = l; }
        }
        for (const auto& [a, b] : legs) laid.push_back ({ a, b, w.node, level }); const auto up = [this] (P p, float y) { return at (p, y); }; std::vector<V3> path { up (w.a, kAir) }; if (level != kAir) path.push_back (up (w.a, level)); if (w.elbow.getDistanceFrom (w.a) > 1 && w.elbow.getDistanceFrom (w.b) > 1) path.push_back (up (w.elbow, level)); if (level != kAir) path.push_back (up (w.b, level)); path.push_back (up (w.b, kAir)); wire (out, bent (path, 0.7f), 0.20f, 10, kBrass, 1, 0.26f, w.node < kPartLive ? w.node : -1);
    }
}
void Bench3::rebuild()
{
    if (const float x = 0.5f * (float) bench.getWidth(), y = 0.5f * (float) bench.getHeight(); x > 20 && y > 20 && (x != midX || y != midY)) { midX = x; midY = y; wide = (x - 7) / U; deep = (y - 7) / U; first = true; }      // another sheet of copper
    auto made = std::make_shared<std::vector<Strand>>(); auto& s = *made; route (s); boxes.clear();
    for (size_t i = 0; i < bench.items.size(); ++i)
    {
        const auto& it = bench.items[i]; const auto& p = bench.base.parts[(size_t) it.part]; const P mid (it.x * U, it.y * U); const V3 c = at (mid, kAir), x = of (Bench::turnedBy ({ 1, 0 }, it.turn)); const int light = kPartLive + it.part < kLive ? kPartLive + it.part : -1; const bool big = p.model == "2N3055";
        const auto grab = [&] (float w, float low, float high, float d) { boxes.push_back ({ (int) i, V3 { c.x - w, low, c.z - d }, V3 { c.x + w, high, c.z + d } }); }; const float bw = it.body.getWidth() / (2 * U), bd = it.body.getHeight() / (2 * U);
        const float low = kAir, tall = p.kind == 'T' ? (p.model[0] == '3' ? 19.f : p.model == "6SL7" || p.model == "6SN7" ? 16.f : 13.5f) * kMm : isChip (p) ? 0.2f : p.n.size() == 4 ? size::moduleTall * kMm - kAir : p.kind == 'Q' || p.kind == 'J' || p.kind == 'M' ? 3.6f : p.kind == 'D' && bw > 0 ? 1.0f : 1.4f;
        if (p.kind == 'T') grab (2.3f, low - 0.8f, low + tall, 2.3f); else if (it.knob >= 0) grab (size::potWide * kMm, low - 1.6f, low + 4.9f * kMm, size::potWide * kMm); else if (standsLow (p)) grab (std::max (1.7f, bw - 0.3f), 0, low + std::max (0.3f, tall), std::max (1.7f, bd - 0.3f)); else if (p.kind == 'Q' || p.kind == 'J' || p.kind == 'M') grab (1.9f, low, low + tall, 1.9f); else grab (bw * 0.85f, low - 1.0f, low + tall, bd * 0.85f);
        if (it.cut) continue;
        // legs. Where they leave the part, from left to right as they go
        std::vector<V3> exits (it.pins.size(), c); if ((p.kind == 'Q' || p.kind == 'J' || p.kind == 'M') && it.pins.size() >= 3)
        {
            const V3 row = across (Y, -x); std::vector<size_t> order (it.pins.size()); for (size_t k = 0; k < order.size(); ++k) order[k] = k; std::stable_sort (order.begin(), order.end(), [&] (size_t a, size_t b) { return dot (at (it.pins[a].at, 0) - c, row) < dot (at (it.pins[b].at, 0) - c, row); }); const float step = (big ? 1.8f : 1.27f) * kMm; for (size_t k = 0; k < order.size(); ++k) exits[order[k]] = c + row * (((float) k - 0.5f * (float) (order.size() - 1)) * step) + Y * 0.45f;
        }
        else if (it.knob >= 0) for (size_t k = 0; k < it.pins.size(); ++k) exits[k] = c + unit (at (it.pins[k].at, kAir) - c) * (2.9f * kMm);
        else if (p.kind == 'T') for (size_t k = 0; k < it.pins.size(); ++k) exits[k] = c + unit (at (it.pins[k].at, kAir) - c) * (1.6f);
        else if (p.kind == 'D') { const auto* m = bench.base.model (p.model); if (m != nullptr && m->get ("LED", 0) > 0 && it.pins.size() == 2) { exits[0] = c - x * 0.6f + Y * 0.3f; exits[1] = c + x * 0.6f + Y * 0.3f; } }
        else if (isChip (p))      // to the nearest leg that nobody has yet
        {
            std::array<bool, 8> gone {}; for (size_t k = 0; k < it.pins.size(); ++k) { float d = 1e9f; int best = 0; V3 tip; for (int q = 0; q < 8; ++q) { const V3 t = c + X * (((float) (q % 4) - 1.5f) * 2.4f * kMm) + Z * ((q < 4 ? -1.f : 1.f) * (size::chipWide / 2 + 1.05f) * kMm); if (const float e = length (t - at (it.pins[k].at, kAir)); ! gone[(size_t) q] && e < d) { d = e; best = q; tip = t; } } gone[(size_t) best] = true; exits[k] = tip; }
        }
        for (size_t k = 0; k < it.pins.size(); ++k)
        {
            const auto& q = it.pins[k]; const V3 tip = at (q.at, kAir); std::vector<V3> path { exits[k] }; if (q.node == 0 && (p.n.size() == 4 || (p.kind == 'V' && k > 0))) continue; if (exits[k].y > kAir + 0.2f && p.kind != 'D') path.push_back (exits[k] - Y * 0.35f); path.push_back (tip);
            if (q.node == 0) path.push_back (at (q.at, 0)); wire (s, bent (path, 0.8f), 0.17f, 8, kTin, 1, 0.30f, light);
            if (const double v = bench.railVolts[(size_t) q.node]; q.node != 0 && bench.rail[(size_t) q.node]) { const P out2 = q.at + q.dir * 12.f; wire (s, bent ({ tip, at (out2, kAir), at (out2, 0) }, 1.1f), 0.26f, 10, ink (v > 100 ? 0xff8a2a : v > 0 ? 0xd93025 : 0x2f62c9), 0, 0.40f, -1); }
        }
        if (p.kind == 'T') for (float a : { 0.5f, 2.6f, 4.7f }) { const V3 d { 1.9f * std::cos (a), 0, 1.9f * std::sin (a) }; wire (s, { { c.x + d.x, 0, c.z + d.z }, { c.x + d.x, kAir - 0.55f, c.z + d.z } }, 0.24f, 10, ink (0xb4b4b0), 1, 0.30f, -1); }      // it is too heavy to hang on its wires
    }
    strands = std::move (made); strandsId = ++ids; paintBoard();
}

// what is painted on the copper, where little light gets, and where the flux ran
void Bench3::paintBoard()
{
    const float z = 20 / U; const auto sheet = bench.getLocalBounds().toFloat().reduced (7); const int w = juce::roundToInt (sheet.getWidth() * z), h = juce::roundToInt (sheet.getHeight() * z); const auto start = [&] (juce::Graphics& g) { g.fillAll (juce::Colours::black); g.addTransform (juce::AffineTransform::translation (-sheet.getX(), -sheet.getY()).scaled (z)); g.setColour (juce::Colours::white); }; const juce::SoftwareImageType plain;
    juce::Image words (juce::Image::RGB, w, h, true, plain); { juce::Graphics g (words); start (g); g.setFont (font (11.5f, true)); const auto say = [&] (const juce::String& t, P c) { g.drawText (t, R (80, 14).withCentre (c), juce::Justification::centred, false); };
        for (const auto& it : bench.items) { const auto& p = bench.base.parts[(size_t) it.part]; const P c (it.x * U, it.y * U); const bool up = (it.turn & 1) != 0; if (it.knob >= 0) say (knobName (bench.live != nullptr ? bench.live->deck : bench.base, it.knob), c + P (it.name.x * (31 + juce::GlyphArrangement::getStringWidth (font (11.5f, true), knobName (bench.base, it.knob)) / 2), it.name.y > 0 ? 27.f : it.name.y < 0 ? -33.f : -6.f)); else if (p.kind == 'V' && p.n[1] == 0) say (Bench::jackName (p), { c.x + 4, c.y + 21 }); else if (p.n.size() < 4 && (p.kind == 'I' || p.kind == 'V' || p.kind == 'G' || p.kind == 'E')) { const juce::String t = p.sig == sCut ? "cutoff" : p.sig == sAmp ? "volume" : p.sig == sKey ? "key" : ""; if (t.isNotEmpty()) say (t, up ? P (c.x + 34, c.y + 2) : P (c.x, c.y + 23)); }
            if (! it.cut) for (const auto& q : it.pins) if (q.node != 0 && bench.rail[(size_t) q.node]) { const double v = bench.railVolts[(size_t) q.node]; const auto t = (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)); say (t, q.at + q.dir * (std::abs (q.dir.x) > 0.5f ? 33.f : 26.f)); } }
        g.setFont (font (9.6f, true)); for (const auto& [node, t] : { std::pair<int, const char*> { bench.base.senseA, "pitch A" }, { bench.base.senseB, "pitch B" }, { bench.base.senseCut, "cutoff" } }) if (node > 0 && ! bench.joints[(size_t) node].empty()) say (t, bench.joints[(size_t) node][0] - P (0, 26)); g.setFont (font (11.5f, true)); if (bench.base.outP > 0 && ! bench.joints[(size_t) bench.base.outP].empty()) say ("sound", bench.besideSound() + P (0, -2)); }
    // small, and softened: nobody sees the difference
    const int sw = w / 6, sh = h / 6; const auto soft = [&] (const std::function<void (juce::Graphics&)>& what, int radius, int times) { juce::Image i (juce::Image::SingleChannel, sw, sh, true, plain); { juce::Graphics g (i); g.addTransform (juce::AffineTransform::translation (-sheet.getX(), -sheet.getY()).scaled (z / 6)); what (g); } std::vector<float> a ((size_t) (sw * sh)), b (a.size()); { const juce::Image::BitmapData d (i, juce::Image::BitmapData::readOnly); for (int y = 0; y < sh; ++y) for (int x = 0; x < sw; ++x) a[(size_t) (y * sw + x)] = (float) *d.getPixelPointer (x, y); }
        for (int t = 0; t < times; ++t) for (int dir = 0; dir < 2; ++dir) { const int along = dir ? sh : sw, over = dir ? sw : sh, step = dir ? sw : 1, line = dir ? 1 : sw; for (int o = 0; o < over; ++o) { float sum = 0; const auto get = [&] (int k) { return k < 0 || k >= along ? 0.f : a[(size_t) (o * line + k * step)]; }; for (int k = -radius; k < radius; ++k) sum += get (k); for (int k = 0; k < along; ++k) { sum += get (k + radius); b[(size_t) (o * line + k * step)] = sum / (float) (2 * radius + 1); sum -= get (k - radius); } } a.swap (b); } return a; };
    const auto shade = soft ([&] (juce::Graphics& g) { for (const auto& it : bench.items) if (! it.cut) { const auto& p = bench.base.parts[(size_t) it.part]; const bool on = standsLow (p) || p.kind == 'T'; g.setColour (juce::Colours::white.withAlpha (on ? 1.f : 0.62f)); const float in = p.kind == 'V' && p.n[1] == 0 ? 8.f : 3.f; g.fillRoundedRectangle (it.body.reduced (in).expanded (on ? 2.f : 0.f), 5.f); } g.setColour (juce::Colours::white.withAlpha (0.30f)); for (const auto& r : bench.wires) { g.drawLine ({ r.a, r.elbow }, 3.f); g.drawLine ({ r.elbow, r.b }, 3.f); } }, 4, 3);
    const auto flux = soft ([&] (juce::Graphics& g) { juce::Random dice (7); g.setColour (juce::Colours::white); for (const auto& it : bench.items) if (! it.cut) for (const auto& q : it.pins) if (q.node == 0 && bench.base.parts[(size_t) it.part].n.size() != 4) { const float r = 8 + 6 * dice.nextFloat(); g.fillEllipse (R (2 * r, 1.7f * r).withCentre (q.at + P (dice.nextFloat() * 5 - 2, dice.nextFloat() * 5 - 1))); } }, 2, 2);
    auto pic = std::make_shared<Picture>(); pic->id = ++ids; pic->wide = w; pic->high = h; pic->channels = 4; pic->data.resize ((size_t) (w * h * 4)); const juce::Image::BitmapData d (words, juce::Image::BitmapData::readOnly); const auto get = [&] (const std::vector<float>& v, float x, float y) { x = juce::jlimit (0.f, (float) sw - 1.01f, x / 6 - 0.5f); y = juce::jlimit (0.f, (float) sh - 1.01f, y / 6 - 0.5f); const int i = (int) x, j = (int) y; const float a = x - (float) i, b = y - (float) j; const auto* q = &v[(size_t) (j * sw + i)]; return (q[0] * (1 - a) + q[1] * a) * (1 - b) + (q[sw] * (1 - a) + q[sw + 1] * a) * b; };
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { auto* o = &pic->data[(size_t) (y * w + x) * 4]; o[0] = d.getPixelColour (x, y).getRed(); o[1] = (std::uint8_t) get (shade, (float) x, (float) y); o[2] = (std::uint8_t) get (flux, (float) x, (float) y); o[3] = 255; }
    board = pic;
}
int Bench3::cell (const juce::String& t) { if (const auto it = cells.find (t); it != cells.end()) return it->second; if ((int) cells.size() >= kColumns * kRows) return 0; const int n = (int) cells.size(); cells[t] = n; cellsNew = true; return n; }
void Bench3::letter()
{
    if (! cellsNew) return; cellsNew = false; const int cw = 256, ch = 64; juce::Image i (juce::Image::SingleChannel, cw * kColumns, ch * kRows, true, juce::SoftwareImageType()); { juce::Graphics g (i); g.setColour (juce::Colours::white); g.setFont (font (50.f, true)); for (const auto& [t, n] : cells) { const auto r = R ((float) cw, (float) ch).translated ((float) (n % kColumns * cw), (float) (n / kColumns * ch)); const P c = r.getCentre(); if (t == ">") { juce::Path p; p.addTriangle (c.x - 22, c.y - 24, c.x - 22, c.y + 24, c.x + 26, c.y); g.strokePath (p, juce::PathStrokeType (5.f)); } else if (t == "->") { juce::Path p; p.addArrow ({ c.x - 28, c.y, c.x + 28, c.y }, 7.f, 28.f, 22.f); g.fillPath (p); } else g.drawFittedText (t, r.reduced (4, 2).toNearestInt(), juce::Justification::centred, 1, 0.5f); } }
    auto pic = std::make_shared<Picture>(); pic->id = ++ids; pic->wide = i.getWidth(); pic->high = i.getHeight(); pic->data.resize ((size_t) (pic->wide * pic->high)); const juce::Image::BitmapData d (i, juce::Image::BitmapData::readOnly); for (int y = 0; y < pic->high; ++y) std::memcpy (&pic->data[(size_t) (y * pic->wide)], d.getLinePointer (y), (size_t) pic->wide); labels = pic;
}

// ------------------------------------------------------------------ what lives
static void tint (Frame::Thing& t, Tint which, V3 col) { t.tint[(size_t) which] = col; t.chosen |= 1u << which; }
static V3 glassOf (const std::string& m) { return m.rfind ("ZENER", 0) == 0 ? ink (0x6d9cc4) : m == "1N34A" || m == "OA91" ? ink (0xd9dccf) : ink (0xe0702e); }
static bool isPlastic (const std::string& m) { return m == "1N5817" || m == "1N4001"; }
void Bench3::shine (Frame& f, Frame::Thing& t, const Part& p, V3 c, float on) const
{
    const V3 l = colour (ledLight (p.model)); tint (t, kSkin, colour (ledBody (p.model))); tint (t, kGlow, mix (l, { 1, 1, 1 }, 0.3f)); t.glow = 0.05f + 14 * on * on; if (on > 0.02f) { const V3 mid = c + Y * (2.2f * kMm); f.halos.push_back ({ mid, l * (1.5f * on), 2.2f + 3.2f * on }); f.lamps.push_back ({ mid + Y * 0.6f, l * (4.5f * on) }); }
}
void Bench3::dangle (Frame& f, int slot, V3 c, V3 x)
{
    if (bench.live == nullptr) return; const auto& d = bench.live->deck; for (const auto& p : d.parts) if (p.bend == slot + 1 && p.n.size() == 2)
    {
        const double v = bench.valueOf (p); const auto* m = d.model (p.model); const bool led = p.kind == 'D' && m != nullptr && m->get ("LED", 0) > 0; const float k = kMm * 1.15f; Frame::Thing t; t.at = c; t.x = x * k; t.z = Y * k; t.y = across (Y, x) * k;
        t.kind = p.kind == 'R' ? kResistor : p.kind == 'C' ? (v >= 0.9e-6 ? kElectrolytic : v < 0.9e-9 ? kDisc : kFilm) : p.kind == 'L' ? kCoil : led ? kLed : isPlastic (p.model) ? kPlasticDiode : kGlassDiode; if (p.kind == 'R') { const auto b = bands (v); for (int i = 0; i < 4; ++i) tint (t, (Tint) (kBand1 + i), b[(size_t) i]); }
        if (led) shine (f, t, p, c, bench.ledNow (p.name)); else if (t.kind == kGlassDiode) tint (t, kSkin, glassOf (p.model)); f.things.push_back (t); return;
    }
}
void Bench3::place (Frame& f, const Bench::Item& it)
{
    const auto& p0 = bench.base.parts[(size_t) it.part]; const int in = bench.inLive (it.part); const auto& d = in >= 0 ? bench.live->deck : bench.base; const auto& p = in >= 0 ? d.parts[(size_t) in] : p0; const float k = kMm, hot = bench.overPart == it.part && ! it.cut ? 1.f : 0.f;
    const V3 c = at ({ it.x * U, it.y * U }, kAir), x = of (Bench::turnedBy ({ 1, 0 }, it.turn)); const double v = bench.valueOf (p); const auto text = [&] { const double ten = std::pow (10.0, std::floor (std::log10 (std::max (1e-15, std::abs (v)))) - 1); return juce::String (write (std::round (v / ten) * ten)); };
    // a part's own x along x, its z up; its y is what is left
    const auto put = [&] (Kind kind, V3 where, V3 along, V3 up = Y) -> Frame::Thing& { Frame::Thing t; t.kind = kind; t.at = where; t.x = along * k; t.z = up * k; t.y = across (up, along) * k; t.hot = hot; t.clear = it.cut ? 0.22f : 1.f; f.things.push_back (t); return f.things.back(); };
    const auto print = [&] (const juce::String& t, V3 where, float high, V3 col) { if (t.isEmpty() || it.cut) return; f.prints.push_back ({ where, X * (4 * high), -Z * high, Y, col, cell (t), kSheet, 1 }); }; const bool upright = std::abs (x.z) > 0.5f; const V3 read = upright ? -Z : X;      // which way a label along the part is read
    switch (p.kind)
    {
        case 'R': if (it.knob >= 0)
        {
            put (kPot, c, X); const float a = kDial * (2 * bench.grip.at (it.knob) - 1); auto& t = put (kCap, c + Y * (size::potTall * k), X * std::cos (a) + Z * std::sin (a)); tint (t, kSkin, bench.live != nullptr && bench.live->deck.knob[(size_t) it.knob].ours ? ink (0xff5a3c) : ink (0xfff4dc)); break;
        }
        { auto& t = put (kResistor, c, x); const auto b = bands (v); for (int i = 0; i < 4; ++i) tint (t, (Tint) (kBand1 + i), b[(size_t) i]); break; }
        case 'C':
            if (v >= 0.9e-6) { put (kElectrolytic, c, x); if (! it.cut) { const float r = 1.46f * k; f.prints.push_back ({ c - x * (0.75f * k), read * (4 * r * kCurveAngle), across (Y, read) * r, Y * r, kWhite, cell (text()), kCurve, 1 }); } }
            else if (v < 0.9e-9) { put (kDisc, c, x); if (! it.cut) f.prints.push_back ({ c + (upright ? X : Z) * (0.76f * k), (upright ? -Z : X) * 3.6f, Y * 0.9f, upright ? X : Z, kDarkInk, cell (text()), kSheet, 1 }); }
            else { put (kFilm, c, upright ? x : X); const auto t = text(); const float top = size::filmTall * 0.65f * k + 0.015f; if (! it.cut) f.prints.push_back ({ c + Y * top, read * 4.6f, across (Y, read) * 1.15f, Y, kDarkInk, cell (t), kSheet, 1 }); } break;
        case 'L': put (kCoil, c, x); break;
        case 'D':
        {
            const auto* m = d.model (p.model); if (m != nullptr && m->get ("LED", 0) > 0) { auto& t = put (kLed, c + Y * 0.1f, x); shine (f, t, p, c, it.cut ? 0.f : bench.ledNow (p.name)); }
            else { const bool plastic = isPlastic (p.model); auto& t = put (plastic ? kPlasticDiode : kGlassDiode, c, x); if (! plastic) tint (t, kSkin, glassOf (p.model)); } break;
        }
        case 'Q': case 'J': case 'M':
        {
            const auto name = juce::String (p.model); const float base = 0.35f; if (p.model == "2N3055") { put (kPowerCan, c + Y * base, across (Y, x)); print ("3055", c + Y * (base + 2.87f * k), 0.85f, kDarkInk); break; } if (isCan (p.model)) { put (kCan, c + Y * base, x); print (name.substring (0, 6), c + Y * (base + size::canTall * k + 0.02f), 0.72f, kDarkInk); break; }
            put (kTransistor, c + Y * base, across (-x, Y)); const auto shown = name.replace ("2N", "").replace ("2S", "").substring (0, 6); print (shown, c + Y * (base + size::transistorTall * k + 0.02f) + x * 0.25f, 0.86f, kWhite); if (! it.cut) f.prints.push_back ({ c + Y * (base + 0.62f * size::transistorTall * k) - x * (1.36f * k), across (Y, -x) * 3.2f, Y * 0.8f, -x, kWhite, cell (shown), kSheet, 1 }); break;
        }
        case 'T':
        {
            const Kind kind = p.model[0] == '3' ? kBottle : p.model == "6SL7" || p.model == "6SN7" ? kOctal : kNoval; const float heat = it.cut ? 0.f : heater * warm * warm; auto& t = put (kind, c, kind == kBottle ? X : unit (X * 0.98f + Z * 0.17f)); const V3 fire = mix (ink (0xff2a04), ink (0xff8a30), juce::jmin (1.f, heat)); tint (t, kGlow, fire); t.glow = 6.5f * heat; const float r = (kind == kBottle ? 3.0f : 2.97f) * k, high = (kind == kNoval ? 7.6f : kind == kOctal ? 10.6f : 9.6f) * k; const float rr = kind == kBottle ? 3.75f * k : r;
            if (! it.cut) f.prints.push_back ({ c + Y * high, X * rr, Y * (rr * kWrapAngle / 4), Z * rr, ink (0xe8e6da), cell (juce::String (p.model)), kWrap, 0.85f }); if (heat > 0.02f) { const float mid = (kind == kNoval ? 5.f : kind == kOctal ? 8.f : 9.f) * k; f.lamps.push_back ({ c + Y * mid + Z * 0.4f, fire * (2.0f * heat) }); f.lamps.push_back ({ c - Y * 1.2f, fire * (1.4f * heat) }); f.halos.push_back ({ c + Y * mid, fire * (0.34f * heat), 3.8f }); f.halos.push_back ({ c + Y * (mid * 0.45f), fire * (0.20f * heat), 2.4f }); } break;
        }
        case 'S':
        {
            put (kSource, c, x); const V3 top = at ({ it.x * U, it.y * U }, size::sourceTall * k + 0.05f); print (juce::String (write (v)), top, 1.5f, ink (0x2d2410)); if (const float on = it.cut ? 0.f : bench.touchNow (p.name); on > 0.02f) { const V3 l = ink (0xffc050); f.halos.push_back ({ top, l * (1.2f * on), 2.4f + 1.6f * on }); f.lamps.push_back ({ top + Y * 0.8f, l * (3.f * on) }); } break;      // where the arm is, it glows
        }
        case 'H': if (const float on = it.cut ? 0.f : bench.ledNow (p.name); on > 0.02f) { const V3 l = colour (ledLight (p.model)), mid = at ({ it.x * U, it.y * U }, size::chipTall * k * 0.6f); f.halos.push_back ({ mid, l * (1.1f * on), 2.6f + 1.8f * on }); f.lamps.push_back ({ mid + Y * 0.8f, l * (3.f * on) }); }      // a little of it gets out
            [[fallthrough]];
        case 'U': case 'O': case 'N': put (kChip, at ({ it.x * U, it.y * U }, 0), X); print (juce::String (p.model), at ({ it.x * U, it.y * U }, size::chipTall * k + 0.02f), 1.35f, kWhite); break;
        case 'E': case 'G':
            if (p.n.size() == 4) { put (kModule, at ({ it.x * U, it.y * U }, 0), X); const V3 top = at ({ it.x * U, it.y * U }, size::moduleTall * k + 0.02f); const bool left = (it.turn & 3) == 2; const V3 ice = ink (0xd7e4ec); if (! it.cut) f.prints.push_back ({ top - Z * 0.75f, X * (left ? -6.4f : 6.4f), -Z * 1.6f, Y, ice, cell (">"), kSheet, 1 }); print (std::abs (v) < 1e-9 ? juce::String ("off") : p.kind == 'E' ? "x" + (v < 10 ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) : juce::String (write (std::round (v * 1e6) * 1e-6)) + "S", top + Z * 1.1f, 1.15f, ice); break; }
            [[fallthrough]];
        case 'I': case 'V':
            if (p.kind == 'V' && p0.n[1] == 0) { auto& t = put (kJack, at ({ it.x * U, it.y * U }, 0), X); tint (t, kSkin, colour (Bench::jackColour (p))); break; }
            put (kSource, c, x); if (! it.cut) f.prints.push_back ({ c + Y * (size::sourceTall * 0.5f * k - 0.05f), x * 7.6f, across (Y, x) * 1.9f, Y, ink (0x2d2410), cell ("->"), kSheet, 1 }); break;
        default: break;
    }
}
const Frame& Bench3::compose()
{
    auto& f = next; f.things.clear(); f.prints.clear(); f.halos.clear(); f.lamps.clear(); f.loose.clear(); f.live.fill ({ 0, 0, 0, 0 }); f.time = (float) std::fmod (clock, 1000.0); f.wide = wide; f.deep = deep; f.columns = kColumns; f.rows = kRows; view (f);
    if (seen != bench.made || strands == nullptr) { seen = bench.made; rebuild(); } auto* e = proc.engine(); const float power = e != nullptr ? juce::jlimit (0.f, 1.5f, e->seen.supply.load()) : 0.f; heater = juce::jlimit (0.f, 1.3f, power * power); if (cells.size() > 200) cells.clear(); const auto& bn = bench;
    if (! bn.items.empty() && bn.live != nullptr) for (const auto& it : bn.items) place (f, it); if (bn.overPart >= 0 && kPartLive + bn.overPart < kLive) f.live[(size_t) (kPartLive + bn.overPart)][3] = 0.8f;
    // every joint: a drop of solder that shows its voltage. Red above the copper, blue below, brighter when it moves more
    const auto ball = [&] (V3 where, Kind kind, float size, V3 up = Y) -> Frame::Thing& { Frame::Thing t; t.kind = kind; t.at = where; const V3 along = std::abs (up.x) > 0.9f ? Z : unit (X - up * dot (X, up)); t.x = along * size; t.z = up * size; t.y = across (up, along) * size; f.things.push_back (t); return f.things.back(); }; std::vector<std::pair<float, Frame::Lamp>> glows;
    for (size_t n = 1; n < bn.joints.size(); ++n)
    {
        const float s = bn.rail[n] ? 0.f : juce::jlimit (0.f, 1.f, std::log10 (1 + bn.swing[n] * 200) / 3.2f); const auto c = colour (bn.mean[n] >= 0 ? juce::Colour (0xffffa040).interpolatedWith (juce::Colour (0xffff3020), juce::jlimit (0.f, 1.f, bn.mean[n] / 12)) : juce::Colour (0xff60d0ff).interpolatedWith (juce::Colour (0xff3050ff), juce::jlimit (0.f, 1.f, -bn.mean[n] / 12))); const bool over = bn.overNode == (int) n || bn.fromNode == (int) n;
        if (n < (size_t) kPartLive) f.live[n] = { c.x * s * 0.16f, c.y * s * 0.16f, c.z * s * 0.16f, over ? 1.f : 0.f }; for (const auto& j : bn.joints[n]) { ball (at (j, kAir), kSolder, kMm).hot = over ? 1.2f : 0.f; if (s > 0.02f) { const V3 p = at (j, kAir); f.halos.push_back ({ p, c * (0.16f + 0.70f * s * s), 0.8f + 1.25f * s }); glows.push_back ({ s, { p - Y * 1.1f, c * (0.9f * s * s) } }); } }
    }
    std::sort (glows.begin(), glows.end(), [] (const auto& a, const auto& b) { return a.first > b.first; }); for (const auto& g : glows) if (f.lamps.size() < 22) f.lamps.push_back (g.second);
    for (const auto& it : bn.items) if (! it.cut) for (const auto& q : it.pins) { if (q.node == 0 && bn.base.parts[(size_t) it.part].n.size() != 4) ball (at (q.at, 0), kBlob, kMm); else if (q.node != 0 && bn.rail[(size_t) q.node]) ball (at (q.at + q.dir * 12.f, 0), kHole, kMm); }
    // what was soldered: a loop of coloured wire over everything
    const auto loop = [&] (V3 a, V3 b, V3 col, float rise, float radius, float strength) { std::vector<V3> path; const float high = rise + 0.13f * length (b - a); for (int i = 0; i <= 26; ++i) { const float t = (float) i / 26, u = 2 * t - 1; path.push_back (mix (a, b, t) + Y * (high * (1 - u * u * u * u))); } wire (f.loose, path, radius, 12, mix (V3 { 0.10f, 0.10f, 0.10f }, col, 0.35f + 0.65f * strength), 0, 0.36f, -1); return path[13]; };
    for (const auto& b : bn.bentWires()) { const auto end = [&] (P p, int node) { return node == 0 ? at (p, 0) : at (p, kAir); }; const V3 from = end (b.a, b.from), to = end (b.b, b.to); const V3 middle = loop (from, to, colour (col::bend[(size_t) b.slot]), 3.2f + 0.7f * (float) b.slot, 0.22f, proc.bend (b.slot)); const V3 way = V3 { to.x - from.x, 0, to.z - from.z }; dangle (f, b.slot, middle, length (way) > 0.1f ? unit (way) : X); if (b.from == 0) ball (at (b.a, 0), kBlob, kMm); if (b.to == 0) ball (at (b.b, 0), kBlob, kMm); }
    for (const auto& w : bn.tapWires()) loop (at (w.first, kAir), at (w.second, kAir), ink (0xe9ede6), 3, 0.24f, 0.9f); if (bn.wiring && bn.fromNode >= 0) { const P a = bn.nearest (bn.fromNode, bn.mouseAt); loop (at (a, kAir), at (bn.mouseAt, kAir), colour (col::amber), 2.4f, 0.28f, 1); }
    // the probe leans on its joint, and its lead leaves the table on the right
    if (const int n = bn.base.find (proc.probe); n > 0 && n < (int) bn.joints.size() && ! bn.joints[(size_t) n].empty()) { const V3 j = at (bn.joints[(size_t) n][0], kAir + 0.2f), way = unit ({ 0.52f, 0.74f, -0.42f }); ball (j, kProbe, kMm * 0.92f, way); const V3 end = j + way * (18.8f * kMm * 0.92f), far { wide + 26, 0, juce::jmin (-6.f, j.z - 10) }; std::vector<V3> path; for (int i = 0; i <= 40; ++i) { const float t = (float) i / 40, a = 1 - t; const V3 p1 = end + way * 12, p2 { juce::jmin (wide - 3, end.x + 22), 7, far.z + 3 }; V3 p = end * (a * a * a) + p1 * (3 * a * a * t) + p2 * (3 * a * t * t) + far * (t * t * t); p.y = std::max (p.y, p.x > wide ? -0.75f : 0.35f); path.push_back (p); } wire (f.loose, path, 0.25f, 12, ink (0x26292a), 0, 0.5f, -1); }
    if (bn.holding && e != nullptr) { const float press = e->finger.load(); const V3 j = at (bn.nearest (bn.fromNode, bn.mouseAt), kAir + 0.45f - 0.3f * press); ball (j, kFinger, kMm * 1.1f, unit ({ 0.25f, 0.80f, 0.55f })); }
    letter(); f.strands = strands; f.strandsId = strandsId; f.board = board; f.labels = labels; return f;
}
void Bench3::paint (juce::Graphics& g)
{
    if (const auto t = trouble(); t.isNotEmpty() || ! drawing.load()) { g.fillAll (col::desk); if (t.isNotEmpty()) { g.setColour (col::light); g.setFont (font (15.f)); g.drawFittedText ("The bench can't be shown with depth on this computer. " + t + ".\nThe flat one does everything this one does.", getLocalBounds().reduced (80, 40), juce::Justification::centred, 6); } return; }
    const auto tag = [&] (const juce::String& t, P c, juce::Colour edge, juce::Colour ink2, float size) { const auto f = font (size, true); const auto r = R (juce::GlyphArrangement::getStringWidth (f, t) + 12, size + 5).withCentre (c); g.setColour (juce::Colour (0xe01d2527)); g.fillRoundedRectangle (r, 6.f); g.setColour (edge); g.drawRoundedRectangle (r, 6.f, 1.4f); g.setColour (ink2); g.setFont (f); g.drawText (t, r, juce::Justification::centred, false); };
    for (const auto& b : bench.bentWires()) { const V3 a = at (b.a, b.from == 0 ? 0 : kAir), c = at (b.b, b.to == 0 ? 0 : kAir); tag (b.tag, onScreen (mix (a, c, 0.5f) + Y * (5.4f + 0.7f * (float) b.slot + 0.13f * length (c - a))) - P (0, 14), col::bend[(size_t) b.slot], juce::Colours::white, 11.f); }
    if (const auto t = bench.handWords(); t.isNotEmpty()) for (const auto& it : bench.items) if (it.part == bench.turning) tag (t, onScreen (at ({ it.x * U, it.y * U }, kAir + 3)) - P (0, 14), juce::Colours::transparentBlack, col::amber, 13.f);
    if (! used) { g.setColour (col::light.withAlpha (0.75f)); g.setFont (font (12.5f)); g.drawText ("Drag the copper to turn it, right-drag to move it, wheel to go closer, double-click to go back", getLocalBounds().reduced (12, 8), juce::Justification::bottomLeft, false); g.drawText ("Nothing is etched here: the whole sheet is ground, and the circuit hangs in the air above it", getLocalBounds().reduced (12, 25), juce::Justification::bottomLeft, false); }
}
juce::String Bench3::hint() const { return hand == Turning || hand == Sliding ? juce::String() : bench.hint(); }

// ------------------------------------------------------------------ hands
P Bench3::partAt (const juce::String& name) const { const int i = bench.base.part (name.toStdString()); const auto* it = i >= 0 ? bench.itemOf (i) : nullptr; return it != nullptr ? onScreen (at ({ it->x * U, it->y * U }, it->knob >= 0 ? kAir + 2 : kAir)) : P(); }
P Bench3::jointAt (const juce::String& node) const { const P p = bench.jointAt (node); return p == P() ? p : onScreen (at (p, kAir)); }
Bench3::Hit Bench3::under (P px) const
{
    Hit h; const auto [from, way] = ray (px); float close = 1e9f; for (const auto& b : boxes)
    {
        float lo = 0, hi = 1e9f; for (int i = 0; i < 3; ++i) { const float o = i == 0 ? from.x : i == 1 ? from.y : from.z, d = i == 0 ? way.x : i == 1 ? way.y : way.z, a = i == 0 ? b.low.x : i == 1 ? b.low.y : b.low.z, c = i == 0 ? b.high.x : i == 1 ? b.high.y : b.high.z; const float inv = 1 / (std::abs (d) < 1e-7f ? 1e-7f : d); float t0 = (a - o) * inv, t1 = (c - o) * inv; if (t0 > t1) std::swap (t0, t1); lo = std::max (lo, t0); hi = std::min (hi, t1); }
        if (lo <= hi && lo < close) { close = lo; const auto& it = bench.items[(size_t) b.item]; h.part = it.part; h.flat = { it.x * U, it.y * U }; }
    }
    const float unitPx = (float) getHeight() / (2 * kTall * now.away); float reach = juce::jlimit (8.f, 26.f, unitPx * 0.95f); for (size_t n = 1; n < bench.joints.size(); ++n) if (! bench.rail[n]) for (const auto& j : bench.joints[n]) { const V3 p = at (j, kAir); if (const float d = onScreen (p).getDistanceFrom (px); d < reach && length (p - from) < close + 1.5f) { reach = d; h.node = (int) n; h.flat = j; } } if (h.node > 0) h.part = -1; return h;
}
void Bench3::pass (const juce::MouseEvent& e, P flat, void (Bench::*what) (const juce::MouseEvent&)) { (bench.*what) (e.withNewPosition (flat)); setMouseCursor (bench.getMouseCursor()); dirty = true; }
void Bench3::mouseMove (const juce::MouseEvent& e) { const auto h = under (e.position); if (h.node > 0 || h.part >= 0) { overIt = true; pass (e, h.flat, &Bench::mouseMove); } else if (overIt) mouseExit (e); }
void Bench3::mouseExit (const juce::MouseEvent& e) { overIt = false; bench.mouseExit (e); setMouseCursor (juce::MouseCursor::NormalCursor); dirty = true; }
void Bench3::mouseDown (const juce::MouseEvent& e)
{
    const auto h = under (e.position); downAt = e.position; downFlat = h.flat; downEye = goal; if (h.node > 0 || h.part >= 0) { hand = Working; pass (e, h.flat, &Bench::mouseDown); return; } hand = e.mods.isPopupMenu() || e.mods.isMiddleButtonDown() || e.mods.isShiftDown() ? Sliding : Turning; setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}
void Bench3::mouseDrag (const juce::MouseEvent& e)
{
    if (hand == Working) { pass (e, bench.fromNode > 0 ? onPlane (e.position, kAir) : downFlat + (e.position - downAt), &Bench::mouseDrag); return; } if (hand == Nothing) return; used = true; const P d = e.position - downAt; auto v = downEye; if (hand == Turning) { v.yaw -= d.x * 0.0065f; v.pitch += d.y * 0.0060f; }
    else { const float k = 2 * kTall * v.away / (float) juce::jmax (1, getHeight()), s = std::sin (v.yaw), c = std::cos (v.yaw), over = d.y * k / juce::jmax (0.35f, std::sin (v.pitch)); v.to = { v.to.x - d.x * k * c - over * s, v.to.y, v.to.z + d.x * k * s - over * c }; } glance (v);
}
void Bench3::mouseUp (const juce::MouseEvent& e) { if (hand == Working) pass (e, bench.fromNode > 0 ? onPlane (e.position, kAir) : downFlat + (e.position - downAt), &Bench::mouseUp); hand = Nothing; mouseMove (e); if (! overIt) setMouseCursor (juce::MouseCursor::NormalCursor); }
void Bench3::mouseDoubleClick (const juce::MouseEvent& e) { const auto h = under (e.position); if (h.node > 0 || h.part >= 0) pass (e, h.flat, &Bench::mouseDoubleClick); else glance (home (kPitch)); }
void Bench3::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) { mouseMagnify (e, std::exp ((w.isReversed ? -1.f : 1.f) * w.deltaY * 0.9f)); }
void Bench3::mouseMagnify (const juce::MouseEvent& e, float much)      // towards what is under the mouse
{
    if (! (much > 0)) return; used = true; const auto before = goal; auto v = goal; v.away /= juce::jlimit (0.5f, 2.f, much); glance (v); const float k = goal.away / before.away; const V3 p = at (onPlane (e.position, 0), 0); if (std::abs (p.x) < 2 * wide && std::abs (p.z) < 2 * deep) { v = goal; v.to = p + (before.to - p) * k; v.to.y = 0; glance (v); }
}
} // namespace dbui
