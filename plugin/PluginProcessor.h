#pragma once

// GuitarPot audio processor: inGain -> inMeter -> toneStack -> outGain -> outMeter.

#include <array>
#include <atomic>

#include <juce_audio_processors/juce_audio_processors.h>

#include "dsp/CircuitColor.h"
#include "dsp/GainStage.h"
#include "dsp/LevelMeter.h"
#include "dsp/ToneStackProcessor.h"
#include "plugin/ABState.h"
#include "plugin/ParamHistory.h"
#include "plugin/Parameters.h"
#include "plugin/SkinSettings.h"

namespace potlab {

class PotLabProcessor : public juce::AudioProcessor {
public:
    PotLabProcessor();
    ~PotLabProcessor() override = default;

    juce::AudioProcessorValueTreeState apvts;
    dsp::LevelMeter inMeter, outMeter;
    ABState ab { apvts };
    SkinSettings skinSettings { apvts };   // per-skin pickups and wiring (the live parameters hold the selected skin's)
    ParamHistory history { apvts, ab, skinSettings };   // undo / redo and the operation log

    // The next processBlock applies the current parameters via a crossfade (A/B switch).
    void requestCrossfade();

    void prepareToPlay(double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override;
    // JUCE needs a valid index: 0 while no factory preset is applied (default/custom state).
    int getCurrentProgram() override {
        const int p = currentProgram_.load(std::memory_order_relaxed);
        return p < 0 ? 0 : p;
    }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Audio-thread getter: cached raw-value pointers, matched by ID content (allocation-free).
    // Public so tests can pin the lookup; IDs may be any NUL-terminated string.
    float plain(const char* id) const;

    // Incremented by every setStateInformation (message thread); the GUI polls it to resync.
    int stateRestoredCount() const { return stateRestored_.load(std::memory_order_relaxed); }

private:

    std::array<std::atomic<float>*, kAllParamIds.size()> values_ {};
    std::atomic<float>* inGain_ = nullptr;
    std::atomic<float>* outGain_ = nullptr;

    dsp::GainStage inGainStage_, outGainStage_;
    dsp::ToneStackProcessor toneStack_;
    dsp::CircuitColor circuitColor_;
    std::atomic<bool> crossfadeRequested_ { false };
    std::atomic<int> currentProgram_ { -1 };   // -1: no factory preset applied
    double sampleRate_ = 44100.0;
    std::atomic<int> stateRestored_ { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PotLabProcessor)
};

}  // namespace potlab
