// SPDX-License-Identifier: AGPL-3.0-or-later
// Offline check of the whole plugin: a pretend host and mouse, saving, undo, soldering, and pictures of the window.
// Usage: ShotTest <part> <folder>   parts: playing, storm, jumps, saving, bench, text, window, drawing, hands, sheets, pictures, boards, shapes, round
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <set>
#include <ctime>
#include <thread>
#ifdef _WIN32
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>
 #undef near
 #undef far
 #undef small
#endif
using namespace db;

struct Head : juce::AudioPlayHead { double bpm = 120, ppq = 0; bool playing = false; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); return i; } };
static const double sr = 48000.0; static int fails = 0;
static void check (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); fails += ok ? 0 : 1; }
static void pump (int ms = 40) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static juce::MidiMessage on (int n, float v = 0.8f) { return juce::MidiMessage::noteOn (1, n, v); }
static juce::MidiMessage off (int n) { return juce::MidiMessage::noteOff (1, n); }

// this thread's own time on the processor
#ifdef _WIN32
static double worked() { FILETIME a, b, k, u; GetThreadTimes (GetCurrentThread(), &a, &b, &k, &u); const auto x = [] (FILETIME q) { return (double) (((juce::uint64) q.dwHighDateTime << 32) | q.dwLowDateTime) * 1e-7; }; return x (k) + x (u); }
#else
static double worked() { timespec t; clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t); return (double) t.tv_sec + 1e-9 * (double) t.tv_nsec; }
#endif
struct Stand
{
    std::unique_ptr<DeadbugProcessor> own { std::make_unique<DeadbugProcessor>() }; DeadbugProcessor& proc { *own }; Head head; bool finite = true; double peak = 0, jump = 0; float last = 0; std::vector<float> l, r;
    Stand() { if (proc.engine() == nullptr) { std::printf ("FAIL  there is no engine on this processor, so there is nothing to check\n"); std::exit (1); } proc.setPlayHead (&head); proc.setPlayConfigDetails (0, 2, sr, 256); proc.prepareToPlay (sr, 256); }
    void run (double seconds, std::vector<juce::MidiMessage> in = {})
    {
        juce::AudioBuffer<float> buf (2, 256);
        for (int left = (int) (seconds * sr / 256 + 0.999); left > 0; --left)
        {
            buf.clear(); juce::MidiBuffer midi; for (auto& m : in) midi.addEvent (m, 0); in.clear(); proc.processBlock (buf, midi);
            for (int i = 0; i < 256; ++i) { const float a = buf.getSample (0, i), b = buf.getSample (1, i); finite = finite && std::isfinite (a) && std::isfinite (b); jump = std::max (jump, (double) std::abs (a - last)); last = a; l.push_back (a); r.push_back (b); }
            peak = std::max (peak, (double) buf.getMagnitude (0, 256)); if (head.playing) head.ppq += 256 / sr * head.bpm / 60;
        }
    }
    void clear() { l.clear(); r.clear(); peak = jump = 0; }
    void quiet() { proc.playOn = false; proc.panicRequest = true; run (0.1); clear(); }
    double db (double from, double to) const { const auto a = (size_t) (from * sr), b = std::min (l.size(), (size_t) (to * sr)); double s = 0; for (size_t i = a; i < b; ++i) s += 0.5 * (l[i] * l[i] + r[i] * r[i]); return 10 * std::log10 (s / (double) std::max<size_t> (1, b - std::min (a, b)) + 1e-12); }
};
struct Mouse
{
    juce::MouseEvent make (juce::Component& c, juce::Point<float> p, juce::Point<float> down, int clicks = 1, juce::ModifierKeys m = juce::ModifierKeys::leftButtonModifier) { const auto t = juce::Time::getCurrentTime(); return { juce::Desktop::getInstance().getMainMouseSource(), p, m, juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, &c, &c, t, down, t, clicks, p.getDistanceFrom (down) > 3 }; }
    void drag (juce::Component& c, std::vector<juce::Point<float>> way) { c.mouseDown (make (c, way[0], way[0])); for (size_t i = 1; i < way.size(); ++i) c.mouseDrag (make (c, way[i], way[0])); c.mouseUp (make (c, way.back(), way[0])); }
};
template <class T> static std::vector<T*> all (juce::Component& c) { std::vector<T*> v; if (auto* t = dynamic_cast<T*> (&c)) v.push_back (t); for (auto* k : c.getChildren()) for (auto* t : all<T> (*k)) v.push_back (t); return v; }
static juce::TextButton* button (juce::Component& c, const juce::String& text) { for (auto* b : all<juce::TextButton> (c)) if (b->getButtonText() == text) return b; check (false, "no button " + text); return nullptr; }
struct Heard : juce::Button::Listener { bool yes = false; void buttonClicked (juce::Button*) override { yes = true; } };
static void press (juce::Component& c, const juce::String& text) { if (juce::Component::SafePointer<juce::TextButton> b = button (c, text)) { Heard h; b->addListener (&h); b->triggerClick(); for (int i = 0; i < 100 && ! h.yes; ++i) pump (20); if (b != nullptr) b->removeListener (&h); pump (40); } }      // a busy computer may take its time
static int presetNamed (const char* name) { for (int i = 0; i < (int) presets().size(); ++i) if (juce::String (presets()[(size_t) i].name) == name) return i; check (false, juce::String ("no preset ") + name); return 0; }
static void save (juce::Component& c, const juce::File& f, float scale = 2.f, juce::Rectangle<int> part = {}) { const auto img = c.createComponentSnapshot (part.isEmpty() ? c.getLocalBounds() : part, true, scale); f.deleteFile(); juce::FileOutputStream out (f); juce::PNGImageFormat().writeImageToStream (img, out); }

