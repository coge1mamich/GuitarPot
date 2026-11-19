// potlab_snapshot <out.png> [--scale 0.75..2.0] [--gear] [--gear-tab N] [--skin N] [--signal] [--set id=plainValue]... [--edit id=plainValue]... [--hover x,y]
// Creates the processor, applies the --set values, builds the editor at base size x scale and writes a PNG.

#include <cstdio>

#include <juce_audio_utils/juce_audio_utils.h>

#include "plugin/PluginEditor.h"
#include "plugin/gui/GearOverlay.h"
#include "plugin/gui/Help.h"
#include "plugin/gui/PotLabLookAndFeel.h"
#include "plugin/PluginProcessor.h"

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI juceInit;

    juce::String outPath;
    double scale = 1.0;
    int skin = 0;         // gui::SkinId: 0 = LP Special TV Yellow, 1 = Strat Sunburst
    bool gear = false;    // open the gear screen over the editor
    int gearTab = 0;      // which gear tab to show (0 Settings, 1 History, 2 Release notes, 3 Updates, 4 About)
    juce::Point<int> hover { -1, -1 };   // --hover x,y: draw the hover help of the component there (editor pixels)
    bool signal = false;   // feed one block of a -18 dBFS-RMS sine so the meters show something
    std::vector<std::pair<juce::String, double>> sets, setsB, edits;   // edits: like sets, but as a UI gesture (they appear in the history)   // setsB: --ab-b, applied to slot B only

    for (int i = 1; i < argc; ++i) {
        const juce::String a(argv[i]);
        if (a == "--scale" && i + 1 < argc) {
            scale = juce::String(argv[++i]).getDoubleValue();
        } else if (a == "--skin" && i + 1 < argc) {
            skin = juce::String(argv[++i]).getIntValue();
        } else if (a == "--gear") {
            gear = true;
        } else if (a == "--gear-tab" && i + 1 < argc) {
            gear = true;
            gearTab = juce::String(argv[++i]).getIntValue();
        } else if (a == "--signal") {
            signal = true;
        } else if (a == "--set" && i + 1 < argc) {
            const juce::String kv(argv[++i]);
            const int eq = kv.indexOfChar('=');
            if (eq <= 0) { std::fprintf(stderr, "bad --set (want id=value): %s\n", kv.toRawUTF8()); return 2; }
            sets.emplace_back(kv.substring(0, eq), kv.substring(eq + 1).getDoubleValue());
        } else if (a == "--hover" && i + 1 < argc) {
            const juce::String v(argv[++i]);
            hover = { v.upToFirstOccurrenceOf(",", false, false).getIntValue(), v.fromFirstOccurrenceOf(",", false, false).getIntValue() };
        } else if (a == "--edit" && i + 1 < argc) {
            const juce::String kv(argv[++i]);
            const int eq = kv.indexOfChar('=');
            if (eq <= 0) { std::fprintf(stderr, "bad --edit (want id=value): %s\n", kv.toRawUTF8()); return 2; }
            edits.emplace_back(kv.substring(0, eq), kv.substring(eq + 1).getDoubleValue());
        } else if (a == "--ab-b" && i + 1 < argc) {
            const juce::String kv(argv[++i]);
            const int eq = kv.indexOfChar('=');
            if (eq <= 0) { std::fprintf(stderr, "bad --ab-b (want id=value): %s\n", kv.toRawUTF8()); return 2; }
            setsB.emplace_back(kv.substring(0, eq), kv.substring(eq + 1).getDoubleValue());
        } else if (!a.startsWith("--") && outPath.isEmpty()) {
            outPath = a;
        } else {
            std::fprintf(stderr, "unknown argument: %s\n", a.toRawUTF8());
            return 2;
        }
    }
    if (outPath.isEmpty() || scale < 0.75 || scale > 2.0) {
        std::fprintf(stderr, "usage: potlab_snapshot <out.png> [--scale 0.75..2.0] [--set id=plainValue]... [--ab-b id=plainValue]...\n");
        return 2;
    }

    potlab::PotLabProcessor processor;
    if (auto* g = processor.apvts.getParameter(potlab::ids::guitar)) g->setValueNotifyingHost(g->convertTo0to1(static_cast<float>(skin)));
    processor.skinSettings.sync();
    for (const auto& [id, value] : sets) {
        auto* p = processor.apvts.getParameter(id);
        if (p == nullptr) { std::fprintf(stderr, "unknown parameter: %s\n", id.toRawUTF8()); return 2; }
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(value)));
    }
    processor.skinSettings.sync();   // a --set circuit=1 loads the rhythm set

    for (const auto& [id, value] : edits) {
        if (auto* p = processor.apvts.getParameter(id)) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(value)));
            p->endChangeGesture();
        }
    }

    if (!setsB.empty()) {   // build slot B: switch to B, apply, switch back to A
        processor.ab.switchTo(potlab::ABState::Slot::B);
        for (const auto& [id, value] : setsB) {
            auto* p = processor.apvts.getParameter(id);
            if (p == nullptr) { std::fprintf(stderr, "unknown parameter: %s\n", id.toRawUTF8()); return 2; }
            p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(value)));
        }
        processor.ab.switchTo(potlab::ABState::Slot::A);
    }

    if (signal) {
        constexpr double fs = 48000.0;
        constexpr int n = 48000;   // 1 s: the 300 ms RMS settles
        processor.prepareToPlay(fs, n);
        juce::AudioBuffer<float> buf(2, n);
        const float amp = std::pow(10.0f, -18.0f / 20.0f) * std::sqrt(2.0f);   // sine RMS = -18 dBFS
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
                buf.setSample(c, i, amp * std::sin(juce::MathConstants<float>::twoPi * 1000.0f * static_cast<float>(i) / static_cast<float>(fs)));
        juce::MidiBuffer midi;
        processor.processBlock(buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    editor->setSize(juce::roundToInt(potlab::gui::kBaseWidth * scale), juce::roundToInt(potlab::gui::kBaseHeight * scale));

    if (auto* e = dynamic_cast<potlab::PotLabEditor*>(editor.get())) { if (gear) e->setGearVisible(true); e->refreshGraphNow(); }
    if (gear && gearTab > 0) {   // click the wanted tab button of the gear overlay
        std::function<void(juce::Component&)> visit = [&](juce::Component& c) {
            if (auto* o = dynamic_cast<potlab::gui::GearOverlay*>(&c)) {
                int n = 0;
                for (auto* child : o->getChildren())
                    if (auto* b = dynamic_cast<juce::TextButton*>(child); b != nullptr && b->getProperties().contains(potlab::gui::PotLabLookAndFeel::kTabProperty) && n++ == gearTab) b->onClick();
                return;
            }
            for (auto* child : c.getChildren()) visit(*child);
        };
        visit(*editor);
    }
    juce::Image image = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.0f);
    if (hover.x >= 0) {
        editor->setVisible(true);
        auto* target = editor->getComponentAt(hover);
        std::printf("target: %s\n", target ? target->getName().toRawUTF8() : "null");
        const auto text = potlab::gui::help::find(target);
        std::printf("hover (%d,%d): %s\n", hover.x, hover.y, text.isEmpty() ? "(no help)" : text.toRawUTF8());
        if (text.isNotEmpty()) {
            auto& laf = editor->getLookAndFeel();
            const auto area = editor->getLocalBounds();
            const auto bounds = laf.getTooltipBounds(text, hover, area);
            juce::Graphics g(image);
            g.setOrigin(bounds.getPosition());
            laf.drawTooltip(g, text, bounds.getWidth(), bounds.getHeight());
        }
    }
    const juce::File file = juce::File::getCurrentWorkingDirectory().getChildFile(outPath);
    file.deleteFile();
    juce::FileOutputStream out(file);
    if (!out.openedOk() || !juce::PNGImageFormat().writeImageToStream(image, out)) {
        std::fprintf(stderr, "cannot write %s\n", file.getFullPathName().toRawUTF8());
        return 1;
    }
    std::printf("wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    editor.reset();
    return 0;
}
