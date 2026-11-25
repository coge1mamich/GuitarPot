#pragma once

// The gear screen's Settings tab: the selected skin's pickups (3x3 grid), wiring parts and the global items that used to
// live on the Adv tab, with per-value, per-guitar and all-guitar resets. Values that differ from the factory are drawn
// in the accent colour.

#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

namespace potlab {
class PotLabProcessor;
}

namespace potlab::gui {

class GearSettingsPage : public juce::Component, private juce::Timer {
public:
    explicit GearSettingsPage(PotLabProcessor&);
    ~GearSettingsPage() override;

    void resized() override;
    void paint(juce::Graphics&) override;
    void visibilityChanged() override;
    void refresh();   // re-targets the double-click values and the edited colouring (also runs on a timer)

private:
    class Cell;   // a number box: drag, double-click = factory value, right-click = type
    struct Field {
        const char* id;
        Cell* cell;
    };

    void timerCallback() override { refresh(); }
    Cell& addCell(const char* id, int unitKind);   // unitKind: 0 plain, 1 kOhm-typed, 2 pF-typed, 3 nF-typed, 4 MOhm-typed
    juce::ComboBox& addCombo(const char* id);
    void confirmReset(bool all);

    PotLabProcessor& processor_;
    std::vector<std::unique_ptr<Cell>> cells_;
    std::vector<std::unique_ptr<juce::ComboBox>> combos_;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments_;
    std::vector<const char*> comboIds_;
    juce::TextButton bleedButton_ { "Off" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bleedAttachment_;
    juce::TextButton resetThis_ { "Reset this guitar" }, resetAll_ { "Reset all guitars" };
    int shownSkin_ = -1, shownSet_ = -1, shownCapType_ = -1;
    uint32_t labelMask_ = 0;
};

}  // namespace potlab::gui
