// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginEditor.h"
#include "../../../drawing/Schema.h"
#include "Copper.h"
#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "test"
#endif
using namespace kb; using namespace dbui;

static const juce::Colour kFours[] { juce::Colour (0xffd8442e), juce::Colour (0xffe8892c), juce::Colour (0xffe8c63c), juce::Colour (0xffece8da) };      // the colours of the sixteen keys, four and four
static const char* const kHow[kDrums] {
    "A few resistors and capacitors round one amplifier: struck, they ring like a bell at 50 Hz. A transistor lifts the pitch for the first few milliseconds, and that is the thump.",
    "Two bells, one higher than the other, and hiss through a gate of its own. The hiss is the wires under the drum.",
    "A bell whose pitch falls as it dies, and a little dark hiss behind it, the skin.",
    "A bell whose pitch falls as it dies, and a little dark hiss behind it, the skin.",
    "A bell whose pitch falls as it dies, and a little dark hiss behind it, the skin.",
    "Two bells so high and so short that they are a click, bent by a transistor on the way out.",
    "Hiss through a gate that opens three times in a row, and once more slowly: many hands, and the room they are in.",
    "Six square waves that agree about nothing, a filter that leaves only the top of them, and a gate that shuts fast.",
    "The same six square waves, and a gate that takes its time. The closed hat slams it shut.",
    "The six square waves split in bands, each with a gate and an ending of its own. The largest circuit of them all.",
    "Two of the six square waves, 540 and 800 Hz, through a gate each and one filter. No scale has those two notes.",
    "The bell of a tom without the hiss, tuned higher. On the original one switch turns a tom into a conga.",
    "The bell of a tom without the hiss, tuned higher. On the original one switch turns a tom into a conga.",
    "The bell of a tom without the hiss, tuned higher. On the original one switch turns a tom into a conga.",
    "One bell at 2500 Hz, and nothing else. The smallest idea in the box, and it cuts through everything.",
    "Hiss with all the body taken out, through a gate that swells and then stops dead." };

