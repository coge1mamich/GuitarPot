#include <atomic>
#include <thread>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "plugin/ParamHistory.h"
#include "plugin/PluginProcessor.h"
#include "plugin/gui/PotKnob.h"

using Catch::Approx;
namespace ids = potlab::ids;

namespace {
float live(potlab::PotLabProcessor& p, const char* id) { return p.apvts.getRawParameterValue(id)->load(); }

// What a knob does: grab, move (possibly several times), let go.
void drag(potlab::PotLabProcessor& p, const char* id, std::initializer_list<float> plainSteps) {
    auto* prm = p.apvts.getParameter(id);
    prm->beginChangeGesture();
    for (float v : plainSteps) prm->setValueNotifyingHost(prm->convertTo0to1(v));
    prm->endChangeGesture();
}
}  // namespace

TEST_CASE("a knob gesture is one undo step and redo brings it back", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    REQUIRE_FALSE(p.history.canUndo());
    drag(p, ids::volume, { 9.0f, 6.0f, 3.0f });
    CHECK(p.history.size() == 1);
    CHECK(live(p, ids::volume) == Approx(3.0f));
    REQUIRE(p.history.canUndo());
    p.history.undo();
    CHECK(live(p, ids::volume) == Approx(10.0f));   // the factory default before the drag
    CHECK(p.history.canRedo());
    p.history.redo();
    CHECK(live(p, ids::volume) == Approx(3.0f));
    CHECK_FALSE(p.history.canRedo());
}

TEST_CASE("host automation and code-driven writes are not recorded", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    auto* vol = p.apvts.getParameter(ids::volume);
    vol->setValueNotifyingHost(vol->convertTo0to1(4.0f));   // automation: no gesture
    {
        potlab::HistorySuppress quiet;
        potlab::setPlainValue(p.apvts, ids::tone, 2.0f);   // a gesture, but from code
    }
    drag(p, ids::tone, { 2.0f });   // a gesture that changes nothing
    CHECK(p.history.size() == 0);
}

TEST_CASE("a new edit after an undo drops the redo tail", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    drag(p, ids::volume, { 8.0f });
    drag(p, ids::tone, { 5.0f });
    p.history.undo();
    CHECK(p.history.canRedo());
    drag(p, ids::volume, { 2.0f });
    CHECK_FALSE(p.history.canRedo());
    CHECK(p.history.size() == 2);
}

TEST_CASE("the history keeps the newest 200 steps", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    for (int i = 0; i < 250; ++i) drag(p, ids::volume, { i % 2 == 0 ? 3.0f : 7.0f });
    CHECK(p.history.size() == potlab::ParamHistory::kMaxEntries);
    int undone = 0;
    while (p.history.canUndo()) { p.history.undo(); ++undone; }
    CHECK(undone == potlab::ParamHistory::kMaxEntries);
}

TEST_CASE("the log names the parameter and both values", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    drag(p, ids::volume, { 3.0f });
    const auto& e = p.history.at(0);
    CHECK(e.what.containsIgnoreCase("volume"));
    CHECK(e.from.isNotEmpty());
    CHECK(e.to.isNotEmpty());
    CHECK(e.from != e.to);
}

TEST_CASE("going to a log row undoes or redoes up to it", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    drag(p, ids::volume, { 8.0f });
    drag(p, ids::volume, { 6.0f });
    drag(p, ids::volume, { 4.0f });
    p.history.goTo(1);   // after the first step
    CHECK(live(p, ids::volume) == Approx(8.0f));
    CHECK(p.history.cursor() == 1);
    p.history.goTo(3);
    CHECK(live(p, ids::volume) == Approx(4.0f));
    p.history.goTo(0);
    CHECK(live(p, ids::volume) == Approx(10.0f));
}

TEST_CASE("an A/B switch is a step that switches back", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    p.ab.switchTo(potlab::ABState::Slot::B);
    p.history.recordAB(potlab::ABState::Slot::A, potlab::ABState::Slot::B);
    CHECK(p.history.size() == 1);
    p.history.undo();
    CHECK(p.ab.active() == potlab::ABState::Slot::A);
    p.history.redo();
    CHECK(p.ab.active() == potlab::ABState::Slot::B);
}

TEST_CASE("resetting a guitar's settings can be undone", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    p.skinSettings.sync();
    drag(p, ids::puFrontR, { 9000.0f });
    p.skinSettings.sync();
    const float edited = live(p, ids::puFrontR);

    const auto before = p.skinSettings.snapshotSets();
    p.skinSettings.resetSkin(p.skinSettings.activeSkin());
    p.history.recordSkinReset(before, p.skinSettings.snapshotSets(), "Reset this guitar");
    CHECK(live(p, ids::puFrontR) != Approx(edited));

    p.history.undo();
    p.skinSettings.sync();
    CHECK(live(p, ids::puFrontR) == Approx(edited));
    CHECK(p.skinSettings.stored(p.skinSettings.activeSkin(), ids::puFrontR) == Approx(edited));
    p.history.redo();
    CHECK(live(p, ids::puFrontR) != Approx(edited));
}

TEST_CASE("a skin switch undoes through the skin settings", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    p.skinSettings.sync();
    drag(p, ids::puFrontR, { 9000.0f });
    p.skinSettings.sync();
    drag(p, ids::guitar, { 2.0f });
    p.skinSettings.sync();   // the new guitar's own pickups are loaded; these writes are not history
    CHECK(p.history.size() == 2);
    p.history.undo();
    p.skinSettings.sync();
    CHECK(live(p, ids::guitar) == Approx(0.0f));
    CHECK(live(p, ids::puFrontR) == Approx(9000.0f));   // the first guitar kept its edit
    p.history.undo();
    p.skinSettings.sync();
    CHECK(live(p, ids::puFrontR) != Approx(9000.0f));
}

