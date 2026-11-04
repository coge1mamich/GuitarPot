#pragma once

// Guitar circuit as rational functions (spec 3.1, 3.2) and the analog
// ratio H_virt / H_rec (spec 2.1). Standard library only.

#include <array>
#include <complex>

#include "circuit/Parts.h"
#include "circuit/Poly.h"
#include "circuit/Settings.h"

namespace potlab::circuit {

struct ActiveTones { bool tone1, tone2; };

// Spec 3.2 table. position is clamped to 1..5.
ActiveTones activeTones(int position, ToneWiring);
ActiveTones activeTones(int position, ToneWiring, Layout);   // 3-way guitars: see Layout in Parts.h

// Selected pickup(s) as (R + sL) || Cp; positions 2 and 4 are two such in parallel.
Rational sourceImpedance(const CircuitSettings&);

// H = g * Z_L / (Z_src + Z_L) = g * t * D_s, with Z_src = N_s / D_s.
struct NetworkPieces {
    Rational g;   // Z_W / Z_path = N_W D_ser / (N_ser D_W + N_W D_ser), reduced form
    Rational t;   // N_L / (N_s * D_L + N_L * D_s)
};

NetworkPieces buildNetwork(const CircuitSettings&);

// H_virt / H_rec = (g_v * t_v) / (g_r * t_r); D_s cancels.
struct AnalogRatio {
    std::array<Rational, 4> pieces;   // g_v, t_v, g_r, t_r
    std::array<int, 4> sign;          // +1, +1, -1, -1
};

AnalogRatio makeRatio(const CircuitSettings& virt, const CircuitSettings& rec);
std::complex<double> evalRatio(const AnalogRatio&, double hz);

}  // namespace potlab::circuit
