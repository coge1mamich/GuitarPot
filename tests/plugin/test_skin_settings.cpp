#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "plugin/ABState.h"
#include "plugin/Parameters.h"
#include "plugin/PluginProcessor.h"
#include "plugin/SkinSettings.h"

using Catch::Approx;
namespace ids = potlab::ids;

namespace {
float live(potlab::PotLabProcessor& p, const char* id) { return p.apvts.getRawParameterValue(id)->load(); }
void select(potlab::PotLabProcessor& p, int skin) {
    potlab::setPlainValue(p.apvts, ids::guitar, static_cast<float>(skin));
    p.skinSettings.sync();
}
}  // namespace

TEST_CASE("an edit survives switching away and back") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::puFrontR, 9000.0f);
    potlab::setPlainValue(p.apvts, ids::volPotValue, 1.0f);
    p.skinSettings.sync();
    select(p, 1);
    CHECK(live(p, ids::puFrontR) == Approx(potlab::pickupPresetValue(1, 0, 1)));
    CHECK(live(p, ids::volPotValue) == 0.0f);
    select(p, 0);
    CHECK(live(p, ids::puFrontR) == Approx(9000.0f));
    CHECK(live(p, ids::volPotValue) == 1.0f);
}

TEST_CASE("an edit to one skin does not change another") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    select(p, 2);
    potlab::setPlainValue(p.apvts, ids::tbRes, 200000.0f);
    p.skinSettings.sync();
    CHECK(p.skinSettings.stored(2, ids::tbRes) == Approx(200000.0f));
    CHECK(p.skinSettings.stored(0, ids::tbRes) == Approx(potlab::skinFactoryValue(0, ids::tbRes)));
    CHECK(p.skinSettings.stored(4, ids::tbRes) == Approx(potlab::skinFactoryValue(4, ids::tbRes)));
}

TEST_CASE("stepping through skins quickly keeps every node") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::puRearL, 9.5f);
    p.skinSettings.sync();
    for (int skin : { 1, 2, 3, 4, 0 }) select(p, skin);
    CHECK(p.skinSettings.stored(0, ids::puRearL) == Approx(9.5f));
    for (int k = 1; k < 5; ++k)
        CHECK(p.skinSettings.stored(k, ids::puRearL) == Approx(potlab::skinFactoryValue(k, ids::puRearL)));
}

TEST_CASE("a wiring value set just before a skin change stays with the old skin") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::volPotValue, 2.0f);
    potlab::setPlainValue(p.apvts, ids::guitar, 3.0f);   // no sync() in between
    p.skinSettings.sync();
    CHECK(p.skinSettings.stored(0, ids::volPotValue) == 2.0f);
    CHECK(live(p, ids::volPotValue) == potlab::skinFactoryValue(3, ids::volPotValue));
}

TEST_CASE("global parameters are never swapped by a skin change") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::cableLen, 7.0f);
    potlab::setPlainValue(p.apvts, ids::inputZ, 2e6f);
    potlab::setPlainValue(p.apvts, ids::tone1CapDev, 0.5f);
    select(p, 3);
    CHECK(live(p, ids::cableLen) == Approx(7.0f));
    CHECK(live(p, ids::inputZ) == Approx(2e6f));
    CHECK(live(p, ids::tone1CapDev) == Approx(0.5f));
}

TEST_CASE("reset this guitar leaves other skins and globals alone") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::puFrontL, 5.0f);
    p.skinSettings.sync();
    select(p, 1);
    potlab::setPlainValue(p.apvts, ids::puFrontL, 3.0f);
    potlab::setPlainValue(p.apvts, ids::cableLen, 7.0f);
    p.skinSettings.sync();
    p.skinSettings.resetSkin(0);
    CHECK(p.skinSettings.stored(0, ids::puFrontL) == Approx(potlab::skinFactoryValue(0, ids::puFrontL)));
    CHECK(p.skinSettings.stored(1, ids::puFrontL) == Approx(3.0f));
    CHECK(live(p, ids::puFrontL) == Approx(3.0f));   // skin 1 is the active one
    CHECK(live(p, ids::cableLen) == Approx(7.0f));
}

TEST_CASE("reset all guitars restores every skin and leaves globals alone") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::puFrontL, 5.0f);
    p.skinSettings.sync();
    select(p, 1);
    potlab::setPlainValue(p.apvts, ids::puFrontL, 3.0f);
    potlab::setPlainValue(p.apvts, ids::cableLen, 7.0f);
    p.skinSettings.sync();
    p.skinSettings.resetAll();
    for (int k = 0; k < 5; ++k) CHECK_FALSE(p.skinSettings.anyEdited(k));
    CHECK(live(p, ids::puFrontL) == Approx(potlab::skinFactoryValue(1, ids::puFrontL)));
    CHECK(live(p, ids::cableLen) == Approx(7.0f));
}

