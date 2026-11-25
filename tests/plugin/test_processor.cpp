#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "plugin/Parameters.h"
#include "plugin/PluginProcessor.h"
#include "tests/dsp/SignalHelpers.h"

using Catch::Approx;
using potlab::PotLabProcessor;
namespace ids = potlab::ids;

namespace {

float plainValue(PotLabProcessor& p, const char* id) {
    return p.apvts.getRawParameterValue(id)->load();
}

void setPlain(PotLabProcessor& p, const char* id, float plain) {
    auto* param = p.apvts.getParameter(id);
    REQUIRE(param != nullptr);
    param->setValueNotifyingHost(param->convertTo0to1(plain));
}

}  // namespace

TEST_CASE("all spec parameter IDs exist with defaults") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    for (const char* id : potlab::kAllParamIds) {
        INFO(id);
        CHECK(p.apvts.getParameter(id) != nullptr);
    }
    for (const char* id : potlab::kAbParamIds) {
        INFO(id);
        CHECK(p.apvts.getParameter(id) != nullptr);
    }
    CHECK(plainValue(p, ids::volume) == Approx(10.0f));
    CHECK(plainValue(p, ids::position) == Approx(3.0f));
    CHECK(plainValue(p, ids::volPotValue) == Approx(1.0f));
    CHECK(plainValue(p, ids::tonePotValue) == Approx(1.0f));
    CHECK(plainValue(p, ids::tone1CapValue) == Approx(4.0f));
    CHECK_FALSE(p.skinSettings.anyEdited(0));
    CHECK_FALSE(p.apvts.getParameter(ids::circuit)->isAutomatable());
    CHECK(plainValue(p, ids::tbCap) == Approx(1e-9f));
    CHECK(plainValue(p, ids::puRearL) == Approx(7.0f));
    CHECK(plainValue(p, ids::puRearR) == Approx(8200.0f));
    CHECK(plainValue(p, ids::puFrontCp) == Approx(120e-12f));
}

TEST_CASE("parameter values map onto the circuit params") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    auto get = [&p](const char* id) { return plainValue(p, id); };

    const auto def = potlab::makeUserParams(get);
    CHECK(def.volume == Approx(10.0f));
    CHECK(def.position == 3);
    CHECK(def.cap1Value == 4);
    CHECK(def.tbCap == Approx(1e-9f));
    const auto defRec = potlab::makeSourceParams(get);
    CHECK(defRec.pickups[2].L == Approx(7.0));

    setPlain(p, ids::position, 5.0f);
    setPlain(p, ids::tone1CapType, 3.0f);
    setPlain(p, ids::tbOn, 1.0f);
    setPlain(p, ids::tbType, 1.0f);
    setPlain(p, ids::puMiddleR, 9000.0f);
    const auto u = potlab::makeUserParams(get);
    CHECK(u.position == 5);
    CHECK(u.cap1Type == 3);
    CHECK(u.tbType == 2);
    const auto r = potlab::makeSourceParams(get);
    CHECK(r.pickups[1].R == Approx(9000.0).epsilon(1e-4));
}

TEST_CASE("cap deviation text uses the selected type's range") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    auto* dev = p.apvts.getParameter(ids::tone1CapDev);
    REQUIRE(dev != nullptr);
    CHECK(dev->getText(dev->convertTo0to1(0.5f), 16) == "+10%");    // Ceramic ±20%
    setPlain(p, ids::tone1CapType, 2.0f);                            // Polypropylene ±5%
    CHECK(dev->getText(dev->convertTo0to1(-1.0f), 16) == "-5%");
}

TEST_CASE("bus layouts") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    auto layout = [](juce::AudioChannelSet in, juce::AudioChannelSet out) {
        juce::AudioProcessor::BusesLayout l;
        l.inputBuses.add(in);
        l.outputBuses.add(out);
        return l;
    };
    CHECK(p.checkBusesLayoutSupported(layout(juce::AudioChannelSet::mono(), juce::AudioChannelSet::mono())));
    CHECK(p.checkBusesLayoutSupported(layout(juce::AudioChannelSet::stereo(), juce::AudioChannelSet::stereo())));
    CHECK_FALSE(p.checkBusesLayoutSupported(layout(juce::AudioChannelSet::mono(), juce::AudioChannelSet::stereo())));
    CHECK_FALSE(p.checkBusesLayoutSupported(layout(juce::AudioChannelSet::create5point1(),
                                                   juce::AudioChannelSet::create5point1())));
}

