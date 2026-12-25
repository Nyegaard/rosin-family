// SPDX-License-Identifier: AGPL-3.0-or-later
// The circuits it comes with: the files in deadbug\decks, built in
#include <algorithm>
#include "Live.h"
#include "Params.h"
#include "Decks.h"

namespace db
{
const BoardAbout& aboutBoard (int board)
{
    static const BoardAbout all[kBoards]
    {
        { "Ladder", "ladder", "", "Ten transistors in a ladder: the big modular sound of the late sixties" },
        { "Rubber", "rubber", "", "A ladder of diodes: the small silver bass machine of 1982" },
        { "Scream", "scream", "", "Two bridges of diodes that can't keep up: it screams" },
        { "Hothouse", "hothouse", "", "The ladder built from radio valves, on twelve hundred volts. Please do not build it at home" },
        { "Unrest", "unrest", "", "Chua's circuit, 1983: a circuit made to be unpredictable, played with keys" },
        { "Your own", "", "", "A board of your own, written as text" },
        { "Howl", "howl", "KORG MS-20 filter, later version", "Growls before it whistles: two transconductance amplifiers and six diodes" },
        { "Rasp", "rasp", "KORG MS-20 filter, first version", "Two transistors that stand in as resistors. Dirty in the middle" },
        { "Silk", "silk", "ARP 4072 filter, 2600 and Odyssey", "Four stages that work with currents instead of voltages. Smooth all the way up" },
        { "Tide", "tide", "Roland's four-stage filters", "Four transconductance amplifiers with a buffer each. Round and even" },
        { "Frostbite", "frostbite", "Formanta Polivoks filter", "Two op-amps so slow that they are the filter themselves" },
        { "Prism", "prism", "Steiner-Parker Synthacon filter", "Two strings of diodes with three ways in: low, middle or high" },
        { "Briefcase", "briefcase", "EMS VCS3 and Synthi filter", "A ladder of diodes where every rung leans on the next. It bubbles" },
        { "Quake", "quake", "Roland TR-808 bass drum", "No oscillator: a click hits a filter that is always about to sing" },
    };
    return all[(size_t) std::clamp (board, 0, kBoards - 1)];
}
const char* deckText (int board)
{
#define DECK(x) std::string (Decks::x##_cir, (size_t) Decks::x##_cirSize)
    static const std::array<std::string, kBoards> all { DECK (ladder), DECK (rubber), DECK (scream), DECK (hothouse), DECK (unrest), DECK (first), DECK (howl), DECK (rasp), DECK (silk), DECK (tide), DECK (frostbite), DECK (prism), DECK (briefcase), DECK (quake) };
#undef DECK
    return all[(size_t) std::clamp (board, 0, kBoards - 1)].c_str();
}
const char* pedalText (int pedal)
{
    static const std::array<std::string, 4> all { std::string (Decks::fuzz_cir, (size_t) Decks::fuzz_cirSize), std::string (Decks::drive_cir, (size_t) Decks::drive_cirSize), std::string (Decks::valve_cir, (size_t) Decks::valve_cirSize), std::string (Decks::phase_cir, (size_t) Decks::phase_cirSize) };
    return all[(size_t) std::clamp (pedal - 1, 0, 3)].c_str();
}
} // namespace db
