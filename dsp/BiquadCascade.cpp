#include "dsp/BiquadCascade.h"

#include <cmath>
#include <cstddef>

namespace potlab::dsp {

void BiquadCascade::setCoeffs(const circuit::CascadeCoeffs& c) {
    coeffs_ = c;
    if (!hasGain_) {
        gainStart_ = gainTarget_ = gainCurrent_ = c.gain;
        gainRemaining_ = 0;
        hasGain_ = true;
    } else if (c.gain != gainTarget_) {
        gainStart_ = gainCurrent_;
        gainTarget_ = c.gain;
        gainRemaining_ = kUpdateInterval;
    }
}

void BiquadCascade::reset() {
    state_ = {};
    hasGain_ = false;
    gainRemaining_ = 0;
}

void BiquadCascade::process(float* const* ch, int numCh, int start, int n) {
    if (n <= 0 || numCh <= 0) return;
    const int channels = numCh < kMaxChannels ? numCh : kMaxChannels;
    const int sections = coeffs_.numSections;
    const int rem0 = gainRemaining_;
    const double gStart = gainStart_;
    const double gTarget = gainTarget_;
    for (int c = 0; c < channels; ++c) {
        auto& st = state_[static_cast<std::size_t>(c)];
        float* x = ch[c] + start;
        int rem = rem0;
        double gain = gainCurrent_;
        for (int i = 0; i < n; ++i) {
            if (rem > 0) {
                --rem;
                gain = rem == 0 ? gTarget : gTarget + (gStart - gTarget) * rem / kUpdateInterval;
            }
            double v = x[i];
            if (!std::isfinite(v)) {   // never let NaN/Inf latch the recursive state
                for (auto& z : st) z = {};
                x[i] = 0.0f;
                continue;
            }
            for (int k = 0; k < sections; ++k) {
                const circuit::Biquad& b = coeffs_.s[static_cast<std::size_t>(k)];
                auto& z = st[static_cast<std::size_t>(k)];
                const double y = b.b0 * v + z[0];
                z[0] = b.b1 * v - b.a1 * y + z[1];
                z[1] = b.b2 * v - b.a2 * y;
                v = y;
            }
            v *= gain;
            if (!std::isfinite(v)) {
                for (auto& z : st) z = {};
                v = 0.0;
            }
            x[i] = static_cast<float>(v);
        }
    }
    if (rem0 > 0) {
        gainRemaining_ = n < rem0 ? rem0 - n : 0;
        gainCurrent_ = gainRemaining_ == 0
                           ? gTarget
                           : gTarget + (gStart - gTarget) * gainRemaining_ / kUpdateInterval;
    }
}

}  // namespace potlab::dsp
