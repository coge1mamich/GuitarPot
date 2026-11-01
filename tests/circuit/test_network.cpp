#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <complex>

#include "circuit/Network.h"
#include "circuit/ParamMapping.h"

using namespace potlab::circuit;
using cd = std::complex<double>;

namespace {

// Independent reference: plain std::complex impedances, no Poly/Rational.
cd par(cd a, cd b) { return a * b / (a + b); }

cd directH(const CircuitSettings& st, double hz) {
    const double w = 2.0 * 3.14159265358979323846 * hz;
    const cd jw(0.0, w);
    auto cap = [&](double c) { return cd(1.0) / (jw * c); };
    auto pickup = [&](const PickupParams& p) { return par(cd(p.R) + jw * p.L, cap(p.Cp)); };

    cd zsrc;
    switch (st.position) {
        case 1: zsrc = pickup(st.pickups[2]); break;
        case 2: zsrc = par(pickup(st.pickups[2]), pickup(st.pickups[1])); break;
        case 3: zsrc = pickup(st.pickups[1]); break;
        case 4: zsrc = par(pickup(st.pickups[1]), pickup(st.pickups[0])); break;
        default: zsrc = pickup(st.pickups[0]); break;
    }

    const double tv = taper(st.volume, st.volTaperA);
    const double rtop = st.volPotR * (1.0 - tv) + 1.0, rbot = st.volPotR * tv + 1.0;
    cd zser = rtop;
    if (st.tb == TrebleBleed::Cap) zser = par(cd(rtop), cap(st.tbC));
    if (st.tb == TrebleBleed::CapParallelR) zser = par(cd(rtop), par(cap(st.tbC), cd(st.tbR)));
    if (st.tb == TrebleBleed::CapSeriesR) zser = par(cd(rtop), cap(st.tbC) + st.tbR);

    const cd zw = par(par(cd(rbot), cap(st.cableMeters * kCablePfPerMetre)), cd(st.rIn));
    const cd zpath = zser + zw;
    cd zl = zpath;

    bool t1 = false, t2 = false;
    switch (st.position) {
        case 1: t2 = st.toneWiring == ToneWiring::Modern; break;
        case 2: case 3: t2 = true; break;
        case 4: t1 = t2 = true; break;
        default: t1 = true; break;
    }
    auto tone = [&](double knob, const CapParams& c) {
        return cd(st.tonePotR * taper(knob, st.toneTaperA) + 1.0 + c.esr) + cap(c.C);
    };
    if (t1) zl = par(zl, tone(st.tone1, st.cap1));
    if (t2) zl = par(zl, tone(st.tone2, st.cap2));

    const cd g = zw / zpath;
    return g * zl / (zsrc + zl);
}

}  // namespace

TEST_CASE("tone table") {   // spec 3.2, all 10 cells
    REQUIRE_FALSE(activeTones(1, ToneWiring::Vintage).tone1);
    REQUIRE_FALSE(activeTones(1, ToneWiring::Vintage).tone2);
    REQUIRE_FALSE(activeTones(1, ToneWiring::Modern).tone1);
    REQUIRE(activeTones(1, ToneWiring::Modern).tone2);

    REQUIRE_FALSE(activeTones(2, ToneWiring::Vintage).tone1);
    REQUIRE(activeTones(2, ToneWiring::Vintage).tone2);
    REQUIRE_FALSE(activeTones(2, ToneWiring::Modern).tone1);
    REQUIRE(activeTones(2, ToneWiring::Modern).tone2);

    REQUIRE_FALSE(activeTones(3, ToneWiring::Vintage).tone1);
    REQUIRE(activeTones(3, ToneWiring::Vintage).tone2);
    REQUIRE_FALSE(activeTones(3, ToneWiring::Modern).tone1);
    REQUIRE(activeTones(3, ToneWiring::Modern).tone2);

    REQUIRE(activeTones(4, ToneWiring::Vintage).tone1);
    REQUIRE(activeTones(4, ToneWiring::Vintage).tone2);
    REQUIRE(activeTones(4, ToneWiring::Modern).tone1);
    REQUIRE(activeTones(4, ToneWiring::Modern).tone2);

    REQUIRE(activeTones(5, ToneWiring::Vintage).tone1);
    REQUIRE_FALSE(activeTones(5, ToneWiring::Vintage).tone2);
    REQUIRE(activeTones(5, ToneWiring::Modern).tone1);
    REQUIRE_FALSE(activeTones(5, ToneWiring::Modern).tone2);
}

TEST_CASE("out-of-range position is clamped") {
    REQUIRE(activeTones(0, ToneWiring::Modern).tone2);
    REQUIRE_FALSE(activeTones(0, ToneWiring::Vintage).tone2);
    REQUIRE(activeTones(9, ToneWiring::Vintage).tone1);
}

TEST_CASE("identity ratio is exactly flat") {
    auto s = makeRecording({}, {});
    for (double f : {100.0, 1e3, 1e4})
        REQUIRE(std::abs(evalRatio(makeRatio(s, s), f) - 1.0) < 1e-9);
}

TEST_CASE("volume 0 is silent") {
    UserParams u;
    u.volume = 0;
    auto r = makeRatio(makeVirtual(u, {}), makeRecording(u, {}));
    REQUIRE(20 * std::log10(std::abs(evalRatio(r, 1e3))) < -80);
}

TEST_CASE("ratio matches direct complex nodal calculation") {
    for (int pos = 1; pos <= 5; ++pos) for (int tb = 0; tb < 4; ++tb) {
        UserParams u;
        u.position = pos; u.tbType = tb; u.volume = 6; u.tone1 = 3; u.tone2 = 7; u.toneWiring = pos % 2;
        auto v = makeVirtual(u, {}), r = makeRecording(u, {});
        for (double f : {50.0, 500.0, 3000.0, 12000.0})
            REQUIRE(std::abs(evalRatio(makeRatio(v, r), f) / (directH(v, f) / directH(r, f)) - 1.0) < 1e-6);
    }
}

TEST_CASE("g is built in reduced form") {
    const CircuitSettings s;   // no treble bleed: Z_ser = R, Z_W first order
    const NetworkPieces n = buildNetwork(s);
    REQUIRE(n.g.num.degree == 0);
    REQUIRE(n.g.den.degree == 1);
}

TEST_CASE("identical tone branches and pickups add no repeated factors") {
    UserParams u;
    u.position = 4;   // neck + middle pickups (identical defaults), both tones
    const CircuitSettings s = makeVirtual(u, {});
    REQUIRE(sourceImpedance(s).num.degree == 1);
    REQUIRE(buildNetwork(s).t.num.degree == 2);
}
