#pragma once
// Atalhos: trocar a voz com uma tecla, sem mudar o microfone nos outros apps.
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
    void capture(int index);

    struct Row {
        juce::Label name, help;
        juce::TextButton key, reset{txt("Padrão")};
    };

    AppState& s_;
    Hotkeys& hk_;
    juce::Label title_, intro_, state_, voices_, listTitle_, status_, optTitle_;
    std::array<Row, Hotkeys::kCount> rows_;
    juce::ToggleButton enabled_{txt("Atalhos de teclado ligados (valem mesmo com outro programa na frente)")},
        sound_{txt("Tocar um bipe no fone ao trocar (ligado agudo, desligado grave)")},
        startOriginal_{txt("Ao abrir o app, começar com a voz original (efeitos desligados)")};
    std::vector<juce::Rectangle<int>> cards_;
};