namespace kbui
{
// ------------------------------------------------------------------ the steps
juce::Rectangle<float> Grid::cell (int d, int s) const { const float w = ((float) getWidth() - kSteps0) / (float) std::max (1, length() > 16 ? 32 : 16); return { kSteps0 + w * (float) s, kRow * (float) d, w, kRow }; }
juce::Rectangle<float> Grid::pad (int d) const { return { 0, kRow * (float) d, kPad, kRow }; }
juce::Rectangle<float> Grid::mute (int d) const { return { kPad + 3, kRow * (float) d, 22, kRow }; }
Grid::Spot Grid::under (juce::Point<float> p) const
{
    Spot s; if (! getLocalBounds().toFloat().contains (p)) return s; s.drum = juce::jlimit (0, (int) kDrums - 1, (int) (p.y / kRow)); if (p.x < kPad + 2) return s; if (p.x < kSteps0) { s.mute = true; return s; } const int i = (int) ((p.x - kSteps0) / cell (0, 0).getWidth()); if (i < length()) s.step = i; else s.drum = -1; return s;
}
void Grid::sync()
{
    auto* e = proc.engine(); const auto& all = proc.patterns(); const int p = proc.pattern(), n = length(); std::vector<std::uint32_t> now; now.reserve (kDrums * kSteps + 40); now.push_back ((std::uint32_t) (n | p << 8 | proc.board() << 16));
    for (int d = 0; d < kDrums; ++d) { std::uint32_t w = 0; for (const auto& x : proc.across()) w |= x.a == d || x.b == d; now.push_back ((std::uint32_t) (proc.raw (at (d, Mute)) > 0.5f) | (std::uint32_t) proc.touched (d) << 1 | w << 2); for (int s = 0; s < n; ++s) now.push_back (all.steps[(size_t) p][(size_t) d][(size_t) s].load (std::memory_order_relaxed)); }
    if (now != seen) { seen = std::move (now); repaint(); } if (e == nullptr) return;
    for (int d = 0; d < kDrums; ++d) { const int g = juce::jlimit (0, 20, juce::roundToInt (e->seen.glow[d].load() * 40)); if (g != lit[(size_t) d]) { lit[(size_t) d] = g; repaint (pad (d).toNearestInt()); } }
    if (const int s = e->seen.step.load(); s != playing) { for (int q : { s, playing }) if (q >= 0) repaint (cell (0, q).withHeight ((float) getHeight()).toNearestInt()); playing = s; }
}
void Grid::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff1a2123)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.f); const auto& all = proc.patterns(); const int p = proc.pattern(), n = length(), here = proc.board(); const auto clip = g.getClipBounds().toFloat();
    for (int d = 0; d < kDrums; ++d)
    {
        const bool off = proc.raw (at (d, Mute)) > 0.5f; const float light = (float) lit[(size_t) d] / 20.f;
        if (const auto b = pad (d).reduced (1.f); b.intersects (clip))
        {
            const auto base = d == here ? col::amber : col::panel; g.setColour (off ? base.withMultipliedBrightness (0.62f) : base.brighter (light * 0.25f)); g.fillRoundedRectangle (b, 3.f); if (over.drum == d && over.step < 0 && ! over.mute) { g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRoundedRectangle (b, 3.f); }
            g.setColour (col::text); g.setFont (font (13.f, d == here)); g.drawText (drum (d).name, b.withTrimmedLeft (7).withTrimmedRight (16), juce::Justification::centredLeft); const auto led = juce::Rectangle<float> (8, 8).withCentre ({ b.getRight() - 9, b.getCentreY() }); g.setColour (juce::Colour (0xff4a2620).interpolatedWith (juce::Colour (0xffff5a3c), light)); g.fillEllipse (led); g.setColour (juce::Colours::black.withAlpha (0.4f)); g.drawEllipse (led, 0.8f);
            bool wired = false; for (const auto& w : proc.across()) wired = wired || w.a == d || w.b == d; if (proc.touched (d) || wired) { g.setColour (wired ? col::bend[2] : juce::Colour (0xffb9c4c4)); g.fillEllipse (juce::Rectangle<float> (6, 6).withCentre ({ b.getRight() - 19, b.getCentreY() })); g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawEllipse (juce::Rectangle<float> (6, 6).withCentre ({ b.getRight() - 19, b.getCentreY() }), 0.8f); }      // a drop of solder: something was done to it
        }
        if (const auto b = mute (d).reduced (1.5f, 2.f); b.intersects (clip)) { g.setColour (off ? col::red : juce::Colour (0xff3a4649)); g.fillRoundedRectangle (b, 3.f); g.setColour (off ? juce::Colours::white : col::dim); g.setFont (font (11.f, true)); g.drawText ("M", b, juce::Justification::centred); }
        for (int s = 0; s < (n > 16 ? kSteps : 16); ++s)
        {
            const auto c = cell (d, s); if (! c.intersects (clip)) continue; const auto b = c.reduced (1.2f, 1.8f); const auto x = all.get (p, d, s); auto shade = kFours[(s / 4) & 3]; if (s >= n) { g.setColour (juce::Colours::white.withAlpha (0.03f)); g.fillRoundedRectangle (b, 2.5f); continue; }
            g.setColour (shade.withMultipliedSaturation (0.75f).withMultipliedBrightness (s % 4 == 0 ? 0.34f : 0.27f)); g.fillRoundedRectangle (b, 2.5f); if (off) shade = shade.withMultipliedSaturation (0.35f).withMultipliedBrightness (0.6f);
            if (x.hit > 0)
            {
                const float w = b.getWidth() * (float) x.chance / 4; if (x.chance < 4) { g.setColour (shade.withAlpha (0.35f)); g.fillRoundedRectangle (x.hit == 1 ? b.withTrimmedTop (b.getHeight() * 0.5f) : b, 2.5f); } g.setColour (shade); const auto f = b.withWidth (w); g.fillRoundedRectangle (x.hit == 1 ? f.withTrimmedTop (b.getHeight() * 0.5f) : f, 2.5f);
                if (x.hit == 3) { g.setColour (juce::Colours::white); g.fillRoundedRectangle (b.withHeight (4.f), 2.f); } g.setColour (juce::Colour (0xff1a2123)); for (int r = 1; r < x.rolls; ++r) g.fillRect (b.getX() + b.getWidth() * (float) r / (float) x.rolls - 1, b.getY(), 2.f, b.getHeight());
                if (x.tune != 0) { g.setFont (font (n > 16 ? 10.f : 12.f, true)); const auto t = (x.tune > 0 ? "+" : "") + juce::String (x.tune); g.setColour (shade.withAlpha (0.85f)); g.setColour (juce::Colour (0xff161c1e)); g.drawText (t, x.hit == 3 ? b.withTrimmedTop (3) : b, juce::Justification::centred, false); }
            }
            if (s == playing) { g.setColour (juce::Colours::white.withAlpha (x.hit > 0 && ! off ? 0.5f : 0.16f)); g.fillRoundedRectangle (b, 2.5f); } if (over.drum == d && over.step == s) { g.setColour (juce::Colours::white.withAlpha (0.55f)); g.drawRoundedRectangle (b, 2.5f, 1.f); }
        }
    }
}
void Grid::tell (const Spot& s)
{
    if (s.drum < 0) { words.clear(); return; } const juce::String name (drum (s.drum).name); if (s.mute) { words = proc.raw (at (s.drum, Mute)) > 0.5f ? name + " is silent. Click to hear it again, Shift-click for this one alone" : name + ": click to silence it, Shift-click for this one alone"; return; }
    if (s.step < 0) { words = name + ". Click to hear it and to see its circuit below, right-click for its steps"; return; } const auto x = proc.patterns().get (proc.pattern(), s.drum, s.step); words = name + ", step " + juce::String (s.step + 1); if (x.hit == 0) { words << ". Click to put a hit here, with Shift an accented one, with Alt a soft one"; return; }
    words << (x.hit == 1 ? ", soft" : x.hit == 3 ? ", accented" : ""); if (x.tune != 0) words << ", " << (x.tune > 0 ? "+" : "") << x.tune << (std::abs (x.tune) == 1 ? " semitone" : " semitones"); if (x.rolls > 1) words << ", " << x.rolls << " hits in one"; if (x.chance < 4) words << ", " << x.chance * 25 << "% of the times"; words << ". The mouse wheel tunes it, right-click for more";
}
void Grid::mouseMove (const juce::MouseEvent& e) { const auto s = under (e.position); tell (s); if (s == over) return; over = s; repaint(); }
void Grid::mouseExit (const juce::MouseEvent&) { over = {}; words.clear(); repaint(); }
void Grid::strengthen (int d, int s, int hit) { auto& all = proc.patterns(); auto x = all.get (proc.pattern(), d, s); if (hit == 0) x = {}; else x.hit = hit; all.set (proc.pattern(), d, s, x); }
void Grid::change (const std::function<void()>& what) { proc.pushUndo(); what(); proc.changed(); sync(); }
void Grid::mouseDown (const juce::MouseEvent& e)
{
    painting = -1; const auto s = under (e.position); if (s.drum < 0) return;
    if (s.mute)
    {
        std::vector<std::pair<int, float>> v; if (! e.mods.isShiftDown()) v.push_back ({ at (s.drum, Mute), proc.raw (at (s.drum, Mute)) > 0.5f ? 0.f : 1.f });
        else { bool alone = proc.raw (at (s.drum, Mute)) < 0.5f; for (int d = 0; d < kDrums; ++d) if (d != s.drum) alone = alone && proc.raw (at (d, Mute)) > 0.5f; for (int d = 0; d < kDrums; ++d) v.push_back ({ at (d, Mute), alone || d == s.drum ? 0.f : 1.f }); } proc.put (v); tell (s); return;
    }
    if (s.step < 0) { if (e.mods.isPopupMenu()) { padMenu (s.drum); return; } if (proc.board() != s.drum) { proc.choose (s.drum); if (onChoose != nullptr) onChoose(); } proc.tap (s.drum); sync(); return; } if (e.mods.isPopupMenu()) { stepMenu (s); return; }
    const auto x = proc.patterns().get (proc.pattern(), s.drum, s.step); painting = x.hit == 0 ? (e.mods.isShiftDown() ? 3 : e.mods.isAltDown() ? 1 : 2) : e.mods.isShiftDown() ? (x.hit == 3 ? 2 : 3) : e.mods.isAltDown() ? (x.hit == 1 ? 2 : 1) : 0; row = s.drum; last = s.step; change ([&] { strengthen (row, last, painting); }); tell (s);
    if (painting > 0 && playing < 0) proc.tap (s.drum);      // while it stands still, you hear what you put down
}
void Grid::mouseDrag (const juce::MouseEvent& e)
{
    if (painting < 0) return; const int s = juce::jlimit (0, length() - 1, (int) std::floor ((e.position.x - kSteps0) / cell (0, 0).getWidth())); if (s == last) return; for (int i = std::min (s, last); i <= std::max (s, last); ++i) if (i != last) strengthen (row, i, painting); last = s; sync();
}
void Grid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const auto s = under (e.position); if (s.step < 0) return; auto& all = proc.patterns(); auto x = all.get (proc.pattern(), s.drum, s.step); if (x.hit == 0) return; wheelLeft += w.deltaY * (w.isReversed ? -1.f : 1.f) * (w.isSmooth ? 8.f : 5.f); int by = 0; if (! w.isSmooth) { by = w.deltaY > 0 ? 1 : -1; wheelLeft = 0; } else if (std::abs (wheelLeft) >= 1) { by = wheelLeft > 0 ? 1 : -1; wheelLeft = 0; } if (by == 0) return;
    const auto now = juce::Time::getMillisecondCounter(); if (now - wheeled > 900 || ! (s == wheelAt)) proc.pushUndo(); wheeled = now; wheelAt = s; x.tune = juce::jlimit (-24, 24, x.tune + by); all.set (proc.pattern(), s.drum, s.step, x); proc.changed(); sync(); tell (s);
}
void Grid::stepMenu (const Spot& s)
{
    const int p = proc.pattern(); const auto x = proc.patterns().get (p, s.drum, s.step); juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addSectionHeader (juce::String (drum (s.drum).name) + ", step " + juce::String (s.step + 1));
    const auto to = [safe = juce::Component::SafePointer<Grid> (this), s, p] (Step y) { return [safe, s, p, y] { if (safe != nullptr) safe->change ([&] { safe->proc.patterns().set (p, s.drum, s.step, y); }); }; }; const auto with = [&] (auto f) { auto y = x; if (y.hit == 0) y.hit = 2; f (y); return y; };
    const char* const how[] { "Soft", "As it is", "Accented" }; for (int h = 1; h <= 3; ++h) m.addItem (how[h - 1], true, x.hit == h, to (with ([&] (Step& y) { y.hit = h; })));
    juce::PopupMenu t, r, c; for (auto* q : { &t, &r, &c }) q->setLookAndFeel (&getLookAndFeel()); for (int k = 24; k >= -24; --k) if (std::abs (k) <= 12 || k % 12 == 0 || k % 12 == 7 || k % 12 == -5) t.addItem (k == 0 ? juce::String ("As it is") : (k > 0 ? "+" : "") + juce::String (k), true, x.tune == k, to (with ([&] (Step& y) { y.tune = k; })));
    const char* const many[] { "One", "Two", "Three", "Four" }; for (int k = 1; k <= 4; ++k) r.addItem (many[k - 1], true, x.rolls == k, to (with ([&] (Step& y) { y.rolls = k; }))); for (int k = 4; k >= 1; --k) c.addItem (k == 4 ? juce::String ("Every time") : juce::String (k * 25) + "% of the times", true, x.chance == k, to (with ([&] (Step& y) { y.chance = k; })));
    m.addSeparator(); m.addSubMenu ("Tuned, in semitones", t); m.addSubMenu ("Hits in this step", r); m.addSubMenu ("How often", c); m.addSeparator(); m.addItem ("Take it out", x.hit > 0, false, to (Step {})); m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}
