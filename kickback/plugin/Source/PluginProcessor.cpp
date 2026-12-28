// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginProcessor.h"
#include "../../../drawing/Schema.h"
using namespace kb;

static const std::vector<fam::Def>& settings()
{
    static const auto all = []
    {
        std::vector<fam::Def> v; for (const auto& p : paramList())
        {
            const int kind = p.kind == kinds::Sec ? fam::Sec : p.kind == kinds::Rate ? fam::Rate : p.kind == kinds::Semis ? fam::Semis : p.kind == kinds::Deg ? fam::Deg : p.kind == kinds::Db ? fam::Db : p.kind == kinds::Choice ? fam::Choice : p.kind == kinds::Bool ? fam::Bool : p.kind == kinds::Int ? fam::Int : p.kind == kinds::Bpm ? fam::Bpm : p.kind == kinds::Side ? fam::Bip : fam::Pct;
            v.push_back ({ p.id.c_str(), p.name.c_str(), p.lo, p.hi, p.def, p.mid, kind, p.choices != nullptr ? juce::StringArray::fromTokens (juce::String (p.choices), "|", "") : juce::StringArray() });
        }
        return v;
    }(); return all;
}
static const std::vector<fam::Preset>& listed()
{
    static const auto all = [] { std::vector<fam::Preset> v; for (int i = 0; i < (int) kits().size(); ++i) { const auto& p = kits()[(size_t) i]; fam::Preset q { p.name, p.about, {} }; for (const auto& [k, x] : p.values) q.values.push_back ({ paramList()[(size_t) k].id.c_str(), x }); q.values.push_back ({ "volume", levelOf (i) }); v.push_back (q); } return v; }(); return all;
}
juce::AudioProcessor::BusesProperties KickbackProcessor::outputs()      // one for everything, and one for each drum, for whoever wants to mix them by hand
{
    auto b = BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true); for (int i = 0; i < kDrums; ++i) b = b.withOutput (drum (i).name, juce::AudioChannelSet::stereo(), false); return b;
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
KickbackProcessor::KickbackProcessor() : Base (outputs(), "Kickback", settings(), listed())
{
    undos.reserve (64); if (canSolve()) own = std::make_unique<Engine>(); for (auto* p : getParameters()) p->addListener (this);
    holdUndo = true; setCurrentProgram (0); holdUndo = false; undos.clear(); kept = values(); startTimerHz (25);
}
KickbackProcessor::~KickbackProcessor() { stopTimer(); for (auto* p : getParameters()) p->removeListener (this); }
bool KickbackProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false; for (int i = 1; i < l.outputBuses.size(); ++i) if (! l.outputBuses[i].isDisabled() && l.outputBuses[i] != juce::AudioChannelSet::stereo()) return false; return true;
}
void KickbackProcessor::prepareToPlay (double rate, int)
{
    { const juce::ScopedLock lock (making); sr = rate; wasPlaying = false; kept = values(); if (own == nullptr) return; own->prepare (rate, kept); builtOver = own->over (kept); } setLatencySamples (24); follow();
}

