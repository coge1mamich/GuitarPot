#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <numbers>
#include <vector>

#include "dsp/GainStage.h"
#include "dsp/LevelMeter.h"

using Catch::Approx;
using potlab::dsp::GainStage;
using potlab::dsp::LevelMeter;

TEST_CASE("0 dB gain is bit-exact passthrough") {
    GainStage g;
    g.prepare(48000.0);
    g.setGainDb(0.0f);
    std::vector<float> x(512), ref;
    for (size_t i = 0; i < x.size(); ++i) x[i] = 0.9f * std::sin(0.037f * static_cast<float>(i)) + 1e-7f * static_cast<float>(i);
    ref = x;
    float* ch[1] = { x.data() };
    g.process(ch, 1, static_cast<int>(x.size()));
    CHECK(std::memcmp(x.data(), ref.data(), x.size() * sizeof(float)) == 0);
}

TEST_CASE("+6 dB settles to 1.9953") {
    GainStage g;
    g.prepare(48000.0);
    g.setGainDb(0.0f);  // first call snaps
    g.setGainDb(6.0f);  // ramps
    std::vector<float> x(1000, 0.5f);
    float* ch[1] = { x.data() };
    g.process(ch, 1, 1000);
    CHECK(x.back() / 0.5f == Approx(1.99526).epsilon(1e-5));
}

TEST_CASE("gain change ramps over 20 ms") {
    GainStage g;
    g.prepare(48000.0);
    g.setGainDb(0.0f);
    g.setGainDb(12.0f);
    std::vector<float> x(1200, 1.0f);
    float* ch[1] = { x.data() };
    g.process(ch, 1, 1200);
    const double maxStep = (3.981 - 1.0) / 960.0 + 1e-6;
    float prev = 1.0f;
    for (float y : x) {
        CHECK(std::abs(y - prev) <= maxStep);
        prev = y;
    }
    CHECK(x.front() < 1.01f);
    CHECK(x[900] < x.back() - 1e-3f);  // still ramping near the end of 20 ms
    CHECK(x.back() == Approx(3.98107).epsilon(1e-5));
}

TEST_CASE("meter reads -18 dBFS RMS for a -18 dBFS-RMS sine") {
    LevelMeter m;
    m.prepare(48000.0);
    // 2 s: a pure 300 ms one-pole needs several time constants to settle within 0.1 dB.
    std::vector<float> x(96000);
    for (size_t i = 0; i < x.size(); ++i)
        x[i] = 0.17783f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 1000.0 * static_cast<double>(i) / 48000.0));
    const float* ch[1] = { x.data() };
    m.process(ch, 1, static_cast<int>(x.size()));
    CHECK(m.getRmsDbfs() == Approx(-18.0).margin(0.1));
    CHECK_FALSE(m.getClip());
}

TEST_CASE("silence reads the -120 dBFS floor") {
    LevelMeter m;
    m.prepare(48000.0);
    std::vector<float> x(4800, 0.0f);
    const float* ch[1] = { x.data() };
    m.process(ch, 1, 4800);
    CHECK(m.getRmsDbfs() == -120.0f);
    CHECK(m.getPeakDbfs() == -120.0f);
}

TEST_CASE("peak and clip") {
    LevelMeter m;
    m.prepare(48000.0);
    std::vector<float> x(480, 0.0f);
    x[100] = 1.0f;
    const float* ch[1] = { x.data() };
    m.process(ch, 1, 480);
    CHECK(m.getClip());
    CHECK(m.getPeakDbfs() == Approx(0.0).margin(0.01));
    m.resetClip();
    CHECK_FALSE(m.getClip());
}

TEST_CASE("peak holds 1.5 s then falls 20 dB/s") {
    LevelMeter m;
    m.prepare(48000.0);
    std::vector<float> x(4800, 0.0f);
    x[0] = 0.5f;  // -6.02 dBFS
    const float* ch[1] = { x.data() };
    m.process(ch, 1, 4800);
    std::vector<float> z(4800, 0.0f);
    const float* cz[1] = { z.data() };
    for (int i = 0; i < 13; ++i) m.process(cz, 1, 4800);  // 1.3 s total
    CHECK(m.getPeakDbfs() == Approx(-6.02).margin(0.01));
    for (int i = 0; i < 9; ++i) m.process(cz, 1, 4800);  // 2.3 s total: 0.8 s past hold
    CHECK(m.getPeakDbfs() == Approx(-6.02 - 16.0).margin(0.1));
    CHECK_FALSE(m.getClip());
}

TEST_CASE("meter takes the max over channels") {
    LevelMeter m;
    m.prepare(48000.0);
    std::vector<float> quiet(4800, 0.01f), loud(4800, 0.1f);
    const float* ch[2] = { quiet.data(), loud.data() };
    for (int i = 0; i < 20; ++i) m.process(ch, 2, 4800);
    CHECK(m.getRmsDbfs() == Approx(-20.0).margin(0.1));
    CHECK(m.getPeakDbfs() == Approx(-20.0).margin(0.1));
}

TEST_CASE("RMS is a pure one-pole: one time constant reads 63% of steady mean square") {
    LevelMeter m;
    m.prepare(48000.0);
    std::vector<float> x(14400, 0.1f);  // 300 ms of DC at -20 dBFS
    const float* ch[1] = { x.data() };
    m.process(ch, 1, 14400);
    CHECK(m.getRmsDbfs() == Approx(-20.0 + 10.0 * std::log10(1.0 - std::exp(-1.0))).margin(0.2));
}

TEST_CASE("non-finite input does not poison the meter") {
    LevelMeter m;
    m.prepare(48000.0);
    std::vector<float> x(4800, 0.1f);
    x[10] = std::numeric_limits<float>::quiet_NaN();
    x[20] = std::numeric_limits<float>::infinity();
    const float* ch[1] = { x.data() };
    for (int i = 0; i < 20; ++i) m.process(ch, 1, 4800);
    CHECK(std::isfinite(m.getRmsDbfs()));
    CHECK(m.getRmsDbfs() == Approx(-20.0).margin(0.1));
}
