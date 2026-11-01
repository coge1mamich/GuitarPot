#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <complex>

#include "circuit/Discretizer.h"
#include "circuit/Network.h"
#include "circuit/ParamMapping.h"

using namespace potlab::circuit;
using Catch::Approx;
using cd = std::complex<double>;

namespace {

AnalogRatio ratioFor(const UserParams& u) {
    const RecordingParams rec {};
    return makeRatio(makeVirtual(u, rec), makeRecording(u, rec));
}

double dB(cd h) { return 20.0 * std::log10(std::abs(h)); }

// Largest root magnitude of z^2 + a1 z + a2 (or z + a1 when a2 == 0).
double maxPoleMagnitude(const CascadeCoeffs& c) {
    double worst = 0.0;
    for (int i = 0; i < c.numSections; ++i) {
        const Biquad& b = c.s[static_cast<std::size_t>(i)];
        const cd disc = std::sqrt(cd(b.a1 * b.a1 - 4.0 * b.a2, 0.0));
        worst = std::max({ worst, std::abs((-b.a1 + disc) / 2.0), std::abs((-b.a1 - disc) / 2.0) });
    }
    return worst;
}

// Worst |digital - analog| in dB over 40 log points 20 Hz .. maxHz where the analog
// response is above -60 dB.
double worstErrorDb(const AnalogRatio& ratio, const CascadeCoeffs& c, double fs, double maxHz) {
    double worst = 0.0;
    for (int i = 0; i < 40; ++i) {
        const double hz = 20.0 * std::pow(maxHz / 20.0, i / 39.0);
        const double a = dB(evalRatio(ratio, hz));
        if (a <= -60.0) continue;
        worst = std::max(worst, std::abs(dB(evalCascade(c, hz, fs)) - a));
    }
    return worst;
}

}  // namespace

TEST_CASE("identity yields no sections and unity gain") {
    auto s = makeRecording({}, {});
    RootCache c;
    CascadeCoeffs o;
    REQUIRE(discretize(makeRatio(s, s), 48000, c, o));
    REQUIRE(o.numSections == 0);
    REQUIRE(o.gain == Approx(1.0));
    REQUIRE(c.valid);
}

TEST_CASE("digital matches analog within 0.5 dB to 10 kHz") {
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (int pos = 1; pos <= 5; ++pos)
            for (int w = 0; w < 2; ++w)
                for (int tb = 0; tb < 4; ++tb)
                    for (float vol : { 10.f, 5.f, 2.f })
                        for (float tone : { 10.f, 3.f, 0.f }) {
                            UserParams u;
                            u.position = pos;
                            u.toneWiring = w;
                            u.tbType = tb;
                            u.volume = vol;
                            u.tone1 = u.tone2 = tone;
                            const AnalogRatio ratio = ratioFor(u);
                            RootCache cache;
                            CascadeCoeffs out;
                            INFO("fs " << fs << " pos " << pos << " wiring " << w << " tb " << tb
                                       << " vol " << vol << " tone " << tone);
                            REQUIRE(discretize(ratio, fs, cache, out));
                            REQUIRE(worstErrorDb(ratio, out, fs, 10000.0) <= 0.5);
                        }
}

TEST_CASE("corner settings are stable") {
    int checked = 0;
    for (float vol : { 0.f, 10.f })
        for (float t1 : { 0.f, 10.f })
            for (float t2 : { 0.f, 10.f })
                for (int volPot : { 0, 2 })
                    for (int tonePot : { 0, 2 })
                        for (int cap1 : { 0, 6 })
                            for (int cap2 : { 0, 6 })
                                for (float cable : { 0.5f, 10.f })
                                    for (int tb = 0; tb < 4; ++tb)
                                        for (int pos = 1; pos <= 5; ++pos) {
                                            UserParams u;
                                            u.volume = vol;
                                            u.tone1 = t1;
                                            u.tone2 = t2;
                                            u.volPot = volPot;
                                            u.tonePot = tonePot;
                                            u.cap1Value = cap1;
                                            u.cap2Value = cap2;
                                            u.cableLen = cable;
                                            u.tbType = tb;
                                            u.position = pos;
                                            RootCache cache;
                                            CascadeCoeffs out;
                                            if (!discretize(ratioFor(u), 48000.0, cache, out)) {
                                                INFO("vol " << vol << " t1 " << t1 << " t2 " << t2 << " volPot "
                                                            << volPot << " tonePot " << tonePot << " cap1 " << cap1
                                                            << " cap2 " << cap2 << " cable " << cable << " tb "
                                                            << tb << " pos " << pos);
                                                FAIL("discretize returned false");
                                            }
                                            if (!(maxPoleMagnitude(out) < 1.0)) FAIL("unstable pole");
                                            ++checked;
                                        }
    REQUIRE(checked == 2 * 2 * 2 * 2 * 2 * 2 * 2 * 2 * 4 * 5);
}

TEST_CASE("discretize at extreme sample rates") {
    for (double fs : { 22050.0, 192000.0 })
        for (int pos = 1; pos <= 5; ++pos)
            for (int tb = 0; tb < 4; ++tb) {
                UserParams u;
                u.position = pos;
                u.tbType = tb;
                u.volume = 6;
                u.tone1 = u.tone2 = 4;
                const AnalogRatio ratio = ratioFor(u);
                RootCache cache;
                CascadeCoeffs out;
                INFO("fs " << fs << " pos " << pos << " tb " << tb);
                REQUIRE(discretize(ratio, fs, cache, out));
                REQUIRE(maxPoleMagnitude(out) < 1.0);
                if (fs == 192000.0) REQUIRE(worstErrorDb(ratio, out, fs, 20000.0) <= 0.5);
            }
}

