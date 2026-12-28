// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Kit.h"
#include "Decks.h"
#include <algorithm>

namespace kb
{
const DrumAbout& drum (int i)
{
    static const std::array<DrumAbout, kDrums> all { {
        //  id   name           brief key  also        level tone  decay extra pan   send  gain  metal
        { "bd", "Bass Drum",    "BD", 36, { 35, -1 }, 0.75f, 0.5f, 0.5f, 0.5f, 0.f,   0.f,  1.15f, false },
        { "sd", "Snare Drum",   "SD", 38, { 40, -1 }, 0.7f,  0.5f, 0.5f, 0.6f, 0.f,   0.4f, 0.9f, false },
        { "lt", "Low Tom",      "LT", 41, { 43, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, -0.3f, 0.3f, 0.6f, false },
        { "mt", "Mid Tom",      "MT", 45, { 47, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, 0.f,   0.3f, 0.6f, false },
        { "ht", "High Tom",     "HT", 50, { 48, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, 0.3f,  0.3f, 0.57f, false },
        { "rs", "Rim Shot",     "RS", 37, { -1, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, 0.1f,  0.4f, 0.8f, false },
        { "cp", "Hand Clap",    "CP", 39, { -1, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, 0.f,   0.5f, 0.27f, false },
        { "ch", "Closed Hat",   "CH", 42, { 44, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, 0.15f, 0.1f, 0.36f, true },
        { "oh", "Open Hat",     "OH", 46, { -1, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, 0.15f, 0.2f, 0.21f, true },
        { "cy", "Cymbal",       "CY", 49, { 51, 57 }, 0.7f,  0.5f, 0.5f, 0.5f, -0.2f, 0.3f, 0.27f, true },
        { "cb", "Cow Bell",     "CB", 56, { -1, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, -0.1f, 0.3f, 1.1f, true },
        { "lc", "Low Conga",    "LC", 64, { -1, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, -0.4f, 0.3f, 0.55f, false },
        { "mc", "Mid Conga",    "MC", 63, { -1, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, 0.1f,  0.3f, 0.8f, false },
        { "hc", "High Conga",   "HC", 62, { -1, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, 0.4f,  0.3f, 0.55f, false },
        { "cl", "Claves",       "CL", 75, { -1, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, -0.35f, 0.4f, 0.55f, false },
        { "ma", "Maracas",      "MA", 70, { 69, -1 }, 0.7f,  0.5f, 0.5f, 0.5f, 0.35f, 0.2f, 0.5f, false },
    } };
    return all[(size_t) std::clamp (i, 0, kDrums - 1)];
}

int drumOfKey (int note) { for (int i = 0; i < kDrums; ++i) { const auto& d = drum (i); if (d.key == note || d.also[0] == note || d.also[1] == note) return i; } return -1; }

const std::vector<ParamAbout>& paramList()
{
    static const auto all = []
    {
        std::vector<ParamAbout> v; using namespace kinds;
        for (int i = 0; i < kDrums; ++i)
        {
            const auto& d = drum (i); const auto add = [&] (const char* id, const char* name, float lo, float hi, float def, Kind k) { v.push_back ({ std::string (d.id) + "." + id, std::string (d.name) + " " + name, lo, hi, def, 0.f, k, nullptr }); };
            add ("level", "level", 0, 1, d.level, Pct); add ("tone", "tone", 0, 1, d.tone, Pct); add ("decay", "decay", 0, 1, d.decay, Pct); add ("extra", "extra", 0, 1, d.extra, Pct); add ("tune", "tune", -24, 24, 0, Semis);
            add ("pan", "pan", -1, 1, d.pan, Side); add ("dirt", "dirt", 0, 1, 1, Pct); add ("send", "send", 0, 1, d.send, Pct); add ("mute", "mute", 0, 1, 0, Bool);
        }
#define X(e, id, name, lo, hi, def, mid, kind, choices) v.push_back ({ id, name, (float) (lo), (float) (hi), (float) (def), (float) (mid), kinds::kind, choices });
        KB_PARAMS
#undef X
        return v;
    }(); return all;
}
const Values& defaults() { static const auto v = [] { Values x {}; for (int i = 0; i < kParams; ++i) x[(size_t) i] = paramList()[(size_t) i].def; return x; }(); return v; }
int paramNamed (const std::string& id) { const auto& l = paramList(); for (size_t i = 0; i < l.size(); ++i) if (l[i].id == id) return (int) i; return -1; }

#define DECK(x) std::string (Decks::x##_cir, (size_t) Decks::x##_cirSize)
const std::vector<CircuitAbout>& circuits (int d)
{
    static const auto all = []
    {
        std::array<std::vector<CircuitAbout>, kDrums> v; for (auto& x : v) x.push_back ({ "808", "TR-808", nullptr }); const auto put = [&] (std::initializer_list<int> ds, const char* id, const char* name, const char* how) { for (int q : ds) v[(size_t) q].push_back ({ id, name, how }); };
        put ({ 0 }, "606", "TR-606", "Two bells at 60 and 129 Hz, hit by the same pulse and mixed. Nothing bends and nothing clicks: a small, dry, polite thump.");
        put ({ 1 }, "606", "TR-606", "One bell that starts high and falls to 205 Hz, and hiss that a single transistor chops up. Thin, quick and sharp.");
        put ({ 2, 4 }, "606", "TR-606", "A bell held up by an envelope for the first moment, so that it falls into its pitch, and a little dark hiss behind it.");
        put ({ 7 }, "606", "TR-606", "Six square waves at other pitches than the TR-808's, chopped by a transistor whose supply is the envelope. Dry, bright and busy.");
        put ({ 8 }, "606", "TR-606", "The closed hat's circuit with a slower envelope. On the original the clock of the tempo cuts it off, here the Decay knob does; and the closed hat, as ever.");
        put ({ 9 }, "606", "TR-606", "The six squares in two bands, each chopped by a transistor of its own: a quick one for the top, a slow one for the body.");
        put ({ 0 }, "909", "TR-909", "Not a bell but an oscillator: a triangle that starts high and falls to 54 Hz, rounded by two diodes. Click and hiss come from a circuit of their own. The sound of house.");
        put ({ 1 }, "909", "TR-909", "Two oscillators that start together on every hit and fall together, and hiss in two halves: a low one that stays, a high one that is gone at once.");
        put ({ 2, 3, 4 }, "909", "TR-909", "Three oscillators that start together on every hit and fall together, each with a volume of its own, and a puff of hiss on top.");
        put ({ 5 }, "909", "TR-909", "Three bells hit so hard that they run into their own limits, then two diodes that flatten what is left. All bite.");
        put ({ 6 }, "909", "TR-909", "The TR-808's idea with other parts: hiss through a gate that opens three times in a row and once more slowly, and a room behind it.");
        put ({ 0 }, "110", "DR-110", "One transistor whose way out runs back into its way in over four capacitors, a hair short of humming for ever. Round, short and small, out of a box that ran on four batteries.");
        put ({ 1 }, "110", "DR-110", "One transistor that rings over three capacitors, and hiss chopped up by another. More paper than wood.");
        put ({ 6 }, "110", "DR-110", "Three quick pulses open the hiss three times, and a fourth on a line of its own opens it twice over: once for the last hand, once for the room.");
        put ({ 7 }, "110", "DR-110", "Four square waves and a little hiss, chopped by a transistor whose supply is the envelope. Thin and quick, like a match.");
        put ({ 8 }, "110", "DR-110", "The closed hat's circuit with a slower envelope, and the closed hat empties it, as on the original.");
        put ({ 9 }, "110", "DR-110", "Four squares and hiss in two bands. The top starts at once; the body has to be filled first, so it swells up behind the stroke.");
        return v;
    }(); return all[(size_t) std::clamp (d, 0, kDrums - 1)];
}
std::string planOf (int d, const std::string& which) { const std::string id (drum (d).id); if (which.size() > 1 && which[0] == '@') for (const auto& c : circuits (d)) if (which.substr (1) == c.id && c.id[0] != '8') return id + c.id[0]; return id; }
const char* deckText (int i, const std::string& which)
{
    if (const auto plan = planOf (i, which); plan.size() == 3)
    {
        static const std::vector<std::pair<std::string, std::string>> more { { "bd6", DECK (bd6) }, { "sd6", DECK (sd6) }, { "lt6", DECK (lt6) }, { "ht6", DECK (ht6) }, { "ch6", DECK (ch6) }, { "oh6", DECK (oh6) }, { "cy6", DECK (cy6) },
            { "bd9", DECK (bd9) }, { "sd9", DECK (sd9) }, { "lt9", DECK (lt9) }, { "mt9", DECK (mt9) }, { "ht9", DECK (ht9) }, { "rs9", DECK (rs9) }, { "cp9", DECK (cp9) },
            { "bd1", DECK (bd1) }, { "sd1", DECK (sd1) }, { "cp1", DECK (cp1) }, { "ch1", DECK (ch1) }, { "oh1", DECK (oh1) }, { "cy1", DECK (cy1) } };
        for (const auto& [name, text] : more) if (name == plan) return text.c_str();
    }
    static const std::array<std::string, kDrums> all { DECK (bd), DECK (sd), DECK (lt), DECK (mt), DECK (ht), DECK (rs), DECK (cp), DECK (ch), DECK (oh), DECK (cy), DECK (cb), DECK (lc), DECK (mc), DECK (hc), DECK (cl), DECK (ma) };
    return all[(size_t) std::clamp (i, 0, kDrums - 1)].c_str();
}
const char* pedalText (int pedal)
{
    static const std::array<std::string, 4> all { DECK (fuzz), DECK (drive), DECK (valve), DECK (phase) };
    return all[(size_t) std::clamp (pedal - 1, 0, 3)].c_str();
}
#undef DECK
} // namespace kb
