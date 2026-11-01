#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

#include "circuit/Poly.h"
#include "circuit/RootFinder.h"

using namespace potlab::circuit;
using cd = std::complex<double>;

namespace {

Poly linear(double a) {  // s + a
    Poly p = Poly::monomial(1.0, 1);
    p.c[0] = a;
    return p;
}

Poly quadratic(double c2, double c1, double c0) {
    Poly p = Poly::monomial(c2, 2);
    p.c[1] = c1;
    p.c[0] = c0;
    return p;
}

bool matchesSomeRoot(const std::vector<cd>& found, cd expected, double relTol) {
    return std::any_of(found.begin(), found.end(), [&](cd r) {
        return std::abs(r - expected) <= relTol * std::max(1.0, std::abs(expected));
    });
}

}  // namespace

TEST_CASE("real roots") {
    const Poly p = linear(1) * linear(2) * linear(3);
    cd roots[kMaxPolyDegree] {};
    REQUIRE(findRoots(p, roots, false, kColdIterations) == 3);
    std::vector<cd> found(roots, roots + 3);
    for (double e : { -1.0, -2.0, -3.0 })
        REQUIRE(matchesSomeRoot(found, cd(e, 0.0), 1e-10));
    for (cd r : found)
        REQUIRE(r.imag() == 0.0);
}

TEST_CASE("complex pair and real") {
    const Poly p = quadratic(1, 0.2, 1) * linear(5);
    cd roots[kMaxPolyDegree] {};
    REQUIRE(findRoots(p, roots, false, kColdIterations) == 3);
    std::vector<cd> found(roots, roots + 3);
    REQUIRE(matchesSomeRoot(found, cd(-0.1, 0.99498743710662), 1e-10));
    REQUIRE(matchesSomeRoot(found, cd(-0.1, -0.99498743710662), 1e-10));
    REQUIRE(matchesSomeRoot(found, cd(-5.0, 0.0), 1e-10));
}

TEST_CASE("widely spread roots 1e-3 .. 1e5") {
    Poly p = Poly::constant(1.0);
    for (int k = -3; k <= 5; ++k)
        p = p * linear(std::pow(10.0, k));
    cd roots[kMaxPolyDegree] {};
    REQUIRE(findRoots(p, roots, false, kColdIterations) == 9);
    std::vector<cd> found(roots, roots + 9);
    for (int k = -3; k <= 5; ++k) {
        const double e = -std::pow(10.0, k);
        const bool ok = std::any_of(found.begin(), found.end(),
                                    [&](cd r) { return std::abs(r - e) <= 1e-8 * std::abs(e); });
        INFO("expected root " << e);
        REQUIRE(ok);
    }
}

TEST_CASE("exact zero roots") {
    const Poly p = Poly::monomial(1.0, 2) * linear(4);
    cd roots[kMaxPolyDegree] {};
    REQUIRE(findRoots(p, roots, false, kColdIterations) == 3);
    REQUIRE(roots[0] == cd(0.0, 0.0));
    REQUIRE(roots[1] == cd(0.0, 0.0));
    REQUIRE(roots[2].real() == Catch::Approx(-4.0).margin(1e-10));
    REQUIRE(roots[2].imag() == 0.0);
}

TEST_CASE("degenerate polynomials") {
    cd roots[kMaxPolyDegree] {};
    REQUIRE(findRoots(Poly::constant(3.0), roots, false, kColdIterations) == 0);
    REQUIRE(findRoots(Poly {}, roots, false, kColdIterations) == -1);

    Poly lead = linear(2);  // 0*s^3 + 0*s^2 + s + 2, leading zeros written
    lead.degree = 3;
    REQUIRE(findRoots(lead, roots, false, kColdIterations) == 1);
    REQUIRE(roots[0].real() == Catch::Approx(-2.0).margin(1e-12));
}

TEST_CASE("warm start converges within kWarmIterations") {
    Poly p = Poly::constant(1.0);
    p = p * quadratic(1, 0.2, 1) * quadratic(1, 3, 40) * linear(7) * linear(300);
    cd roots[kMaxPolyDegree] {};
    const int n = findRoots(p, roots, false, kColdIterations);
    REQUIRE(n == 6);
    const std::vector<cd> exact(roots, roots + n);

    for (int i = 0; i < n; ++i)
        roots[i] = exact[static_cast<std::size_t>(i)] * 1.001;
    REQUIRE(findRoots(p, roots, true, kWarmIterations) == n);
    for (int i = 0; i < n; ++i)
        REQUIRE(std::abs(roots[i] - exact[static_cast<std::size_t>(i)]) <=
                1e-9 * std::max(1.0, std::abs(exact[static_cast<std::size_t>(i)])));
}

