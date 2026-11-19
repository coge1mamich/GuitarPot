#pragma once

// The gear screen: an overlay over the whole editor (base coordinates), with a tab column (Settings / Release notes /
// Updates / About; History is the second tab), the skin arrows and a close button.

#include <functional>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/gui/GearHistoryPage.h"
#include "plugin/gui/GearInfoPages.h"
#include "plugin/gui/GearSettingsPage.h"

namespace potlab {
class PotLabProcessor;
}

namespace potlab::gui {

// The gear icon that opens the overlay.
class GearButton : public juce::Button {
public:
    GearButton() : juce::Button("Settings") { setTooltip("Settings"); }
    void paintButton(juce::Graphics&, bool isOver, bool isDown) override;
};

class GearOverlay : public juce::Component {
public:
    // onStep(+1 / -1): the skin arrows; onClose: the close button.
    GearOverlay(PotLabProcessor&, std::function<void(int)> onStep, std::function<void()> onClose);

    void resized() override;
    void paint(juce::Graphics&) override;

    static constexpr int kTabCount = 5;

private:
    void showTab(int index);

    PotLabProcessor& processor_;
    juce::ParameterAttachment skinWatch_;   // the skin name in the header follows the guitar parameter
    std::array<juce::TextButton, kTabCount> tabButtons_;
    juce::TextButton prev_ { "<" }, next_ { ">" }, close_ { "x" };
    GearSettingsPage settings_;
    GearHistoryPage history_;
    ReleaseNotesPage releaseNotes_;
    UpdatesPage updates_;
    AboutPage about_;
    int active_ = 0;
    juce::Rectangle<int> panel_;
};

}  // namespace potlab::gui
