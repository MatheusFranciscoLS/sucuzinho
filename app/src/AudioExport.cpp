#include "AudioExport.h"

#include <vc_core/Mp3Encoder.h>

#include <algorithm>
#include <memory>

namespace audioexport {

const std::vector<FormatInfo>& formats() {
    static const std::vector<FormatInfo> v = {
        {Format::Wav16, "WAV 16 bits", "wav"},
        {Format::Wav24, "WAV 24 bits", "wav"},
        {Format::Wav32f, "WAV 32 bits float", "wav"},
        {Format::Flac, "FLAC sem perda", "flac"},
        {Format::Ogg, "OGG Vorbis 192 kbps", "ogg"},
        {Format::Mp3, "MP3 192 kbps", "mp3"},
    };
    return v;
}

const FormatInfo& info(Format f) {
    for (const auto& i : formats())
        if (i.format == f)
            return i;
    return formats().front();
}

vc::Status write(const juce::File& file, const float* x, std::int64_t n, double sr, Format f) {
    if (n <= 0 || sr <= 0)
        return vc::Status::fail("Não há áudio para exportar.");
    file.getParentDirectory().createDirectory();
    if (f == Format::Mp3) {
        return vc::encodeMp3(std::filesystem::path(file.getFullPathName().toWideCharPointer()), x, n, sr, 192);
    }
    if (file.existsAsFile() && !file.deleteFile())
        return vc::Status::fail("Não consegui substituir o arquivo (ele está aberto em outro programa?).");
    auto stream = std::make_unique<juce::FileOutputStream>(file);
    if (!stream->openedOk())
        return vc::Status::fail("Não consegui criar o arquivo nessa pasta.");
    std::unique_ptr<juce::OutputStream> os = std::move(stream);

    juce::WavAudioFormat wav;
    juce::FlacAudioFormat flac;
    juce::OggVorbisAudioFormat ogg;
    juce::AudioFormat* fmt = &wav;
    auto opts = juce::AudioFormatWriterOptions().withSampleRate(sr).withNumChannels(1);
    switch (f) {
    case Format::Wav16: opts = opts.withBitsPerSample(16); break;
    case Format::Wav24: opts = opts.withBitsPerSample(24); break;
    case Format::Wav32f:
        opts = opts.withBitsPerSample(32).withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
        break;
    case Format::Flac: fmt = &flac; opts = opts.withBitsPerSample(24); break;
    case Format::Ogg: fmt = &ogg; opts = opts.withBitsPerSample(16).withQualityOptionIndex(6); break; // 192 kbps
    case Format::Mp3: break;
    }
    auto writer = fmt->createWriterFor(os, opts);
    if (!writer) {
        file.deleteFile();
        return vc::Status::fail("Esse formato não aceita a taxa de amostragem desta gravação.");
    }
    constexpr int kChunk = 32768;
    juce::AudioBuffer<float> buf(1, kChunk);
    const bool clip = f != Format::Wav32f;
    for (std::int64_t pos = 0; pos < n; pos += kChunk) {
        const int m = static_cast<int>(std::min<std::int64_t>(kChunk, n - pos));
        float* d = buf.getWritePointer(0);
        for (int i = 0; i < m; ++i)
            d[i] = clip ? std::clamp(x[pos + i], -1.0f, 1.0f) : x[pos + i];
        if (!writer->writeFromAudioSampleBuffer(buf, 0, m)) {
            writer.reset();
            file.deleteFile();
            return vc::Status::fail("Falha ao gravar o arquivo (disco cheio?).");
        }
    }
    writer.reset(); // fecha e grava o cabeçalho
    return vc::Status::success();
}

} // namespace audioexport
