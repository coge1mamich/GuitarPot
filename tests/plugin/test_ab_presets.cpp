#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <random>
#include <vector>

#include "plugin/ABState.h"
#include "plugin/Parameters.h"
#include "plugin/PluginProcessor.h"
#include "plugin/Presets.h"

using Catch::Approx;
using potlab::ABState;
using potlab::PotLabProcessor;
namespace ids = potlab::ids;

namespace {

float plainValue(PotLabProcessor& p, const char* id) { return p.apvts.getRawParameterValue(id)->load(); }
void setPlain(PotLabProcessor& p, const char* id, float v) { potlab::setPlainValue(p.apvts, id, v); }

void setState(PotLabProcessor& p, const juce::XmlElement& xml) {
    juce::MemoryBlock block;
    juce::AudioProcessor::copyXmlToBinary(xml, block);
    p.setStateInformation(block.getData(), static_cast<int>(block.getSize()));
}

}  // namespace

TEST_CASE("A/B switch round-trips values") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    setPlain(p, ids::volume, 3.0f);
    p.ab.switchTo(ABState::Slot::B);
    CHECK(p.ab.active() == ABState::Slot::B);
    CHECK(plainValue(p, ids::volume) == Approx(10.0f));
    setPlain(p, ids::volume, 7.0f);
    p.ab.switchTo(ABState::Slot::A);
    CHECK(plainValue(p, ids::volume) == Approx(3.0f));
    CHECK(p.ab.snapshotValue(ABState::Slot::B, ids::volume) == Approx(7.0f));
    p.ab.switchTo(ABState::Slot::B);
    CHECK(plainValue(p, ids::volume) == Approx(7.0f));
}

TEST_CASE("copy active to other") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    setPlain(p, ids::tone, 2.5f);
    setPlain(p, ids::tbType, 2.0f);
    p.ab.copyActiveToOther();
    CHECK(p.ab.snapshotValue(ABState::Slot::B, ids::tone) == Approx(2.5f));
    p.ab.switchTo(ABState::Slot::B);
    CHECK(plainValue(p, ids::tone) == Approx(2.5f));
    CHECK(plainValue(p, ids::tbType) == Approx(2.0f));
}

TEST_CASE("I/O params are untouched by A/B") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    setPlain(p, ids::inGain, 6.0f);
    setPlain(p, ids::outGain, -4.0f);
    p.ab.switchTo(ABState::Slot::B);
    p.ab.switchTo(ABState::Slot::A);
    CHECK(plainValue(p, ids::inGain) == Approx(6.0f));
    CHECK(plainValue(p, ids::outGain) == Approx(-4.0f));
}

TEST_CASE("switch requests crossfade after writing values") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    setPlain(p, ids::volume, 3.0f);
    int calls = 0;
    float volumeAtCallback = -1.0f;
    p.ab.onSwitched = [&] { ++calls; volumeAtCallback = plainValue(p, ids::volume); };
    p.ab.switchTo(ABState::Slot::B);
    CHECK(calls == 1);
    CHECK(volumeAtCallback == Approx(10.0f));   // slot B's values are already written before crossfade is requested
    p.ab.switchTo(ABState::Slot::B);            // already active: no-op
    CHECK(calls == 1);
    p.ab.switchTo(ABState::Slot::A);
    CHECK(calls == 2);
}

TEST_CASE("A/B persists in plugin state") {
    juce::ScopedJuceInitialiser_GUI juce;
    juce::MemoryBlock state;
    {
        PotLabProcessor p;
        setPlain(p, ids::volume, 3.0f);
        setPlain(p, ids::tbCap, 2e-9f);
        p.ab.switchTo(ABState::Slot::B);
        setPlain(p, ids::volume, 7.0f);
        p.getStateInformation(state);
    }
    PotLabProcessor q;
    q.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(q.ab.active() == ABState::Slot::B);
    CHECK(plainValue(q, ids::volume) == Approx(7.0f));
    CHECK(q.ab.snapshotValue(ABState::Slot::A, ids::volume) == Approx(3.0f));
    CHECK(q.ab.snapshotValue(ABState::Slot::A, ids::tbCap) == Approx(2e-9f).epsilon(1e-4));
    q.ab.switchTo(ABState::Slot::A);
    CHECK(plainValue(q, ids::volume) == Approx(3.0f));
}