TEST_CASE("a preset change or a restored state is a wall for undo", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    drag(p, ids::volume, { 3.0f });
    p.setCurrentProgram(1);
    CHECK_FALSE(p.history.canUndo());
    CHECK(p.history.size() >= 1);   // the wall is a line in the log
    drag(p, ids::tone, { 4.0f });
    CHECK(p.history.canUndo());
    p.history.undo();
    CHECK_FALSE(p.history.canUndo());   // not past the wall
}

TEST_CASE("PotKnob drag and Cmd-click emit gestures and record history", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::gui::PotKnob knob("Volume");
    knob.setBounds(0, 0, 60, 60);
    juce::AudioProcessorValueTreeState::SliderAttachment attachment(p.apvts, ids::volume, knob);
    knob.setParameter(p.apvts.getParameter(ids::volume));

    auto src = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    auto makeEvent = [&](juce::Point<float> pos, juce::ModifierKeys mods, juce::Point<float> downPos) {
        return juce::MouseEvent(src, pos, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &knob, &knob, now, downPos, now, 1, false);
    };

    // Drag downwards: reduces volume and records one history step.
    knob.mouseDown(makeEvent({ 30.0f, 30.0f }, juce::ModifierKeys::leftButtonModifier, { 30.0f, 30.0f }));
    knob.mouseDrag(makeEvent({ 30.0f, 140.0f }, juce::ModifierKeys::leftButtonModifier, { 30.0f, 30.0f }));
    knob.mouseUp(makeEvent({ 30.0f, 140.0f }, juce::ModifierKeys::leftButtonModifier, { 30.0f, 30.0f }));
    REQUIRE(p.history.size() == 1);
    CHECK(live(p, ids::volume) < 8.0f);

    // Cmd-click: resets to default (10.0) and records a second history step.
    knob.mouseDown(makeEvent({ 30.0f, 30.0f },
                             juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier,
                             { 30.0f, 30.0f }));
    REQUIRE(p.history.size() == 2);
    CHECK(live(p, ids::volume) == Approx(10.0f));

    p.history.undo();
    CHECK(live(p, ids::volume) < 8.0f);
    p.history.undo();
    CHECK(live(p, ids::volume) == Approx(10.0f));
}

TEST_CASE("getStateInformation is read-only and concurrent state/history access is safe", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::guitar, 1.0f);
    p.skinSettings.sync();
    potlab::setPlainValue(p.apvts, ids::puFrontR, 9000.0f);
    p.skinSettings.sync();
    potlab::setPlainValue(p.apvts, ids::guitar, 0.0f);
    p.skinSettings.sync();
    const float liveBefore = live(p, ids::puFrontR);
    potlab::setPlainValue(p.apvts, ids::guitar, 1.0f);   // pending switch: no sync() yet

    juce::MemoryBlock saved;
    p.getStateInformation(saved);
    CHECK(live(p, ids::puFrontR) == Approx(liveBefore));   // getStateInformation must not mutate live params

    potlab::PotLabProcessor restored;
    restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    CHECK(restored.skinSettings.activeSkin() == 1);
    CHECK(live(restored, ids::puFrontR) == Approx(9000.0f));

    // Concurrent off-thread state/wall mutations alongside UI-style reads.
    std::atomic<bool> done { false };
    std::thread worker([&] {
        for (int i = 0; i < 40; ++i) {
            juce::MemoryBlock block;
            p.getStateInformation(block);
            p.setStateInformation(block.getData(), static_cast<int>(block.getSize()));
        }
        done.store(true, std::memory_order_release);
    });
    while (!done.load(std::memory_order_acquire)) {
        const int n = p.history.size();
        potlab::ParamHistory::RowSnapshot snap;
        if (n > 0) (void) p.history.copyRow(n - 1, snap);
        (void) p.history.canUndo();
        (void) p.ab.active();
        (void) p.ab.snapshotValue(potlab::ABState::Slot::A, ids::volume);
        (void) p.skinSettings.activeSkin();
    }
    worker.join();
    CHECK(p.history.size() >= 1);
}

TEST_CASE("goTo across a guitar switch syncs SkinSettings without corrupting either guitar", "[history]") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    p.skinSettings.sync();
    const float lpFactoryVolPot = potlab::skinFactoryValue(0, ids::volPotValue);
    const float stratFactoryVolPot = potlab::skinFactoryValue(1, ids::volPotValue);

    // Step 1: edit LP Special's volPotValue; Step 2: switch to Strat.
    drag(p, ids::volPotValue, { 2.0f });
    p.skinSettings.sync();
    drag(p, ids::guitar, { 1.0f });
    p.skinSettings.sync();
    REQUIRE(p.history.size() == 2);

    // Jump straight back to cursor 0 (before Step 1) in one synchronous goTo().
    p.history.goTo(0);
    p.skinSettings.sync();
    CHECK(live(p, ids::guitar) == Approx(0.0f));
    CHECK(live(p, ids::volPotValue) == Approx(lpFactoryVolPot));
    CHECK(p.skinSettings.stored(0, ids::volPotValue) == Approx(lpFactoryVolPot));
    CHECK(p.skinSettings.stored(1, ids::volPotValue) == Approx(stratFactoryVolPot));
}
