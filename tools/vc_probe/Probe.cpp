// vc_probe level <prefixo-do-dispositivo-de-entrada> <segundos>
//   Grava a entrada (ex.: "CABLE Output") e imprime pico/RMS em dBFS. Prova que o áudio chega do outro lado do cabo.
// vc_probe loop [repeticoes]
//   Toca cliques em "CABLE Input" e os detecta em "CABLE Output" no mesmo callback (mesmo relógio de amostras):
//   mede a latência real do caminho app -> cabo -> app que grava (o que o Discord/OBS recebem).
//   Feche o VoiceChanger antes (ele também escreve no CABLE Input).
// vc_probe bench [canais] [bloco]
//   Mede o tempo de CPU de cada efeito (e da cadeia inteira) com ruído, em blocos de áudio. Use build Release.
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_events/juce_events.h>
#include <vc_dsp/EffectChain.h>
#include <vc_dsp/LevelMeter.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <chrono>
#include <cstring>
#include <vector>

namespace {

juce::String findName(juce::AudioIODeviceType& t, bool input, const juce::String& prefix) {
    for (auto& n : t.getDeviceNames(input))
        if (n.startsWithIgnoreCase(prefix))
            return n;
    return {};
}

juce::AudioIODeviceType* wasapi(juce::AudioDeviceManager& dm) {
    for (auto* t : dm.getAvailableDeviceTypes())
        if (t->getTypeName() == "Windows Audio") {
            t->scanForDevices();
            return t;
        }
    return nullptr;
}

struct LevelCallback final : juce::AudioIODeviceCallback {
    vc::LevelMeter meter;
    void audioDeviceIOCallbackWithContext(const float* const* in, int nIn, float* const* out, int nOut, int n,
                                          const juce::AudioIODeviceCallbackContext&) override {
        meter.push(in, nIn, n);
        for (int c = 0; c < nOut; ++c)
            if (out[c] != nullptr)
                std::memset(out[c], 0, sizeof(float) * static_cast<size_t>(n));
    }
    void audioDeviceAboutToStart(juce::AudioIODevice*) override {}
    void audioDeviceStopped() override {}
};

struct LoopCallback final : juce::AudioIODeviceCallback {
    static constexpr int kMax = 256;
    std::array<int64_t, kMax> delays{};
    std::atomic<int> count{0};
    int wanted = 20;
    double sr = 48000.0;
    int64_t pos = 0, nextEmit = 0, emittedAt = -1;
    bool awaiting = false;

