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

namespace potlab {

class PotLabProcessor;

class PotLabEditor : public juce::AudioProcessorEditor, private juce::ValueTree::Listener {
public:
    explicit PotLabEditor(PotLabProcessor&);
    ~PotLabEditor() override;

    // Plugin-state property holding the chosen gui::SkinId (an int; absent = LP Special).
    static inline const juce::Identifier kSkinProperty { "skin" };

    void resized() override;
    void refreshGraphNow() { graph_.refreshIfDirty(); }
    void setSettingsTab(int index) { tabs_.setActiveTab(index); }   // snapshot tool: no timer ticks run

    // Base-coordinate regions (mockup J1) that Tasks 12-14 fill.
    static inline const juce::Rectangle<int> kGraphRegion { 86, 284, 442, 142 };
    static inline const juce::Rectangle<int> kTabsRegion { 542, 284, 272, 142 };
    static inline const juce::Rectangle<int> kInStrip { 0, 0, 72, 440 };
    static inline const juce::Rectangle<int> kOutStrip { 828, 0, 72, 440 };
    static inline const juce::Rectangle<int> kGuardRegion { 86, 14, 728, 256 };

private:
    struct Canvas;   // base-size drawing surface, scaled by a transform
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    gui::SkinId storedSkin() const;

    juce::AudioProcessorValueTreeState& apvts_;
    gui::PotLabLookAndFeel lookAndFeel_;
    std::unique_ptr<Canvas> canvas_;
    gui::PositionSelector selector_;
    gui::PotKnob volume_ { "Volume" }, tone_ { "Master Tone" };
    SliderAttachment volumeAttachment_, toneAttachment_;
    // Pull-up (full up, bypass): double-clicking a knob toggles its parameter; the watchers mirror it onto the knob.
    juce::ParameterAttachment volumeUpWatch_, toneUpWatch_;
    bool volumeUp_ = false, toneUp_ = false;
    // Dim the Master Tone knob while no tone network is active (position 1, Vintage wiring).
    juce::ParameterAttachment positionWatch_, wiringWatch_;
    int position_ = 3, wiring_ = 0;
    void updateToneDimming();
    gui::ResponseGraph graph_;
    gui::SettingsTabs tabs_;
    gui::IoStrip inStrip_, outStrip_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PotLabEditor)
};

}  // namespace potlab
