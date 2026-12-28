// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The sixteen drums, and every knob, once.
//
// Each drum has the same row of knobs, whether its circuit uses them all or not; the general ones come after. The order is
// how they are kept in a song, so new ones go at the end.
#include <array>
#include <string>
#include <vector>

namespace kb
{
inline constexpr int kDrums = 16, kPedals = 5, kPatterns = 8, kSteps = 32, kPerDrum = 9;
enum DrumParam { Level, Tone, Decay, Extra, Tune, Pan, Dirt, Send, Mute };

//   X (name in the code, id, name for people, lowest, highest, start, middle of the knob or 0, kind, choices)
#define KB_PARAMS \
    X (Tempo,     "tempo",     "Tempo",            40, 240, 124, 0, Bpm, nullptr) \
    X (Swing,     "swing",     "Swing",            0, 1, 0, 0, Pct, nullptr) \
    X (AccentP,   "accent",    "Accent",           0, 1, 0.8, 0, Pct, nullptr) \
    X (PatternP,  "pattern",   "Pattern",          0, 7, 0, 0, Choice, "A|B|C|D|E|F|G|H") \
    X (HostP,     "host",      "With the host",    0, 1, 1, 0, Bool, nullptr) \
    X (KeysP,     "keys",      "Keys",             0, 2, 0, 0, Choice, "Drum map|Sixteen in a row|This drum, by pitch") \
    X (Machines,  "machines",  "Machines",         1, 4, 1, 0, Int, nullptr) \
    X (Spread,    "spread",    "Spread",           0, 1, 0.6, 0, Pct, nullptr) \
    X (Metal,     "metal",     "Six squares",      -24, 24, 0, 0, Semis, nullptr) \
    X (Supply,    "supply",    "Supply",           0.3, 1.5, 1, 0, Pct, nullptr) \
    X (Celsius,   "celsius",   "Temperature",      -40, 120, 27, 0, Deg, nullptr) \
    X (Tolerance, "tolerance", "Tolerance",        0, 1, 0.2, 0, Pct, nullptr) \
    X (Serial,    "serial",    "Serial number",    1, 9999, 808, 0, Int, nullptr) \
    X (PedalP,    "pedal",     "Pedal",            0, 4, 0, 0, Choice, "None|Fuzz|Green Drive|Valve Stage|Four Phases") \
    X (Amount,    "amount",    "Pedal amount",     0, 1, 0.4, 0, Pct, nullptr) \
    X (ToneP,     "tone",      "Pedal tone",       0, 1, 0.6, 0, Pct, nullptr) \
    X (PedalOut,  "pedalOut",  "Pedal level",      -24, 12, 0, 0, Db, nullptr) \
    X (PedalRate, "pedalRate", "Pedal speed",      0.03, 9, 0.35, 0.8, Rate, nullptr) \
    X (Echo,      "echo",      "Echo",             0, 1, 0, 0, Pct, nullptr) \
    X (EchoTime,  "echoTime",  "Echo time",        0, 7, 3, 0, Choice, "1/4 dot|1/4|1/4 tri|1/8 dot|1/8|1/8 tri|1/16|1/2") \
    X (EchoBack,  "echoBack",  "Repeats",          0, 0.95, 0.4, 0, Pct, nullptr) \
    X (Room,      "room",      "Room",             0, 1, 0.15, 0, Pct, nullptr) \
    X (RoomSize,  "roomSize",  "Room length",      0.2, 10, 0.9, 2, Sec, nullptr) \
    X (Volume,    "volume",    "Volume",           -24, 18, 0, 0, Db, nullptr) \
    X (Quality,   "quality",   "Steps",            0, 1, 0, 0, Choice, "Normal|Fine") \
    X (OutsP,     "outs",      "Outputs",          0, 1, 0, 0, Choice, "One|One each")

namespace kinds { enum Kind { Pct, Sec, Rate, Semis, Deg, Db, Choice, Bool, Int, Bpm, Side }; }
enum Param { kFirst = kDrums * kPerDrum - 1,
#define X(e, id, name, lo, hi, def, mid, kind, choices) e,
    KB_PARAMS
#undef X
    kParams };
using Values = std::array<float, (size_t) kParams>;
constexpr int at (int drum, int p) { return drum * kPerDrum + p; }
const Values& defaults();
struct ParamAbout { std::string id, name; float lo, hi, def, mid; kinds::Kind kind; const char* choices; };
const std::vector<ParamAbout>& paramList();
int paramNamed (const std::string& id);              // or -1

struct DrumAbout
{
    const char *id, *name, *brief;                   // brief: two letters for the panel
    int key;                                         // in the General MIDI drum map
    std::array<int, 2> also;                         // other keys of that map that mean the same drum
    float level, tone, decay, extra, pan, send;      // where its knobs start
    float gain;                                      // brings the circuits to the same loudness
    bool metal;                                      // it is made of the six square waves
};
const DrumAbout& drum (int);
const char* deckText (int drum, const std::string& which = {});      // the circuits it comes with. which: nothing for the TR-808's, or "@606", "@909", "@110", "@77", "@78", "@78g", "@501", "@side", "@uds" and "@udsb"
struct CircuitAbout { const char *id, *name, *how; };      // how: a few words for the window. The first one of each drum has them there
const std::vector<CircuitAbout>& circuits (int drum);      // the ones a drum can have, the TR-808's first
std::string planOf (int drum, const std::string& which);      // its section in places.txt
const char* pedalText (int pedal);
int drumOfKey (int note);                            // General MIDI, or -1
} // namespace kb
