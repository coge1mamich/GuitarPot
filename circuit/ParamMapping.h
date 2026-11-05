#pragma once

#include "circuit/Parts.h"
#include "circuit/Settings.h"

namespace potlab::circuit {

CircuitSettings makeVirtual(const UserParams&, const SourceParams&);

}  // namespace potlab::circuit
