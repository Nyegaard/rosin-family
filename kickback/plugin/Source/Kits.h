// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The kits it comes with: where the knobs are, what was done with the soldering iron, and a few patterns to hear them with.
// No JUCE, so the tests can play them too
#include "Kit.h"
#include <utility>

namespace kb
{
struct KitPreset
{
    const char* name; const char* about;
    std::vector<std::pair<int, double>> values;                          // a parameter's number, and where it goes
    std::vector<const char*> patterns;                                   // A, B, C and so on, as Pattern.h writes them
    std::vector<std::pair<const char*, const char*>> solder = {};        // a drum, and what was done to it
    const char* wires = "";                                              // from drum to drum
    std::vector<std::pair<const char*, const char*>> circuits = {};      // a drum, and whose circuit it has if not the TR-808's
};
const std::vector<KitPreset>& kits();
Values valuesOf (int kit);
double levelOf (int kit);                                                // measured, so that all of them are as loud as each other
} // namespace kb
