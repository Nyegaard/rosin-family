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
const char* deckText (int i)
{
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
