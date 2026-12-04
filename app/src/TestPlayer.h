#pragma once
// Toca a gravação de teste no FONE (um segundo dispositivo, independente do motor que escreve no cabo virtual).
// Segurança: recusa o CABLE Input e a saída que o motor está usando, para o teste nunca vazar para o Discord/OBS.
#include "AudioEngine.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>

class TestPlayer final : private juce::Timer {
public:
    explicit TestPlayer(AudioEngine& engine);
    ~TestPlayer() override;

    static constexpr const char* kSettingKey = "monitorOutput"; // "" = saída padrão do Windows

    juce::StringArray monitorChoices(); // saídas permitidas (sem o cabo virtual)
    juce::String chosenName() const;
    void setChosenName(const juce::String& name);

    void setClip(AudioEngine::TestClip clip);
    bool hasClip() const noexcept { return clip_.sampleRate > 0.0; }
    double clipSeconds() const noexcept;
    const AudioEngine::TestClip& clip() const noexcept { return clip_; }

    // Devolve "" se começou a tocar, senão a mensagem de erro para o usuário.
    juce::String play(bool processed);
    // Toca um trecho mono qualquer no fone (pré-escuta do soundboard). Mesmas proteções contra vazar para o cabo.
    juce::String playBuffer(const juce::AudioBuffer<float>& mono, double sampleRate, bool loop = false);
    void stop();
    bool playing() const noexcept { return playing_; }
    double progress() const;

    std::function<void()> onFinished;

private:
    void timerCallback() override;

    AudioEngine& engine_;
    AudioEngine::TestClip clip_;
    juce::AudioDeviceManager dm_;
    juce::AudioBuffer<float> stereo_;
    std::unique_ptr<juce::MemoryAudioSource> memory_;
    juce::AudioTransportSource transport_;
    juce::AudioSourcePlayer player_;
    bool playing_ = false;
};
