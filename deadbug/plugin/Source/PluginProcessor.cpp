// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginProcessor.h"
#include "../../../drawing/Schema.h"
using namespace db;

namespace db
{
std::vector<fam::Def> defs()
{
    using namespace fam; std::vector<Def> d;
#define X(e, id, name, lo, hi, def, mid, kind, choices) d.push_back ({ id, name, (float) (lo), (float) (hi), (float) (def), (float) (mid), fam::kind, juce::StringArray::fromTokens (juce::String ((const char*) choices), "|", "") });
    DB_PARAMS
#undef X
    return d;
}
}
static const std::vector<fam::Preset>& listed()
{
    static const auto all = [] { static const auto ids = defs(); std::vector<fam::Preset> v; for (int i = 0; i < (int) presets().size(); ++i) { const auto& p = presets()[(size_t) i]; fam::Preset q { p.name, p.about, {} }; for (const auto& [k, x] : p.values) q.values.push_back ({ ids[(size_t) k].id, x }); q.values.push_back ({ "volume", levelOf (i) }); v.push_back (q); } return v; }(); return all;
}

// the solver is written for AVX2 on Intel and AMD, and for NEON on Apple's processors, which all have that
static bool canSolve()
{
   #if defined (__aarch64__)
    return true;
   #else
    return juce::SystemStats::hasAVX2() && juce::SystemStats::hasFMA3();
   #endif
}
DeadbugProcessor::DeadbugProcessor() : Base (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true), "Deadbug", db::defs(), listed())
{
    phraseNotes.reserve (32); undos.reserve (64); ownDeck = ownText (0); if (canSolve()) own = std::make_unique<Engine>();
    for (auto* p : getParameters()) p->addListener (this);
    holdUndo = true; setCurrentProgram (0); holdUndo = false; undos.clear(); kept = values(); startTimerHz (25);
}
DeadbugProcessor::~DeadbugProcessor() { stopTimer(); for (auto* p : getParameters()) p->removeListener (this); }

void DeadbugProcessor::prepareToPlay (double rate, int)
{
    const juce::ScopedLock lock (making); sr = rate; phraseNotes.clear(); wasPlaying = wheeling = false; kept = values(); if (own == nullptr) return;
    own->prepare (rate, kept); builtOver = own->over (kept); build (false); buildPedal();
}

