#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "plugin/ABState.h"
#include "plugin/Parameters.h"
#include "plugin/PluginProcessor.h"
#include "plugin/gui/ResponseData.h"

using Catch::Approx;
namespace ids = potlab::ids;

namespace {
std::array<float, potlab::gui::kGraphPoints> responseOf(potlab::PotLabProcessor& p) {
    auto get = [&](const char* id) { return p.apvts.getRawParameterValue(id)->load(); };
    return potlab::gui::computeResponseDb(potlab::makeUserParams(get), potlab::makeSourceParams(get));
}
}  // namespace

TEST_CASE("response at defaults is flat in the lows and rolls the top off") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    const auto r = responseOf(p);
    for (int i = 0; i < potlab::gui::kGraphPoints; ++i)
        if (potlab::gui::graphFrequency(i) <= 200.0) CHECK(std::abs(r[static_cast<std::size_t>(i)]) < 0.3f);
    CHECK(r.back() < -3.0f);   // ten and ten still load the pickup: the pots and the cable take the very top
}

TEST_CASE("tone 0 cuts highs") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::position, 3.0f);
    potlab::setPlainValue(p.apvts, ids::tone, 0.0f);
    const auto r = responseOf(p);
    int i100 = 0, i5k = 0;
    for (int i = 0; i < potlab::gui::kGraphPoints; ++i) {
        if (potlab::gui::graphFrequency(i) <= 100.0) i100 = i;
        if (potlab::gui::graphFrequency(i) <= 5000.0) i5k = i;
    }
    CHECK(r[static_cast<std::size_t>(i5k)] < r[static_cast<std::size_t>(i100)] - 6.0f);
}

TEST_CASE("master tone 0 cuts highs at position 4") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::position, 4.0f);
    potlab::setPlainValue(p.apvts, ids::tone, 0.0f);
    const auto r = responseOf(p);
    int i100 = 0, i5k = 0;
    for (int i = 0; i < potlab::gui::kGraphPoints; ++i) {
        if (potlab::gui::graphFrequency(i) <= 100.0) i100 = i;
        if (potlab::gui::graphFrequency(i) <= 5000.0) i5k = i;
    }
    CHECK(r[static_cast<std::size_t>(i5k)] <= r[static_cast<std::size_t>(i100)] - 6.0f);
}

TEST_CASE("clamped to the graph limit") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::volume, 0.0f);
    for (float v : responseOf(p)) CHECK(v == Approx(static_cast<float>(-potlab::gui::kGraphDbLimit)));
}
