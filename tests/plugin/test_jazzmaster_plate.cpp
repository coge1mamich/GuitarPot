#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "plugin/ABState.h"
#include "plugin/Parameters.h"
#include "plugin/PluginProcessor.h"
#include "plugin/gui/JazzmasterPlate.h"

using Catch::Approx;
namespace ids = potlab::ids;

namespace {
struct Fixture {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::gui::JazzmasterPlate plate { *p.apvts.getParameter(ids::circuit), *p.apvts.getParameter(ids::volume),
                                         *p.apvts.getParameter(ids::tone) };
    Fixture() { plate.setBounds(0, 0, potlab::gui::JazzmasterPlate::kWidth, potlab::gui::JazzmasterPlate::kHeight); }
    float plain(const char* id) { return p.apvts.getRawParameterValue(id)->load(); }
};
}  // namespace

TEST_CASE("clicking the slide switch toggles the circuit", "[plate]") {
    Fixture f;
    CHECK(f.plate.circuitStop() == 0);
    f.plate.press({ 27.0f, 20.0f }, false);
    f.plate.release();
    CHECK(f.plain(ids::circuit) == Approx(1.0f));
    CHECK(f.plate.circuitStop() == 1);
    f.plate.press({ 27.0f, 20.0f }, false);
    f.plate.release();
    CHECK(f.plain(ids::circuit) == Approx(0.0f));
    CHECK(f.plate.circuitStop() == 0);
}

TEST_CASE("a wheel drag moves its parameter, Cmd-click resets it", "[plate]") {
    Fixture f;
    f.plate.press({ 70.0f, 19.0f }, false);   // the volume wheel (the left roller)
    f.plate.dragTo(50.0f);                    // rolled 20 px to the left
    f.plate.release();
    CHECK(f.plain(ids::volume) == Approx(9.0f).margin(0.05));
    CHECK(f.plain(ids::tone) == Approx(10.0f));   // the tone wheel was not touched
    f.plate.press({ 70.0f, 19.0f }, true);
    f.plate.release();
    CHECK(f.plain(ids::volume) == Approx(10.0f));
}
