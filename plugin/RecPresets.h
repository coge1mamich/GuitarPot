#pragma once

// User presets for the Rec tab: the recording conditions (guitar pots, tone cap, cable, interface input Z) saved
// under a name, one small XML file each, so the same studio setup can be recalled in any project.

#include <array>

#include <juce_audio_processors/juce_audio_processors.h>

namespace potlab {

extern const std::array<const char*, 6> kRecParamIds;   // the parameters a preset holds (spec 5.4)

class RecPresetStore {
public:
    explicit RecPresetStore(juce::File directory = defaultDirectory());

    static juce::File defaultDirectory();   // <user app data>/GuitarPot/RecPresets

    juce::StringArray names() const;   // sorted
    // `name` is made safe for a file name first; returns the name actually used, empty on failure (e.g. a blank name).
    juce::String save(const juce::String& name, juce::AudioProcessorValueTreeState&) const;
    bool load(const juce::String& name, juce::AudioProcessorValueTreeState&) const;
    bool remove(const juce::String& name) const;

private:
    juce::File fileFor(const juce::String& name) const;
    juce::File dir_;
};

}  // namespace potlab
