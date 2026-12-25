// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The sounds it comes with: the knobs that differ from a fresh board, what was soldered, and what Play plays on them.
// No JUCE, so the tests can play them too
#include "Params.h"
#include <string>
#include <utility>
#include <vector>

namespace db
{
enum Phrase { Chords, BassLine, Lead, Riff, LongNote, Sweep, kPhrases };
struct Note { double at, len; int note; float vel; };
const std::vector<Note>& phraseOf (int phrase);          // sixteen beats, round and round
float wheelAt (int phrase, double beat);                 // Sweep moves the mod wheel; -1 where a phrase leaves it alone

struct Preset
{
    const char* name; const char* about; int phrase;
    std::vector<std::pair<Param, double>> values;
    const char* solder = ""; int deck = 0;               // deck: which text "Your own" starts from
};
const std::vector<Preset>& presets();
double levelOf (int preset);                             // measured, so that all of them are as loud as each other
Values valuesOf (int preset);
const char* ownText (int which);                         // 0: something to start from, 1: the diode ring
} // namespace db
