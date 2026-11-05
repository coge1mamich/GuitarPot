#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "plugin/ABState.h"
#include "plugin/Parameters.h"
#include "plugin/PluginProcessor.h"
#include "plugin/RecPresets.h"

using Catch::Approx;
using namespace potlab;

namespace {
struct TempDir {
    juce::File dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                         .getChildFile("potlab_rec_presets_" + juce::String(juce::Random::getSystemRandom().nextInt64()));
    ~TempDir() { dir.deleteRecursively(); }
};
float plain(PotLabProcessor& p, const char* id) { return p.apvts.getRawParameterValue(id)->load(); }
}  // namespace

TEST_CASE("rec presets: save, list, load, remove") {
    juce::ScopedJuceInitialiser_GUI juce;
    TempDir t;
    RecPresetStore store(t.dir);
    PotLabProcessor p;
    CHECK(store.names().isEmpty());   // nothing yet, and no directory is created by looking

    setPlainValue(p.apvts, ids::recVolPot, 2.0f);
    setPlainValue(p.apvts, ids::recTonePot, 1.0f);
    setPlainValue(p.apvts, ids::recToneCap, 5.0f);
    setPlainValue(p.apvts, ids::recCableLen, 6.5f);
    setPlainValue(p.apvts, ids::recInputZ, 3.0f);
    setPlainValue(p.apvts, ids::recInputZCustom, 3.3e6f);
    CHECK(store.save("Studio B", p.apvts) == "Studio B");
    setPlainValue(p.apvts, ids::recVolPot, 0.0f);
    setPlainValue(p.apvts, ids::recCableLen, 3.0f);
    CHECK(store.save("Home", p.apvts) == "Home");
    CHECK(store.names() == juce::StringArray { "Home", "Studio B" });

    CHECK(store.load("Studio B", p.apvts));
    CHECK(plain(p, ids::recVolPot) == Approx(2.0f));
    CHECK(plain(p, ids::recTonePot) == Approx(1.0f));
    CHECK(plain(p, ids::recToneCap) == Approx(5.0f));
    CHECK(plain(p, ids::recCableLen) == Approx(6.5f));
    CHECK(plain(p, ids::recInputZ) == Approx(3.0f));
    CHECK(plain(p, ids::recInputZCustom) == Approx(3.3e6f).epsilon(1e-4));

    CHECK(store.remove("Home"));
    CHECK(store.names() == juce::StringArray { "Studio B" });
    CHECK_FALSE(store.remove("Home"));
}

TEST_CASE("rec presets: only the Rec parameters are touched, and bad input is refused") {
    juce::ScopedJuceInitialiser_GUI juce;
    TempDir t;
    RecPresetStore store(t.dir);
    PotLabProcessor p;
    setPlainValue(p.apvts, ids::volume, 4.0f);
    CHECK(store.save("x", p.apvts) == "x");
    setPlainValue(p.apvts, ids::volume, 7.0f);
    CHECK(store.load("x", p.apvts));
    CHECK(plain(p, ids::volume) == Approx(7.0f));   // the live volume is not part of a Rec preset

    CHECK(store.save("   ", p.apvts).isEmpty());
    CHECK(store.save("a/b:c", p.apvts) == "abc");   // made safe for a file name
    CHECK_FALSE(store.load("missing", p.apvts));

    t.dir.getChildFile("broken.xml").replaceWithText("<RecPreset recVolPot=\"2\"/>");   // a field is missing
    setPlainValue(p.apvts, ids::recVolPot, 1.0f);
    CHECK_FALSE(store.load("broken", p.apvts));
    CHECK(plain(p, ids::recVolPot) == Approx(1.0f));   // nothing applied
}