TEST_CASE("an A/B switch writes the slot's wiring into the active skin") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::volPotValue, 1.0f);
    p.ab.switchTo(potlab::ABState::Slot::B);
    potlab::setPlainValue(p.apvts, ids::volPotValue, 0.0f);
    p.ab.switchTo(potlab::ABState::Slot::A);
    p.skinSettings.sync();
    CHECK(p.skinSettings.stored(p.skinSettings.activeSkin(), ids::volPotValue) == 1.0f);
}

TEST_CASE("isEdited tracks the factory value") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    p.skinSettings.sync();
    CHECK_FALSE(p.skinSettings.isEdited(0, ids::puMiddleCp));
    potlab::setPlainValue(p.apvts, ids::puMiddleCp, 200e-12f);
    p.skinSettings.sync();
    CHECK(p.skinSettings.isEdited(0, ids::puMiddleCp));
    CHECK(p.skinSettings.anyEdited(0));
    potlab::setPlainValue(p.apvts, ids::puMiddleCp, potlab::skinFactoryValue(0, ids::puMiddleCp));
    p.skinSettings.sync();
    CHECK_FALSE(p.skinSettings.isEdited(0, ids::puMiddleCp));
}

namespace {
juce::MemoryBlock saveOf(potlab::PotLabProcessor& p) {
    juce::MemoryBlock m;
    p.getStateInformation(m);
    return m;
}
void load(potlab::PotLabProcessor& p, const juce::MemoryBlock& m) { p.setStateInformation(m.getData(), static_cast<int>(m.getSize())); }
// The saved state as XML, for editing in a test.
std::unique_ptr<juce::XmlElement> xmlOf(const juce::MemoryBlock& m) {
    return juce::AudioProcessor::getXmlFromBinary(m.getData(), static_cast<int>(m.getSize()));
}
juce::MemoryBlock binaryOf(const juce::XmlElement& xml) {
    juce::MemoryBlock m;
    juce::AudioProcessor::copyXmlToBinary(xml, m);
    return m;
}
}  // namespace

TEST_CASE("state round trip keeps every skin's values") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::puFrontL, 5.0f);
    p.skinSettings.sync();
    select(p, 3);
    potlab::setPlainValue(p.apvts, ids::tbCap, 2e-9f);
    p.skinSettings.sync();
    const auto saved = saveOf(p);

    potlab::PotLabProcessor q;
    load(q, saved);
    CHECK(q.skinSettings.stored(0, ids::puFrontL) == Approx(5.0f));
    CHECK(q.skinSettings.stored(3, ids::tbCap) == Approx(2e-9f));
    CHECK_FALSE(q.skinSettings.isEdited(3, ids::puFrontL));
    CHECK_FALSE(q.skinSettings.isEdited(1, ids::tbCap));
    CHECK(q.skinSettings.activeSkin() == 3);
    CHECK(live(q, ids::tbCap) == Approx(2e-9f));
}

TEST_CASE("an old session without skinSettings loads") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    select(p, 2);
    potlab::setPlainValue(p.apvts, ids::puRearR, 9500.0f);
    p.skinSettings.sync();
    auto xml = xmlOf(saveOf(p));
    REQUIRE(xml != nullptr);
    if (auto* child = xml->getChildByName("skinSettings")) xml->removeChildElement(child, true);

    potlab::PotLabProcessor q;
    load(q, binaryOf(*xml));
    CHECK(q.skinSettings.activeSkin() == 2);
    CHECK(q.skinSettings.stored(2, ids::puRearR) == Approx(9500.0f));
    for (int k : { 0, 1, 3, 4 }) CHECK_FALSE(q.skinSettings.anyEdited(k));
}

TEST_CASE("garbage in the saved state is clamped or ignored") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    auto xml = xmlOf(saveOf(p));
    REQUIRE(xml != nullptr);
    if (auto* child = xml->getChildByName("skinSettings")) xml->removeChildElement(child, true);
    auto* settings = xml->createNewChildElement("skinSettings");
    auto* tooBig = settings->createNewChildElement("skin");
    tooBig->setAttribute("id", 1);
    tooBig->setAttribute(ids::puFrontL, 99.0);          // above the range: clamped to its maximum (10)
    tooBig->setAttribute(ids::tbCap, "not a number");   // unreadable: the factory value
    settings->createNewChildElement("skin")->setAttribute("id", 9);   // no such skin: ignored
    settings->createNewChildElement("skin");                         // no id: ignored

    potlab::PotLabProcessor q;
    load(q, binaryOf(*xml));
    CHECK(q.skinSettings.stored(1, ids::puFrontL) == Approx(10.0f));
    CHECK(q.skinSettings.stored(1, ids::tbCap) == Approx(potlab::skinFactoryValue(1, ids::tbCap)));

    // An out-of-range guitar value is clamped to a real skin.
    for (auto* e : xml->getChildIterator())
        if (e->getStringAttribute("id") == ids::guitar) e->setAttribute("value", 17.0);
    potlab::PotLabProcessor r;
    load(r, binaryOf(*xml));
    CHECK(r.skinSettings.activeSkin() == potlab::circuit::kNumGuitars - 1);   // the last skin
}

