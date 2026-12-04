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

// ---- gravação longa -------------------------------------------------------------------------------------------------
#include "AudioEngine.h"

#define NOMINMAX
#include <windows.h>
#include <psapi.h>

namespace {
std::size_t workingSetBytes() {
    PROCESS_MEMORY_COUNTERS pmc{};
    pmc.cb = sizeof(pmc);
    return GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)) ? pmc.WorkingSetSize : 0;
}
} // namespace

LongRecordingSelfTest::LongRecordingSelfTest(AudioEngine& engine, double minutes, const juce::File& report, std::function<void()> done)
    : e_(engine), seconds_(minutes * 60.0), report_(report), done_(std::move(done)) {
    report_.replaceWithText(juce::String::fromUTF8("Autoteste de gravação longa: ") + juce::String(minutes, 1) + " min\nInício: " + juce::Time::getCurrentTime().toString(true, true) + "\n");
    tStart_ = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    startTimer(50);
}

LongRecordingSelfTest::~LongRecordingSelfTest() { stopTimer(); }

void LongRecordingSelfTest::drain() {
    std::vector<float> tmp(16384);
    for (;;) {
        const auto n = e_.recordBuffer().read(tmp.data(), tmp.size(), &lost_);
        if (n == 0)
            break;
        for (std::size_t i = 0; i < n; ++i)
            peak_ = std::max(peak_, std::abs(tmp[i]));
        all_.insert(all_.end(), tmp.begin(), tmp.begin() + static_cast<std::ptrdiff_t>(n));
        if (raw_)
            raw_->write(tmp.data(), n * sizeof(float));
        frames_ += n;
    }
    if (raw_)
        raw_->flush();
    peakMem_ = std::max(peakMem_, workingSetBytes());
}

void LongRecordingSelfTest::finish(const juce::String& verdict) {
    stopTimer();
    e_.stopLongRecording();
    drain();
    const double wall = juce::Time::getMillisecondCounterHiRes() / 1000.0 - t0_;
    const double got = rate_ > 0 ? static_cast<double>(frames_) / rate_ : 0.0;
    juce::String r = report_.loadFileAsString();
    r << "Fim: " << juce::Time::getCurrentTime().toString(true, true) << "\n"
      << "Veredito: " << verdict << "\n"
      << "Taxa: " << juce::String(rate_, 0) << " Hz\n"
      << "Tempo real medido: " << juce::String(wall, 2) << " s\n"
      << "Áudio recebido: " << juce::String(got, 2) << " s (" << juce::String(static_cast<juce::int64>(frames_)) << " amostras)\n"
      << "Diferença (áudio - relógio): " << juce::String(got - wall, 3) << " s\n"
      << "Amostras perdidas pela fila: " << juce::String(static_cast<juce::int64>(lost_)) << "\n"
      << "Pico do sinal: " << juce::String(juce::Decibels::gainToDecibels(std::max(peak_, 1.0e-5f)), 1) << " dBFS\n"
      << "Memória máxima do processo: " << juce::String(static_cast<double>(peakMem_) / 1048576.0, 0) << " MB\n"
      << "Arquivo de recuperação: " << juce::File::descriptionOfSizeInBytes(rawFile_.getSize()) << "\n";
    report_.replaceWithText(r);
    raw_.reset();
    rawFile_.deleteFile();
    if (done_)
        done_();
}

void LongRecordingSelfTest::timerCallback() {
    const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    if (phase_ == 0) { // espera o áudio abrir
        if (e_.status().running && e_.startLongRecording(AudioEngine::kRecOutput)) {
            rate_ = e_.sampleRate();
            rawFile_ = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("sucuzinho_autoteste_longa.f32");
            raw_ = std::make_unique<juce::FileOutputStream>(rawFile_);
            if (raw_->openedOk())
                raw_->setPosition(0), raw_->truncate();
            all_.reserve(static_cast<std::size_t>(seconds_ * rate_ * 1.02) + 1024);
            t0_ = now;
            phase_ = 1;
        } else if (now - tStart_ > 60.0) {
            finish("FALHOU: o áudio não abriu em 60 s");
        }
        return;
    }
    drain();
    if (std::abs(e_.sampleRate() - rate_) > 0.5) {
        finish("INTERROMPIDO: a taxa do dispositivo mudou");
        return;
    }
    const double el = now - t0_;
    if (el >= nextLog_) {
        report_.appendText("  " + juce::String(static_cast<int>(el / 60.0)) + " min: recebido " +
                           juce::String(static_cast<double>(frames_) / rate_, 1) + " s, perdidas " + juce::String(static_cast<juce::int64>(lost_)) +
                           ", memória " + juce::String(static_cast<double>(workingSetBytes()) / 1048576.0, 0) + " MB\n");
        nextLog_ += 300.0;
    }
    if (el >= seconds_)
        finish(lost_ == 0 ? "OK: nenhuma amostra perdida" : "ATENÇÃO: houve perdas");
}
