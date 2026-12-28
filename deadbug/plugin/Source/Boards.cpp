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
        { "Walnut", "walnut", "Moog Minimoog filter", "Ten transistors stacked in pairs and four more behind them. Has a cable from the headphones back to the way in" },
        { "Halo", "halo", "KORG MS-50 filter", "A ring of diodes that two amplifiers squeeze, and eight more diodes to keep the squeal down" },
        { "Cathedral", "cathedral", "KORG PS-3100 resonators", "Three peaks moved by light. They hurry up and stroll down" },
        { "Crossroads", "crossroads", "State-variable filter, Shruthi's", "Low, middle and top at once, each on its own wire. Clean, exact, and it whistles like glass" },
        { "Origami", "origami", "Serge wave multiplier, middle part", "No filter: it folds the wave, six times in a row. Feed it a triangle or a sine" },
        { "Concertina", "concertina", "Lockhart's wave folder, 1973", "Two transistors a fold, four folds, and two green lamps that say how far in you are" },
        { "Firefly", "firefly", "Buchla 292 lowpass gate", "Two resistors in the dark with a lamp. What you strike fades as slowly as the light does" },
        { "Stinger", "stinger", "EDP Wasp filter", "Logic chips bent into amplifiers because they were cheap. Dirty at any level" },
        { "Venetian", "venetian", "Buchla 259 timbre circuit", "Five amplifiers that tip over their rails one after the other, like slats. No filter. Feed it a sine" },
        { "Bobbin", "bobbin", "North Coast Synthesis Coiler", "A filter with two real coils in it. Lively, and in the bass it won't quite sit still" },
        { "Lighthouse", "lighthouse", "Oberheim SEM filter", "One knob walks from the low end over the notch to the top. Open and polite, and it never whistles by itself" },
        { "Pendulum", "pendulum", "Aries AR-314 filter", "Two integrators in a loop that swing for a long time once pushed, and always come to rest" },
        { "Carillon", "carillon", "Aries AR-315 balanced modulator", "No filter: it multiplies oscillator A by oscillator B. That is how a bell is made, so turn up Level B" },
        { "Vesper", "vesper", "Roland VP-330 choir", "Seven pairs of peaks that never move, and a plain wave turns into people. Keep oscillator B an octave up" },
        { "Treadle", "treadle", "Vox wah pedal", "A coil, two transistors and a foot. Cutoff is the foot, so let the envelope or the LFO stand on it" },
        { "Gnat", "gnat", "Two-transistor chaos circuit, 2015", "Two transistors that can't agree on a note, or can, or nearly. One knob goes from one to the other" },
        { "Honeycomb", "honeycomb", "Moog 914 filter bank", "Fourteen filters side by side that never move, and one hand that walks over their knobs" },
        { "Carousel", "carousel", "Hammond vibrato scanner", "Eighteen coils in a row and an arm that wanders along them. The LFO turns it" },
    };
    return all[(size_t) std::clamp (board, 0, kBoards - 1)];
}
const char* deckText (int board)
{
#define DECK(x) std::string (Decks::x##_cir, (size_t) Decks::x##_cirSize)
    static const std::array<std::string, kBoards> all { DECK (ladder), DECK (rubber), DECK (scream), DECK (hothouse), DECK (unrest), DECK (first), DECK (howl), DECK (rasp), DECK (silk), DECK (tide), DECK (frostbite), DECK (prism), DECK (briefcase), DECK (quake), DECK (walnut), DECK (halo), DECK (cathedral), DECK (crossroads), DECK (origami), DECK (concertina), DECK (firefly), DECK (stinger), DECK (venetian), DECK (bobbin), DECK (lighthouse), DECK (pendulum), DECK (carillon), DECK (vesper), DECK (treadle), DECK (gnat), DECK (honeycomb), DECK (carousel) };
#undef DECK
    return all[(size_t) std::clamp (board, 0, kBoards - 1)].c_str();
}
const char* pedalText (int pedal)
{
    static const std::array<std::string, 4> all { std::string (Decks::fuzz_cir, (size_t) Decks::fuzz_cirSize), std::string (Decks::drive_cir, (size_t) Decks::drive_cirSize), std::string (Decks::valve_cir, (size_t) Decks::valve_cirSize), std::string (Decks::phase_cir, (size_t) Decks::phase_cirSize) };
    return all[(size_t) std::clamp (pedal - 1, 0, 3)].c_str();
}
} // namespace db
