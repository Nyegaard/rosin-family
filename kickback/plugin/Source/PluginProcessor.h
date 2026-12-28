// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "../../../deadbug/plugin/Source/FamBase.h"
#include "Engine.h"
#include "Kits.h"

class KickbackProcessor : public fam::Base, private juce::AudioProcessorParameter::Listener, private juce::Timer
{
public:
    KickbackProcessor();
    ~KickbackProcessor() override;
    void prepareToPlay (double, int) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getCurrentProgram() override { return current; }
    void setCurrentProgram (int) override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    kb::Engine* engine() const { return own.get(); }     // null on an Intel or AMD processor without AVX2: then there is only a window that says so
    float raw (int p) const { return value (p); }
    void put (int p, float v) { put (std::vector<std::pair<int, float>> { { p, v } }); }      // a setting, as if by hand
    void put (const std::vector<std::pair<int, float>>&);      // several, and one step back for all of them
    void changed() { updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }      // steps were drawn: the song has something new to save
    juce::RangedAudioParameter* param (int p) const { return dynamic_cast<juce::RangedAudioParameter*> (getParameters()[p]); }
    kb::Values values() const { kb::Values v; for (int i = 0; i < kb::kParams; ++i) v[(size_t) i] = value (i); return v; }
    juce::String about() const;

    // ---- the drum on the bench, and what the bench asks for (see Rig.h). All of it on the message thread
    int board() const { return drumNow; }
    void choose (int drum);
    void tap (int drum) { taps.fetch_or (1u << drum); }                                // a finger on its pad
    const std::string& solder() const { return edits[(size_t) board()]; }
    bool rework (const std::string& newEdits, const juce::String& undoWord = {});      // false: it won't run like that, and nothing has changed. See trouble
    void turn (const std::string& part, float factor);                                 // while dragging: heard at once, no new board needed
    void turned() { build (board(), true); }                                           // the part is let go
    std::string text (int drum) const { const auto& t = decks[(size_t) drum]; return t.empty() || t[0] == '@' ? std::string (kb::deckText (drum, t)) : t; }
    std::string deck() const { return kb::withWires (text (board()), board(), wires); }      // with the wires to other drums in it
    bool powerOn (const std::string& text, const std::string& newEdits = {});          // makes this text the drum's circuit, and plays it
    void place (const std::string& newEdits, bool undoable, const std::string& ownText = {});      // where things are in the drawing: nothing you hear changes
    bool isOwn() const { const auto& t = decks[(size_t) board()]; return ! t.empty() && t[0] != '@'; }      // its circuit isn't one of those it came with
    const std::string& which() const { static const std::string none; return isOwn() ? none : decks[(size_t) board()]; }      // whose circuit it has: nothing for the TR-808's, or "@606", "@909", "@110", "@77", "@78", "@78g", "@501", "@side"
    void use (const std::string& which);                                               // another one of those it came with
    bool ownChanged() const { return false; }                                          // every drum has room for a circuit of its own, so nothing is ever in the way
    void asDrawn();                                                                    // this drum as it came
    bool touched (int drum) const;                                                     // something was done to it
    void knobs (spice::V* k) const { kb::Engine::knobs (values(), board(), k); }
    juce::RangedAudioParameter* knob (int var) const { const int p = var == spice::vRes ? kb::Decay : var == spice::vShape ? kb::Extra : var == spice::vAmount ? kb::Level : var == spice::vTone ? kb::Tone : -1; return p < 0 ? nullptr : param (kb::at (board(), p)); }
    float bend (int) const { return 1; } void setBend (int, float) {}                  // wires soldered in on the bench are simply connected
    std::string plan() const { return kb::planOf (board(), which()); }                         // where its parts go, in places.txt
    juce::String trouble;                                                              // why the last thing didn't work
    std::atomic<unsigned> boards { 0 };                                                // counts new boards, so the window knows when to draw again
    std::shared_ptr<const spice::Circuit> circuit() const { if (own == nullptr) return nullptr; const juce::ScopedLock lock (making); return own->circuit (board()); }

    // ---- wires from one drum to another
    const std::vector<kb::Wire>& across() const { return wires; }
    bool join (int a, const std::string& from, int b, const std::string& to, double ohms); void unjoin (int wire);

