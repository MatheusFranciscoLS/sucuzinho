#pragma once
// Presets de fábrica (68, em 8 categorias). Ids estáveis ("factory.voz.masculina-grave") para poder
// restaurar/atualizar sem duplicar. O usuário pode duplicar e editar; os originais podem ser restaurados.
#include <vc_core/Preset.h>

namespace vc {
const std::vector<Preset>& factoryPresets();
// A lista só cresce no fim: os 25 primeiros são da versão 1 do app. Quem já tem a biblioteca recebe só os novos.
inline constexpr std::size_t kFactoryV1Count = 25;
inline constexpr const char* kFactoryFolder = "Fábrica";
} // namespace vc
