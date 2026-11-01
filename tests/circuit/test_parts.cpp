#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <cmath>

#include "circuit/Parts.h"

using namespace potlab::circuit;
using Catch::Approx;

TEST_CASE("taper A") {
    REQUIRE(taper(0, true) == 0.0);
    REQUIRE(taper(10, true) == Approx(1.0));
    REQUIRE(taper(5, true) == Approx(0.1));
}
TEST_CASE("taper B") { REQUIRE(taper(3, false) == Approx(0.3)); }
TEST_CASE("taper clamps knob range") {
    REQUIRE(taper(-1, false) == 0.0);
    REQUIRE(taper(11, false) == 1.0);
}
TEST_CASE("ESR of 0.047uF polyester") {
    REQUIRE(makeCap(0.047e-6, CapType::Polyester, 0).esr == Approx(0.007 / (2 * M_PI * 1000 * 0.047e-6)));
}
TEST_CASE("ceramic deviation +1 is +20%") {
    REQUIRE(makeCap(0.047e-6, CapType::Ceramic, 1.0).C == Approx(0.047e-6 * 1.2));
}
