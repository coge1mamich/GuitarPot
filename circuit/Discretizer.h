#pragma once

// Analog ratio -> biquad cascade (spec 4.1): root-find each polynomial,
// cancel shared pole/zero pairs, and map every real root and complex pair as
// its own factor with a magnitude-matched design: impulse-invariant poles and
// a min-phase numerator matched in magnitude at DC and 0.6 pi (real roots) or
// at DC, Nyquist and the natural frequency (pairs); zeros use the inverted
// pole design. Allocation-free, exception-free (audio-thread safe). Standard
// library only.

#include <array>
#include <complex>
#include <cstdint>

#include "circuit/Network.h"
#include "circuit/Poly.h"

namespace potlab::circuit {

constexpr int kMaxSections = 24;

struct Biquad { double b0, b1, b2, a1, a2; };   // a0 = 1

enum class SectionKind : uint8_t { Pair, PairBlt, TwoReal, OneReal };

struct CascadeCoeffs {
    std::array<Biquad, kMaxSections> s {};
    std::array<SectionKind, kMaxSections> kind {};
    int numSections = 0;
    double gain = 1.0;
    bool coldRestart = false;   // some slot needed a cold root search in this call
    bool sameStructure(const CascadeCoeffs& o) const;   // numSections and kind[] equal
};

// Slot 2p holds the numerator roots of piece p, slot 2p + 1 its denominator roots.
struct RootCache {
    std::array<std::array<std::complex<double>, kMaxPolyDegree>, 8> roots {};
    std::array<int, 8> count {};
    bool valid = false;
};

// On success fills out and updates cache. Returns false (out and cache untouched)
// if a root search fails, the cascade needs more than kMaxSections sections, a
// digital pole lies on or outside |z| = 1 - 1e-9, or a coefficient is not finite.
bool discretize(const AnalogRatio&, double sampleRate, RootCache&, CascadeCoeffs& out);

// Frequency response of the cascade (including gain) at hz.
std::complex<double> evalCascade(const CascadeCoeffs&, double hz, double sampleRate);

}  // namespace potlab::circuit
