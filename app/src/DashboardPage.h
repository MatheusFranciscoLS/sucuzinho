#pragma once
// Painel: preset ativo, chave geral (mudo / efeitos), favoritos com um clique, medidores e estado do áudio.
#include "AppState.h"
#include "LevelMeterView.h"
#include "Ui.h"

class DashboardPage final : public juce::Component, private juce::ChangeListener, private juce::Timer {
public:
    explicit DashboardPage(AppState& state);
    ~DashboardPage() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;
    void updateClipInfo();
    void refresh();
    void step(int direction);
    void syncState();
    void setVoiceState(int state); // 0 modificada, 1 original, 2 mudo

    struct Tile {
        std::string id;
        juce::Rectangle<int> bounds;
    };

    void drawTile(juce::Graphics&, const Tile&);

    AppState& s_;
    juce::Label clipInfo_, peaks_;
    juce::TextButton clipClear_{txt("Limpar")};
    juce::Label presetName_, presetDesc_, status_, latency_, load_, channels_, favTitle_, favEmpty_, recentTitle_, recentEmpty_,
        outPitchTitle_, monitorVolLabel_;
    juce::TextButton prev_{txt("◀")}, next_{txt("▶")}, favorite_{txt("☆ Favorito")};
    // Estado da voz que sai para o Discord/OBS: um só vale por vez (por dentro continuam "mudo" e "efeitos").
    juce::TextButton stateModified_{txt("Voz modificada")}, stateOriginal_{txt("Voz original")}, stateMute_{txt("Mudo")},
        details_{txt("Detalhes técnicos ▾")};
    juce::ToggleButton limiter_{txt("Proteção contra estouro")},
        noise_{txt("Redução de ruído")},
        monitor_{txt("Ouvir minha voz no fone")};
    juce::Slider outPitch_{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    juce::TextButton outPitchZero_{txt("Zerar")}, outPitchWoman_{txt("Mulher 1,85")}, outPitchThick_{txt("Grossa −4,5")};
    juce::Slider monitorVol_{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    juce::Slider noiseAmount_{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    LevelMeterView inMeter_{"Entrada"}, outMeter_{txt("Saída")};
    std::vector<Tile> tiles_, recentTiles_;
    juce::Rectangle<int> presetCard_, quickCard_, recentCard_, favCard_, signalCard_;
    int quickSplitX_ = 0;
    std::string hovered_; // cartão de preset sob o mouse
    int ticks_ = 0;
    bool showDetails_ = false;
};
