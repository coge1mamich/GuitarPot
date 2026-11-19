#pragma once

// GuitarPot editor: vector-drawn, laid out in base coordinates (900 x 440) and scaled uniformly.

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/gui/Help.h"
#include "plugin/gui/IoStrip.h"
#include "plugin/gui/JazzmasterPlate.h"
#include "plugin/gui/PositionSelector.h"
#include "plugin/gui/PotKnob.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/ResponseGraph.h"
#include "plugin/gui/GearOverlay.h"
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
    bool keyPressed(const juce::KeyPress&) override;   // Cmd/Ctrl+Z = undo, +Shift = redo
    void setGearVisible(bool);   // the gear screen (also used by the snapshot tool)
    bool isGearVisible() const { return gearOverlay_ != nullptr; }
    void refreshGraphNow() { graph_.refreshIfDirty(); }

    // Base-coordinate regions (mockup J1) that Tasks 12-14 fill.
    // Graph and menu stacked on the left; the guard (switch + volume + tone) is a tall column on the right.
    static inline const juce::Rectangle<int> kGraphRegion { 86, 192, 522, 234 };
    static inline const juce::Rectangle<int> kTabsRegion { 256, 14, 352, 166 };
    static inline const juce::Rectangle<int> kInStrip { 0, 0, 72, 440 };
    static inline const juce::Rectangle<int> kOutStrip { 828, 0, 72, 440 };
    static inline const juce::Rectangle<int> kGuardRegion { 616, 8, 198, 424 };
    static inline const juce::Rectangle<int> kSelectorRegion { 86, 14, 178, 148 };

private:
    void layoutTone();
    void setHelpTexts();
    int gretschKnobShift_ = 0;
    struct Canvas;   // base-size drawing surface, scaled by a transform
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    void applyGuitar(int guitar);
    void updateSelectorState();   // faded and locked in "Pot only" and in the Jazzmaster's rhythm circuit
    void stepSkin(int delta);       // the skin arrows (main screen and gear screen)   // skin, layout of the controls

    PotLabProcessor& processor_;
    juce::AudioProcessorValueTreeState& apvts_;
    gui::PotLabLookAndFeel lookAndFeel_;
    std::unique_ptr<Canvas> canvas_;
    gui::PositionSelector selector_;
    gui::PotKnob volume_ { "Volume" }, tone_ { "Tone" };
    SliderAttachment volumeAttachment_, toneAttachment_;
    // Pull-up (full up, bypass): double-clicking a knob toggles its parameter; the watchers mirror it onto the knob.
    juce::ParameterAttachment volumeUpWatch_, toneUpWatch_;
    bool volumeUp_ = false, toneUp_ = false;
    juce::ParameterAttachment potOnlyWatch_;   // "Pot only": the pickups are damped, so the selector is drawn faded
    juce::ParameterAttachment guitarWatch_;   // the guitar is the skin: stepping the skin sets the parameter
    juce::ParameterAttachment cableWatch_;    // the cable bypass: the cable drawing under the selector fades with it
    juce::ParameterAttachment circuitWatch_;  // the Jazzmaster in rhythm: the selector is fixed to the neck and faded
    gui::ToneSwitch toneSwitch_;              // Gretsch only
    gui::JazzmasterPlate plate_;              // Jazzmaster only: circuit switch and the volume / tone wheels
    gui::ResponseGraph graph_;
    gui::SettingsTabs tabs_;
    gui::GearButton gearButton_;
    std::unique_ptr<gui::GearOverlay> gearOverlay_;
    gui::IoStrip inStrip_, outStrip_;
    std::unique_ptr<gui::help::TooltipWindow> tooltip_;   // the hover help; declared last so it goes first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PotLabEditor)
};

}  // namespace potlab
