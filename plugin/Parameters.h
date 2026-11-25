#pragma once

// Plugin parameters (spec 5.1 - 5.5): IDs, the APVTS layout, and the mapping
// from plain parameter values to the circuit's UserParams / SourceParams.

#include <array>
#include <cmath>

#include <juce_audio_processors/juce_audio_processors.h>

#include "circuit/Settings.h"

namespace potlab {

namespace ids {
// Arrays rather than `const char*`: an inline array variable has a single address
// program-wide, so IDs can be matched by pointer identity on the audio thread.
// 5.1 I/O
inline constexpr char inGain[] = "inGain";
inline constexpr char outGain[] = "outGain";
// 5.2 Main
inline constexpr char volume[] = "volume";
inline constexpr char tone[] = "tone";   // Master Tone: the one tone circuit
inline constexpr char volumeUp[] = "volumeUp";   // pulled up: the volume pot is disconnected from the circuit (no-load bypass)
inline constexpr char cableBypass[] = "cableBypass";   // the cable is out of the circuit
inline constexpr char toneUp[] = "toneUp";       // pulled up: the master tone branch is disconnected (no-load bypass)
inline constexpr char position[] = "position";
// 5.3 Wiring / Parts
inline constexpr char volPotValue[] = "volPotValue";
inline constexpr char volPotTaper[] = "volPotTaper";
inline constexpr char tonePotValue[] = "tonePotValue";
inline constexpr char tonePotTaper[] = "tonePotTaper";
inline constexpr char tone1CapValue[] = "tone1CapValue";
inline constexpr char tone1CapType[] = "tone1CapType";
inline constexpr char tone1CapDev[] = "tone1CapDev";
inline constexpr char tbOn[] = "tbOn";       // the treble bleed in or out of the circuit
inline constexpr char tbType[] = "tbType";   // which bleed: Cap, Cap || R, Cap + R (see makeUserParams)
inline constexpr char tbCap[] = "tbCap";
inline constexpr char tbRes[] = "tbRes";
inline constexpr char cableLen[] = "cableLen";
inline constexpr char guitar[] = "guitar";   // which guitar (gui::SkinId order): pickups, switch and tone wiring
inline constexpr char circuit[] = "circuit";   // Jazzmaster only: 0 lead, 1 rhythm (rhythm = neck pickup, its own parts)
inline constexpr char toneSwitch[] = "toneSwitch";   // Gretsch tone switch: 0 slight roll-off, 1 off, 2 medium
inline constexpr char pickupMode[] = "pickupMode";   // 0 = natural pickup resonance, 1 = pot only (resonance damped away)
// 5.5 Advanced (pickups)
inline constexpr char puFrontL[] = "puFrontL";
inline constexpr char puFrontR[] = "puFrontR";
inline constexpr char puFrontCp[] = "puFrontCp";
inline constexpr char puMiddleL[] = "puMiddleL";
inline constexpr char puMiddleR[] = "puMiddleR";
inline constexpr char puMiddleCp[] = "puMiddleCp";
inline constexpr char puRearL[] = "puRearL";
inline constexpr char puRearR[] = "puRearR";
inline constexpr char puRearCp[] = "puRearCp";
inline constexpr char inputZ[] = "inputZ";   // interface input impedance, Ohm
inline constexpr char circuitColor[] = "circuitColor";   // 0 = Off, 1 = Subtle, 2 = Vintage (1x ADAA1 nonlinearity)
}  // namespace ids

extern const std::array<const char*, 35> kAllParamIds;   // every parameter, spec 5.1 - 5.5
extern const std::array<const char*, 18> kAbParamIds;    // spec 5.2 (5) + 5.3 (11)

// [pickup][0 = L, 1 = R, 2 = Cp]; pickup 0 = front, 1 = middle, 2 = rear.
inline constexpr std::array<std::array<const char*, 3>, 3> kPickupParamIds {{
    { ids::puFrontL, ids::puFrontR, ids::puFrontCp },
    { ids::puMiddleL, ids::puMiddleR, ids::puMiddleCp },
    { ids::puRearL, ids::puRearR, ids::puRearCp } }};

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

inline int guitarIndex(int v) { return v < 0 ? 0 : (v >= circuit::kNumGuitars ? circuit::kNumGuitars - 1 : v); }

// getPlain(const char* id) -> float returns the plain value (choices: their index).
template <typename Get>
circuit::UserParams makeUserParams(Get&& getPlain) {
    auto i = [&](const char* id) { return static_cast<int>(std::lround(getPlain(id))); };
    circuit::UserParams u;
    // Pulled up, a pot is disconnected from the circuit (no-load bypass) while the knob keeps its position.
    u.volume = getPlain(ids::volume);
    u.volBypass = getPlain(ids::volumeUp) > 0.5f;
    u.toneBypass = getPlain(ids::toneUp) > 0.5f;
    u.cableBypass = getPlain(ids::cableBypass) > 0.5f;
    u.potOnly = i(ids::pickupMode) == 1;
    u.tone1 = getPlain(ids::tone);
    u.cap1Dev = getPlain(ids::tone1CapDev);
    u.tbCap = getPlain(ids::tbCap);
    u.tbRes = getPlain(ids::tbRes);
    u.cableLen = getPlain(ids::cableLen);
    const bool rhythm = i(ids::guitar) == circuit::kJazzmasterGuitar && i(ids::circuit) == 1;
    u.position = rhythm ? 5 : i(ids::position);
    u.layout = static_cast<int>(circuit::kGuitars[static_cast<std::size_t>(guitarIndex(i(ids::guitar)))].layout);
    u.toneSwitch = i(ids::guitar) == circuit::kGretschGuitar ? i(ids::toneSwitch) : 1;   // only the Gretsch has the switch
    u.volPot = i(ids::volPotValue);
    u.tonePot = i(ids::tonePotValue);
    u.volTaper = i(ids::volPotTaper);
    u.toneTaper = i(ids::tonePotTaper);
    u.cap1Value = i(ids::tone1CapValue);
    u.cap1Type = i(ids::tone1CapType);
    u.tbType = i(ids::tbOn) != 0 ? 1 + i(ids::tbType) : 0;   // circuit: 0 None, 1 Cap, 2 Cap || R, 3 Cap + R
    return u;
}

template <typename Get>
circuit::SourceParams makeSourceParams(Get&& getPlain) {
    auto i = [&](const char* id) { return static_cast<int>(std::lround(getPlain(id))); };
    circuit::SourceParams r;
    // "Pot only" damps the pickup resonance away, leaving the pots' own attenuation.
    const double pickupLoss = i(ids::pickupMode) == 1 ? circuit::kPickupDampedOhms : circuit::kPickupLossOhms;
    for (std::size_t p = 0; p < r.pickups.size(); ++p)
        r.pickups[p] = { getPlain(kPickupParamIds[p][0]), getPlain(kPickupParamIds[p][1]),
                         getPlain(kPickupParamIds[p][2]), pickupLoss };
    r.inputOhms = getPlain(ids::inputZ);
    return r;
}

// The chosen guitar's own value of pickup `pickup` (0 front, 1 middle, 2 rear), field `field` (0 L, 1 R, 2 Cp).
float pickupPresetValue(int guitar, std::size_t pickup, std::size_t field);
bool pickupEdited(juce::AudioProcessorValueTreeState&, std::size_t pickup, std::size_t field);   // differs from the guitar's value
bool anyPickupEdited(juce::AudioProcessorValueTreeState&);
// Sets every pickup parameter (spec 5.5) to the values of the chosen guitar (the current one if guitar < 0).
void resetPickupParams(juce::AudioProcessorValueTreeState&, int guitar = -1);

}  // namespace potlab
