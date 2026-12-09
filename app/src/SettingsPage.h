#pragma once
// Configurações (1.3): menu de categorias à esquerda (Áudio, Teste de voz, Aplicativo, Presets e backup, Sobre e ajuda)
// e, à direita, um cartão com os ajustes da categoria escolhida.
#include "AppState.h"
#include "LatencyProbe.h"
#include "Ui.h"

#include <array>
#include <memory>

class SettingsPage final : public juce::Component, private juce::Timer {
public:
    explicit SettingsPage(AppState& state);
    ~SettingsPage() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    // Iniciar com o Windows (chave Run do usuário; não precisa de administrador)
    static bool startWithWindows();
    static void setStartWithWindows(bool on);

    // Só para a captura de telas (--capturar-telas): mostra uma categoria sem clicar.
    static constexpr int categoryCount() { return 5; }
    void showCategoryForCapture(int index) { showCategory(index); }

private:
    class CategoryButton;
    static constexpr int kCategories = 5;

    void timerCallback() override;
    void refreshDeviceLists();
    void refreshFormatLists();
    void refreshAudioInfo();
    void applyChoice();
    void refreshMonitorList();
    void showCategory(int index);

    AppState& s_;
    std::array<std::unique_ptr<CategoryButton>, kCategories> cats_;
    std::array<std::vector<juce::Component*>, kCategories> items_;
    int category_ = 0;
    juce::Label pageTitle_, pageSub_;

    juce::Label modeLabel_, inLabel_, outLabel_, rateLabel_, bufLabel_, cableHint_, audioInfo_;
    juce::TextButton measure_{txt("Medir latência pelo cabo")};
    juce::Label measureInfo_;
    LatencyProbe probe_;
    void measureLatency();
    juce::ComboBox modeBox_, inBox_, outBox_, rateBox_, bufBox_;
    juce::Label monitorLabel_, monitorHint_;
    juce::ComboBox monitorBox_;
    juce::Label pathLabel_, aboutLabel_, startupHelp_, trayHelp_, factoryHelp_;
    juce::ToggleButton systemMic_{txt("Usar o Sucuzinho como microfone padrão do Windows")};
    juce::Label systemMicHelp_;
    juce::ToggleButton startup_{"Iniciar com o Windows"};
    juce::ToggleButton closeToTray_{"Fechar vai para a bandeja"};
    juce::TextButton openLib_{"Abrir pasta dos presets"}, backupNow_{"Fazer backup agora"},
        openBackups_{"Abrir pasta dos backups"}, restoreFactory_{txt("Restaurar presets de fábrica")},
        openLog_{"Abrir registro do motor"}, guide_{txt("Guia de configuração")},
        copyReport_{txt("Copiar relatório de diagnóstico")};
    bool updating_ = false;
    int ticks_ = 0;
    juce::Rectangle<int> navCard_, contentCard_;
};
