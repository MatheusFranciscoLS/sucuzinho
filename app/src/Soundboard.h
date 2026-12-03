#pragma once
// Soundboard: até 24 efeitos sonoros (WAV, MP3, FLAC, OGG...) que tocam no microfone virtual com um clique ou atalho,
// somados à sua voz (o mudo do microfone e os efeitos de voz não os afetam). Os arquivos são copiados para
// %APPDATA%\VoiceChanger\Sounds e a lista fica em soundboard.json. Tudo na thread de mensagens.
#include "AudioEngine.h"
#include "TestPlayer.h"

#include <vc_core/Util.h>

#include <array>
#include <functional>

class Soundboard final : private juce::Timer {
public:
    static constexpr int kSlots = vc::ClipPlayer::kSlots;

    struct Pad {
        bool used = false;
        juce::String name;
        juce::String fileName; // dentro de Sounds
        float gainDb = 0.0f;
        double seconds = 0.0;
    };

    Soundboard(AudioEngine& engine, TestPlayer& player);
    ~Soundboard() override;

    static juce::File dataDir();
    juce::File soundsDir() const { return dataDir().getChildFile("Sounds"); }

    const Pad& pad(int slot) const { return pads_[static_cast<std::size_t>(slot)]; }
    int firstFreeSlot() const; // -1 se está cheio

    vc::Status addFile(int slot, const juce::File& source); // copia, decodifica e instala
    void remove(int slot);
    void rename(int slot, const juce::String& name);
    void setGainDb(int slot, float db);

    void play(int slot);   // toca no cabo (e no fone, se "ouvir também" estiver ligado)
    void preview(int slot); // só no fone
    void stopAll();
    bool playing(int slot) const { return engine_.clips().playing(slot); }

    bool listenAlso() const noexcept { return listen_; }
    void setListenAlso(bool on);
    float masterDb() const noexcept { return masterDb_; }
    void setMasterDb(float db);

    std::function<void()> onChanged; // a interface se atualiza
    juce::String lastError;          // última falha de play/preview (mostrada pela tela)

private:
    void timerCallback() override;
    vc::Status decode(int slot, const juce::File& file);
    void install(int slot);
    void load();
    void save() const;

    AudioEngine& engine_;
    TestPlayer& player_;
    std::array<Pad, kSlots> pads_{};
    std::array<juce::AudioBuffer<float>, kSlots> decoded_; // mono, na taxa do arquivo
    std::array<double, kSlots> decodedRate_{};
    bool listen_ = true;
    float masterDb_ = 0.0f;
    double builtRate_ = 0.0;
};
