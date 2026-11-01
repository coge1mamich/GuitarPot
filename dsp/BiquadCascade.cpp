#include "dsp/BiquadCascade.h"

#include <cmath>
#include <cstddef>

namespace potlab::dsp {

void BiquadCascade::setCoeffs(const circuit::CascadeCoeffs& c) { coeffs_ = c; }

void BiquadCascade::reset() { state_ = {}; }

void BiquadCascade::process(float* const* ch, int numCh, int start, int n) {
    const int channels = numCh < kMaxChannels ? numCh : kMaxChannels;
    const int sections = coeffs_.numSections;
    const double gain = coeffs_.gain;
    for (int c = 0; c < channels; ++c) {
        auto& st = state_[static_cast<std::size_t>(c)];
        float* x = ch[c] + start;
        for (int i = 0; i < n; ++i) {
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
}

}  // namespace potlab::dsp
