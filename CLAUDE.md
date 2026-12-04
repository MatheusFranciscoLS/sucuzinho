# Sucuzinho (antes VoiceChanger) — alterador de voz em tempo real e gravador para Windows

App desktop próprio, inspirado nas funções do Clownfish Voice Changer (só como referência de funcionalidade:
nada de código, nomes ou visual copiados). Este arquivo é a fonte de verdade do projeto. Ele substitui o prompt
original longo; decisões novas entram em `docs/decisoes.md`.

## Regras do dono
- **Custo zero.** Só ferramentas, bibliotecas e serviços gratuitos. Nada de assinatura, certificado pago ou nuvem paga.
- **Funciona offline.** Efeitos tradicionais 100% locais. Áudio do usuário nunca sai do PC.
- **Nada simulado.** Todo botão funciona de verdade; nenhum teste, benchmark ou compatibilidade declarados sem
  terem sido executados. Medições reais vão para `docs/testes.md`.
- **Economia de tokens.** Trabalhar em fatias verticais pequenas, testar, fazer commit e seguir em frente.
  Sem relatórios intermediários longos e sem pesquisa além do necessário para decidir. Subagentes, deep-research
  e brainstorming só quando houver motivo concreto. Das skills Superpowers, usar TDD, systematic-debugging e
  verification-before-completion.
- Explicar ao dono em português simples; perguntar apenas o que for decisão dele.

## Stack (gratuita) — conferir licenças na Fase 1 antes de fixar
| Parte | Escolha | Licença | Por quê |
|---|---|---|---|
| Linguagem/build | C++20 + CMake + MSVC (VS Build Tools) | grátis | baixa latência, sem pausa de garbage collector no áudio |
| Áudio, UI e DSP base | JUCE 9 (9.0.6) | AGPLv3 (código do app fica aberto) | WASAPI/ASIO, troca de dispositivo, módulo DSP (reverb, chorus, compressor, gate, filtros, waveshaper), UI profissional |
| Pitch e formant | signalsmith-stretch | MIT | pitch shift de qualidade com formant, só cabeçalhos |
| Redução de ruído (opcional) | RNNoise | BSD | leve, local |
| Microfone virtual | VB-Cable (Pack46, instalado) | donationware; pode ir no instalador com crédito à VB-Audio | driver próprio exigiria certificado EV pago |
| Testes | JUCE UnitTest ou Catch2 | grátis | testes de DSP, presets e pastas |
| Instalador | Inno Setup 6 | grátis | instala, desinstala e preserva presets do usuário |
| IA (v2) | ONNX Runtime + modelo tipo RVC | MIT (o modelo varia) | só depois do núcleo pronto e opcional |

Plano B, se a AGPL do JUCE for problema: miniaudio (MIT-0) + Dear ImGui (MIT) + DSP próprio.

## Fluxo de áudio
Microfone (WASAPI) → cadeia de efeitos (ordem configurável) → saída "CABLE Input" (VB-Cable) → outros apps
escolhem "CABLE Output" como microfone. Monitoração opcional no fone, com proteção contra microfonia.
Thread de áudio sem alocação, sem lock e sem I/O; parâmetros trocados de forma atômica e suavizados
(sem estalo na troca de preset).

## Integração com outros apps (decidido em 02/12/2026)
- **v1: cabo virtual (VB-Cable).** O app envia o áudio para "CABLE Input". No Discord, OBS ou jogo, o usuário escolhe
  "CABLE Output" como microfone. É estável e roda como app comum, sem nada dentro do motor de áudio do Windows.
  O app detecta se o VB-Cable está instalado e, se não estiver, orienta o usuário.
- **Depois da v1 (experimental): "modo sistema" via APO**, que afeta todos os apps sem trocar o microfone, como o
  Clownfish parece fazer. Referência aberta: Equalizer APO (GPL). Riscos conhecidos: atualizações do Windows
  bloqueiam APOs, o motor de áudio fica instável ao reiniciar, anti-cheats podem acusar e um erro nosso derruba o
  som do PC inteiro.
- **Medir o som do Clownfish é permitido** (decidido em 03/12/2026, a pedido do dono): tocar uma frase de teste por ele, gravar a
  saída e medir tom, timbre, eco etc. para copiar o *resultado sonoro* dos presets. A página oficial do Clownfish publica a
  licença **MIT** (conferido em 03/12/2026), então a licença não é obstáculo; mesmo assim **não copiamos código, nomes ou
  visual** para o VoiceChanger (que é AGPL) e não precisamos desmontar nada: medir a saída basta. Os mecanismos do Windows são documentados.
- Por isso o DSP fica numa **biblioteca própria (`vc_dsp`) sem dependência de UI nem de dispositivo**: o mesmo
  código serve ao app de hoje e a um APO no futuro.

## Escopo da v1 (nesta ordem; cada etapa compila e passa nos testes antes da próxima)
1. Esqueleto: CMake + JUCE + teste rodando + `git init`.
2. Motor: mic → passthrough → CABLE Input; seletor de dispositivos, sample rate, buffer, medidores de entrada e
   saída, reconexão quando o dispositivo cai, medição de latência (processamento e total).
3. Efeitos: pitch, formant, EQ de 3 bandas + filtros, noise gate, compressor, reverb, echo/delay, chorus,
   flanger, distorção, modulação (ring/tremolo), volume. Cada um com teste de DSP.
4. Presets: JSON versionado (id, nome, descrição, categoria, ícone, datas, versão, efeitos, parâmetros, ordem),
   migração de versão, validação na importação, caminhos relativos. Biblioteca com pastas e subpastas
   ilimitadas, mover, duplicar, renomear, favoritos, busca, ícones (internos e imagens importadas),
   exportar/importar pasta como pacote zip, backup automático e salvamento automático.
   Presets de fábrica audíveis (lista no fim deste arquivo).
5. Interface: Dashboard, Biblioteca, Editor (ligar/desligar, sliders + campo numérico, restaurar padrão,
   reordenar, gravar e ouvir teste, salvar como novo ou sobrescrever) e Configurações.
6. Instalador + manual + guia de configuração do Discord e do OBS (só depois de testados de verdade).

## Fica para depois da v1 (não fazer agora)
IA de conversão de voz · plugins VST3/CLAP · atualização automática · compartilhamento online de presets ·
iniciar com o Windows e atalhos globais (entram se sobrar tempo na etapa 5).
Deixar apenas a interface `IVoiceProcessor` preparada para encaixar IA e plugins depois.

## Presets de fábrica
Vozes: masculina grave, masculina profunda, masculina aguda, feminina, infantil estilizada, robótica,
alienígena, monstro, gigante, personagem de desenho, sintética, narrador, distorcida.
Efeitos: rádio comunicador, megafone, telefone, eco, reverberação, distorção, subaquática, espacial, metálica,
criatura, transmissão antiga, terror.

## Ambiente (02/12/2026)
Windows 11 Pro · headset HyperX Cloud III (mic + fone) · Git, gh, Node, winget ok ·
VS Build Tools 2026 (C++), CMake, Python 3.13, Inno Setup 6 e VB-Cable instalados nesta data.
