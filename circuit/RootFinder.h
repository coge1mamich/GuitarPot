#pragma once

// Aberth-Ehrlich polynomial root finder. Allocation-free, exception-free
// (audio-thread safe). Standard library only.

#include <complex>

#include "circuit/Poly.h"

namespace potlab::circuit {

constexpr int kColdIterations = 100;
constexpr int kWarmIterations = 12;

// Finds all roots of p. Leading exact-zero coefficients are ignored (effective
// degree); exact-zero low coefficients are returned as roots at 0, placed first.
// If warmStart, roots[0..degree) are initial guesses (slot order is preserved);
// otherwise they are generated. roots must hold at least `degree` entries.
// Converged when every Newton correction is below 1e-12 relative, or every root
// meets the residual bound |p(z)| <= 16 eps sum |c_k| |z|^k (multiple roots).
// Roots with |imag| <= 1e-6 * max(1, |z|) are returned exactly real.
// Returns the number of roots (the effective degree; 0 for a constant),
// or -1 if p is identically zero or the iteration did not converge within maxIter
// (roots[] content is then unspecified).
int findRoots(const Poly& p, std::complex<double>* roots, bool warmStart, int maxIter);

}  // namespace potlab::circuit
