#pragma once
// Painel gerado a partir dos ParamInfo de cada efeito: liga/desliga, um slider por parâmetro, "padrão".
// Base do Editor da etapa 5 (que ganha campo numérico, reordenar e presets).
#include "Text.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <vc_dsp/EffectChain.h>

#include <memory>
#include <vector>

class EffectsPanel final : public juce::Component {
public:
    explicit EffectsPanel(vc::EffectChain& chain);
    void resized() override;
    int contentHeight() const noexcept { return contentHeight_; }
    // Relê da cadeia o liga/desliga e os valores (depois de aplicar um preset).
    void syncFromChain();
    // Reordena as seções conforme a ordem de processamento da cadeia.
    void refreshOrder();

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
    };
    struct Section {
        int id = 0;
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<juce::TextButton> reset, up, down;
        std::vector<Row> rows;
    };

    void move(int id, int direction);

    vc::EffectChain& chain_;
    std::vector<Section> sections_;
    int contentHeight_ = 0;
    static constexpr int kSectionGap = 10, kRowH = 24, kHeadH = 30;
};
