#include "plugin/PluginProcessor.h"

#include "plugin/PluginEditor.h"

#include <string_view>

namespace potlab {

PotLabProcessor::PotLabProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PotLab", createParameterLayout()) {
    for (std::size_t i = 0; i < kAllParamIds.size(); ++i) {
        values_[i] = apvts.getRawParameterValue(kAllParamIds[i]);
        jassert(values_[i] != nullptr);
    }
    inGain_ = apvts.getRawParameterValue(ids::inGain);
    outGain_ = apvts.getRawParameterValue(ids::outGain);
}

float PotLabProcessor::plain(const char* id) const {
    for (std::size_t i = 0; i < kAllParamIds.size(); ++i)
        // Pointer fast path, then content compare: no allocation, no dependence on literal merging.
        if (kAllParamIds[i] == id || std::string_view(kAllParamIds[i]) == std::string_view(id))
            return values_[i]->load(std::memory_order_relaxed);
    jassertfalse;   // unknown parameter ID
    return 0.0f;
}

void PotLabProcessor::requestCrossfade() { crossfadeRequested_.store(true); }

void PotLabProcessor::prepareToPlay(double sampleRate, int maximumExpectedSamplesPerBlock) {
    const int numChannels = getTotalNumOutputChannels();
    inGainStage_.prepare(sampleRate);
    outGainStage_.prepare(sampleRate);
    inMeter.prepare(sampleRate);
    outMeter.prepare(sampleRate);
    toneStack_.prepare(sampleRate, maximumExpectedSamplesPerBlock, numChannels);
}

bool PotLabProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void PotLabProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    for (int c = numIn; c < getTotalNumOutputChannels(); ++c) buffer.clear(c, 0, buffer.getNumSamples());

    const int numCh = juce::jmin(numIn, buffer.getNumChannels());
    const int n = buffer.getNumSamples();
    float* const* ch = buffer.getArrayOfWritePointers();
    auto get = [this](const char* id) { return plain(id); };

    inGainStage_.setGainDb(inGain_->load(std::memory_order_relaxed));
    outGainStage_.setGainDb(outGain_->load(std::memory_order_relaxed));
    if (crossfadeRequested_.exchange(false)) toneStack_.requestCrossfade();
    toneStack_.setParams(makeUserParams(get), makeRecordingParams(get));

    inGainStage_.process(ch, numCh, n);
    inMeter.process(ch, numCh, n);
    toneStack_.process(ch, numCh, n);
    outGainStage_.process(ch, numCh, n);
    outMeter.process(ch, numCh, n);
}

juce::AudioProcessorEditor* PotLabProcessor::createEditor() { return new PotLabEditor(*this); }

void PotLabProcessor::getStateInformation(juce::MemoryBlock& destData) {
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary(*xml, destData);
}

void PotLabProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes); xml && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

}  // namespace potlab

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new potlab::PotLabProcessor(); }
