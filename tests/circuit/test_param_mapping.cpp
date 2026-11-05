#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "circuit/ParamMapping.h"

using namespace potlab::circuit;
using Catch::Approx;

TEST_CASE("makeVirtual maps choices") {
    UserParams u;
    u.volPot = 1; u.cap1Value = 0; u.cap1Type = 3; u.tbType = 2; u.cableLen = 5;
    auto s = makeVirtual(u, {});
    REQUIRE(s.volPotR == 500e3);
    REQUIRE(s.cap1.C == Approx(0.1e-6));
    REQUIRE(s.tb == TrebleBleed::CapParallelR);
    REQUIRE(s.cableMeters == 5);
}

TEST_CASE("the interface input is a fixed 1 Mohm") {
    REQUIRE(makeVirtual({}, {}).rIn == Approx(1e6));
}

TEST_CASE("virtual pickups come from SourceParams") {
    SourceParams r;
    r.pickups[2].R = 9000;
    auto s = makeVirtual({}, r);
    REQUIRE(s.pickups[2].R == 9000);
}
