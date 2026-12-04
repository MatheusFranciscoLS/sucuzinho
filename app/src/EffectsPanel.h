#pragma once
// Módulos do Editor (1.3): um cartão por efeito, gerado a partir dos ParamInfo, na ordem de processamento.
// Cabeçalho com número da posição, liga/desliga, subir/descer e "Padrão"; ligado, mostra um slider (ou caixa de opção)
// por parâmetro; desligado, fica recolhido só no cabeçalho.
#include "Text.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <vc_dsp/EffectChain.h>

#include <functional>
#include <memory>
#include <vector>

class EffectsPanel final : public juce::Component {
public:
    explicit EffectsPanel(vc::EffectChain& chain);
    void paint(juce::Graphics&) override;
    void resized() override;
    int contentHeight() const noexcept { return contentHeight_; }
    // Relê da cadeia o liga/desliga e os valores (depois de aplicar um preset).
    void syncFromChain();
    // Reordena as seções conforme a ordem de processamento da cadeia.
    void refreshOrder();
    // Topo do cartão do efeito `id` (para rolar até ele); -1 se não existe.
    int moduleTop(int id) const;

    std::function<void()> onLayoutChanged; // ligou/desligou ou mudou a ordem: a altura e a cadeia mudaram

private:
    struct Row {
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo; // parâmetros de opção (tipo, sim/não) usam caixa de seleção
        void setValue(double v) {
            if (combo)
                combo->setSelectedId(juce::roundToInt(v) + 1, juce::dontSendNotification);
            else
                slider->setValue(v, juce::dontSendNotification);
        }
        juce::Component& control() { return combo ? static_cast<juce::Component&>(*combo) : *slider; }
    };
    struct Section {
        int id = 0;
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<juce::TextButton> reset, up, down;
        std::vector<Row> rows;
        juce::Rectangle<int> box;
    };

    void move(int id, int direction);
    void layout(); // calcula altura e posições; avisa se mudou

    vc::EffectChain& chain_;
    std::vector<Section> sections_;
    int contentHeight_ = 0;
    static constexpr int kGap = 10, kRowH = 28, kHeadH = 46, kPadB = 12;
};
