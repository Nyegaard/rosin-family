// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// Every knob, once. The order is how they are read while audio runs; new ones go at the end.
//   X (name in the code, id, name for people, lowest, highest, start, middle of the knob or 0, kind, choices)
#define DB_PARAMS \
    X (BoardP,    "board",    "Circuit",             0, 31, 0, 0, Choice, "Ladder|Rubber|Scream|Hothouse|Unrest|Your own|Howl|Rasp|Silk|Tide|Frostbite|Prism|Briefcase|Quake|Walnut|Halo|Cathedral|Crossroads|Origami|Concertina|Firefly|Stinger|Venetian|Bobbin|Lighthouse|Pendulum|Carillon|Vesper|Treadle|Gnat|Honeycomb|Carousel") \
    X (WaveA,     "waveA",    "Oscillator A",        0, 3, 0, 0, Choice, "Saw|Square|Triangle|Sine") \
    X (LevelA,    "levelA",   "Level A",             0, 1, 0.8, 0, Pct, nullptr) \
    X (WaveB,     "waveB",    "Oscillator B",        0, 3, 0, 0, Choice, "Saw|Square|Triangle|Sine") \
    X (LevelB,    "levelB",   "Level B",             0, 1, 0, 0, Pct, nullptr) \
    X (SemiB,     "semiB",    "Tune B",              -36, 36, 0, 0, Int, nullptr) \
    X (FineB,     "fineB",    "Fine B",              -50, 50, 5, 0, Cents, nullptr) \
    X (Sync,      "sync",     "B follows A",         0, 1, 0, 0, Bool, nullptr) \
    X (Width,     "width",    "Pulse width",         0.04, 0.96, 0.5, 0, Pct, nullptr) \
    X (SubP,      "sub",      "Sub",                 0, 1, 0, 0, Pct, nullptr) \
    X (NoiseP,    "noise",    "Noise",               0, 1, 0, 0, Pct, nullptr) \
    X (Drive,     "drive",    "Drive",               0, 1, 0.4, 0, Pct, nullptr) \
    X (Cutoff,    "cutoff",   "Cutoff",              20, 20000, 1200, 700, Hz, nullptr) \
    X (Res,       "res",      "Resonance",           0, 1.1, 0.25, 0, Pct, nullptr) \
    X (Shape,     "shape",    "Slope",               0, 1, 0, 0, Pct, nullptr) \
    X (EnvCut,    "envCut",   "Envelope to cutoff",  -8, 8, 2, 0, Oct, nullptr) \
    X (Track,     "track",    "Follow keys",         0, 1, 0.4, 0, Pct, nullptr) \
    X (AttackF,   "attackF",  "Filter attack",       0.001, 8, 0.002, 0.2, Sec, nullptr) \
    X (DecayF,    "decayF",   "Filter decay",        0.01, 12, 0.4, 0.6, Sec, nullptr) \
    X (SustainF,  "sustainF", "Filter sustain",      0, 1, 0.3, 0, Pct, nullptr) \
    X (ReleaseF,  "releaseF", "Filter release",      0.005, 12, 0.3, 0.5, Sec, nullptr) \
    X (AttackA,   "attackA",  "Attack",              0.001, 8, 0.003, 0.2, Sec, nullptr) \
    X (DecayA,    "decayA",   "Decay",               0.01, 12, 0.6, 0.6, Sec, nullptr) \
    X (SustainA,  "sustainA", "Sustain",             0, 1, 0.8, 0, Pct, nullptr) \
    X (ReleaseA,  "releaseA", "Release",             0.005, 12, 0.25, 0.5, Sec, nullptr) \
    X (LfoWave,   "lfoWave",  "LFO shape",           0, 4, 0, 0, Choice, "Triangle|Sine|Square|Fall|Chance") \
    X (LfoSync,   "lfoSync",  "LFO tempo",           0, 13, 0, 0, Choice, "Free|4 bars|2 bars|1 bar|1/2|1/4 dot|1/4|1/4 tri|1/8 dot|1/8|1/8 tri|1/16|1/16 tri|1/32") \
    X (LfoRate,   "lfoRate",  "LFO speed",           0.02, 40, 3, 2, Rate, nullptr) \
    X (LfoPitch,  "lfoPitch", "LFO to pitch",        0, 12, 0, 1, Semis, nullptr) \
    X (LfoWidth,  "lfoWidth", "LFO to width",        0, 1, 0, 0, Pct, nullptr) \
    X (LfoCut,    "lfoCut",   "LFO to cutoff",       0, 5, 0, 1.2, Oct, nullptr) \
    X (LfoBend,   "lfoBend",  "LFO to bends",        0, 1, 0, 0, Pct, nullptr) \
    X (Mode,      "mode",     "Notes",               0, 3, 0, 0, Choice, "Eight|One|Sliding|Unison") \
    X (Glide,     "glide",    "Glide",               0, 2, 0, 0.2, Sec, nullptr) \
    X (Detune,    "detune",   "Detune",              0, 60, 12, 14, Cents, nullptr) \
    X (Spread,    "spread",   "Spread",              0, 1, 0.5, 0, Pct, nullptr) \
    X (Octave,    "octave",   "Octave",              -3, 3, 0, 0, Int, nullptr) \
    X (BendRange, "bendRange","Pitch wheel",         0, 24, 2, 0, Int, nullptr) \
    X (VelAmp,    "velAmp",   "Velocity to volume",  0, 1, 0.5, 0, Pct, nullptr) \
    X (VelCut,    "velCut",   "Velocity to cutoff",  0, 5, 0.6, 1.2, Oct, nullptr) \
    X (WheelCut,  "wheelCut", "Mod wheel to cutoff", 0, 6, 2, 0, Oct, nullptr) \
    X (WheelBend, "wheelBend","Mod wheel to bends",  0, 1, 0, 0, Pct, nullptr) \
    X (Supply,    "supply",   "Supply",              0.15, 1.5, 1, 0, Pct, nullptr) \
    X (Battery,   "battery",  "Tired battery",       0, 1, 0, 0, Pct, nullptr) \
    X (Celsius,   "celsius",  "Temperature",         -40, 120, 27, 0, Deg, nullptr) \
    X (Tolerance, "tolerance","Tolerance",           0, 1, 0.2, 0, Pct, nullptr) \
    X (Serial,    "serial",   "Serial number",       1, 9999, 417, 0, Int, nullptr) \
    X (Bend1,     "bend1",    "Bend 1",              0, 1, 1, 0, Pct, nullptr) \
    X (Bend2,     "bend2",    "Bend 2",              0, 1, 1, 0, Pct, nullptr) \
    X (Bend3,     "bend3",    "Bend 3",              0, 1, 1, 0, Pct, nullptr) \
    X (Bend4,     "bend4",    "Bend 4",              0, 1, 1, 0, Pct, nullptr) \
    X (PedalP,    "pedal",    "Pedal",               0, 4, 0, 0, Choice, "None|Fuzz|Green Drive|Valve Stage|Four Phases") \
    X (Amount,    "amount",   "Pedal amount",        0, 1, 0.5, 0, Pct, nullptr) \
    X (Tone,      "tone",     "Pedal tone",          0, 1, 0.6, 0, Pct, nullptr) \
    X (PedalOut,  "pedalOut", "Pedal level",         -24, 12, 0, 0, Db, nullptr) \
    X (PedalRate, "pedalRate","Pedal speed",         0.03, 9, 0.35, 0.8, Rate, nullptr) \
    X (Chorus,    "chorus",   "Chorus",              0, 1, 0, 0, Pct, nullptr) \
    X (Echo,      "echo",     "Echo",                0, 1, 0, 0, Pct, nullptr) \
    X (EchoTime,  "echoTime", "Echo time",           0, 7, 3, 0, Choice, "1/4 dot|1/4|1/4 tri|1/8 dot|1/8|1/8 tri|1/16|1/2") \
    X (EchoBack,  "echoBack", "Repeats",             0, 0.95, 0.4, 0, Pct, nullptr) \
    X (Room,      "room",     "Room",                0, 1, 0.1, 0, Pct, nullptr) \
    X (RoomSize,  "roomSize", "Room length",         0.2, 10, 1.6, 2, Sec, nullptr) \
    X (Volume,    "volume",   "Volume",              -24, 18, 0, 0, Db, nullptr) \
    X (Quality,   "quality",  "Steps",               0, 1, 0, 0, Choice, "Normal|Fine")

#include <array>
namespace db
{
enum Param {
#define X(e, id, name, lo, hi, def, mid, kind, choices) e,
    DB_PARAMS
#undef X
    kParams };
using Values = std::array<float, (size_t) kParams>;
inline const Values& defaults() { static const Values v {
#define X(e, id, name, lo, hi, def, mid, kind, choices) (float) (def),
    DB_PARAMS
#undef X
    }; return v; }
inline int paramNamed (const char* id)
{
    static const char* const ids[] {
#define X(e, id, name, lo, hi, def, mid, kind, choices) id,
    DB_PARAMS
#undef X
    }; for (int i = 0; i < kParams; ++i) { const char *a = ids[i], *b = id; while (*a && *a == *b) { ++a; ++b; } if (*a == *b) return i; } return -1;
}
enum { kOwn = 5, kBoards = 32, kPedals = 5 };     // your own board stands between the first five and the ones after real synths, so that old songs find theirs; the pedals, the first of which is none
}