// ------------------------------------------------------------------ boards
std::string KickbackProcessor::wiresOf (int d) const { std::vector<Wire> v; for (const auto& w : wires) if (w.a == d || w.b == d) v.push_back (w); return writeWires (v); }
bool KickbackProcessor::build (int d, bool rendering)
{
    if (own == nullptr) return false; const juce::ScopedLock lock (making); const auto i = (size_t) d; const Values v = values(); spice::V k[spice::kVars]; Engine::knobs (v, d, k); std::string why; Built now { text (d), edits[i], wiresOf (d), true };
    auto b = Board::make (now.text, now.edits, d, own->step (v), Engine::world (v), k, wires, &why); if (! rendering && (b == nullptr || d == board())) trouble = juce::String (why); if (b == nullptr) return false;
    b->same = built[i].there && built[i].text == now.text; built[i] = std::move (now); own->insert (std::move (b)); ++boards; return true;
}
void KickbackProcessor::buildPedal()
{
    if (own == nullptr) return; const juce::ScopedLock lock (making); const Values v = values(); const int p = juce::jlimit (0, kPedals - 1, juce::roundToInt (v[PedalP])); builtPedal = p; if (p == 0) { own->insertPedal (nullptr, 0); return; }
    spice::V k[spice::kVars]; Engine::pedalKnobs (v, k); std::string why; own->insertPedal (Board::make (pedalText (p), "", 0, own->step (v), Engine::world (v), k, {}, &why), p);
}
void KickbackProcessor::follow (bool rendering)
{
    if (own == nullptr || arriving.load() > 0) return; const Values v = values();
    if (builtOver != 0 && own->over (v) != builtOver) { const juce::ScopedLock quiet (getCallbackLock()); const juce::ScopedLock lock (making); own->prepare (sr, v); builtOver = own->over (v); }
    if (juce::roundToInt (v[PedalP]) != builtPedal) buildPedal(); if (wanted.load() == builtFor) return;
    const juce::ScopedLock lock (making); builtFor = wanted; for (int d = 0; d < kDrums; ++d) if (built[(size_t) d] != Built { text (d), edits[(size_t) d], wiresOf (d), true }) build (d, rendering);
}
void KickbackProcessor::choose (int d) { drumNow = juce::jlimit (0, (int) kDrums - 1, d); trouble.clear(); if (own != nullptr) own->chosen = board(); ++boards; }
bool KickbackProcessor::touched (int d) const { const auto& t = decks[(size_t) d]; return (! t.empty() && t[0] != '@') || ! schema::noPlaces (edits[(size_t) d]).empty(); }
bool KickbackProcessor::rework (const std::string& text2, const juce::String&)
{
    const auto i = (size_t) board(); if (edits[i] == text2) return true; auto before = snapshot(); hold (edits[i], text2);
    if (own != nullptr && ! build (board())) { hold (edits[i], before.edits[i]); return false; } pushUndo (std::move (before)); told(); return true;
}
void KickbackProcessor::turn (const std::string& part, float factor)
{
    const auto i = (size_t) board(); auto e = spice::Edits::from (edits[i]); if (std::abs (factor - 1) < 1e-4f) e.drop ("set", part); else e.put ("set", part, juce::String (factor, 5).toStdString()); hold (edits[i], e.text()); built[i].edits = edits[i];      // the board that plays is told below: no new one until the hand lets go
    if (const auto c = circuit()) own->turn (board(), c->deck.part (part), factor);
}
static std::string withoutWires (const std::string& t, std::array<bool, kWires>& there)      // the lines that withWires wrote
{
    std::istringstream in (t); std::string l, o; there.fill (false); while (std::getline (in, l)) { const auto w = spice::lower (l); if (w.rfind ("* ---- to other drums", 0) == 0) continue; if ((w.rfind ("rwire", 0) == 0 || w.rfind ("vwire", 0) == 0) && w.size() > 6 && w[5] >= '1' && w[5] <= '4' && w[6] == ' ') { if (w[0] == 'r') there[(size_t) (w[5] - '1')] = true; continue; } o += l + "\n"; } return o;
}
bool KickbackProcessor::powerOn (const std::string& text2, const std::string& newEdits)
{
    if (own == nullptr) return false; const auto i = (size_t) board(); std::array<bool, kWires> there; const auto t = withoutWires (text2, there); std::vector<Wire> left; int n = 0; for (const auto& w : wires) { const bool mine = w.a == board() || w.b == board(); if (! mine || n >= kWires || there[(size_t) n]) left.push_back (w); n += mine; }      // a wire that was taken out of the text is gone
    const Values v = values(); spice::V k[spice::kVars]; Engine::knobs (v, board(), k); std::string why; { const juce::ScopedLock lock (making); if (Board::make (t, newEdits, board(), own->step (v), Engine::world (v), k, left, &why) == nullptr) { trouble = juce::String (why); return false; } }
    pushUndo(); std::string keep2 = t; for (const auto& c : circuits (board())) if (const auto w = c.id[0] == '8' ? std::string() : "@" + std::string (c.id); t == deckText (board(), w)) keep2 = w; hold (decks[i], keep2); hold (edits[i], newEdits); if (left.size() != wires.size()) setWires (left); follow(); told(); return true;
}
void KickbackProcessor::place (const std::string& newEdits, bool undoable, const std::string& ownText)
{
    if (undoable) pushUndo(); const auto i = (size_t) board(); hold (edits[i], newEdits); if (! ownText.empty() && isOwn()) { std::array<bool, kWires> there; hold (decks[i], withoutWires (ownText, there)); built[i].text = text (board()); } built[i].edits = newEdits; told();
}
void KickbackProcessor::asDrawn() { pushUndo(); const auto i = (size_t) board(); hold (edits[i], schema::withPlaces ("", ! isOwn() ? schema::placesOf (edits[i]) : std::vector<schema::Place>())); if (isOwn()) hold (decks[i], {}); follow(); told(); }
void KickbackProcessor::use (const std::string& which2)
{
    const int d = board(); const auto i = (size_t) d; if (decks[i] == which2) return; pushUndo(); const bool was = holdUndo; holdUndo = true; hold (decks[i], which2); hold (edits[i], {});
    const auto deck2 = spice::read (deckText (d, which2)); std::vector<Wire> left; for (const auto& w : wires) if ((w.a != d || deck2.find (w.from) >= 0) && (w.b != d || deck2.find (w.to) >= 0)) left.push_back (w); if (left.size() != wires.size()) setWires (left);      // a wire needs a joint to hold on to
    const auto& a = drum (d); put ({ { at (d, Tone), a.tone }, { at (d, Decay), a.decay }, { at (d, Extra), a.extra } }); holdUndo = was; follow(); told();      // the knobs mean other things now
}