TEST_CASE("warm start preserves slot order") {
    const Poly p = linear(1) * linear(10) * linear(100);
    cd roots[kMaxPolyDegree] { cd(-95), cd(-0.9), cd(-11) };
    REQUIRE(findRoots(p, roots, true, kWarmIterations) == 3);
    REQUIRE(roots[0].real() == Catch::Approx(-100.0).epsilon(1e-9));
    REQUIRE(roots[1].real() == Catch::Approx(-1.0).epsilon(1e-9));
    REQUIRE(roots[2].real() == Catch::Approx(-10.0).epsilon(1e-9));
}

TEST_CASE("non-convergence reported") {
    Poly p = Poly::constant(1.0);
    for (int k = 1; k <= 6; ++k)
        p = p * linear(k);
    cd roots[kMaxPolyDegree] {};
    REQUIRE(findRoots(p, roots, false, 1) == -1);
}

TEST_CASE("duplicate warm guesses, including on an exact root") {
    const Poly p = linear(1) * linear(2) * linear(3);
    const cd guesses[][3] = { { -2, -2, -2 }, { -1, -1, -3 }, { -5, -5, -5 } };
    for (const auto& g : guesses) {
        cd roots[kMaxPolyDegree] { g[0], g[1], g[2] };
        REQUIRE(findRoots(p, roots, true, kColdIterations) == 3);
        std::vector<cd> found(roots, roots + 3);
        for (double e : { -1.0, -2.0, -3.0 })
            REQUIRE(matchesSomeRoot(found, cd(e, 0.0), 1e-10));
    }
}

TEST_CASE("non-finite warm guesses are replaced") {
    const Poly p = linear(1) * linear(2) * linear(3);
    const double nan = std::nan("");
    const double inf = INFINITY;
    cd roots[kMaxPolyDegree] { cd(nan, 0.0), cd(-2.0, 0.0), cd(0.0, inf) };
    REQUIRE(findRoots(p, roots, true, kColdIterations) == 3);
    std::vector<cd> found(roots, roots + 3);
    for (double e : { -1.0, -2.0, -3.0 })
        REQUIRE(matchesSomeRoot(found, cd(e, 0.0), 1e-10));
}

TEST_CASE("double root converges") {
    const Poly p = linear(1) * linear(1) * linear(2);   // (s+1)^2 (s+2)
    cd roots[kMaxPolyDegree] {};
    REQUIRE(findRoots(p, roots, false, kColdIterations) == 3);
    std::vector<cd> found(roots, roots + 3);
    REQUIRE(std::count_if(found.begin(), found.end(), [](cd r) { return std::abs(r + 1.0) <= 1e-6; }) == 2);
    REQUIRE(matchesSomeRoot(found, cd(-2.0, 0.0), 1e-6));
}

TEST_CASE("triple root converges by residual bound") {
    const Poly p = linear(1) * linear(1) * linear(1) * linear(2);   // (s+1)^3 (s+2)
    cd roots[kMaxPolyDegree] {};
    REQUIRE(findRoots(p, roots, false, kColdIterations) == 4);
    std::vector<cd> found(roots, roots + 4);
    REQUIRE(std::count_if(found.begin(), found.end(), [](cd r) { return std::abs(r + 1.0) <= 1e-4; }) == 3);
    REQUIRE(matchesSomeRoot(found, cd(-2.0, 0.0), 1e-6));
}

TEST_CASE("near-real double root returns two real roots") {
    // Squared tone-branch factor as produced by two identical parallel branches.
    const Poly p = linear(0.224491) * linear(0.224491) * linear(3.72813) * linear(51.8742) * linear(0.185293) *
                   linear(1.24526);
    cd roots[kMaxPolyDegree] {};
    REQUIRE(findRoots(p, roots, false, kColdIterations) == 6);
    for (int i = 0; i < 6; ++i) REQUIRE(roots[i].imag() == 0.0);
    std::vector<cd> found(roots, roots + 6);
    REQUIRE(std::count_if(found.begin(), found.end(),
                          [](cd r) { return std::abs(r + 0.224491) <= 1e-6; }) == 2);
}