void Grid::padMenu (int d)
{
    const int p = proc.pattern(), n = length(); juce::PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addSectionHeader (drum (d).name); const juce::Component::SafePointer<Grid> safe (this); const auto put = [&] (const juce::String& words2, std::function<void (std::array<Step, kSteps>&)> f)
    {
        m.addItem (words2, [safe, d, p, f] { if (safe != nullptr) safe->change ([&] { auto& all = safe->proc.patterns(); std::array<Step, kSteps> r; for (int s = 0; s < kSteps; ++s) r[(size_t) s] = all.get (p, d, s); f (r); for (int s = 0; s < kSteps; ++s) all.set (p, d, s, r[(size_t) s]); }); });
    };
    m.addItem ("Its circuit on the bench", [safe, d] { if (safe != nullptr) safe->proc.choose (d); }); m.addItem ("Everything about it as it came", proc.touched (d), false, [safe, d] { if (safe != nullptr) { safe->proc.choose (d); safe->proc.asDrawn(); } }); m.addSeparator();
    for (const auto& [name, every, first] : std::initializer_list<std::tuple<const char*, int, int>> { { "A hit on every beat", 4, 0 }, { "A hit between the beats", 4, 2 }, { "A hit on every other step", 2, 0 }, { "A hit on every step", 1, 0 } }) put (name, [every, first, n] (auto& r) { for (int s = 0; s < n; ++s) if (s % every == first) { if (r[(size_t) s].hit == 0) r[(size_t) s].hit = 2; } else r[(size_t) s] = {}; });
    m.addSeparator(); put ("All of it one step earlier", [n] (auto& r) { std::rotate (r.begin(), r.begin() + 1, r.begin() + n); }); put ("All of it one step later", [n] (auto& r) { std::rotate (r.begin(), r.begin() + n - 1, r.begin() + n); }); m.addSeparator();
    m.addItem ("Copy its steps", [safe, d, p] { if (safe != nullptr) for (int s = 0; s < kSteps; ++s) safe->copied[(size_t) s] = safe->proc.patterns().get (p, d, s); }); put ("Paste the steps you copied", [safe] (auto& r) { if (safe != nullptr) r = safe->copied; }); put ("No hits at all", [] (auto& r) { r.fill ({}); }); m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

// ------------------------------------------------------------------ the pattern as a file
juce::File DragOut::write() const
{
    const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Kickback").getChildFile ("Kickback " + juce::String::charToString ((juce::juce_wchar) ('A' + proc.pattern())) + ".mid"); f.getParentDirectory().createDirectory(); f.deleteFile(); if (auto o = f.createOutputStream()) { proc.midi (proc.pattern()).writeTo (*o); return f; } return {};
}
void DragOut::mouseDrag (const juce::MouseEvent& e) { if (out || e.getDistanceFromDragStart() < 6) return; const auto f = write(); if (f == juce::File()) return; out = true; juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [safe = juce::Component::SafePointer<DragOut> (this)] { if (safe != nullptr) safe->out = false; }); }
void DragOut::paint (juce::Graphics& g) { const auto b = getLocalBounds().toFloat().reduced (0.5f); g.setColour (col::panel.withAlpha (isMouseOver() ? 1.f : 0.88f)); g.fillRoundedRectangle (b, 4.f); g.setColour (col::blue); for (int i = 0; i < 3; ++i) g.fillRect (9.f + (float) i * 5, 8.f + (float) (i * 5 % 9), 4.f, 3.f); g.setColour (col::text); g.setFont (font (13.f)); g.drawText ("Drag as notes", b.withTrimmedLeft (28), juce::Justification::centredLeft); }

