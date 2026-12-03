#pragma once
// Soundboard: grade de 24 sons que tocam no microfone virtual com um clique ou atalho.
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
    void timerCallback() override;
    void refresh();
    void select(int slot);
    void pickFile(int slot);
    void addFiles(const juce::StringArray& paths, int firstSlot);
    void setStatus(const juce::String& text, bool error);
    Soundboard& sb() { return s_.soundboard(); }

    AppState& s_;
    Hotkeys& hk_;
    juce::Label title_, hint_, status_, selTitle_, volLabel_, masterLabel_;
    juce::TextButton add_{txt("Adicionar som...")}, stop_{txt("Parar todos")};
    juce::ToggleButton listen_{txt("Ouvir também no meu fone")};
    juce::Slider master_{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    std::array<juce::TextButton, Soundboard::kSlots> pads_;
    juce::TextButton rename_{"Renomear..."}, replace_{txt("Trocar arquivo...")}, remove_{"Remover"},
        preview_{txt("Ouvir no fone")}, hotkey_{"-"}, clearKey_{txt("Sem atalho")};
    juce::Slider gain_{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    juce::Label hotkeyLabel_;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::Rectangle<int> topCard_, gridCard_, sideCard_;
    int selected_ = 0;
    bool updating_ = false;
};
