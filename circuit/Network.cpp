#include "circuit/Network.h"

#include <algorithm>
#include <cstddef>

namespace potlab::circuit {

namespace {

constexpr double kResidualOhms = 1.0;

Rational pickupZ(const PickupParams& p) {
    const Rational coil = parallel(series(resistor(p.R), inductor(p.L)), capacitor(p.Cp));
    return p.Rp > 0.0 ? parallel(coil, resistor(p.Rp)) : coil;
}

Rational toneBranch(double potR, bool taperA, double knob, const CapParams& cap) {
    const double rheostat = potR * taper(knob, taperA) + kResidualOhms;
    return series(resistor(rheostat + cap.esr), capacitor(cap.C));
}

}  // namespace

Rational sourceImpedance(const CircuitSettings& s) {
    if (s.plainSource) return resistor(kPlainSourceOhms);
    const auto& pk = s.pickups;
    if (s.layout != Layout::fiveWay) {   // three stops: rear, both, front
        const int pos = std::clamp(s.position, 1, 5);
        if (pos == 1) return pickupZ(pk[2]);
        return pos <= 3 ? parallel(pickupZ(pk[2]), pickupZ(pk[0])) : pickupZ(pk[0]);
    }
    switch (std::clamp(s.position, 1, 5)) {
        case 1: return pickupZ(pk[2]);
        case 2: return parallel(pickupZ(pk[2]), pickupZ(pk[1]));
        case 3: return pickupZ(pk[1]);
        case 4: return parallel(pickupZ(pk[1]), pickupZ(pk[0]));
        default: return pickupZ(pk[0]);
    }
}

NetworkPieces buildNetwork(const CircuitSettings& s) {
    // A bypassed volume pot is out of the circuit: the signal goes straight through and nothing loads it to ground.
    const double tauVol = taper(s.volume, s.volTaperA);
    const Rational rTop = resistor(s.volBypass ? kResidualOhms : s.volPotR * (1.0 - tauVol) + kResidualOhms);
    const Rational rBot = resistor(s.volPotR * tauVol + kResidualOhms);

    Rational zSeries = rTop;
    switch (s.volBypass ? TrebleBleed::None : s.tb) {   // nothing to bleed past when the pot is out
        case TrebleBleed::None: break;
        case TrebleBleed::Cap:
            zSeries = parallel(rTop, capacitor(s.tbC));
            break;
        case TrebleBleed::CapParallelR:
            zSeries = parallel(rTop, parallel(capacitor(s.tbC), resistor(s.tbR)));
            break;
        case TrebleBleed::CapSeriesR:
            zSeries = parallel(rTop, series(capacitor(s.tbC), resistor(s.tbR)));
            break;
    }

    const Rational cable = capacitor(s.cableMeters * kCablePfPerMetre);
    const Rational zW = s.volBypass ? parallel(cable, resistor(s.rIn)) : parallel(parallel(rBot, cable), resistor(s.rIn));
    const Rational zPath = series(zSeries, zW);

    // Tone branches are combined first so identical branches collapse to Z/2.
    Rational zL = zPath;
    // The plugin models a passive volume/tone box: one master tone, whatever pickup was recorded.
    const bool hasTone1 = !s.toneBypass;   // a bypassed tone pot takes its cap out too
    const bool hasPreset = s.presetTone >= 0.0;   // the Gretsch tone switch: a second, fixed tone branch
    if (hasTone1 && hasPreset) {
        const Rational tb = parallel(toneBranch(s.tonePotR, s.toneTaperA, s.tone1, s.cap1),
                                     toneBranch(s.tonePotR, s.toneTaperA, s.presetTone, s.cap1));
        zL = parallel(zPath, tb);
    } else if (hasTone1) {
        zL = parallel(zPath, toneBranch(s.tonePotR, s.toneTaperA, s.tone1, s.cap1));
    } else if (hasPreset) {
        zL = parallel(zPath, toneBranch(s.tonePotR, s.toneTaperA, s.presetTone, s.cap1));
    }

    const Rational zSrc = sourceImpedance(s);

    // g = Z_W / (Z_ser + Z_W) in reduced form: N_W D_ser / (N_ser D_W + N_W D_ser).
    NetworkPieces out;
    out.g = { zW.num * zSeries.den, zSeries.num * zW.den + zW.num * zSeries.den };
    out.t = { zL.num, zSrc.num * zL.den + zL.num * zSrc.den };
    return out;
}

AnalogRatio makeRatio(const CircuitSettings& s) {
    const NetworkPieces v = buildNetwork(s);
    const Rational ds { sourceImpedance(s).den, Poly::constant(1.0) };
    const Rational one { Poly::constant(1.0), Poly::constant(1.0) };
    return { { v.g, v.t, ds, one }, { +1, +1, +1, +1 } };
}

std::complex<double> evalRatio(const AnalogRatio& ratio, double hz) {
    const std::complex<double> s = sAt(hz);
    std::complex<double> acc = 1.0;
    for (std::size_t i = 0; i < ratio.pieces.size(); ++i) {
        const std::complex<double> v = ratio.pieces[i].eval(s);
        acc = ratio.sign[i] > 0 ? acc * v : acc / v;
    }
    return acc;
}

}  // namespace potlab::circuit
