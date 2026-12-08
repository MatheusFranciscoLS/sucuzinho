#pragma once
// Guia de primeira abertura (e "Guia de configuração" nas Configurações): confere de verdade, em tempo real,
// microfone, cabo virtual e fone, mostra o que escolher no Discord/OBS e faz um teste de voz.
#include "AppState.h"
#include "LevelMeterView.h"
#include "Ui.h"

class SetupGuide final : public juce::Component, private juce::Timer {
public:
    explicit SetupGuide(AppState& state);
    ~SetupGuide() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    // Abre a janela do guia (uma só por vez). Marca "firstRunDone" ao fechar.
    static void show(AppState& state);

private:
    void timerCallback() override;
    void startTest();

    struct Row {
        bool ok = false;
        juce::String title, detail;
    };

    AppState& s_;
    Row rows_[4];
    juce::Rectangle<int> rowBounds_[4];
    LevelMeterView meter_{"Entrada"};
    juce::ComboBox monitorBox_;
    juce::ToggleButton systemMic_{txt("Usar o Sucuzinho como microfone padrão do Windows")};
    juce::TextButton cableLink_{"Abrir a página do VB-Cable"}, test_{"Gravar 4 s e ouvir minha voz alterada"}, done_{"Concluir"};
    juce::Label testStatus_;
    float peak_ = 0.0f;
    bool recording_ = false;
    int ticks_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SetupGuide)
};
