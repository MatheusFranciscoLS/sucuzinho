#pragma once
// Liga um Preset à cadeia de efeitos (e o contrário). Thread de mensagens; a cadeia recebe tudo de forma atômica
// e suavizada, então trocar de preset durante o áudio não estala.
#include <vc_core/Preset.h>
#include <vc_dsp/EffectChain.h>

namespace vc {

// Efeitos listados: ligados/desligados e com os parâmetros do preset (os que faltam voltam ao padrão), na ordem do
// preset. Efeitos não listados: desligados, no padrão, depois dos listados (na ordem padrão).
void applyPreset(const Preset& p, EffectChain& chain);

// Retrato completo da cadeia atual (todos os efeitos, na ordem atual). Só preenche `effects`.
Preset captureState(const EffectChain& chain);

} // namespace vc