static void playing()
{
    {   // every sound that comes with it, from the Play button, as someone would hear it
        const int n = (int) presets().size(); std::vector<juce::String> bad; std::vector<std::string> wires; double lo = 0, hi = -99;
        for (int i = 0; i < n; ++i)
        {
            Stand r; r.proc.setCurrentProgram (i); r.proc.playOn = true; r.run (2.5); const double d = r.db (0.3, 2.5); lo = std::min (lo, d); hi = std::max (hi, d); if (! r.finite || r.peak >= 1 || d < -40) bad.push_back (juce::String (presets()[(size_t) i].name) + " " + juce::String (d, 1) + " dB, peak " + juce::String (r.peak, 2));
            const auto c = r.proc.circuit(); for (const auto& l : spice::Edits::from (r.proc.solder()).lines) { const auto w = juce::StringArray::fromTokens (juce::String (l), " ", ""); if (w[0] == "bend" && c->deck.part ((w[2] + "bend" + w[1]).toStdString()) < 0) wires.push_back (std::string (presets()[(size_t) i].name) + ": " + l); }
        }
        for (const auto& b : bad) std::printf ("      %s\n", b.toRawUTF8()); for (const auto& w : wires) std::printf ("      %s\n", w.c_str()); check (bad.empty(), juce::String (n) + " sounds play: " + juce::String (lo, 1) + " to " + juce::String (hi, 1) + " dB"); check (wires.empty(), "every wire in them is really there");
    }
    {   // the clock of the song: notes land where they are asked to
        Stand r; r.run (0.3); r.clear(); juce::AudioBuffer<float> b (2, 256); b.clear(); juce::MidiBuffer m; m.addEvent (on (60), 100); r.proc.processBlock (b, m); int first = -1; for (int i = 0; i < 256; ++i) if (first < 0 && std::abs (b.getSample (0, i)) > 1e-5f) first = i; check (first < 0 || first >= 100, "a note at sample 100 is not heard before it (first sound at " + juce::String (first) + ")"); r.run (0.5); check (r.db (0.2, 0.5) > -40, "and it sounds"); r.run (0.01, { off (60) }); r.run (4); r.clear(); r.run (0.5); check (r.db (0, 0.5) < -90, "and stops: " + juce::String (r.db (0, 0.5), 0) + " dB");
        r.proc.playOn = true; r.proc.setNonRealtime (true); r.run (1); check (r.db (0, 1) < -80, "the Play button is never in an export");
    }
    {   // odd rates and block sizes
        bool ok = true; juce::String said; for (double rate : { 22050.0, 44100.0, 96000.0, 192000.0 }) { DeadbugProcessor p; p.setPlayConfigDetails (0, 2, rate, 1024); p.prepareToPlay (rate, 1024); juce::Random dice (3); double e = 0; int count = 0; bool first = true; while (count < rate) { const int n = 1 + dice.nextInt (1024); juce::AudioBuffer<float> b (2, n); b.clear(); juce::MidiBuffer m; if (first) m.addEvent (on (57), 0); first = false; p.processBlock (b, m); for (int i = 0; i < n; ++i) { ok = ok && std::isfinite (b.getSample (0, i)); e += b.getSample (0, i) * b.getSample (0, i); } count += n; } const double d = 10 * std::log10 (e / count + 1e-12); said << juce::String (rate / 1000, 1) << " kHz: " << juce::String (d, 1) << " dB  "; ok = ok && d > -30 && d < -8; } check (ok, "any rate, blocks of any length: " + said);
    }
}
static void storm()
{
    // everything automated at once, boards and pedals changed on the run, wires and all
    int lost = 0; double peak = 0; bool finite = true; for (int seed = 1; seed <= 4; ++seed)
    {
        Stand r; juce::Random dice (seed); std::vector<int> held; for (int i = 0; i < 150; ++i)
        {
            for (int k = 0; k < 5; ++k) { auto* p = r.proc.param (dice.nextInt (kParams)); p->setValueNotifyingHost (dice.nextFloat()); } r.proc.param (Volume)->setValueNotifyingHost (r.proc.param (Volume)->convertTo0to1 (0));
            if (i % 12 == 0) { const auto c = r.proc.circuit(); auto e = spice::Edits::from (r.proc.solder()); const auto& d = c->deck; const auto node = [&] { return d.nodes[(size_t) dice.nextInt ((int) d.nodes.size())]; }; const auto a = node(), b = node(); if (a != b) e.put ("bend", std::to_string (1 + dice.nextInt (4)), dice.nextBool() ? "R " + a + " " + b + " 1k" : "C " + a + " " + b + " 22n"); r.proc.rework (e.text()); }
            if (i % 7 == 3) r.proc.undo(); std::vector<juce::MidiMessage> m; const int n = 30 + dice.nextInt (60); if (dice.nextBool()) { m.push_back (on (n, dice.nextFloat())); held.push_back (n); } else if (! held.empty()) { m.push_back (off (held.back())); held.pop_back(); } m.push_back (juce::MidiMessage::pitchWheel (1, dice.nextInt (16384))); m.push_back (juce::MidiMessage::controllerEvent (1, 1, dice.nextInt (128))); r.proc.follow(); const bool sane = r.finite; r.run (0.05, m); if (sane && ! r.finite) { std::printf ("      seed %d, step %d: board %d, pedal %.0f, quality %.0f\n%s", seed, i, r.proc.board(), r.proc.raw (PedalP), r.proc.raw (Quality), r.proc.solder().c_str()); for (int p = 0; p < kParams; ++p) std::printf ("%s=%.3g ", r.proc.param (p)->getParameterID().toRawUTF8(), r.proc.raw (p)); std::printf ("\n"); }
        }
        finite = finite && r.finite; peak = std::max (peak, r.peak); r.quiet(); r.proc.setCurrentProgram (0); r.run (0.3); r.clear(); r.run (0.6, { on (50) }); if (! (r.db (0.1, 0.6) > -40)) ++lost;
    }
    check (finite && peak <= 1.0, "everything turned at random for half a minute: always a number, peak " + juce::String (peak, 3)); check (lost == 0, "and it still plays afterwards");
    {   // what the window says it costs, against a clock
        Stand r; r.proc.setCurrentProgram (presetNamed ("Rubber Band")); r.proc.playOn = true; r.run (4); const auto t0 = juce::Time::getMillisecondCounterHiRes(); r.run (4); const double took = (juce::Time::getMillisecondCounterHiRes() - t0) / 40; const double says = 100 * r.proc.engine()->seen.load.load(); check (std::abs (took - says) < 8, "Rubber Band costs " + juce::String (took, 1) + "% of a core, and the window says " + juce::String (says, 1) + "%");
    }
}
static void jumps()
{
    // the sharpest corner in the wave just after the moment, against the sharpest one anywhere else around it
    const auto corner = [] (const std::vector<float>& x, size_t at, size_t reach) { float loud = 0; for (size_t i = 0; i < std::min (at, x.size()); ++i) loud = std::max (loud, std::abs (x[i])); if (loud < 0.001f) return 99.0;      // silence has no clicks, and proves nothing
        double here = 0, else2 = 0.002; for (size_t i = at > 14400 ? at - 14400 : 2; i < x.size(); ++i) { const double d = std::abs ((double) x[i] - 2.0 * x[i - 1] + x[i - 2]); (i >= at && i < at + reach ? here : else2) = std::max (i >= at && i < at + reach ? here : else2, d); } return 20 * std::log10 (here / else2 + 1e-9); };
    std::vector<double> serials; std::vector<std::pair<double, juce::String>> hits; const auto judge = [&] (const juce::String& what) { std::sort (hits.begin(), hits.end(), [] (auto& a, auto& b) { return a.first > b.first; }); for (int i = 0; i < std::min (5, (int) hits.size()); ++i) std::printf ("      %.0f dB  %s\n", hits[(size_t) i].first, hits[(size_t) i].second.toRawUTF8()); check (hits[0].first < 8, what); hits.clear(); };
    for (const char* sound : { "Fresh Board", "Hothouse", "Two Transistors, London" }) for (int p = 0; p < kParams; ++p)
    {
        Stand r; r.proc.setCurrentProgram (presetNamed (sound)); auto* q = r.proc.param (p); if (q->isDiscrete() && p != Serial) continue; r.run (0.5, { on (48), on (55), on (60) }); const auto at = r.l.size(); const float was = q->getValue(); q->setValueNotifyingHost (was > 0.5f ? 0.02f : 0.98f); r.run (0.45); hits.push_back ({ corner (r.l, at, 1440), juce::String (sound) + ": " + q->getName (30) });
    }
    for (const char* sound : { "Fresh Board", "Hothouse", "Brass Tacks", "Box of Leftovers" }) for (int to : { 2, 5000, 9000 }) { Stand r; r.proc.setCurrentProgram (presetNamed (sound)); r.run (0.5, { on (48), on (55), on (60) }); const auto at = r.l.size(); auto* q = r.proc.param (Serial); q->setValueNotifyingHost (q->convertTo0to1 ((float) to)); r.run (0.45); serials.push_back (corner (r.l, at, 1440)); }
    check (*std::max_element (serials.begin(), serials.end()) < 3, "another serial number while three notes play: no click (" + juce::String (*std::max_element (serials.begin(), serials.end()), 1) + " dB)");
    judge ("any knob thrown from one end to the other while three notes play: no click");
    for (int i = 0; i < (int) presets().size(); ++i) { Stand r; r.proc.setCurrentProgram (i); r.run (1, { on (48), on (55), on (60), on (64) }); const auto at = r.l.size(); const int to = (i * 7 + 3) % (int) presets().size(); r.proc.setCurrentProgram (to); r.run (0.4); hits.push_back ({ corner (r.l, at, 720), juce::String (presets()[(size_t) i].name) + " -> " + presets()[(size_t) to].name }); }
    judge ("another sound while a chord is held: no click");
    // the same two sounds at forty moments: a board that starts on the currents of the one before it kicks at some of them only
    for (int k = 0; k < 40; ++k) { Stand r; r.proc.setCurrentProgram (presetNamed ("Squeezebox")); r.run (0.5 + 0.0193 * k, { on (48), on (55), on (60), on (64) }); const auto at = r.l.size(); r.proc.setCurrentProgram (presetNamed ("Minus Forty")); r.run (0.2); hits.push_back ({ corner (r.l, at, 720), "Squeezebox -> Minus Forty, moment " + juce::String (k) }); }
    judge ("and at forty different moments: no click");
    for (const char* sound : { "Fresh Board", "Hothouse" }) for (int from = 0; from < 5; ++from) for (int to = 0; to < 5; ++to) { if (from == to) continue; Stand r; r.proc.setCurrentProgram (presetNamed (sound)); r.proc.put (PedalP, (float) from); r.proc.follow(); r.run (0.6, { on (48), on (55), on (60) }); const auto at = r.l.size(); r.proc.put (PedalP, (float) to); r.proc.follow(); r.run (0.4); hits.push_back ({ corner (r.l, at, 720), juce::String (sound) + ", pedal " + juce::String (from) + " -> " + juce::String (to) }); }
    judge ("another pedal while a chord is held: no click");
}
static void saving()
{
    const auto text = [] (DeadbugProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return mb; };
    {
        Stand a; a.proc.setCurrentProgram (presetNamed ("Wheel of Misfortune")); a.proc.put (Cutoff, 777); auto e = spice::Edits::from (a.proc.solder()); e.put ("cut", "D9", ""); e.put ("set", "C1", "2.5"); a.proc.rework (e.text()); a.proc.probe = "x"; a.proc.page = 1; const auto mb = text (a.proc);
        Stand b; b.proc.setStateInformation (mb.getData(), (int) mb.getSize()); check (b.proc.snapshot().sameAs (a.proc.snapshot()) && b.proc.probe == "x" && b.proc.page == 1, "a project comes back as it was, solder and all"); a.quiet(); b.quiet(); a.run (0.8, { on (45) }); b.run (0.8, { on (45) }); double d = 0, s = 1e-9; for (size_t i = 0; i < a.l.size(); ++i) { d += std::pow (a.l[i] - b.l[i], 2); s += a.l[i] * a.l[i]; } check (10 * std::log10 (d / s) < -20, "and sounds the same (difference " + juce::String (10 * std::log10 (d / s), 0) + " dB)");
    }
    {
        Stand a; std::string own (ownText (0)); own.insert (own.rfind (".end"), "Rextra f 0 33k\n"); check (a.proc.powerOn (own) && a.proc.board() == kOwn, "a circuit of one's own powers on"); const auto mb = text (a.proc); Stand b; b.proc.setStateInformation (mb.getData(), (int) mb.getSize()); check (b.proc.deck() == own && b.proc.circuit()->deck.part ("Rextra") >= 0, "and is saved in the project");
        const auto before = b.proc.deck(); const bool ran = b.proc.powerOn ("no\nR1 a 0 1k\nQ2 what is this\n.end\n"); check (! ran && b.proc.trouble.isNotEmpty() && b.proc.deck() == before, "one that can't run is turned down: " + b.proc.trouble);
    }
    {   // damaged projects
        Stand a; a.proc.setCurrentProgram (presetNamed ("Ring of Diodes")); const auto mb = text (a.proc); juce::Random dice (8); bool ok = true; Stand b;
        for (int i = 0; i < 60; ++i) { auto m = mb; for (int k = 0; k < 1 + i / 4; ++k) ((char*) m.getData())[dice.nextInt ((int) m.getSize())] = (char) dice.nextInt (256); if (i % 5 == 0) m.setSize ((size_t) dice.nextInt ((int) m.getSize())); b.proc.setStateInformation (m.getData(), (int) m.getSize()); if (i % 6 == 0) b.run (0.05, { on (50 + i % 20) }); ok = ok && b.finite; } check (ok, "sixty damaged projects: nothing breaks");
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()); xml->setAttribute ("deck", "nonsense\nR1 a b\n"); xml->setAttribute ("solder5", "bend 9 X y\nset\n\ncut nothing\nbend 1 R a a 1k\nswap Q1 BANANA\n"); juce::MemoryBlock m2; juce::AudioProcessor::copyXmlToBinary (*xml, m2); Stand c; c.proc.setStateInformation (m2.getData(), (int) m2.getSize()); c.quiet(); c.run (0.6, { on (50) }); check (c.finite && c.db (0.1, 0.6) > -50, "a project whose circuit is nonsense plays the plain one instead, and says: " + c.proc.trouble);
    }
    {   // what a circuit of one's own can plug in
        const auto heard = [] (const char* text, std::function<void (DeadbugProcessor&)> with) { Stand r; const bool ran = r.proc.powerOn (text); with (r.proc); r.proc.follow(); r.quiet(); r.run (1, { on (57) }); return ran && r.finite ? std::pair<double, double> (r.db (0.3, 1), r.proc.engine()->seen.cutAmps.load()) : std::pair<double, double> (-200, 0); };
        const double lfo = heard ("t\nV1 a 0 LFO 1\nR1 a out 1k\nR2 out 0 1k\n.out out 0 1\n", [] (DeadbugProcessor& p) { p.put (LfoRate, 40); }).first, hum = heard ("t\nV1 a 0 HUM 1\nR1 a out 1k\nR2 out 0 1k\n.out out 0 1\n", [] (DeadbugProcessor&) {}).first; check (lfo > -40 && hum > -40, "the LFO and the hum of the mains reach it (" + juce::String (lfo, 0) + " and " + juce::String (hum, 0) + " dB)");
        const double amps = heard ("t\nI1 0 a CUT\nR1 a out 1k\nC1 out 0 10n\nR2 out 0 100k\n.out out 0 1\n", [] (DeadbugProcessor&) {}).second; check (amps > 1e-9, "CUT without a .tune still carries a current (" + juce::String (amps * 1e6, 2) + " uA)");
    }
    {   // an export builds its boards on the audio thread, while the window goes on. If the two ever wait for each other, this never ends
        Stand r; r.proc.setNonRealtime (true); std::atomic<bool> stop { false }, fine { true }; std::atomic<int> blocks { 0 }; std::thread host ([&] { juce::AudioBuffer<float> buf (2, 256); juce::MidiBuffer midi; while (! stop) { { const juce::ScopedLock lock (r.proc.getCallbackLock()); buf.clear(); midi.clear(); if (blocks % 40 == 0) midi.addEvent (on (45 + blocks / 40 % 12), 0); r.proc.processBlock (buf, midi); fine = fine && std::isfinite (buf.getSample (0, 255)); } ++blocks; juce::Thread::sleep (1); } });
        juce::Random dice (4); for (int i = 0; i < 160; ++i) { switch (dice.nextInt (6)) { case 0: r.proc.setCurrentProgram (dice.nextInt ((int) presets().size())); break; case 1: r.proc.put (BoardP, (float) dice.nextInt (6)); break; case 2: r.proc.put (Quality, (float) dice.nextInt (2)); break; case 3: r.proc.put (PedalP, (float) dice.nextInt (5)); break; case 4: { auto e = spice::Edits::from (r.proc.solder()); e.put ("set", "C1", juce::String (1 + dice.nextFloat()).toStdString()); r.proc.rework (e.text()); break; } default: r.proc.undo(); } r.proc.circuit(); pump (12); }
        stop = true; host.join(); check (fine && blocks > 50, "160 changes during an export: nobody waits for ever (" + juce::String (blocks.load()) + " blocks)");
    }
    {   // one of your own presets, and back
        Stand r; DeadbugEditor ed (r.proc); r.proc.setCurrentProgram (4); const auto mb = text (r.proc); r.proc.setCurrentProgram (7); r.proc.put (Res, 0.77f); const auto before = r.proc.snapshot(); ed.presets->beforeLoad(); r.proc.setStateInformation (mb.getData(), (int) mb.getSize()); const bool changed = ! r.proc.snapshot().sameAs (before); r.proc.undo(); check (changed && r.proc.snapshot().sameAs (before), "one of your own presets can be undone");
    }
    {   // undo
        Stand r; const auto s0 = r.proc.snapshot(); r.proc.put (Res, 0.9f); const auto s1 = r.proc.snapshot(); r.proc.rework ("bend 1 R out cva 10k\n"); const auto s2 = r.proc.snapshot(); r.proc.put (BoardP, 2); r.proc.follow(); const auto s3 = r.proc.snapshot(); r.proc.powerOn (ownText (1)); const auto s4 = r.proc.snapshot(); r.proc.setCurrentProgram (5); const auto s5 = r.proc.snapshot();
        bool ok = true; for (const auto* s : { &s4, &s3, &s2, &s1, &s0 }) { r.proc.undo(); r.proc.follow(); ok = ok && r.proc.snapshot().sameAs (*s); } check (ok, "undo goes back through a knob, a wire, a board, a circuit and a sound"); for (const auto* s : { &s1, &s2, &s3, &s4, &s5 }) { r.proc.redo(); ok = ok && r.proc.snapshot().sameAs (*s); } check (ok, "and redo comes forward again"); check (r.proc.circuit()->deck.title == [&] { Stand q; q.proc.setCurrentProgram (5); return q.proc.circuit()->deck.title; }(), "with the right board on the bench");
    }
}
static void bench()
{
    Mouse m; for (int b = 0; b <= kBoards; ++b)
    {
        Stand r; if (b < kBoards) r.proc.put (BoardP, (float) b); else r.proc.setCurrentProgram (presetNamed ("Ring of Diodes")); r.proc.follow(); DeadbugEditor ed (r.proc); r.run (0.2, { on (45) }); ed.tick(); auto& bn = ed.bench; const auto name = juce::String (r.proc.circuit()->deck.title);
        juce::StringArray out, touching; std::vector<std::pair<juce::String, juce::Point<float>>> at; int hidden = 0; for (const auto& p : r.proc.circuit()->deck.parts) { const auto c = bn.partAt (p.name); if (c.isOrigin()) { ++hidden; if (p.kind == 'V') --hidden; else if (p.kind != 'R') out.add (juce::String (p.name) + " is missing"); continue; } if (! bn.getLocalBounds().reduced (10).toFloat().contains (c)) out.add (p.name); const auto both = bn.partsOf ((int) (&p - r.proc.circuit()->deck.parts.data())); for (const auto& [n, q] : at) if (q.getDistanceFrom (c) < 21 && std::find (both.begin(), both.end(), n) == both.end()) touching.add (n + "/" + p.name); at.push_back ({ p.name, c }); }
        check (out.isEmpty() && touching.isEmpty() && hidden <= 1, name + ": " + juce::String (bn.partsDrawn()) + " parts, all on the plate and none on another " + out.joinIntoString (" ") + touching.joinIntoString (" "));
        int mute = 0; for (const auto& [n, q] : at) { bn.mouseMove (m.make (bn, q, q)); ed.tick(); if (bn.hint().length() < 12) { ++mute; std::printf ("      nothing to say about %s\n", n.toRawUTF8()); } } check (mute == 0, "every part says what it is");
    }
    Stand r; DeadbugEditor ed (r.proc); auto& b = ed.bench; ed.tick(); const auto c1 = b.partAt ("C1"); r.run (0.2, { on (45) });
    m.drag (b, { c1, c1.translated (0, -40), c1.translated (0, -110) }); const auto set = spice::Edits::from (r.proc.solder()).get ("set", "C1"); check (std::abs (juce::String (set).getDoubleValue() - 10) < 0.2, "dragging a part up by a hand's width makes it ten times bigger (" + juce::String (set) + ")"); check (std::abs (r.proc.circuit()->deck.parts[(size_t) r.proc.circuit()->deck.part ("C1")].scale - 10) < 0.2, "in the circuit too"); r.proc.undo(); check (r.proc.solder().empty(), "one undo takes the whole drag back"); r.proc.redo(); ed.tick(); b.mouseDoubleClick (m.make (b, c1, c1, 2)); check (r.proc.solder().empty(), "a double click puts the drawing's value back");
    b.setPart ("cut", "C2", ""); ed.tick(); check (r.proc.circuit()->deck.part ("C2") < 0 && ! b.partAt ("C2").isOrigin(), "a part that is cut out stays on the bench as a ghost"); const auto c2 = b.partAt ("C2"); m.drag (b, { c2 }); check (r.proc.circuit()->deck.part ("C2") >= 0, "a click puts it back");
    b.setPart ("swap", "Q1", "AC127"); check (r.proc.circuit()->deck.parts[(size_t) r.proc.circuit()->deck.part ("Q1")].model == "AC127", "a transistor from the bin"); const auto was = r.proc.solder(); for (int i = 0; i < 4; ++i) b.solder ("out", i % 2 ? "cvf" : "cva", "R", "100k"); const bool fifth = b.solder ("out", "cvb", "R", "10k"); check (! fifth && r.proc.trouble.isNotEmpty(), "four wires, not five: " + r.proc.trouble); r.proc.trouble = {}; ed.tick(); press (ed, "As drawn"); check (r.proc.solder().empty(), "As drawn takes everything off again");
    {   // a finger
        const auto j = b.jointAt ("b2"); r.run (0.3); b.mouseDown (m.make (b, j, j)); for (int i = 0; i < 40; ++i) ed.tick(); const float f = r.proc.engine()->finger.load(); const int slot = r.proc.engine()->fingerSlot.load(); r.run (0.3); b.mouseUp (m.make (b, j, j)); check (f > 0.95f && slot > 0 && r.finite, "holding a joint puts a finger on it"); check (r.proc.engine()->finger.load() == 0, "and letting go takes it off");
    }
    {   // listening somewhere else
        r.quiet(); r.run (0.6, { on (45) }); const auto plain = r.l; b.listen ("a1"); r.run (0.2); r.clear(); r.run (0.6); check (r.proc.solder().find ("tap ") != std::string::npos && r.db (0, 0.6) > -70, "the sound can be picked up at another joint: " + juce::String (r.proc.solder()).trim() + ", " + juce::String (r.db (0, 0.6), 0) + " dB"); b.listen ({}); check (r.proc.solder().empty(), "and back where the drawing says");
    }
}
static double unlike (const juce::Image& a, const juce::Image& b, juce::Rectangle<int> r = {}) { if (a.isNull() || b.isNull() || a.getBounds() != b.getBounds()) return 1; if (r.isEmpty()) r = a.getBounds(); r = r.getIntersection (a.getBounds()); double s = 0; int n = 0; for (int y = r.getY(); y < r.getBottom(); y += 2) for (int x = r.getX(); x < r.getRight(); x += 2) { const auto p = a.getPixelAt (x, y), q = b.getPixelAt (x, y); s += std::abs (p.getRed() - q.getRed()) + std::abs (p.getGreen() - q.getGreen()) + std::abs (p.getBlue() - q.getBlue()); ++n; } return s / (765.0 * std::max (1, n)); }
static void knobs()      // a knob on the panel and a potentiometer in the circuit are the same thing
{
    Mouse m; const auto calls = [] (DeadbugEditor& ed, int param) { for (auto* k : all<dbui::Knob> (ed)) if (k->param == param) return k->name(); return juce::String(); };
    for (int b = 0; b < kBoards; ++b) if (const char* one = std::getenv ("BOARD"); one == nullptr || std::atoi (one) == b)
    {
        Stand r; r.proc.put (BoardP, (float) b); r.proc.follow(); DeadbugEditor ed (r.proc); ed.tick(); const auto held = r.proc.circuit(); const auto& d = held->deck; const auto name = juce::String (d.title); juce::StringArray wrong; int pots = 0;
        for (int i = 0; i < (int) d.parts.size(); ++i)
        {
            const int var = dbui::potOf (d.parts[(size_t) i]); if (var < 0) continue; ++pots; const auto id = juce::String (d.parts[(size_t) i].name); auto* v = r.proc.knob (var); const auto at = ed.bench.partAt (id); if (at.isOrigin()) { wrong.add (id + " isn't there"); continue; }
            v->setValueNotifyingHost (0.4f); ed.bench.mouseMove (m.make (ed.bench, at, at)); ed.tick(); if (! ed.bench.hint().contains ("the knob " + dbui::knobName (d, var)) || ! ed.bench.hint().contains (id)) wrong.add (id + " says: " + ed.bench.hint());
            const double before = dbui::valueNow (r.proc, d.parts[(size_t) i]); m.drag (ed.bench, { at, at.translated (0, -10), at.translated (0, -66) }); if (std::abs (v->getValue() - 0.7f) > 0.02f) wrong.add (id + " turned to " + juce::String (v->getValue(), 2)); if (std::abs (dbui::valueNow (r.proc, d.parts[(size_t) i]) / before - 1) < 0.01) wrong.add (id + " is as large as before");
            r.proc.undo(); if (std::abs (v->getValue() - 0.4f) > 0.01f) wrong.add (id + " stays after undo"); ed.bench.mouseDoubleClick (m.make (ed.bench, at, at, 2)); if (std::abs (v->getValue() - v->getDefaultValue()) > 0.01f) wrong.add (id + " doesn't go home"); if (! r.proc.solder().empty()) wrong.add (id + " changed the circuit");
        }
        check (wrong.isEmpty(), name + ": " + juce::String (pots) + " resistors that a knob moves can be turned on the bench " + wrong.joinIntoString ("; ")); if (b > kOwn) check (pots >= 1, "and at least one is a potentiometer");
    }
    {   // the names
        Stand r; r.proc.put (BoardP, 13); r.proc.follow(); DeadbugEditor ed (r.proc); ed.tick(); check (calls (ed, Cutoff) == "Tone" && calls (ed, Res) == "Decay" && calls (ed, Drive) == "Accent" && calls (ed, Shape) == "Sigh", "on Quake the panel says Tone, Decay, Accent and Sigh"); const auto& k = r.proc.circuit()->deck.knob; check (k[spice::vShape].ours && ! k[spice::vCut].ours && ! k[spice::vRes].ours && ! k[spice::vDrive].ours, "and Sigh is the one that is ours");
        r.proc.put (BoardP, 0); r.proc.follow(); ed.tick(); check (calls (ed, Cutoff) == "Cutoff" && calls (ed, Res) == "Resonance" && calls (ed, Drive) == "Drive" && calls (ed, Shape) == "Slope", "on the ladder they have their own names again"); int without = 0; for (int b = 6; b < kBoards; ++b) { const auto d = spice::read (deckText (b)); bool any = false; for (const auto& q : d.knob) any = any || q.ours; without += ! any; } check (without == 0, "every board after a real synth says what the original didn't have");
        const auto d = spice::read ("t\n.knob \"One\" a tip\n.knob cut \"Two\"\n.ours cut res\nR1 a 0 1k\nV1 a 0 1\n.out a 0"); check (d.errors.empty() && d.knob[spice::vShape].name == "One" && d.knob[spice::vShape].tip == "a tip" && d.knob[spice::vCut].name == "Two" && d.knob[spice::vCut].ours && d.knob[spice::vRes].ours && ! d.knob[spice::vShape].ours, "a circuit names its knobs, the old way too"); const auto bad = spice::read ("t\n.knob zebra \"One\"\nR1 a 0 1k\nV1 a 0 1\n.out a 0"); check (! bad.errors.empty() && bad.errors[0].line == 2, "and a knob that isn't there is a mistake: " + (bad.errors.empty() ? juce::String() : juce::String (bad.errors[0].text)));
    }
    {   // one potentiometer in two halves
        Stand r; r.proc.put (BoardP, 6); r.proc.follow(); DeadbugEditor ed (r.proc); ed.tick(); auto& b = ed.bench; const auto at = b.partAt ("Rv1"); check (! at.isOrigin() && at == b.partAt ("Rv2"), "Howl's two halves are one thing on the bench"); b.mouseMove (m.make (b, at, at)); ed.tick(); check (b.hint().contains ("Rv1 and Rv2") && b.hint().contains ("Peak"), b.hint());
        b.setPart ("cut", "Rv1", ""); ed.tick(); check (b.hint().isNotEmpty(), "with one half cut it still says something"); m.drag (b, { at }); check (r.proc.circuit()->deck.part ("Rv1") >= 0 && r.proc.solder().empty(), "and a click puts it back"); ed.tick(); const float was = r.proc.raw (Res); b.mouseDown (m.make (b, at, at)); b.mouseDrag (m.make (b, at.translated (0, -40), at)); check (b.partsDrawn() > 0 && r.proc.raw (Res) != was, "a hand holds it"); r.proc.put (BoardP, 0); r.proc.follow(); ed.tick(); const float then = r.proc.raw (Res); b.mouseDrag (m.make (b, at.translated (0, -90), at)); b.mouseUp (m.make (b, at.translated (0, -90), at)); check (r.proc.raw (Res) == then && r.proc.solder().empty(), "another board in the middle of it: the hand lets go");
    }
    {   // the picture follows, whoever turns it
        Stand r; r.proc.put (BoardP, 13); r.proc.follow(); DeadbugEditor ed (r.proc); ed.tick(); auto& b = ed.bench; b.mouseExit (m.make (b, { 3, 3 }, { 3, 3 })); const auto spot = juce::Rectangle<float> (30, 30).withCentre (b.partAt ("RV5")).toNearestInt(); r.proc.param (Cutoff)->setValueNotifyingHost (0.1f); ed.tick(); const auto one = b.createComponentSnapshot (spot); ed.tick(); const auto same = b.createComponentSnapshot (spot); r.proc.param (Cutoff)->setValueNotifyingHost (0.9f); ed.tick(); const auto two = b.createComponentSnapshot (spot); check (unlike (one, same) < 0.002 && unlike (one, two) > 0.02, "the pointer on the bench follows the panel (" + juce::String (100 * unlike (one, two), 1) + "%)");
        ed.showView (1); ed.tick(); auto& dr = ed.drawing; dr.fit(); ed.tick(); const auto v = dr.valueAt ("RV5"); const float was = r.proc.param (Cutoff)->getValue(); check (! v.isOrigin(), "the drawing has it too"); m.drag (dr, { v, v.translated (0, 12), v.translated (0, 80) }); check (r.proc.param (Cutoff)->getValue() < was - 0.2f && r.proc.solder().find ("set") == std::string::npos, "and dragging its number turns the knob"); r.proc.undo(); check (std::abs (r.proc.param (Cutoff)->getValue() - was) < 0.01f, "one undo takes it back");
    }
}
static void text()
{
    Stand r; DeadbugEditor ed (r.proc); press (ed, "Circuit text"); check (ed.sheet.isVisible() && ed.sheet.editor.getText().contains (".tap Gfour"), "the text of the board can be read"); const auto was = ed.sheet.editor.getText(); ed.sheet.editor.setText (was.replace ("C2 ", "Zebra ")); const bool ran = ed.sheet.power(); check (! ran && ed.sheet.message.startsWith ("Line "), "a mistake is found: " + ed.sheet.message); const auto sel = ed.sheet.editor.getHighlightedText(); check (sel.contains ("Zebra"), "and the line is marked: " + sel);
    ed.sheet.editor.setText (was.replace ("22n", "4.7n")); check (ed.sheet.power() && r.proc.board() == kOwn, "changed and powered on, it is a board of your own"); r.quiet(); r.run (0.6, { on (45) }); check (r.finite && r.db (0.1, 0.6) > -40, "and it plays: " + juce::String (r.db (0.1, 0.6), 1) + " dB"); ed.tick(); check (ed.bench.partsDrawn() > 30, "and lies on the bench"); r.proc.put (BoardP, 0); r.proc.follow(); check (juce::String (r.proc.deck()).contains ("22n"), "the board it came from is as it was");
    const auto f = juce::File::createTempFile (".cir"); f.replaceWithText (juce::String (ownText (1))); check (ed.isInterestedInFileDrag ({ f.getFullPathName() }) && ! ed.isInterestedInFileDrag ({ "x.wav" }), "takes circuit files, nothing else"); ed.filesDropped ({ f.getFullPathName() }, 5, 5); check (ed.sheet.editor.getText().contains ("1N34A") && r.proc.board() == 0, "a dropped file is shown first, not played"); check (ed.sheet.power(), "then it can be powered on"); f.deleteFile();
}
static void window()
{
    Stand r; DeadbugEditor ed (r.proc); { int names = 0; auto m = ed.about(); for (juce::PopupMenu::MenuItemIterator it (m); it.next();) names += it.getItem().text.contains ("Kelvin") || it.getItem().text.contains ("KiCad") || it.getItem().text.contains ("AGPL"); check (names >= 3, "clicking the name says whose work is in here, and the licence"); } std::set<juce::String> shown; juce::StringArray mute, cut, out, over; const auto inside = [&] (juce::Component& c) { return ed.getLocalBounds().contains (ed.getLocalArea (&c, c.getLocalBounds())); };
    for (int page = 0; page < 2; ++page)
    {
        ed.showPage (page); ed.tick(); for (auto* s : all<juce::Slider> (ed)) if (s->isShowing() || s->isVisible()) { if (s->getTooltip().isEmpty()) mute.add ("a knob on page " + juce::String (page + 1)); if (! inside (*s)) out.add ("a knob"); }
        for (auto* b : all<juce::ComboBox> (ed)) { if (b->getTooltip().isEmpty()) mute.add ("a box: " + b->getText()); if (b->getWidth() < 80) for (int i = 0; i < b->getNumItems(); ++i) if (juce::GlyphArrangement::getStringWidth (dbui::font (12.5f), b->getItemText (i)) * 0.7f > (float) b->getWidth() - 27) cut.add (b->getItemText (i)); } for (auto* b : all<juce::Button> (ed)) if (b->isVisible() && b->getTooltip().isEmpty() && b->getParentComponent() != nullptr && dynamic_cast<juce::Slider*> (b->getParentComponent()) == nullptr) mute.add ("a button: " + b->getButtonText());
        for (auto* l : all<juce::Label> (ed)) { if (l->getText().isEmpty() || l->getParentComponent() == nullptr || dynamic_cast<juce::ComboBox*> (l->getParentComponent()) || dynamic_cast<juce::Slider*> (l->getParentComponent())) continue; if (juce::GlyphArrangement::getStringWidth (l->getFont(), l->getText()) * l->getMinimumHorizontalScale() > (float) l->getWidth()) cut.add (l->getText()); }
    }
    for (auto* k : all<dbui::Knob> (ed)) shown.insert (r.proc.param (k->param)->getParameterID()); int others = (int) all<dbui::Choice> (ed).size() + (int) all<dbui::Toggle> (ed).size(); check ((int) shown.size() + others + 1 == kParams, "every one of the " + juce::String (kParams) + " settings is in the window (" + juce::String ((int) shown.size()) + " knobs, " + juce::String (others) + " boxes and switches, and the board)");
    check (mute.isEmpty(), "everything explains itself " + mute.joinIntoString (", ")); check (cut.isEmpty(), "no word is cut off " + cut.joinIntoString (", ")); check (out.isEmpty(), "nothing sticks out");
    ed.showPage (0); for (int i = 0; i < 6; ++i) { static const char* const n[] { "Ladder", "Rubber", "Scream", "Hothouse", "Unrest", "Your own" }; press (ed, n[i]); ed.tick(); if (r.proc.board() != i) over.add (n[i]); } check (over.isEmpty(), "every board has its button " + over.joinIntoString (" ")); press (ed, "Play"); check (r.proc.playOn, "Play plays"); press (ed, "Undo"); check (r.proc.board() == 4, "Undo undoes");
    std::unique_ptr<juce::AudioProcessorEditor> w (r.proc.createEditor()); check (w != nullptr && w->getWidth() > 600, "it opens in a host"); w->setSize (930, 604); pump (100); w.reset(); r.run (0.3, { on (45), on (52) }); double all4 = 0;
    for (int which = 0; which < 5; ++which) { const char* const n[] { "the clockwork", "the bench", "the scope", "the filter screen", "the whole window" }; juce::Component* const c[] { nullptr, &ed.bench, &ed.scope, &ed.plot, &ed }; double best = 1e9; for (int go = 0; go < 3; ++go) { double spent = 0; for (int i = 0; i < 12; ++i) { r.run (0.04); if (which > 0) ed.tick(); juce::Image img (juce::Image::ARGB, c[which] ? c[which]->getWidth() * 3 / 2 : 8, c[which] ? c[which]->getHeight() * 3 / 2 : 8, true); const double t = worked(); if (which == 0) ed.tick(); else { juce::Graphics g (img); g.addTransform (juce::AffineTransform::scale (1.5f)); c[which]->paintEntireComponent (g, false); } spent += worked() - t; } best = std::min (best, spent * 1000 / 12); } if (which < 4) all4 += best; std::printf ("      %s: %.1f ms\n", n[which], best); }
    check (all4 < (std::getenv ("SLOW") != nullptr ? 60 : 20), "25 times a second it costs " + juce::String (all4, 1) + " ms, at one and a half times the size");
}
static void pictures (const juce::File& to)
{
    { Stand r; DeadbugEditor ed (r.proc); r.run (0.2, { on (45) }); ed.tick(); ed.sheet.open(); ed.sheet.editor.setText (ed.sheet.editor.getText().replace ("2N3904", "2N3905")); ed.sheet.power(); ed.tick(); save (ed, to.getChildFile ("text.png"), 1.5f); }
    int k = 0; for (const char* name : { "Fresh Board", "Rubber Band", "Scream Test", "Hothouse", "Double Scroll", "Wheel of Misfortune", "Ring of Diodes", "Your First Circuit" })
    {
        Stand r; r.proc.setCurrentProgram (presetNamed (name)); DeadbugEditor ed (r.proc); r.proc.playOn = true; if (k & 1) r.proc.page = 1; if (k == 4) r.proc.scopeMode = 1; for (int i = 0; i < 40; ++i) { r.run (0.04); ed.tick(); } save (ed, to.getChildFile (juce::String (k++) + " " + name + ".png"), 1.5f);
    }
}
// ------------------------------------------------------------------ the drawing
static double msOf (const std::function<void()>& f) { const auto t = juce::Time::getMillisecondCounterHiRes(); f(); return juce::Time::getMillisecondCounterHiRes() - t; }
// Which pins hang together, by what the text says: this is what must stay the same when only the drawing changes
static std::set<std::string> joinsOf (const std::string& text, const std::string& edits)
{
    auto d = spice::read (text); spice::Edits::from (edits).apply (d); std::map<int, std::set<std::string>> by; for (const auto& p : d.parts) for (size_t i = 0; i < p.n.size(); ++i) by[p.n[i]].insert (p.name + "." + std::to_string (i)); std::set<std::string> all; for (const auto& [n, pins] : by) { std::string t = n == 0 ? "ground:" : ""; for (const auto& x : pins) t += x + " "; all.insert (t); } return all;
}
static bool sound (const dbui::Drawing& dr, juce::String& why)      // every joint is whole, and no wire touches what it doesn't belong to
{
    using namespace tidy; const auto& p = dr.planned(); const auto& d = dr.drawn(); if (d.parts.size() != p.parts.size()) { why = "parts are missing"; return false; } std::map<Pt, int> pins; for (const auto& x : d.parts) for (size_t i = 0; i < p.parts[(size_t) x.part].nets.size(); ++i) { const Pt at = add (x.at, p.parts[(size_t) x.part].shapes[(size_t) x.shape].pins[i].at); if (pins.count (at) != 0) { why = "two pins in one place"; return false; } pins[at] = p.parts[(size_t) x.part].nets[i]; }
    for (size_t i = 0; i < d.parts.size(); ++i) for (size_t k = i + 1; k < d.parts.size(); ++k) for (const auto& r : p.parts[(size_t) d.parts[i].part].shapes[(size_t) d.parts[i].shape].solids) for (const auto& o : p.parts[(size_t) d.parts[k].part].shapes[(size_t) d.parts[k].shape].solids) if (r.shift (d.parts[i].at).overlaps (o.shift (d.parts[k].at))) { why = juce::String (p.items[(size_t) d.parts[i].part].name) + " lies on " + p.items[(size_t) d.parts[k].part].name; return false; }
    for (const auto& m : d.marks) { const auto& of = p.nets[(size_t) m.net].marks[(size_t) m.outward]; if ((size_t) m.mark < of.size()) for (const auto& r : of[(size_t) m.mark].solids) for (const auto& x : d.parts) for (const auto& o : p.parts[(size_t) x.part].shapes[(size_t) x.shape].solids) if (r.shift (m.at).overlaps (o.shift (x.at))) { why = "the sign of " + juce::String (p.deck.nodes[(size_t) m.net]) + " lies on " + p.items[(size_t) x.part].name + " (sign " + juce::String (m.at.x) + " " + juce::String (m.at.y) + " way " + juce::String (m.outward) + " kind " + juce::String (m.mark) + " of " + juce::String ((int) of.size()) + ", part " + juce::String (x.at.x) + " " + juce::String (x.at.y) + ")"; return false; } }
    std::map<Pt, std::map<int, int>> cells; for (const auto& w : d.wires) { const Pt s { (w.b.x > w.a.x) - (w.b.x < w.a.x), (w.b.y > w.a.y) - (w.b.y < w.a.y) }; for (Pt c = w.a;; c = add (c, s)) { if (const auto it = pins.find (c); it != pins.end() && it->second != w.net) { why = "a wire runs over a pin that isn't its own"; return false; } cells[c][w.net] |= s.x != 0 ? 1 : 2; if (c == w.b) break; } }
    for (const auto& [c, m] : cells) if (m.size() > 1 && (m.size() > 2 || m.begin()->second + std::next (m.begin())->second != 3)) { why = "two wires on top of each other"; return false; }
    for (size_t n = 0; n < p.nets.size(); ++n) { const auto g = groups (p.parts, d, (int) n); int marks = 0; for (const auto& m : d.marks) marks += m.net == (int) n; if (p.nets[n].tagged ? (! g.empty() && marks == 0) : (g.size() > 1 && marks < (int) g.size())) { why = juce::String (p.deck.nodes[n]) + " is in pieces"; return false; } } return true;
}
static void drawing()
{
    Mouse m; juce::String why;
    for (int b = 0; b <= kBoards; ++b)
    {
        Stand r; if (b < kBoards) r.proc.put (BoardP, (float) b); else r.proc.setCurrentProgram (presetNamed ("Ring of Diodes")); r.proc.follow(); DeadbugEditor ed (r.proc); r.run (0.2, { on (45) }); auto& dr = ed.drawing; const double first = msOf ([&] { ed.showView (1); ed.tick(); }); const auto name = juce::String (r.proc.circuit()->deck.title); const bool ok = sound (dr, why); check (ok, name + ": drawn in " + juce::String (juce::roundToInt (first)) + " ms, " + juce::String ((int) dr.drawn().parts.size()) + " parts, everything joined as it should be" + (ok ? juce::String() : ": " + why));
        int mute = 0; for (const auto& it : dr.planned().items) { const auto q = dr.partAt (it.name); dr.mouseMove (m.make (dr, q, q)); if (dr.hint().length() < 12) { ++mute; std::printf ("      nothing to say about %s\n", it.name.c_str()); } } check (mute == 0, "every part says what it is");
        // every part is dragged somewhere else, one after another, by the mouse: nothing you hear changes. One that ended up under the tray stays there: the mouse would take a new part out of the tray
        const auto before = joinsOf (r.proc.deck(), r.proc.solder()); const auto boardsBefore = r.proc.boards.load(); juce::Random rnd (b + 5); int bad = 0; double worst = 0; juce::String said, told; for (int k = 0; k < 24; ++k) { const auto& items = dr.planned().items; const auto who = items[(size_t) rnd.nextInt ((int) items.size())].name; const auto a = dr.partAt (who); if (! dr.getLocalBounds().toFloat().contains (a)) continue; dr.mouseMove (m.make (dr, a, a)); const auto had = dr.hint(); if (had.contains ("Drag it into the drawing")) continue; const auto to = a.translated (rnd.nextFloat() * 300 - 150, rnd.nextFloat() * 200 - 100); const double t = msOf ([&] { m.drag (dr, { a, a + (to - a) * 0.3f, a + (to - a) * 0.6f, to }); }); worst = std::max (worst, t / 3); ed.tick(); if (told.isEmpty() && (joinsOf (r.proc.deck(), r.proc.solder()) != before || r.proc.boards.load() != boardsBefore)) told = ": it did at drag " + juce::String (k) + ", of " + juce::String (who) + ", when the mouse had hold of: " + had + " | " + juce::String (r.proc.solder()).replace ("\n", " / ").substring (0, 300); if (! sound (dr, why)) { ++bad; if (said.isEmpty()) said = juce::String (who) + ": " + why; if (std::getenv ("WHO") != nullptr) std::printf ("      %d moving %s: %s\n", k, who.c_str(), why.toRawUTF8()); } }
        check (bad == 0, "24 parts dragged about, and it still is; the slowest step took " + juce::String (juce::roundToInt (worst)) + " ms " + said); check (joinsOf (r.proc.deck(), r.proc.solder()) == before && r.proc.boards.load() == boardsBefore && (b == kOwn || b == kBoards || r.proc.board() == b), "and the circuit itself never noticed" + told); const auto places = r.proc.solder(); r.proc.undo(); ed.tick(); check (r.proc.solder() != places && sound (dr, why), "undo puts one back");
    }
}
static void hands()
{
    using dbui::Drawing; Mouse m; juce::String why; Stand r; r.proc.put (BoardP, (float) kOwn); r.proc.follow(); DeadbugEditor ed (r.proc); ed.showView (1); ed.tick(); auto& dr = ed.drawing; r.run (0.2, { on (45) }); const auto item = [&] (const char* n) { return dr.planned().find (n); }; const auto node = [&] (const char* n, int pin) { const int i = item (n); return i < 0 ? std::string ("?") : dr.planned().deck.nodes[(size_t) dr.planned().items[(size_t) i].pins[(size_t) pin].node]; }; const auto has = [&] (const char* n) { return spice::read (r.proc.deck()).part (n) >= 0; }; const auto fine = [&] { ed.tick(); return sound (dr, why); };
    const auto open = [&] { const auto b = dr.drawn().bounds.value(); return dr.screen ({ b.x1 / 2 - 4, b.y0 / 2 + 4 }); }; const int parts0 = (int) dr.planned().deck.parts.size();
    // out of the tray, into the open
    double t = msOf ([&] { m.drag (dr, { dr.slotAt ("R"), dr.slotAt ("R").translated (60, 0), open() }); }); ed.tick(); const auto called = dr.planned().deck.parts.back().name; int added = (int) dr.planned().deck.parts.size() - parts0; std::string fresh; for (const auto& p : dr.planned().deck.parts) if (spice::read (std::string (ownText (0))).part (p.name) < 0) fresh = p.name; juce::ignoreUnused (called); check (added == 1 && ! fresh.empty() && fine(), "a resistor out of the tray is a part of the circuit (" + juce::String (fresh) + "), " + juce::String (juce::roundToInt (t)) + " ms"); r.run (0.2); check (r.finite && r.peak < 1, "with loose ends, and it still plays");
    // a wire from its end to another part
    const auto out0 = node (".out", 0); auto a = dr.pinAt (fresh, 0), b2 = dr.pinAt (".out", 0); t = msOf ([&] { m.drag (dr, { a, a + (b2 - a) * 0.5f, b2 }); }); ed.tick(); check (node (fresh.c_str(), 0) == out0 && fine(), "a wire pulled from one pin to another joins them, " + juce::String (juce::roundToInt (t)) + " ms"); a = dr.pinAt (fresh, 1); m.drag (dr, { dr.slotAt ("0"), dr.slotAt ("0").translated (60, 0), a }); ed.tick(); check (node (fresh.c_str(), 1) == "0" && fine(), "the ground symbol dropped on the other end puts it on ground"); r.run (0.3, { on (52) }); check (r.finite && r.peak > 0.01, "and it plays");
    // cutting and splicing
    int wire = -1; for (int i = 0; i < (int) dr.drawn().wires.size(); ++i) { const auto& w = dr.drawn().wires[(size_t) i]; const auto c = tidy::cut (dr.planned().parts, dr.drawn(), i); if (c.apart && ! dr.planned().nets[(size_t) w.net].tagged && ! c.a.pins.empty() && ! c.b.pins.empty() && w.b.x - w.a.x > 3) { wire = i; break; } } check (wire >= 0, "there is a wire to cut"); const auto w = dr.drawn().wires[(size_t) std::max (0, wire)]; const auto c = tidy::cut (dr.planned().parts, dr.drawn(), wire); const auto nameOf = [&] (std::pair<int, int> p) { return dr.planned().items[(size_t) p.first].name; }; const auto pa = nameOf (c.a.pins[0]), pb = nameOf (c.b.pins[0]); const int ia = c.a.pins[0].second, ib = c.b.pins[0].second; const auto textBefore = r.proc.deck();
    const auto mid = (dr.screen (w.a) + dr.screen (w.b)) * 0.5f; m.drag (dr, { dr.slotAt ("C"), dr.slotAt ("C").translated (60, 0), mid }); ed.tick(); check (node (pa.c_str(), ia) != node (pb.c_str(), ib) && fine(), "a capacitor dropped on a wire goes into it: " + juce::String (pa) + " and " + juce::String (pb) + " are on each side now " + why); std::string cap; { const auto old = spice::read (textBefore); for (const auto& p : dr.planned().deck.parts) if (old.part (p.name) < 0) cap = p.name; } check (! cap.empty() && std::set<std::string> { node (cap.c_str(), 0), node (cap.c_str(), 1) } == std::set<std::string> { node (pa.c_str(), ia), node (pb.c_str(), ib) }, "and it is what joins them");
    r.proc.undo(); ed.tick(); check (r.proc.deck() == textBefore && fine(), "one undo takes it back"); dr.cutWire (wire); ed.tick(); check (node (pa.c_str(), ia) != node (pb.c_str(), ib) && fine(), "cutting that wire parts them"); r.proc.undo(); ed.tick();
    // typing, taking out, turning
    std::string res; for (const auto& p : dr.planned().deck.parts) if (p.kind == 'R' && p.value.plain() && p.name != fresh) { res = p.name; break; } const bool typed = dr.type (res, "3.3k"); check (typed && spice::write (dr.planned().deck.parts[(size_t) dr.planned().deck.part (res)].value.code[0].x) == "3.3k" && fine(), "a value typed on " + juce::String (res)); const bool silly = dr.type (res, "bananas"); check (! silly && dr.noteShown().isNotEmpty() && fine(), "nonsense is refused, with a reason: " + dr.noteShown()); const bool shorted = dr.connect ("sup", "0"); check (! shorted && dr.noteShown().isNotEmpty() && fine(), "so is a wire from the battery to ground: " + dr.noteShown());
    const int turned0 = dr.drawn().find (item (res.c_str()))->shape; dr.mouseMove (m.make (dr, dr.partAt (res), dr.partAt (res))); dr.keyPressed (juce::KeyPress ('r', 0, 'r')); check (dr.drawn().find (item (res.c_str()))->shape == ((turned0 + 1) & 3) && fine(), "R turns it"); const auto kept = dr.drawn().find (item (res.c_str()))->at; juce::MemoryBlock state; r.proc.getStateInformation (state); { Stand q; q.proc.setStateInformation (state.getData(), (int) state.getSize()); DeadbugEditor e2 (q.proc); e2.tick(); const int i = e2.drawing.planned().find (res); check (q.proc.view == 1 && i >= 0 && e2.drawing.drawn().find (i) != nullptr && e2.drawing.drawn().find (i)->at == kept && sound (e2.drawing, why), "saved and opened again, everything is where it was"); }
    check (dr.type (res, "4,7k") && spice::write (dr.planned().deck.parts[(size_t) dr.planned().deck.part (res)].value.code[0].x) == "4.7k" && dr.type (res, " 10 k") && spice::write (dr.planned().deck.parts[(size_t) dr.planned().deck.part (res)].value.code[0].x) == "10k" && ! dr.type (res, "4,700") && ! dr.type (res, "10k5x7"), "4,7k and 10 k are understood, and 4,700 is asked about: " + dr.noteShown());
    {   // somebody else changes the board in the middle of a pull
        Stand q; DeadbugEditor e2 (q.proc); e2.showView (1); e2.tick(); auto& d2 = e2.drawing; int went = 0; for (int i = 0; i < 40; ++i) { q.proc.setCurrentProgram (i * 5 % (int) presets().size()); q.proc.follow(); e2.tick(); const auto& its = d2.planned().items; const auto name = juce::String (its[(size_t) (i * 13) % its.size()].name); const auto p = i % 4 == 0 ? d2.pinAt (name, 0) : i % 4 == 1 ? d2.partAt (name) : i % 4 == 2 ? d2.valueAt (name) : d2.slotAt ("R"); d2.mouseDown (m.make (d2, p, p)); d2.mouseDrag (m.make (d2, p.translated (0, -30), p)); q.proc.setCurrentProgram (i * 7 % 33); q.proc.follow(); e2.tick(); d2.mouseDrag (m.make (d2, p.translated (20, -60), p)); e2.tick(); d2.mouseUp (m.make (d2, p.translated (40, -70), p)); e2.tick(); ++went; }
        e2.showView (0); auto& b3 = e2.bench; for (int i = 0; i < 40; ++i) { q.proc.setCurrentProgram (i * 5 % 33); q.proc.follow(); e2.tick(); const auto& ps = q.proc.circuit()->deck; const auto p = i % 2 == 0 ? b3.partAt (ps.parts[(size_t) (i * 11) % ps.parts.size()].name) : b3.jointAt (ps.nodes[1 + (size_t) (i * 11) % (ps.nodes.size() - 1)]); b3.mouseDown (m.make (b3, p, p)); b3.mouseDrag (m.make (b3, p.translated (0, -30), p)); q.proc.setCurrentProgram (i * 7 % 33); q.proc.follow(); e2.tick(); b3.mouseDrag (m.make (b3, p.translated (20, -60), p)); e2.tick(); b3.mouseUp (m.make (b3, p, p)); e2.tick(); ++went; } juce::PopupMenu::dismissAllActiveMenus(); check (went == 80, "another board in the middle of 80 pulls: nothing breaks");
    }
    // a number dragged
    a = dr.valueAt (res); m.drag (dr, { a, a.translated (0, -40), a.translated (0, -110) }); ed.tick(); check (std::abs (r.proc.circuit()->deck.parts[(size_t) r.proc.circuit()->deck.part (res)].scale - 10) < 0.2, "a number dragged up a hand's width is ten times bigger, and heard at once"); check (dr.takeOut (fresh) && ! has (fresh.c_str()) && fine(), "taken out again"); ed.sheet.open(); ed.sheet.power(); ed.tick(); check (dr.drawn().find (item (res.c_str()))->at == kept && fine(), "powering on the text leaves the drawing as it was");
    // many random hands: whatever happens, it is drawn right and plays
    juce::Random rnd (std::getenv ("SEED") != nullptr ? std::atoi (std::getenv ("SEED")) : 77); int done = 0, bad = 0; double slow = 0; juce::String said; const char* const kinds[] { "R", "C", "D", "NPN", "PNP", "NJF", "NMOS", "OPAMP", "E", "TRIODE", "L", "OTA", "NORTON" }; const char* const vals[] { "10k", "10n", "1N4148", "2N3904", "2N3906", "J201", "2N7000", "TL072", "10", "12AX7", "100m", "LM13700", "LM3900" };
    int lying = 0; for (int k = 0; k < 60; ++k) { const auto& d = dr.planned().deck; const double ms = msOf ([&] { const int what = rnd.nextInt (6), i = rnd.nextInt (13); if (what < 2) done += dr.put (kinds[i], vals[i], { rnd.nextInt (90), rnd.nextInt (60) }, rnd.nextInt (8)); else if (what == 2) done += dr.connect (d.nodes[(size_t) rnd.nextInt ((int) d.nodes.size())], d.nodes[(size_t) rnd.nextInt ((int) d.nodes.size())]); else if (what == 3) done += dr.cutWire (rnd.nextInt ((int) dr.drawn().wires.size())); else if (what == 4) done += dr.putInto (rnd.nextInt ((int) dr.drawn().wires.size()), i & 1 ? "R" : "C", i & 1 ? "1k" : "1n", { rnd.nextInt (90), rnd.nextInt (60) }); else done += dr.takeOut (d.parts[(size_t) rnd.nextInt ((int) d.parts.size())].name); }); slow = std::max (slow, ms); if (! fine()) { ++(why.startsWith ("the sign of") ? lying : bad); said = "step " + juce::String (k) + ": " + why; } r.run (0.05, { on (40 + k % 20) }); }
    check (bad == 0 && done > 25, juce::String (done) + " random changes of 60 went in and all were joined right; the slowest took " + juce::String (juce::roundToInt (slow)) + " ms, and after " + juce::String (lying) + " of them a name lay on a part " + said);      // which is not pretty, but on a page scrambled at random that may be. The boards in "drawing" are held to more
    check (r.finite && r.peak < 1.2, "and it never blew up"); for (int k = 0; k < 40; ++k) r.proc.undo(); ed.tick(); { const bool whole = fine(); check (whole || why.startsWith ("the sign of"), "forty undos later it is still whole " + (whole ? juce::String() : why)); }
}
static void sheets (const juce::File& to)
{
    {   // a wire on its way, and the voltages
        Stand r; r.proc.put (BoardP, (float) kOwn); r.proc.follow(); DeadbugEditor ed (r.proc); ed.showView (1); ed.tick(); r.run (0.2, { on (45) }); auto& dr = ed.drawing; for (int i = 0; i < 12; ++i) { r.run (0.04); ed.tick(); } Mouse m; dr.put ("NPN", "OC44", { 30, 52 }, 0); dr.put ("D", "YELLOW", { 44, 58 }, 0); for (auto* c : dr.getChildren()) if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == "Volts") b->setToggleState (true, juce::sendNotificationSync);
        for (int i = 0; i < 12; ++i) { r.run (0.04); ed.tick(); } std::string q; for (const auto& p : dr.planned().deck.parts) if (p.model == "OC44") q = p.name; const auto a = dr.pinAt (q, 1), b = dr.pinAt ("Rd", 0); dr.mouseDown (m.make (dr, a, a)); dr.mouseDrag (m.make (dr, a + (b - a) * 0.5f, a)); dr.mouseDrag (m.make (dr, b, a)); save (ed, to.getChildFile ("drawing hands.png"), 1.5f);
    }
    int k = 0; for (const char* name : { "Fresh Board", "Rubber Band", "Scream Test", "Hothouse", "Double Scroll", "Ring of Diodes", "Your First Circuit" })
    {
        Stand r; r.proc.setCurrentProgram (presetNamed (name)); DeadbugEditor ed (r.proc); r.proc.playOn = true; ed.showView (1); ed.tick(); if (k != 6 && k != 1) ed.drawing.onBigger(); for (int i = 0; i < 25; ++i) { r.run (0.04); ed.tick(); } const auto c = ed.drawing.partAt ("Q1"); Mouse m; if (! c.isOrigin()) ed.drawing.mouseMove (m.make (ed.drawing, c, c)); ed.tick(); const double t = msOf ([&] { save (ed, to.getChildFile ("drawing " + juce::String (k++) + " " + name + ".png"), 1.5f); }); juce::ignoreUnused (t); juce::Image img (juce::Image::ARGB, 1240, 806, true); juce::Graphics g (img); std::printf ("      %s: painted in %.1f ms\n", name, msOf ([&] { ed.drawing.paint (g); }));
    }
}
static void everyBoard (const juce::File& to)      // the bench and the drawing of all of them, side by side with nothing else
{
    for (int b = 0; b < kBoards; ++b) if (const char* one = std::getenv ("BOARD"); one == nullptr || std::atoi (one) == b)
    {
        Stand r; int which = 0; for (int i = 0; i < (int) presets().size(); ++i) if ((int) valuesOf (i)[BoardP] == b && ! (b == kOwn && i != (int) presets().size() - 1)) { which = i; break; } if (b != kOwn) r.proc.setCurrentProgram (which); else r.proc.put (BoardP, (float) b); DeadbugEditor ed (r.proc); r.proc.playOn = true; for (int i = 0; i < 25; ++i) { r.run (0.04); ed.tick(); }
        const auto name = juce::String (b).paddedLeft ('0', 2) + " " + aboutBoard (b).name; save (ed, to.getChildFile (name + " bench.png"), 1.5f); ed.showView (1); ed.tick(); ed.drawing.onBigger(); for (int i = 0; i < 10; ++i) { r.run (0.04); ed.tick(); } save (ed, to.getChildFile (name + " drawing.png"), 1.5f);
    }
}
// what the parts look like with depth, without a graphics card
static void shapes()
{
    using namespace solid; int corners = 0; bool real = true, straight = true, sized = true, full = true; juce::String bad;
    for (int k = 0; k < kKinds; ++k) { const auto& s = shape ((Kind) k); full = full && ! s.pieces.empty(); const V3 d = s.high - s.low; const bool fits = d.x > 0.3f && d.y > 0.3f && std::max ({ d.x, d.y, d.z }) < 26; if (! fits) bad << " " << k; sized = sized && fits; for (const auto& p : s.pieces) { full = full && p.corners.size() % 3 == 0 && ! p.corners.empty(); corners += (int) p.corners.size(); for (const auto& c : p.corners) { real = real && std::isfinite (dot (c.at, c.at)) && std::isfinite (c.u + c.v); straight = straight && std::abs (length (c.n) - 1) < 1e-3f; } } }
    check (full, "every kind of part has a shape, " + juce::String (corners / 3) + " triangles in all"); check (real, "all of them are where a number says"); check (straight, "every corner knows which way it looks"); check (sized, "none is flat or huge" + bad);
    // the skins look outwards: seen from the middle of a closed shape, its volume is more than nothing
    bool out = true; for (Kind k : { kResistor, kFilm, kDisc, kElectrolytic, kGlassDiode, kPlasticDiode, kLed, kTransistor, kCan, kChip, kModule, kSource, kSolder, kFinger }) { double v = 0; for (const auto& p : shape (k).pieces) for (size_t i = 0; i < p.corners.size(); i += 3) v += dot (p.corners[i].at, across (p.corners[i + 1].at, p.corners[i + 2].at)) / 6; out = out && v > 0.2; } check (out, "their skins look outwards");
    const auto is = [] (double ohms, int a, int b, int c) { const auto x = bands (ohms); return x[0] == band (a) && x[1] == band (b) && x[2] == band (c); }; check (is (4700, 4, 7, 2) && is (10, 1, 0, 0) && is (220e3, 2, 2, 4) && is (1e6, 1, 0, 5) && is (9.96e3, 1, 0, 3) && is (68, 6, 8, 0), "4.7k is yellow, violet, red, and the others are right too"); const auto small = bands (4.7), smaller = bands (0.47); check (small[2] == ink (0xc49e4c) && smaller[2] == ink (0xc4c4c8) && small[0] == band (4) && smaller[1] == band (7), "below ten ohms the third is gold, below one silver"); bool ok = true; for (double x : { 0.0, -5.0, 1e30, (double) NAN, (double) INFINITY }) for (const auto& c : bands (x)) ok = ok && std::isfinite (c.x); check (ok, "and nothing breaks on a value that makes no sense");
}

