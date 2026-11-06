#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "circuit/Network.h"
#include "circuit/ParamMapping.h"
#include "plugin/ABState.h"
#include "plugin/Parameters.h"
#include "plugin/PluginEditor.h"
#include "plugin/PluginProcessor.h"

using Catch::Approx;
namespace ids = potlab::ids;
namespace c = potlab::circuit;

namespace {
float plainValue(potlab::PotLabProcessor& p, const char* id) { return p.apvts.getRawParameterValue(id)->load(); }

// |H_a / H_b|: how two circuits differ (1 when they are the same circuit).
double relative(const c::CircuitSettings& a, const c::CircuitSettings& b, double hz) {
    return std::abs(c::evalRatio(c::makeRatio(a), hz) / c::evalRatio(c::makeRatio(b), hz));
}

double mag(const c::UserParams& u, const c::SourceParams& r, double hz) {
    return std::abs(c::evalRatio(c::makeRatio(c::makeVirtual(u, r)), hz));
}
}  // namespace

TEST_CASE("each guitar brings its own pickups") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    for (int g = 0; g < c::kNumGuitars; ++g) {
        potlab::resetPickupParams(p.apvts, g);
        const auto& pk = c::kGuitars[static_cast<std::size_t>(g)].pickups;
        CHECK(plainValue(p, ids::puRearL) == Approx(static_cast<float>(pk[2].L)));
        CHECK(plainValue(p, ids::puFrontR) == Approx(static_cast<float>(pk[0].R)));
        CHECK(plainValue(p, ids::puFrontCp) == Approx(static_cast<float>(pk[0].Cp)));
    }
    // The inductances differ guitar to guitar: P-90 > PAF > Tele bridge > Strat > Gretsch (Filter'Tron, low L).
    auto rearL = [](int g) { return c::kGuitars[static_cast<std::size_t>(g)].pickups[2].L; };
    CHECK(rearL(0) > rearL(3));
    CHECK(rearL(3) > rearL(2));
    CHECK(rearL(2) > rearL(1));
    CHECK(rearL(1) > rearL(4));
    // The Telecaster's two pickups are not alike.
    CHECK(c::kGuitars[2].pickups[2].L > c::kGuitars[2].pickups[0].L);
}

TEST_CASE("the guitar is a saved, non-automatable choice; an old skin property is migrated") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    auto* guitar = p.apvts.getParameter(ids::guitar);
    REQUIRE(guitar != nullptr);
    CHECK_FALSE(guitar->isAutomatable());
    potlab::setPlainValue(p.apvts, ids::guitar, 2.0f);
    juce::MemoryBlock saved;
    p.getStateInformation(saved);

    potlab::PotLabProcessor q;
    q.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    CHECK(plainValue(q, ids::guitar) == Approx(2.0f));

    // A state written before the guitar parameter existed carries "skin" as a property.
    auto state = p.apvts.copyState();
    state.setProperty(potlab::PotLabEditor::kSkinProperty, 4, nullptr);
    if (auto xml = state.createXml()) {
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary(*xml, old);
        potlab::PotLabProcessor r;
        r.setStateInformation(old.getData(), static_cast<int>(old.getSize()));
        CHECK(plainValue(r, ids::guitar) == Approx(4.0f));
        CHECK_FALSE(r.apvts.state.hasProperty(potlab::PotLabEditor::kSkinProperty));
    }
}

TEST_CASE("a two-pickup guitar's BOTH stop is front and rear in parallel") {
    c::UserParams u;
    u.layout = static_cast<int>(c::Layout::twoPickupOneTone);   // one tone branch, as position 2 of the blade has
    u.position = 2;
    u.tone1 = 10;
    c::SourceParams r;
    r.pickups = c::kGuitars[2].pickups;   // Telecaster: front and rear differ
    // The same circuit written for a 5-way blade: position 2 is rear || middle, with the middle set to the front.
    c::UserParams five = u;
    five.layout = static_cast<int>(c::Layout::fiveWay);
    c::SourceParams rFive = r;
    rFive.pickups[1] = r.pickups[0];
    const auto a = c::makeVirtual(u, r), b = c::makeVirtual(five, rFive);
    for (const double hz : { 500.0, 3000.0, 7000.0 })
        CHECK(relative(a, b, hz) == Approx(1.0).margin(1e-6));
}

