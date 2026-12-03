#pragma once
// Editor: ajusta os efeitos do preset atual (liga/desliga, sliders com campo numérico, padrão, ordem), salva e testa a voz.
#include "AppState.h"
#include "EffectsPanel.h"
#include "Ui.h"

class EditorPage final : public juce::Component, private juce::ChangeListener, private juce::Timer {
public:
    explicit EditorPage(AppState& state);
    ~EditorPage() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override { refresh(); }

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;
    void refresh();
    void saveAsNew();
    void startRecording();
    void play(bool processed);

    AppState& s_;
    EffectsPanel panel_{s_.engine().chain()};
    juce::Viewport view_;
    juce::Label name_, hint_, testTitle_, testHelp_, testStatus_, device_, secondsLabel_;
    juce::TextButton saveNew_{"Salvar como novo"}, overwrite_{"Sobrescrever"}, revert_{txt("Desfazer mudanças")},
        record_{"Gravar teste"}, playOrig_{"Ouvir original"}, playFx_{"Ouvir com efeito"}, stop_{"Parar"};
    juce::ComboBox seconds_;
    double progress_ = 0.0;
    juce::ProgressBar bar_{progress_};
    int seenApplied_ = -1;
    bool recording_ = false;
    juce::Rectangle<int> testCard_;
};
