#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "plugin/ABState.h"
#include "plugin/Parameters.h"
#include "plugin/PluginProcessor.h"
#include "plugin/gui/ResponseData.h"

using Catch::Approx;
namespace ids = potlab::ids;

namespace {
float plainValue(potlab::PotLabProcessor& p, const char* id) { return p.apvts.getRawParameterValue(id)->load(); }

potlab::circuit::UserParams userOf(potlab::PotLabProcessor& p) {
    auto get = [&](const char* id) { return plainValue(p, id); };
    return potlab::makeUserParams(get);
}

std::array<float, potlab::gui::kGraphPoints> responseOf(potlab::PotLabProcessor& p) {
    auto get = [&](const char* id) { return plainValue(p, id); };
    return potlab::gui::computeResponseDb(potlab::makeUserParams(get), potlab::makeRecordingParams(get));
}
}  // namespace

TEST_CASE("pull-up parameters exist, start off and are automatable booleans") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    for (const char* id : { ids::volumeUp, ids::toneUp }) {
        auto* param = p.apvts.getParameter(id);
        REQUIRE(param != nullptr);
        CHECK(param->isBoolean());
        CHECK(param->isAutomatable());
        CHECK(plainValue(p, id) == Approx(0.0f));
    }
    CHECK(p.apvts.getParameter(ids::volumeUp)->getName(64) == "Volume Pull-Up");
    CHECK(p.apvts.getParameter(ids::toneUp)->getName(64) == "Master Tone Pull-Up");
}

TEST_CASE("a pulled-up pot is bypassed: the circuit sees it full up") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::volume, 3.0f);
    potlab::setPlainValue(p.apvts, ids::tone, 2.0f);

    auto u = userOf(p);
    CHECK(u.volume == Approx(3.0f));
    CHECK(u.tone1 == Approx(2.0f));
    CHECK(u.tone2 == Approx(2.0f));

    potlab::setPlainValue(p.apvts, ids::volumeUp, 1.0f);   // the two pots are independent
    u = userOf(p);
    CHECK(u.volume == Approx(10.0f));
    CHECK(u.tone1 == Approx(2.0f));

    potlab::setPlainValue(p.apvts, ids::toneUp, 1.0f);
    u = userOf(p);
    CHECK(u.volume == Approx(10.0f));
    CHECK(u.tone1 == Approx(10.0f));
    CHECK(u.tone2 == Approx(10.0f));

    potlab::setPlainValue(p.apvts, ids::volumeUp, 0.0f);
    u = userOf(p);
    CHECK(u.volume == Approx(3.0f));
    CHECK(u.tone1 == Approx(10.0f));
}

TEST_CASE("pulling both pots up is the same as turning both to 10, and the knobs keep their place") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::position, 4.0f);
    potlab::setPlainValue(p.apvts, ids::volume, 10.0f);
    potlab::setPlainValue(p.apvts, ids::tone, 10.0f);
    const auto full = responseOf(p);

    potlab::setPlainValue(p.apvts, ids::volume, 2.0f);
    potlab::setPlainValue(p.apvts, ids::tone, 1.0f);
    const auto turnedDown = responseOf(p);
    float worst = 0.0f;
    for (std::size_t i = 0; i < full.size(); ++i) worst = std::fmax(worst, std::fabs(full[i] - turnedDown[i]));
    REQUIRE(worst > 1.0f);   // the knobs do something when not pulled up

    potlab::setPlainValue(p.apvts, ids::volumeUp, 1.0f);
    potlab::setPlainValue(p.apvts, ids::toneUp, 1.0f);
    const auto pulled = responseOf(p);
    for (std::size_t i = 0; i < full.size(); ++i) CHECK(pulled[i] == Approx(full[i]).margin(1e-5));
    CHECK(plainValue(p, ids::volume) == Approx(2.0f));   // the knob positions are kept
    CHECK(plainValue(p, ids::tone) == Approx(1.0f));
}

TEST_CASE("pull-up is part of A/B and of the saved state") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::volumeUp, 1.0f);   // slot A: volume pulled up
    p.ab.switchTo(potlab::ABState::Slot::B);
    CHECK(plainValue(p, ids::volumeUp) == Approx(0.0f));   // slot B was untouched
    potlab::setPlainValue(p.apvts, ids::toneUp, 1.0f);
    p.ab.switchTo(potlab::ABState::Slot::A);
    CHECK(plainValue(p, ids::volumeUp) == Approx(1.0f));
    CHECK(plainValue(p, ids::toneUp) == Approx(0.0f));

    juce::MemoryBlock saved;
    p.getStateInformation(saved);
    potlab::PotLabProcessor q;
    q.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    CHECK(plainValue(q, ids::volumeUp) == Approx(1.0f));
    CHECK(plainValue(q, ids::toneUp) == Approx(0.0f));
    CHECK(q.ab.snapshotValue(potlab::ABState::Slot::B, ids::toneUp) == Approx(1.0f));
}