// ------------------------------------------------------------------ the scope
void Trace::sync()
{
    auto* e = proc.engine(); if (e == nullptr) return; const auto& s = e->seen; constexpr int size = Seen::kScope; rate = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000; const int want = juce::jlimit (200, size - 2048, (int) (rate * (proc.scopeMode.load() == 1 ? 0.5 : 0.06)));
    if (const unsigned f = s.fresh.load(); drum != proc.board() || f != fresh || s.ofProbe.load() != s.probe.load()) { drum = proc.board(); fresh = f; from = -1; if (! line.empty()) { line.clear(); repaint(); } } if (s.of.load() != drum || s.ofProbe.load() != s.probe.load()) return;      // what is there belongs to another drum or another joint: wait for the next hit
    const int head = s.head.load (std::memory_order_acquire); const unsigned h = s.hits[drum].load(); if (h != hits || many != want) { hits = h; many = want; from = -1; }
    if (from == -2) return; int start = -1; for (int i = 1; i < size - 1024; ++i) if (s.phase[(head - i) & (size - 1)].load (std::memory_order_relaxed) > 0.5f) { start = i; break; } if (start < 0) return;      // the last hit is so long ago that it is gone: what is on the screen stays
    const int before = many / 24, there = std::min (many, start + before); line.resize ((size_t) there); for (int i = 0; i < there; ++i) line[(size_t) i] = s.trace[(head - start - before + i) & (size - 1)].load (std::memory_order_relaxed); if (there == many) from = -2;
    float a = 1e9f, b = -1e9f; for (float x : line) { a = std::min (a, x); b = std::max (b, x); } if (b - a < 1e-3f) { a -= 5e-4f; b += 5e-4f; } lo = a; hi = b; repaint();
}
void Trace::paint (juce::Graphics& g)
{
    const auto s = tube (g, getLocalBounds().toFloat(), col::phosphor); const juce::Graphics::ScopedSaveState keep (g); g.reduceClipRegion (s.toNearestInt()); const float mid = 0.5f * (lo + hi); double step = 1e-4; for (const double k : { 1e-4, 2e-4, 5e-4, 1e-3, 2e-3, 5e-3, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 50.0, 100.0 }) { step = k; if ((hi - lo) / k <= 5.2) break; }
    const auto y = [&] (float v) { return s.getCentreY() - (v - mid) / (float) step * s.getHeight() / 6; }; if (line.size() > 8 && many > 0)
    {
        juce::Path p; const int wide = (int) s.getWidth(), n = (int) line.size(); for (int x = 0; x < wide; ++x) { const int a = (int) ((long long) x * many / wide), b = std::max (a + 1, (int) ((long long) (x + 1) * many / wide)); if (b > n) break; float l = line[(size_t) a], h = l; int at1 = a, at2 = a; for (int i = a; i < b; ++i) { if (line[(size_t) i] < l) { l = line[(size_t) i]; at1 = i; } if (line[(size_t) i] > h) { h = line[(size_t) i]; at2 = i; } } const float px = s.getX() + (float) x, first = at1 < at2 ? l : h, second = at1 < at2 ? h : l; if (x == 0) p.startNewSubPath (px, y (first)); else p.lineTo (px, y (first)); if (h - l > 0) p.lineTo (px + 0.5f, y (second)); } beam (g, p, col::phosphor);
    }
    glass (g, s); g.setColour (col::phosphor.withAlpha (0.85f)); g.setFont (mono (12.f)); g.drawText ("at " + where, s.reduced (8, 5), juce::Justification::topLeft); g.drawText ((step < 0.1 ? juce::String (step * 1000, step < 0.001 ? 1 : 0) + " mV" : juce::String (step, step < 1 ? 1 : 0) + " V") + "/div", s.reduced (8, 5), juce::Justification::topRight);
    if (line.empty()) g.drawText ("hit it", s, juce::Justification::centred); g.drawText (juce::String (juce::roundToInt (many * 1000.0 / rate)) + " ms after the hit", s.reduced (8, 5), juce::Justification::bottomRight);
}
} // namespace kbui

