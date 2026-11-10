#pragma once

// The settings panel beside the graph: "label ... value" rows bound to the APVTS (volume, tone, cable, tone cap,
// treble bleed, preset switch). Scrolls vertically inside its viewport.

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>


namespace potlab::gui {

class SettingsTabs : public juce::Component,
                     private juce::AudioProcessorValueTreeState::Listener,
                     private juce::Timer {
public:
    explicit SettingsTabs(juce::AudioProcessorValueTreeState&);
    ~SettingsTabs() override;

    void resized() override;

    static constexpr int kRowHeight = 27;
    static constexpr int kNumTabs = 1;   // the Main page only: the Adv tab moved to the gear screen
    static constexpr int kMainTab = 0;

private:
    class Row;
    class Page;

    void parameterChanged(const juce::String&, float) override { dirty_.store(true, std::memory_order_relaxed); }   // may run on the audio thread
    void timerCallback() override;
    void refreshAll();

    juce::AudioProcessorValueTreeState& apvts_;
    std::array<std::unique_ptr<Page>, kNumTabs> pages_;
    std::array<std::unique_ptr<juce::Viewport>, kNumTabs> viewports_;
    std::vector<juce::String> listened_;
    std::atomic<bool> dirty_ { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SettingsTabs)
};

}  // namespace potlab::gui
