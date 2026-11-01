#pragma once

// Factory presets (spec 5.7), as plain A/B-parameter values.

#include <utility>
#include <vector>

namespace potlab {

struct Preset {
    const char* name;
    std::vector<std::pair<const char*, float>> values;   // unlisted A/B parameters take their defaults
};

const std::vector<Preset>& factoryPresets();

}  // namespace potlab
