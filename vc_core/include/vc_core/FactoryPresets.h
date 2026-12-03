#pragma once
// Presets de fábrica (25): 13 vozes e 12 efeitos. Ids estáveis ("factory.voz.masculina-grave") para poder
// restaurar/atualizar sem duplicar. O usuário pode duplicar e editar; os originais podem ser restaurados.
#include <vc_core/Preset.h>

namespace vc {
const std::vector<Preset>& factoryPresets();
inline constexpr const char* kFactoryFolder = "Fábrica";
} // namespace vc