// ------------------------------------------------------------------ boards
bool DeadbugProcessor::build (bool same, bool rendering)
{
    if (own == nullptr) return false; const juce::ScopedLock lock (making); const Values v = values(); spice::V k[spice::kVars]; Engine::knobs (v, k); std::string why; const int b = board();
    auto live = Live::make (deck(), edits[(size_t) b], b, own->step (v), Engine::world (v), k, &why); builtBoard = b; if (! rendering) trouble = juce::String (why); if (live == nullptr) return false;
    live->same = same; own->insert (std::move (live)); ++boards; return true;
}
void DeadbugProcessor::buildPedal()
{
    if (own == nullptr) return; const juce::ScopedLock lock (making); const Values v = values(); const int p = juce::jlimit (0, kPedals - 1, juce::roundToInt (v[PedalP])); builtPedal = p; if (p == 0) { own->insertPedal (nullptr, 0); return; }
    spice::V k[spice::kVars]; Engine::knobs (v, k); std::string why; own->insertPedal (Live::make (pedalText (p), "", 0, own->step (v), Engine::world (v), k, &why, 1), p);
}
void DeadbugProcessor::follow (bool rendering)
{
    if (own == nullptr || arriving.load() > 0) return; const Values v = values();
    if (builtOver != 0 && own->over (v) != builtOver) { const juce::ScopedLock quiet (getCallbackLock()); const juce::ScopedLock lock (making); own->prepare (sr, v); builtOver = own->over (v); build (false, rendering); buildPedal(); return; }
    if (board() != builtBoard) build (false, rendering); if (juce::roundToInt (v[PedalP]) != builtPedal) buildPedal();
}
bool DeadbugProcessor::rework (const std::string& text, const juce::String&)
{
    const int b = board(); if (edits[(size_t) b] == text) return true; auto before = snapshot(); setSolder (b, text);
    if (own != nullptr && ! build (true)) { setSolder (b, before.edits[(size_t) b]); return false; } pushUndo (std::move (before)); updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); return true;
}
void DeadbugProcessor::turn (const std::string& part, float factor)
{
    auto e = spice::Edits::from (edits[(size_t) board()]); if (std::abs (factor - 1) < 1e-4f) e.drop ("set", part); else e.put ("set", part, juce::String (factor, 5).toStdString()); const juce::ScopedLock lock (making); edits[(size_t) board()] = e.text();
    if (const auto c = circuit()) own->turn (c->deck.part (part), factor);
}
bool DeadbugProcessor::powerOn (const std::string& text, const std::string& newEdits)
{
    if (own == nullptr) return false; const Values v = values(); spice::V k[spice::kVars]; Engine::knobs (v, k); std::string why;
    { const juce::ScopedLock lock (making); if (Live::make (text, newEdits, kOwn, own->step (v), Engine::world (v), k, &why) == nullptr) { trouble = juce::String (why); return false; } }
    pushUndo(); const bool was = holdUndo; holdUndo = true; { const juce::ScopedLock lock (making); ownDeck = text; edits[kOwn] = newEdits; } param (BoardP)->setValueNotifyingHost (param (BoardP)->convertTo0to1 ((float) kOwn)); holdUndo = was; build (false); updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); return true;
}
void DeadbugProcessor::place (const std::string& newEdits, bool undoable, const std::string& text)
{
    if (undoable) pushUndo(); { const juce::ScopedLock lock (making); edits[(size_t) board()] = newEdits; if (! text.empty() && board() == kOwn) ownDeck = text; } updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}
bool DeadbugProcessor::ownChanged() const { return ownDeck != ownText (0) || ! schema::noPlaces (edits[kOwn]).empty(); }

// ------------------------------------------------------------------ audio
void DeadbugProcessor::event (const juce::MidiMessage& m)
{
    auto& e = *own;
    if (m.isNoteOn()) e.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) e.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel()) e.bend ((float) (m.getPitchWheelValue() - 8192) / 8192.f);
    else if (m.isChannelPressure()) e.press ((float) m.getChannelPressureValue() / 127.f);
    else if (m.isAllSoundOff()) e.allOff (true);
    else if (m.isAllNotesOff()) e.allOff (false);
    else if (m.isControllerOfType (1)) { wheelByHand = (float) m.getControllerValue() / 127.f; e.wheel (wheelByHand); }
    else if (m.isControllerOfType (64)) e.pedal (m.getControllerValue() >= 64);
}

void DeadbugProcessor::playPhrase (juce::MidiBuffer& out, int n, double bpm)
{
    const bool on = playOn.load() && ! isNonRealtime(); const int which = juce::jlimit (0, kPhrases - 1, phrase.load());
    if (! on || which != phraseSeen || ! wasPlaying) { for (const auto& s : phraseNotes) out.addEvent (juce::MidiMessage::noteOff (1, s.note), 0); phraseNotes.clear(); playBeat = 0; phraseSeen = which; }
    wasPlaying = on; const float w = on ? wheelAt (which, playBeat) : -1.f; if (w >= 0) own->wheel (juce::jmax (wheelByHand, w)); else if (wheeling) own->wheel (wheelByHand); wheeling = w >= 0; if (! on) return;
    const double per = bpm / 60.0 / sr, end = playBeat + n * per; const auto place = [&] (double beat) { return juce::jlimit (0, n - 1, (int) ((beat - playBeat) / per)); };
    for (size_t i = 0; i < phraseNotes.size();) if (phraseNotes[i].until < end) { out.addEvent (juce::MidiMessage::noteOff (1, phraseNotes[i].note), place (phraseNotes[i].until)); phraseNotes.erase (phraseNotes.begin() + (long) i); } else ++i;
    for (const auto& x : phraseOf (which)) { const double round = std::floor ((playBeat - x.at) / 16.0 + 0.999999999) * 16.0 + x.at; if (round < end && phraseNotes.size() < 30) { out.addEvent (juce::MidiMessage::noteOn (1, x.note, x.vel), place (round)); phraseNotes.push_back ({ x.note, round + x.len }); } }
    playBeat = end;
}

void DeadbugProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals; const int n = buffer.getNumSamples(); if (n == 0) return; if (own == nullptr) { buffer.clear(); midi.clear(); return; } Clock clock;
    if (isNonRealtime()) follow (true);               // an export runs ahead of the window's clock: change boards on the spot
    bool settled = false; if (const unsigned e = edition.load(); (e & 1u) == 0) { const Values seen = values(); if (edition.load() == e) { kept = seen; settled = true; } }
    const Values& v = kept;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) { if (auto b = pos->getBpm()) clock.bpm = juce::jlimit (20.0, 900.0, *b); if (auto q = pos->getPpqPosition()) { clock.beat = *q; clock.running = pos->getIsPlaying(); } }
    keys.processNextMidiBuffer (midi, 0, n, true); own->ready (v, clock, settled); if (panicRequest.exchange (false)) own->allOff (true); playPhrase (midi, n, clock.bpm);
    float* L = buffer.getWritePointer (0); float* R = buffer.getWritePointer (1); int done = 0;
    for (const auto x : midi) { const int at = juce::jlimit (0, n, x.samplePosition); if (at > done) { own->render (L + done, R + done, at - done, v, clock); clock.beat += (at - done) * clock.bpm / 60.0 / sr; done = at; } event (x.getMessage()); }
    if (done < n) own->render (L + done, R + done, n - done, v, clock); midi.clear();
}

// ------------------------------------------------------------------ settings, presets, undo
void DeadbugProcessor::put (int p, float v)
{
    auto* prm = param (p); if (prm == nullptr) return; const float to = prm->convertTo0to1 (v); if (std::abs (prm->getValue() - to) < 1e-7f) return;
    const bool was = holdUndo; if (! was) pushUndo(); holdUndo = true; prm->beginChangeGesture(); prm->setValueNotifyingHost (to); prm->endChangeGesture(); holdUndo = was;
}
juce::String DeadbugProcessor::about() const { if (userPresetName.isNotEmpty()) return "Your own: " + userPresetName; const int i = juce::jlimit (0, (int) presets().size() - 1, current); const auto after = afterOf (i); return juce::String::fromUTF8 (presets()[(size_t) i].about) + (after.isEmpty() ? juce::String() : " (after " + after + ")"); }
juce::String DeadbugProcessor::afterOf (int which) const { return juce::isPositiveAndBelow (which, (int) presets().size()) ? juce::String::fromUTF8 (aboutBoard (juce::roundToInt (valuesOf (which)[BoardP])).after) : juce::String(); }
DeadbugProcessor::Snapshot DeadbugProcessor::snapshot() const { Snapshot s; for (int i = 0; i < kParams; ++i) s.values.push_back (param (i)->convertFrom0to1 (param (i)->getValue())); s.edits = edits; s.deck = ownDeck; s.program = current; s.user = userPresetName; return s; }
void DeadbugProcessor::restore (const Snapshot& s)
{
    if (s.values.size() != (size_t) kParams) return; const bool was = holdUndo; holdUndo = true;
    {
        const Arriving hold (*this); const int before = board(); const auto solderBefore = edits[(size_t) before]; const auto textBefore = ownDeck;
        for (int i = 0; i < kParams; ++i) { auto* r = param (i); const float to = r->convertTo0to1 (s.values[(size_t) i]); if (std::abs (r->getValue() - to) > 1e-7f) r->setValueNotifyingHost (to); }
        { const juce::ScopedLock lock (making); edits = s.edits; ownDeck = s.deck; } const int b = board(); if (b != before || (b == kOwn && textBefore != ownDeck)) build (false); else if (schema::noPlaces (edits[(size_t) b]) != schema::noPlaces (solderBefore)) build (true);
        if (juce::roundToInt (raw (PedalP)) != builtPedal) buildPedal();      // with the board, so there is one change to hear and not two
        current = s.program; userPresetName = s.user;
    }
    holdUndo = was; updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}
