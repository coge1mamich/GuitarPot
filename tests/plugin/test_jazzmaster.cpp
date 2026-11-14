#include <functional>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "circuit/Parts.h"
#include "plugin/Parameters.h"
#include "plugin/ABState.h"
#include "plugin/PluginProcessor.h"
#include "plugin/SkinSettings.h"
#include "plugin/gui/PositionSelector.h"
#include "plugin/gui/ResponseData.h"

using Catch::Approx;
namespace ids = potlab::ids;

TEST_CASE("the Jazzmaster is the sixth guitar", "[jazzmaster]") {
    CHECK(potlab::circuit::kNumGuitars == 6);
    CHECK(std::string(potlab::circuit::kGuitars[5].name) == "Jazzmaster");
    CHECK(potlab::circuit::kGuitars[5].layout == potlab::circuit::Layout::twoPickupOneTone);
    CHECK(potlab::pickupPresetValue(5, 0, 0) == Approx(3.2));
    CHECK(potlab::pickupPresetValue(5, 2, 1) == Approx(6800));
}

TEST_CASE("pot choices keep their indices and gain 50k", "[jazzmaster]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    auto* choice = dynamic_cast<juce::AudioParameterChoice*>(p.apvts.getParameter(ids::volPotValue));
    REQUIRE(choice != nullptr);
    CHECK(choice->choices.size() == 4);
    CHECK(choice->choices[0] == "250k");
    CHECK(choice->choices[1] == "500k");
    CHECK(choice->choices[2] == "1M");
    CHECK(choice->choices[3] == "50k");
    CHECK(potlab::circuit::kPotValues[3] == Approx(50e3));
}

TEST_CASE("Jazzmaster factory wiring", "[jazzmaster]") {
    CHECK(potlab::skinFactoryValue(5, ids::volPotValue) == 2.0f);
    CHECK(potlab::skinFactoryValue(5, ids::tonePotValue) == 2.0f);
    CHECK(potlab::skinFactoryValue(5, ids::tone1CapValue) == 3.0f);
    CHECK(potlab::skinFactoryValue(5, ids::tbOn) == 0.0f);
}

namespace {
potlab::circuit::UserParams userOf(potlab::PotLabProcessor& p) {
    auto get = [&](const char* id) { return p.apvts.getRawParameterValue(id)->load(); };
    return potlab::makeUserParams(get);
}
}  // namespace

TEST_CASE("rhythm selects the neck pickup", "[jazzmaster]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::guitar, 5.0f);
    potlab::setPlainValue(p.apvts, ids::position, 1.0f);
    potlab::setPlainValue(p.apvts, ids::circuit, 0.0f);
    CHECK(userOf(p).position == 1);
    potlab::setPlainValue(p.apvts, ids::circuit, 1.0f);
    CHECK(userOf(p).position == 5);
}

TEST_CASE("circuit is ignored on other guitars", "[jazzmaster]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::guitar, 2.0f);
    potlab::setPlainValue(p.apvts, ids::position, 1.0f);
    potlab::setPlainValue(p.apvts, ids::circuit, 1.0f);
    CHECK(userOf(p).position == 1);
}

TEST_CASE("rhythm stays finite with every bypass", "[jazzmaster]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::guitar, 5.0f);
    potlab::setPlainValue(p.apvts, ids::circuit, 1.0f);
    for (int mask = 0; mask < 16; ++mask) {
        potlab::setPlainValue(p.apvts, ids::pickupMode, static_cast<float>(mask & 1));
        potlab::setPlainValue(p.apvts, ids::volumeUp, static_cast<float>((mask >> 1) & 1));
        potlab::setPlainValue(p.apvts, ids::toneUp, static_cast<float>((mask >> 2) & 1));
        potlab::setPlainValue(p.apvts, ids::cableBypass, static_cast<float>((mask >> 3) & 1));
        auto get = [&](const char* id) { return p.apvts.getRawParameterValue(id)->load(); };
        const auto r = potlab::gui::computeResponseDb(potlab::makeUserParams(get), potlab::makeSourceParams(get));
        for (float v : r) CHECK(std::isfinite(v));
    }
}

TEST_CASE("the gear page edits the active circuit's values", "[jazzmaster]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::guitar, 5.0f);
    potlab::setPlainValue(p.apvts, ids::circuit, 1.0f);
    p.skinSettings.sync();
    potlab::setPlainValue(p.apvts, ids::tone1CapValue, 5.0f);   // what a gear cell does
    p.skinSettings.sync();
    CHECK(p.skinSettings.stored(potlab::kRhythmSet, ids::tone1CapValue) == 5.0f);
    CHECK(p.skinSettings.stored(5, ids::tone1CapValue) == potlab::skinFactoryValue(5, ids::tone1CapValue));
}

TEST_CASE("the selector fades with the pickup mode as soon as it changes, not one change late") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    editor->setSize(900, 440);
    potlab::gui::PositionSelector* selector = nullptr;
    std::function<void(juce::Component*)> find = [&](juce::Component* c) {
        for (auto* child : c->getChildren()) {
            if (auto* s = dynamic_cast<potlab::gui::PositionSelector*>(child)) selector = s;
            find(child);
        }
    };
    find(editor.get());
    REQUIRE(selector != nullptr);
    CHECK(selector->getAlpha() == Approx(1.0f).margin(0.01));
    potlab::setPlainValue(p.apvts, potlab::ids::pickupMode, 1.0f);   // Pot only
    CHECK(selector->getAlpha() == Approx(0.25f).margin(0.01));
    potlab::setPlainValue(p.apvts, potlab::ids::pickupMode, 0.0f);   // Natural
    CHECK(selector->getAlpha() == Approx(1.0f).margin(0.01));
}
