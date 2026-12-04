#include "SelfTest.h"
#include "AudioExport.h"

#include <cmath>

void runExportSelfTest(const juce::File& dir) {
    dir.createDirectory();
    juce::String report;
    constexpr double sr = 48000.0;
    std::vector<float> tone(static_cast<std::size_t>(sr * 2.0));
    for (std::size_t i = 0; i < tone.size(); ++i)
        tone[i] = 0.5f * std::sin(2.0f * 3.14159265f * 440.0f * static_cast<float>(i) / static_cast<float>(sr));

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    for (const auto& f : audioexport::formats()) {
        const auto file = dir.getChildFile(juce::String("autoteste_") + juce::String(static_cast<int>(f.format)) + "." + f.ext);
        const auto st = audioexport::write(file, tone.data(), static_cast<std::int64_t>(tone.size()), sr, f.format);
        report << f.label << ": ";
        if (!st) {
            report << "ERRO ao gravar: " << juce::String::fromUTF8(st.message.c_str()) << "\n";
            continue;
        }
        std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(file));
        if (!r) {
            report << "gravou " << file.getSize() << " bytes, mas NAO conseguiu ler de volta\n";
            continue;
        }
        // pico do trecho central para provar que ha audio de verdade
        juce::AudioBuffer<float> b(static_cast<int>(std::max(1u, r->numChannels)), 4800);
        r->read(&b, 0, 4800, static_cast<juce::int64>(r->lengthInSamples / 2), true, true);
        report << file.getSize() << " bytes, " << juce::String(static_cast<double>(r->lengthInSamples) / r->sampleRate, 3) << " s, "
               << juce::String(r->sampleRate, 0) << " Hz, " << static_cast<int>(r->numChannels) << " canal(is), pico "
               << juce::String(b.getMagnitude(0, 4800), 3) << "\n";
    }
    dir.getChildFile("resultado.txt").replaceWithText(report);
}