TEST_CASE("setStateInformation tolerates bad data") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;

    std::mt19937 rng(42);
    std::vector<unsigned char> junk(1024);
    for (auto& b : junk) b = static_cast<unsigned char>(rng());
    p.setStateInformation(junk.data(), static_cast<int>(junk.size()));
    p.setStateInformation(nullptr, 0);
    CHECK(p.ab.active() == ABState::Slot::A);

    // Valid APVTS XML, AB child missing.
    juce::XmlElement noAb(p.apvts.state.getType().toString());
    setState(p, noAb);
    CHECK(p.ab.active() == ABState::Slot::A);
    CHECK(p.ab.snapshotValue(ABState::Slot::B, ids::volume) == Approx(10.0f));

    // AB child with an invalid active and a non-numeric value.
    p.ab.switchTo(ABState::Slot::B);
    juce::XmlElement bad(p.apvts.state.getType().toString());
    auto* ab = bad.createNewChildElement("AB");
    ab->setAttribute("active", "Z");
    ab->createNewChildElement("A")->setAttribute(ids::volume, "garbage");
    setState(p, bad);
    CHECK(p.ab.active() == ABState::Slot::A);
    CHECK(p.ab.snapshotValue(ABState::Slot::A, ids::volume) == Approx(10.0f));
    CHECK(p.ab.snapshotValue(ABState::Slot::B, ids::tone) == Approx(10.0f));
}

TEST_CASE("factory presets apply") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    REQUIRE(p.getNumPrograms() == 3);
    CHECK(p.getProgramName(0) == "Vintage '57");
    CHECK(p.getProgramName(1) == "Modern");
    CHECK(p.getProgramName(2) == "500k Mod");
    CHECK(p.getCurrentProgram() == 0);

    setPlain(p, ids::volume, 4.0f);   // an unlisted A/B param must reset to its default
    p.setCurrentProgram(1);
    CHECK(p.getCurrentProgram() == 1);
    CHECK(plainValue(p, ids::tone1CapValue) == Approx(4.0f));
    CHECK(plainValue(p, ids::tone1CapType) == Approx(1.0f));
    CHECK(plainValue(p, ids::tbOn) == Approx(1.0f));
    CHECK(plainValue(p, ids::tbType) == Approx(1.0f));
    CHECK(plainValue(p, ids::tbCap) == Approx(1e-9f).epsilon(1e-4));
    CHECK(plainValue(p, ids::tbRes) == Approx(150e3f));
    CHECK(plainValue(p, ids::volume) == Approx(10.0f));

    p.setCurrentProgram(2);
    CHECK(plainValue(p, ids::volPotValue) == Approx(1.0f));
    CHECK(plainValue(p, ids::tonePotValue) == Approx(1.0f));
    CHECK(plainValue(p, ids::tbOn) == Approx(1.0f));
    CHECK(plainValue(p, ids::tbType) == Approx(0.0f));

    p.setCurrentProgram(0);
    CHECK(plainValue(p, ids::tone1CapValue) == Approx(0.0f));
    CHECK(plainValue(p, ids::tone1CapType) == Approx(3.0f));
    CHECK(plainValue(p, ids::tbOn) == Approx(0.0f));
    CHECK(plainValue(p, ids::volPotValue) == Approx(0.0f));
}

TEST_CASE("setCurrentProgram(0) applies on a fresh processor and after a state restore") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    setPlain(p, ids::volume, 4.0f);
    p.setCurrentProgram(0);
    CHECK(plainValue(p, ids::volume) == Approx(10.0f));

    PotLabProcessor q;
    const int before = q.stateRestoredCount();
    juce::MemoryBlock block;
    p.getStateInformation(block);
    q.setStateInformation(block.getData(), static_cast<int>(block.getSize()));
    CHECK(q.stateRestoredCount() == before + 1);
    setPlain(q, ids::volume, 3.0f);
    q.setCurrentProgram(0);
    CHECK(plainValue(q, ids::volume) == Approx(10.0f));
}
