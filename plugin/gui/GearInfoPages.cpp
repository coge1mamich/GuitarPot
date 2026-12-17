#include "plugin/gui/GearInfoPages.h"

#include <thread>

#include "plugin/gui/Help.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/gui/Theme.h"

#ifndef JucePlugin_VersionString
#define JucePlugin_VersionString "unknown"
#endif

namespace potlab::gui {

namespace {
const char* const kAbout =
    "Recreates, after the fact, how the volume pot, tone pot, wiring and tone capacitor of a guitar change a DI "
    "recording, using a circuit-level model.";

const char* const kHowTo =
    "Put it at the very start of the chain on a DI-recorded track, before the amp sim.\n"
    "Even at 10/10, the model applies the selected guitar's pickup resonance, pot and cable load (all bypasses on = flat).\n"
    "Double-click a Volume or Tone knob to pull it up (disconnects the pot/tone circuit with no load while keeping the knob position); "
    "double-click again to go back. Cmd (Ctrl) + click or Option (Alt) + double-click resets a knob to its default.\n"
    "The gear screen holds each guitar's pickups and wiring, and these notes.";

const char* const kLicense =
    "GPLv3 (see LICENSE in the repository). Built with JUCE under its GPL licence. Not affiliated with any guitar maker.";

struct ReleaseEntry {
    const char* version;
    const char* date;
    const char* notes;
};

// Newest first. Keep one entry per released version; edit this table when you cut a release.
const ReleaseEntry kReleases[] {
    { "0.1.0", "2026-12-13",
      "First public release (AU / VST3 / Standalone, macOS universal).\n"
      "- Six guitar skins: LP Special, Les Paul, Stratocaster, Telecaster, Gretsch and Jazzmaster.\n"
      "- Jazzmaster has a lead / rhythm circuit with the rhythm plate (slide switch and two thumbwheels).\n"
      "- Each skin keeps its own pickups and wiring (pots, tone capacitor, treble bleed); factory values and per-guitar / all-guitar resets.\n"
      "- Circuit color (Off / Subtle / Vintage, Settings > Global): a light 1x ADAA1 non-linearity that follows the capacitor type, "
      "pickup, tone setting, treble bleed and the Gretsch tone switch. Zero latency, low CPU.\n"
      "- Pot only mode takes the pickup out of the picture; Natural keeps the real pickup.\n"
      "- Cable length and capacitance, A/B comparison, response graph and factory presets.\n"
      "- Pull-up (full-up / bypass) on the Volume and Tone knobs.\n"
      "- Undo / Redo (buttons on the graph, Cmd/Ctrl+Z) with an operation log on the History tab.\n"
      "- Hover help in Japanese on every control.\n"
      "- Gear screen with Settings, History, Release notes, Updates and About." }
};
}  // namespace

InfoTextPage::InfoTextPage() {
    editor_.setMultiLine(true, true);
    editor_.setReadOnly(true);
    editor_.setCaretVisible(false);
    editor_.setScrollbarsShown(true);
    editor_.setPopupMenuEnabled(false);
    editor_.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    editor_.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    editor_.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    editor_.setColour(juce::TextEditor::textColourId, theme::text);
    editor_.setBorder(juce::BorderSize<int>(4, 4, 4, 4));
    addAndMakeVisible(editor_);
}

void InfoTextPage::resized() {
    auto area = getLocalBounds().reduced(14, 6);
    extraArea_ = area.removeFromBottom(extraHeight_);
    editor_.setBounds(area);
}

void InfoTextPage::addBlock(const juce::String& heading, const juce::String& text) {
    editor_.moveCaretToEnd();
    if (editor_.getTotalNumChars() > 0) editor_.insertTextAtCaret("\n");
    editor_.setFont(PotLabLookAndFeel::sansFont(13.0f, juce::Font::bold));
    editor_.insertTextAtCaret(heading + "\n");
    editor_.setFont(PotLabLookAndFeel::sansFont(12.0f));
    editor_.insertTextAtCaret(text + "\n");
}

void InfoTextPage::setBody(const juce::String& heading, const juce::String& text) {
    editor_.clear();
    addBlock(heading, text);
    editor_.moveCaretToTop(false);
}

AboutPage::AboutPage() : github_("github.com/coge1mamich/GuitarPot", juce::URL(kRepoUrl)) {
    extraHeight_ = 28;
    github_.setFont(PotLabLookAndFeel::sansFont(12.0f), false);
    github_.setColour(juce::HyperlinkButton::textColourId, theme::accent);
    help::set(github_, "about.github");
    addAndMakeVisible(github_);

    const juce::String version(JucePlugin_VersionString);
    addBlock("GuitarPot " + version, kAbout);
    addBlock("Build", "Version " + version + ", built " + juce::String(__DATE__) + " (VST3 / AU / Standalone).");
    addBlock("Author", "Kotaro Yoshie");
    addBlock("How to use", kHowTo);
    addBlock("License", kLicense);
    editor_.moveCaretToTop(false);
}

void AboutPage::resized() {
    InfoTextPage::resized();
    github_.setBounds(extraArea_.withTrimmedLeft(4).withWidth(260));
}

ReleaseNotesPage::ReleaseNotesPage() {
    for (const auto& r : kReleases) addBlock(juce::String("Version ") + r.version + "  -  " + r.date, r.notes);
    editor_.moveCaretToTop(false);
}

UpdatesPage::UpdatesPage() {
    again_.onClick = [this] { startCheck(); };
    open_.onClick = [this] {
        const auto url = juce::URL(result_.url);
        if (url.isWellFormed()) url.launchInDefaultBrowser();
    };
    open_.setVisible(false);
    help::set(again_, "updates.again");
    addAndMakeVisible(again_);
    addChildComponent(open_);
}

void UpdatesPage::visibilityChanged() {
    if (isVisible() && !everChecked_) startCheck();   // once per opening of the gear screen, then only on request
}

void UpdatesPage::startCheck() {
    if (checking_) return;
    everChecked_ = true;
    checking_ = true;
    open_.setVisible(false);
    again_.setEnabled(false);
    repaint();
    std::thread([safe = juce::Component::SafePointer<UpdatesPage>(this)] {
        const auto json = fetchLatestReleaseJson(4000);
        juce::MessageManager::callAsync([safe, json] {
            if (safe != nullptr) safe->showResult(evaluateLatestRelease(JucePlugin_VersionString, json));
        });
    }).detach();
}

void UpdatesPage::showResult(const UpdateResult& r) {
    result_ = r;
    checking_ = false;
    again_.setEnabled(true);
    open_.setVisible(r.status == UpdateStatus::Available);
    repaint();
}

void UpdatesPage::resized() {
    auto row = getLocalBounds().reduced(18, 0).withTrimmedTop(96).removeFromTop(28);
    again_.setBounds(row.removeFromLeft(120));
    row.removeFromLeft(10);
    open_.setBounds(row.removeFromLeft(170));
}

void UpdatesPage::paint(juce::Graphics& g) {
    const juce::String current(JucePlugin_VersionString);
    juce::String headline, detail;
    auto colour = theme::text;
    if (checking_) {
        headline = "Checking for updates...";
    } else if (!everChecked_) {
        headline = "Not checked yet";
    } else if (result_.status == UpdateStatus::Available) {
        headline = "A new version is available: " + result_.latest;
        detail = "You are using " + current + ".";
        colour = theme::accent;
    } else if (result_.status == UpdateStatus::UpToDate) {
        headline = "You are up to date";
        detail = "GuitarPot " + current + " is the latest release (" + result_.latest + ").";
    } else {
        headline = "Could not check for updates";
        detail = "No release information could be read (offline, or no public release yet). You are using " + current + ".";
        colour = theme::dim;
    }
    auto area = getLocalBounds().reduced(18, 12);
    g.setColour(colour);
    g.setFont(PotLabLookAndFeel::sansFont(15.0f, juce::Font::bold));
    g.drawText(headline, area.removeFromTop(28), juce::Justification::centredLeft, true);
    g.setColour(theme::dim);
    g.setFont(PotLabLookAndFeel::sansFont(12.0f));
    g.drawFittedText(detail, area.removeFromTop(48), juce::Justification::topLeft, 3);
    g.drawFittedText("The check asks GitHub for the latest release when this tab opens. Nothing about you or your session is sent.",
                     getLocalBounds().reduced(18, 12).removeFromBottom(40), juce::Justification::bottomLeft, 2);
}

}  // namespace potlab::gui