// ------------------------------------------------------------------ the window
KickbackEditor::KickbackEditor (KickbackProcessor& p) : bench (p), round (p, bench), drawing (p, bench), grid (p), trace (p), sheet (p), proc (p), drag (p)
{
    setLookAndFeel (&look); setOpaque (true); setWantsKeyboardFocus (true); presets = std::make_unique<fam::PresetMenu> (proc, presetBox, *this, "Kickback", ".kickback", proc.userPresetName, fam::PresetMenu::Look { col::panel2, col::panel, col::text, col::muted, col::blue }); presets->beforeLoad = [this] { proc.pushUndo(); };
    for (auto* c : std::initializer_list<juce::Component*> { &grid, &bench, &trace, &presetBox, &before, &after, &play, &rec, &undo, &redo, &text, &clean, &view, &deep, &length, &wipe, &copy, &keep, &drag }) addAndMakeVisible (c); addChildComponent (whose); addChildComponent (drawing); addChildComponent (round); addChildComponent (sheet);
    deep.setTooltip ("The same bench with depth: turn it round and go closer. Everything you can do on the flat one works here too"); deep.onClick = [this] { showView (proc.view.load() == 2 ? 0 : 2); }; view.setTooltip ("The same circuit as a drawing, where you can move parts, pull wires and add new ones. Or back to the bench"); view.onClick = [this] { showView (proc.view.load() == 1 ? 0 : 1); }; drawing.onBigger = [this] { big = ! big; drawing.setBigger (big); resized(); };
    presetBox.setTooltip ("The kits it comes with, and yours"); before.setTooltip ("The kit before this one"); after.setTooltip ("The next kit"); before.onClick = [this] { presets->step (-1); }; after.onClick = [this] { presets->step (1); };
    play.setClickingTogglesState (true); play.setTooltip ("Plays the pattern while your music program stands still. The space bar does the same. When the program plays, the pattern follows it"); play.onClick = [this] { proc.playOn = play.getToggleState(); }; rec.setClickingTogglesState (true); rec.setColour (juce::TextButton::buttonOnColourId, col::red); rec.setTooltip ("While the pattern goes round, what you play on the keys is written into it, at the nearest step"); rec.onClick = [this] { proc.recording = rec.getToggleState(); if (rec.getToggleState()) proc.pushUndo(); };
    undo.onClick = [this] { proc.undo(); }; redo.onClick = [this] { proc.redo(); }; undo.setTooltip ("Takes back the last thing you did, soldering and steps included"); redo.setTooltip ("Does it again"); text.setTooltip ("The circuit of this drum as SPICE reads it: a line of text for every part. Change it, or open one of your own"); text.onClick = [this] { if (sheet.isVisible()) sheet.setVisible (false); else sheet.open(); }; clean.setTooltip ("This drum's circuit as it came: values, swapped parts, cuts, wires and texts are all undone"); clean.onClick = [this] { proc.asDrawn(); };
    for (int i = 0; i < kPatterns; ++i) { auto& b = letters[(size_t) i]; b.setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i))); b.setTooltip ("Pattern " + b.getButtonText() + ". Your host can change patterns too: it is a setting like any other"); b.onClick = [this, i] { proc.put (PatternP, (float) i); }; addAndMakeVisible (b); }
    for (int i = 1; i <= kSteps; ++i) length.addItem (juce::String (i) + (i == 1 ? " step" : " steps"), i); length.setTooltip ("How long this pattern is. Four steps are a beat"); length.onChange = [this] { const int n = length.getSelectedId(); auto& l = proc.patterns().length[(size_t) proc.pattern()]; if (n > 0 && n != l.load()) { proc.pushUndo(); l = n; proc.changed(); } };
    whose.setTooltip ("Whose circuit this drum has. The knobs go to their middle when you change it, because they mean other things then"); whose.onChange = [this] { const auto& all = circuits (proc.board()); const int k = whose.getSelectedId() - 1; if (juce::isPositiveAndBelow (k, (int) all.size())) { const auto to = k == 0 ? std::string() : "@" + std::string (all[(size_t) k].id); if (proc.isOwn() || to != proc.which()) proc.use (to); } };
    wipe.setTooltip ("Takes every hit out of this pattern"); wipe.onClick = [this] { proc.pushUndo(); auto& l = proc.patterns().length[(size_t) proc.pattern()]; const int n = l.load(); proc.patterns().clear (proc.pattern()); l = n; proc.changed(); }; copy.setTooltip ("Writes this pattern over another one");
    copy.onClick = [this] { juce::PopupMenu m; m.setLookAndFeel (&look); for (int i = 0; i < kPatterns; ++i) if (i != proc.pattern()) m.addItem ("To " + juce::String::charToString ((juce::juce_wchar) ('A' + i)), [this, i, from = proc.pattern()] { proc.pushUndo(); proc.patterns().read (i, proc.patterns().text (from)); proc.changed(); proc.put (PatternP, (float) i); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (copy)); };
    keep.setClickingTogglesState (true); keep.setTooltip ("Another kit leaves these patterns alone, so you can hear the same beat on all of them"); keep.onClick = [this] { proc.keepPatterns = keep.getToggleState(); proc.changed(); };
    pages[0].setButtonText ("Beat and machines"); pages[1].setButtonText ("Pedal and space"); for (int i = 0; i < 2; ++i) { pages[(size_t) i].onClick = [this, i] { showPage (i); }; addAndMakeVisible (pages[(size_t) i]); } bench.more = [this] (juce::PopupMenu& m, const std::string& joint) { more (m, joint); };

    const auto panel = [&] (int page, const juce::String& title, int cols, juce::Colour c = col::blue) { panels.push_back (std::make_unique<Panel> (title, cols)); panels.back()->stripe = c; pageOf.push_back (page); addChildComponent (*panels.back()); };
    const auto knob = [&] (int id, const char* label, const char* tip) { auto k = std::make_unique<Knob> (proc, id, label, tip); panels.back()->add (k.get()); controls.push_back (std::move (k)); }; const auto choice = [&] (int id, const char* label, const char* tip) { auto k = std::make_unique<Choice> (proc, id, label, tip); panels.back()->add (k.get()); controls.push_back (std::move (k)); }; const auto toggle = [&] (int id, const char* label, const char* tip) { auto k = std::make_unique<Toggle> (proc, id, label, tip); panels.back()->add (k.get()); controls.push_back (std::move (k)); };
    panel (0, "The beat", 5); knob (Tempo, "Tempo", "How fast, when it isn't following your music program"); knob (Swing, "Swing", "Every second step comes a little late"); knob (AccentP, "Accent", "How much harder an accented step hits. All sixteen circuits get more volts, as on the original"); toggle (HostP, "With the host", "On: when your music program plays, the pattern plays with it, at its tempo. Off: only the Play button and the keys"); choice (KeysP, "Keys", "Which key plays what. Drum map: as most drum tracks are written, the bass drum on C1. Sixteen in a row: from C1 up, in the order of the rows. This drum, by pitch: the drum on the bench over the whole keyboard");
    panel (0, "The machines", 5); knob (Machines, "Machines", "Up to four of them play the same beat side by side, no two with quite the same parts"); knob (Spread, "Spread", "How far the machines stand from each other, left and right"); knob (Metal, "Six squares", "The pitch of the six square waves inside the hats, the cymbal and the cow bell"); knob (Tolerance, "Tolerance", "How far each part may be off what is printed on it"); knob (Serial, "Serial no.", "Which parts you got out of the box. The same number is always the same instrument");
    panel (1, "Pedal", 5); choice (PedalP, "Pedal", "A circuit behind the drums, also solved part by part. Each drum has a Dirt knob that says how much of it goes there"); knob (Amount, "Amount", "More of what the pedal does"); knob (ToneP, "Tone", "Darker or brighter; on Four Phases, how much of the turned wave is mixed in"); knob (PedalOut, "Level", "How loud it leaves the pedal"); knob (PedalRate, "Speed", "How fast Four Phases goes round");
    panel (1, "Space", 5, col::muted); knob (Echo, "Echo", "Repeats in time with the song. This and the room are ordinary effects, not circuits. Each drum has a Send knob"); choice (EchoTime, "Echo time", "How long until the repeat"); knob (EchoBack, "Repeats", "How many come after it"); knob (Room, "Room", "A room around the drums"); knob (RoomSize, "Room length", "How long it rings");
    panel (2, "Power and weather", 5, col::red); knob (Supply, "Supply", "The voltage all sixteen circuits run on. Turn it down and they bend sooner, then starve"); knob (Celsius, "Celsius", "Every transistor and diode behaves differently in the cold and in the heat"); choice (Quality, "Steps", "How often per second the circuits are solved. Finer is cleaner at the very top and costs almost twice as much"); choice (OutsP, "Outputs", "One each: every drum also has an output of its own, for a host that takes seventeen. The ones that are connected leave the main mix"); knob (Volume, "Volume", "How loud, at the very end");
    if (proc.engine() == nullptr) { struct W : juce::Component { void paint (juce::Graphics& g) override { g.fillAll (col::desk); g.setColour (col::light); g.setFont (font (20.f)); g.drawFittedText ("This computer's processor lacks AVX2, which Kickback needs to solve its circuits in time. Processors made since about 2014 have it.", getLocalBounds().reduced (200), juce::Justification::centred, 4); } }; warning = std::make_unique<W>(); addAndMakeVisible (*warning); }
    grid.onChoose = [this] { timerCallback(); }; setSize (1240, 890); sendLookAndFeelChange(); showPage (proc.page.load()); drumChanged(); showView (proc.view.load()); timerCallback(); startTimerHz (25);
}
KickbackEditor::~KickbackEditor() { stopTimer(); presets = nullptr; setLookAndFeel (nullptr); }
void KickbackEditor::showPage (int p) { proc.page = p; shown = p; for (size_t i = 0; i < panels.size(); ++i) panels[i]->setVisible (pageOf[i] == 2 || pageOf[i] == p); for (int i = 0; i < 2; ++i) pages[(size_t) i].setToggleState (i == p, juce::dontSendNotification); }
void KickbackEditor::showView (int v) { proc.view = v; viewShown = v; if (v != 1 && big) { big = false; drawing.setBigger (false); resized(); } drawing.setVisible (v == 1); layers(); deep.setToggleState (v == 2, juce::dontSendNotification); view.setButtonText (v == 1 ? "Bench" : "Drawing"); if (v == 1) { drawing.toFront (false); drawing.sync(); } if (sheet.isVisible()) sheet.toFront (false); }
void KickbackEditor::layers() { const bool with = viewShown == 2 && ! sheet.isVisible() && warning == nullptr; if (round.isVisible() != with) round.setVisible (with); if (bench.isVisible() != (viewShown != 1 && ! with)) bench.setVisible (viewShown != 1 && ! with); }      // the picture with depth is a window of its own: nothing can lie on top of it

