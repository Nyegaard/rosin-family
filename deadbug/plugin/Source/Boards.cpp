// SPDX-License-Identifier: AGPL-3.0-or-later
// The circuits it comes with: the files in deadbug\decks, built in
#include <algorithm>
#include "Live.h"
#include "Params.h"
#include "Decks.h"

namespace db
{
const char* deckText (int board)
{
    static const std::array<std::string, 5> all { std::string (Decks::ladder_cir, (size_t) Decks::ladder_cirSize), std::string (Decks::rubber_cir, (size_t) Decks::rubber_cirSize), std::string (Decks::scream_cir, (size_t) Decks::scream_cirSize), std::string (Decks::hothouse_cir, (size_t) Decks::hothouse_cirSize), std::string (Decks::unrest_cir, (size_t) Decks::unrest_cirSize) };
    return all[(size_t) std::clamp (board, 0, 4)].c_str();
}
const char* pedalText (int pedal)
{
    static const std::array<std::string, 4> all { std::string (Decks::fuzz_cir, (size_t) Decks::fuzz_cirSize), std::string (Decks::drive_cir, (size_t) Decks::drive_cirSize), std::string (Decks::valve_cir, (size_t) Decks::valve_cirSize), std::string (Decks::phase_cir, (size_t) Decks::phase_cirSize) };
    return all[(size_t) std::clamp (pedal - 1, 0, 3)].c_str();
}
} // namespace db
