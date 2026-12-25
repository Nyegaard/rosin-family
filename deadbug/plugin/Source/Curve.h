// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// The filter as it is right now, worked out the way SPICE's .AC does it: freeze the circuit where it rests, and ask what a
// small tone at each pitch would become. On the message thread, with a circuit of its own.
#include "Live.h"
#include "Params.h"

namespace db
{
class Curve
{
public:
    static constexpr int kPoints = 160;
    static double hzAt (int i) { return 20.0 * std::pow (1000.0, i / (kPoints - 1.0)); }
    bool update (const std::shared_ptr<const spice::Circuit>&, const Values&, double cutAmps, double cutHz, double supply);     // false: nothing to draw
    std::array<float, kPoints> db {};
private:
    std::shared_ptr<const spice::Circuit> circuit; std::unique_ptr<spice::Batch> batch;
};
} // namespace db
