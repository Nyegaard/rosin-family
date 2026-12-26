// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
namespace kb { inline double sheetFor (int parts) { return std::clamp (std::sqrt (parts / 50.0), 1.0, 1.6); } }      // how much larger than usual the sheet of copper has to be, each way, for that many parts
