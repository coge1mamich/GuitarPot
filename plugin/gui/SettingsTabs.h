#pragma once

// Right-hand lower panel: five tabs (Main / Wiring / Parts / Rec / Adv) of "label ... value" rows bound
// to the APVTS (spec 5.3 - 5.5, 6.2). Each tab scrolls vertically inside its viewport.

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "plugin/RecPresets.h"

namespace potlab::gui {

class SettingsTabs : public juce::Component,
                     private juce::AudioProcessorValueTreeState::Listener,
                     private juce::Timer {
public:
    explicit SettingsTabs(juce::AudioProcessorValueTreeState&);
    ~SettingsTabs() override;

    void setActiveTab(int index);
    int getActiveTab() const { return active_; }

    void resized() override;
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;

    static constexpr int kTabHeight = 25;
    static constexpr int kRowHeight = 22;
    static constexpr int kNumTabs = 5;
    static constexpr int kMainTab = 0, kWiringTab = 1, kPartsTab = 2, kRecTab = 3, kAdvTab = 4;

private:
    class Row;
    class Page;

    void parameterChanged(const juce::String&, float) override { dirty_.store(true, std::memory_order_relaxed); }   // may run on the audio thread
    void timerCallback() override;
    void refreshAll();

    juce::AudioProcessorValueTreeState& apvts_;
    RecPresetStore recPresets_;   // before pages_: the Rec tab's preset row points at it
    std::array<juce::TextButton, kNumTabs> tabButtons_;
    std::array<std::unique_ptr<Page>, kNumTabs> pages_;
    std::array<std::unique_ptr<juce::Viewport>, kNumTabs> viewports_;
    std::vector<juce::String> listened_;
    int active_ = 0;
    bool pickupsEdited_ = false;   // any pickup value differs from the chosen guitar's
    std::atomic<bool> dirty_ { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SettingsTabs)
};

}  // namespace potlab::gui
