#pragma once

// Physical parts model: pot tapers, capacitor types / ESR, pickup defaults.
// Standard library only.

#include <array>

namespace potlab::circuit {

enum class ToneWiring { Vintage = 0, Modern = 1 };
enum class TrebleBleed { None = 0, Cap = 1, CapParallelR = 2, CapSeriesR = 3 };
enum class CapType { Ceramic = 0, Polyester = 1, Polypropylene = 2, PaperInOil = 3 };

struct PickupParams {
    double L, R, Cp;
    double Rp = 0;   // iron/eddy-current loss as a resistor across the coil; 0 = lossless
    bool operator==(const PickupParams&) const = default;
};

constexpr std::array<PickupParams, 3> kDefaultPickups {{ {2.4, 6000, 110e-12},   // 0 front (neck)
                                                         {2.4, 6000, 110e-12},   // 1 middle
                                                         {2.6, 6400, 110e-12} }};// 2 rear (bridge)

// Loss across every pickup in the plugin. Without it an unloaded coil rings far above a real one: with both pots
// bypassed the 5 kHz peak is +14 dB, with 100 kOhm +2.5..4.5 dB (a real unloaded pickup has a Q of about 3).
constexpr double kPickupLossOhms = 100e3;
// "Pot only" mode: loss low enough that the pickup has no resonance (Q of about 0.2).
constexpr double kPickupDampedOhms = 15e3;

struct CapParams { double C, esr; };

struct CircuitSettings {                // physical values
    int position = 3;                   // 1..5
    ToneWiring toneWiring = ToneWiring::Vintage;
    double volPotR = 250e3, tonePotR = 250e3;
    bool volTaperA = true, toneTaperA = true;
    double volume = 10, tone1 = 10, tone2 = 10;   // 0..10
    bool volBypass = false, toneBypass = false;   // pot removed from the circuit: no pot, no tone branches
    CapParams cap1 {}, cap2 {};
    TrebleBleed tb = TrebleBleed::None;
    double tbC = 1e-9, tbR = 150e3;
    double cableMeters = 3.0;
    double rIn = 1e6;
    std::array<PickupParams, 3> pickups = kDefaultPickups;
};

constexpr std::array<double, 3> kPotValues { 250e3, 500e3, 1e6 };
constexpr std::array<double, 7> kCapValues { 0.1e-6, 0.068e-6, 0.047e-6, 0.033e-6, 0.022e-6, 0.015e-6, 0.01e-6 };
constexpr std::array<double, 3> kInputZValues { 500e3, 1e6, 2.2e6 };   // index 3 = custom
constexpr double kCablePfPerMetre = 100e-12;

double taper(double knob0to10, bool audioTaper);
double capTanDelta(CapType);
double capDeviationRange(CapType);
CapParams makeCap(double nominalC, CapType, double deviationNorm);  // C = nominal*(1 + dev*range), esr from tan delta

}  // namespace potlab::circuit
