#pragma once
// Motor de áudio: microfone (WASAPI) -> [efeitos, etapa 3] -> saída escolhida (normalmente "CABLE Input").
// Segurança: o áudio só passa quando os DOIS dispositivos abertos são exatamente os escolhidos pelo usuário.
// Se o JUCE cair num dispositivo padrão (ex.: caixas de som), a saída fica em silêncio e o dispositivo é fechado.
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>

#include <vc_core/SilenceWatch.h>
#include <vc_core/StallDetector.h>
#include <vc_dsp/ClipCounter.h>
#include <vc_dsp/ClipPlayer.h>
#include <vc_dsp/EffectChain.h>
#include <vc_dsp/LevelMeter.h>
#include <vc_dsp/Limiter.h>
#include <vc_dsp/NoiseSuppressor.h>
#include <vc_dsp/LoadMeter.h>
#include <vc_dsp/MonitorBuffer.h>
#include <vc_dsp/RecordBuffer.h>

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
    juce::String warning;    // aviso com o áudio ligado (ex.: microfone mandando silêncio total); vazio = nada
    int silentSeconds = 0;   // segundos seguidos de silêncio total na entrada
};

// Contadores e últimos eventos do motor, para o relatório de diagnóstico (nada de áudio, só texto e números).
struct EngineDiagnostics {
    int reopens = 0;        // vezes que o motor reabriu o dispositivo sozinho
    int stalls = 0;         // vezes que o áudio ficou aberto mas parado
    int missingDevice = 0;  // vezes que o microfone ou a saída sumiram da lista
    int silenceAlerts = 0;  // vezes que o aviso de silêncio total disparou
    juce::StringArray recentEvents; // mais antigo primeiro, no máximo 40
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
    bool running() const noexcept { return passAudio_.load(std::memory_order_acquire); } // barato: o áudio está passando agora
    EngineDiagnostics diagnostics() const;

    vc::LevelMeter& inputMeter() noexcept { return inMeter_; }
    // Medida de latência pelo cabo: o clique é somado à saída no próximo bloco; o instante fica guardado para a medição.
    void armLatencyProbe() noexcept { probeArm_.store(true, std::memory_order_release); }
    std::int64_t probeEmitTicks() const noexcept { return probeTicks_.load(std::memory_order_acquire); }
    std::uint32_t probeCount() const noexcept { return probeCount_.load(std::memory_order_acquire); }
    vc::ClipCounter& inputClips() noexcept { return inClips_; }   // estouros (sequência no teto) e pico da sessão, na entrada
    vc::ClipCounter& outputClips() noexcept { return outClips_; } // idem na saída (depois do limitador)
    vc::LevelMeter& outputMeter() noexcept { return outMeter_; }
    vc::LoadMeter& loadMeter() noexcept { return load_; }
    vc::EffectChain& chain() noexcept { return chain_; }
    vc::ClipPlayer& clips() noexcept { return clips_; }  // soundboard: soma sons ao que vai para o cabo
    double sampleRate() const noexcept { return sampleRate_.load(); }

    // ---- chave geral (Painel): mudo e "efeitos ligados/desligados", ambos com rampa curta (sem estalo)
    void setMuted(bool m) noexcept { muted_.store(m, std::memory_order_relaxed); }
    bool muted() const noexcept { return muted_.load(std::memory_order_relaxed); }
    void setEffectsEnabled(bool on) noexcept { effectsOn_.store(on, std::memory_order_relaxed); }
    bool effectsEnabled() const noexcept { return effectsOn_.load(std::memory_order_relaxed); }

    // ---- limitador de saída (proteção contra estouro, teto -1 dBFS). Ligado por padrão; sempre no caminho (1,5 ms).
    void setLimiterEnabled(bool on) noexcept { limiterOn_.store(on, std::memory_order_relaxed); }
    bool limiterEnabled() const noexcept { return limiterOn_.load(std::memory_order_relaxed); }
    // Redução de ruído (RNNoise): liga/desliga e intensidade (0..1). Desligada, não gasta CPU nem adiciona atraso.
    void setNoiseReduction(bool on) noexcept { noiseOn_.store(on, std::memory_order_relaxed); }
    bool noiseReduction() const noexcept { return noiseOn_.load(std::memory_order_relaxed); }
    void setNoiseAmount(float a) noexcept { noiseAmount_.store(a, std::memory_order_relaxed); }
    float noiseAmount() const noexcept { return noiseAmount_.load(std::memory_order_relaxed); }
    float limiterReductionDb() noexcept { return limiterReduction_.exchange(0.0f, std::memory_order_relaxed); } // maior redução desde a última leitura

    // ---- gravação de teste (Editor): guarda até 10 s da voz original e da processada
    struct TestClip {
        juce::AudioBuffer<float> original, processed; // mono
        double sampleRate = 0.0;
    };
    static constexpr double kMaxTestSeconds = 10.0;
    bool startTestRecording(double seconds); // false se o áudio não está passando
    bool testRecording() const noexcept { return recState_.load(std::memory_order_acquire) == 1; }
    double testRecordingProgress() const noexcept; // 0..1
    bool takeTestClip(TestClip& out) const;        // false se não há gravação pronta

