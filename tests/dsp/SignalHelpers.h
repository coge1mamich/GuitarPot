#pragma once

// Test signal generators and measurements for the dsp tests.

#include <cmath>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

namespace potlab::test {

inline std::vector<float> sine(double hz, float amp, double fs, int n) {
    std::vector<float> v(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        v[static_cast<std::size_t>(i)] = amp * static_cast<float>(std::sin(2.0 * 3.14159265358979323846 * hz * i / fs));
    return v;
}

// Uniform white noise in [-amp, amp].
inline std::vector<float> noise(float amp, int n, std::uint32_t seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> d(-amp, amp);
    std::vector<float> v(static_cast<std::size_t>(n));
    for (auto& x : v) x = d(rng);
    return v;
}

// Largest sample-to-sample step |x[i] - x[i-1]|.
inline float maxAbsDelta(std::span<const float> x) {
    float worst = 0.0f;
    for (std::size_t i = 1; i < x.size(); ++i) worst = std::fmax(worst, std::fabs(x[i] - x[i - 1]));
    return worst;
}

}  // namespace potlab::test
