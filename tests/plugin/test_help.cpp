#include <functional>
#include <string>
#include <vector>
#include <catch2/catch_test_macros.hpp>

#include "plugin/PluginEditor.h"
#include "plugin/PluginProcessor.h"
#include "plugin/gui/Help.h"
#include "plugin/gui/PotLabLookAndFeel.h"

using namespace potlab;

TEST_CASE("help is found on the component or its nearest parent", "[help]") {
    juce::ScopedJuceInitialiser_GUI juce;
    juce::Component parent, child, bare;
    parent.addAndMakeVisible(child);
    gui::help::set(parent, "main.gear");
    REQUIRE(gui::help::find(&child) == gui::help::text("main.gear"));
    gui::help::set(child, "main.cable");
    REQUIRE(gui::help::find(&child) == gui::help::text("main.cable"));
    REQUIRE(gui::help::text("main.gear") != gui::help::text("main.cable"));
    REQUIRE(gui::help::find(&bare).isEmpty());
    REQUIRE(gui::help::find(nullptr).isEmpty());
    gui::help::set(bare, "no.such.key");   // an unknown key shows nothing rather than the key
    REQUIRE(gui::help::find(&bare).isEmpty());
}

TEST_CASE("the help table is complete and falls back to Japanese", "[help]") {
    const auto keys = gui::help::allKeys();
    REQUIRE(keys.size() > 40);
    for (const auto& key : keys) {
        INFO(key);
        CHECK(gui::help::text(key).isNotEmpty());   // every row has its Japanese text
    }
    const auto ja = gui::help::text("main.volume");
    CHECK(ja.containsAnyOf(juce::String::fromUTF8("ボリューム")));   // the cell survived the CSV round trip with its commas / brackets
    gui::help::setLanguage("en");   // no English column filled in yet: falls back to Japanese
    const auto en = gui::help::text("main.volume");
    gui::help::setLanguage("fr");   // unknown code: Japanese
    const auto fr = gui::help::text("main.volume");
    gui::help::setLanguage("ja");
    CHECK(en == ja);
    CHECK(fr == ja);
    CHECK(gui::help::text("no.such.key").isEmpty());
}

TEST_CASE("every part value on the gear screen has a help text", "[help]") {
    for (const char* id : { "puFrontL", "puMiddleL", "puRearL", "puFrontR", "puMiddleR", "puRearR", "puFrontCp", "puMiddleCp", "puRearCp",
                            "inputZ", "tone1CapDev", "circuitColor", "circuit", "volPotValue", "volPotTaper", "tonePotValue", "tonePotTaper",
                            "tone1CapValue", "tone1CapType", "tbOn", "tbType", "tbCap", "tbRes" }) {
        INFO(id);
        REQUIRE(gui::help::forParam(id) != nullptr);
        CHECK(gui::help::text(gui::help::forParam(id)).isNotEmpty());
    }
    CHECK(gui::help::forParam("nonsense") == nullptr);
}

TEST_CASE("every control on the main screen has a help text", "[help]") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    editor->setSize(gui::kBaseWidth, gui::kBaseHeight);
    editor->setVisible(true);

    struct Spot { const char* what; int x, y; };
    for (const Spot& s : { Spot { "guitar name", 175, 30 }, Spot { "selector", 175, 88 }, Spot { "volume knob", 715, 115 },
                           Spot { "tone knob", 715, 245 }, Spot { "gear", 795, 30 }, Spot { "Recorded with", 327, 30 },
                           Spot { "Volume row", 327, 55 }, Spot { "Tone row", 327, 80 }, Spot { "Cable row", 327, 105 },
                           Spot { "graph", 300, 300 }, Spot { "A", 131, 207 }, Spot { "A to B", 187, 207 }, Spot { "range", 247, 207 },
                           Spot { "undo", 550, 207 }, Spot { "redo", 583, 207 }, Spot { "IN strip", 35, 220 }, Spot { "OUT strip", 865, 220 },
                           Spot { "cable", 715, 390 } }) {
        INFO(s.what);
        CHECK(gui::help::find(editor->getComponentAt(juce::Point<int>(s.x, s.y))).isNotEmpty());
    }
}

TEST_CASE("every control on the gear screen has a help text", "[help]") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    editor->setSize(gui::kBaseWidth, gui::kBaseHeight);
    editor->setVisible(true);
    static_cast<PotLabEditor&>(*editor).setGearVisible(true);

    std::vector<std::string> missing;
    int controls = 0;
    std::function<void(juce::Component&)> visit = [&](juce::Component& c) {
        for (auto* child : c.getChildren()) {
            if (!child->isVisible()) continue;
            const bool control = dynamic_cast<juce::Button*>(child) != nullptr || dynamic_cast<juce::ComboBox*>(child) != nullptr
                                 || dynamic_cast<juce::ListBox*>(child) != nullptr;
            if (control) {
                ++controls;
                if (gui::help::find(child).isEmpty()) missing.push_back(child->getName().toStdString() + " / " + std::string(typeid(*child).name()) + " / " + child->getProperties().getWithDefault("x", "").toString().toStdString());
            }
            visit(*child);
        }
    };
    // Visit every tab: the tab buttons are the text buttons carrying the tab property.
    std::vector<juce::TextButton*> tabs;
    std::function<void(juce::Component&)> findTabs = [&](juce::Component& c) {
        for (auto* child : c.getChildren()) {
            if (auto* b = dynamic_cast<juce::TextButton*>(child); b != nullptr && b->getProperties().contains(gui::PotLabLookAndFeel::kTabProperty)) tabs.push_back(b);
            findTabs(*child);
        }
    };
    findTabs(*editor);
    REQUIRE(tabs.size() == 5);
    for (auto* tab : tabs) {
        tab->onClick();
        visit(*editor);
    }
    CHECK(controls > 20);
    CAPTURE(missing.size());
    for (const auto& m : missing) INFO(m);
    CHECK(missing.empty());
}