void KickbackEditor::drumChanged()
{
    const int d = proc.board(); drumShown = d; auto& r = rows[(size_t) d]; if (r == nullptr)      // its knobs, made the first time somebody looks
    {
        r = std::make_unique<Panel> (drum (d).name, 4); static const std::pair<int, std::pair<const char*, const char*>> about2[] { { Level, { "Level", "" } }, { Tone, { "Tone", "" } }, { Decay, { "Decay", "" } }, { Extra, { "Extra", "" } }, { Tune, { "Tune", "Up or down in semitones, by letting time run faster or slower for this circuit. No soldering iron can do that" } }, { Pan, { "Pan", "Left or right" } }, { Dirt, { "Dirt", "How much of this drum goes through the pedal" } }, { Send, { "Send", "How much of this drum goes to the echo and the room" } } };
        for (int i = 0; i < 8; ++i) { auto k = std::make_unique<Knob> (proc, at (d, about2[i].first), about2[i].second.first, about2[i].second.second); r->add (k.get()); knobs[(size_t) d][(size_t) i] = k.get(); controls.push_back (std::move (k)); } addChildComponent (*r); r->setBounds (868, 410, 362, 200); r->sendLookAndFeelChange();
    }
    for (int i = 0; i < kDrums; ++i) if (rows[(size_t) i] != nullptr) rows[(size_t) i]->setVisible (i == d); hang();
}
void KickbackEditor::hang()      // the sheet of copper is larger for a large circuit, and shown smaller
{
    int n = 0; if (const auto c = proc.circuit()) for (const auto& p : c->deck.parts) n += p.name.rfind ("rwire", 0) != 0 && p.name.rfind ("vwire", 0) != 0; size = (float) sheetFor (n); bench.setBounds (0, 0, juce::roundToInt (848 * size), juce::roundToInt (420 * size)); bench.setTransform (juce::AffineTransform::scale (1 / size).translated (10, 438));
}
void KickbackEditor::names()
{
    const auto c = proc.circuit(); const int d = proc.board(); if (c == nullptr || rows[(size_t) d] == nullptr) return; const auto& k4 = knobs[(size_t) d]; bool any = false; static const std::tuple<int, int, const char*> own[] { { 0, spice::vAmount, "Level" }, { 1, spice::vTone, "Tone" }, { 2, spice::vRes, "Decay" }, { 3, spice::vShape, "Extra" } };
    for (const auto& [i, var, plain] : own)
    {
        const auto& k = c->deck.knob[(size_t) var]; bool used = false; for (const auto& p : c->deck.parts) for (const auto& s : p.value.code) used = used || (s.op == spice::Expr::Knob && s.var == var); auto tip = ! used ? juce::String ("This drum has no such knob") : k.tip.empty() ? juce::String ("The knob the circuit calls " + juce::String (plain).toLowerCase()) : juce::String::fromUTF8 (k.tip.c_str()); if (used) tip << ". Your host calls it " << proc.knob (var)->getName (40);
        k4[(size_t) i]->rename (! used ? juce::String ("-") : k.name.empty() ? juce::String (plain) : juce::String::fromUTF8 (k.name.c_str()), tip, k.ours && used, false); k4[(size_t) i]->setAlpha (used ? 1.f : 0.35f); any = any || (k.ours && used);
    }
    if (const auto t = juce::String (any ? "not on the original" : ""); rows[(size_t) d]->dotMeans != t) { rows[(size_t) d]->dotMeans = t; rows[(size_t) d]->repaint(); }
    const auto& all = circuits (d); if (whoseFor != d) { whoseFor = d; whose.clear (juce::dontSendNotification); for (int i = 0; i < (int) all.size(); ++i) whose.addItem (all[(size_t) i].name, i + 1); } whose.setTextWhenNothingSelected ("Your own"); int here = proc.isOwn() ? 0 : 1; for (int i = 1; i < (int) all.size(); ++i) if (proc.which() == "@" + std::string (all[(size_t) i].id)) here = i + 1; whose.setSelectedId (here, juce::dontSendNotification); whose.setVisible (! big && all.size() > 1); how = here > 1 ? all[(size_t) here - 1].how : kHow[d];
    joined.clear(); for (const auto& w : proc.across()) if (w.a == d || w.b == d) { const bool a = w.a == d; joined << (joined.isEmpty() ? "Wires: " : ", ") << (a ? w.from : w.to) << " to " << drum (a ? w.b : w.a).name << " " << (a ? w.to : w.from) << " (" << spice::write (w.ohms) << ")"; }
}
void KickbackEditor::more (juce::PopupMenu& m, const std::string& joint)
{
    const juce::Component::SafePointer<KickbackEditor> safe (this); const int here = proc.board(); m.addSeparator(); if (carryDrum >= 0 && carryDrum != here)
    {
        juce::PopupMenu s; s.setLookAndFeel (&look); for (const auto& [words, ohms] : std::initializer_list<std::pair<const char*, double>> { { "Strongly, through 1k", 1e3 }, { "Through 10k", 1e4 }, { "Through 47k", 4.7e4 }, { "Gently, through 220k", 2.2e5 }, { "A hint of it, through 1M", 1e6 } }) s.addItem (words, [safe, joint, here, o = ohms] { if (safe != nullptr && safe->carryDrum >= 0 && safe->proc.board() == here && safe->proc.join (safe->carryDrum, safe->carryJoint, here, joint, o)) safe->carryDrum = -1; });
        m.addSubMenu ("Solder the wire from " + juce::String (drum (carryDrum).name) + " here", s); m.addItem ("Let go of that wire", [safe] { if (safe != nullptr) safe->carryDrum = -1; });
    }
    else m.addItem ("Take a wire from here to another drum", [safe, joint, here] { if (safe != nullptr) { safe->carryDrum = here; safe->carryJoint = joint; } });
    const auto& all = proc.across(); for (int i = 0; i < (int) all.size(); ++i) { const auto& w = all[(size_t) i]; if (w.a != here && w.b != here) continue; const bool a = w.a == here; m.addItem ("Take out the wire to " + juce::String (drum (a ? w.b : w.a).name) + " (" + (a ? w.from : w.to) + " to " + (a ? w.to : w.from) + ")", [safe, i, was = kb::writeWires (all)] { if (safe != nullptr && kb::writeWires (safe->proc.across()) == was) safe->proc.unjoin (i); }); }
}
void KickbackEditor::timerCallback()
{
    presets->sync(); proc.follow(); if (const auto n = proc.boards.load(); n != boardsSeen || drumShown != proc.board()) { boardsSeen = n; if (drumShown != proc.board()) drumChanged(); hang(); names(); clean.setEnabled (proc.touched (proc.board())); repaint(); }
    for (auto* s : std::initializer_list<Synced*> { &grid, &bench, &round, &drawing, &trace }) s->sync(); layers(); trace.where = juce::String (bench.probeNode()); undo.setEnabled (proc.canUndo()); redo.setEnabled (proc.canRedo()); if (viewShown != proc.view.load()) showView (proc.view.load()); if (shown != proc.page.load()) showPage (proc.page.load());
    if (play.getToggleState() != proc.playOn.load()) play.setToggleState (proc.playOn.load(), juce::dontSendNotification); play.setButtonText (proc.playOn.load() ? "Stop" : "Play"); if (rec.getToggleState() != proc.recording.load()) rec.setToggleState (proc.recording.load(), juce::dontSendNotification); if (keep.getToggleState() != proc.keepPatterns) keep.setToggleState (proc.keepPatterns, juce::dontSendNotification);
    for (int i = 0; i < kPatterns; ++i) letters[(size_t) i].setToggleState (i == proc.pattern(), juce::dontSendNotification); if (const int n = proc.patterns().length[(size_t) proc.pattern()].load(); length.getSelectedId() != n) length.setSelectedId (n, juce::dontSendNotification);
    auto hint = grid.hint(); if (hint.isEmpty()) hint = viewShown == 1 ? drawing.hint() : round.isVisible() ? round.hint() : bench.hint(); if (carryDrum >= 0 && grid.hint().isEmpty()) hint = "A wire hangs from " + juce::String (drum (carryDrum).name) + ", joint " + carryJoint + (carryDrum == proc.board() ? ". Pick another drum above, then right-click the joint where it should go" : ". Right-click a joint here to solder it on");
    line = hint.isNotEmpty() ? hint : proc.trouble.isNotEmpty() ? "That won't run: " + proc.trouble : proc.about(); if (line != lineSeen) { lineSeen = line; repaint (0, 860, 866, 30); } repaint (getWidth() - 290, 0, 290, 46);
}
bool KickbackEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::spaceKey) { proc.playOn = ! proc.playOn.load(); return true; } if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) return proc.undo(); if (k == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0) || k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) return proc.redo();
    if (k == juce::KeyPress::escapeKey && carryDrum >= 0) { carryDrum = -1; return true; } if (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey) { const int d = juce::jlimit (0, (int) kDrums - 1, proc.board() + (k == juce::KeyPress::upKey ? -1 : 1)); if (d != proc.board()) { proc.choose (d); timerCallback(); proc.tap (d); } return true; } return false;
}
bool KickbackEditor::isInterestedInFileDrag (const juce::StringArray& f) { return sheet.isInterestedInFileDrag (f); }
void KickbackEditor::filesDropped (const juce::StringArray& f, int x, int y) { sheet.setVisible (true); sheet.filesDropped (f, x, y); }

