#pragma once

// Cascade of TDF-II biquads with double state, run in place on float buffers
// (spec 4.2). Allocation-free. Standard library only.

#include <array>

#include "circuit/Discretizer.h"

namespace potlab::dsp {

constexpr int kMaxChannels = 2, kUpdateInterval = 32;

class BiquadCascade {
public:
    // Replaces the coefficients and keeps the filter state (use reset() for a fresh start).
    void setCoeffs(const circuit::CascadeCoeffs&);
    void reset();
    // Filters ch[c][start .. start + n) in place for the first min(numCh, kMaxChannels)
    // channels. A non-finite input sample or output clears that channel's state and yields 0.
    // With no sections the output is gain * input.
    void process(float* const* ch, int numCh, int start, int n);

private:
    circuit::CascadeCoeffs coeffs_ {};
    std::array<std::array<std::array<double, 2>, circuit::kMaxSections>, kMaxChannels> state_ {};
};

}  // namespace potlab::dsp
