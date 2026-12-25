// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Instruments.h"
using namespace db;

namespace dbui
{
static juce::Rectangle<float> tube (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour glow)      // a screen behind glass, with its grid
{
    g.setColour (juce::Colour (0xff11181a)); g.fillRoundedRectangle (b, 9.f); const auto s = b.reduced (5.f); g.setGradientFill (juce::ColourGradient (glow.withMultipliedSaturation (0.8f).withMultipliedBrightness (0.17f), s.getCentreX(), s.getCentreY(), glow.withMultipliedBrightness (0.06f), s.getX(), s.getY(), true)); g.fillRoundedRectangle (s, 7.f);
    g.setColour (glow.withAlpha (0.13f)); for (int i = 1; i < 10; ++i) g.drawVerticalLine (juce::roundToInt (s.getX() + s.getWidth() * (float) i / 10), s.getY(), s.getBottom()); for (int i = 1; i < 6; ++i) g.drawHorizontalLine (juce::roundToInt (s.getY() + s.getHeight() * (float) i / 6), s.getX(), s.getRight()); g.setColour (glow.withAlpha (0.25f)); g.drawVerticalLine (juce::roundToInt (s.getCentreX()), s.getY(), s.getBottom()); g.drawHorizontalLine (juce::roundToInt (s.getCentreY()), s.getX(), s.getRight()); return s;
}
static void glass (juce::Graphics& g, juce::Rectangle<float> s) { g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), s.getX(), s.getY(), juce::Colours::transparentWhite, s.getX() + s.getWidth() * 0.45f, s.getBottom(), false)); g.fillRoundedRectangle (s, 7.f); }
static void beam (juce::Graphics& g, const juce::Path& p, juce::Colour c) { g.setColour (c.withAlpha (0.12f)); g.strokePath (p, juce::PathStrokeType (7.f)); g.setColour (c.withAlpha (0.3f)); g.strokePath (p, juce::PathStrokeType (3.4f)); g.setColour (c.brighter (0.5f)); g.strokePath (p, juce::PathStrokeType (1.4f)); }

void Scope::sync()
{
    auto* e = proc.engine(); if (e == nullptr) return; const auto& s = e->seen; const int size = Seen::kScope, head = s.head.load (std::memory_order_acquire); loop = proc.scopeMode.load() == 1; const int want = loop ? 2600 : 4096;
    line.resize ((size_t) want); std::vector<float> ph ((size_t) want); for (int i = 0; i < want; ++i) { const int at = (head - want + i + size) & (size - 1); line[(size_t) i] = s.trace[at].load (std::memory_order_relaxed); ph[(size_t) i] = s.phase[at].load (std::memory_order_relaxed); }
    float lo = 1e9f, hi = -1e9f; for (float x : line) { lo = std::min (lo, x); hi = std::max (hi, x); } const float m = 0.5f * (lo + hi), w = std::max (1e-4f, hi - lo); mid += (m - mid) * (w > span ? 0.6f : 0.12f); span += (w - span) * (w > span ? 0.7f : 0.08f);
    sweep.clear();
    if (! loop)
    {
        // three rounds of oscillator A, starting where it starts
        std::vector<int> starts; for (int i = 1; i < want; ++i) if (ph[(size_t) i] < ph[(size_t) i - 1] - 0.5f) starts.push_back (i); int from = want - 1200, count = 1200; if (starts.size() >= 4) { from = starts[starts.size() - 4]; count = starts.back() - from; } else if (starts.size() >= 2) { from = starts[0]; count = starts.back() - starts[0]; }
        count = std::max (8, count); const int out = 360; for (int i = 0; i < out; ++i) { const float x = (float) from + (float) count * (float) i / (float) (out - 1); const int k = juce::jlimit (0, want - 2, (int) x); sweep.push_back (line[(size_t) k] + (x - (float) k) * (line[(size_t) k + 1] - line[(size_t) k])); }
    }
    repaint();
}
void Scope::mouseUp (const juce::MouseEvent&) { proc.scopeMode = 1 - proc.scopeMode.load(); }
void Scope::paint (juce::Graphics& g)
{
    const auto s = tube (g, getLocalBounds().toFloat(), col::phosphor); const juce::Graphics::ScopedSaveState keep (g); g.reduceClipRegion (s.toNearestInt());
    // volts per division, in the steps a scope has
    double step = 1e-4; for (const double k : { 1e-4, 2e-4, 5e-4, 1e-3, 2e-3, 5e-3, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 50.0, 100.0 }) { step = k; if (span / k <= 5.2) break; } const auto y = [&] (float v) { return s.getCentreY() - (v - mid) / (float) step * s.getHeight() / 6; };
    juce::Path p; if (loop && line.size() > 100) { const auto x = [&] (float v) { return s.getCentreX() + (v - mid) / (float) step * s.getHeight() / 6 * 1.4f; }; const int late = 14; for (size_t i = late; i < line.size(); ++i) { const juce::Point<float> at (x (line[i]), y (line[i - late])); if (i == late) p.startNewSubPath (at); else p.lineTo (at); } g.setColour (col::phosphor.withAlpha (0.22f)); g.strokePath (p, juce::PathStrokeType (2.4f)); g.setColour (col::phosphor.withAlpha (0.8f)); g.strokePath (p, juce::PathStrokeType (0.9f)); }
    else if (! sweep.empty()) { for (size_t i = 0; i < sweep.size(); ++i) { const juce::Point<float> at (s.getX() + s.getWidth() * (float) i / (float) (sweep.size() - 1), y (sweep[i])); if (i == 0) p.startNewSubPath (at); else p.lineTo (at); } beam (g, p, col::phosphor); }
    glass (g, s); g.setColour (col::phosphor.withAlpha (0.85f)); g.setFont (mono (12.f)); const auto volts = [] (double v) { return std::abs (v) < 0.0995 ? (std::abs (v) < 0.00095 ? juce::String (v * 1000, 1) : juce::String (juce::roundToInt (v * 1000))) + " mV" : juce::String (v, std::abs (v) < 10 ? 2 : 1) + " V"; };
    g.drawText ("at " + where, s.reduced (8, 5), juce::Justification::topLeft); g.drawText ((step < 0.1 ? (step < 0.001 ? juce::String (step * 1000, 1) : juce::String (juce::roundToInt (step * 1000))) + " mV" : (step < 1 ? juce::String (step, 1) : juce::String (juce::roundToInt (step))) + " V") + "/div", s.reduced (8, 5), juce::Justification::topRight); g.drawText ("resting at " + volts (mid), s.reduced (8, 5), juce::Justification::bottomLeft); g.drawText (loop ? "loop" : "wave", s.reduced (8, 5), juce::Justification::bottomRight);
}

