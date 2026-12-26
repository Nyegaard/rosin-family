// SPDX-License-Identifier: AGPL-3.0-or-later
// Loads the finished plugin file, as a music program does, plays its patterns, and times it next to the same engine built into this program.
// The tests time their own copy of the engine, so a build setting that spoils only the plugin goes unseen: one once made Deadbug four times slower.
// Usage: HostTest <Kickback.vst3> [<kit>...]
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/Engine.h"
#include "../Source/Kits.h"
#include "../../../deadbug/plugin/Source/Urgent.h"
#include <chrono>
#include <cstdio>
using namespace kb;

static constexpr double kRate = 48000; static constexpr int kBlock = 256, kLong = 1500, kRounds = 3;
static double seconds() { return std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count(); }

struct Head : juce::AudioPlayHead
{
    double beat = 0, bpm = 120; bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); p.setPpqPosition (beat); p.setIsPlaying (playing); p.setTimeInSamples ((juce::int64) (beat * 60 / bpm * kRate)); return p; }
    void on() { if (playing) beat += kBlock * bpm / 60 / kRate; }
};
struct Mine      // the engine by itself
{
    Engine e; Values v; Clock c; std::vector<Wire> wires; float l[kBlock], r[kBlock];
    explicit Mine (int kit) : v (valuesOf (kit))
    {
        const auto& k = kits()[(size_t) kit]; e.prepare (kRate, v); wires = readWires (k.wires); std::string why;
        for (int d = 0; d < kDrums; ++d)
        {
            std::string solder; for (const auto& [id, text] : k.solder) if (std::string (id) == drum (d).id) solder = text;
            spice::V n[spice::kVars]; Engine::knobs (v, d, n); if (auto b = Board::make (deckText (d), solder, d, e.step (v), Engine::world (v), n, wires, &why)) e.insert (std::move (b)); else std::printf ("      %s\n", why.c_str());
        }
        for (const auto& w : wires) { e.wires[w.a] |= 1u << w.b; e.wires[w.b] |= 1u << w.a; }
        if (const int p = (int) v[PedalP]; p > 0) { spice::V n[spice::kVars]; Engine::pedalKnobs (v, n); e.insertPedal (Board::make (pedalText (p), "", 0, e.step (v), Engine::world (v), n, {}, &why), p); }
        e.patterns.read (0, k.patterns[0]); c.running = true;
    }
    void block() { c.bpm = v[Tempo]; e.render (l, r, kBlock, v, c, true); c.beat += kBlock * c.bpm / 60 / kRate; }
};

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; rosin::urgent();      // as a music program's audio thread is, or a busy computer pushes it aside now and then
    if (argc < 2) { std::printf ("HostTest <Kickback.vst3> [<kit>...]\n"); return 2; }
    const auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }; const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1])).getFullPathName();
    juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> found; format.findAllTypesForFile (found, file); if (found.isEmpty()) { std::printf ("FAIL  no plugin in %s\n", argv[1]); return 1; }
    juce::String trouble; const auto p = format.createInstanceFromDescription (*found[0], kRate, kBlock, trouble); if (p == nullptr) { std::printf ("FAIL  could not load it: %s\n", trouble.toRawUTF8()); return 1; }
    Head head; p->setPlayHead (&head); p->enableAllBuses(); p->setRateAndBufferSizeDetails (kRate, kBlock); p->prepareToPlay (kRate, kBlock); pump (300);
    std::printf ("%s by %s, %d kits, %d outputs\n", found[0]->name.toRawUTF8(), found[0]->manufacturerName.toRawUTF8(), p->getNumPrograms(), p->getBusCount (false));
    juce::StringArray names; for (int i = 2; i < argc; ++i) names.add (juce::String::fromUTF8 (argv[i])); if (names.isEmpty()) names = { "Fresh Solder", "Four Machines", "Phase Four", "Wrong Parts" };
    int fails = 0; juce::AudioBuffer<float> buf (std::max (2, p->getTotalNumOutputChannels()), kBlock); juce::MidiBuffer midi;
    for (const auto& name : names)
    {
        int kit = -1; for (int i = 0; i < (int) kits().size() && kit < 0; ++i) if (p->getProgramName (i) == name) kit = i; if (kit < 0) { std::printf ("FAIL  no kit is called %s\n", name.toRawUTF8()); ++fails; continue; }
        head.playing = false; p->setCurrentProgram (kit); for (int i = 0; i < 60; ++i) { buf.clear(); midi.clear(); p->processBlock (buf, midi); pump (10); }
        auto own = std::make_unique<Mine> (kit); head.bpm = own->v[Tempo]; head.beat = 0; head.playing = true; double best[2] { 1e9, 1e9 }, worst[2] {}; int late[2] {}; float peak = 0;      // in turns, and the quickest round counts: whatever else the computer does only ever adds
        for (int round = 0; round < kRounds; ++round) for (int who = 0; who < 2; ++who)
        {
            double t = 0; for (int k = 0; k < kLong / kRounds; ++k)
            {
                buf.clear(); midi.clear(); const double from = seconds(); if (who == 0) p->processBlock (buf, midi); else own->block(); const double took = seconds() - from; t += took; worst[who] = std::max (worst[who], took); late[who] += took > kBlock / kRate;
                if (who == 0) { head.on(); peak = std::max (peak, buf.getMagnitude (0, kBlock)); }
            }
            best[who] = std::min (best[who], t * kRate / (kLong / kRounds * kBlock) * 100); pump (1);
        }
        const bool ok = peak > 0.05f && best[0] < best[1] * 1.6 + 2; fails += ok ? 0 : 1; std::printf ("%s%-20s the finished plugin takes %5.1f%% of the time, the engine by itself %5.1f%%; slowest block %3.0f%% and %3.0f%%, late %d and %d of %d; peak %.2f\n", ok ? "ok    " : "FAIL  ", name.toRawUTF8(), best[0], best[1], worst[0] * kRate / kBlock * 100, worst[1] * kRate / kBlock * 100, late[0], late[1], kLong, peak); std::fflush (stdout);
    }
    p->setPlayHead (nullptr); p->releaseResources(); std::printf (fails ? "%d failed\n" : "All good\n", fails); return fails ? 1 : 0;
}
