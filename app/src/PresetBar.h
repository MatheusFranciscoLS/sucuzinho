#pragma once
// Barra de presets (etapa 4): escolher preset, salvar como novo, sobrescrever, e salvamento automático do estado.
// A Biblioteca completa (pastas, busca, ícones...) é a tela da etapa 5; aqui só o suficiente para usar e gravar.
#include "EffectsPanel.h"
#include "Text.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <vc_core/PresetLibrary.h>
#include <vc_dsp/EffectChain.h>

#include <string>
#include <vector>

class PresetBar final : public juce::Component, private juce::Timer {
public:
    PresetBar(vc::EffectChain& chain, EffectsPanel& panel);
    ~PresetBar() override;
    void resized() override;

    static juce::File dataDir(); // %APPDATA%\VoiceChanger

private:
    void timerCallback() override;
    void rebuildList(const std::string& selectId);
    void onPick();
    void saveAsNew();
    void overwriteCurrent();
    void restoreFactory();
    void restoreWorkingState();
    void saveWorkingState();
    void setStatus(const juce::String& text, bool error);
    void updateButtons();

    vc::EffectChain& chain_;
    EffectsPanel& panel_;
    vc::PresetLibrary lib_;
    std::vector<std::string> ids_; // ids na ordem dos itens do combo (itemId = índice + 1)
    std::string currentId_;        // preset escolhido por último ("" = nenhum)
    std::string lastSavedState_;

    juce::Label label_, status_;
    juce::ComboBox box_;
    juce::TextButton saveNew_{"Salvar como novo"}, overwrite_{"Sobrescrever"}, restore_{txt("Restaurar fábrica")};
    juce::File workingFile_;
    bool updating_ = false;
    int statusTicks_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetBar)
};
