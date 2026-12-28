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
        put ({ 0 }, "77", "TR-77", "A coil of sixteen henries and a capacitor, given a push. No transistor in it at all, and nothing that bends: a soft, dark knock out of a wooden box.");
        put ({ 1 }, "77", "TR-77", "A coil for the drum, and hiss that one transistor lets through for the snares. More of a brush than a stick.");
        put ({ 5 }, "77", "TR-77", "A coil that a resistor stops almost before it starts. Four thousandths of a second of wood.");
        put ({ 6 }, "77", "TR-77", "Its tambourine, where the hand clap is, since this machine had none: hiss through a coil at 4400 Hz that takes its time.");
        put ({ 7 }, "77", "TR-77", "Its one hi-hat: hiss that a single transistor lets through until it runs out of current, and a coil that lifts the top. Soft as a brush.");
        put ({ 8 }, "77", "TR-77", "Its guiro, where the open hat is, since this machine had none: two transistors turn each other off some eighty times a second, and each time a breath of hiss gets out.");
        put ({ 9 }, "77", "TR-77", "Hiss that a single transistor lets through, from two capacitors: one that is empty at once and one that stays.");
        put ({ 10 }, "77", "TR-77", "Two coils hit by the same pulse, a whole tone and a bit apart. No squares, no filter: two small bells made of wire.");
        put ({ 11 }, "77", "TR-77", "Its low conga: a coil of ten henries and a capacitor, given a push.");
        put ({ 12, 13 }, "77", "TR-77", "One of its two bongos: a coil of ten henries and a capacitor, given a push.");
        put ({ 14 }, "77", "TR-77", "A coil and a capacitor, given a push. It rings for as long as the wire is good.");
        put ({ 15 }, "77", "TR-77", "The hat's circuit with a smaller capacitor: a breath of hiss that comes up slowly for a moment, and is gone.");
        put ({ 0 }, "78", "CR-78", "One transistor whose way out runs back into its way in over four capacitors, a hair short of humming for ever. Rounder and longer than the coil it replaced.");
        put ({ 1 }, "78", "CR-78", "One transistor that rings over three capacitors, and hiss that another one lets through. Short, dry and papery.");
        put ({ 5 }, "78", "CR-78", "Still a coil, as in the machines before it, stopped by a resistor almost before it starts.");
        put ({ 6 }, "78", "CR-78", "Its tambourine, where the hand clap is, since this machine had none: hiss through a coil at 4400 Hz.");
        put ({ 7 }, "78", "CR-78", "Its one hi-hat: hiss that a single transistor lets through until it runs out of current, and a coil that lifts the top.");
        put ({ 8 }, "78", "CR-78", "Its metallic beat, where the open hat is, since this machine had none: three square waves that have nothing to do with each other, through one transistor and a coil.");
        put ({ 8 }, "78g", "CR-78 Guiro", "Its guiro, where the open hat is, since this machine had none: two transistors turn each other off some eighty times a second, and each time a breath of hiss gets out.");
        put ({ 9 }, "78", "CR-78", "Hiss that a single transistor lets through, from two capacitors: one that is empty at once and one that stays.");
        put ({ 10 }, "78", "CR-78", "Two transistors that hum all day at 800 and 555 Hz, and a third one that opens the door. Hollow, small and friendly.");
        put ({ 11 }, "78", "CR-78", "Its low conga: one transistor a hair short of humming, and a push.");
        put ({ 12, 13 }, "78", "CR-78", "One of its two bongos: one transistor a hair short of humming, and a push.");
        put ({ 14 }, "78", "CR-78", "Still a coil and a capacitor, given a push, as in the machines before it.");
        put ({ 15 }, "78", "CR-78", "The hat's circuit with a smaller capacitor: a breath of hiss, and gone.");
        put ({ 0 }, "501", "MFB-501", "A sixth of a cheap chip that was meant to turn yes into no. Ask it for both at once and it rings, and when it is hit too hard it goes flat at the top.");
        put ({ 1 }, "501", "MFB-501", "Two sixths of that chip: one rings, and one is held half way for a moment and lets hiss through.");
        put ({ 3 }, "501", "MFB-501", "Its one tom: a sixth of that chip, asked to turn yes into no and no into yes at once.");
        put ({ 5, 14 }, "501", "MFB-501", "One of its two pieces of wood: a sixth of that chip, asked to turn yes into no and no into yes at once.");
        put ({ 7 }, "501", "MFB-501", "Hiss through a sixth of that chip, which is held against its stop until the trigger pulls it half way.");
        put ({ 8 }, "501", "MFB-501", "Its short cymbal, where the open hat is, since this machine had none: hiss through a sixth of that chip, held half way for a moment.");
        put ({ 9 }, "501", "MFB-501", "Its long cymbal: the short one's circuit with a bigger capacitor behind it.");
        put ({ 12, 13 }, "501", "MFB-501", "One of its two bongos: a sixth of that chip, asked to turn yes into no and no into yes at once.");
        put ({ 0 }, "side", "Side Man", "A radio valve that is held a hair short of humming, and given a push. While it is pushed hard it runs a little fast, and that is the thump.");
        put ({ 1 }, "side", "Side Man", "Its brush, where the snare is, since this machine had none: hiss through a radio valve that takes its time to close, and a coil that shivers seventeen times a second.");
        put ({ 3, 4 }, "side", "Side Man", "One of its two toms: a radio valve that is held a hair short of humming, and given a push.");
        put ({ 5 }, "side", "Side Man", "Its wood block, where the rim shot is: a radio valve that is held a hair short of humming, and given a push.");
        put ({ 9 }, "side", "Side Man", "Hiss through a radio valve that never quite closes, so that it fades and fades, and a coil that shivers seventeen times a second.");
        put ({ 12, 13 }, "side", "Side Man", "One of its two temple blocks, where the congas are: a radio valve that is held a hair short of humming, and given a push.");
        put ({ 14 }, "side", "Side Man", "The circuit of its blocks once more, with the smallest capacitors of all.");
        put ({ 15 }, "side", "Side Man", "Hiss that a radio valve lets through for a moment, and a coil that shivers seventeen times a second.");
        put ({ 0 }, "uds", "Lell UDS", "The Soviet answer to the hexagons: a triangle that falls with its own loudness, and a click from an op-amp a hair short of whistling. Built from single parts.");
        put ({ 1 }, "uds", "Lell UDS", "A triangle that falls with its own loudness and a band of hiss, each let through by a pair of transistors. Built from single parts.");
        put ({ 2, 3, 4 }, "uds", "Lell UDS", "A triangle that falls with its own loudness: the sound of a hexagon on a stand, and of 1987. Built from single parts.");
        put ({ 0 }, "udsb", "Lell UDS, chips", "The same drum synth after its other drawing, with three chips in it. A transistor empties the envelopes, so the drum dies away in a straight line.");
        put ({ 1 }, "udsb", "Lell UDS, chips", "The same drum synth after its other drawing, with three chips in it. A transistor empties the envelopes, so drum and hiss die away in a straight line.");
        put ({ 2, 3, 4 }, "udsb", "Lell UDS, chips", "The same drum synth after its other drawing, with three chips in it. A transistor empties the envelopes, so the drum dies away in a straight line.");
        return v;
    }(); return all[(size_t) std::clamp (d, 0, kDrums - 1)];
}
static char letterOf (const std::string& id) { return id == "78g" ? 'g' : id == "78" ? '8' : id == "udsb" ? 'v' : id[0]; }      // what its circuits and their places are called by: bd6 is the TR-606's bass drum, bd7 the TR-77's, bd8 the CR-78's, bd5 the MFB-501's, bds the Side Man's, bdu and bdv the Lell' UDS's after its two drawings
std::string planOf (int d, const std::string& which) { const std::string id (drum (d).id); if (which.size() > 1 && which[0] == '@') for (const auto& c : circuits (d)) if (which.substr (1) == c.id && c.id[0] != '8') return id + letterOf (c.id); return id; }
const char* deckText (int i, const std::string& which)
{
    if (const auto plan = planOf (i, which); plan.size() == 3)
    {
        static const std::vector<std::pair<std::string, std::string>> more { { "bd6", DECK (bd6) }, { "sd6", DECK (sd6) }, { "lt6", DECK (lt6) }, { "ht6", DECK (ht6) }, { "ch6", DECK (ch6) }, { "oh6", DECK (oh6) }, { "cy6", DECK (cy6) },
            { "bd9", DECK (bd9) }, { "sd9", DECK (sd9) }, { "lt9", DECK (lt9) }, { "mt9", DECK (mt9) }, { "ht9", DECK (ht9) }, { "rs9", DECK (rs9) }, { "cp9", DECK (cp9) },
            { "bd1", DECK (bd1) }, { "sd1", DECK (sd1) }, { "cp1", DECK (cp1) }, { "ch1", DECK (ch1) }, { "oh1", DECK (oh1) }, { "cy1", DECK (cy1) },
            { "bd7", DECK (bd7) }, { "lc7", DECK (lc7) }, { "mc7", DECK (mc7) }, { "hc7", DECK (hc7) }, { "cl7", DECK (cl7) }, { "rs7", DECK (rs7) }, { "cb7", DECK (cb7) }, { "cy7", DECK (cy7) }, { "ch7", DECK (ch7) }, { "ma7", DECK (ma7) }, { "cp7", DECK (cp7) }, { "sd7", DECK (sd7) }, { "oh7", DECK (oh7) },
            { "bd8", DECK (bd8) }, { "lc8", DECK (lc8) }, { "mc8", DECK (mc8) }, { "hc8", DECK (hc8) }, { "cl8", DECK (cl8) }, { "rs8", DECK (rs8) }, { "sd8", DECK (sd8) }, { "cy8", DECK (cy8) }, { "ch8", DECK (ch8) }, { "ma8", DECK (ma8) }, { "cp8", DECK (cp8) }, { "oh8", DECK (oh8) }, { "cb8", DECK (cb8) }, { "ohg", DECK (ohg) },
            { "bd5", DECK (bd5) }, { "mt5", DECK (mt5) }, { "mc5", DECK (mc5) }, { "hc5", DECK (hc5) }, { "rs5", DECK (rs5) }, { "cl5", DECK (cl5) }, { "ch5", DECK (ch5) }, { "oh5", DECK (oh5) }, { "cy5", DECK (cy5) }, { "sd5", DECK (sd5) },
            { "bds", DECK (bds) }, { "sds", DECK (sds) }, { "mts", DECK (mts) }, { "hts", DECK (hts) }, { "rss", DECK (rss) }, { "mcs", DECK (mcs) }, { "hcs", DECK (hcs) }, { "cls", DECK (cls) }, { "mas", DECK (mas) }, { "cys", DECK (cys) },
            { "bdu", DECK (bdu) }, { "sdu", DECK (sdu) }, { "ltu", DECK (ltu) }, { "mtu", DECK (mtu) }, { "htu", DECK (htu) }, { "bdv", DECK (bdv) }, { "sdv", DECK (sdv) }, { "ltv", DECK (ltv) }, { "mtv", DECK (mtv) }, { "htv", DECK (htv) } };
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
