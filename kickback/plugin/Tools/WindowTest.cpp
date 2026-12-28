// SPDX-License-Identifier: AGPL-3.0-or-later
// Offline check of the whole plugin: a pretend host and mouse, patterns, saving, undo, soldering, and pictures of the window.
// Usage: WindowTest <part> [<folder>] [<drums or numbers>]   parts: beat, saving, steps, solder, across, outputs, export, storm, circuits, pictures, drawings, round, kits
#include "../Source/PluginEditor.h"
#include <set>
#include <thread>
using namespace kb;

struct Head : juce::AudioPlayHead { double bpm = 120, ppq = 0; bool playing = false; juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); return i; } };
static const double sr = 48000.0; static int fails = 0;
static void check (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); std::fflush (stdout); fails += ok ? 0 : 1; }
static void pump (int ms = 40) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static double now() { return juce::Time::getMillisecondCounterHiRes(); }
struct Stand
{
    std::unique_ptr<KickbackProcessor> own { std::make_unique<KickbackProcessor>() }; KickbackProcessor& proc { *own }; Head head; bool finite = true; double peak = 0; std::vector<float> l, r; int block = 256;
    Stand() { if (proc.engine() == nullptr) { std::printf ("FAIL  there is no engine on this processor, so there is nothing to check\n"); std::exit (1); } proc.setPlayHead (&head); proc.setPlayConfigDetails (0, 2, sr, 256); proc.prepareToPlay (sr, 256); }
    void run (double seconds, std::vector<juce::MidiMessage> in = {})
    {
        juce::AudioBuffer<float> buf (proc.getTotalNumOutputChannels(), block); for (int left = (int) (seconds * sr / block + 0.999); left > 0; --left)
        {
            buf.clear(); juce::MidiBuffer midi; for (auto& m : in) midi.addEvent (m, 0); in.clear(); proc.processBlock (buf, midi); for (int i = 0; i < block; ++i) { const float a = buf.getSample (0, i), b = buf.getSample (1, i); finite = finite && std::isfinite (a) && std::isfinite (b); l.push_back (a); r.push_back (b); }
            peak = std::max (peak, (double) buf.getMagnitude (0, block)); if (head.playing) head.ppq += block / sr * head.bpm / 60;
        }
    }
    void clear() { l.clear(); r.clear(); peak = 0; }
    void quiet() { proc.playOn = false; head.playing = false; proc.panicRequest = true; run (0.1); clear(); }
    double db (double from, double to) const { const auto a = (size_t) (from * sr), b = std::min (l.size(), (size_t) (to * sr)); double s = 0; for (size_t i = a; i < b; ++i) s += 0.5 * (l[i] * l[i] + r[i] * r[i]); return 10 * std::log10 (s / (double) std::max<size_t> (1, b - std::min (a, b)) + 1e-12); }
    void dry() { proc.put (Room, 0); proc.put (Echo, 0); }
};
struct Mouse
{
    static juce::MouseEvent make (juce::Component& c, juce::Point<float> p, juce::Point<float> down, juce::ModifierKeys m = juce::ModifierKeys::leftButtonModifier, int clicks = 1) { const auto t = juce::Time::getCurrentTime(); return { juce::Desktop::getInstance().getMainMouseSource(), p, m, juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, &c, &c, t, down, t, clicks, p.getDistanceFrom (down) > 3 }; }
    static void drag (juce::Component& c, std::vector<juce::Point<float>> way, juce::ModifierKeys m = juce::ModifierKeys::leftButtonModifier) { c.mouseDown (make (c, way[0], way[0], m)); for (size_t i = 1; i < way.size(); ++i) c.mouseDrag (make (c, way[i], way[0], m)); c.mouseUp (make (c, way.back(), way[0], m)); }
};
template <class T> static std::vector<T*> all (juce::Component& c) { std::vector<T*> v; if (auto* t = dynamic_cast<T*> (&c)) v.push_back (t); for (auto* k : c.getChildren()) for (auto* t : all<T> (*k)) v.push_back (t); return v; }
static void write (const juce::Image& img, const juce::File& f) { f.deleteFile(); juce::FileOutputStream out (f); juce::PNGImageFormat().writeImageToStream (img, out); }
static void save (juce::Component& c, const juce::File& f, float scale = 1.5f) { write (c.createComponentSnapshot (c.getLocalBounds(), true, scale), f); }

