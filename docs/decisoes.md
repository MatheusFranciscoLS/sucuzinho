# Decisões do projeto

Registro curto de decisões. Cada item separa **comprovado** (visto na fonte, com data) de **inferido**.

## 02/12/2026 — Fase 1: licenças e versões da stack

| Biblioteca | Versão fixada | Licença | Comprovado | Inferido |
|---|---|---|---|---|
| JUCE | **9.0.6** (tag mais recente) | AGPLv3 ou licença comercial JUCE 9 | `LICENSE.md` da tag 9.0.6: módulos "dual-licensed under the AGPLv3 and the commercial JUCE licence". CMake mínimo 3.22. | Usar pela AGPLv3 não exige cadastro nem pagamento; o custo é manter o código do app aberto (AGPLv3) se for distribuído. |
| signalsmith-stretch | **1.4.0** | MIT | `LICENSE.txt` (MIT). README da 1.4.0 documenta `setFormantFactor`, `setFormantSemitones` e `setFormantBase` (formant com compensação de pitch). CMake próprio busca `signalsmith-linear` 0.6.4 (MIT). | Qualidade do formant é "menos afiada que PSOLA" (palavras do README); vamos medir no teste de escuta. |
| RNNoise | **v0.2** (opcional, ainda não incluído) | BSD-3-Clause | `COPYING` do repositório xiph/rnnoise (BSD de 3 cláusulas). | Os pesos do modelo são baixados à parte no build oficial; tratar isso quando a redução de ruído entrar. |

**Decisão:** a stack do CLAUDE.md continua válida, com uma mudança: **JUCE 9.0.6 em vez de JUCE 8**, porque o 9 já
saiu, mantém a mesma licença (AGPLv3) e é a linha com suporte atual (ferramentas novas como o VS 2026).
Plano B (miniaudio + Dear ImGui) não é necessário.

## 02/12/2026 — Estrutura do código

- `vc_dsp/`: biblioteca estática só com C++20 padrão + signalsmith-stretch. Sem JUCE, sem UI, sem dispositivo.
  Serve ao app hoje e a um possível APO no futuro.
- `app/`: app JUCE (GUI + áudio). Depende de `vc_dsp`.
- `tests/`: executável de testes com Catch2 v3 (BSL-1.0, grátis), testa `vc_dsp` sem JUCE.
  Escolhido Catch2 em vez de JUCE UnitTest para os testes de DSP não dependerem do JUCE.

## 02/12/2026 — Smart App Control (Controle Inteligente de Aplicativos)

- **Comprovado:** com ele ligado (`VerifiedAndReputablePolicyState=1`), o Windows bloqueou o `vc_tests.exe` (log CodeIntegrity,
  eventos 3033/3077/3118). Inferido: a primeira configuração com JUCE falhou pelo mesmo motivo (`juceaide.exe`).
- **Decisão do dono:** desligado por ele mesmo (estado agora `0`). Assinatura paga está fora (regra de custo zero).
- **Inferido / pendência para a etapa 6:** em PCs de outras pessoas com o recurso ligado, o app sem assinatura
  pode ser bloqueado. Avaliar opções gratuitas antes do instalador.

## 02/12/2026 — Nomes de teste só em ASCII

O `ctest` passa o nome do teste pela linha de comando e o Windows corrompe acentos ("silêncio" virou "sil�ncio"),
então o teste não era encontrado. Regra: nomes em `TEST_CASE` sem acento; comentários e mensagens podem ter.

## 02/12/2026 — Etapa 2: motor de áudio
- **Segurança contra vazamento de áudio (comprovado no código do JUCE 9.0.6):** quando um dispositivo some,
  `AudioDeviceManager::audioDeviceListChanged` reabre a configuração e, se falhar, o **padrão do Windows**;
  `setCurrentAudioDeviceType` também abre os padrões. Por isso: (1) o app abre os dispositivos só com
  `initialise(xml, selectDefaultDeviceOnFailure=false)`; (2) a thread de áudio só copia o microfone para a saída
  quando a mensagem confirma que o par aberto é exatamente o escolhido; caso contrário, sai silêncio e o
  dispositivo é fechado. Assim o microfone nunca vai parar nas caixas de som por engano.
- **Modos oferecidos:** Normal (WASAPI compartilhado, padrão) e Baixa latência (WASAPI com IAudioClient3).
  Exclusivo fica de fora: ele tomaria o microfone e impediria outros apps de usá-lo.
- **Reconexão:** um timer de 1 s confere se o microfone e a saída escolhidos ainda existem e reabre quando
  voltam. Erro de configuração (ex.: taxas diferentes) só é tentado de novo quando a lista de dispositivos muda.
- **Registro:** `%APPDATA%\VoiceChanger\engine.log` guarda só as mudanças de estado (ligado/parado), para
  diagnosticar problemas do usuário. Configuração em `%APPDATA%\VoiceChanger\VoiceChanger.settings`.
- **`tools/vc_probe`:** ferramenta de medição real (nível no CABLE Output e latência do cabo). Não vai no instalador.
- **Achado (comprovado):** o caminho dentro do VB-Cable custa ~120 ms além dos buffers informados.
  **Inferido, a verificar:** o painel de controle do VB-Cable tem ajuste de latência interna que pode reduzir isso.
  Mudar configuração de driver é decisão do dono; fica para uma fatia própria com medição antes e depois.
