#pragma once
// Barra lateral de navegação (1.3): logo, telas agrupadas com ícone vetorial e, no rodapé, o estado do áudio.
// Larga (ícone + nome) ou estreita (só ícone, nome na dica), conforme a largura da janela.
#include "AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

class SideNav final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    enum class Icon { Gauge, Library, Sliders, Record, Pads, Keys, Gear };
    struct Entry {
        juce::String label;
        Icon icon;
        int group; // 0 Voz, 1 Produção, 2 Sistema
    };

    SideNav(AppState& s, std::vector<Entry> entries);
    ~SideNav() override;

    void setCurrent(int index);
    int current() const noexcept { return current_; }
    void setCompact(bool compact);
    bool compact() const noexcept { return compact_; }

    std::function<void(int)> onSelect;

    static constexpr int kWide = 208, kNarrow = 64;

    // Marca do suquinho em vetor (também gera o ícone do programa: "--gerar-icone").
    static void drawBrand(juce::Graphics&, juce::Rectangle<float>);

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    class Item;
    void timerCallback() override;
    juce::Rectangle<int> statusArea() const;

    AppState& s_;
    std::vector<Entry> entries_;
    std::vector<std::unique_ptr<Item>> items_;
    int current_ = 0;
    bool compact_ = false;


    // estado do áudio (rodapé), atualizado 4 vezes por segundo
    bool running_ = false;
    bool clipping_ = false;                 // estourou há pouco (entrada ou saída)
    std::uint32_t seenClips_ = 0;
    juce::uint32 clipSince_ = 0;
    int mode_ = 0; // 0 modificada, 1 original, 2 mudo
    juce::String statusLine_, presetLine_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SideNav)
};