static void beat()
{
    // where the hits are, in a host that plays, in blocks of every size: the same samples
    std::vector<std::vector<float>> got; for (int block : { 64, 256, 777 }) { Stand s; s.proc.put (Volume, -6); s.dry(); s.proc.patterns().read (0, "length 16\nbd X..x..x...x.x...\ncl ..x..x....x..x..\nlc x...x.x.....x.xx\nlc@7 +5\ncl@6 x3");      // drums without hiss: hiss is never the same twice
 s.run (0.05); s.clear(); s.block = block; s.proc.setPlayConfigDetails (0, 2, sr, 1024); s.head.playing = true; s.run (2.2); got.push_back (s.l); }
    for (size_t k = 1; k < got.size(); ++k) { double d = 0, e = 0; for (size_t i = 0; i < 96000; ++i) { d += std::pow (got[k][i] - got[0][i], 2.0); e += std::pow (got[0][i], 2.0); } check (e > 1 && d < e * 0.02, "blocks of " + juce::String (k == 1 ? 256 : 777) + " sound like blocks of 64: what differs is " + juce::String (10 * std::log10 (d / e + 1e-12), 1) + " dB under it"); }
    {   // one rim shot on step 5, at 120 to the minute: half a second in
        Stand s; s.dry(); auto& p = s.proc.patterns(); p.clear (0); p.set (0, 5, 4, { 2, 0, 1, 4 }); s.run (0.05); s.clear(); s.head.playing = true; s.run (1); size_t at = 0; while (at < s.l.size() && std::abs (s.l[at]) < 0.02f) ++at; check (std::abs ((double) at / sr - 0.5) < 0.0025, "a hit on the second beat comes after " + juce::String (at * 1000.0 / sr, 2) + " ms, 500 and a little delay expected"); check (s.proc.getLatencySamples() == 24, "and the host is told about 24 samples of it");
    }
    {   // stopped and started again somewhere else
        Stand s; s.dry(); s.head.playing = true; s.head.ppq = 3.99; s.run (0.5); check (s.finite && s.peak > 0.05, "starting in the middle of a bar plays"); s.head.playing = false; s.clear(); s.run (6); s.clear(); s.run (0.5); check (s.db (0, 0.5) < -90, "and it falls silent when the host stops: " + juce::String (s.db (0, 0.5), 1) + " dB"); check (! s.proc.engine()->sounding(), "with every circuit switched off"); }
    {   // the Play button, and keys in all three ways
        Stand s; s.proc.playOn = true; s.run (1); check (s.peak > 0.05, "Play plays"); s.quiet(); s.run (3); s.clear(); for (int mode = 0; mode < 3; ++mode) { s.proc.put (KeysP, (float) mode); const int note = mode == 0 ? 38 : mode == 1 ? 37 : 60; const unsigned was = s.proc.engine()->seen.hits[mode == 2 ? 0 : 1].load(); s.run (0.3, { juce::MidiMessage::noteOn (1, note, 0.8f) }); check (s.proc.engine()->seen.hits[mode == 2 ? 0 : 1].load() == was + 1 && s.peak > 0.02, "keys, way " + juce::String (mode + 1) + ": the right drum answers"); s.quiet(); }
        double last = -99; for (float v : { 0.2f, 0.5f, 0.8f, 1.f }) { s.quiet(); s.run (0.4, { juce::MidiMessage::noteOn (1, 60, v) }); const double d = s.db (0, 0.4); check (d > last + 0.3, "harder is louder: velocity " + juce::String (juce::roundToInt (v * 127)) + " gives " + juce::String (d, 1) + " dB"); last = d; }
    }
    {   // recording: a key a little late lands on its step, a little early on the next one and isn't heard twice
        Stand s; s.dry(); s.proc.patterns().clear (0); s.proc.recording = true; s.head.playing = true; s.head.ppq = 0; s.run (0.27); s.run (0.001, { juce::MidiMessage::noteOn (1, 37, 0.8f) }); check (s.proc.patterns().get (0, 5, 2).hit == 2, "a key played 20 ms late is written on its step"); const unsigned h = s.proc.engine()->seen.hits[5].load(); s.run (0.085); s.run (0.001, { juce::MidiMessage::noteOn (1, 37, 0.8f) }); s.run (0.1); check (s.proc.patterns().get (0, 5, 3).hit == 2 && s.proc.engine()->seen.hits[5].load() == h + 1, "a key played early is written on the next one, and heard once"); }
}
static void saving()
{
    juce::MemoryBlock state; juce::String first; { Stand s; s.proc.setCurrentProgram (3); s.proc.choose (1); check (s.proc.rework ("set r1 1.5"), "a part turned by hand: " + s.proc.trouble); const auto& d = s.proc.circuit()->deck; check (s.proc.join (0, "out", 1, d.nodes[2], 1e4) , "a wire between two drums: " + s.proc.trouble); s.proc.patterns().set (6, 3, 9, { 3, -5, 3, 2 }); s.proc.patterns().length[6] = 27; s.proc.put (at (4, Tune), -7); s.proc.keepPatterns = true; s.proc.getStateInformation (state); first = state.toBase64Encoding(); }
    Stand t; t.proc.setStateInformation (state.getData(), (int) state.getSize()); juce::MemoryBlock again; t.proc.getStateInformation (again); check (again.toBase64Encoding() == first, "what is saved comes back the same, to the last letter"); check (t.proc.patterns().get (6, 3, 9) == Step { 3, -5, 3, 2 } && t.proc.patterns().length[6] == 27, "steps and lengths too"); { const float tune = t.proc.raw (at (4, Tune)); check (t.proc.across().size() == 1 && t.proc.touched (1) && t.proc.board() == 1 && std::abs (tune + 7) < 1e-4f, "wires, solder and knobs too: " + juce::String ((int) t.proc.across().size()) + " wire, drum " + juce::String (t.proc.board()) + (t.proc.touched (1) ? " soldered" : " as it came") + ", -7 semitones off by " + juce::String (tune + 7, 9)); } t.proc.playOn = true; t.run (1); check (t.finite && t.peak > 0.02, "and it plays");
    // undo
    Stand u; u.proc.setCurrentProgram (2); const auto a = u.proc.snapshot(); u.proc.put (Supply, 0.6f); u.proc.rework ("cut r3"); u.proc.pushUndo(); u.proc.patterns().clear (0); int n = 0; while (u.proc.canUndo() && ! u.proc.snapshot().sameAs (a) && n < 9) { u.proc.undo(); ++n; } check (n == 3 && u.proc.snapshot().sameAs (a), "three things done, three steps back"); while (u.proc.canRedo()) u.proc.redo(); check (u.proc.patterns().text (0) == "length 16\n" && u.proc.solder() == "cut r3", "and forward again");
    // rubbish
    Stand v; const char* const bad = "<PARAMS solder_bd=\"set zzz 4&#10;bend 1 nowhere bt 10k\" deck_sd=\"this is not a circuit\" wires=\"bd.q sd.zz 10k&#10;xx\" pattern_A=\"length 9999&#10;bd@77 +99 x9\"/>"; juce::MemoryBlock m; if (auto xml = juce::parseXML (juce::String (bad).replace ("PARAMS", v.proc.apvts.state.getType().toString()))) juce::AudioProcessor::copyXmlToBinary (*xml, m); v.proc.setStateInformation (m.getData(), (int) m.getSize()); v.proc.playOn = true; v.run (1); check (v.finite, "a damaged song doesn't break it"); int alive = 0; for (int d = 0; d < kDrums; ++d) alive += v.proc.engine()->circuit (d) != nullptr; check (alive == kDrums, "and all sixteen drums are there: " + juce::String (alive)); v.quiet(); v.run (0.3, { juce::MidiMessage::noteOn (1, 38, 0.8f) }); check (v.peak > 0.02, "the damaged one plays its own circuit");
}
static void steps()
{
    Stand s; KickbackEditor ed (s.proc); auto& g = ed.grid; auto& p = s.proc.patterns(); p.clear (0); pump (80); const auto mid = [&] (int d, int i) { return g.cell (d, i).getCentre(); }; const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    Mouse::drag (g, { mid (3, 4) }); check (p.get (0, 3, 4).hit == 2, "a click puts a hit there"); Mouse::drag (g, { mid (3, 4) }); check (p.get (0, 3, 4).hit == 0, "another takes it away"); Mouse::drag (g, { mid (7, 0), mid (7, 9) }); int n = 0; for (int i = 0; i < 16; ++i) n += p.get (0, 7, i).hit == 2; check (n == 10, "dragging fills a row, however fast: " + juce::String (n)); Mouse::drag (g, { mid (1, 4) }, left.withFlags (juce::ModifierKeys::shiftModifier)); check (p.get (0, 1, 4).hit == 3, "Shift gives an accent"); Mouse::drag (g, { mid (1, 6) }, left.withFlags (juce::ModifierKeys::altModifier)); check (p.get (0, 1, 6).hit == 1, "Alt a soft one");
    juce::MouseWheelDetails w {}; w.deltaY = 0.3f; const auto e = Mouse::make (g, mid (1, 4), mid (1, 4)); for (int i = 0; i < 3; ++i) g.mouseWheelMove (e, w); check (p.get (0, 1, 4).tune == 3, "the wheel tunes it"); s.proc.undo(); check (p.get (0, 1, 4).tune == 0, "and one step back undoes all of that"); Mouse::drag (g, { g.pad (9).getCentre() }); check (s.proc.board() == 9, "a click on a name brings its circuit"); pump (80); check (ed.bench.partsDrawn() > 90, "with all its parts: " + juce::String (ed.bench.partsDrawn()));
    Mouse::drag (g, { g.mute (2).getCentre() }); check (s.proc.raw (at (2, Mute)) == 1, "M silences"); Mouse::drag (g, { g.mute (5).getCentre() }, left.withFlags (juce::ModifierKeys::shiftModifier)); n = 0; for (int d = 0; d < kDrums; ++d) n += s.proc.raw (at (d, Mute)) > 0.5f; check (n == 15 && s.proc.raw (at (5, Mute)) == 0, "Shift leaves one alone"); Mouse::drag (g, { g.mute (5).getCentre() }, left.withFlags (juce::ModifierKeys::shiftModifier)); n = 0; for (int d = 0; d < kDrums; ++d) n += s.proc.raw (at (d, Mute)) > 0.5f; check (n == 0, "and again brings them all back");
    // as notes
    s.proc.setCurrentProgram (0); const auto f = kbui::DragOut (s.proc).write(); juce::FileInputStream in (f); juce::MidiFile m; check (in.openedOk() && m.readFrom (in) && m.getNumTracks() == 1, "the pattern as a file: " + f.getFileName()); int notes = 0, hits = 0; if (m.getNumTracks() > 0) for (const auto* x : *m.getTrack (0)) notes += x->message.isNoteOn(); for (int d = 0; d < kDrums; ++d) for (int i = 0; i < p.length[0]; ++i) if (const auto x = p.get (0, d, i); x.hit > 0) hits += x.rolls; check (notes == hits && notes > 10, juce::String (notes) + " notes for " + juce::String (hits) + " hits"); check (std::abs (m.getLastTimestamp() - 4 * 960) < 1, "and exactly one bar long");
    // a kit that leaves the patterns alone
    s.proc.keepPatterns = true; const auto was = p.text (0); s.proc.setCurrentProgram (5); check (p.text (0) == was, "Keep these: another kit, the same beat"); s.proc.keepPatterns = false; s.proc.setCurrentProgram (5); check (p.text (0) != was, "otherwise it brings its own");
}
static void solder()
{
    Stand s; KickbackEditor ed (s.proc); for (int d = 0; d < kDrums; ++d)
    {
        s.proc.choose (d); pump (60); const auto c = s.proc.circuit(); if (c == nullptr) { check (false, "no circuit"); continue; } int ok = 0, tried = 0; juce::String no; for (const auto& p : c->deck.parts) if (p.kind == 'R' && p.value.code.size() == 1 && tried < 3) { ++tried; const auto n = p.name; if (s.proc.rework ("set " + n + " 3")) ++ok; else no << n << ": " << s.proc.trouble << " "; }
        for (const auto& p : c->deck.parts) if (p.kind == 'Q') { ++tried; if (s.proc.rework ("swap " + p.name + (c->deck.model (p.model) != nullptr && c->deck.model (p.model)->type == "PNP" ? " AC128" : " AC127"))) ++ok; else no << p.name << ": " << s.proc.trouble << " "; break; } for (const auto& p : c->deck.parts) if (p.kind == 'C') { ++tried; if (s.proc.rework ("cut " + p.name)) ++ok; else no << p.name << ": " << s.proc.trouble << " "; break; }
        s.proc.asDrawn(); s.clear(); s.proc.tap (d); s.run (0.35); const double plain = s.db (0, 0.3); s.quiet(); check (ok == tried && s.finite && plain > -70, juce::String (drum (d).name) + ": " + juce::String (ok) + " of " + juce::String (tried) + " changes work, as it came it plays at " + juce::String (plain, 1) + " dB " + no);
    }
    s.proc.choose (0); const auto t = s.proc.deck(); check (s.proc.powerOn (t) && ! s.proc.isOwn(), "its own text powers on and is still the original"); check (! s.proc.powerOn ("R99 nowhere\n" + t), "a bad line is refused: " + s.proc.trouble); auto u = juce::String (t); u = u.replaceFirstOccurrenceOf (".end", "Rnew bt 0 100k\n.end"); check (s.proc.powerOn (u.toStdString()) && s.proc.isOwn(), "a new part makes it one of its own: " + s.proc.trouble); s.proc.asDrawn(); check (! s.proc.isOwn(), "As drawn brings the original back");
}
static void across()
{
    Stand s; s.dry(); KickbackEditor ed (s.proc); pump (60); const auto tail = [&] { s.quiet(); s.run (0.3); s.clear(); s.run (0.5, { juce::MidiMessage::noteOn (1, 36, 0.8f) }); return s.l; }; const auto alone = tail(); const auto d0 = s.proc.circuit()->deck; s.proc.choose (1); const auto d1 = s.proc.circuit()->deck; juce::String names; for (const auto& n : d0.nodes) names << n << " "; std::printf ("      bass drum joints: %s\n", names.toRawUTF8()); names.clear(); for (const auto& n : d1.nodes) names << n << " "; std::printf ("      snare joints: %s\n", names.toRawUTF8());
    check (s.proc.join (0, "bt", 11, "t", 6.8e4), "a wire from the bass drum to the low conga: " + s.proc.trouble); pump (60); const auto wired = tail(); double d = 0, e = 0; for (size_t i = 0; i < 20000; ++i) { d += std::pow (wired[i] - alone[i], 2.0); e += std::pow (alone[i], 2.0); } check (d > e * 1e-2 && s.finite, "is heard: what changes is " + juce::String (10 * std::log10 (d / e), 1) + " dB under the drum"); check (s.proc.engine()->seen.smoke.load() == 0, "and nothing burns"); juce::PopupMenu m; s.proc.choose (0); pump (60); ed.more (m, "bt"); check (m.getNumItems() >= 2, "the joint's menu knows about it"); s.proc.choose (1); s.proc.unjoin (0); pump (60); const auto after = tail(); d = 0; for (size_t i = 0; i < 20000; ++i) d += std::pow (after[i] - alone[i], 2.0); check (d < e * 1e-3, "taken out, it is as before");
    ed.carryDrum = 0; ed.carryJoint = "bt"; juce::PopupMenu n; ed.more (n, "bell1"); check (n.getNumItems() >= 2, "a wire in the hand can be soldered here"); int made = 0; for (int i = 0; i < 6; ++i) made += s.proc.join (0, "bt", 2 + i, "0", 1e4) ? 1 : 0; std::printf ("      %d of 6 wires from one drum\n", made); check (made <= 4, "no more than four from one drum");
}
static void outputs()
{
    Stand s; s.dry(); for (int i = 1; i <= kDrums; ++i) s.proc.enableAllBuses(); check (s.proc.getBusCount (false) == 17 && s.proc.getTotalNumOutputChannels() == 34, "seventeen outputs: " + juce::String (s.proc.getTotalNumOutputChannels()) + " channels"); s.proc.put (OutsP, 1); s.proc.prepareToPlay (sr, 256); juce::AudioBuffer<float> b (34, 256); std::array<float, 17> peak {}; juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 38, 0.8f), 0); for (int k = 0; k < 60; ++k) { b.clear(); s.proc.processBlock (b, m); m.clear(); for (int o = 0; o < 17; ++o) peak[(size_t) o] = std::max (peak[(size_t) o], b.getMagnitude (o * 2, 0, 256)); }
    int loud = 0; for (float x : peak) loud += x > 0.01f; check (loud == 1 && peak[2] > 0.02f, "the snare comes out of its own output only: " + juce::String (peak[2], 2) + ", main " + juce::String (peak[0], 4));
}
static void exporting()
{
    // an export: no window, no pauses, the same sound
    Stand a, b; for (auto* s : { &a, &b }) { s->proc.setCurrentProgram (3); s->run (0.05); s->clear(); } b.proc.setNonRealtime (true); a.head.playing = b.head.playing = true; a.run (2); b.run (2); double d = 0, e = 0; for (size_t i = 0; i < a.l.size(); ++i) { d += std::pow (a.l[i] - b.l[i], 2.0); e += std::pow (a.l[i], 2.0); } check (d <= e * 1e-9, "an export sounds the same as playing: " + juce::String (10 * std::log10 (d / e + 1e-15), 1) + " dB");
    Stand c; c.proc.setNonRealtime (true); c.head.playing = true; c.run (0.5); c.proc.setCurrentProgram (12); c.run (0.5); check (c.finite && c.peak > 0.02, "another kit in the middle of one is fine");
}
static void storm()
{
    // everything at once: audio on a thread of its own, knobs, kits, solder and steps from here
    Stand s; KickbackEditor ed (s.proc); s.proc.playOn = true; std::atomic<bool> stop { false }, bad { false }; std::atomic<int> blocks { 0 }; std::atomic<float> top { 0 }; std::thread t ([&] { juce::AudioBuffer<float> b (2, 256); while (! stop) { juce::MidiBuffer m; { const juce::ScopedLock l (s.proc.getCallbackLock()); s.proc.processBlock (b, m); } const float p = b.getMagnitude (0, 256); if (! std::isfinite (p)) bad = true; top = std::max (top.load(), p); ++blocks; std::this_thread::sleep_for (std::chrono::milliseconds (2)); } });
    juce::Random r (5); const double end = now() + 25000; int did = 0; while (now() < end) { ++did; const int d = r.nextInt (kDrums); switch (r.nextInt (12)) { case 0: s.proc.setCurrentProgram (r.nextInt ((int) kits().size())); break; case 1: case 2: s.proc.choose (d); break; case 3: { const auto c = s.proc.circuit(); const auto& p = c->deck.parts[(size_t) r.nextInt ((int) c->deck.parts.size())]; s.proc.rework ((r.nextBool() ? "cut " + p.name : "set " + p.name + " " + juce::String (std::pow (10.f, r.nextFloat() * 4 - 2)).toStdString())); break; } case 4: s.proc.undo(); break; case 5: s.proc.redo(); break; case 6: ed.showView (r.nextInt (2)); break; case 7: s.proc.put (PedalP, (float) r.nextInt (5)); break; case 8: s.proc.put (Quality, (float) r.nextInt (2)); break; case 9: { const auto c = s.proc.engine()->circuit (d); const int o = (d + 1 + r.nextInt (15)) % kDrums; const auto c2 = s.proc.engine()->circuit (o); if (s.proc.across().size() > 5) s.proc.unjoin (0); else s.proc.join (d, c->deck.nodes[(size_t) (1 + r.nextInt ((int) c->deck.nodes.size() - 1))], o, c2->deck.nodes[(size_t) (1 + r.nextInt ((int) c2->deck.nodes.size() - 1))], 1e4); break; } default: { const int p = r.nextInt (kParams); if (p != Volume) s.proc.param (p)->setValueNotifyingHost (r.nextFloat()); } } pump (30); }
    stop = true; t.join(); check (! bad, juce::String (did) + " wild things during " + juce::String (blocks.load()) + " blocks: real numbers only, peak " + juce::String (top.load(), 2) + ", " + juce::String (s.proc.engine()->seen.smoke.load()) + " burnt out and replaced"); s.proc.setCurrentProgram (0); s.proc.playOn = true; pump (100); s.clear(); s.run (0.3); s.clear(); s.run (2); check (s.finite && s.db (0, 2) > -40, "and afterwards it plays the first kit: " + juce::String (s.db (0, 2), 1) + " dB");
}
// the TR-606's and the TR-909's circuits: chosen, undone, saved, soldered on, and each of them plays
static void whose()
{
    Stand s; s.dry(); KickbackEditor ed (s.proc); int all = 0, good = 0; juce::String no; const auto loud = [&] (int d) { s.quiet(); s.clear(); s.proc.tap (d); s.run (0.35); const double x = s.db (0, 0.3); s.quiet(); return x; };
    for (int d = 0; d < kDrums; ++d) for (size_t k = 1; k < circuits (d).size(); ++k) { ++all; s.proc.choose (d); s.proc.put (at (d, Decay), 0.9f); const auto to = "@" + std::string (circuits (d)[k].id); s.proc.use (to); pump (60); const auto c = s.proc.circuit(); const double db = loud (d); if (c != nullptr && c->deck.title.find (circuits (d)[k].name) != std::string::npos && s.proc.which() == to && ! s.proc.isOwn() && ! s.proc.touched (d) && std::abs (s.proc.raw (at (d, Decay)) - 0.5f) < 1e-3 && db > -70 && s.finite) ++good; else no << planOf (d, to) << " " << db << " dB, "; }
    check (all == 14 && good == all, juce::String (good) + " of " + juce::String (all) + " play when they are chosen " + no); s.proc.choose (0); const auto here = [&] { const auto c = s.proc.circuit(); return c != nullptr ? c->deck.title : std::string(); }; check (here().find ("TR-909") != std::string::npos, "the bass drum has the last one chosen: " + here());
    s.proc.use ("@606"); s.proc.put (at (0, Decay), 0.9f); s.proc.use ("@909"); s.proc.undo(); pump (60); check (s.proc.which() == "@606" && here().find ("TR-606") != std::string::npos && std::abs (s.proc.raw (at (0, Decay)) - 0.9f) < 1e-3, "one step back is the one before it, and its knobs: " + juce::String (here()) + ", Decay " + juce::String (s.proc.raw (at (0, Decay)), 3)); s.proc.redo(); pump (60); check (s.proc.which() == "@909", "and forward again");
    check (s.proc.rework ("set R17 2") || s.proc.rework ("set R9 2"), "it can be soldered on: " + s.proc.trouble); juce::MemoryBlock m; s.proc.getStateInformation (m); { Stand t; t.proc.setStateInformation (m.getData(), (int) m.getSize()); t.run (0.1); const auto c = t.proc.engine()->circuit (0); check (t.proc.which() == "@909" && t.proc.touched (0) && c != nullptr && c->deck.title.find ("TR-909") != std::string::npos, "a song remembers it, and what was soldered"); }
    s.proc.asDrawn(); check (s.proc.which() == "@909" && ! s.proc.touched (0), "As drawn takes the solder off and keeps the circuit"); const auto text = s.proc.deck(); check (s.proc.powerOn (text) && s.proc.which() == "@909", "its own text is still the original"); s.proc.use ({}); pump (60); check (here() == "Bass Drum" && s.proc.which().empty(), "and back to where it began: " + here());
    check (s.proc.join (0, "bt", 11, "t", 6.8e4) && s.proc.across().size() == 1, "a wire to a joint"); s.proc.use ("@606"); check (s.proc.across().empty(), "that the other circuit doesn't have goes with the circuit"); s.proc.undo(); check (s.proc.across().size() == 1, "and comes back with it");
    for (int i = 17; i < 20; ++i) { s.proc.setCurrentProgram (i); pump (30); int have = 0; for (int d = 0; d < kDrums; ++d) if (const auto c = s.proc.engine()->circuit (d)) have += c->deck.title.find ("TR-") != std::string::npos; s.proc.playOn = true; s.clear(); s.run (2); s.proc.playOn = false; check (have == (int) kits()[(size_t) i].circuits.size() && s.finite && s.peak > 0.1, juce::String (kits()[(size_t) i].name) + ": " + juce::String (have) + " other circuits, and it plays"); s.quiet(); } s.proc.setCurrentProgram (0); pump (30); check (here() == "Bass Drum", "the next kit has its own again");
}