TEST_CASE("saving while a guitar change is still pending keeps the new skin's edits") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    select(p, 1);
    potlab::setPlainValue(p.apvts, ids::puFrontR, 9000.0f);
    p.skinSettings.sync();
    select(p, 0);
    potlab::setPlainValue(p.apvts, ids::guitar, 1.0f);   // changed from outside the editor: no sync() yet
    const auto saved = saveOf(p);

    potlab::PotLabProcessor q;
    load(q, saved);
    CHECK(q.skinSettings.activeSkin() == 1);
    CHECK(q.skinSettings.stored(1, ids::puFrontR) == Approx(9000.0f));
    CHECK(live(q, ids::puFrontR) == Approx(9000.0f));
}

TEST_CASE("an A/B slot never brings another guitar's wiring across a skin change") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::volPotValue, 1.0f);   // slot A (skin 0)
    potlab::setPlainValue(p.apvts, ids::volume, 4.0f);
    p.ab.switchTo(potlab::ABState::Slot::B);
    potlab::setPlainValue(p.apvts, ids::volPotValue, 2.0f);   // slot B (skin 0)
    potlab::setPlainValue(p.apvts, ids::volume, 6.0f);
    select(p, 1);                                             // skin 1: its own wiring is the factory one
    p.ab.switchTo(potlab::ABState::Slot::A);
    p.skinSettings.sync();
    CHECK(live(p, ids::volPotValue) == 0.0f);   // not skin 0's 1
    CHECK(p.skinSettings.stored(1, ids::volPotValue) == 0.0f);
    CHECK(p.skinSettings.stored(0, ids::volPotValue) == 2.0f);   // skin 0 kept what it had when it was left
    CHECK(live(p, ids::volume) == Approx(4.0f));   // the knobs are still compared A against B
}

TEST_CASE("each guitar's factory wiring is its own: pot value and tone cap") {
    // skin order: LP Special, Strat, Tele, Les Paul, Gretsch, Jazzmaster. Pot choices 250k/500k/1M/50k, cap choices ... 0.047uF(2), 0.033uF(3), 0.022uF(4).
    const float pot[6] = { 1, 0, 0, 1, 1, 2 };
    const float cap[6] = { 4, 2, 2, 4, 4, 3 };
    for (int k = 0; k < 6; ++k) {
        CHECK(potlab::skinFactoryValue(k, ids::volPotValue) == pot[k]);
        CHECK(potlab::skinFactoryValue(k, ids::tonePotValue) == pot[k]);
        CHECK(potlab::skinFactoryValue(k, ids::tone1CapValue) == cap[k]);
        CHECK(potlab::skinFactoryValue(k, ids::tbOn) == 0.0f);
    }
}

namespace {
void selectCircuit(potlab::PotLabProcessor& p, int c) {
    potlab::setPlainValue(p.apvts, ids::circuit, static_cast<float>(c));
    p.skinSettings.sync();
}
void edit(potlab::PotLabProcessor& p, const char* id, float v) {
    potlab::setPlainValue(p.apvts, id, v);
    p.skinSettings.sync();
}
}  // namespace

TEST_CASE("lead and rhythm wiring do not mix") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    select(p, 5);
    CHECK(live(p, ids::tonePotValue) == 2.0f);
    selectCircuit(p, 1);
    CHECK(p.skinSettings.activeSet() == potlab::kRhythmSet);
    CHECK(live(p, ids::tonePotValue) == 3.0f);
    CHECK(live(p, ids::tone1CapValue) == 4.0f);
    edit(p, ids::tonePotValue, 1.0f);
    selectCircuit(p, 0);
    CHECK(live(p, ids::tonePotValue) == 2.0f);
    CHECK(p.skinSettings.stored(5, ids::tonePotValue) == 2.0f);
    CHECK(p.skinSettings.stored(potlab::kRhythmSet, ids::tonePotValue) == 1.0f);
}