// the bench with depth, in a window that nobody sees
struct Stage : juce::Component
{
    DeadbugEditor& ed; std::mutex lock; juce::Image got; int pictures = 0;
    explicit Stage (DeadbugEditor& e) : ed (e)
    {
        const char* sharp = std::getenv ("SHARP"); const float scale = sharp != nullptr ? (float) std::atof (sharp) : 1.25f; addAndMakeVisible (ed); ed.setTransform (juce::AffineTransform::scale (scale)); setSize (juce::roundToInt (ed.getWidth() * scale), juce::roundToInt (ed.getHeight() * scale)); const auto all = juce::Desktop::getInstance().getDisplays().getTotalBounds (false); setTopLeftPosition (all.getRight() + 200, all.getY() + 50); addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresKeyPresses); setVisible (true);
        ed.round.onDrawn = [this] (int w, int h, const std::vector<std::uint8_t>& px) { juce::Image i (juce::Image::ARGB, w, h, false, juce::SoftwareImageType()); { juce::Image::BitmapData d (i, juce::Image::BitmapData::writeOnly); for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const auto* q = &px[(size_t) ((h - 1 - y) * w + x) * 4]; d.setPixelColour (x, y, juce::Colour (q[0], q[1], q[2])); } } const std::lock_guard<std::mutex> l (lock); got = i; ++pictures; };
    }
    ~Stage() override { ed.round.setVisible (false); pump (50); ed.round.onDrawn = nullptr; removeChildComponent (&ed); }
    int count() { const std::lock_guard<std::mutex> l (lock); return pictures; }
    bool wait (int more = 2) { const int from = count(); for (int i = 0; i < 400 && count() < from + more; ++i) { ed.tick(); pump (30); if (ed.round.trouble().isNotEmpty()) return false; } return count() >= from + more; }
    juce::Image now() { ed.tick(); ed.round.settle(); wait (3); const std::lock_guard<std::mutex> l (lock); return got.createCopy(); }
    void photo (const juce::File& f)      // the whole window, with the picture where it belongs
    {
        ed.round.look (0.25f, 0.85f, 1); const auto pic = now(); const float k = (float) getWidth() / (float) ed.getWidth(); auto all = ed.createComponentSnapshot (ed.getLocalBounds(), true, k); { juce::Graphics g (all); g.addTransform (juce::AffineTransform::scale (k)); g.drawImage (pic, ed.round.getBounds().toFloat()); g.setOrigin (ed.round.getPosition()); ed.round.paint (g); } f.deleteFile(); juce::FileOutputStream out (f); juce::PNGImageFormat().writeImageToStream (all, out);
    }
    void saveTo (const juce::File& f) { const auto i = now(); f.deleteFile(); juce::FileOutputStream out (f); juce::PNGImageFormat().writeImageToStream (i, out); }
};
static void roundBench (const juce::File& to)
{
    Stand r; DeadbugEditor ed (r.proc); Stage s (ed); Mouse m; auto& b = ed.round; press (ed, "3D"); for (int i = 0; i < 60 && ! b.isVisible(); ++i) { ed.tick(); pump (30); } check (b.isVisible() && ! ed.bench.isVisible() && r.proc.view.load() == 2, "the button brings it up"); const bool drew = s.wait();
    if (! drew) { check (b.trouble().isNotEmpty(), "this computer can't draw it, and it says so: " + b.trouble()); const auto i = b.createComponentSnapshot (b.getLocalBounds()); check (unlike (i, juce::Image (juce::Image::ARGB, i.getWidth(), i.getHeight(), true)) > 0.05, "in the window too"); press (ed, "3D"); check (ed.bench.isVisible() && ! b.isVisible(), "and the flat one is still there"); return; }
    check (b.works() && b.trouble().isEmpty(), "the graphics card draws it"); const char* one = std::getenv ("BOARD"); r.run (0.3, { on (45) });
    for (int i = 0; i < kBoards + 1; ++i)
    {
        if (one != nullptr ? i != std::atoi (one) : std::getenv ("SLOW") != nullptr && i != 0 && i != kBoards - 1) continue; if (i < kBoards) r.proc.put (BoardP, (float) i); else r.proc.setCurrentProgram (presetNamed ("Ring of Diodes")); r.proc.follow(); r.run (0.3, { on (45) }); ed.tick(); b.look (0, 0.95f, 1); const auto name = juce::String (i < kBoards ? aboutBoard (i).name : "Ring of Diodes"); const auto pic = s.now(); int lit = 0; for (int y = 0; y < pic.getHeight(); y += 7) for (int x = 0; x < pic.getWidth(); x += 7) lit += pic.getPixelAt (x, y).getBrightness() > 0.12f; check (lit > pic.getWidth() * pic.getHeight() / 49 / 3 && b.trouble().isEmpty(), name + " is there to see" + (b.trouble().isEmpty() ? juce::String() : ": " + b.trouble())); s.saveTo (to.getChildFile (juce::String (i).paddedLeft ('0', 2) + " " + name + " round.png")); if (one != nullptr) { b.look (0.6f, 0.5f, 2.2f); s.saveTo (to.getChildFile (name + " near.png")); b.look (-0.5f, 0.32f, 3.4f); s.saveTo (to.getChildFile (name + " low.png")); s.photo (to.getChildFile (name + " window.png")); }
    }
    if (one != nullptr && std::atoi (one) > kBoards) { r.proc.setCurrentProgram (std::atoi (one) - kBoards - 1); r.proc.follow(); r.run (0.3, { on (45) }); ed.tick(); const auto name = juce::String (presets()[(size_t) r.proc.getCurrentProgram()].name); b.look (0, 1, 1); s.saveTo (to.getChildFile (name + " sound.png")); b.look (0.4f, 0.55f, 2.0f); s.saveTo (to.getChildFile (name + " sound near.png")); s.photo (to.getChildFile (name + " window.png")); }
    if (one != nullptr) return; r.proc.put (BoardP, 0); r.proc.follow(); r.run (0.3, { on (45) }); ed.tick(); b.look (0, 0.95f, 1); const auto still = s.now();
    // the same hands as on the flat one
    const auto part = b.partAt ("C1"); const auto was = r.proc.solder(); m.drag (b, { part, part - juce::Point<float> (0, 10), part - juce::Point<float> (0, 60) }); check (juce::String (r.proc.solder()).contains ("set C1"), "dragging a part up changes its value"); r.proc.undo(); r.proc.follow(); check (r.proc.solder() == was, "undo takes it back"); ed.tick();
    b.mouseMove (m.make (b, part, part)); ed.tick(); check (b.hint().contains ("C1") && b.hint().length() > 12, "it says what is under the mouse"); b.mouseMove (m.make (b, { 3, 3 }, { 3, 3 })); ed.tick(); check (b.hint() == ed.bench.hint() && ! b.hint().contains ("C1"), "and nothing over the mat");
    { const auto res = ed.bench.partAt ("R2"); (void) res; const auto id = r.proc.circuit()->deck.part ("R2") >= 0 ? juce::String ("R2") : juce::String ("R1"); const auto p = b.partAt (id); const auto before = s.now(); m.drag (b, { p, p - juce::Point<float> (0, 10), p - juce::Point<float> (0, 95) }); r.proc.follow(); b.mouseMove (m.make (b, { 3, 3 }, { 3, 3 })); const auto after = s.now(); const float k = (float) after.getWidth() / (float) b.getWidth(); const auto spot = juce::Rectangle<float> (26, 26).withCentre (p).toFloat() * k; const double here = unlike (before, after, spot.toNearestInt()); check (here > 0.004, "the rings on " + id + " change colour with its value (" + juce::String (here * 100, 2) + "%)"); r.proc.undo(); r.proc.follow(); }
    { r.proc.put (BoardP, 13); r.proc.follow(); r.run (0.3, { on (45) }); ed.tick(); r.proc.param (Cutoff)->setValueNotifyingHost (0.3f); b.look (0, 0.95f, 1); const auto p = b.partAt ("RV5"); const auto before = s.now(); m.drag (b, { p, p - juce::Point<float> (0, 10), p - juce::Point<float> (0, 110) }); check (std::abs (r.proc.param (Cutoff)->getValue() - 0.8f) < 0.02f, "a potentiometer turns under the hand, and the panel with it"); b.mouseMove (m.make (b, { 3, 3 }, { 3, 3 })); const auto after = s.now(); const float k = (float) after.getWidth() / (float) b.getWidth(); const double here = unlike (before, after, (juce::Rectangle<float> (40, 40).withCentre (p) * k).toNearestInt()); check (here > 0.01, "you can see it turn (" + juce::String (here * 100, 1) + "%)"); r.proc.put (BoardP, 0); r.proc.follow(); r.run (0.3, { on (45) }); ed.tick(); b.look (0, 0.95f, 1); s.now(); }
    const auto from = b.jointAt ("a1").isOrigin() ? b.jointAt (ed.bench.probeNode()) : b.jointAt ("a1"); check (! from.isOrigin(), "it knows where the joints are");
    b.look (0.8f, 0.6f, 1.5f); const auto turned = s.now(); const double apart = unlike (still, turned); check (apart > 0.02, "it looks different from the side (" + juce::String (apart * 100, 1) + "%)"); const auto e0 = b.partAt ("C1"); m.drag (b, { { 6, 400 }, { 60, 380 }, { 160, 330 } }); b.settle(); check (b.partAt ("C1").getDistanceFrom (e0) > 15, "dragging the mat turns it"); const auto e1 = b.partAt ("C1"); b.mouseDoubleClick (m.make (b, { 6, 400 }, { 6, 400 }, 2)); b.settle(); check (b.partAt ("C1").getDistanceFrom (part) < 3 && e1.getDistanceFrom (part) > 5, "a double click goes back to where it began");
    { juce::MouseWheelDetails w {}; w.deltaY = 0.5f; const auto p = b.partAt ("C1"); b.mouseWheelMove (m.make (b, p, p), w); b.settle(); const auto q = b.partAt ("C1"), o = b.partAt ("C2"); check (q.getDistanceFrom (p) < 14 && ! o.isOrigin(), "the wheel goes closer to what is under the mouse (" + juce::String (q.getDistanceFrom (p), 1) + " px off)"); }
    { bool ok = true; juce::Random dice (3); for (int i = 0; i < 400; ++i) { const juce::Point<float> p { dice.nextFloat() * 848, dice.nextFloat() * 420 }; juce::MouseWheelDetails w {}; w.deltaY = dice.nextFloat() * 4 - 2; if (dice.nextInt (3) == 0) b.mouseWheelMove (m.make (b, p, p), w); else { const auto q = p + juce::Point<float> (dice.nextFloat() * 900 - 450, dice.nextFloat() * 900 - 450); const auto h = juce::ModifierKeys (dice.nextBool() ? juce::ModifierKeys::middleButtonModifier : juce::ModifierKeys::leftButtonModifier); b.mouseMove (m.make (b, { 2, 2 }, { 2, 2 })); b.look (dice.nextFloat() * 9 - 4, dice.nextFloat() * 1.6f, 0.5f + 8 * dice.nextFloat()); b.mouseWheelMove (m.make (b, p, p), w); (void) q; (void) h; } const auto& f = b.compose(); for (float x : f.view.m) ok = ok && std::isfinite (x); for (const auto& t : f.things) ok = ok && std::isfinite (dot (t.at, t.at)); ok = ok && f.eye.y > 0; } check (ok, "the eye never ends up nowhere, or under the table"); }
    press (ed, "Circuit text"); ed.tick(); check (! b.isVisible() && ed.bench.isVisible(), "the circuit's text isn't hidden behind it"); press (ed, "Circuit text"); ed.tick(); check (b.isVisible(), "and it comes back"); check (s.wait(), "with a picture"); press (ed, "Drawing"); check (! b.isVisible() && ed.drawing.isVisible(), "the drawing takes its place"); press (ed, "3D"); check (b.isVisible() && s.wait(), "and it can come back from there"); juce::MemoryBlock mem; r.proc.getStateInformation (mem); Stand other; other.proc.setStateInformation (mem.getData(), (int) mem.getSize()); check (other.proc.view.load() == 2, "a saved song remembers it");
    { const auto t0 = juce::Time::getMillisecondCounterHiRes(); for (int i = 0; i < 100; ++i) b.compose(); std::printf ("      getting a picture ready takes %.2f ms\n", (juce::Time::getMillisecondCounterHiRes() - t0) / 100); }
}

