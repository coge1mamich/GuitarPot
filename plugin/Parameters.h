#pragma once

// Plugin parameters (spec 5.1 - 5.5): IDs, the APVTS layout, and the mapping
// from plain parameter values to the circuit's UserParams / RecordingParams.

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
inline constexpr char tone[] = "tone";   // Master Tone: drives both tone networks
inline constexpr char volumeUp[] = "volumeUp";   // pulled up (full up): the volume pot is bypassed, as if at 10
inline constexpr char toneUp[] = "toneUp";       // pulled up (full up): the master tone is bypassed, as if at 10
inline constexpr char position[] = "position";
// 5.3 Wiring / Parts
inline constexpr char toneWiring[] = "toneWiring";
inline constexpr char volPotValue[] = "volPotValue";
inline constexpr char volPotTaper[] = "volPotTaper";
inline constexpr char tonePotValue[] = "tonePotValue";
inline constexpr char tonePotTaper[] = "tonePotTaper";
inline constexpr char tone1CapValue[] = "tone1CapValue";
inline constexpr char tone2CapValue[] = "tone2CapValue";
inline constexpr char tone1CapType[] = "tone1CapType";
inline constexpr char tone2CapType[] = "tone2CapType";
inline constexpr char tone1CapDev[] = "tone1CapDev";
inline constexpr char tone2CapDev[] = "tone2CapDev";
inline constexpr char tbType[] = "tbType";
inline constexpr char tbCap[] = "tbCap";
inline constexpr char tbRes[] = "tbRes";
inline constexpr char cableLen[] = "cableLen";
// 5.4 Recording
inline constexpr char recVolPot[] = "recVolPot";
inline constexpr char recTonePot[] = "recTonePot";
inline constexpr char recToneCap[] = "recToneCap";
inline constexpr char recCableLen[] = "recCableLen";
inline constexpr char recInputZ[] = "recInputZ";
inline constexpr char recInputZCustom[] = "recInputZCustom";
inline constexpr char guitar[] = "guitar";   // which guitar (gui::SkinId order): pickups, switch and tone wiring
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
}  // namespace ids

extern const std::array<const char*, 40> kAllParamIds;   // every parameter, spec 5.1 - 5.5
extern const std::array<const char*, 20> kAbParamIds;    // spec 5.2 (5) + 5.3 (15)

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
    // Pulled up, a pot is bypassed: the circuit sees it full up (10) wherever its knob is.
    u.volume = getPlain(ids::volume);
    u.volBypass = getPlain(ids::volumeUp) > 0.5f;
    u.toneBypass = getPlain(ids::toneUp) > 0.5f;
    u.potOnly = i(ids::pickupMode) == 1;
    u.tone1 = u.tone2 = getPlain(ids::tone);   // one master knob feeds both tone networks
    u.cap1Dev = getPlain(ids::tone1CapDev);
    u.cap2Dev = getPlain(ids::tone2CapDev);
    u.tbCap = getPlain(ids::tbCap);
    u.tbRes = getPlain(ids::tbRes);
    u.cableLen = getPlain(ids::cableLen);
    u.position = i(ids::position);
    u.layout = static_cast<int>(circuit::kGuitars[static_cast<std::size_t>(guitarIndex(i(ids::guitar)))].layout);
    u.toneSwitch = i(ids::guitar) == circuit::kGretschGuitar ? i(ids::toneSwitch) : 1;   // only the Gretsch has the switch
    u.toneWiring = 1;   // the tone works at every position, the rear included; the Tone Wiring parameter is retired
    u.volPot = i(ids::volPotValue);
    u.tonePot = i(ids::tonePotValue);
    u.volTaper = i(ids::volPotTaper);
    u.toneTaper = i(ids::tonePotTaper);
    u.cap1Value = i(ids::tone1CapValue);
    u.cap2Value = i(ids::tone2CapValue);
    u.cap1Type = i(ids::tone1CapType);
    u.cap2Type = i(ids::tone2CapType);
    u.tbType = i(ids::tbType);
    return u;
}

template <typename Get>
circuit::RecordingParams makeRecordingParams(Get&& getPlain) {
    auto i = [&](const char* id) { return static_cast<int>(std::lround(getPlain(id))); };
    circuit::RecordingParams r;
    r.recVolPot = i(ids::recVolPot);
    r.recTonePot = i(ids::recTonePot);
    r.recToneCap = i(ids::recToneCap);
    r.recCableLen = getPlain(ids::recCableLen);
    r.recInputZ = i(ids::recInputZ);
    r.recInputZCustom = getPlain(ids::recInputZCustom);
    // "Pot only" damps the pickup resonance away, leaving the pots' own attenuation.
    const double pickupLoss = i(ids::pickupMode) == 1 ? circuit::kPickupDampedOhms : circuit::kPickupLossOhms;
    for (std::size_t p = 0; p < r.pickups.size(); ++p)
        r.pickups[p] = { getPlain(kPickupParamIds[p][0]), getPlain(kPickupParamIds[p][1]),
                         getPlain(kPickupParamIds[p][2]), pickupLoss };
    return r;
}

// The chosen guitar's own value of pickup `pickup` (0 front, 1 middle, 2 rear), field `field` (0 L, 1 R, 2 Cp).
float pickupPresetValue(int guitar, std::size_t pickup, std::size_t field);
bool pickupEdited(juce::AudioProcessorValueTreeState&, std::size_t pickup, std::size_t field);   // differs from the guitar's value
bool anyPickupEdited(juce::AudioProcessorValueTreeState&);
// Changing guitar: a pickup value that still equals the old guitar's takes the new guitar's; a value the user
// changed is kept.
void switchGuitarPickups(juce::AudioProcessorValueTreeState&, int fromGuitar, int toGuitar);

// Sets every pickup parameter (spec 5.5) to the values of the chosen guitar (the current one if guitar < 0).
void resetPickupParams(juce::AudioProcessorValueTreeState&, int guitar = -1);

}  // namespace potlab