    // ---- playing
    std::atomic<bool> playOn { false }, panicRequest { false }, recording { false };
    kb::Patterns& patterns() { return own != nullptr ? own->patterns : spare; } int pattern() const { return juce::jlimit (0, (int) kb::kPatterns - 1, juce::roundToInt (raw (kb::PatternP))); }
    juce::MidiFile midi (int pattern) const;                                           // to drag into the host
    bool keepPatterns = false;                                                         // another kit leaves the patterns alone

    // ---- undo
    struct Snapshot
    {
        std::vector<float> values; std::array<std::string, kb::kDrums> edits, decks; std::string wires; std::array<std::string, kb::kPatterns> patterns; int program = 0; juce::String user;
        bool sameAs (const Snapshot& o) const { if (values.size() != o.values.size() || edits != o.edits || decks != o.decks || wires != o.wires || patterns != o.patterns) return false; for (size_t i = 0; i < values.size(); ++i) if (std::abs (values[i] - o.values[i]) > 2e-5f * std::max (1.f, std::abs (values[i]))) return false; return true; }
    };
    Snapshot snapshot() const;
    void restore (const Snapshot&);
    void pushUndo() { pushUndo (snapshot()); }
    void pushUndo (Snapshot);
    bool undo() { return stepBack (undos, redos); }
    bool redo() { return stepBack (redos, undos); }
    bool canUndo() const { return ! undos.empty(); }
    bool canRedo() const { return ! redos.empty(); }

    std::atomic<int> page { 0 }, scopeMode { 0 }, view { 0 }; std::string probe;       // the window's own: which page, how the scope looks, bench (0), drawing (1) or bench with depth (2), where the probe is
    void follow (bool rendering = false);                                              // builds whatever isn't the way it should be yet

private:
    // A kit arrives one setting at a time. Until it is all there, the audio goes on with what it had, so nobody hears the mixture
    struct Arriving { KickbackProcessor& p; Arriving (KickbackProcessor& q) : p (q) { if (p.arriving.fetch_add (1) == 0) p.edition.fetch_add (1); } ~Arriving() { if (p.arriving.fetch_sub (1) == 1) p.edition.fetch_add (1); } };
    std::atomic<int> arriving { 0 }; std::atomic<unsigned> edition { 0 }; kb::Values kept {};
    static BusesProperties outputs();
    bool build (int drum, bool rendering = false);                                     // a new board from its text, the edits, the wires and the knobs
    void buildPedal(); void hold (std::string& what, const std::string& text) { const juce::ScopedLock lock (making); what = text; ++wanted; }
    void setWires (std::vector<kb::Wire>); void told() { updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
    std::string wiresOf (int drum) const;                                              // the part of the list that ends there
    void timerCallback() override { follow(); if (own != nullptr) own->collect(); }
    bool stepBack (std::vector<Snapshot>& from, std::vector<Snapshot>& to);
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool starting) override { if (starting && ! holdUndo) pushUndo(); }
    void event (const juce::MidiMessage&, int at, const kb::Clock&, const kb::Values&);

    // An export builds its boards on the audio thread, so what a board is made from (edits, decks, wires) is only written with making held. The message
    // thread is the only one that writes. Whoever needs the host's lock as well takes that one first, and nobody calls the host while holding making
    std::unique_ptr<kb::Engine> own; juce::CriticalSection making; kb::Patterns spare;
    std::array<std::string, kb::kDrums> edits, decks; std::vector<kb::Wire> wires; std::atomic<unsigned> wanted { 1 };
    struct Built { std::string text, edits, wires; bool there = false; bool operator== (const Built&) const = default; }; std::array<Built, kb::kDrums> built; unsigned builtFor = 0; std::atomic<int> builtPedal { -1 }, builtOver { 0 };
    std::vector<Snapshot> undos, redos; bool holdUndo = false; int current = 0; double sr = 44100; std::atomic<int> drumNow { 0 };
    std::atomic<unsigned> taps { 0 }; double freeBeat = 0; bool wasPlaying = false;
};
juce::AudioProcessorEditor* makeEditor (KickbackProcessor&);
