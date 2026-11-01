// potlab_snapshot <out.png> [--scale 1.0|2.0] [--tab N] [--set id=plainValue]...
// Creates the processor, applies the --set values, builds the editor at base size x scale and writes a PNG.

#include <cstdio>

#include <juce_audio_utils/juce_audio_utils.h>

#include "plugin/PluginEditor.h"
#include "plugin/PluginProcessor.h"

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI juceInit;

    juce::String outPath;
    double scale = 1.0;
    int tab = 0;
    std::vector<std::pair<juce::String, double>> sets, setsB;   // setsB: --ab-b, applied to slot B only

    for (int i = 1; i < argc; ++i) {
        const juce::String a(argv[i]);
        if (a == "--scale" && i + 1 < argc) {
            scale = juce::String(argv[++i]).getDoubleValue();
        } else if (a == "--tab" && i + 1 < argc) {
            tab = juce::String(argv[++i]).getIntValue();
        } else if (a == "--set" && i + 1 < argc) {
            const juce::String kv(argv[++i]);
            const int eq = kv.indexOfChar('=');
            if (eq <= 0) { std::fprintf(stderr, "bad --set (want id=value): %s\n", kv.toRawUTF8()); return 2; }
            sets.emplace_back(kv.substring(0, eq), kv.substring(eq + 1).getDoubleValue());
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
        std::fprintf(stderr, "usage: potlab_snapshot <out.png> [--scale 0.75..2.0] [--tab N] [--set id=plainValue]... [--ab-b id=plainValue]...\n");
        return 2;
    }

    potlab::PotLabProcessor processor;
    for (const auto& [id, value] : sets) {
        auto* p = processor.apvts.getParameter(id);
        if (p == nullptr) { std::fprintf(stderr, "unknown parameter: %s\n", id.toRawUTF8()); return 2; }
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(value)));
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

    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    editor->setSize(juce::roundToInt(potlab::gui::kBaseWidth * scale), juce::roundToInt(potlab::gui::kBaseHeight * scale));

    if (auto* e = dynamic_cast<potlab::PotLabEditor*>(editor.get())) { e->setSettingsTab(tab); e->refreshGraphNow(); }
    const juce::Image image = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.0f);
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
