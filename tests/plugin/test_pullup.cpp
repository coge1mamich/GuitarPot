#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "plugin/ABState.h"
#include "plugin/Parameters.h"
#include "plugin/PluginProcessor.h"
#include "plugin/gui/PositionSelector.h"
#include "plugin/gui/PotKnob.h"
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
    return potlab::gui::computeResponseDb(potlab::makeUserParams(get), potlab::makeSourceParams(get));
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

TEST_CASE("a pulled-up pot is taken out of the circuit; the knob value is kept") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::volume, 3.0f);
    potlab::setPlainValue(p.apvts, ids::tone, 2.0f);

    auto u = userOf(p);
    CHECK_FALSE(u.volBypass);
    CHECK_FALSE(u.toneBypass);

    potlab::setPlainValue(p.apvts, ids::volumeUp, 1.0f);   // the two pots are independent
    u = userOf(p);
    CHECK(u.volBypass);
    CHECK_FALSE(u.toneBypass);
    CHECK(u.volume == Approx(3.0f));

    potlab::setPlainValue(p.apvts, ids::toneUp, 1.0f);
    u = userOf(p);
    CHECK(u.volBypass);
    CHECK(u.toneBypass);
    CHECK(u.tone1 == Approx(2.0f));

    potlab::setPlainValue(p.apvts, ids::volumeUp, 0.0f);
    u = userOf(p);
    CHECK_FALSE(u.volBypass);
    CHECK(u.toneBypass);
}

TEST_CASE("bypassing is not the same as turning the knob to 10: the pot no longer loads the pickup") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::position, 4.0f);
    potlab::setPlainValue(p.apvts, ids::volume, 10.0f);
    potlab::setPlainValue(p.apvts, ids::tone, 10.0f);
    const auto full = responseOf(p);

    potlab::setPlainValue(p.apvts, ids::volume, 2.0f);
    potlab::setPlainValue(p.apvts, ids::tone, 1.0f);
    const auto turnedDown = responseOf(p);

    potlab::setPlainValue(p.apvts, ids::volumeUp, 1.0f);
    potlab::setPlainValue(p.apvts, ids::toneUp, 1.0f);
    const auto bypassed = responseOf(p);
    CHECK(plainValue(p, ids::volume) == Approx(2.0f));   // the knob positions are kept
    CHECK(plainValue(p, ids::tone) == Approx(1.0f));

    float vsDown = 0.0f, vsFull = 0.0f, peakFull = -100.0f, peakBypassed = -100.0f;
    for (std::size_t i = 0; i < full.size(); ++i) {
        vsDown = std::fmax(vsDown, std::fabs(bypassed[i] - turnedDown[i]));
        vsFull = std::fmax(vsFull, std::fabs(bypassed[i] - full[i]));
        peakFull = std::fmax(peakFull, full[i]);
        peakBypassed = std::fmax(peakBypassed, bypassed[i]);
    }
    CHECK(vsDown > 1.0f);          // not the knob's current position
    CHECK(vsFull > 0.05f);         // and not the knob at 10 either: the 250k pot and the tone cap are gone
    CHECK(peakBypassed > peakFull);   // unloaded, the resonance stands higher
}

TEST_CASE("bypassing both pots changes a full-up sound only moderately, at every position") {
    juce::ScopedJuceInitialiser_GUI juce;
    for (int position = 1; position <= 5; ++position) {
        potlab::PotLabProcessor p;
        potlab::setPlainValue(p.apvts, ids::position, static_cast<float>(position));
        const auto full = responseOf(p);
        potlab::setPlainValue(p.apvts, ids::volumeUp, 1.0f);
        potlab::setPlainValue(p.apvts, ids::toneUp, 1.0f);
        const auto bypassed = responseOf(p);
        float worst = 0.0f;
        for (std::size_t i = 0; i < full.size(); ++i) worst = std::fmax(worst, std::fabs(bypassed[i] - full[i]));
        INFO("position " << position << " worst difference " << worst << " dB");
        CHECK(worst < 6.0f);
    }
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

TEST_CASE("pot only mode leaves the pots' own attenuation without a pickup resonance") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    CHECK(plainValue(p, ids::pickupMode) == Approx(0.0f));   // natural by default
    potlab::setPlainValue(p.apvts, ids::position, 3.0f);
    potlab::setPlainValue(p.apvts, ids::volumeUp, 1.0f);
    potlab::setPlainValue(p.apvts, ids::toneUp, 1.0f);
    auto peakOf = [&] { float m = -100.0f; for (float db : responseOf(p)) m = std::fmax(m, db); return m; };
    const float natural = peakOf();
    potlab::setPlainValue(p.apvts, ids::pickupMode, 1.0f);
    CHECK(peakOf() < natural);
    CHECK(peakOf() < 1.5f);   // essentially flat
}

TEST_CASE("a pull-up snaps what a host sends it, so a saved state still restores it") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    juce::MemoryBlock saved;
    p.getStateInformation(saved);   // both pull-ups off

    // A validator fuzzes the parameters with arbitrary normalised values.
    for (const char* id : { ids::volumeUp, ids::toneUp }) p.apvts.getParameter(id)->setValueNotifyingHost(0.37f);
    CHECK(plainValue(p, ids::volumeUp) == Approx(0.0f));   // 0.37 snaps to off
    for (const char* id : { ids::volumeUp, ids::toneUp }) p.apvts.getParameter(id)->setValueNotifyingHost(0.8f);
    CHECK(p.apvts.getParameter(ids::toneUp)->getValue() == Approx(1.0f));
    CHECK(userOf(p).toneBypass);

    p.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    for (const char* id : { ids::volumeUp, ids::toneUp }) CHECK(p.apvts.getParameter(id)->getValue() == Approx(0.0f));
    CHECK_FALSE(userOf(p).volBypass);
}

