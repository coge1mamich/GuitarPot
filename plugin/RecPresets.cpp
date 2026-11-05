#include "plugin/RecPresets.h"

#include "plugin/ABState.h"
#include "plugin/Parameters.h"

namespace potlab {

const std::array<const char*, 6> kRecParamIds {
    ids::recVolPot, ids::recTonePot, ids::recToneCap, ids::recCableLen, ids::recInputZ, ids::recInputZCustom,
};

namespace {
constexpr const char* kTag = "RecPreset";
juce::String cleanName(const juce::String& name) { return juce::File::createLegalFileName(name.trim()).trim(); }
}  // namespace

RecPresetStore::RecPresetStore(juce::File directory) : dir_(std::move(directory)) {}

juce::File RecPresetStore::defaultDirectory() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("GuitarPot").getChildFile("RecPresets");
}

juce::File RecPresetStore::fileFor(const juce::String& name) const { return dir_.getChildFile(cleanName(name) + ".xml"); }

juce::StringArray RecPresetStore::names() const {
    juce::StringArray out;
    for (const auto& f : dir_.findChildFiles(juce::File::findFiles, false, "*.xml"))
        out.add(f.getFileNameWithoutExtension());
    out.sortNatural();
    return out;
}

juce::String RecPresetStore::save(const juce::String& name, juce::AudioProcessorValueTreeState& apvts) const {
    const auto clean = cleanName(name);
    if (clean.isEmpty() || !dir_.createDirectory().wasOk()) return {};
    juce::XmlElement xml(kTag);
    for (const char* id : kRecParamIds) {
        auto* p = apvts.getRawParameterValue(id);
        if (p == nullptr) return {};
        xml.setAttribute(id, static_cast<double>(p->load()));
    }
    return xml.writeTo(fileFor(clean), {}) ? clean : juce::String();
}

bool RecPresetStore::load(const juce::String& name, juce::AudioProcessorValueTreeState& apvts) const {
    const auto xml = juce::XmlDocument::parse(fileFor(name));
    if (xml == nullptr || !xml->hasTagName(kTag)) return false;
    for (const char* id : kRecParamIds)   // every field must be there, or nothing is applied
        if (!xml->hasAttribute(id)) return false;
    for (const char* id : kRecParamIds) setPlainValue(apvts, id, static_cast<float>(xml->getDoubleAttribute(id)));
    return true;
}

bool RecPresetStore::remove(const juce::String& name) const {
    const auto f = fileFor(name);
    return f.existsAsFile() && f.deleteFile();
}

}  // namespace potlab
