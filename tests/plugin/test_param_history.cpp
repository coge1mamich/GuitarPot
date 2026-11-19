#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "plugin/ParamHistory.h"
#include "plugin/PluginProcessor.h"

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
