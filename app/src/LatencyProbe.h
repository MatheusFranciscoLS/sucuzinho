#pragma once
// Medida de latência pelo cabo (1.5): o app toca um clique curto na saída (CABLE Input) e escuta o CABLE Output por outra
// entrada de áudio, procurando o mesmo clique. A diferença de tempo, repetida 5 vezes, é a latência medida do caminho
// "saída do Sucuzinho -> cabo -> captura". Não inclui o microfone nem os efeitos (esses são somados à parte).
#include "AudioEngine.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <functional>
#include <vector>

class LatencyProbe final : private juce::AudioIODeviceCallback, private juce::Timer {
public:
    struct Result {
        bool ok = false;
        juce::String message;  // erro ou resumo, pronto para mostrar
        double medianMs = 0.0, minMs = 0.0, maxMs = 0.0;
        int hits = 0;          // cliques achados de 5
    };
    static constexpr int kRounds = 5;

    explicit LatencyProbe(AudioEngine& engine);
    ~LatencyProbe() override;

    bool busy() const noexcept { return phase_ != Phase::Idle; }
    // Começa a medir. `done` roda na thread da interface. Falso se já está medindo.
    bool start(std::function<void(const Result&)> done);

private:
    enum class Phase { Idle, Warmup, Listening };
    void timerCallback() override;
    void audioDeviceIOCallbackWithContext(const float* const* in, int numIn, float* const* out, int numOut, int numSamples,
                                          const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart(juce::AudioIODevice*) override {}
    void audioDeviceStopped() override {}
    void finish(const Result& r);

    AudioEngine& engine_;
    juce::AudioDeviceManager dm_;
    std::function<void(const Result&)> done_;
    Phase phase_ = Phase::Idle;
    int round_ = 0, ticksInPhase_ = 0;
    double rate_ = 0.0;
    std::vector<float> click_;
    std::vector<double> latenciesMs_;

    // captura (thread do dispositivo escreve; a interface só lê depois de capturing_ voltar a false)
    std::vector<float> cap_;
    std::atomic<int> capSize_{0};
    std::atomic<bool> capturing_{false};
    std::atomic<std::int64_t> capFirstTicks_{0}; // instante da primeira amostra capturada (relógio de alta resolução)
};
