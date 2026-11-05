#include "plugin/gui/ResponseData.h"

#include <algorithm>
#include <cmath>

#include "circuit/Network.h"
#include "circuit/ParamMapping.h"

namespace potlab::gui {

double graphFrequency(int i) {
    return 20.0 * std::pow(1000.0, static_cast<double>(i) / (kGraphPoints - 1));
}

std::array<float, kGraphPoints> computeResponseDb(const circuit::UserParams& user, const circuit::RecordingParams& rec) {
    const auto ratio = circuit::makeRatio(circuit::makeVirtual(user, rec), circuit::makeRecording(user, rec));
    std::array<float, kGraphPoints> out {};
    for (int i = 0; i < kGraphPoints; ++i) {
        const double mag = std::abs(circuit::evalRatio(ratio, graphFrequency(i)));
        const double db = mag > 0.0 ? 20.0 * std::log10(mag) : -kGraphDbLimit;
        out[static_cast<std::size_t>(i)] = static_cast<float>(std::clamp(db, -kGraphDbLimit, kGraphDbLimit));
    }
    return out;
}

}  // namespace potlab::gui
