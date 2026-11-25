#pragma once

// The gear screen's information tabs: About, Release notes and Updates.

#include <atomic>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/UpdateCheck.h"

namespace potlab::gui {

// A read-only, scrollable text page in the plugin's colours.
class InfoTextPage : public juce::Component {
public:
    InfoTextPage();
    void resized() override;

protected:
    void setBody(const juce::String& heading, const juce::String& text);   // heading in bold, then the text
    void addBlock(const juce::String& heading, const juce::String& text);  // appended below
    juce::TextEditor editor_;
    juce::Rectangle<int> extraArea_;   // the strip under the text for subclasses' buttons (empty when none)
    int extraHeight_ = 0;
};

class AboutPage : public InfoTextPage {
public:
    AboutPage();
    void resized() override;

private:
    juce::HyperlinkButton github_;
};

class ReleaseNotesPage : public InfoTextPage {
public:
    ReleaseNotesPage();
};

// Checks GitHub's latest release when the tab is shown (and on "Check again"), on a detached worker thread
// so closing the tab or plugin window never blocks the DAW UI thread.
class UpdatesPage : public juce::Component {
public:
    UpdatesPage();
    ~UpdatesPage() override = default;

    void resized() override;
    void paint(juce::Graphics&) override;
    void visibilityChanged() override;

private:
    void startCheck();
    void showResult(const UpdateResult&);

    juce::TextButton again_ { "Check again" }, open_ { "Open the release page" };
    UpdateResult result_;
    bool checking_ = false, everChecked_ = false;
};

}  // namespace potlab::gui