    void audioDeviceAboutToStart(juce::AudioIODevice* d) override {
        sr = d->getCurrentSampleRate();
        nextEmit = static_cast<int64_t>(sr * 0.5); // espera 0,5 s antes do primeiro clique
    }
    void audioDeviceStopped() override {}
    void audioDeviceIOCallbackWithContext(const float* const* in, int nIn, float* const* out, int nOut, int n,
                                          const juce::AudioIODeviceCallbackContext&) override {
        // 1) detecta o clique na entrada (CABLE Output)
        if (awaiting && nIn > 0 && in[0] != nullptr) {
            for (int i = 0; i < n; ++i) {
                if (std::abs(in[0][i]) > 0.25f) {
                    const int k = count.load();
                    if (k < kMax) {
                        delays[static_cast<size_t>(k)] = pos + i - emittedAt;
                        count.store(k + 1);
                    }
                    awaiting = false;
                    break;
                }
            }
            if (awaiting && pos + n - emittedAt > static_cast<int64_t>(sr * 0.4))
                awaiting = false; // perdido (timeout de 400 ms)
        }
        // 2) gera o clique na saída (CABLE Input): 4 amostras em 0,8
        for (int c = 0; c < nOut; ++c)
            if (out[c] != nullptr)
                std::memset(out[c], 0, sizeof(float) * static_cast<size_t>(n));
        if (!awaiting && count.load() < wanted && nextEmit >= pos && nextEmit < pos + n) {
            const int at = static_cast<int>(nextEmit - pos);
            for (int c = 0; c < nOut; ++c)
                if (out[c] != nullptr)
                    for (int i = at; i < std::min(n, at + 4); ++i)
                        out[c][i] = 0.8f;
            emittedAt = nextEmit;
            awaiting = true;
            nextEmit += static_cast<int64_t>(sr * 0.5);
        } else if (!awaiting && nextEmit < pos) {
            nextEmit = pos + static_cast<int64_t>(sr * 0.1);
        }
        pos += n;
    }
};

int runLevel(const juce::String& prefix, double seconds) {
    juce::AudioDeviceManager dm;
    auto* t = wasapi(dm);
    const auto name = t ? findName(*t, true, prefix) : juce::String();
    if (name.isEmpty()) {
        std::printf("entrada nao encontrada: %s\n", prefix.toRawUTF8());
        return 2;
    }
    juce::XmlElement xml("DEVICESETUP");
    xml.setAttribute("deviceType", "Windows Audio");
    xml.setAttribute("audioInputDeviceName", name);
    xml.setAttribute("audioOutputDeviceName", "");
    const auto err = dm.initialise(2, 0, &xml, false);
    if (err.isNotEmpty()) {
        std::printf("erro: %s\n", err.toRawUTF8());
        return 3;
    }
    LevelCallback cb;
    dm.addAudioCallback(&cb);
    float worstPeak = 0, bestRms = 0;
    const int steps = static_cast<int>(seconds * 2);
    for (int i = 0; i < steps; ++i) {
        juce::Thread::sleep(500);
        auto lv = cb.meter.read();
        worstPeak = std::max(worstPeak, lv.peak);
        bestRms = std::max(bestRms, lv.rms);
        std::printf("t=%.1fs  pico %.1f dBFS  rms %.1f dBFS\n", (i + 1) * 0.5, vc::gainToDecibels(lv.peak),
                    vc::gainToDecibels(lv.rms));
    }
    dm.removeAudioCallback(&cb);
    std::printf("RESUMO %s: maior pico %.1f dBFS, maior rms %.1f dBFS\n", name.toRawUTF8(),
                vc::gainToDecibels(worstPeak), vc::gainToDecibels(bestRms));
    return 0;
}

// Toca um tom de 1 kHz no CABLE Input (calibração do caminho do cabo: compare com `level` no CABLE Output).
struct ToneCallback final : juce::AudioIODeviceCallback {
    double sr = 48000.0, phase = 0.0;
    float amp = 0.5f;
    void audioDeviceAboutToStart(juce::AudioIODevice* d) override { sr = d->getCurrentSampleRate(); }
    void audioDeviceStopped() override {}
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* out, int nOut, int n,
                                          const juce::AudioIODeviceCallbackContext&) override {
        for (int i = 0; i < n; ++i) {
            const float v = amp * static_cast<float>(std::sin(phase));
            phase += 2.0 * 3.14159265358979 * 1000.0 / sr;
            for (int c = 0; c < nOut; ++c)
                if (out[c] != nullptr)
                    out[c][i] = v;
        }
    }
};

int runTone(double seconds, float amp) {
    juce::AudioDeviceManager dm;
    auto* t = wasapi(dm);
    const auto outName = t ? findName(*t, false, "CABLE Input") : juce::String();
    if (outName.isEmpty()) {
        std::printf("CABLE Input nao encontrado\n");
        return 2;
    }
    juce::XmlElement xml("DEVICESETUP");
    xml.setAttribute("deviceType", "Windows Audio");
    xml.setAttribute("audioInputDeviceName", "");
    xml.setAttribute("audioOutputDeviceName", outName);
    if (const auto err = dm.initialise(0, 2, &xml, false); err.isNotEmpty()) {
        std::printf("erro: %s\n", err.toRawUTF8());
        return 3;
    }
    ToneCallback cb;
    cb.amp = amp;
    dm.addAudioCallback(&cb);
    juce::Thread::sleep(static_cast<int>(seconds * 1000));
    dm.removeAudioCallback(&cb);
    return 0;
}

