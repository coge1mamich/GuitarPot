#include <cmath>
#include <limits>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "dsp/CircuitColor.h"

using Catch::Approx;
using namespace potlab::circuit;
using namespace potlab::dsp;

namespace {

constexpr double kPi = 3.14159265358979323846;

double dftMag(const std::vector<float>& x, int start, int len, double freq, double fs) {
    double re = 0.0, im = 0.0;
    for (int i = 0; i < len; ++i) {
        const double ph = 2.0 * kPi * freq * i / fs;
        const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * i / len);
        const double v = static_cast<double>(x[static_cast<std::size_t>(start + i)]) * w;
        re += v * std::cos(ph);
        im -= v * std::sin(ph);
    }
    return std::hypot(re, im);
}

std::vector<float> runColor(int mode, const UserParams& u, const SourceParams& r, double freq, float amp, double fs, int n) {
    CircuitColor cc;
    cc.prepare(fs);
    cc.setFromCircuit(mode, u, r);
    std::vector<float> buf(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        buf[static_cast<std::size_t>(i)] = amp * static_cast<float>(std::sin(2.0 * kPi * freq * i / fs));
    float* ptr = buf.data();
    cc.process(&ptr, 1, n);
    return buf;
}

}  // namespace

TEST_CASE("CircuitColor Off is bit-exact bypass") {
    UserParams u;
    SourceParams r;
    const int n = 4096;
    std::vector<float> in(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) in[static_cast<std::size_t>(i)] = 0.5f * std::sin(2.0f * 3.14159265f * 1000.0f * i / 48000.0f);
    std::vector<float> out = in;
    CircuitColor cc;
    cc.prepare(48000.0);
    cc.setFromCircuit(0, u, r);
    float* ptr = out.data();
    cc.process(&ptr, 1, n);
    CHECK(out == in);
}

TEST_CASE("CircuitColor Vintage produces natural subtle harmonics (~0.1-0.6% THD) without high-frequency roll-off") {
    UserParams u;
    u.cap1Type = 0;   // Ceramic
    SourceParams r;
    const double fs = 48000.0;
    const int n = 16384;

    // 1 kHz @ -6 dBFS (amp = 0.5): expect clean 2nd & 3rd harmonics in natural vintage range.
    const auto y = runColor(2, u, r, 1000.0, 0.5f, fs, n);
    const double h1 = dftMag(y, 4096, 8192, 1000.0, fs);
    const double h2 = dftMag(y, 4096, 8192, 2000.0, fs);
    const double h3 = dftMag(y, 4096, 8192, 3000.0, fs);
    const double thd = std::hypot(h2, h3) / h1;
    CHECK(thd > 0.001);   // > 0.1% (audible character)
    CHECK(thd < 0.008);   // < 0.8% (never harsh fuzz)
    CHECK(h2 > 0.0);
    CHECK(h3 > 0.0);

    // Subtle mode is strictly lower THD than Vintage mode.
    const auto ySub = runColor(1, u, r, 1000.0, 0.5f, fs, n);
    const double h1Sub = dftMag(ySub, 4096, 8192, 1000.0, fs);
    const double thdSub = std::hypot(dftMag(ySub, 4096, 8192, 2000.0, fs), dftMag(ySub, 4096, 8192, 3000.0, fs)) / h1Sub;
    CHECK(thdSub < thd * 0.6);

    // Small-signal 15 kHz tone: linear path stays untouched (no ADAA sinc roll-off).
    const auto hi = runColor(2, u, r, 15000.0, 0.01f, fs, n);
    const auto ref = runColor(0, u, r, 15000.0, 0.01f, fs, n);
    const double gainDb = 20.0 * std::log10(dftMag(hi, 4096, 8192, 15000.0, fs) / dftMag(ref, 4096, 8192, 15000.0, fs));
    CHECK(std::fabs(gainDb) < 0.01);
}

TEST_CASE("CircuitColor responds to capacitor type and bypasses") {
    SourceParams r;
    const double fs = 48000.0;
    const int n = 16384;

    UserParams ceramic;
    ceramic.potOnly = true;
    ceramic.cap1Type = 0;   // Ceramic
    UserParams polyprop = ceramic;
    polyprop.cap1Type = 2;  // Polypropylene
    UserParams bypassed = ceramic;
    bypassed.toneBypass = true;

    auto thdOf = [&](const UserParams& u) {
        const auto y = runColor(2, u, r, 1000.0, 0.5f, fs, n);
        const double h1 = dftMag(y, 4096, 8192, 1000.0, fs);
        return std::hypot(dftMag(y, 4096, 8192, 2000.0, fs), dftMag(y, 4096, 8192, 3000.0, fs)) / h1;
    };
    CHECK(thdOf(ceramic) > thdOf(polyprop) * 2.0);
    CHECK(thdOf(bypassed) < 1e-6);   // Pot only + toneBypass -> neither pickup nor tone cap contributes

    // Rolling Tone down toward 0 increases capacitor engagement significantly.
    UserParams toneFull = ceramic;
    toneFull.tone1 = 10.0f;
    UserParams toneZero = ceramic;
    toneZero.tone1 = 0.0f;
    CHECK(thdOf(toneZero) > thdOf(toneFull) * 3.0);

    // Gretsch preset tone switch (Medium = 2) engages capacitor color even when master tone is bypassed.
    UserParams gretschSw = bypassed;
    gretschSw.toneSwitch = 2;
    CHECK(thdOf(gretschSw) > 1e-4);

    // Treble bleed engages at mid volume (shorted at 10).
    UserParams tbFull = bypassed;
    tbFull.tbType = 1;
    tbFull.volume = 10.0f;
    UserParams tbMid = tbFull;
    tbMid.volume = 7.5f;   // mid electrical resistance on audio taper
    CHECK(thdOf(tbFull) < 1e-6);
    CHECK(thdOf(tbMid) > 1e-4);
}

TEST_CASE("CircuitColor suppresses aliasing on high frequencies and recovers from NaN") {
    UserParams u;
    SourceParams r;
    const double fs = 48000.0;
    const int n = 16384;
    // 10 kHz sine: 3rd harmonic at 30 kHz aliases to 18 kHz; ADAA1 keeps it well below -65 dB.
    const auto y = runColor(2, u, r, 10000.0, 0.5f, fs, n);
    const double fund = dftMag(y, 4096, 8192, 10000.0, fs);
    const double alias = dftMag(y, 4096, 8192, 18000.0, fs);
    const double aliasDb = 20.0 * std::log10((alias + 1e-12) / fund);
    CHECK(aliasDb < -55.0);

    // NaN recovery: one NaN sample must not latch state.
    CircuitColor cc;
    cc.prepare(fs);
    cc.setFromCircuit(2, u, r);
    std::vector<float> buf(64, 0.2f);
    buf[10] = std::numeric_limits<float>::quiet_NaN();
    float* ptr = buf.data();
    cc.process(&ptr, 1, 64);
    CHECK(buf[10] == 0.0f);
    for (int i = 11; i < 64; ++i) CHECK(std::isfinite(buf[static_cast<std::size_t>(i)]));
}
