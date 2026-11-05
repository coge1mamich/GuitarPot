#pragma once

// Raw user-facing parameter structs (spec 5.2 - 5.5).

#include <array>

#include "circuit/Parts.h"

namespace potlab::circuit {

struct UserParams {                     // raw A/B-target parameter values (spec 5.2, 5.3)
    // continuous (smoothed)
    float volume = 10, tone1 = 10;
    float cap1Dev = 0;                 // -1..+1
    float tbCap = 1e-9f, tbRes = 150e3f, cableLen = 3.0f;
    // discrete (crossfaded)
    int position = 3, volPot = 0, tonePot = 0, volTaper = 0, toneTaper = 0;
    bool volBypass = false, toneBypass = false;   // pot taken out of the circuit (pulled up)
    bool cableBypass = false;           // the cable is out of the circuit
    bool potOnly = false;               // "Pot only": the pickups are damped; a pulled-up pot then stays in as a pot at 10
    int layout = 0;                     // circuit::Layout of the guitar
    int toneSwitch = 1;                 // Gretsch tone switch: 0 slight roll-off, 1 off, 2 medium (see kPresetToneKnob)
    int cap1Value = 2, cap1Type = 0, tbType = 0;
};

struct SourceParams {                   // the guitar's pickups, treated as discrete
    std::array<PickupParams, 3> pickups = kDefaultPickups;
    double inputOhms = kInputZOhms;     // what the cable plugs into (the interface input)
    bool operator==(const SourceParams&) const = default;
};

}  // namespace potlab::circuit