static bool onName (const juce::MouseEvent& e) { return juce::Rectangle<int> (10, 4, 210, 38).contains (e.getPosition()); }
void KickbackEditor::mouseMove (const juce::MouseEvent& e) { setMouseCursor (e.eventComponent == this && onName (e) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
void KickbackEditor::mouseUp (const juce::MouseEvent& e) { if (e.eventComponent == this && onName (e)) about().showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (10, 4, 210, 38)))); }
juce::PopupMenu KickbackEditor::about()
{
    juce::PopupMenu m; m.setLookAndFeel (&look); const auto link = [&] (const juce::String& words, const char* to) { m.addItem (words, [url = juce::String (to)] { juce::URL (url).launchInDefaultBrowser(); }); };
    m.addSectionHeader ("Kickback " JucePlugin_VersionString ", of the Rosin family. Copyright 2026 Nyegaard"); link ("The family's source code", "https://github.com/Nyegaard/rosin-family"); m.addSeparator(); m.addSectionHeader ("Free software, without any warranty. You may use, change and share it"); link ("The licence: GNU AGPL, version 3 or later", "https://www.gnu.org/licenses/agpl-3.0.html");
    m.addSeparator(); m.addSectionHeader ("The circuits follow the Roland TR-808 and eight other machines, from 1959 to 1987. Their makers have nothing to do with this"); link ("A TR-808 for ngspice, by Prokein, after the Yocto (MIT licence)", "https://github.com/ReinerBforartists/yocto_tr808_ngspice"); link ("The bass drum: Werner, Abel and Smith, 2014", "https://www.dafx14.fau.de/papers/dafx14_kurt_james_werner_a_physically_informed,_ci.pdf"); link ("The cymbal: Werner, Abel and Smith, 2014 (CC BY 3.0)", "https://quod.lib.umich.edu/i/icmc/bbp2372.2014.221"); link ("The TR-606 and the TR-909: the lemus project's netlists, after Roland's service notes (AGPL)", "https://github.com/lemus-dev/lemus"); link ("The DR-110: Roland's service drawing, kept at E-Music DIY", "https://www.emusic-diy.org/schematics:drums"); link ("The TR-77 and the CR-78: Roland's service notes, and the MFB-501: a plan drawn by hand, kept at Synfo", "https://www.synfo.nl"); link ("The Side Man of 1959: its patent, US 3,358,069 by J. H. Hearne, expired", "https://patents.google.com/patent/US3358069A/en");
    m.addSeparator(); m.addSectionHeader ("The Drawing and 3D views stand on other people's work"); link ("The Soviet drum synth: two drawings of the Lell' UDS, kept at ruskeys.net", "http://www.ruskeys.net/pasp/leluds/c/udscxem.jpg"); link ("Kelvin, by hridaya423: how a circuit is laid out and wired, and what parts look like", "https://github.com/hridaya423/kelvin"); link ("KiCad, which Kelvin grew out of", "https://www.kicad.org"); m.addSeparator(); m.addSectionHeader ("Built with"); link ("JUCE", "https://juce.com"); link ("The method: SPICE, Berkeley", "https://bwrcs.eecs.berkeley.edu/Classes/IcBook/SPICE/"); return m;
}

void KickbackEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::desk); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff37484c), 0, 0, juce::Colour (0xff2a3639), 0, 46, false)); g.fillRect (0, 0, getWidth(), 46); g.setColour (col::light); g.setFont (font (27.f, true).withExtraKerningFactor (0.12f)); g.drawText ("KICKBACK", 14, 8, 190, 32, juce::Justification::centredLeft); g.setColour (col::dim); g.setFont (font (12.f)); g.drawText ("Rosin", 184, 19, 50, 16, juce::Justification::centredLeft);
    if (auto* e = proc.engine()) { const int smoke = e->seen.smoke.load(), on = e->seen.voices.load(); g.setColour (col::dim); g.setFont (font (12.f)); g.drawText (juce::String (on) + (on == 1 ? " circuit on, " : " circuits on, ") + juce::String (juce::roundToInt (100 * e->seen.load.load())) + "% of the time used", getWidth() - 290, smoke > 0 ? 8 : 15, 278, 16, juce::Justification::centredRight); if (smoke > 0) { g.setColour (col::amber); g.drawText ("replaced " + juce::String (smoke) + " burnt out", getWidth() - 290, 23, 278, 16, juce::Justification::centredRight); } }
    g.setColour (col::light); g.setFont (font (20.f, true)); g.drawText (drum (proc.board()).name, 14, 409, 300, 26, juce::Justification::centredLeft); const bool upset = proc.trouble.isNotEmpty() && line.startsWith ("That won't run"); g.setColour (upset ? col::amber : col::light); g.setFont (font (13.5f)); g.drawText (line, 14, 862, 846, 22, juce::Justification::centredLeft, true); if (big) return;
    g.setColour (col::light.withAlpha (0.85f)); g.setFont (font (13.5f)); g.drawFittedText (how, 872, 776, 354, joined.isEmpty() ? 104 : 70, juce::Justification::topLeft, 5, 1.f); if (joined.isNotEmpty()) { g.setColour (col::bend[2]); g.drawFittedText (joined, 872, 846, 354, 38, juce::Justification::topLeft, 2, 0.9f); }
}
void KickbackEditor::resized()
{
    before.setBounds (240, 11, 26, 25); presetBox.setBounds (270, 11, 240, 25); after.setBounds (514, 11, 26, 25); play.setBounds (560, 11, 76, 25); rec.setBounds (640, 11, 76, 25); undo.setBounds (736, 11, 58, 25); redo.setBounds (798, 11, 58, 25);
    int x = 10; for (auto& b : letters) { b.setBounds (x, 52, 34, 25); x += 37; } length.setBounds (x + 8, 52, 96, 25); wipe.setBounds (x + 110, 52, 60, 25); copy.setBounds (x + 174, 52, 82, 25); keep.setBounds (x + 260, 52, 90, 25); drag.setBounds (790 - 118, 52, 118, 25); grid.setBounds (10, 82, 780, 320);
    pages[0].setBounds (800, 52, 160, 25); pages[1].setBounds (964, 52, 150, 25); int y[2] { 82, 82 }; for (size_t i = 0; i < panels.size(); ++i) { if (pageOf[i] == 2) { panels[i]->setBounds (800, 298, 430, 104); continue; } auto& t = y[pageOf[i]]; panels[i]->setBounds (800, t, 430, 104); t += 108; }
    whose.setBounds (150, 409, 104, 25); whose.setVisible (! big && circuits (proc.board()).size() > 1); clean.setBounds (858 - 76, 409, 76, 25); text.setBounds (858 - 168, 409, 88, 25); deep.setBounds (858 - 208, 409, 36, 25); view.setBounds (858 - 280, 409, 68, 25); round.setBounds (10, 438, 848, 420); sheet.setBounds (10, 438, 848, 420); drawing.setBounds (big ? juce::Rectangle<int> (10, 82, 1220, 776) : juce::Rectangle<int> (10, 438, 848, 420)); if (big) drawing.toFront (false);
    trace.setBounds (868, 616, 362, 152); hang(); if (warning != nullptr) { warning->setBounds (getLocalBounds()); warning->toFront (false); }
}

juce::AudioProcessorEditor* makeEditor (KickbackProcessor& p) { return new fam::ScaledEditor<KickbackEditor> (p, "Kickback"); }