TEST_CASE("a pickup edit is shared by both circuits") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    select(p, 5);
    selectCircuit(p, 1);
    edit(p, ids::puFrontL, 4.0f);
    selectCircuit(p, 0);
    CHECK(live(p, ids::puFrontL) == Approx(4.0f));
    edit(p, ids::puRearR, 9000.0f);
    selectCircuit(p, 1);
    CHECK(live(p, ids::puRearR) == Approx(9000.0f));
}

TEST_CASE("circuit is ignored away from the Jazzmaster") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    select(p, 2);
    selectCircuit(p, 1);
    CHECK(p.skinSettings.activeSet() == 2);
    CHECK(live(p, ids::volPotValue) == potlab::skinFactoryValue(2, ids::volPotValue));
    CHECK(live(p, ids::tone1CapValue) == potlab::skinFactoryValue(2, ids::tone1CapValue));
}

TEST_CASE("switching skin and circuit quickly keeps every set") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    select(p, 5);
    edit(p, ids::volPotValue, 1.0f);
    selectCircuit(p, 1);
    edit(p, ids::volPotValue, 0.0f);
    select(p, 1);
    select(p, 5);   // circuit is still Rhythm
    CHECK(live(p, ids::volPotValue) == 0.0f);
    selectCircuit(p, 0);
    CHECK(live(p, ids::volPotValue) == 1.0f);
}

TEST_CASE("reset this guitar resets both Jazzmaster sets") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    select(p, 5);
    edit(p, ids::tonePotValue, 0.0f);
    selectCircuit(p, 1);
    edit(p, ids::tonePotValue, 0.0f);
    CHECK(p.skinSettings.anyEdited(5));
    p.skinSettings.resetSkin(5);
    CHECK(p.skinSettings.stored(5, ids::tonePotValue) == potlab::skinFactoryValue(5, ids::tonePotValue));
    CHECK(p.skinSettings.stored(potlab::kRhythmSet, ids::tonePotValue) == potlab::skinFactoryValue(potlab::kRhythmSet, ids::tonePotValue));
    CHECK(live(p, ids::tonePotValue) == 3.0f);   // rhythm is active
    CHECK_FALSE(p.skinSettings.anyEdited(5));
}

TEST_CASE("state round trip keeps the rhythm set; an old session opens in Lead") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    select(p, 5);
    selectCircuit(p, 1);
    edit(p, ids::tonePotValue, 1.0f);
    selectCircuit(p, 0);
    edit(p, ids::tonePotValue, 0.0f);
    const auto saved = saveOf(p);

    potlab::PotLabProcessor q;
    load(q, saved);
    CHECK(q.skinSettings.stored(potlab::kRhythmSet, ids::tonePotValue) == 1.0f);
    CHECK(q.skinSettings.stored(5, ids::tonePotValue) == 0.0f);

    // An old session: no circuit parameter, no rhythm child.
    auto xml = xmlOf(saved);
    REQUIRE(xml != nullptr);
    for (auto* e : xml->getChildIterator()) {
        if (e->getStringAttribute("id") == ids::circuit) { xml->removeChildElement(e, true); break; }
    }
    if (auto* settings = xml->getChildByName("skinSettings"))
        for (auto* e : settings->getChildIterator())
            if (e->getIntAttribute("id", -1) == potlab::kRhythmSet) { settings->removeChildElement(e, true); break; }
    potlab::PotLabProcessor r;
    load(r, binaryOf(*xml));
    CHECK(r.skinSettings.activeSet() == 5);
    CHECK(r.skinSettings.stored(potlab::kRhythmSet, ids::tonePotValue) == potlab::skinFactoryValue(potlab::kRhythmSet, ids::tonePotValue));

    // Out-of-range rhythm value is clamped.
    auto xml2 = xmlOf(saved);
    if (auto* settings = xml2->getChildByName("skinSettings"))
        for (auto* e : settings->getChildIterator())
            if (e->getIntAttribute("id", -1) == potlab::kRhythmSet) e->setAttribute(ids::volPotValue, 99.0);
    potlab::PotLabProcessor s;
    load(s, binaryOf(*xml2));
    CHECK(s.skinSettings.stored(potlab::kRhythmSet, ids::volPotValue) == 3.0f);
}

TEST_CASE("a rhythm pickup edit reaches Lead even if the circuit flips while away") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    select(p, 5);
    selectCircuit(p, 1);
    edit(p, ids::puFrontL, 4.0f);
    select(p, 1);
    selectCircuit(p, 0);   // automation flips the circuit while another guitar is shown
    select(p, 5);
    CHECK(live(p, ids::puFrontL) == Approx(4.0f));
    CHECK(p.skinSettings.stored(potlab::kRhythmSet, ids::puFrontL) == Approx(4.0f));
}
