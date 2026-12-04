#pragma once
// Atalhos (1.3): estado atual da voz no alto; à esquerda os atalhos de ação (teclas desenhadas como teclinhas);
// à direita as vozes favoritas por tecla e as opções. Trocar a voz com uma tecla, sem mudar o microfone nos outros apps.
#include "Hotkeys.h"
#include "Ui.h"

class HotkeysPage final : public juce::Component, private juce::Timer {
public:
    HotkeysPage(AppState& state, Hotkeys& hotkeys);
    ~HotkeysPage() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshButtons();
    void refreshVoices();
    void capture(int index);

    struct Row {
        juce::Label name, help;
        ui::KeyButton key;
        juce::TextButton reset{txt("Padrão")};
    };
    struct Option {
        juce::ToggleButton toggle;
        juce::Label help;
    };

    AppState& s_;
    Hotkeys& hk_;
    juce::Label state_, intro_, status_, markersHint_, favEmpty_;
    std::array<Row, Hotkeys::kCount> rows_;
    std::array<juce::Label, Hotkeys::kVoices> voiceNames_;
    std::array<juce::String, Hotkeys::kVoices> voiceCombos_;
    std::array<Option, 3> options_; // atalhos ligados, bipe, começar com a voz original
    juce::Rectangle<int> nowCard_, listCard_, favCard_, optCard_;
    juce::Colour stateColour_ = ui::kGood;
    juce::String voicesSig_;
};