// "bd9" is the bass drum with the TR-909's circuit
static void pictures (const juce::File& folder, int view, const juce::StringArray& which)
{
    { Stand s; KickbackEditor ed (s.proc); for (int d = 0; d < kDrums; ++d) for (const auto& c : circuits (d)) { const auto to = c.id[0] == '8' ? std::string() : "@" + std::string (c.id); const auto plan = planOf (d, to); if (to.empty() || ! which.contains (juce::String (plan))) continue; s.proc.view = view; s.proc.choose (d); s.proc.use (to); pump (60); ed.tick(); s.proc.tap (d); s.run (0.2); for (int i = 0; i < 5; ++i) { s.run (0.03); ed.tick(); } save (ed, folder.getChildFile (juce::String (view == 1 ? "drawing_" : "bench_") + juce::String (plan) + ".png")); } }
    Stand s; KickbackEditor ed (s.proc); for (int d = 0; d < kDrums; ++d)
    {
        if (! which.isEmpty() && ! which.contains (drum (d).id)) continue; s.proc.view = view; s.proc.choose (d); ed.tick(); s.proc.tap (d); s.run (0.2); const double t0 = now(); ed.tick(); const double t1 = now(); for (int i = 0; i < 4; ++i) { s.run (0.03); ed.tick(); } const auto f = folder.getChildFile (juce::String (view == 1 ? "drawing_" : "bench_") + drum (d).id + ".png"); const double t2 = now(); save (ed, f); std::printf ("%s: first %.0f ms, then a picture of all of it %.0f ms\n", drum (d).id, t1 - t0, now() - t2); std::fflush (stdout);
    }
}
static void round (const juce::File& folder, juce::StringArray which)
{
    if (which.isEmpty() && std::getenv ("SLOW") != nullptr) which = { "bd", "cy" };      // for a computer without a graphics card
    juce::Component stage; Stand s; auto ed = std::make_unique<KickbackEditor> (s.proc); std::mutex lock; juce::Image got; std::atomic<int> drawn { 0 };
    ed->round.onDrawn = [&] (int w, int h, const std::vector<std::uint8_t>& px) { juce::Image i (juce::Image::ARGB, w, h, false, juce::SoftwareImageType()); { juce::Image::BitmapData d (i, juce::Image::BitmapData::writeOnly); for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const auto* q = &px[(size_t) ((h - 1 - y) * w + x) * 4]; d.setPixelColour (x, y, juce::Colour (q[0], q[1], q[2])); } } const std::lock_guard<std::mutex> l (lock); got = i; ++drawn; };
    if (const char* kit = std::getenv ("KIT")) { s.proc.setCurrentProgram (std::atoi (kit)); s.proc.playOn = true; } const float sharp = std::getenv ("SHARP") != nullptr ? (float) std::atof (std::getenv ("SHARP")) : 1.f; ed->setTransform (juce::AffineTransform::scale (sharp)); stage.addAndMakeVisible (*ed); stage.setSize (juce::roundToInt (ed->getWidth() * sharp), juce::roundToInt (ed->getHeight() * sharp)); const auto screens = juce::Desktop::getInstance().getDisplays().getTotalBounds (false); stage.setTopLeftPosition (screens.getRight() + 200, screens.getY() + 50); stage.addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresKeyPresses); stage.setVisible (true); ed->showView (2); for (int i = 0; i < 100 && drawn < 3 && ed->round.trouble().isEmpty(); ++i) { ed->tick(); pump (30); } if (! ed->round.works()) check (ed->round.trouble().isNotEmpty(), "this computer can't draw it, and it says so: " + ed->round.trouble());
    for (int d = 0; d < kDrums && ed->round.works(); ++d) { if (! which.isEmpty() && ! which.contains (drum (d).id)) continue; s.proc.choose (d); ed->tick(); s.proc.tap (d); s.run (0.1); pump (300); ed->round.look (0.25f, 0.85f, 1); ed->round.settle(); const int was = drawn; for (int i = 0; i < 40 && drawn < was + 3; ++i) pump (50); juce::Image pic; { const std::lock_guard<std::mutex> l (lock); pic = got.createCopy(); } auto whole = ed->createComponentSnapshot (ed->getLocalBounds(), true, sharp); { juce::Graphics g (whole); g.addTransform (juce::AffineTransform::scale (sharp)); g.drawImage (pic, ed->round.getBounds().toFloat()); g.setOrigin (ed->round.getPosition()); ed->round.paint (g); } write (whole, folder.getChildFile (juce::String ("round_") + drum (d).id + ".png")); std::printf ("%s\n", drum (d).id); }
    ed->round.setVisible (false); pump (100); ed->round.onDrawn = nullptr; stage.removeAllChildren(); ed = nullptr;
}
static void kitPictures (const juce::File& folder, juce::StringArray which)
{
    if (which.isEmpty()) which = { "0", "14", "16" };
    Stand s; KickbackEditor ed (s.proc); for (const auto& w : which) { s.proc.setCurrentProgram (w.getIntValue()); s.proc.page = 1; s.proc.playOn = true; s.run (0.7); for (int i = 0; i < 4; ++i) { s.run (0.03); ed.tick(); } save (ed, folder.getChildFile ("kit_" + w + ".png")); }
}
int main (int argc, char** argv)
{
    if (const char* hands = std::getenv ("HANDS")) Engine::hands = std::atoi (hands);      // how many threads help
    juce::ScopedJuceInitialiser_GUI gui; const juce::String part = argc > 1 ? argv[1] : "beat"; const auto folder = argc > 2 ? juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[2])) : juce::File::getCurrentWorkingDirectory(); juce::StringArray which; for (int i = 3; i < argc; ++i) which.add (argv[i]);
    if (part == "beat") beat(); else if (part == "saving") saving(); else if (part == "steps") steps(); else if (part == "solder") solder(); else if (part == "across") across(); else if (part == "outputs") outputs(); else if (part == "export") exporting(); else if (part == "storm") storm(); else if (part == "circuits") whose(); else if (part == "pictures") pictures (folder, 0, which); else if (part == "drawings") pictures (folder, 1, which); else if (part == "round") round (folder, which); else if (part == "kits") kitPictures (folder, which); else { std::printf ("no part is called %s\n", part.toRawUTF8()); return 2; }
    std::printf (fails ? "%d failed\n" : "All good\n", fails); return fails ? 1 : 0;
}
