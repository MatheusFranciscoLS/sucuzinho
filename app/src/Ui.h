#pragma once
// Cores, ícones de preset e caixas de diálogo comuns às telas.
#include "AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ui {

inline const juce::Colour kBg{0xff15181b}, kCard{0xff1d2125}, kLine{0xff2c3238}, kAccent{0xff3b82f6},
    kGood{0xff35c46a}, kWarn{0xffffa94d}, kMuted{0xff9aa4ad};

// Ícone do preset num quadrado: interno ("builtin:robot") ou imagem importada ("file:icons/<hash>.png").
void drawIcon(juce::Graphics& g, juce::Rectangle<float> r, const std::string& iconRef, vc::PresetLibrary& lib);

// Cartão com borda arredondada.
void drawCard(juce::Graphics& g, juce::Rectangle<float> r);

// Pede um texto (nome de preset/pasta). `onOk` só roda se o usuário confirmar com texto não vazio.
void askText(juce::Component* parent, const juce::String& title, const juce::String& message,
             const juce::String& initial, std::function<void(juce::String)> onOk);

// Confirmação Sim/Não.
void confirm(const juce::String& title, const juce::String& message, std::function<void()> onYes);

void showMessage(const juce::String& title, const juce::String& message, bool error = false);

} // namespace ui
