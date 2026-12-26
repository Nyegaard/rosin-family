// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "FamBase.h"
#include "Engine.h"
#include "Presets.h"

namespace db
{
inline const juce::StringArray kPhraseNames { "Chords", "Bass line", "Lead", "Riff", "One long note", "Long, wheel moving" };
std::vector<fam::Def> defs();
}

class DeadbugProcessor : public fam::Base, private juce::AudioProcessorParameter::Listener, private juce::Timer
{
public:
    DeadbugProcessor();
    ~DeadbugProcessor() override;
    void prepareToPlay (double, int) override;
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 12.0; }
    int getCurrentProgram() override { return current; }
    void setCurrentProgram (int) override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    db::Engine* engine() const { return own.get(); }     // null on an Intel or AMD processor without AVX2: then there is only a window that says so
    float raw (int p) const { return value (p); }
    void put (int p, float v);                          // a setting, as if by hand
    juce::RangedAudioParameter* param (int p) const { return dynamic_cast<juce::RangedAudioParameter*> (getParameters()[p]); }
    juce::String about() const; juce::String afterOf (int program) const;      // the real circuit a sound follows, or nothing
    db::Values values() const { db::Values v; for (int i = 0; i < db::kParams; ++i) v[(size_t) i] = value (i); return v; }
    int board() const { return juce::jlimit (0, (int) db::kBoards - 1, juce::roundToInt (raw (db::BoardP))); }

    // ---- what the bench asks for (see Rig.h)
    void knobs (spice::V* k) const { db::Engine::knobs (values(), k); }
    juce::RangedAudioParameter* knob (int var) const { static constexpr int p[] { db::Res, db::Drive, db::Shape, db::Cutoff, db::Amount, db::Tone }; static_assert (spice::vRes == 0 && spice::vDrive == 1 && spice::vShape == 2 && spice::vCut == 3 && spice::vAmount == 4 && spice::vTone == 5); return param (p[(size_t) var]); }
    float bend (int wire) const { return raw (db::Bend1 + wire); }                      // how strongly the wires that were soldered in are connected
    void setBend (int wire, float x) { put (db::Bend1 + wire, x); }
    bool isOwn() const { return board() == db::kOwn; }                                 // the text on the bench is the user's
    std::string plan() const { return isOwn() ? std::string() : std::string (db::aboutBoard (board()).file); }      // where its parts go, in places.txt

    // ---- the bench: what was done to each board by hand, and the text of your own (message thread)
    const std::string& solder() const { return edits[(size_t) board()]; }
    bool rework (const std::string& newEdits, const juce::String& undoWord = {});      // false: it won't run like that, and nothing has changed. See trouble
    void turn (const std::string& part, float factor);                                 // while dragging: heard at once, no new board needed
    void turned() { build (true); }                                                    // the part is let go
    std::string deck() const { return board() == db::kOwn ? ownDeck : std::string (db::deckText (board())); }
    bool powerOn (const std::string& text, const std::string& newEdits = {});          // makes this text your own board, and plays it
    void place (const std::string& newEdits, bool undoable, const std::string& ownText = {});      // where things are in the drawing: nothing you hear changes. ownText: the same circuit without its old places
    bool ownChanged() const;                                                           // there is something of yours on your own board
    juce::String trouble;                                                              // why the last thing didn't work
    std::atomic<unsigned> boards { 0 };                                                // counts new boards, so the window knows when to draw again
    std::shared_ptr<const spice::Circuit> circuit() const { if (own == nullptr) return nullptr; const juce::ScopedLock lock (making); return own->circuit(); }

    // ---- playing without a piano roll (never saved)
    std::atomic<bool> playOn { false }, panicRequest { false }; std::atomic<int> phrase { db::BassLine };
    juce::MidiKeyboardState keys;

    // ---- undo
    struct Snapshot
    {
        std::vector<float> values; std::array<std::string, db::kBoards> edits; std::string deck; int program = 0; juce::String user;
        bool sameAs (const Snapshot& o) const { if (values.size() != o.values.size() || edits != o.edits || deck != o.deck) return false; for (size_t i = 0; i < values.size(); ++i) if (std::abs (values[i] - o.values[i]) > 2e-5f * std::max (1.f, std::abs (values[i]))) return false; return true; }
    };
    Snapshot snapshot() const;
    void restore (const Snapshot&);
    void pushUndo() { pushUndo (snapshot()); }
    void pushUndo (Snapshot);
    bool undo() { return stepBack (undos, redos); }
    bool redo() { return stepBack (redos, undos); }
    bool canUndo() const { return ! undos.empty(); }
    bool canRedo() const { return ! redos.empty(); }

    std::atomic<int> page { 0 }, scopeMode { 0 }, view { 0 }; std::string probe;                   // the window's own: which page, how the scope looks, bench (0), drawing (1) or bench with depth (2), where the probe is
    void follow (bool rendering = false);                                                              // builds what the knobs ask for, if it isn't there yet

private:
    // A sound arrives one setting at a time. Until it is all there, the audio goes on with what it had, so nobody hears the mixture
    struct Arriving { DeadbugProcessor& p; Arriving (DeadbugProcessor& q) : p (q) { if (p.arriving.fetch_add (1) == 0) p.edition.fetch_add (1); } ~Arriving() { if (p.arriving.fetch_sub (1) == 1) p.edition.fetch_add (1); } };
    std::atomic<int> arriving { 0 }; std::atomic<unsigned> edition { 0 }; db::Values kept {};
    bool build (bool same, bool rendering = false);                            // a new board from the text, the edits and the knobs
    void buildPedal();
    void timerCallback() override { follow(); if (own != nullptr) own->collect(); }
    bool stepBack (std::vector<Snapshot>& from, std::vector<Snapshot>& to);
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool starting) override { if (starting && ! holdUndo) pushUndo(); }
    void event (const juce::MidiMessage&);
    void playPhrase (juce::MidiBuffer&, int n, double bpm);

    void setSolder (int b, const std::string& text) { const juce::ScopedLock lock (making); edits[(size_t) b] = text; }

    // An export builds its boards on the audio thread, so what a board is made from (edits, ownDeck) is only written with making held. The message
    // thread is the only one that writes. Whoever needs the host's lock as well takes that one first, and nobody calls the host while holding making
    std::unique_ptr<db::Engine> own; juce::CriticalSection making;
    std::array<std::string, db::kBoards> edits; std::string ownDeck; std::atomic<int> builtBoard { -1 }, builtPedal { -1 }, builtOver { 0 };
    std::vector<Snapshot> undos, redos; bool holdUndo = false; int current = 0; double sr = 44100;
    double playBeat = 0; bool wasPlaying = false, wheeling = false; struct Sounding { int note; double until; }; std::vector<Sounding> phraseNotes; int phraseSeen = 0; float wheelByHand = 0;
};
juce::AudioProcessorEditor* makeEditor (DeadbugProcessor&);
