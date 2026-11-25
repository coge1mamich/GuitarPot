#pragma once

// Output/input gain in dB with a 20 ms linear ramp on the linear gain.
// Standard library only; no allocation in process().

#include <cmath>

#include "dsp/BiquadCascade.h"
#include "dsp/Smoother.h"

namespace potlab::dsp {

class GainStage {
public:
    void prepare(double fs) {
        smoother_.prepare(fs, 0.020);
        smoother_.snap(1.0f);
        first_ = true;
    }

    // The first call after prepare() snaps; later calls ramp from the current gain.
    void setGainDb(float db) {
        if (!std::isfinite(db)) return;
        const float lin = std::pow(10.0f, db / 20.0f);
        if (!std::isfinite(lin)) return;
        if (first_) {
            smoother_.snap(lin);
            first_ = false;
        } else {
            smoother_.setTarget(lin);
        }
    }

    void process(float* const* ch, int numCh, int n) {
        const int nc = numCh < kMaxChannels ? numCh : kMaxChannels;
        for (int i = 0; i < n; ++i) {
            const float g = smoother_.next();  // multiplying by exactly 1.0f is bit-exact
            for (int c = 0; c < nc; ++c) ch[c][i] *= g;
        }
    }

private:
    Smoother smoother_;
    bool first_ = true;
};

}  // namespace potlab::dsp
