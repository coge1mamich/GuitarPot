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

TEST_CASE("makeRecording fixes knobs and wiring") {
    UserParams u;
    u.volume = 2; u.toneWiring = 1; u.position = 4; u.tbType = 1;
    RecordingParams r;
    r.recInputZ = 3; r.recInputZCustom = 3.3e6f;
    auto s = makeRecording(u, r);
    REQUIRE(s.volume == 10);
    REQUIRE(s.tone1 == 10);
    REQUIRE(s.position == 4);
    REQUIRE(s.toneWiring == ToneWiring::Vintage);
    REQUIRE(s.tb == TrebleBleed::None);
    REQUIRE(s.rIn == Approx(3.3e6));
}

TEST_CASE("recording uses recording-side parts") {
    RecordingParams r;
    r.recVolPot = 2; r.recTonePot = 1; r.recToneCap = 6; r.recCableLen = 7.0f;
    auto s = makeRecording({}, r);
    REQUIRE(s.volPotR == 1e6);
    REQUIRE(s.tonePotR == 500e3);
    REQUIRE(s.cap1.C == Approx(0.01e-6));
    REQUIRE(s.cap2.C == Approx(0.01e-6));
    REQUIRE(s.cableMeters == Approx(7.0));
}

TEST_CASE("virtual rIn and pickups come from RecordingParams") {
    RecordingParams r;
    r.recInputZ = 2;
    r.pickups[2].R = 9000;
    auto s = makeVirtual({}, r);
    REQUIRE(s.rIn == 2.2e6);
    REQUIRE(s.pickups[2].R == 9000);
}
