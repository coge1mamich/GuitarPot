#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <cmath>
#include <complex>

#include "circuit/Poly.h"

using namespace potlab::circuit;
using Catch::Approx;

TEST_CASE("series R + C matches complex impedance at 1 kHz") {
    auto z = series(resistor(1000.0), capacitor(1e-6)).eval(sAt(1000.0));
    auto expected = std::complex<double>(1000.0, -1.0 / (2 * M_PI * 1000.0 * 1e-6));
    REQUIRE(std::abs(z - expected) < 1e-9 * std::abs(expected));
}

TEST_CASE("parallel of equal resistors halves") {
    REQUIRE(parallel(resistor(10e3), resistor(10e3)).eval(sAt(123.0)).real() == Approx(5e3));
}

TEST_CASE("inductor impedance") {
    REQUIRE(inductor(2.4).eval(sAt(1000.0)).imag() == Approx(2 * M_PI * 1000.0 * 2.4));
}

TEST_CASE("degree tracking") {
    auto p = Poly::monomial(1.0, 3) * Poly::monomial(2.0, 4);
    REQUIRE(p.degree == 7);
    REQUIRE(p.c[7] == 2.0);
}

TEST_CASE("pickup impedance (R+sL)||Cp peaks near resonance") {
    auto z = parallel(series(resistor(6000), inductor(2.4)), capacitor(110e-12 + 300e-12));
    double f0 = 1.0 / (2 * M_PI * std::sqrt(2.4 * 410e-12));
    REQUIRE(std::abs(z.eval(sAt(f0))) > std::abs(z.eval(sAt(f0 / 3))));
    REQUIRE(std::abs(z.eval(sAt(f0))) > std::abs(z.eval(sAt(f0 * 3))));
}

TEST_CASE("identical impedances combine without forming products") {
    const Rational z = parallel(series(resistor(6000.0), inductor(2.4)), capacitor(110e-12));
    const Rational p = parallel(z, z), s = series(z, z);
    REQUIRE(p.num.degree == z.num.degree);
    REQUIRE(p.den.degree == z.den.degree);
    REQUIRE(s.num.degree == z.num.degree);
    REQUIRE(s.den.degree == z.den.degree);
    for (double hz : { 100.0, 5000.0 }) {
        const auto zv = z.eval(sAt(hz));
        REQUIRE(std::abs(p.eval(sAt(hz)) - zv / 2.0) < 1e-12 * std::abs(zv));
        REQUIRE(std::abs(s.eval(sAt(hz)) - zv * 2.0) < 1e-12 * std::abs(zv));
    }
}
