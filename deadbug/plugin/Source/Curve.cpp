// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Curve.h"
#include "Engine.h"

namespace db
{
using namespace spice;
bool Curve::update (const std::shared_ptr<const Circuit>& c, const Values& v, double amps, double hz, double supply)
{
    if (c == nullptr) return false; if (c != circuit) { circuit = c; batch = std::make_unique<Batch> (c, 0); }
    V k[kVars]; Engine::knobs (v, k); k[vCut] = std::clamp (std::log2 (std::max (1.0, hz) / 20) / 9.966, 0.0, 1.0); batch->setStep (1.0 / 192000); batch->refresh (k, Engine::world (v), nullptr);
    V sig[kSigs]; for (auto& x : sig) x = 0.0; sig[sOne] = 1.0; sig[sSupply] = supply; sig[sCut] = amps; sig[sAmp] = 1.0; batch->settle (sig);
    double w[kSigs] {}; w[sOscA] = 1; static const auto at = [] { std::array<double, kPoints> a; for (int i = 0; i < kPoints; ++i) a[(size_t) i] = hzAt (i); return a; }(); std::array<std::complex<double>, kPoints> h; batch->response (0, w, at.data(), kPoints, h.data());
    bool fine = true; for (int i = 0; i < kPoints; ++i) { const double y = 20 * std::log10 (std::abs (h[(size_t) i]) + 1e-9); fine = fine && std::isfinite (y); db[(size_t) i] = (float) y; } if (! fine) { circuit = nullptr; } return fine;
}
} // namespace db
