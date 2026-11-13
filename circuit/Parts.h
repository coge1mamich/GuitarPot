#pragma once

// Physical parts model: pot tapers, capacitor types / ESR, pickup defaults.
// Standard library only.

#include <array>

namespace potlab::circuit {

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

// How a guitar's pickups and tone controls are wired.
//   fiveWay          three pickups on a 5-way blade (positions 1..5, see Network.h)
//   twoPickupTones   two pickups on a 3-way switch, each with its own tone control (Les Paul)
//   twoPickupOneTone two pickups on a 3-way switch sharing one tone control (Telecaster, Gretsch)
// A 3-way guitar uses pickups[0] = front (neck) and pickups[2] = rear (bridge); pickups[1] is unused. Its three
// stops are circuit positions 5 (front), 2 (both) and 1 (rear).
enum class Layout { fiveWay = 0, twoPickupTones = 1, twoPickupOneTone = 2 };

struct GuitarModel {
    const char* name;
    Layout layout;
    std::array<PickupParams, 3> pickups;
};

// In gui::SkinId order. Vintage / original pickups, from typical published figures (not measurements): L in
// henries, R in ohms, Cp in farads. Bridge pickups are wound a little hotter than neck ones, so they ring lower.
constexpr std::array<GuitarModel, 6> kGuitars {{
    { "LP Special (P-90)", Layout::twoPickupTones,
      {{ {7.0, 8000, 120e-12}, {7.0, 8000, 120e-12}, {7.0, 8200, 120e-12} }} },
    { "Stratocaster", Layout::fiveWay,   // 1950s-60s: neck, middle, bridge
      {{ {2.2, 5700, 105e-12}, {2.3, 5800, 105e-12}, {2.5, 6200, 110e-12} }} },
    { "Telecaster", Layout::twoPickupOneTone,
      {{ {2.2, 6500, 100e-12}, {2.2, 6500, 100e-12}, {3.0, 7400, 120e-12} }} },   // 1950s
    { "Les Paul (PAF)", Layout::twoPickupTones,
      {{ {3.9, 7600, 150e-12}, {3.9, 7600, 150e-12}, {4.4, 8200, 150e-12} }} },   // 1950s PAF
    { "Gretsch Tennessean", Layout::twoPickupOneTone,
      {{ {1.4, 3800, 120e-12}, {1.4, 3800, 120e-12}, {1.7, 4200, 120e-12} }} },   // Filter'Tron: ~4k, low L (repro figures)
    { "Jazzmaster", Layout::twoPickupOneTone,   // reissue figures: wide, flat coils, low L for their size
      {{ {3.2, 6800, 120e-12}, {3.2, 6800, 120e-12}, {3.2, 6800, 120e-12} }} },
}};
constexpr int kGretschGuitar = 4;
constexpr int kJazzmasterGuitar = 5;
// Gretsch tone switch: 0 = slight roll-off, 1 = off, 2 = medium roll-off. A stop other than "off" adds a second tone
// branch in parallel with the master tone, set like a tone knob at this value (Gretsch: about 9 and about 6).
constexpr double kPresetToneKnob[3] { 9.0, -1.0, 6.0 };
constexpr int kNumGuitars = static_cast<int>(kGuitars.size());

// Loss across every pickup in the plugin. Without it an unloaded coil rings far above a real one: with both pots
// bypassed the 5 kHz peak is +14 dB, with 100 kOhm +2.5..4.5 dB (a real unloaded pickup has a Q of about 3).
constexpr double kPickupLossOhms = 100e3;
// "Pot only" mode: loss low enough that the pickup has no resonance (Q of about 0.2).
constexpr double kPickupDampedOhms = 15e3;

struct CapParams { double C, esr; };

struct CircuitSettings {                // physical values
    int position = 3;                   // 1..5
    Layout layout = Layout::fiveWay;
    double volPotR = 250e3, tonePotR = 250e3;
    bool volTaperA = true, toneTaperA = true;
    double volume = 10, tone1 = 10;   // 0..10
    bool volBypass = false, toneBypass = false;   // pot removed from the circuit: no pot, no tone branches
    double presetTone = -1;             // Gretsch tone switch: knob value of the extra tone branch, < 0 = none
    CapParams cap1 {};
    TrebleBleed tb = TrebleBleed::None;
    double tbC = 1e-9, tbR = 150e3;
    double cableMeters = 3.0;
    double rIn = 1e6;
    bool plainSource = false;           // Pot only: the pickup is replaced by a plain resistor (kPlainSourceOhms), only the pots remain
    std::array<PickupParams, 3> pickups = kDefaultPickups;
};

constexpr std::array<double, 4> kPotValues { 250e3, 500e3, 1e6, 50e3 };   // 50k appended: saved indices stay valid
constexpr std::array<double, 7> kCapValues { 0.1e-6, 0.068e-6, 0.047e-6, 0.033e-6, 0.022e-6, 0.015e-6, 0.01e-6 };
// What the virtual guitar plugs into: a typical 1 Mohm instrument input.
constexpr double kInputZOhms = 1e6;
// Pot only: what stands in for the pickup (a typical winding resistance). It is a source the tone control can load, and the
// same whichever pickup is selected.
constexpr double kPlainSourceOhms = 6e3;
// Pot only: an input that loads nothing.
constexpr double kIdealInputOhms = 1e9;
constexpr double kCablePfPerMetre = 100e-12;

double taper(double knob0to10, bool audioTaper);
double capTanDelta(CapType);
double capDeviationRange(CapType);
CapParams makeCap(double nominalC, CapType, double deviationNorm);  // C = nominal*(1 + dev*range), esr from tan delta

}  // namespace potlab::circuit
