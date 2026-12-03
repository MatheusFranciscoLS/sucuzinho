#pragma once
// Motor de áudio: microfone (WASAPI) -> [efeitos, etapa 3] -> saída escolhida (normalmente "CABLE Input").
// Segurança: o áudio só passa quando os DOIS dispositivos abertos são exatamente os escolhidos pelo usuário.
// Se o JUCE cair num dispositivo padrão (ex.: caixas de som), a saída fica em silêncio e o dispositivo é fechado.
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>

#include <vc_dsp/EffectChain.h>
#include <vc_dsp/LevelMeter.h>
#include <vc_dsp/LoadMeter.h>

#include "Text.h"

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

inline constexpr const char* kModeShared = "Windows Audio";
inline constexpr const char* kModeLowLatency = "Windows Audio (Low Latency Mode)";

struct DeviceChoice {
    juce::String mode = kModeShared; // tipo de dispositivo JUCE (WASAPI compartilhado ou baixa latência)
    juce::String input;      // nome do microfone
    juce::String output;     // nome da saída (normalmente CABLE Input)
    double sampleRate = 0.0; // 0 = padrão do dispositivo
    int bufferSize = 0;      // 0 = padrão do dispositivo
};

struct EngineStatus {
    bool running = false;    // áudio passando de verdade
    juce::String message;    // texto para o usuário
    double sampleRate = 0.0;
    int bufferSize = 0;
    int inputLatency = 0;    // amostras, informado pelo driver
    int outputLatency = 0;   // amostras, informado pelo driver
    int effectsLatency = 0;  // amostras, soma dos efeitos ligados (ex.: pitch)
    int xruns = -1;          // falhas de buffer contadas pelo driver (-1 = não informado)
    int numInputChannels = 0;
    int numOutputChannels = 0;
};

class AudioEngine final : private juce::AudioIODeviceCallback,
                          private juce::ChangeListener,
                          private juce::Timer {
public:
    AudioEngine();
    ~AudioEngine() override;

    juce::StringArray inputNames();  // reescaneia
    juce::StringArray outputNames(); // reescaneia
    bool cableInstalled();

    DeviceChoice choice() const { return desired_; }
    void setChoice(const DeviceChoice& c); // salva e tenta abrir

    juce::Array<double> sampleRates() const; // do dispositivo aberto
    juce::Array<int> bufferSizes() const;    // do dispositivo aberto
    EngineStatus status() const;

    vc::LevelMeter& inputMeter() noexcept { return inMeter_; }
    vc::LevelMeter& outputMeter() noexcept { return outMeter_; }
    vc::LoadMeter& loadMeter() noexcept { return load_; }
    vc::EffectChain& chain() noexcept { return chain_; }

    std::function<void()> onStateChanged; // sempre na thread de mensagens

private:
    // juce::AudioIODeviceCallback (thread de áudio)
    void audioDeviceIOCallbackWithContext(const float* const* in, int numIn, float* const* out, int numOut,
                                          int numSamples, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;
    void audioDeviceError(const juce::String& message) override;

    void changeListenerCallback(juce::ChangeBroadcaster*) override; // dispositivo mudou
    void timerCallback() override;                                  // reconexão

    juce::AudioIODeviceType* deviceType(const juce::String& name);
    void tryOpen();
    void verifyRoute();
    void loadSettings();
    void saveSettings();
    void notify();

    juce::AudioDeviceManager dm_;
    bool initialised_ = false;
    juce::String failedDevicesSnapshot_; // lista de dispositivos quando a última abertura falhou
    juce::String deviceSnapshot();
    DeviceChoice desired_;
    juce::String message_;
    std::unique_ptr<juce::PropertiesFile> settings_;
    std::unique_ptr<juce::FileLogger> log_; // %APPDATA%\VoiceChanger\engine.log: mudanças de estado
    juce::String lastLogged_;

    std::atomic<bool> passAudio_{false};
    std::atomic<double> sampleRate_{48000.0};
    std::atomic<bool> deviceError_{false};
    vc::EffectChain chain_;
    std::vector<float> mono_; // microfone em mono, processado pela cadeia
    vc::LevelMeter inMeter_, outMeter_;
    vc::LoadMeter load_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioEngine)
};
