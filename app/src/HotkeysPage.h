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
    void showTab(bool effects);
    void refreshEffectStates();

    struct Row {
        juce::Label name, help;
        ui::KeyButton key;
        juce::TextButton reset{txt("Padrão")};
    };
    struct FxRow {
        juce::Label name, state; // state: "Ligado" / "Desligado" no preset de agora
        ui::KeyButton key;
        juce::TextButton clear{txt("Limpar")};
    };
    // Lista rolável dos atalhos por efeito (11 linhas não cabem sempre na altura da janela).
    struct FxBox final : juce::Component {
        static constexpr int kRowH = 40;
        void paint(juce::Graphics& g) override {
            g.setColour(ui::kLine.withAlpha(0.7f));
            for (int i = 1; i < Hotkeys::kEffects; ++i)
                g.fillRect(0, i * kRowH, getWidth(), 1);
        }
    };
    struct Option {
        juce::ToggleButton toggle;
        juce::Label help;
    };

    AppState& s_;
    Hotkeys& hk_;
    juce::Label state_, intro_, status_, markersHint_, favEmpty_;
    std::array<Row, Hotkeys::kCount> rows_;
    std::array<FxRow, Hotkeys::kEffects> fxRows_;
    FxBox fxBox_;
    juce::Viewport fxView_;
    juce::Label fxHint_;
    juce::TextButton tabMain_{txt("Principais")}, tabFx_{txt("Por efeito")};
    bool showEffects_ = false;
    std::array<juce::Label, Hotkeys::kVoices> voiceNames_;
    std::array<juce::String, Hotkeys::kVoices> voiceCombos_;
    std::array<Option, 3> options_; // atalhos ligados, bipe, começar com a voz original
    juce::Rectangle<int> nowCard_, listCard_, favCard_, optCard_;
    juce::Colour stateColour_ = ui::kGood;
    juce::String voicesSig_;
};
