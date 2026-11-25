#include "plugin/Presets.h"

#include "plugin/Parameters.h"

namespace potlab {

const std::vector<Preset>& factoryPresets() {
    static const std::vector<Preset> presets {
        { "Vintage '57",
          { { ids::volPotValue, 0 }, { ids::tonePotValue, 0 },
            { ids::tone1CapValue, 0 }, { ids::tone1CapType, 3 } } },
        { "Modern",
          { { ids::volPotValue, 0 }, { ids::tonePotValue, 0 },
            { ids::tone1CapValue, 4 }, { ids::tone1CapType, 1 }, { ids::tbOn, 1 }, { ids::tbType, 1 },
            { ids::tbCap, 1e-9f }, { ids::tbRes, 150000.0f } } },
        { "500k Mod",
          { { ids::volPotValue, 1 }, { ids::tonePotValue, 1 }, { ids::tone1CapValue, 4 },
            { ids::tbOn, 1 }, { ids::tbType, 0 }, { ids::tbCap, 1e-9f } } },
    };
    return presets;
}

}  // namespace potlab
