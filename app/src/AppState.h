#pragma once
// Estado do aplicativo compartilhado pelas telas: biblioteca de presets, preset atual, salvamento automático,
// backup diário e o player do teste. Tudo na thread de mensagens. Quem muda a biblioteca chama changed().
#include "AudioEngine.h"
#include "Soundboard.h"
#include "TestPlayer.h"

#include <vc_core/PresetApply.h>
#include <vc_core/PresetLibrary.h>

#include <string>

class AppState final : public juce::ChangeBroadcaster, private juce::Timer {
public:
    explicit AppState(AudioEngine& engine);
    ~AppState() override;

    AudioEngine& engine() noexcept { return engine_; }
    TestPlayer& player() noexcept { return player_; }
    Soundboard& soundboard() noexcept { return soundboard_; }
    vc::PresetLibrary& lib() noexcept { return lib_; }

    static juce::File dataDir(); // %APPDATA%\VoiceChanger
    juce::File libraryDir() const { return dataDir().getChildFile("Presets"); }
    juce::File backupsDir() const { return dataDir().getChildFile("Backups"); }

    // ---- preset atual
    const std::string& currentId() const noexcept { return currentId_; }
    const vc::PresetEntry* current() const { return currentId_.empty() ? nullptr : lib_.find(currentId_); }
    bool apply(const std::string& id);   // aplica na cadeia; false se não existe
    void stepPreset(int direction);      // próximo/anterior entre os favoritos (ou entre todos, se não há favoritos)
    int appliedCounter() const noexcept { return applied_; } // sobe a cada preset aplicado (as telas se atualizam)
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
    Soundboard soundboard_{engine_, player_};
    vc::PresetLibrary lib_;
    vc::EffectChain scratch_; // só para comparar "preset aplicado" com a cadeia real
    std::string currentId_;
    std::string lastSavedState_;
    int applied_ = 0;
    juce::File workingFile_;
};
