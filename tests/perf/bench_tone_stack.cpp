// Performance benchmark (spec 1.3 / 8.5): 10 s of 48 kHz stereo noise through
// ToneStackProcessor with automated Volume and a sweeping Tone must take under
// 1 % of real time (100 ms). Built in Release only; ctest label "perf".

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

#include "dsp/ToneStackProcessor.h"

TEST_CASE("ToneStackProcessor: 10 s stereo with automation under 1% of real time", "[perf]") {
    constexpr double fs = 48000.0;
    constexpr int block = 512, seconds = 10;
    constexpr int totalBlocks = static_cast<int>(fs * seconds) / block;

    potlab::dsp::ToneStackProcessor proc;
    proc.prepare(fs, block, 2);

    std::mt19937 rng(1234);
    std::uniform_real_distribution<float> noise(-0.5f, 0.5f);
    // Input noise is generated up front so RNG cost is outside the timed region.
    std::vector<float> noiseL(static_cast<size_t>(block) * totalBlocks), noiseR(noiseL.size());
    for (auto& v : noiseL) v = noise(rng);
    for (auto& v : noiseR) v = noise(rng);
    std::vector<float> l(block), r(block);
    float* chans[2] = {l.data(), r.data()};

    potlab::circuit::UserParams u;
    const potlab::circuit::RecordingParams rec;

    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < totalBlocks; ++b) {
        const double t = static_cast<double>(b) / totalBlocks;                       // 0..1
        const double tri = t < 0.5 ? t * 2.0 : (1.0 - t) * 2.0;                        // 0..1..0
        u.volume = static_cast<float>(10.0 - 8.0 * tri);                              // 10 -> 2 -> 10
        u.tone1 = static_cast<float>(10.0 * (0.5 + 0.5 * std::sin(t * 6.283185307 * 5.0)));
        proc.setParams(u, rec);
        const auto off = static_cast<size_t>(b) * block;
        std::copy_n(noiseL.begin() + static_cast<std::ptrdiff_t>(off), block, l.begin());
        std::copy_n(noiseR.begin() + static_cast<std::ptrdiff_t>(off), block, r.begin());
        proc.process(chans, 2, block);
    }
    const auto elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("potlab_bench: %.2f ms for %d s of 48 kHz stereo (%.3f %% of real time)\n",
                elapsed, seconds, elapsed / (seconds * 1000.0) * 100.0);

    REQUIRE(std::isfinite(l.back()));
    REQUIRE(elapsed < 100.0);
}
