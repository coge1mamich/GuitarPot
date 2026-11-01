#pragma once

// Linear-ramp parameter smoother. The value is a closed-form function of the
// samples elapsed since the ramp started, so advancing in pieces gives exactly
// the same values as advancing at once (block-size invariance). Standard library only.

#include <cmath>

namespace potlab::dsp {

class Smoother {
public:
    void prepare(double fs, double seconds) {
        const long len = std::lround(fs * seconds);
        len_ = len > 1 ? static_cast<int>(len) : 1;
        snap(target_);
    }
    void snap(float v) {
        start_ = target_ = current_ = v;
        remaining_ = 0;
    }
    // Starts a new ramp of the full length from the current value; no-op if v is the target.
    void setTarget(float v) {
        if (v == target_) return;
        start_ = current_;
        target_ = v;
        remaining_ = len_;
    }
    float next() { return advance(1); }
    float advance(int n) {
        if (remaining_ > 0) {
            remaining_ = n < remaining_ ? remaining_ - n : 0;
            current_ = remaining_ == 0
                           ? target_
                           : static_cast<float>(target_ + (static_cast<double>(start_) - target_) * remaining_ / len_);
        }
        return current_;
    }
    float current() const { return current_; }

private:
    float start_ = 0.0f, target_ = 0.0f, current_ = 0.0f;
    int len_ = 1, remaining_ = 0;
};

}  // namespace potlab::dsp