TEST_CASE("default plugin passes the signal with only the load of ten and ten") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    p.prepareToPlay(48000.0, 512);
    juce::MidiBuffer midi;
    double inEnergy = 0.0, outEnergy = 0.0;
    for (int b = 0; b < 10; ++b) {
        juce::AudioBuffer<float> buf(2, 512);
        std::vector<std::vector<float>> in;
        for (int c = 0; c < 2; ++c) {
            in.push_back(potlab::test::noise(0.5f, 512, static_cast<std::uint32_t>(100 + 2 * b + c)));
            buf.copyFrom(c, 0, in.back().data(), 512);
        }
        p.processBlock(buf, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i) {
                const double x = in[static_cast<std::size_t>(c)][static_cast<std::size_t>(i)], y = buf.getSample(c, i);
                inEnergy += x * x;
                outEnergy += y * y;
            }
    }
    const double lossDb = 10.0 * std::log10(outEnergy / inEnergy);
    CHECK(lossDb < -0.01);   // not an identity any more
    CHECK(lossDb > -8.0);    // white noise loses its top: a slight loss, not a mute
    CHECK(p.inMeter.getRmsDbfs() > -20.0f);
    CHECK(p.outMeter.getRmsDbfs() > -26.0f);
}

TEST_CASE("state round-trip") {
    juce::ScopedJuceInitialiser_GUI juce;
    juce::MemoryBlock state;
    {
        PotLabProcessor p;
        setPlain(p, ids::volume, 4.2f);
        setPlain(p, ids::tbType, 2.0f);
        setPlain(p, ids::puRearL, 3.1f);
        p.getStateInformation(state);
    }
    PotLabProcessor q;
    q.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(plainValue(q, ids::volume) == Approx(4.2f));
    CHECK(plainValue(q, ids::tbType) == Approx(2.0f));
    CHECK(plainValue(q, ids::puRearL) == Approx(3.1f));
}

TEST_CASE("pickup params are not automatable") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    CHECK_FALSE(p.apvts.getParameter(ids::puFrontL)->isAutomatable());
    CHECK(p.apvts.getParameter(ids::volume)->isAutomatable());
    CHECK(p.apvts.getParameter(ids::tbType)->isAutomatable());
}

TEST_CASE("resetPickupParams restores the defaults") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    setPlain(p, ids::puRearL, 7.0f);
    setPlain(p, ids::puFrontCp, 300e-12f);
    potlab::resetPickupParams(p.apvts);
    CHECK(plainValue(p, ids::puRearL) == Approx(7.0f));
    CHECK(plainValue(p, ids::puFrontCp) == Approx(120e-12f));
}

TEST_CASE("processor reads the parameters on the audio thread") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    setPlain(p, ids::volume, 0.0f);
    setPlain(p, ids::outGain, 6.0f);
    p.prepareToPlay(48000.0, 512);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf(2, 512);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < 512; ++i) buf.setSample(c, i, 0.5f);
    p.processBlock(buf, midi);
    CHECK(std::fabs(buf.getSample(0, 511)) < 1e-3f);   // volume 0: (near) silence
    CHECK(p.outMeter.getRmsDbfs() < -60.0f);
}

TEST_CASE("audio-thread getter matches IDs by content, not pointer") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    setPlain(p, ids::volume, 7.0f);
    setPlain(p, ids::tbRes, 123456.0f);
    const juce::String owned("volume");   // distinct pointer from any literal or ids:: constant
    CHECK(p.plain("volume") == Approx(7.0f));
    CHECK(p.plain(owned.toRawUTF8()) == Approx(7.0f));
    CHECK(p.plain("tbRes") == Approx(123456.0f));
    const std::string copy = "puRearCp";
    CHECK(p.plain(copy.c_str()) == Approx(120e-12f));
}

TEST_CASE("parameter layout is pinned by literal IDs") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    CHECK(p.getParameters().size() == 35);
    for (const char* id : { "volume", "tbRes", "puRearCp", "volumeUp", "toneUp" })
        CHECK(p.apvts.getRawParameterValue(id) != nullptr);
    CHECK(p.apvts.getRawParameterValue("puRearCp")->load() == Approx(120e-12f));
}

TEST_CASE("one master tone") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    REQUIRE(p.apvts.getParameter("tone") != nullptr);
    CHECK(p.apvts.getParameter("tone")->getName(64) == "Master Tone");
    CHECK(p.apvts.getParameter("tone1") == nullptr);
    CHECK(p.apvts.getParameter("tone2") == nullptr);
    CHECK(plainValue(p, ids::tone) == Approx(10.0f));
    CHECK(p.getParameters().size() == 35);
    CHECK(potlab::kAllParamIds.size() == 35);
    CHECK(potlab::kAbParamIds.size() == 18);
    CHECK(p.apvts.getParameter(ids::tone1CapValue)->getName(64) == "Tone Cap");
    // The Middle cap and Tone Wiring parameters were retired: the one tone circuit works at every position.
    for (const char* retired : { "tone2", "toneWiring", "tone2CapValue", "tone2CapType", "tone2CapDev", "recVolPot", "recTonePot", "recToneCap", "recCableLen", "recInputZ", "recInputZCustom" })
        CHECK(p.apvts.getParameter(retired) == nullptr);

    setPlain(p, ids::tone, 3.0f);
    auto get = [&p](const char* id) { return plainValue(p, id); };
    const auto u = potlab::makeUserParams(get);
    CHECK(u.tone1 == Approx(3.0f));
}

