#include "circuit/ParamMapping.h"

#include <algorithm>
#include <cstddef>

namespace potlab::circuit {

namespace {

template <typename Arr>
double pick(const Arr& a, int index) {
    const int last = static_cast<int>(a.size()) - 1;
    return a[static_cast<std::size_t>(std::clamp(index, 0, last))];
}

int clampType(int t) { return std::clamp(t, 0, 3); }

double inputZ(const RecordingParams& r) {
    return r.recInputZ == 3 ? static_cast<double>(r.recInputZCustom) : pick(kInputZValues, r.recInputZ);
}

}  // namespace

CircuitSettings makeVirtual(const UserParams& u, const RecordingParams& r) {
    CircuitSettings s;
    s.position = u.position;
    s.layout = static_cast<Layout>(std::clamp(u.layout, 0, 2));
    // A pulled-up master tone in Pot only is the recording's own tone circuit at 10, including its wiring (on a blade,
    // the rear pickup has no tone), so nothing at all changes.
    s.toneWiring = u.toneWiring == 1 && !(u.potOnly && u.toneBypass) ? ToneWiring::Modern : ToneWiring::Vintage;
    s.volPotR = pick(kPotValues, u.volPot);
    s.tonePotR = pick(kPotValues, u.tonePot);
    s.volTaperA = u.volTaper == 0;
    s.toneTaperA = u.toneTaper == 0;
    // Pot only models the pots' own attenuation with the pickup taken out of the picture. A pulled-up pot is then
    // simply a pot at 10, as the recording had it, so pulling both up leaves the sound exactly as it was; with the
    // natural pickup the pot really leaves the circuit and its load goes with it.
    const bool pullVol = u.volBypass && !u.potOnly, pullTone = u.toneBypass && !u.potOnly;
    s.volume = u.potOnly && u.volBypass ? 10.0f : u.volume;
    s.tone1 = u.potOnly && u.toneBypass ? 10.0f : u.tone1;
    s.tone2 = u.potOnly && u.toneBypass ? 10.0f : u.tone2;
    s.volBypass = pullVol;
    s.toneBypass = pullTone;
    s.cap1 = makeCap(pick(kCapValues, u.cap1Value), static_cast<CapType>(clampType(u.cap1Type)), u.cap1Dev);
    s.cap2 = makeCap(pick(kCapValues, u.cap2Value), static_cast<CapType>(clampType(u.cap2Type)), u.cap2Dev);
    s.presetTone = kPresetToneKnob[std::clamp(u.toneSwitch, 0, 2)];
    s.tb = static_cast<TrebleBleed>(clampType(u.tbType));
    s.tbC = u.tbCap;
    s.tbR = u.tbRes;
    s.cableMeters = u.cableLen;
    s.rIn = inputZ(r);
    s.pickups = r.pickups;
    return s;
}

CircuitSettings makeRecording(const UserParams& u, const RecordingParams& r) {
    CircuitSettings s;
    s.position = u.position;
    s.layout = static_cast<Layout>(std::clamp(u.layout, 0, 2));
    s.toneWiring = ToneWiring::Vintage;
    s.volPotR = pick(kPotValues, r.recVolPot);
    s.tonePotR = pick(kPotValues, r.recTonePot);
    s.volTaperA = true;
    s.toneTaperA = true;
    s.volume = 10;
    s.tone1 = 10;
    s.tone2 = 10;
    s.cap1 = makeCap(pick(kCapValues, r.recToneCap), CapType::Ceramic, 0.0);
    s.cap2 = s.cap1;
    s.tb = TrebleBleed::None;
    s.cableMeters = r.recCableLen;
    s.rIn = inputZ(r);
    s.pickups = r.pickups;
    return s;
}

}  // namespace potlab::circuit