TEST_CASE("warm update keeps structure for small knob moves") {
    for (int pos = 1; pos <= 5; ++pos) {
        UserParams u;
        u.position = pos;
        u.tbType = 1;
        u.volume = 6.0f;
        RootCache cache;
        CascadeCoeffs before, after;
        REQUIRE(discretize(ratioFor(u), 48000.0, cache, before));
        u.volume = 6.01f;
        const AnalogRatio moved = ratioFor(u);
        REQUIRE(discretize(moved, 48000.0, cache, after));
        INFO("pos " << pos);
        REQUIRE(after.sameStructure(before));
    }
}

TEST_CASE("coldRestart flags a cold root search") {
    UserParams u;
    u.tbType = 1;
    u.volume = 6.0f;
    RootCache cache;
    CascadeCoeffs first, second;
    REQUIRE(discretize(ratioFor(u), 48000.0, cache, first));
    REQUIRE(first.coldRestart);   // empty cache -> cold search
    u.volume = 6.01f;
    REQUIRE(discretize(ratioFor(u), 48000.0, cache, second));
    REQUIRE_FALSE(second.coldRestart);   // warm update
}

TEST_CASE("failed discretize leaves output and cache untouched") {
    AnalogRatio bad = ratioFor({});
    bad.pieces[0].num = Poly::constant(0.0);   // identically zero -> root search fails
    RootCache cache;
    cache.count[0] = 7;
    CascadeCoeffs out;
    out.numSections = 3;
    out.gain = 2.5;
    REQUIRE_FALSE(discretize(bad, 48000.0, cache, out));
    REQUIRE(out.numSections == 3);
    REQUIRE(out.gain == 2.5);
    REQUIRE_FALSE(cache.valid);
    REQUIRE(cache.count[0] == 7);
}

namespace {

AnalogRatio singleFactorRatio(const Poly& den) {
    AnalogRatio r;
    for (auto& p : r.pieces) p = { Poly::constant(1.0), Poly::constant(1.0) };
    r.sign = { +1, +1, -1, -1 };
    r.pieces[0].den = den;
    return r;
}

double relDb(cd h, cd ref) { return dB(h) - dB(ref); }

}  // namespace

TEST_CASE("real pole: impulse-invariant pole, magnitude matched at DC and 0.6 pi") {
    Poly den = Poly::monomial(1.0, 1);   // s + 1: corner at 1 kHz
    den.c[0] = 1.0;
    const AnalogRatio r = singleFactorRatio(den);
    const double fs = 48000.0;
    RootCache cache;
    CascadeCoeffs out;
    REQUIRE(discretize(r, fs, cache, out));
    REQUIRE(out.numSections == 1);
    REQUIRE(out.kind[0] == SectionKind::OneReal);
    REQUIRE(out.s[0].a1 == Approx(-std::exp(-kOmega0 / fs)));
    REQUIRE(out.s[0].a2 == 0.0);
    REQUIRE(dB(evalCascade(out, 1000.0, fs)) == Approx(dB(evalRatio(r, 1000.0))).margin(1e-9));
    const double matchHz = 0.3 * fs;   // w = 0.6 pi
    REQUIRE(relDb(evalCascade(out, matchHz, fs), evalCascade(out, 0.0, fs)) ==
            Approx(relDb(evalRatio(r, matchHz), evalRatio(r, 0.0))).margin(1e-9));
}

TEST_CASE("complex pole pair: magnitude matched at DC, natural frequency and Nyquist") {
    const Poly den = [] {   // s^2 + 0.2 s + 1: Q = 5 at 1 kHz
        Poly p = Poly::monomial(1.0, 2);
        p.c[1] = 0.2;
        p.c[0] = 1.0;
        return p;
    }();
    const AnalogRatio r = singleFactorRatio(den);
    const double fs = 44100.0;
    RootCache cache;
    CascadeCoeffs out;
    REQUIRE(discretize(r, fs, cache, out));
    REQUIRE(out.numSections == 1);
    REQUIRE(out.kind[0] == SectionKind::Pair);
    const cd d0 = evalCascade(out, 0.0, fs), a0 = evalRatio(r, 0.0);
    for (double hz : { 1000.0 /* |R| */, fs / 2 })
        REQUIRE(relDb(evalCascade(out, hz, fs), d0) == Approx(relDb(evalRatio(r, hz), a0)).margin(1e-9));
    REQUIRE(maxPoleMagnitude(out) < 1.0);
}

TEST_CASE("zero factors are the inverted pole design") {
    Poly p = Poly::monomial(1.0, 1);
    p.c[0] = 2.0;
    AnalogRatio asPole = singleFactorRatio(p);
    AnalogRatio asZero = singleFactorRatio(Poly::constant(1.0));
    asZero.pieces[0].num = p;
    const double fs = 48000.0;
    RootCache c1, c2;
    CascadeCoeffs pole, zero;
    REQUIRE(discretize(asPole, fs, c1, pole));
    REQUIRE(discretize(asZero, fs, c2, zero));
    for (double hz : { 50.0, 3000.0, 15000.0 })
        REQUIRE(std::abs(evalCascade(pole, hz, fs) * evalCascade(zero, hz, fs) - 1.0) < 1e-9);
}
