#pragma once
// Cores, ícones de preset e caixas de diálogo comuns às telas.
#include "AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace ui {

// Paleta "Signal Studio" adaptada ao logo (suquinho): fundo roxo-escuro, menta como destaque, laranja e rosa de apoio.
// Contrastes conferidos (docs/decisoes.md, Rodada 22): texto 13:1 ou mais, texto apagado 6:1 ou mais em todos os fundos.
inline const juce::Colour kBg{0xff15101f}, kCard{0xff1e1830}, kLine{0xff352b4d}, kField{0xff0f0b18},
    kButton{0xff2b2142}, kRowA{0xff1a1428}, kRowB{0xff211a35}, kText{0xfff1eef8}, kMuted{0xffa89fc0},
    kAccent{0xff3fe0c5}, kOnAccent{0xff0f0b18}, kOrange{0xffff9a4d}, kPink{0xffff5c9e}, kGood{0xff6edc7a},
    kWarn{0xffffb84d}, kDanger{0xffff5a6e};

// Ícone do preset num quadrado: interno ("builtin:robot") ou imagem importada ("file:icons/<hash>.png").
void drawIcon(juce::Graphics& g, juce::Rectangle<float> r, const std::string& iconRef, vc::PresetLibrary& lib);

// Cartão com borda arredondada.
void drawCard(juce::Graphics& g, juce::Rectangle<float> r);

// Etiqueta arredondada ("em uso", categoria, efeito) com fundo translúcido da cor. Devolve a largura usada.
float drawChip(juce::Graphics& g, float x, float y, const juce::String& text, juce::Colour colour, float h = 20.0f);
float chipWidth(const juce::String& text);

// Combinação de teclas ("Ctrl + Shift + F7") desenhada como teclinhas, centradas na vertical em cy. Devolve a largura.
float drawKeycaps(juce::Graphics& g, float x, float cy, const juce::String& combo, float h = 22.0f);
float keycapsWidth(const juce::String& combo, float h = 22.0f);

// Botão de atalho: mostra a combinação em teclinhas; clicar começa a captura (quem usa decide o que fazer).
// setButtonText guarda a combinação (ou o aviso "Aperte a combinação..."), que também é o nome para o leitor de tela.
class KeyButton final : public juce::Button {
public:
    KeyButton() : juce::Button({}) {}
    void setWaiting(bool w) { waiting_ = w; repaint(); }
    void paintButton(juce::Graphics&, bool highlighted, bool down) override;

private:
    bool waiting_ = false;
};

// Pede um texto (nome de preset/pasta). `onOk` só roda se o usuário confirmar com texto não vazio.
void askText(juce::Component* parent, const juce::String& title, const juce::String& message,
             const juce::String& initial, std::function<void(juce::String)> onOk);

// Confirmação Sim/Não.
void confirm(const juce::String& title, const juce::String& message, std::function<void()> onYes);

void showMessage(const juce::String& title, const juce::String& message, bool error = false);

// Põe o cursor no primeiro campo de texto da caixa assim que ela aparece, com o texto todo selecionado,
// para dar para digitar direto (o JUCE não faz isso sozinho).
void focusFirstField(juce::AlertWindow* window);

} // namespace ui