void Plot::sync()
{
    auto* e = proc.engine(); if (e == nullptr || (++beat & 1)) return; const auto v = proc.values(); const bool playing = e->seen.voices.load() > 0; hz = playing ? e->seen.cutHz.load() : v[Cutoff]; const double amps = playing || ! e->tuning().works ? (double) e->seen.cutAmps.load() : e->tuning().amps (hz);
    any = curve.update (proc.circuit(), v, amps, hz, e->seen.supply.load()); if (any) { for (size_t i = 0; i < drawn.size(); ++i) drawn[i] = curve.db[i]; float m = -200; for (float x : curve.db) m = std::max (m, x); const float want = juce::jlimit (-60.f, 60.f, m); top += (want - top) * 0.15f; } repaint();
}
void Plot::paint (juce::Graphics& g)
{
    const auto s = tube (g, getLocalBounds().toFloat(), col::amber); const juce::Graphics::ScopedSaveState keep (g); g.reduceClipRegion (s.toNearestInt()); const auto x = [&] (double f) { return s.getX() + s.getWidth() * (float) (std::log10 (std::max (1.0, f) / 20) / 3); };
    if (any) { juce::Path p; for (size_t i = 0; i < drawn.size(); ++i) { const juce::Point<float> at (s.getX() + s.getWidth() * (float) i / (float) (drawn.size() - 1), juce::jlimit (s.getY() - 9, s.getBottom() + 20, s.getY() + 27 + (top - drawn[i]) * s.getHeight() / 66)); if (i == 0) p.startNewSubPath (at); else p.lineTo (at); } beam (g, p, col::amber); auto f = p; f.lineTo (s.getRight(), s.getBottom()); f.lineTo (s.getX(), s.getBottom()); f.closeSubPath(); g.setColour (col::amber.withAlpha (0.08f)); g.fillPath (f); }
    if (hz > 0) { g.setColour (col::amber.withAlpha (0.55f)); const float at = x (hz); for (float y = s.getY(); y < s.getBottom(); y += 6) g.fillRect (at, y, 1.f, 3.f); }
    glass (g, s); g.setColour (col::amber.withAlpha (0.8f)); g.setFont (mono (12.f)); g.drawText ("filter, as solved", s.reduced (8, 5), juce::Justification::topLeft); g.drawText (hz >= 1000 ? juce::String (hz / 1000, 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz", s.reduced (8, 5), juce::Justification::topRight); for (const auto& [f, t] : { std::pair<double, const char*> { 100, "100" }, { 1000, "1k" }, { 10000, "10k" } }) g.drawText (t, juce::Rectangle<float> (x (f) - 20, s.getBottom() - 17, 40, 14), juce::Justification::centred);
}
void Plot::mouseDown (const juce::MouseEvent&) { cut0 = proc.param (Cutoff)->getValue(); res0 = proc.param (Res)->getValue(); proc.param (Cutoff)->beginChangeGesture(); proc.param (Res)->beginChangeGesture(); }
void Plot::mouseDrag (const juce::MouseEvent& e) { auto* c = proc.param (Cutoff); auto* r = proc.param (Res); const float hzAt = juce::jlimit (20.f, 20000.f, c->convertFrom0to1 (cut0) * std::pow (1000.f, (float) e.getDistanceFromDragStartX() / (float) getWidth())); c->setValueNotifyingHost (c->convertTo0to1 (hzAt)); r->setValueNotifyingHost (juce::jlimit (0.f, 1.f, res0 - (float) e.getDistanceFromDragStartY() / (float) getHeight())); }
void Plot::mouseUp (const juce::MouseEvent&) { proc.param (Cutoff)->endChangeGesture(); proc.param (Res)->endChangeGesture(); }
} // namespace dbui