TEST_CASE("a state saved with the retired parameters still loads") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor src;
    setPlain(src, ids::volume, 4.0f);
    setPlain(src, ids::tone, 6.0f);
    juce::MemoryBlock block;
    src.getStateInformation(block);
    auto xml = juce::AudioProcessor::getXmlFromBinary(block.getData(), static_cast<int>(block.getSize()));
    REQUIRE(xml != nullptr);
    auto state = juce::ValueTree::fromXml(*xml);
    for (const char* id : { "toneWiring", "tone2CapValue", "tone2CapType", "tone2CapDev", "recVolPot", "recTonePot", "recToneCap", "recCableLen", "recInputZ", "recInputZCustom" }) {
        juce::ValueTree param("PARAM");
        param.setProperty("id", id, nullptr);
        param.setProperty("value", 1.0f, nullptr);
        state.appendChild(param, nullptr);
        state.getChildWithName("AB").setProperty(id, 1.0f, nullptr);
    }
    juce::MemoryBlock old;
    if (auto out = state.createXml()) juce::AudioProcessor::copyXmlToBinary(*out, old);

    PotLabProcessor dst;
    dst.setStateInformation(old.getData(), static_cast<int>(old.getSize()));
    CHECK(plainValue(dst, ids::volume) == Approx(4.0f));
    CHECK(plainValue(dst, ids::tone) == Approx(6.0f));
    CHECK(dst.apvts.getParameter("toneWiring") == nullptr);
}

namespace {
// Renders 8 blocks of fixed noise and returns the last block of channel 0.
std::vector<float> renderNoise(PotLabProcessor& p) {
    p.prepareToPlay(48000.0, 512);
    juce::MidiBuffer midi;
    std::vector<float> last;
    for (int b = 0; b < 8; ++b) {
        juce::AudioBuffer<float> buf(2, 512);
        for (int c = 0; c < 2; ++c) {
            const auto x = potlab::test::noise(0.3f, 512, static_cast<std::uint32_t>(7 + 2 * b + c));
            buf.copyFrom(c, 0, x.data(), 512);
        }
        p.processBlock(buf, midi);
        last.assign(buf.getReadPointer(0), buf.getReadPointer(0) + 512);
    }
    return last;
}
}  // namespace

TEST_CASE("master tone works at every position, the rear included") {
    juce::ScopedJuceInitialiser_GUI juce;
    for (int position = 1; position <= 5; ++position) {
        std::vector<float> ref, low;
        {
            PotLabProcessor p;
            setPlain(p, ids::position, static_cast<float>(position));
            ref = renderNoise(p);
        }
        {
            PotLabProcessor p;
            setPlain(p, ids::position, static_cast<float>(position));
            setPlain(p, ids::tone, 0.0f);
            low = renderNoise(p);
        }
        float worst = 0.0f;
        for (std::size_t i = 0; i < ref.size(); ++i) worst = std::fmax(worst, std::fabs(ref[i] - low[i]));
        INFO("position " << position);
        CHECK(worst > 1e-3f);
    }
}

TEST_CASE("processor reset recovers from a non-finite block") {
    juce::ScopedJuceInitialiser_GUI juce;
    PotLabProcessor p;
    p.prepareToPlay(48000.0, 512);
    setPlain(p, ids::position, 3.0f);
    setPlain(p, ids::volume, 6.0f);
    juce::MidiBuffer midi;
    auto run = [&](bool bad, std::uint32_t seed) {
        juce::AudioBuffer<float> buf(2, 512);
        for (int c = 0; c < 2; ++c) {
            const auto x = potlab::test::noise(0.25f, 512, seed + static_cast<std::uint32_t>(c));
            buf.copyFrom(c, 0, x.data(), 512);
        }
        if (bad) buf.setSample(0, 100, std::numeric_limits<float>::quiet_NaN());
        p.processBlock(buf, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
                if (!std::isfinite(buf.getSample(c, i))) return false;
        return true;
    };
    for (int b = 0; b < 4; ++b) CHECK(run(false, 1));
    run(true, 2);   // meters/gain may see the NaN; the filter must not latch
    p.reset();
    for (int b = 0; b < 4; ++b) CHECK(run(false, 3));
    CHECK(std::isfinite(p.outMeter.getRmsDbfs()));
}
