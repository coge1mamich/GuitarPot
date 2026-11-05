// potlab_render <in.wav> <out.wav> [--skin N] [--set id=plainValue]... [--auto keyframes.txt]
// Runs a mono/stereo WAV through the plugin (stereo out). Keyframe file: lines "seconds id plainValue",
// linearly interpolated per id between its keyframes, applied every block.

#include <cstdio>
#include <map>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "plugin/PluginProcessor.h"

namespace {
struct Key { double t; double v; };

double valueAt(const std::vector<Key>& k, double t) {
    if (t <= k.front().t) return k.front().v;
    if (t >= k.back().t) return k.back().v;
    for (std::size_t i = 1; i < k.size(); ++i)
        if (t <= k[i].t) {
            const double span = k[i].t - k[i - 1].t;
            return span <= 0.0 ? k[i].v : k[i - 1].v + (k[i].v - k[i - 1].v) * (t - k[i - 1].t) / span;
        }
    return k.back().v;
}

void setPlain(potlab::PotLabProcessor& p, const juce::String& id, double v) {
    if (auto* prm = p.apvts.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1(static_cast<float>(v)));
}
}  // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::String inPath, outPath, autoPath;
    int skin = 0;
    std::vector<std::pair<juce::String, double>> sets;
    for (int i = 1; i < argc; ++i) {
        const juce::String a(argv[i]);
        if (a == "--skin" && i + 1 < argc) skin = juce::String(argv[++i]).getIntValue();
        else if (a == "--auto" && i + 1 < argc) autoPath = argv[++i];
        else if (a == "--set" && i + 1 < argc) {
            const juce::String kv(argv[++i]);
            const int eq = kv.indexOfChar('=');
            if (eq <= 0) return 2;
            sets.emplace_back(kv.substring(0, eq), kv.substring(eq + 1).getDoubleValue());
        } else if (inPath.isEmpty()) inPath = a;
        else if (outPath.isEmpty()) outPath = a;
        else return 2;
    }
    if (inPath.isEmpty() || outPath.isEmpty()) { std::fprintf(stderr, "usage: potlab_render in.wav out.wav [--skin N] [--set id=v] [--auto file]\n"); return 2; }

    std::map<juce::String, std::vector<Key>> keys;
    if (autoPath.isNotEmpty()) {
        juce::StringArray lines;
        lines.addLines(juce::File::getCurrentWorkingDirectory().getChildFile(autoPath).loadFileAsString());
        for (const auto& l : lines) {
            juce::StringArray tok = juce::StringArray::fromTokens(l.trim(), " \t", "");
            if (tok.size() != 3 || tok[0].startsWith("#")) continue;
            keys[tok[1]].push_back({ tok[0].getDoubleValue(), tok[2].getDoubleValue() });
        }
    }

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(juce::File::getCurrentWorkingDirectory().getChildFile(inPath)));
    if (!reader) { std::fprintf(stderr, "cannot read %s\n", inPath.toRawUTF8()); return 1; }
    const auto n = static_cast<int>(reader->lengthInSamples);
    const double fs = reader->sampleRate;
    juce::AudioBuffer<float> src(static_cast<int>(reader->numChannels), n);
    reader->read(&src, 0, n, 0, true, true);

    potlab::PotLabProcessor proc;
    setPlain(proc, potlab::ids::guitar, skin);
    potlab::resetPickupParams(proc.apvts, skin);
    for (const auto& [id, v] : sets) setPlain(proc, id, v);
    constexpr int block = 128;
    proc.prepareToPlay(fs, block);

    juce::AudioBuffer<float> out(2, n);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < n; pos += block) {
        const int len = std::min(block, n - pos);
        const double t = static_cast<double>(pos) / fs;
        for (const auto& [id, k] : keys) setPlain(proc, id, valueAt(k, t));
        juce::AudioBuffer<float> b(2, block);
        b.clear();
        for (int c = 0; c < 2; ++c) b.copyFrom(c, 0, src, std::min(c, src.getNumChannels() - 1), pos, len);
        proc.processBlock(b, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom(c, pos, b, c, 0, len);
    }

    const juce::File of = juce::File::getCurrentWorkingDirectory().getChildFile(outPath);
    of.deleteFile();
    std::unique_ptr<juce::FileOutputStream> os(of.createOutputStream());
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), fs, 2, 24, {}, 0));
    if (!w) return 1;
    os.release();
    w->writeFromAudioSampleBuffer(out, 0, n);
    std::printf("wrote %s (%.2f s)\n", of.getFullPathName().toRawUTF8(), n / fs);
    return 0;
}
