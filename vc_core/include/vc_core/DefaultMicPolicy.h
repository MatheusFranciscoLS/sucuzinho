#pragma once
// Decide quando o Sucuzinho põe o "CABLE Output" como microfone padrão do Windows e quando devolve o microfone
// original. Sem Windows e sem JUCE: só a regra; a troca de verdade fica no app (DefaultMic).
namespace vc {

enum class DefaultMicAction {
    None,    // nada a fazer
    Apply,   // guardar o padrão atual e pôr o cabo como padrão
    Restore, // devolver o padrão guardado
    Forget   // o usuário trocou o padrão por conta própria: esquecer o que estava guardado, sem mexer no Windows
};

struct DefaultMicState {
    bool enabled = false;            // opção ligada em Configurações
    bool engineRunning = false;      // áudio passando
    bool routeToCable = false;       // a saída do motor é o CABLE Input
    bool inputIsNotCable = false;    // o microfone do motor não é o próprio cabo (senão faria laço)
    bool cableOutputPresent = false; // existe um CABLE Output ativo na lista de entradas
    bool applied = false;            // fomos nós que trocamos o padrão (há um original guardado)
    bool defaultIsCable = false;     // o padrão de agora é o CABLE Output
};

inline DefaultMicAction decideDefaultMic(const DefaultMicState& s) noexcept {
    const bool want = s.enabled && s.engineRunning && s.routeToCable && s.inputIsNotCable && s.cableOutputPresent;
    if (s.applied) {
        if (!s.defaultIsCable)
            return DefaultMicAction::Forget;
        return want ? DefaultMicAction::None : DefaultMicAction::Restore;
    }
    return (want && !s.defaultIsCable) ? DefaultMicAction::Apply : DefaultMicAction::None;
}

} // namespace vc