void DeadbugProcessor::pushUndo (Snapshot s) { if (! undos.empty() && undos.back().sameAs (s)) return; undos.push_back (std::move (s)); if (undos.size() > 60) undos.erase (undos.begin()); redos.clear(); }
bool DeadbugProcessor::stepBack (std::vector<Snapshot>& from, std::vector<Snapshot>& to) { const auto now = snapshot(); while (! from.empty()) { const auto s = from.back(); from.pop_back(); if (s.sameAs (now)) continue; to.push_back (now); restore (s); return true; } return false; }
void DeadbugProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) presets().size())) return; if (! holdUndo) pushUndo(); const bool was = holdUndo; holdUndo = true;
    {
        const Arriving hold (*this); Base::setCurrentProgram (i); current = i; userPresetName.clear(); const auto& p = presets()[(size_t) i];
        { const juce::ScopedLock lock (making); for (auto& e : edits) e.clear(); edits[(size_t) board()] = p.solder; if (board() == kOwn) ownDeck = ownText (p.deck); }
        build (false); if (juce::roundToInt (raw (PedalP)) != builtPedal) buildPedal(); phrase = p.phrase;
    }
    holdUndo = was;
}
void DeadbugProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto t = apvts.copyState(); t.setProperty ("program", current, nullptr); t.setProperty ("userPreset", userPresetName, nullptr); t.setProperty ("page", page.load(), nullptr); t.setProperty ("scope", scopeMode.load(), nullptr); t.setProperty ("view", view.load(), nullptr); t.setProperty ("probe", juce::String (probe), nullptr); t.setProperty ("version", 1, nullptr);
    for (int i = 0; i < kBoards; ++i) if (! edits[(size_t) i].empty()) t.setProperty ("solder" + juce::String (i), juce::String (edits[(size_t) i]), nullptr); if (ownDeck != ownText (0)) t.setProperty ("deck", juce::String::fromUTF8 (ownDeck.c_str()), nullptr);
    if (auto xml = t.createXml()) copyXmlToBinary (*xml, dest);
}
void DeadbugProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size); if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return; auto t = juce::ValueTree::fromXml (*xml); const bool was = holdUndo; holdUndo = true;
    {
        const Arriving hold (*this); current = juce::jlimit (0, (int) presets().size() - 1, (int) t.getProperty ("program", 0)); userPresetName = t.getProperty ("userPreset").toString(); page = juce::jlimit (0, 1, (int) t.getProperty ("page", 0)); scopeMode = juce::jlimit (0, 1, (int) t.getProperty ("scope", 0)); view = juce::jlimit (0, 1, (int) t.getProperty ("view", 0)); probe = t.getProperty ("probe").toString().toStdString();
        { const juce::ScopedLock lock (making); for (int i = 0; i < kBoards; ++i) edits[(size_t) i] = t.getProperty ("solder" + juce::String (i)).toString().toStdString(); ownDeck = t.hasProperty ("deck") ? t.getProperty ("deck").toString().toStdString() : std::string (ownText (0)); }
        // anything the file doesn't mention goes back to its starting point
        for (auto* q : getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q)) if (! t.getChildWithProperty ("id", r->getParameterID()).isValid()) { juce::ValueTree c ("PARAM"); c.setProperty ("id", r->getParameterID(), nullptr); c.setProperty ("value", r->convertFrom0to1 (r->getDefaultValue()), nullptr); t.appendChild (c, nullptr); }
        apvts.replaceState (t); if (! build (false) && own != nullptr) { setSolder (board(), {}); const auto why = trouble; if (! build (false)) { { const juce::ScopedLock lock (making); ownDeck = ownText (0); } build (false); } trouble = why; }      // a damaged board: the plain one plays instead
        buildPedal();
    }
    holdUndo = was;
}
juce::AudioProcessorEditor* DeadbugProcessor::createEditor() { return makeEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DeadbugProcessor(); }
