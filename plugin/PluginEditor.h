#pragma once

// Temporary editor: JUCE's generic parameter editor until the GUI tasks.

#include <juce_audio_processors/juce_audio_processors.h>

namespace potlab {

class PotLabProcessor;

class PotLabEditor : public juce::GenericAudioProcessorEditor {
public:
    explicit PotLabEditor(PotLabProcessor&);

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PotLabEditor)
};

}  // namespace potlab
