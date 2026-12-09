#pragma once
// Microfone padrão do Windows: enquanto o Sucuzinho está ligado e manda a voz para o cabo, pode pôr o "CABLE Output"
// como microfone padrão, para que qualquer programa que use o microfone "Padrão" (Audacity, editores, Discord em
// "Padrão") receba a voz alterada sem configurar nada. Ao desligar, parar ou sair, devolve o microfone original.
#include <juce_events/juce_events.h>

class AudioEngine;

namespace defaultmic {

struct Snapshot {
    juce::String console, multimedia, communications; // ids de ponto de captura do Windows (vazio = desconhecido)
    bool empty() const { return console.isEmpty() && multimedia.isEmpty() && communications.isEmpty(); }
    juce::String toString() const { return console + "|" + multimedia + "|" + communications; }
    static Snapshot fromString(const juce::String& s);
};

Snapshot current();                         // os três padrões de agora
juce::String findCaptureId(const juce::String& namePrefix); // id do primeiro microfone ativo cujo nome começa assim
juce::String findCableOutputId();           // id do CABLE Output ativo (vazio se não existe)
juce::String friendlyName(const juce::String& id);
bool setAll(const Snapshot& s);             // põe cada padrão não vazio; true se todos deram certo

} // namespace defaultmic

class DefaultMic final : private juce::Timer {
public:
    explicit DefaultMic(AudioEngine& engine);
    ~DefaultMic() override;

    bool enabled() const;
    void setEnabled(bool on);               // grava a opção e confere já
    bool applied() const noexcept { return applied_; }
    void restoreNow();                      // devolve o original agora (sair do app)
    juce::String statusText() const;        // uma linha para Configurações

private:
    void timerCallback() override;
    void apply();
    void restore();
    void forget();

    AudioEngine& engine_;
    bool applied_ = false;
    bool userOverride_ = false; // o usuário trocou o padrão por conta própria: não brigar até o áudio parar ou a opção mudar
    juce::String lastError_;
};
