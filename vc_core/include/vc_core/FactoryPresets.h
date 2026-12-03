#pragma once
// Presets de fábrica (68, em 8 categorias). Ids estáveis ("factory.voz.masculina-grave") para poder
// restaurar/atualizar sem duplicar. O usuário pode duplicar e editar; os originais podem ser restaurados.
#include <vc_core/Preset.h>

namespace vc {
const std::vector<Preset>& factoryPresets();
// A lista só cresce no fim: os 25 primeiros são da versão 1 do app. Quem já tem a biblioteca recebe só os novos.
inline constexpr std::size_t kFactoryV1Count = 25;
// Os 68 primeiros são da versão 2 em diante (marcadores "2", "3" e "4"); a partir do 69º vêm os "Clássicos" (marcador "5").
inline constexpr std::size_t kFactoryV4Count = 68;
// Os 85 primeiros existem desde o marcador "5"; o marcador "6" só revisa presets (sem novos).
inline constexpr std::size_t kFactoryV5Count = 85; // "5" e "6"
// Presets de fábrica cujos valores foram revisados depois de publicados (o app reescreve só estes em bibliotecas antigas).
// Revisão 3: "Demônio" estava ininteligível. Revisão 4: ajuste por reconhecimento de fala (Whisper) dos presets com muito
// eco/reverb/flanger ou timbre extremo (docs/testes.md). O marcador de versão da biblioteca é "8" (revisão 8: ícones únicos; revisão 7: 6 presets Mulher 1,85 / Voz grossa −4,5, com Salão e Coro) (revisão 5: 17 presets "Clássicos" medidos no Clownfish; revisão 6: Demônio, Fantasma, Gigante, Monstro, Terror, Espacial e Catedral voltam a soar fortes, escolhidos após o teste de ouvido).
inline constexpr const char* kFactoryRevised[] = {
    "factory.jogo.demonio",
    "factory.ambiente.catedral",
    "factory.efeito.espacial",
    "factory.efeito.terror",
    "factory.jogo.fantasma",
    "factory.ambiente.caverna",
    "factory.ambiente.estadio",
    "factory.efeito.reverberacao",
    "factory.cinema.trailer-epico",
    "factory.efeito.subaquatica",
    "factory.cinema.sussurro",
    "factory.efeito.metalica",
    "factory.jogo.mago-antigo",
    "factory.efeito.eco",
    "factory.cinema.vilao-sombrio",
    "factory.ambiente.corredor",
    "factory.voz.alienigena",
    "factory.voz.gigante",
    "factory.voz.monstro",
    // Revisão 8: só trocaram de ícone (antes repetiam o mesmo desenho de outros presets).
    "factory.cinema.computador-de-bordo",
    "factory.classico.atari",
    "factory.classico.clone",
    "factory.classico.eco-forte"};
inline constexpr const char* kFactoryFolder = "Fábrica";
} // namespace vc
