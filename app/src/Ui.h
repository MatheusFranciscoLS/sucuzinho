#pragma once
// Cores, ícones de preset e caixas de diálogo comuns às telas.
#include "AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ui {

inline const juce::Colour kBg{0xff111316}, kCard{0xff1a1d21}, kLine{0xff2a2f35}, kAccent{0xff4a8bff},
    kGood{0xff3ccf7a}, kWarn{0xffffa94d}, kMuted{0xff98a2ac};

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