    // ---- pitch de saída (como o "Custom pitch" do Clownfish): semitons, tom e timbre juntos, aplicado depois do preset.
    // 0 = desligado (sem gasto e sem atraso). Faixa -12..+12 (limite do efeito de tom), passo 0,05.
    static constexpr float kOutPitchMin = -12.0f, kOutPitchMax = 12.0f;
    void setOutputPitch(float semitones) noexcept;
    float outputPitch() const noexcept { return outPitch_.load(std::memory_order_relaxed); }

    // ---- retorno da própria voz no fone: o áudio final (o mesmo que vai para o cabo) também entra nesta fila
    vc::MonitorBuffer& monitorBuffer() noexcept { return monitor_; }
    void setMonitorTap(bool on) noexcept { monitorTap_.store(on, std::memory_order_release); }

    // ---- Gravador (aba Gravador): captura contínua sem perda. 1 = voz original (microfone sem tratamento),
    // 2 = voz que sai para o cabo (efeitos, pitch, mudo e limitador aplicados). A interface lê pela fila.
    static constexpr int kRecOriginal = 1, kRecOutput = 2;
    bool startLongRecording(int source) noexcept; // false se o áudio não está passando
    void stopLongRecording() noexcept { longSource_.store(0, std::memory_order_release); }
    bool longRecording() const noexcept { return longSource_.load(std::memory_order_acquire) != 0; }
    vc::RecordBuffer& recordBuffer() noexcept { return longRec_; }

    juce::PropertiesFile& settings() { return *settings_; }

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
    void addEvent(const juce::String& text); // só a thread de mensagens

    juce::AudioDeviceManager dm_;
    bool initialised_ = false;
    juce::String failedDevicesSnapshot_; // lista de dispositivos quando a última abertura falhou
    juce::String deviceSnapshot();
    DeviceChoice desired_;
    juce::String message_;
    std::unique_ptr<juce::PropertiesFile> settings_;
    std::unique_ptr<juce::FileLogger> log_; // %APPDATA%\Sucuzinho\engine.log: mudanças de estado
    juce::String lastLogged_;

    std::atomic<bool> passAudio_{false};
    std::atomic<double> sampleRate_{48000.0};
    std::atomic<bool> deviceError_{false};
    vc::EffectChain chain_;
    vc::EffectChain outPitchChain_; // só o efeito de tom ligado quando o pitch de saída != 0
    std::atomic<float> outPitch_{0.0f};
    vc::MonitorBuffer monitor_;
    std::atomic<bool> monitorTap_{false};
    vc::RecordBuffer longRec_;
    std::atomic<int> longSource_{0};
    std::vector<float> mono_; // microfone em mono, processado pela cadeia
    std::vector<float> dry_;  // cópia do microfone em mono antes dos efeitos
    std::atomic<bool> muted_{false}, effectsOn_{true}, limiterOn_{true};
    std::atomic<float> limiterReduction_{0.0f};
    std::atomic<bool> noiseOn_{false};
    std::atomic<float> noiseAmount_{1.0f};
    vc::NoiseSuppressor ns_;
    std::vector<float> raw_;   // microfone em mono sem nenhum tratamento
    float nsGain_ = 0.0f;      // 0 = sem redução, 1 = reduzida (rampa suave); só a thread de áudio mexe
    long long nsWarm_ = 0;     // amostras processadas desde que ligou (espera o atraso da rede antes de misturar)
    bool nsRunning_ = false;
    vc::Limiter limiter_;
    vc::ClipPlayer clips_;
    bool limiterWasOn_ = true; // só a thread de áudio mexe
    float wetGain_ = 1.0f, muteGain_ = 1.0f; // só a thread de áudio mexe
    std::vector<float> recOrig_, recProc_;   // alocados em audioDeviceAboutToStart
    std::atomic<int> recState_{0};           // 0 parado, 1 gravando, 2 pronto
    std::atomic<int> recPos_{0}, recLen_{0}; // posição atual e alvo, em amostras
    vc::LevelMeter inMeter_, outMeter_;
    vc::ClipCounter inClips_, outClips_;
    std::atomic<bool> probeArm_{false};
    std::atomic<std::int64_t> probeTicks_{0};
    std::atomic<std::uint32_t> probeCount_{0};
    std::vector<float> probeClick_; // montado em audioDeviceAboutToStart, na taxa do dispositivo
    int probePos_ = -1;             // só a thread de áudio mexe; -1 = sem clique tocando
    vc::LoadMeter load_;
    std::atomic<unsigned long long> callbacks_{0}; // blocos processados; o timer confere se avança
    vc::StallDetector stall_{2};                   // só a thread do timer mexe
    std::atomic<float> inPeak_{0.0f};              // maior pico da entrada desde a última leitura do timer
    vc::SilenceWatch silence_{10};                 // só a thread do timer mexe
    bool silenceWarn_ = false;
    EngineDiagnostics diag_;                       // só a thread de mensagens mexe

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioEngine)
};