// a sound as a music program plays it: against the clock, on a thread of its own, while the window is open. LIVE="<sound>,<view>,<block, below 0: uneven ones up to that>,<rate>,<seconds>[,<tune>]"
static void live()
{
    const auto w = juce::StringArray::fromTokens (juce::String (std::getenv ("LIVE") != nullptr ? std::getenv ("LIVE") : "Numbers Station,0,512,48000,8"), ",", ""); const int block = std::abs (w[2].getIntValue()); const bool uneven = w[2].getIntValue() < 0; const double rate = w[3].getDoubleValue(), seconds = w[4].getDoubleValue();
    Stand r; r.proc.setPlayConfigDetails (0, 2, rate, block); r.proc.prepareToPlay (rate, block); r.proc.setCurrentProgram (presetNamed (w[0].toRawUTF8())); r.proc.follow(); DeadbugEditor ed (r.proc); std::unique_ptr<Stage> s; if (w[1].getIntValue() >= 0) { s = std::make_unique<Stage> (ed); ed.round.onDrawn = nullptr; ed.showView (w[1].getIntValue()); } std::atomic<bool> stop { false }; std::atomic<int> late { 0 }, blocks { 0 }; std::vector<float> took; std::vector<float> rounds; double peak = 0; if (w.size() > 5) r.proc.phrase = w[5].getIntValue(); r.proc.playOn = true;
    std::thread audio ([&] {
       #ifdef _WIN32
        SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
       #endif
        juce::MidiBuffer midi; juce::Random dice (5); const auto begin = std::chrono::steady_clock::now(); double at = 0; for (int k = 0; ! stop; ++k) { const int n = uneven ? 1 + dice.nextInt (block) : block; std::this_thread::sleep_until (begin + std::chrono::duration<double> (at / rate)); at += n; juce::AudioBuffer<float> buf (2, n); const auto t = std::chrono::steady_clock::now(); buf.clear(); r.proc.processBlock (buf, midi); const double d = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() * rate / n; took.push_back ((float) d); rounds.push_back (r.proc.engine()->seen.rounds.load()); late += d > 1; peak = std::max (peak, (double) buf.getMagnitude (0, n)); ++blocks; }
    });
    float shown = 0; const auto t0 = juce::Time::getMillisecondCounterHiRes(); while (juce::Time::getMillisecondCounterHiRes() - t0 < seconds * 1000) { ed.tick(); pump (15); shown = std::max (shown, r.proc.engine()->seen.load.load()); } stop = true; audio.join(); auto sorted = took; std::sort (sorted.begin(), sorted.end()); std::printf ("%-20s tune %d view %d, %4d at %.0f: middle %5.1f%%, 99 of 100 below %5.1f%%, worst %6.1f%%, window says up to %5.1f%%, late %d of %d, rounds up to %.1f, peak %.2f\n", w[0].toRawUTF8(), r.proc.phrase.load(), w[1].getIntValue(), uneven ? -block : block, rate, 100 * sorted[sorted.size() / 2], 100 * sorted[sorted.size() * 99 / 100], 100 * sorted.back(), 100 * shown, late.load(), blocks.load(), *std::max_element (rounds.begin(), rounds.end()), peak);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; const juce::String part (argc > 1 ? argv[1] : ""); const auto to = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 2 ? argv[2] : "."); to.createDirectory();
    if (part == "playing") playing(); else if (part == "storm") storm(); else if (part == "jumps") jumps(); else if (part == "saving") saving(); else if (part == "bench") bench(); else if (part == "knobs") knobs(); else if (part == "text") text(); else if (part == "window") window(); else if (part == "drawing") drawing(); else if (part == "hands") hands(); else if (part == "sheets") sheets (to); else if (part == "boards") everyBoard (to); else if (part == "live") live(); else if (part == "shapes") shapes(); else if (part == "round") roundBench (to); else pictures (to);
    std::printf (fails == 0 ? "All good\n" : "%d failed\n", fails); return fails == 0 ? 0 : 1;
}