// ------------------------------------------------------------------ from drum to drum
void KickbackProcessor::setWires (std::vector<Wire> v)
{
    { const juce::ScopedLock lock (making); wires = std::move (v); ++wanted; } if (own == nullptr) return; unsigned who[kDrums] {}; for (const auto& w : wires) { who[w.a] |= 1u << w.b; who[w.b] |= 1u << w.a; } for (int d = 0; d < kDrums; ++d) own->wires[d] = who[d];
}
bool KickbackProcessor::join (int a, const std::string& from, int b, const std::string& to, double ohms)
{
    if (a == b) return false; for (int d : { a, b }) { int n = 0; for (const auto& w : wires) n += w.a == d || w.b == d; if (n >= kWires) { trouble = juce::String (drum (d).name) + " has four wires to other drums already. Take one out first"; return false; } }
    pushUndo(); auto v = wires; v.push_back ({ a, b, from, to, ohms }); setWires (std::move (v)); follow(); told(); return true;
}
void KickbackProcessor::unjoin (int i) { if (! juce::isPositiveAndBelow (i, (int) wires.size())) return; pushUndo(); auto v = wires; v.erase (v.begin() + i); setWires (std::move (v)); follow(); told(); }

// ------------------------------------------------------------------ audio
void KickbackProcessor::event (const juce::MidiMessage& m, int at2, const Clock& c, const Values& v)
{
    if (m.isAllSoundOff()) { own->silence(); return; } if (! m.isNoteOn()) return; const int note = m.getNoteNumber(), mode = juce::roundToInt (v[KeysP]); int d = -1, tune = 0;
    if (mode == 0) d = drumOfKey (note); else if (mode == 1) d = note - 36; else { d = drumNow; tune = note - 60; } if (d < 0 || d >= kDrums) return; const float vel = m.getFloatVelocity(); own->hit (d, vel, (float) tune, at2); if (! recording || ! c.running || isNonRealtime()) return;
    const int p = juce::roundToInt (v[PatternP]), n = own->patterns.length[(size_t) p]; const double beat = (c.beat + at2 * c.bpm / 60 / sr) * 4; const auto k = (long long) std::floor (beat + 0.5); const int s = (int) ((k % n + n) % n); auto x = own->patterns.get (p, d, s); x.hit = vel > 0.87f ? 3 : vel < 0.5f ? 1 : 2; x.tune = juce::jlimit (-24, 24, tune); own->patterns.set (p, d, s, x); if ((double) k > beat) own->skip (d, k);      // it has been heard already
}
void KickbackProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals; const int n = buffer.getNumSamples(); buffer.clear(); if (n == 0 || own == nullptr) { midi.clear(); return; } Clock clock;
    if (isNonRealtime()) follow (true);               // an export runs ahead of the window's clock: change boards on the spot
    if (const unsigned e = edition.load(); (e & 1u) == 0) { const Values seen = values(); if (edition.load() == e) kept = seen; } const Values& v = kept;
    clock.bpm = v[Tempo]; const bool host = v[HostP] > 0.5f; if (auto* ph = getPlayHead(); ph != nullptr && host) if (auto pos = ph->getPosition()) { if (auto b = pos->getBpm()) clock.bpm = juce::jlimit (20.0, 900.0, *b); if (auto q = pos->getPpqPosition(); q && pos->getIsPlaying()) { clock.beat = *q; clock.running = true; } }
    const bool free = playOn.load() && ! isNonRealtime() && ! clock.running; if (free) { if (! wasPlaying) freeBeat = 0; clock.beat = freeBeat; clock.running = true; freeBeat += n * clock.bpm / 60 / sr; } wasPlaying = free;
    if (panicRequest.exchange (false)) own->silence(); if (const unsigned t = taps.exchange (0)) for (int d = 0; d < kDrums; ++d) if (t >> d & 1) own->hit (d, 0.72f, 0, 0); for (const auto x : midi) event (x.getMessage(), juce::jlimit (0, n - 1, x.samplePosition), clock, v); midi.clear();
    Engine::Outs outs[kDrums]; const bool each = v[OutsP] > 0.5f; if (each) for (int d = 0; d < kDrums; ++d) if (const auto* bus = getBus (false, d + 1); bus != nullptr && bus->isEnabled()) { auto b = getBusBuffer (buffer, false, d + 1); if (b.getNumChannels() > 1) outs[d] = { b.getWritePointer (0), b.getWritePointer (1) }; }
    auto main = getBusBuffer (buffer, false, 0); own->alone = isNonRealtime(); own->render (main.getWritePointer (0), main.getWritePointer (1), n, v, clock, clock.running, each ? outs : nullptr);
}
juce::MidiFile KickbackProcessor::midi (int p) const
{
    juce::MidiMessageSequence s; const auto& all = own != nullptr ? own->patterns : spare; const int n = all.length[(size_t) p]; const double tick = 960, swing = raw (Swing) * 0.125;
    for (int d = 0; d < kDrums; ++d) for (int i = 0; i < n; ++i)
    {
        const auto x = all.get (p, d, i); if (x.hit == 0) continue; const double at2 = i * 0.25 + (i & 1 ? swing : 0), len = 0.25 / x.rolls; const float v = x.hit == 1 ? kSoft : Engine::velocityOf (x.hit == 2 ? 5.5f : 5.5f + 8.5f * raw (AccentP));
        for (int r = 0; r < x.rolls; ++r) { s.addEvent (juce::MidiMessage::noteOn (1, drum (d).key, v), (at2 + r * len) * tick); s.addEvent (juce::MidiMessage::noteOff (1, drum (d).key), (at2 + (r + 0.9) * len) * tick); }
    }
    s.sort(); s.updateMatchedPairs(); s.addEvent (juce::MidiMessage::endOfTrack(), n * 0.25 * tick); juce::MidiFile f; f.setTicksPerQuarterNote ((int) tick); f.addTrack (s); return f;
}

