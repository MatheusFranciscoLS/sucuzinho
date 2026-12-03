#pragma once
// Configurações: dispositivos de áudio, fone do teste, iniciar com o Windows, pastas, backup e fábrica.
#include "AppState.h"
#include "Ui.h"

class SettingsPage final : public juce::Component, private juce::Timer {
public:
    explicit SettingsPage(AppState& state);
    ~SettingsPage() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    // Iniciar com o Windows (chave Run do usuário; não precisa de administrador)
    static bool startWithWindows();
    static void setStartWithWindows(bool on);

private:
    void timerCallback() override;
    void refreshDeviceLists();
    void refreshFormatLists();
    void applyChoice();
    void refreshMonitorList();

    AppState& s_;
    juce::Label audioTitle_, modeLabel_, inLabel_, outLabel_, rateLabel_, bufLabel_, cableHint_;
    juce::ComboBox modeBox_, inBox_, outBox_, rateBox_, bufBox_;
    juce::Label testTitle_, monitorLabel_, monitorHint_;
    juce::ComboBox monitorBox_;
    juce::Label appTitle_, pathLabel_, aboutLabel_;
    juce::ToggleButton startup_{"Iniciar com o Windows (minimizado na bandeja)"};
    juce::ToggleButton closeToTray_{juce::String::fromUTF8("Fechar a janela só minimiza para a bandeja (a voz continua)")};
    juce::TextButton openLib_{"Abrir pasta dos presets"}, backupNow_{"Fazer backup agora"},
        openBackups_{"Abrir pasta dos backups"}, restoreFactory_{txt("Restaurar presets de fábrica")},
        openLog_{"Abrir registro do motor (engine.log)"}, guide_{txt("Guia de configuração")};
    bool updating_ = false;
    int ticks_ = 0;
    std::vector<juce::Rectangle<int>> cards_;
};
