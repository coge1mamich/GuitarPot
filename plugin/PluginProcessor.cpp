#include "plugin/PluginProcessor.h"

#include "plugin/PluginEditor.h"
#include "plugin/Presets.h"

#include <string_view>

namespace potlab {

PotLabProcessor::PotLabProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "GuitarPot", createParameterLayout()) {
    for (std::size_t i = 0; i < kAllParamIds.size(); ++i) {
        values_[i] = apvts.getRawParameterValue(kAllParamIds[i]);
        jassert(values_[i] != nullptr);
    }
    inGain_ = apvts.getRawParameterValue(ids::inGain);
    outGain_ = apvts.getRawParameterValue(ids::outGain);
    ab.onSwitched = [this] { requestCrossfade(); };
    // An A/B slot is a temporary snapshot made on one guitar: when the skin changes, the other slot takes the new skin's
    // wiring (the knobs in it stay), so toggling A/B never brings another guitar's wiring across.
    skinSettings.onSkinChanged = [this] { ab.copyActiveToOtherFor(isSkinParamId); };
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
    sampleRate_ = sampleRate;
    inGainStage_.prepare(sampleRate);
    outGainStage_.prepare(sampleRate);
    inMeter.prepare(sampleRate);
    outMeter.prepare(sampleRate);
    toneStack_.prepare(sampleRate, maximumExpectedSamplesPerBlock, numChannels);
    circuitColor_.prepare(sampleRate);
}

void PotLabProcessor::reset() {
    inGainStage_.prepare(sampleRate_);
    outGainStage_.prepare(sampleRate_);
    inMeter.prepare(sampleRate_);
    outMeter.prepare(sampleRate_);
    toneStack_.reset();
    circuitColor_.reset();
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
    const auto userParams = makeUserParams(get);
    const auto sourceParams = makeSourceParams(get);
    toneStack_.setParams(userParams, sourceParams);
    circuitColor_.setFromCircuit(static_cast<int>(std::lround(get(ids::circuitColor))), userParams, sourceParams);

    inGainStage_.process(ch, numCh, n);
    inMeter.process(ch, numCh, n);
    toneStack_.process(ch, numCh, n);
    circuitColor_.process(ch, numCh, n);
    outGainStage_.process(ch, numCh, n);
    outMeter.process(ch, numCh, n);
}

juce::AudioProcessorEditor* PotLabProcessor::createEditor() { return new PotLabEditor(*this); }

int PotLabProcessor::getNumPrograms() { return static_cast<int>(factoryPresets().size()); }

const juce::String PotLabProcessor::getProgramName(int index) {
    const auto& presets = factoryPresets();
    return index >= 0 && index < static_cast<int>(presets.size()) ? juce::String(presets[static_cast<std::size_t>(index)].name)
                                                                  : juce::String();
}

void PotLabProcessor::setCurrentProgram(int index) {
    const auto& presets = factoryPresets();
    if (index < 0 || index >= static_cast<int>(presets.size())) return;
    const auto& preset = presets[static_cast<std::size_t>(index)];
    const HistorySuppress quiet;
    for (const char* id : kAbParamIds) {
        float target = defaultPlainValue(apvts, id);
        for (const auto& [pid, value] : preset.values)
            if (std::string_view(pid) == std::string_view(id)) target = value;
        setPlainValue(apvts, id, target);
    }
    for (const auto& [pid, value] : preset.values) {
        bool inAb = false;
        for (const char* id : kAbParamIds)
            if (std::string_view(pid) == std::string_view(id)) { inAb = true; break; }
        if (!inAb) setPlainValue(apvts, pid, value);
    }
    requestCrossfade();   // after all writes so audio thread crossfades to the complete preset
    currentProgram_.store(index, std::memory_order_relaxed);
    history.wall(juce::String("Preset: ") + preset.name);
}

void PotLabProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.removeChild(state.getChildWithName("AB"), nullptr);
    state.appendChild(ab.toValueTree(), nullptr);
    skinSettings.exportToState(state);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void PotLabProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (data == nullptr || sizeInBytes <= 0) return;
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml(*xml);
    if (tree.hasProperty(PotLabEditor::kSkinProperty)) {   // older state: the skin was a property, now it is the guitar
        const auto guitarVal = static_cast<float>(static_cast<int>(tree.getProperty(PotLabEditor::kSkinProperty)));
        tree.removeProperty(PotLabEditor::kSkinProperty, nullptr);
        auto paramNode = tree.getChildWithProperty("id", ids::guitar);
        if (paramNode.isValid()) {
            paramNode.setProperty("value", guitarVal, nullptr);
        } else {
            juce::ValueTree p("PARAM");
            p.setProperty("id", ids::guitar, nullptr);
            p.setProperty("value", guitarVal, nullptr);
            tree.appendChild(p, nullptr);
        }
    }
    const HistorySuppress quiet;
    apvts.replaceState(tree);
    ab.fromValueTree(apvts.state.getChildWithName("AB"));
    apvts.state.removeChild(apvts.state.getChildWithName("AB"), nullptr);
    skinSettings.fromValueTree(apvts.state.getChildWithName("skinSettings"));
    apvts.state.removeChild(apvts.state.getChildWithName("skinSettings"), nullptr);
    currentProgram_.store(-1, std::memory_order_relaxed);
    history.wall("Session state restored");
    stateRestored_.fetch_add(1, std::memory_order_relaxed);
}

}  // namespace potlab

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new potlab::PotLabProcessor(); }
