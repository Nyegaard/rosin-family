// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// A board with the power on: the circuit, eight copies of it at rest, and a table that says which current opens it to which
// pitch. Made on the message thread, handed to the audio thread whole.
#include "../../../spice/Board.h"
#include <memory>
#include <string>

namespace db
{
inline constexpr int kLanes = 4, kBatches = 2, kVoices = kLanes * kBatches, kTable = 96;

struct Tuning                                   // current against pitch, worked out from the untouched circuit
{
    bool works = false; std::array<float, kTable> log2amps {};      // for 16 Hz to 24 kHz, evenly in octaves
    double amps (double hz) const;
    static double place (double hz) { return (std::log2 (hz) - 4.0) / 10.55 * (kTable - 1); }
    static double hzAt (int i) { return std::exp2 (4.0 + 10.55 * i / (kTable - 1)); }
};
Tuning tune (const std::string& deckText);            // remembered per text: finding it takes a moment

struct Live
{
    std::shared_ptr<const spice::Circuit> circuit;
    std::unique_ptr<spice::Batch> batch[kBatches], rest[kBatches];     // rest: what a voice goes back to if it goes up in smoke
    std::unique_ptr<std::atomic<float>[]> scales;                      // parts turned by hand, while it plays
    Tuning tuning; int board = 0; bool same = false;                   // same: only something soldered, so the voltages can stay
    int senseA = -1, senseB = -1, senseCut = -1, vcc = -1, sup = -1; bool usesOsc = true;

    static std::unique_ptr<Live> make (const std::string& deckText, const std::string& edits, int board, double step, const spice::World&, const spice::V* vars, std::string* problem = nullptr, int batches = kBatches);
};

struct BoardAbout { const char *name, *file, *after, *tip; };      // file: its section in places.txt. after: the real thing its circuit follows, or nothing
const BoardAbout& aboutBoard (int board);
const char* deckText (int board);         // the circuits it comes with
const char* pedalText (int pedal);
} // namespace db