TEST_CASE("the rear and front stops select the rear and front pickups") {
    c::UserParams u;
    u.layout = static_cast<int>(c::Layout::twoPickupOneTone);
    u.tone1 = 10;
    c::SourceParams r;
    r.pickups = c::kGuitars[2].pickups;
    // Same circuit with the rear pickup swapped for the front one: only the stops that use the rear differ.
    c::SourceParams swapped = r;
    swapped.pickups[2] = r.pickups[0];
    u.position = 1;
    CHECK(relative(c::makeVirtual(u, r), c::makeVirtual(u, swapped), 4000.0) != Approx(1.0).margin(1e-3));
    u.position = 5;
    CHECK(relative(c::makeVirtual(u, r), c::makeVirtual(u, swapped), 4000.0) == Approx(1.0).margin(1e-9));
}

TEST_CASE("the tone circuit does not depend on the guitar layout (passive volume/tone box)") {
    c::UserParams u;
    u.position = 2;
    u.tone1 = 0;
    c::SourceParams r;
    r.pickups = c::kGuitars[3].pickups;
    u.layout = static_cast<int>(c::Layout::twoPickupTones);
    const double lp = mag(u, r, 3000.0);
    u.layout = static_cast<int>(c::Layout::twoPickupOneTone);
    const double single = mag(u, r, 3000.0);
    CHECK(lp == Catch::Approx(single));
    CHECK(single < 1.0);
}

TEST_CASE("the Gretsch tone switch adds a slight or a medium roll-off beside the master tone") {
    c::UserParams u;
    u.layout = static_cast<int>(c::Layout::twoPickupOneTone);
    u.position = 2;
    c::SourceParams r;
    r.pickups = c::kGuitars[c::kGretschGuitar].pickups;
    u.tone1 = 10;
    u.toneSwitch = 1;
    const double off = mag(u, r, 4000.0);
    u.toneSwitch = 0;
    const double slight = mag(u, r, 4000.0);
    u.toneSwitch = 2;
    const double medium = mag(u, r, 4000.0);
    CHECK(slight < off);
    CHECK(medium < slight);
    u.tone1 = 0;   // the master tone still works with the switch on
    CHECK(mag(u, r, 4000.0) < medium);
}

TEST_CASE("only the Gretsch has the tone switch") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    auto get = [&](const char* id) { return plainValue(p, id); };
    potlab::setPlainValue(p.apvts, ids::toneSwitch, 2.0f);
    potlab::setPlainValue(p.apvts, ids::guitar, 2.0f);   // Telecaster
    CHECK(potlab::makeUserParams(get).toneSwitch == 1);
    CHECK(potlab::makeUserParams(get).layout == static_cast<int>(c::Layout::twoPickupOneTone));
    potlab::setPlainValue(p.apvts, ids::guitar, static_cast<float>(c::kGretschGuitar));
    CHECK(potlab::makeUserParams(get).toneSwitch == 2);
    potlab::setPlainValue(p.apvts, ids::guitar, 1.0f);   // Stratocaster
    CHECK(potlab::makeUserParams(get).layout == static_cast<int>(c::Layout::fiveWay));
}

TEST_CASE("changing guitar keeps the pickup values the user edited") {
    juce::ScopedJuceInitialiser_GUI juce;
    potlab::PotLabProcessor p;
    potlab::setPlainValue(p.apvts, ids::guitar, 1.0f);   // Stratocaster
    potlab::resetPickupParams(p.apvts);
    CHECK_FALSE(potlab::anyPickupEdited(p.apvts));

    potlab::setPlainValue(p.apvts, ids::puRearL, 3.3f);   // the user's own bridge pickup
    CHECK(potlab::pickupEdited(p.apvts, 2, 0));
    CHECK_FALSE(potlab::pickupEdited(p.apvts, 2, 1));
    CHECK(potlab::anyPickupEdited(p.apvts));

    potlab::setPlainValue(p.apvts, ids::guitar, 2.0f);   // Telecaster
    potlab::switchGuitarPickups(p.apvts, 1, 2);
    CHECK(plainValue(p, ids::puRearL) == Approx(3.3f));                                    // kept
    CHECK(plainValue(p, ids::puRearR) == Approx(static_cast<float>(c::kGuitars[2].pickups[2].R)));   // followed the guitar
    CHECK(plainValue(p, ids::puFrontL) == Approx(static_cast<float>(c::kGuitars[2].pickups[0].L)));
    CHECK(potlab::anyPickupEdited(p.apvts));

    potlab::resetPickupParams(p.apvts);   // the Reset pickups button
    CHECK_FALSE(potlab::anyPickupEdited(p.apvts));
}
