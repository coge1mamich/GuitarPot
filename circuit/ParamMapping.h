#pragma once

#include "circuit/Parts.h"
#include "circuit/Settings.h"

namespace potlab::circuit {

CircuitSettings makeVirtual(const UserParams&, const RecordingParams&);
// position from user; vol = tone = 10, Vintage, TB None, Ceramic dev 0
CircuitSettings makeRecording(const UserParams&, const RecordingParams&);

}  // namespace potlab::circuit
