#pragma once

// GuitarPot editor: vector-drawn, laid out in base coordinates (900 x 440) and scaled uniformly.

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/gui/IoStrip.h"
#include "plugin/gui/PositionSelector.h"
#include "plugin/gui/PotKnob.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/ResponseGraph.h"
#include "plugin/gui/SettingsTabs.h"
#include "plugin/gui/Theme.h"
#include "plugin/gui/ToneSwitch.h"

namespace potlab {

class PotLabProcessor;

class PotLabEditor : public juce::AudioProcessorEditor {
public:
    explicit PotLabEditor(PotLabProcessor&);
    ~PotLabEditor() override;

    // Older states kept the skin in this property; the guitar parameter replaced it (see PotLabProcessor).
    static inline const juce::Identifier kSkinProperty { "skin" };

    void resized() override;
    void refreshGraphNow() { graph_.refreshIfDirty(); }
    void setSettingsTab(int index) { tabs_.setActiveTab(index); }   // snapshot tool: no timer ticks run

    // Base-coordinate regions (mockup J1) that Tasks 12-14 fill.
    // Graph and menu stacked on the left; the guard (switch + volume + tone) is a tall column on the right.
    static inline const juce::Rectangle<int> kGraphRegion { 86, 14, 444, 250 };
    static inline const juce::Rectangle<int> kTabsRegion { 86, 278, 444, 148 };
    static inline const juce::Rectangle<int> kInStrip { 0, 0, 72, 440 };
    static inline const juce::Rectangle<int> kOutStrip { 828, 0, 72, 440 };
    static inline const juce::Rectangle<int> kGuardRegion { 544, 8, 270, 424 };

private:
    void layoutTone();
    int gretschKnobShift_ = 0;
    struct Canvas;   // base-size drawing surface, scaled by a transform
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void applyGuitar(int guitar);   // skin, layout of the controls

    juce::AudioProcessorValueTreeState& apvts_;
    gui::PotLabLookAndFeel lookAndFeel_;
    std::unique_ptr<Canvas> canvas_;
    gui::PositionSelector selector_;
    gui::PotKnob volume_ { "Volume" }, tone_ { "Master Tone" };
    SliderAttachment volumeAttachment_, toneAttachment_;
    // Pull-up (full up, bypass): double-clicking a knob toggles its parameter; the watchers mirror it onto the knob.
    juce::ParameterAttachment volumeUpWatch_, toneUpWatch_;
    bool volumeUp_ = false, toneUp_ = false;
    juce::ParameterAttachment potOnlyWatch_;   // "Pot only": the pickups are damped, so the selector is drawn faded
    juce::ParameterAttachment guitarWatch_;   // the guitar is the skin: stepping the skin sets the parameter
    gui::ToneSwitch toneSwitch_;              // Gretsch only
    gui::ResponseGraph graph_;
    gui::SettingsTabs tabs_;
    gui::IoStrip inStrip_, outStrip_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PotLabEditor)
};

}  // namespace potlab
