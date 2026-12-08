#pragma once
// Estado do aplicativo compartilhado pelas telas: biblioteca de presets, preset atual, salvamento automático,
// backup diário e o player do teste. Tudo na thread de mensagens. Quem muda a biblioteca chama changed().
#include "AudioEngine.h"
#include "Soundboard.h"
#include "LiveMonitor.h"
#include "TestPlayer.h"
#include "DefaultMic.h"

#include <vc_core/PresetApply.h>
#include <vc_core/PresetLibrary.h>

#include <string>
#include <vector>

class AppState final : public juce::ChangeBroadcaster, private juce::Timer {
public:
    explicit AppState(AudioEngine& engine);
    ~AppState() override;

    AudioEngine& engine() noexcept { return engine_; }
    TestPlayer& player() noexcept { return player_; }
    LiveMonitor& live() noexcept { return live_; }
    Soundboard& soundboard() noexcept { return soundboard_; }
    vc::PresetLibrary& lib() noexcept { return lib_; }
    DefaultMic& systemMic() noexcept { return sysMic_; }

    static juce::File dataDir(); // %APPDATA%\Sucuzinho
    juce::File libraryDir() const { return dataDir().getChildFile("Presets"); }
    juce::File backupsDir() const { return dataDir().getChildFile("Backups"); }

    // ---- preset atual
    const std::string& currentId() const noexcept { return currentId_; }
    const vc::PresetEntry* current() const { return currentId_.empty() ? nullptr : lib_.find(currentId_); }
    const std::vector<std::string>& recent() const noexcept { return recent_; } // mais recente primeiro, até kMaxRecent
    static constexpr std::size_t kMaxRecent = 8;
    bool apply(const std::string& id);   // aplica na cadeia; false se não existe
    bool swapPreset();                   // alterna com o preset usado logo antes (apertar de novo volta); false se não há outro
    void setEffectOn(int effectId, bool on); // liga/desliga um efeito da cadeia ao vivo (atalho por efeito)
    void stepPreset(int direction);      // próximo/anterior entre os favoritos (ou entre todos, se não há favoritos)
    int appliedCounter() const noexcept { return applied_; } // sobe a cada preset aplicado (as telas se atualizam)
    // Passa uma gravação mono pela cadeia de um preset (sem tocar no motor ao vivo): serve para ouvir o preset antes de aplicar.
    static juce::AudioBuffer<float> renderWithPreset(const vc::Preset& preset, const juce::AudioBuffer<float>& mono, double sampleRate);
    bool isModified() const;             // a cadeia difere do preset atual?
    vc::Status saveAsNew(const juce::String& name, const std::string& folder);
    vc::Status overwriteCurrent();       // só presets que não são de fábrica
    vc::Status restoreFactory();
    vc::Status backupNow();
    vc::Status setIcon(const std::string& id, const std::string& iconRef);

    // Depois de qualquer mudança na biblioteca (pasta/preset): corrige o preset atual e avisa as telas.
    void changed();

    static juce::String fromUtf8(const std::string& s) {
        return juce::String::fromUTF8(s.c_str(), static_cast<int>(s.size()));
    }
    static std::string toUtf8(const juce::String& s) { return std::string(s.toRawUTF8()); }
    static std::filesystem::path toPath(const juce::File& f) {
        return std::filesystem::path(f.getFullPathName().toWideCharPointer());
    }

private:
    void timerCallback() override;
    void saveWorkingState();
    void restoreWorkingState();

    AudioEngine& engine_;
    TestPlayer player_;
    LiveMonitor live_{engine_};
    Soundboard soundboard_{engine_, player_};
    DefaultMic sysMic_{engine_}; // devolve o microfone padrão do Windows ao sair
    vc::PresetLibrary lib_;
    vc::EffectChain scratch_; // só para comparar "preset aplicado" com a cadeia real
    std::vector<std::string> recent_;
    std::string currentId_;
    std::string lastSavedState_;
    int applied_ = 0;
    juce::File workingFile_;
};