int runLoop(int reps) {
    juce::AudioDeviceManager dm;
    auto* t = wasapi(dm);
    const auto inName = t ? findName(*t, true, "CABLE Output") : juce::String();
    const auto outName = t ? findName(*t, false, "CABLE Input") : juce::String();
    if (inName.isEmpty() || outName.isEmpty()) {
        std::printf("VB-Cable nao encontrado\n");
        return 2;
    }
    juce::XmlElement xml("DEVICESETUP");
    xml.setAttribute("deviceType", "Windows Audio");
    xml.setAttribute("audioInputDeviceName", inName);
    xml.setAttribute("audioOutputDeviceName", outName);
    const auto err = dm.initialise(2, 2, &xml, false);
    if (err.isNotEmpty()) {
        std::printf("erro: %s\n", err.toRawUTF8());
        return 3;
    }
    auto* dev = dm.getCurrentAudioDevice();
    LoopCallback cb;
    cb.wanted = std::clamp(reps, 1, LoopCallback::kMax);
    dm.addAudioCallback(&cb);
    for (int i = 0; i < cb.wanted * 4 && cb.count.load() < cb.wanted; ++i)
        juce::Thread::sleep(250);
    dm.removeAudioCallback(&cb);

    const int n = cb.count.load();
    std::printf("dispositivo: %s -> %s, %.0f Hz, buffer %d, latencia informada entrada %d + saida %d amostras\n",
                outName.toRawUTF8(), inName.toRawUTF8(), dev->getCurrentSampleRate(),
                dev->getCurrentBufferSizeSamples(), dev->getInputLatencyInSamples(),
                dev->getOutputLatencyInSamples());
    if (n == 0) {
        std::printf("nenhum clique detectado\n");
        return 4;
    }
    std::array<int64_t, LoopCallback::kMax> d = cb.delays;
    std::sort(d.begin(), d.begin() + n);
    const double sr = cb.sr;
    std::printf("RESUMO loop do cabo (%d/%d cliques): min %.1f ms, mediana %.1f ms, max %.1f ms\n", n, cb.wanted,
                d[0] * 1000.0 / sr, d[static_cast<size_t>(n / 2)] * 1000.0 / sr,
                d[static_cast<size_t>(n - 1)] * 1000.0 / sr);
    return 0;
}

int runBench(int channels, int block) {
    constexpr double sr = 48000.0;
    constexpr int kBlocks = 3000; // 30 s de áudio com bloco de 480
    std::printf("bench: %d canal(is), bloco %d amostras (%.1f ms), %.0f Hz, %d blocos\n", channels, block,
                block * 1000.0 / sr, sr, kBlocks);
    std::vector<float> noise(static_cast<size_t>(block) * 2);
    uint32_t seed = 1;
    for (auto& v : noise) {
        seed = seed * 1664525u + 1013904223u;
        v = 0.3f * (static_cast<float>(seed >> 8) / 8388608.0f - 1.0f);
    }
    const auto bench = [&](const char* label, vc::EffectChain& chain) {
        chain.prepare({sr, block, channels});
        std::vector<float> l(noise.begin(), noise.begin() + block), r(noise.begin() + block, noise.end());
        double total = 0, worst = 0;
        for (int b = 0; b < kBlocks; ++b) {
            std::copy_n(noise.begin(), block, l.begin());
            std::copy_n(noise.begin() + block, block, r.begin());
            float* ch[2] = {l.data(), r.data()};
            const auto t0 = std::chrono::steady_clock::now();
            chain.process(ch, channels, block);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            if (b >= 100) { // descarta o aquecimento
                total += ms;
                worst = std::max(worst, ms);
            }
        }
        const double avg = total / (kBlocks - 100), budget = block * 1000.0 / sr;
        std::printf("%-16s média %.4f ms (%.2f%% do bloco)   pior %.4f ms (%.2f%%)   latência %d amostras (%.1f ms)\n",
                    label, avg, 100.0 * avg / budget, worst, 100.0 * worst / budget, chain.latencySamples(),
                    chain.latencySamples() * 1000.0 / sr);
    };
    for (int id = 0; id < vc::kEffectCount; ++id) {
        vc::EffectChain chain;
        chain.setEnabled(id, true);
        bench(chain.effect(id).id(), chain);
    }
    vc::EffectChain all;
    for (int id = 0; id < vc::kEffectCount; ++id)
        all.setEnabled(id, true);
    bench("TODOS ligados", all);
    return 0;
}

} // namespace

int main(int argc, char* argv[]) {
    juce::ScopedJuceInitialiser_GUI juce;
    const juce::String mode = argc > 1 ? argv[1] : "";
    if (mode == "level" && argc > 3)
        return runLevel(argv[2], juce::String(argv[3]).getDoubleValue());
    if (mode == "tone" && argc > 3)
        return runTone(juce::String(argv[2]).getDoubleValue(), juce::String(argv[3]).getFloatValue());
    if (mode == "loop")
        return runLoop(argc > 2 ? juce::String(argv[2]).getIntValue() : 20);
    if (mode == "bench")
        return runBench(argc > 2 ? juce::String(argv[2]).getIntValue() : 1,
                        argc > 3 ? juce::String(argv[3]).getIntValue() : 480);
    std::printf("uso: vc_probe level <prefixo-entrada> <segundos> | vc_probe loop [repeticoes] | "
                "vc_probe bench [canais] [bloco]\n");
    return 1;
}
