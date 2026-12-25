// SPDX-License-Identifier: AGPL-3.0-or-later
// Loads the finished plugin file, as a music program does, and times it next to the same engine built into this program. The tests time
// their own copy of the engine, so a build setting that spoils only the plugin goes unseen: one once made it four times slower.
// Usage: HostTest <Deadbug.vst3> [<sound>...]
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/Engine.h"
#include "../Source/Presets.h"
#include <chrono>
#include <cstdio>
using namespace spice; using namespace db;

static constexpr double kRate = 48000; static constexpr int kBlock = 256, kBeat = 188, kRounds = 5, kNotes[] { 50, 57, 65 };
static double seconds() { return std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count(); }

struct Mine      // the engine by itself
{
    Engine e; Values v; Clock clock; float l[kBlock], r[kBlock];
    explicit Mine (int which) : v (valuesOf (which))
    {
        e.prepare (kRate, v); const auto& p = presets()[(size_t) which]; const int b = (int) v[BoardP]; V k[kVars]; std::string trouble; Engine::knobs (v, k);
        if (auto x = Live::make (b == kOwn ? ownText (p.deck) : deckText (b), p.solder, b, e.step (v), Engine::world (v), k, &trouble)) e.insert (std::move (x)); else std::printf ("      %s\n", trouble.c_str());
        if (v[PedalP] >= 0.5f) e.insertPedal (Live::make (pedalText ((int) v[PedalP]), "", 0, e.step (v), Engine::world (v), k, &trouble, 1), (int) v[PedalP]);
    }
    void block (int k) { for (int n : kNotes) { if (k == 0) e.noteOn (n, 0.8f); if (k == kBeat * 3 / 4) e.noteOff (n); } e.ready (v, clock); e.render (l, r, kBlock, v, clock); clock.beat += kBlock * clock.bpm / 60 / kRate; }
};

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; if (argc < 2) { std::printf ("HostTest <Deadbug.vst3> [<sound>...]\n"); return 2; }
    const auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }; const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1])).getFullPathName();
    juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> found; format.findAllTypesForFile (found, file); if (found.isEmpty()) { std::printf ("FAIL  no plugin in %s\n", argv[1]); return 1; }
    juce::String trouble; const auto p = format.createInstanceFromDescription (*found[0], kRate, kBlock, trouble); if (p == nullptr) { std::printf ("FAIL  could not load it: %s\n", trouble.toRawUTF8()); return 1; }
    p->enableAllBuses(); p->setRateAndBufferSizeDetails (kRate, kBlock); p->prepareToPlay (kRate, kBlock); pump (200);
    juce::StringArray sounds; for (int i = 2; i < argc; ++i) sounds.add (juce::String::fromUTF8 (argv[i])); if (sounds.isEmpty()) sounds = { "Numbers Station", "Fresh Board", "Rubber Band" };
    int fails = 0; juce::AudioBuffer<float> buf (std::max (2, p->getTotalNumOutputChannels()), kBlock); juce::MidiBuffer midi;
    for (const auto& sound : sounds)
    {
        int which = -1; for (int i = 0; i < (int) presets().size() && which < 0; ++i) if (p->getProgramName (i) == sound) which = i;
        if (which < 0) { std::printf ("FAIL  no sound is called %s\n", sound.toRawUTF8()); ++fails; continue; }
        p->setCurrentProgram (which); for (int i = 0; i < 40; ++i) { buf.clear(); midi.clear(); p->processBlock (buf, midi); pump (10); }
        auto own = std::make_unique<Mine> (which); double best[2] { 1e9, 1e9 }; float peak = 0;      // in turns, and the quickest round counts: whatever else the computer does only ever adds
        for (int round = 0; round < kRounds; ++round) for (int who = 0; who < 2; ++who)
        {
            double t = 0; for (int k = 0; k < kBeat; ++k)
            {
                buf.clear(); midi.clear(); if (who == 0) for (int n : kNotes) { if (k == 0) midi.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0); if (k == kBeat * 3 / 4) midi.addEvent (juce::MidiMessage::noteOff (1, n), 0); }
                const double from = seconds(); if (who == 0) p->processBlock (buf, midi); else own->block (k); t += seconds() - from; if (who == 0) peak = std::max (peak, buf.getMagnitude (0, kBlock));
            }
            best[who] = std::min (best[who], t * kRate / (kBeat * kBlock) * 100); pump (1);
        }
        const bool ok = peak > 0.01f && best[0] < best[1] * 1.6 + 1; fails += ok ? 0 : 1; std::printf ("%s%-20s the finished plugin takes %5.1f%% of one core, the engine by itself %5.1f%%, peak %.2f\n", ok ? "ok    " : "FAIL  ", sound.toRawUTF8(), best[0], best[1], peak); std::fflush (stdout);
    }
    p->releaseResources(); std::printf (fails ? "%d failed\n" : "All good\n", fails); return fails ? 1 : 0;
}