// ------------------------------------------------------------------ settings, kits, undo
void KickbackProcessor::put (const std::vector<std::pair<int, float>>& all)
{
    const bool was = holdUndo; bool first = true; for (const auto& [p, v] : all)
    {
        auto* prm = param (p); if (prm == nullptr) continue; const float to = prm->convertTo0to1 (v); if (std::abs (prm->getValue() - to) < 1e-7f) continue;
        if (first && ! was) pushUndo(); first = false; holdUndo = true; prm->beginChangeGesture(); prm->setValueNotifyingHost (to); prm->endChangeGesture(); holdUndo = was;
    }
}
juce::String KickbackProcessor::about() const { return userPresetName.isNotEmpty() ? "Your own: " + userPresetName : juce::String::fromUTF8 (kits()[(size_t) juce::jlimit (0, (int) kits().size() - 1, current)].about); }
KickbackProcessor::Snapshot KickbackProcessor::snapshot() const
{
    Snapshot s; for (int i = 0; i < kParams; ++i) s.values.push_back (param (i)->convertFrom0to1 (param (i)->getValue())); s.edits = edits; s.decks = decks; s.wires = writeWires (wires); const auto& all = own != nullptr ? own->patterns : spare; for (int i = 0; i < kPatterns; ++i) s.patterns[(size_t) i] = all.text (i); s.program = current; s.user = userPresetName; return s;
}
void KickbackProcessor::restore (const Snapshot& s)
{
    if (s.values.size() != (size_t) kParams) return; const bool was = holdUndo; holdUndo = true;
    {
        const Arriving hold2 (*this); for (int i = 0; i < kParams; ++i) { auto* r = param (i); const float to = r->convertTo0to1 (s.values[(size_t) i]); if (std::abs (r->getValue() - to) > 1e-7f) r->setValueNotifyingHost (to); }
        { const juce::ScopedLock lock (making); edits = s.edits; decks = s.decks; ++wanted; } if (writeWires (wires) != s.wires) setWires (readWires (s.wires)); for (int i = 0; i < kPatterns; ++i) if (patterns().text (i) != s.patterns[(size_t) i]) patterns().read (i, s.patterns[(size_t) i]); current = s.program; userPresetName = s.user;
    }
    follow(); holdUndo = was; ++boards; told();
}
void KickbackProcessor::pushUndo (Snapshot s) { if (! undos.empty() && undos.back().sameAs (s)) return; undos.push_back (std::move (s)); if (undos.size() > 60) undos.erase (undos.begin()); redos.clear(); }
bool KickbackProcessor::stepBack (std::vector<Snapshot>& from, std::vector<Snapshot>& to) { const auto now = snapshot(); while (! from.empty()) { const auto s = from.back(); from.pop_back(); if (s.sameAs (now)) continue; to.push_back (now); restore (s); return true; } return false; }
void KickbackProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) kits().size())) return; if (! holdUndo) pushUndo(); const bool was = holdUndo; holdUndo = true; const float where = raw (PatternP);
    {
        const Arriving hold2 (*this); Base::setCurrentProgram (i); current = i; userPresetName.clear(); const auto& p = kits()[(size_t) i];
        { const juce::ScopedLock lock (making); for (auto& e : edits) e.clear(); for (auto& d : decks) d.clear(); for (const auto& [id, text2] : p.solder) for (int d = 0; d < kDrums; ++d) if (std::string (id) == drum (d).id) edits[(size_t) d] = text2; for (const auto& [id, c] : p.circuits) for (int d = 0; d < kDrums; ++d) if (std::string (id) == drum (d).id) decks[(size_t) d] = "@" + std::string (c); ++wanted; }
        setWires (readWires (p.wires)); if (keepPatterns) set ("pattern", where); else for (int q = 0; q < kPatterns; ++q) if (q < (int) p.patterns.size()) patterns().read (q, p.patterns[(size_t) q]); else patterns().clear (q);
    }
    if (builtOver != 0) follow(); holdUndo = was; ++boards;
}
void KickbackProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto t = apvts.copyState(); const auto s = snapshot(); t.setProperty ("program", current, nullptr); t.setProperty ("userPreset", userPresetName, nullptr); t.setProperty ("drum", board(), nullptr); t.setProperty ("page", page.load(), nullptr); t.setProperty ("scope", scopeMode.load(), nullptr); t.setProperty ("view", view.load(), nullptr); t.setProperty ("probe", juce::String (probe), nullptr); t.setProperty ("keepPatterns", keepPatterns, nullptr); t.setProperty ("version", 1, nullptr);
    for (int i = 0; i < kDrums; ++i) { const juce::String id (drum (i).id); if (! s.edits[(size_t) i].empty()) t.setProperty ("solder_" + id, juce::String (s.edits[(size_t) i]), nullptr); if (! s.decks[(size_t) i].empty()) t.setProperty ("deck_" + id, juce::String::fromUTF8 (s.decks[(size_t) i].c_str()), nullptr); }
    if (! s.wires.empty()) t.setProperty ("wires", juce::String (s.wires), nullptr); for (int i = 0; i < kPatterns; ++i) t.setProperty ("pattern_" + juce::String::charToString ((juce::juce_wchar) ('A' + i)), juce::String (s.patterns[(size_t) i]), nullptr); if (auto xml = t.createXml()) copyXmlToBinary (*xml, dest);
}
void KickbackProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size); if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return; auto t = juce::ValueTree::fromXml (*xml); const bool was = holdUndo; holdUndo = true;
    {
        const Arriving hold2 (*this); current = juce::jlimit (0, (int) kits().size() - 1, (int) t.getProperty ("program", 0)); userPresetName = t.getProperty ("userPreset").toString(); page = juce::jlimit (0, 1, (int) t.getProperty ("page", 0)); scopeMode = juce::jlimit (0, 1, (int) t.getProperty ("scope", 0)); view = juce::jlimit (0, 2, (int) t.getProperty ("view", 0)); probe = t.getProperty ("probe").toString().toStdString(); keepPatterns = t.getProperty ("keepPatterns", false); drumNow = juce::jlimit (0, (int) kDrums - 1, (int) t.getProperty ("drum", 0)); if (own != nullptr) own->chosen = board();
        { const juce::ScopedLock lock (making); for (int i = 0; i < kDrums; ++i) { const juce::String id (drum (i).id); edits[(size_t) i] = t.getProperty ("solder_" + id).toString().toStdString(); decks[(size_t) i] = t.getProperty ("deck_" + id).toString().toStdString(); } ++wanted; }
        setWires (readWires (t.getProperty ("wires").toString().toStdString())); for (int i = 0; i < kPatterns; ++i) patterns().read (i, t.getProperty ("pattern_" + juce::String::charToString ((juce::juce_wchar) ('A' + i))).toString().toStdString());
        // anything the file doesn't mention goes back to its starting point
        for (auto* q : getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q)) if (! t.getChildWithProperty ("id", r->getParameterID()).isValid()) { juce::ValueTree c ("PARAM"); c.setProperty ("id", r->getParameterID(), nullptr); c.setProperty ("value", r->convertFrom0to1 (r->getDefaultValue()), nullptr); t.appendChild (c, nullptr); }
        apvts.replaceState (t);
    }
    follow(); if (own != nullptr) for (int d = 0; d < kDrums; ++d) if (built[(size_t) d].text != text (d) || built[(size_t) d].edits != edits[(size_t) d]) { hold (edits[(size_t) d], {}); const auto why = trouble; if (! build (d)) { hold (decks[(size_t) d], {}); build (d); } trouble = why; }      // a damaged circuit: the plain one plays instead
    holdUndo = was; ++boards;
}
juce::AudioProcessorEditor* KickbackProcessor::createEditor() { return makeEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KickbackProcessor(); }
