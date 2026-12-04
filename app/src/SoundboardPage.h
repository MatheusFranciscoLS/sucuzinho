#pragma once
// Soundboard (1.3): grade de 24 quadros (número, nome, atalho em teclinhas, destaque tocando) que tocam no microfone
// virtual com um clique ou atalho; à direita, o som selecionado com volume, atalho e ações.
#include "Hotkeys.h"
#include "Ui.h"

class SoundboardPage final : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    SoundboardPage(AppState& state, Hotkeys& hotkeys);
    ~SoundboardPage() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag(const juce::StringArray&) override { return true; }
    void filesDropped(const juce::StringArray& files, int, int) override;

private:
    // Quadro do soundboard, desenhado à mão; o texto do botão é o nome (para o leitor de tela).
    class Pad final : public juce::Button {
    public:
        Pad() : juce::Button({}) {}
        void paintButton(juce::Graphics&, bool highlighted, bool down) override;
        int slot = 0;
        bool used = false, selected = false;
        juce::String name, combo;
    };

    void timerCallback() override;
    void refresh();
    void select(int slot);
    void pickFile(int slot);
    void addFiles(const juce::StringArray& paths, int firstSlot);
    void setStatus(const juce::String& text, bool error);
    Soundboard& sb() { return s_.soundboard(); }

    AppState& s_;
    Hotkeys& hk_;
    juce::Label hint_, status_, selTitle_, volLabel_, masterLabel_;
    juce::TextButton add_{txt("+ Adicionar som…")}, stop_{txt("■ Parar todos")};
    juce::ToggleButton listen_{txt("Ouvir também no fone")};
    juce::Slider master_{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    std::array<Pad, Soundboard::kSlots> pads_;
    juce::TextButton rename_{txt("Renomear…")}, replace_{txt("Trocar arquivo…")}, remove_{"Remover"},
        preview_{txt("▶ Ouvir no fone")}, clearKey_{txt("Tirar")};
    ui::KeyButton hotkey_;
    juce::Slider gain_{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    juce::Label hotkeyLabel_;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::Rectangle<int> topCard_, gridCard_, sideCard_;
    int selected_ = 0;
    bool updating_ = false;
};
