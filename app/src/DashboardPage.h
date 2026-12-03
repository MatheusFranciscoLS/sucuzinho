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

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;
    void refresh();
    void step(int direction);

    struct Tile {
        std::string id;
        juce::Rectangle<int> bounds;
    };

    AppState& s_;
    juce::Label presetName_, presetDesc_, status_, latency_, load_, channels_, favTitle_, favEmpty_;
    juce::TextButton prev_{txt("◀")}, next_{txt("▶")}, favorite_{txt("☆ Favorito")};
    juce::ToggleButton mute_{txt("Microfone mudo (silêncio para os outros apps)")},
        effects_{txt("Efeitos ligados (desligado = sua voz original)")},
        limiter_{txt("Proteção contra estouro (limitador de pico em -1 dBFS)")},
        noise_{txt("Redução de ruído (tira chiado, ventilador e teclado; +30 ms de atraso)")};
    juce::Slider noiseAmount_{juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight};
    LevelMeterView inMeter_{"Entrada"}, outMeter_{txt("Saída")};
    std::vector<Tile> tiles_;
    juce::Rectangle<int> presetCard_, switchCard_, favCard_, signalCard_;
    int ticks_ = 0;
};
