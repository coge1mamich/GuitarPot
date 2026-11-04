#pragma once

// Raw user-facing parameter structs (spec 5.2 - 5.5).

#include <array>

#include "circuit/Parts.h"

namespace potlab::circuit {

struct UserParams {                     // raw A/B-target parameter values (spec 5.2, 5.3)
    // continuous (smoothed)
    float volume = 10, tone1 = 10, tone2 = 10;
    float cap1Dev = 0, cap2Dev = 0;     // -1..+1
    float tbCap = 1e-9f, tbRes = 150e3f, cableLen = 3.0f;
    // discrete (crossfaded)
    int position = 3, toneWiring = 0, volPot = 0, tonePot = 0, volTaper = 0, toneTaper = 0;
    bool volBypass = false, toneBypass = false;   // pot taken out of the circuit (pulled up)
    bool potOnly = false;               // "Pot only": the pickups are damped; a pulled-up pot then stays in as a pot at 10
    int layout = 0;                     // circuit::Layout of the guitar
    int toneSwitch = 1;                 // Gretsch tone switch: 0 slight roll-off, 1 off, 2 medium (see kPresetToneKnob)
    int cap1Value = 2, cap2Value = 2, cap1Type = 0, cap2Type = 0, tbType = 0;
};

struct RecordingParams {                // spec 5.4 + 5.5, all treated as discrete
    int recVolPot = 0, recTonePot = 0, recToneCap = 2;
    float recCableLen = 3.0f;
    int recInputZ = 1; float recInputZCustom = 1e6f;
    std::array<PickupParams, 3> pickups = kDefaultPickups;
    bool operator==(const RecordingParams&) const = default;
};

}  // namespace potlab::circuit
