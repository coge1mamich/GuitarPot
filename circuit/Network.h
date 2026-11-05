#pragma once

// Guitar circuit as rational functions (spec 3.1, 3.2) and its analog transfer function
// H = g * t * D_s: the whole volume / tone circuit, pickup resonance included. Standard library only.

#include <array>
#include <complex>

#include "circuit/Parts.h"
#include "circuit/Poly.h"
#include "circuit/Settings.h"

namespace potlab::circuit {

// Selected pickup(s) as (R + sL) || Cp; positions 2 and 4 are two such in parallel.
Rational sourceImpedance(const CircuitSettings&);

// H = g * Z_L / (Z_src + Z_L) = g * t * D_s, with Z_src = N_s / D_s.
struct NetworkPieces {
    Rational g;   // Z_W / Z_path = N_W D_ser / (N_ser D_W + N_W D_ser), reduced form
    Rational t;   // N_L / (N_s * D_L + N_L * D_s)
};

NetworkPieces buildNetwork(const CircuitSettings&);

// H = g * t * D_s, as four factors (the last is the constant 1).
struct AnalogRatio {
    std::array<Rational, 4> pieces;   // g, t, D_s, 1
    std::array<int, 4> sign;          // all +1
};

AnalogRatio makeRatio(const CircuitSettings&);
std::complex<double> evalRatio(const AnalogRatio&, double hz);

}  // namespace potlab::circuit
