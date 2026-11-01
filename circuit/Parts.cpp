#include "circuit/Parts.h"

#include <algorithm>
#include <cmath>

namespace potlab::circuit {

double taper(double knob0to10, bool audioTaper) {
    const double x = std::clamp(knob0to10 / 10.0, 0.0, 1.0);
    return audioTaper ? (std::pow(81.0, x) - 1.0) / 80.0 : x;
}

double capTanDelta(CapType t) {
    switch (t) {
        case CapType::Ceramic: return 0.025;
        case CapType::Polyester: return 0.007;
        case CapType::Polypropylene: return 0.0005;
        case CapType::PaperInOil: return 0.010;
    }
    return 0.025;
}

double capDeviationRange(CapType t) {
    switch (t) {
        case CapType::Ceramic: return 0.20;
        case CapType::Polyester: return 0.10;
        case CapType::Polypropylene: return 0.05;
        case CapType::PaperInOil: return 0.10;
    }
    return 0.20;
}

CapParams makeCap(double nominalC, CapType type, double deviationNorm) {
    const double c = nominalC * (1.0 + deviationNorm * capDeviationRange(type));
    const double esr = capTanDelta(type) / (2.0 * 3.14159265358979323846 * 1000.0 * c);
    return { c, esr };
}

}  // namespace potlab::circuit
