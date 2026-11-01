#pragma once

// Frequency-response data for the graph (spec 6.3). Pure: no JUCE.

#include <array>

#include "circuit/Settings.h"

namespace potlab::gui {

constexpr int kGraphPoints = 256;

// 20 log10 |H_virt / H_rec| at kGraphPoints log-spaced frequencies, 20 Hz - 20 kHz inclusive, clamped to +-18 dB.
std::array<float, kGraphPoints> computeResponseDb(const circuit::UserParams&, const circuit::RecordingParams&);

// Frequency of graph point i (log-spaced, 20 Hz - 20 kHz).
double graphFrequency(int i);

}  // namespace potlab::gui