TEST_CASE("a pulled-up knob cannot be moved with the wheel or the mouse") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::gui::PotKnob knob("Volume");
    knob.setRange(0.0, 10.0, 0.01);
    knob.setSize(100, 100);
    knob.setValue(5.0, juce::dontSendNotification);

    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const juce::MouseEvent down(source, { 50.0f, 50.0f }, juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &knob,
                                &knob, juce::Time::getCurrentTime(), { 50.0f, 50.0f }, juce::Time::getCurrentTime(), 1, false);
    const juce::MouseEvent drag(source, { 50.0f, 10.0f }, juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &knob,
                                &knob, juce::Time::getCurrentTime(), { 50.0f, 50.0f }, juce::Time::getCurrentTime(), 1, true);

    knob.getProperties().set(potlab::gui::PotKnob::kPulledUpProperty, true);
    CHECK(knob.isPulledUp());
    knob.mouseDown(down);
    knob.mouseDrag(drag);
    knob.mouseUp(drag);
    knob.mouseWheelMove(down, juce::MouseWheelDetails { 0.0f, 1.0f, false, false, false });
    CHECK(knob.getValue() == Approx(5.0));

    knob.getProperties().set(potlab::gui::PotKnob::kPulledUpProperty, false);
    knob.mouseDown(down);
    knob.mouseDrag(drag);
    knob.mouseUp(drag);
    CHECK(knob.getValue() > 5.0);   // the same drag moves it once it is let down
}

TEST_CASE("a locked pickup selector ignores clicks but a double-click still reaches the editor") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::gui::PositionSelector selector(*p.apvts.getParameter(ids::position));
    selector.setSize(potlab::gui::PositionSelector::kWidth, potlab::gui::PositionSelector::kHeight);
    potlab::setPlainValue(p.apvts, ids::position, 1.0f);

    const auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto eventAt = [&](float x, bool dragged) {
        return juce::MouseEvent(source, { x, 40.0f }, juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &selector,
                                &selector, juce::Time::getCurrentTime(), { x, 40.0f }, juce::Time::getCurrentTime(), 1, dragged);
    };
    int doubleClicks = 0;
    selector.onDoubleClick = [&] { ++doubleClicks; };

    selector.setLocked(true);
    selector.mouseDown(eventAt(2.0f, false));   // the far-left stop is position 5
    selector.mouseUp(eventAt(2.0f, false));
    CHECK(plainValue(p, ids::position) == Approx(1.0f));
    selector.mouseDoubleClick(eventAt(2.0f, false));
    CHECK(doubleClicks == 1);

    selector.setLocked(false);
    selector.mouseDown(eventAt(2.0f, false));
    selector.mouseUp(eventAt(2.0f, false));
    CHECK(plainValue(p, ids::position) == Approx(5.0f));
}

TEST_CASE("everything bypassed is flat, wherever the knobs and the pickup selector are") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::pickupMode, 1.0f);
    potlab::setPlainValue(p.apvts, ids::volumeUp, 1.0f);
    potlab::setPlainValue(p.apvts, ids::toneUp, 1.0f);
    potlab::setPlainValue(p.apvts, ids::cableBypass, 1.0f);   // the cable has its own bypass
    potlab::setPlainValue(p.apvts, ids::inputZ, 10e6f);       // and the interface input is set high
    potlab::setPlainValue(p.apvts, ids::volume, 3.0f);   // where the knobs are does not matter once they are pulled up
    potlab::setPlainValue(p.apvts, ids::tone, 2.0f);
    for (int guitar = 0; guitar < potlab::circuit::kNumGuitars; ++guitar) {
        potlab::setPlainValue(p.apvts, ids::guitar, static_cast<float>(guitar));
        potlab::resetPickupParams(p.apvts, guitar);
        for (int position = 1; position <= 5; ++position) {
            potlab::setPlainValue(p.apvts, ids::position, static_cast<float>(position));
            for (const float db : responseOf(p)) CHECK(std::abs(db) < 0.02f);
        }
    }
    // With the natural pickup the pots really leave the circuit, so the response is not exactly flat.
    potlab::setPlainValue(p.apvts, ids::pickupMode, 0.0f);
    float peak = 0.0f;
    for (const float db : responseOf(p)) peak = std::max(peak, std::abs(db));
    CHECK(peak > 0.05f);
}

TEST_CASE("pot only keeps the tone control working, and the same for every pickup") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::pickupMode, 1.0f);
    potlab::setPlainValue(p.apvts, ids::tone, 0.0f);
    std::array<float, potlab::gui::kGraphPoints> first {};
    for (int position = 1; position <= 5; ++position) {
        potlab::setPlainValue(p.apvts, ids::position, static_cast<float>(position));
        const auto r = responseOf(p);
        CHECK(r.back() < -10.0f);   // tone all the way down cuts the highs
        if (position == 1) first = r;
        else for (std::size_t i = 0; i < r.size(); ++i) CHECK(r[i] == Approx(first[i]).margin(1e-3));
    }
}
