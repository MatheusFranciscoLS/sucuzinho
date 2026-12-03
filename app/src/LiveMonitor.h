#pragma once
// Retorno da própria voz no fone, em tempo real: pega o áudio final do motor (o mesmo que vai para o cabo virtual)
// e toca num segundo dispositivo. Segurança: recusa o CABLE Input e a saída que o motor usa (senão vazaria em dobro ou
// faria microfonia). Não liga sozinho ao abrir o app.
#include "AudioEngine.h"

#include <atomic>

class LiveMonitor final : private juce::AudioIODeviceCallback {
public:
    explicit LiveMonitor(AudioEngine& engine);
    ~LiveMonitor() override;

    // Devolve "" se ligou, senão a mensagem de erro para o usuário.
    juce::String start();
    void stop();
    bool running() const noexcept { return running_; }

    void setVolume(float v) noexcept { volume_.store(v, std::memory_order_relaxed); }
    float volume() const noexcept { return volume_.load(std::memory_order_relaxed); }
    juce::String deviceName() const;

private:
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* out, int numOut, int numSamples,
                                          const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override {}

    AudioEngine& engine_;
    juce::AudioDeviceManager dm_;
    bool running_ = false;
    std::atomic<float> volume_{0.7f};
    std::atomic<double> dstRate_{48000.0}, target_{600.0};
    std::vector<float> tmp_;
    float gain_ = 0.0f; // só a thread de áudio mexe (rampa do volume)
};
