# Decisões do projeto

Registro curto de decisões. Cada item separa **comprovado** (visto na fonte, com data) de **inferido**.

## 02/12/2026 — Fase 1: licenças e versões da stack

| Biblioteca | Versão fixada | Licença | Comprovado | Inferido |
|---|---|---|---|---|
| JUCE | **9.0.6** (tag mais recente) | AGPLv3 ou licença comercial JUCE 9 | `LICENSE.md` da tag 9.0.6: módulos "dual-licensed under the AGPLv3 and the commercial JUCE licence". CMake mínimo 3.22. | Usar pela AGPLv3 não exige cadastro nem pagamento; o custo é manter o código do app aberto (AGPLv3) se for distribuído. |
| signalsmith-stretch | **1.4.0** | MIT | `LICENSE.txt` (MIT). README da 1.4.0 documenta `setFormantFactor`, `setFormantSemitones` e `setFormantBase` (formant com compensação de pitch). CMake próprio busca `signalsmith-linear` 0.6.4 (MIT). | Qualidade do formant é "menos afiada que PSOLA" (palavras do README); vamos medir no teste de escuta. |
| RNNoise | **v0.2** (incluído em 03/12/2026) | BSD-3-Clause | `COPYING` do repositório xiph/rnnoise (BSD de 3 cláusulas). | O tarball de release do GitHub já traz o modelo (`rnnoise_data.c`), fixado por SHA-256 em `cmake/deps.cmake`. |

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

## 02/12/2026 — Etapa 3: efeitos
- **Arquitetura:** `vc_dsp` tem `Effect` (parâmetros atômicos + suavização de ~25 ms), 11 efeitos e `EffectChain`
  (ordem configurável, liga/desliga com cruzamento de um bloco). Nada de alocação, lock ou I/O no `process()`.
  Ordem padrão: ruído, tom/formant, distorção, modulação, EQ, compressor, coro, flanger, eco, reverb, volume.
- **Tom e formant são um módulo só** (`PitchFormant`): usam a mesma análise do signalsmith-stretch. Parâmetros: tom (st),
  formant (st) e "manter timbre". Com manter timbre ligado (padrão) o formant é absoluto (0 = timbre original).
- **Liberação do redutor de ruído** = tempo para o ganho cair 60 dB (a constante de tempo pura fechava devagar demais:
  só -44 dB depois de 0,5 s); ataque = tempo até 90%. Compressor usa constantes de tempo clássicas, detector RMS de 5 ms.
- **Testes de DSP rodam em Release**: o README do signalsmith-stretch avisa que Debug fica até 10x mais lento.
- **Painel de efeitos gerado dos `ParamInfo`** (liga/desliga, slider, "Padrão") já está no app: é a base do Editor da etapa 5.
  Estado dos efeitos ainda não é salvo (presets entram na etapa 4).
- **Motor:** o microfone entra em mono (média dos canais), passa pela cadeia e vai igual para os dois canais da saída;
  `ScopedNoDenormals` na thread de áudio.

## 03/12/2026 — Etapa 4: presets e biblioteca
- **Bibliotecas novas (ambas MIT, só cabeçalho/C, grátis):** nlohmann/json 3.12.0 (JSON) e miniz 3.1.2 (zip). Fixadas em `cmake/deps.cmake`.
- **Formato:** arquivo `.vcpreset` (JSON, UTF-8) com `schema: "voicechanger.preset"`, `version: 1`, id, nome, descrição, categoria, ícone,
  favorito, fábrica, datas e `effects` (a ORDEM da lista é a ordem de processamento; cada item tem `effect`, `enabled`, `params`).
  Migração: `MigrationStep{from, apply}` em cadeia (v1 é a primeira versão, então a lista real está vazia; o mecanismo é testado com passos simulados).
  Versão mais nova que o app é recusada com mensagem clara. Valores fora da faixa são limitados com aviso; efeito/parâmetro desconhecido,
  duplicado, nome vazio, id estranho, ícone com caminho inseguro e arquivo maior que 256 KB são erros.
- **Ícones:** `builtin:<nome>` (30 internos) ou `file:icons/<hash>.png|jpg` (imagem importada, PNG/JPEG conferidos pelos bytes iniciais, até 2 MB,
  nome = hash do conteúdo; caminho sempre relativo à biblioteca).
- **Biblioteca em disco** (`%APPDATA%\VoiceChanger\Presets`): uma pasta de verdade para cada pasta lógica (profundidade livre), um arquivo por preset.
  Pastas que começam com `.` são do sistema (`.lixeira` = tudo que o usuário apaga vai para lá, `.backups/<id>/` = últimas 10 versões de cada preset sobrescrito).
  Escrita sempre atômica (arquivo temporário + troca). Arquivo quebrado vira "aviso" na lista, nunca derruba nem é apagado.
- **Pacote zip** (`manifest.json` + `presets/...` + `icons/...`): importação nunca extrai para o disco direto. Recusa caminhos inseguros (`..`, absolutos, `\`, `C:`),
  mais de 5000 arquivos ou mais de 50 MB descompactado (zip-bomb), reconfere cada preset e cada imagem, refaz os nomes dos ícones pelo conteúdo e gera id novo
  quando o id já existe. O pacote entra numa pasta nova (nunca sobrescreve).
- **Backup automático:** zip da biblioteca inteira no máximo 1 vez por dia ao abrir o app, guardando os 10 últimos (`%APPDATA%\VoiceChanger\Backups`).
  **Salvamento automático:** o estado atual dos efeitos vai para `current.json` (a cada segundo, só se mudou) e volta ao abrir o app.
- **Fábrica:** 25 presets (13 vozes + 12 efeitos) com id fixo `factory.voz.*` / `factory.efeito.*`, instalados na 1ª execução em `Fábrica/Vozes` e `Fábrica/Efeitos`.
  "Restaurar fábrica" regrava os originais (mantendo o favorito) sem duplicar. Os de fábrica não têm "Sobrescrever" (use "Salvar como novo").
- **No app (mínimo da etapa 4):** barra com lista de presets, "Salvar como novo", "Sobrescrever", "Restaurar fábrica". A tela completa da Biblioteca
  (pastas, busca, favoritos, ícones, importar/exportar) é a etapa 5; a lógica já existe e está testada em `vc_core`.
- **Trocar de preset em pleno áudio não estala:** os parâmetros são suavizados e o liga/desliga cruza um bloco (testado: degrau máximo < 0,05 num seno de 0,4).

## 03/12/2026 — Etapa 5: interface
- **4 telas** (abas): **Painel** (preset ativo com ◀ ▶ e favorito, chave geral, favoritos de um clique, medidores, estado do áudio),
  **Biblioteca** (pastas, busca sem acento, só favoritos, categoria, ícones, mover/duplicar/renomear/apagar, importar/exportar zip),
  **Editor** (efeitos do preset atual: liga/desliga, slider com campo numérico, padrão, ▲▼ para a ordem; salvar como novo, sobrescrever, desfazer; teste de voz),
  **Configurações** (dispositivos, fone do teste, iniciar com o Windows, pastas, backup agora, restaurar fábrica).
- **`AppState`** guarda a biblioteca, o preset atual, o salvamento automático e o backup diário; as telas só escutam `ChangeBroadcaster`. Um preset "em uso" é
  marcado como **modificado** quando a cadeia difere dele (comparação com uma cadeia de rascunho).
- **Chave geral do Painel**: "Microfone mudo" e "Efeitos ligados". A cadeia roda sempre; a mistura original/efeito e o mudo usam rampa de um bloco (sem estalo).
- **Teste de voz** (Editor): grava até 10 s da voz original e da processada dentro do callback (buffers alocados antes, sem alocação no áudio) e toca no **fone**
  por um segundo dispositivo (`TestPlayer`). Recusa o CABLE Input e a saída do motor, para o teste nunca ir para o Discord/OBS.
- **Iniciar com o Windows**: chave `HKCU\...\Run` (sem administrador); desligar remove a chave. **Apagar** (preset ou pasta) sempre vai para `.lixeira` da biblioteca.
- **Ícones internos** são emoji do Windows desenhados em quadrado colorido (30 opções); imagens importadas são PNG/JPEG recortadas em quadrado.

## 03/12/2026 — Etapa 6: instalador, manual e guias
- **Instalador:** Inno Setup 6 (`installer/VoiceChanger.iss`, gerado por `installer/build-installer.ps1`), em português do Brasil. Instala **só para o usuário** (sem administrador;
  a janela deixa escolher "para todos"), cria Menu Iniciar, atalho opcional na Área de Trabalho e opção "iniciar com o Windows" (mesma chave do botão do app).
  Sem assinatura digital (certificado pago): o Windows pode mostrar "editor desconhecido"; está explicado no manual.
- **VB-Cable NÃO vai dentro do instalador.** A licença do VB-Audio é por doação e redistribuir o pacote exigiria autorização deles; o instalador só **detecta**
  (pasta `Program Files\VB\CABLE`) e, se faltar, avisa na tela final e oferece abrir a página oficial. (A regra do projeto dizia "pode ir no instalador com crédito"; ficou como "link" por segurança jurídica.)
- **AGPLv3:** `LICENSE` (texto oficial) na raiz e no instalador, `THIRD-PARTY-NOTICES.txt` (JUCE, signalsmith-stretch e signalsmith-linear, nlohmann/json, miniz) e
  `codigo-fonte.zip` (git archive do último commit) dentro da pasta do programa, para cumprir a oferta de código-fonte quando você distribuir o instalador.
- **Desinstalar** pergunta se apaga presets/backups/configurações (`%APPDATA%\VoiceChanger`); o padrão, inclusive no modo silencioso, é **guardar**.
- **Guias do Discord e do OBS** foram escritos com o caminho técnico medido (cabo entrega a voz processada), mas os cliques de menu **não foram executados**:
  o OBS não está instalado e o Discord não foi operado por mim. Cada guia diz isso no topo.

## 03/12/2026 — Rodada de melhorias (1/n): mais presets
- Pedido do dono (editor de vídeo/áudio): app mais profissional e moderno, com mais presets. Esta fatia: **68 presets** em 8 categorias (pastas `Fábrica/<categoria>`).
- O marcador `.fabrica-instalada` agora guarda a versão do conjunto ("2"). Biblioteca antiga (marcador vazio = versão 1, 25 presets) recebe **só os 43 novos** ao abrir o app; o que o usuário apagou de propósito não volta. "Restaurar fábrica" (Configurações) regrava os 68.
- A lista de fábrica só cresce no fim (`kFactoryV1Count = 25`), para essa atualização funcionar.

## 03/12/2026 — Rodada de melhorias (2/n): visual e atalhos
- **Visual:** tema escuro vetorial próprio (`Theme.cpp`, LookAndFeel do JUCE): chaves liga/desliga estilo "switch", sliders finos (preenchem a partir do zero quando o parâmetro é bipolar, como tom e EQ), abas com sublinhado, rolagem fina, caixas arredondadas.
  Fonte: **Segoe UI Variable** (já vem no Windows 11; reserva Segoe UI). Não baixei a fonte Inter: o app é só para Windows, a Segoe já está instalada, não há licença nem arquivo extra para distribuir. Inter (OFL) fica como opção futura.
  Medidor de nível: degradê verde/amarelo/vermelho na régua de dB, marcas, **pico retido** (1,2 s) e aviso **ESTOUROU** (≥ -0,5 dB, 1,5 s). Painel sem favoritos mostra 12 sugestões em vez de um cartão vazio.
- **Atalhos globais** (pedido do dono: trocar a voz sem trocar o microfone no Discord): nova aba **Atalhos**. Em vez de `RegisterHotKey` (que "rouba" a tecla dos outros apps e não avisa quando solta), o estado das teclas é lido 40x/s
  (`GetAsyncKeyState`), o que permite o modo **segurar para alterar**. Ações: ligar/desligar voz alterada, segurar para alterar, mudo, próximo e anterior preset. Combinações configuráveis (captura ao clicar), sem duplicatas, letras exigem Ctrl/Shift/Alt.
  Guardado em `VoiceChanger.settings` (`hk.*`). Limite conhecido: o Windows não deixa ler teclas quando a janela da frente roda como administrador.
- **Correção:** a biblioteca calculava a pasta de cada preset com `fs::relative`, que resolve redirecionamentos do Windows (AppData virtualizado) e dava caminhos como `../../..`; agora usa `lexically_relative`.

## 03/12/2026 — Rodada de melhorias (3/n): nivelamento, limitador, soundboard
- **Pesquisa:** `docs/melhorias.md` (quadro de recursos de outros programas, com aviso de fontes de baixa qualidade).
- **Limitador de saída** (`vc::Limiter`): lookahead de 1,5 ms, teto -1 dBFS, release 80 ms, garantia matemática de que nenhum pico passa do teto (testada). Sempre no caminho do áudio; "desligado" só sobe o teto para +24 dB, para o atraso não mudar (1,5 ms somados à latência mostrada).
- **Nivelamento dos presets:** cada preset de fábrica ganhou, no fim da cadeia, um efeito Volume calculado por medição (RMS de duas vogais sintéticas, 125 e 210 Hz) para ficar com o mesmo volume médio da entrada (±0,25 dB; teste exige ±0,6 dB). É aproximação: voz real e ouvido podem discordar. Para recalcular, rode `vc_tests "[.medicao]"` com a tabela `kTrimDb` zerada.
- **Soundboard:** `vc::ClipPlayer` (DSP puro, 24 posições, 8 vozes, sem alocação/lock no áudio; troca de som segura: o antigo só é liberado 60 s depois) + `Soundboard` (arquivos copiados para `Sounds`, lista em `soundboard.json`, só nomes simples vindos do JSON) + aba própria. Os sons entram **depois** do mudo e dos efeitos de voz e **antes** do limitador. Atalhos por som usam o mesmo mecanismo dos atalhos globais (índices depois das 5 ações).
- **Achado de medição:** um tom de 0,5 de amplitude (-6 dBFS) enviado direto ao CABLE Input chega ao CABLE Output com pico **-11,7 dBFS**: o próprio cabo/volume do Windows reduz ~5,7 dB, independente do app (`vc_probe tone`). Veja o guia do Discord.

## Pendências de polimento (registradas, não esquecidas)
1. **Latência total:** driver 40 ms + Tom e formant 120 ms + VB-Cable ~120 ms. Tentar blocos menores no signalsmith (configure) e ouvir a diferença;
   investigar o ajuste do VB-Cable; modo de baixa latência do WASAPI (falha com este par por taxas diferentes).
2. **Volume com "manter timbre"** cai até ~6 dB em subidas de tom: compensar com ganho automático lento.
3. **Distorção sem oversampling:** pode ter aliasing audível em ganhos altos; avaliar 2x/4x depois de ouvir.
4. **Reverb/coro/flanger** são mono por canal; estéreo de verdade só se o app passar a ter entrada estéreo.
5. **Smart App Control** pode bloquear o app em outros PCs (etapa 6).
6. **Presets de fábrica:** só foram checados por medição (nível, tom, filtros), não "de ouvido". Afinar valores depois de você ouvir cada um.
7. **Biblioteca (etapa 5):** falta a tela com pastas, busca, ícones, importar/exportar zip e "salvar nome" com validação visual; a lógica já está pronta.
8. **"Restaurar fábrica"** não pede confirmação ainda; "Salvar como novo" só aceita nome (sem escolher pasta/categoria).
9. **Monitoração ao vivo** (ouvir a própria voz com efeito enquanto fala): não existe; só o teste gravado. Exige 2º dispositivo com buffer entre relógios + proteção contra microfonia.
10. **Atalhos globais** (ligar/desligar de dentro de um jogo) e **bandeja do sistema**: não feitos.
11. **Biblioteca:** sem arrastar e soltar (mover é por menu), sem pré-visualização do som e sem desfazer apagar (a lixeira é uma pasta; restaurar é à mão).
12. **Visual:** tema escuro simples da própria JUCE; sem ícones nos botões; falta revisar contraste/tamanhos de fonte e a janela em telas pequenas.
13. **Instalador:** testado só em modo silencioso. Falta rodar a janela completa (textos, tela final sem VB-Cable, tarefa "iniciar com o Windows", pergunta de apagar dados) e testar em outro PC/usuário.
14. **Guias Discord/OBS:** validar passo a passo com os programas abertos (e corrigir nomes de menus) e testar o jogo/anti-cheat que você usa.
15. Volume entre presets varia de -11 a +9 dB (Distorção, Orc e Monstro mais altos; Alienígena e Subaquática mais baixos): normalizar por medição.
16. Atalhos: sem bipe diferente por preset; não há ícone na bandeja; nenhum atalho para "ouvir a si mesmo". Hotkey de mouse/gamepad não existe.
17. Controles de parâmetros discretos (Tipo da distorção/modulação) ainda são sliders 0/1/2: trocar por caixa de seleção.
18. Sem de-esser, EQ paramétrico, redução de ruído por IA (RNNoise), escutar a si mesmo e medidor LUFS: ver `docs/melhorias.md`.
19. Soundboard: formatos pela biblioteca do JUCE (WAV/AIFF/FLAC/OGG Vorbis; MP3/WMA/AAC via Windows) + OGG Opus pelo decodificador próprio (`vc_core/OggOpus`, só mono/estéreo); sem recorte/edição do trecho, sem "tocar em loop", sem pastas de sons.

## Rodada 4 (03/12/2026): OGG Opus no Soundboard
- O dono tentou adicionar um .ogg do WhatsApp ao Soundboard e não salvou: era **OGG Opus**, e o JUCE só lê OGG Vorbis.
- Decisão: adicionar **libopus 1.5.2** (BSD-3, grátis, fixada em `cmake/deps.cmake`) e um leitor de contêiner OGG próprio e pequeno (`vc_core/src/OggOpus.cpp`), usado como segunda tentativa quando o JUCE não abre o arquivo. Crédito em `THIRD-PARTY-NOTICES.txt`.
- Isto **não** é a redução de ruído (RNNoise), que continua para depois.

## Rodada 5 (03/12/2026): redução de ruído (RNNoise)
- **RNNoise 0.2** (BSD-3) compilado em C puro (sem SIMD) por um alvo CMake nosso (o projeto usa autotools). O tarball não traz `os_support.h` (vem do Opus): um cabeçalho mínimo em `cmake/rnnoise_shim/` define só o `OPUS_CLEAR`. Código do app em `vc_dsp/NoiseSuppressor` (sem JUCE).
- Quadros de 480 amostras a 48 kHz. Em 44,1/96 kHz etc. reamostra com sinc de janela (Blackman-Harris) para 48 kHz e de volta; atraso fixo e inteiro em amostras do dispositivo.
- **Atraso medido: 30 ms** (10 ms de quadro + 20 ms de sobreposição interna do RNNoise, medido correlacionando fala real com a saída). Por isso a função começa **desligada** e não gasta CPU nem atraso quando desligada.
- Ligar/desligar tem rampa de ~20 ms e só mistura o sinal tratado depois que a rede "encheu" (senão haveria um buraco de silêncio no começo).
- Age **antes** da cadeia de efeitos. A gravação de teste do Editor continua usando o microfone cru como "original".
- Atalho Ctrl+Shift+F7 (ligar/desligar); intensidade 0-100 % no Painel.
- Pendência 20: em CPU, o RNNoise usa o caminho genérico em C (sem AVX2). Mede ~4 % de um núcleo; não otimizado.

## Rodada 6 (03/12/2026): inteligibilidade de todos os presets
- O dono pediu testar de verdade os demais presets. Em vez de adivinhar, medi com reconhecimento de fala offline (faster-whisper `base`, gratuito) sobre uma fala pt-BR sintética: ver `docs/testes.md` e `tools/medicao/`. Regra adotada para presets de fábrica: **nota limpa >= ~92** e, com ruído de 8 dB, não cair a ~0 sem motivo; dentro disso, manter o máximo de efeito.
- 19 presets revisados (revisão "4" do marcador de fábrica): eco/reverb/flanger/coro reduzidos e pitch/formant menos extremos em Alienígena, Gigante e Monstro; Demônio já refeito na revisão 3.
- Pendência 21: avaliar com **mais vozes** (só há uma voz pt-BR sintética instalada) e, sobretudo, com **ouvido humano**; o número do Whisper é só uma régua.

## Rodada 7 (03/12/2026): fontes e Clownfish
- O dono reprovou vários presets na escuta (ver `ouvido-do-dono-manda`) e pediu copiar o que "o pessoal usa" e o que o Clownfish faz. Pesquisei receitas públicas (tom/timbre/distorção/reverb longo; ring mod para alienígena) e montei candidatos A-D por preset numa página de escuta; o dono escolhe.
- Regra do `CLAUDE.md` sobre o Clownfish trocada: **medir a saída dele é permitido; descompilar continua fora** (licença; ser grátis não dá permissão). Instalar o Clownfish exige driver de áudio e aprovação de administrador (UAC), então só com o dono no PC.

## Rodada 8 (03/12/2026): presets Clássicos
- Pedido do dono: "pode colocar todos iguais o Clownfish". Criada a categoria **Clássicos** (17 presets, marcador de fábrica "5"), medidos no Clownfish 2.15 pela saída (tom, eco, robô, clone etc.); distância espectral 0–1 dB nos exatos; aproximados: eco forte, rádio velho, voz dobrada, mutação ×3 e atari. **Alienígena do Clownfish não foi reproduzido** (algoritmo desconhecido); mantemos o nosso.
- Eco aceita 1 ms (era 20) para reproduzir salão/dobra.
- Demônio, Fantasma, Gigante, Monstro e Terror têm novas candidatas (rodada 2, letras D–F) com o que foi aprendido; o dono pediu "deixe o que você acha correto": adotados (marcador "6") Demônio, Fantasma e Gigante = versões antigas fortes (o dono preferiu), Monstro = rosnado com tremor 38 Hz (diferente do Gigante), Terror = tremor lento + coro, Espacial = flanger forte + eco rítmico, Catedral = reverb 65 %. Alienígena mantido. Escolhas por medição e pelo feedback do dono, não por ouvido meu; níveis remedidos (±0 dB).

## Rodada 9 (03/12/2026): ajustes que o dono realmente usa
- Captura do dono: Custom pitch **1,85** (mulher; ele também usa 1,90) e **−4,5** (voz grossa), com os efeitos Town hall e Chorus. Medido: o slider é em semitons, tom e timbre juntos (0,1 dB de diferença do nosso `pitch=formant`). Os efeitos do Clownfish são exclusivos (o dono confirmou que não usa juntos).
- 6 presets novos em Clássicos (marcador "7", total 91): Mulher (1,85), +Salão, +Coro; Voz grossa (−4,5), +Salão, +Coro. Níveis ajustados (±0,1 dB).

## Rodada 10 (03/12/2026): atraso do tom
- Janela do signalsmith reduzida de 120 ms (padrão) para **50 ms** (intervalo 12,5 ms): atraso do efeito de Tom 120 → 50 ms. Medido na fala de teste contra o Clownfish: mesma distância espectral (0,1 dB no 1,85; 0,5 dB no +8) e nota do reconhecedor equivalente; com 40 ms piora (0,5 e 1,3 dB). Gasta menos CPU (0,65 s contra 0,95 s para 45 s de áudio).
- Efeito colateral: testes sintéticos (senoide, vogal de 125 Hz) ficaram sensíveis; tolerâncias ajustadas (faixa de ±1,5 % para o pico de um tom puro; vogal de 200 Hz) e o nivelamento de 35 presets foi remedido.

## Rodada 11 (03/12/2026): uso diário (análise crítica, rodada A)
- Pedido do dono: implementar sozinho as melhorias da `docs/analise-critica.md`, conversando com o ChatGPT (segunda opinião) para refinar.
- **Bandeja do sistema**: ícone (microfone azul, desenhado em código), clique abre a janela, botão direito: Abrir, Voz alterada ligada, Mudo, Sair. **Fechar a janela só esconde** (a voz continua); opção em Configurações para voltar ao fechar de verdade. "Iniciar com o Windows" agora abre **minimizado** (`--minimizado`, no app e no instalador). Abrir o app de novo traz a janela que já existe.
- **Falso "modificado"**: depois de atualizar os presets de fábrica, o estado salvo era o da versão antiga; agora o app reaplica a versão nova do preset ativo (uma vez, só se for de fábrica).
- Painel: botões **Mulher 1,85 / Grossa −4,5 / Zerar** ao lado do pitch de saída; cartão "Usados recentemente" ocupa uma linha quando vazio.
- Ícones únicos para Computador de bordo, Atari, Clone, Mago antigo, Eco forte, Estádio, Sussurro (marcador de fábrica "8").
- Verificado: build, 131 testes, abrir/fechar/reabrir (processo continua vivo ao fechar; segunda abertura traz a janela) e captura da tela. **Não verificado:** o ícone aparecer na bandeja do Windows (só vi o ícone na barra de título) e o menu da bandeja com o mouse.

## Rodada 12 (03/12/2026): guia de primeira abertura e pré-escuta
- Segunda opinião do ChatGPT (modo "Pensar", com as 6 capturas): ficou como prioridade 1) guia de primeira abertura, 2) Painel simples e confiável, 3) Biblioteca com "experimentar". Notas dele (opinião, não teste): hierarquia visual 6/10, facilidade para iniciantes 5/10; textos secundários pequenos; cartões vazios; muitos botões iguais; termos técnicos no caminho principal.
- **Guia de configuração** (abre sozinho na 1ª vez; depois em Configurações > "Guia de configuração"): confere ao vivo o microfone (barra de nível + "ouvi sua voz"), o cabo virtual (instalado? saída = CABLE Input? botão para a página do VB-Cable), o fone do teste/retorno (avisa se está na saída padrão), diz o que escolher no Discord/OBS e faz um teste de 4 s (grava e toca a voz alterada só no fone).
- **Biblioteca: "▶ Ouvir"**: pré-escuta do preset selecionado sem aplicá-lo e sem mexer no motor. Grava uma frase de 4 s (1ª vez; Shift+clique regrava), passa pela cadeia do preset offline (`AppState::renderWithPreset`) e toca no fone do teste (nunca no cabo).
- Verificado: guia aparece e fecha (captura), 2ª abertura não repete; Biblioteca grava e mostra "Tocando no fone". **Não verificado por ouvido:** o som da pré-escuta e do teste do guia.
- Atalhos **Ctrl+Shift+1..9** para o 1º..9º favorito (índices depois dos sons no `Hotkeys`; configuráveis como os demais pela mesma lógica, mas a tela mostra só a lista atual). Não testado apertando as teclas.

## Rodada 13 (03/12/2026): Painel mais simples
- Seguindo o ChatGPT: "Microfone mudo" e "Efeitos ligados" viraram **um seletor de 3 estados** (Voz modificada / Voz original / Mudo; mudo em vermelho). Por dentro continuam os dois interruptores do motor e os atalhos de teclado seguem funcionando (o seletor se sincroniza). Verificado com cliques reais: o medidor de Saída vai a −inf dB no Mudo.
- Medidores técnicos (processamento, latência, canais, falhas de buffer) ficam recolhidos em **"Detalhes técnicos"**; o cartão de sugestões passou a mostrar 2 fileiras quando há espaço.
- Textos secundários do Painel 13 → 14 px e descrição da Biblioteca 12 → 13 px.

## Rodada 14 (03/12/2026): nome Sucuzinho, versões e GitHub
- O dono escolheu o nome **Sucuzinho** (logo: copo de suco com fone e fatia de limão). O app agora é uma ferramenta de **voz + gravador** (o gravador entra na 1.1.0).
- Versão 1.0.0 = tudo até aqui; cada entrega nova sobe o número (`docs/versoes.md`). Versão aparece no título da janela, em Configurações e no instalador.
- Renomeado: executável `Sucuzinho.exe`, pasta de dados `%APPDATA%\Sucuzinho` (o app **move** a pasta antiga `VoiceChanger` na primeira abertura, inclusive `.settings`, e troca a entrada "iniciar com o Windows"), instalador `Sucuzinho-Setup-<versão>.exe`. O `AppId` do instalador foi mantido: instalar por cima atualiza (o instalador apaga o `VoiceChanger.exe` e os atalhos antigos). Nomes internos de código (`vc_*`, `VoiceChangerApp`) e o formato dos arquivos `.vcpreset` não mudaram, para não quebrar presets.
- GitHub: repositório **público** (escolha do dono), releases com o instalador a cada versão grande.

## Rodada 15 (03/12/2026): Gravador (versão 1.1.0)
- Pedido do dono: gravar e editar no mesmo aplicativo, exportar WAV/MP3, salvar/reverter, marcadores coloridos na trilha (16 categorias da legenda dele). Referência de funções: Audacity (só como inspiração de recursos; nenhum código).
- **Modelo de edição puro em `vc_core` (`Recording`)**: toda edição é "trocar um trecho por outro"; o desfazer guarda só o trecho mexido (gravações longas não duplicam na memória). Mono: o app é de voz.
- **Captura longa**: fila sem trava `RecordBuffer` (thread de áudio → interface), sem perder amostra; fontes "Microfone modificado" (o que vai para o cabo, depois de efeitos/pitch/mudo/limitador) e "Microfone original". Limite de 30 min por gravação (memória).
- **Recuperação**: durante a gravação, as amostras vão sendo guardadas em `%APPDATA%\Sucuzinho\Recuperacao`; se o programa fechar, a próxima abertura oferece recuperar. Some quando o projeto é salvo.
- **MP3 sem custo**: codificador do Media Foundation do Windows (nada embutido, sem licença a pagar). WAV/FLAC/OGG pelo JUCE.
- Marcadores: ponto ou região, categoria + texto, entram no desfazer; exportados como lista .txt (início, fim, texto) e podem dividir a exportação em um arquivo por região. Textos da interface sem parênteses explicativos (pedido do dono: aspecto profissional).
- Projeto `.sucuzinho` (áudio 32 bits flutuante sem perda + marcadores). "Reverter" recarrega o último salvamento.
- Ferramentas de desenvolvimento: `--instancia-teste` (segunda janela, para testar sem fechar a do uso diário) e `--autoteste-exportar <pasta>`.

## Rodada 16 (03/12/2026): takes, vozes ao lado dos marcadores e revisão do ChatGPT
- **Pedido do dono:** gravar várias vozes em sequência, numeradas 1..N; trazer uma para trás renumera sozinho; o marcador fica sempre no início do áudio gravado; biblioteca de vozes como aba ao lado dos marcadores.
- **Decisão:** cada Gravar/Parar é um *take* (voz). O take é um trecho numerado dentro da mesma gravação (marcação `take` no modelo, fora da lista de marcadores, do .txt e da exportação por marcador). Mover um take reescreve só a região afetada (um passo de desfazer) e os marcadores acompanham o áudio. Gravar de novo com áudio existente **acrescenta** um take (mesma taxa); "Novo" começa do zero. Gravar não é edição: ao fechar o take o histórico de desfazer é zerado.
- **Marcador:** gravando, vai para o início do take atual; parado, para o início do take do cursor (ou da seleção quando ela é a voz inteira); com seleção livre continua marcando o trecho. Marcador igual no mesmo início não duplica.
- **Painel lateral:** abas Takes / Marcadores / Vozes. Vozes lista os presets (favoritos primeiro, busca) e aplica ao clicar; vale para a próxima gravação.
- **Revisão do ChatGPT (com os prints):** aceitos agora: marcadores sumindo durante a gravação (corrigido), barra de botões mais curta (lista de marcadores virou menu), indicador de gravação com número da voz, tempo e nível, aviso de "sem sinal" e de estouro. Fica para depois: atalhos globais para marcar com o jogo em primeiro plano e configuráveis, aviso de pouco espaço em disco, teste de 30 e 60 minutos, modo compacto. Não aceitos: trocar os nomes das categorias (são a legenda do dono) e renomear Tocar/Microfone original (escolha do dono).
- **Honestidade:** o Audacity foi só referência de funções. Não houve engenharia reversa nem cópia de código, nomes ou visual.

## Rodada 17 (04/12/2026): versão 1.1.2 (Gravador) e preparação da 1.2.0
- **Pedido do dono:** fazer todas as melhorias pendentes que a revisão do ChatGPT recomendou para a 1.1 (lançar como 1.1.2) e todas as da 1.2 (lançar separado, 1.2.0), sem deixar pendência. O dono decidiu manter itens que o ChatGPT sugeria cortar: normalização por loudness, corte de silêncios, redução de ruído e arrastar para reordenar.
- **Atalhos globais de marcador:** reaproveitam a classe `Hotkeys` (leitura do teclado a 40 Hz, sem tomar a tecla do outro programa), com 16 combinações configuráveis; só agem gravando. Motivo: a lista de atalhos já existia e funciona com o jogo em primeiro plano (testado), então não foi preciso registrar teclas no Windows.
- **Cores = as 16 do DaVinci Resolve**, na mesma ordem (Blue, Cyan, Green, Yellow, Red, Pink, Purple, Fuchsia, Rose, Lavender, Sky, Mint, Lemon, Sand, Cocoa, Cream). O nome do marcador no Resolve sai do EDL (`|C:ResolveColor...`). **Não confirmado dentro do Resolve:** o texto do comentário do EDL vem de fontes de terceiros; só um teste com o editor de vídeo confirma.
- **Disco:** limites 2 GB (aviso), 500 MB (aviso forte), 100 MB (para a gravação). Dados já gravados ficam no arquivo de recuperação.
- **Timecode:** taxas de quadro como frações exatas (24000/1001...), drop frame com ponto e vírgula; posições em amostras convertidas por arredondamento de 64 bits.
- **XML:** FCP7 xmeml (um clipe por voz apontando para um WAV único); os marcadores ficam no EDL, não no XML, para não arriscar a ordem dos elementos que o Resolve exige.
- **Loudness:** BS.1770 com filtro K, blocos de 400 ms, portas -70 LUFS e -10 LU; pico verdadeiro por sobreamostragem 4x (estimativa, não o filtro oficial de 48 pontos). Reamostragem própria (seno cardinal com janela Blackman-Harris, 24 cruzamentos) para exportar em 48 kHz sem depender de biblioteca.
- **Recortes que o dono não pediu mas ficaram de fora:** ligar/desligar categoria de marcador (sem uso claro), renomear categorias (são a legenda do dono).

## Rodada 18 (04/12/2026): revisão visual do ChatGPT sobre a 1.2.0
- Enviados 7 prints (Painel, Biblioteca, Editor, Gravador, Soundboard, Atalhos, Configurações com o caminho do usuário ocultado). Veredito: base visual coerente; refinar, não refazer.
- **Aceito e feito na 1.2.0:** o botão passou de "Entregar ao Resolve" para **"Gerar pacote para o Resolve"** (não promete o que ainda não foi validado no Resolve); a aba Atalhos agora diz onde ficam os atalhos de marcador.
- **Fica para a 1.3 (visual e usabilidade, nada de lógica):** Gravador com menos botões visíveis e mais destaque para Gravar, Marcadores e pacote; Painel com menos cartões de sugestão e botões de pitch rápido mais claros; Biblioteca com ações secundárias num menu; Editor com efeitos recolhíveis e modo simples/avançado; Soundboard com cartões mostrando duração e tecla e diferença entre "monitorar" e "prévia"; Configurações com perfis (Compatibilidade, Equilibrado, Baixa latência); todos os atalhos globais reunidos na aba Atalhos.
- **Identidade visual (opinião do ChatGPT, a combinar com o dono):** não redesenhar tudo agora; 1.3 tipografia, espaçamento, contraste e ícones; 1.4 logotipo, ícone, paleta oficial e fonte; 1.5 aplicar às sete telas com componentes unificados; manter o tema escuro e as 16 cores dos marcadores independentes da cor da marca.
- Não aceito: renomear "voz" para "take" (a palavra do dono é "voz").

## Rodada 19 (04/12/2026): o que falta da 1.2.0 (ChatGPT) e comparação com o Audacity
- Enviados 9 prints da 1.2.0 (Painel, Biblioteca, Editor, Gravador, abas Marcadores e Vozes, Soundboard, Atalhos, Configurações). Foi uma conversa nova (a antiga travou no navegador), então o ChatGPT não tinha o histórico e errou ao dar como faltando coisas que já existem: recuperação após travamento, aviso ao fechar com sessão não salva, fade in/out, ganho, inverter, aplicar preset (compressor/EQ/limitador da cadeia), atalhos de edição (Espaço, Esc, Delete, Ctrl+Z/Y/S/E/X/C/V/A, Home/End). A "forma de onda" aparece como linha reta nos prints porque o microfone de teste estava quase mudo; ela existe.
- **Falta de verdade (confirmado no código):** 1) teste no DaVinci Resolve (único risco alto; só o amigo editor resolve); 2) tocar a seleção em repetição (loop); 3) punch and roll: regravar só um trecho dentro da voz (hoje só a voz inteira); 4) início/fim da seleção digitados; 5) remover cliques de boca; 6) atalhos para dividir no cursor, ir ao marcador anterior/próximo e estender a seleção pelo teclado; 7) envelope de volume (baixa prioridade).
- **Não vale a pena (concordo com o ChatGPT):** multipista, MIDI, VST, espectrograma, separação por IA. O app é "voz → organizar vozes → entregar ao editor de vídeo", não uma DAW.
- **Audacity:** não houve engenharia reversa e não faz sentido: o código é público (GPLv3). Só usamos o manual oficial como lista de funções. O Audacity não está instalado neste PC; comparar a saída dele com a nossa (loudness, redução de ruído) exigiria baixá-lo, o que depende do OK do dono.
- Candidatos a 1.2.1, em ordem: loop, atalhos de navegação, seleção digitada, punch and roll, remover cliques.

## Rodada 20 (04/12/2026): versão 1.2.1
- **Pedido do dono:** fazer todas as melhorias que sobraram da 1.2 (lista da Rodada 19), bem redondinho, para testar em casa.
- **Bug achado de verdade:** Ctrl+letra chega como caractere de controle no Windows (Ctrl+A = 1 ... Ctrl+Z = 26) e o código comparava com a letra; os atalhos com Ctrl do Gravador nunca funcionaram. Corrigido e visto funcionando pela janela (Ctrl+A, Ctrl+L, Ctrl+Z, Ctrl+Y, Ctrl+G, Ctrl+I).
- **Repetir** usa a repetição do próprio leitor de áudio (volta ao início sem pausa), não um reinício por temporizador.
- **Regravar trecho:** reaproveita o caminho da regravação de voz (o áudio novo espera num buffer até o usuário confirmar). Pré-escuta de 2 s no fone de teste; a gravação começa quando ela termina; Esc ou o botão Cancelar desistem. Emenda com mistura de 5 ms nas pontas.
- **Remover cliques:** primeira versão só olhava a segunda diferença do sinal contra a mediana local e marcava 81 "cliques" numa fala sem estalos (pulsos da voz e consoantes). Medido em arquivos de fala reais; ficou com duas regras: piso de 0,05 na segunda diferença e o pico precisa ser 4 vezes maior que qualquer outro pico em 25 ms de cada lado. No arquivo de 10 s com 4 estalos injetados, achou exatamente 4. Estalos mais fracos que isso, ou colados em consoante forte, não são pegos de propósito.
- **Envelope de volume:** entregue como **rampa de dois pontos** (dB inicial e final). Um envelope com pontos arrastáveis na onda ficou de fora: é bem mais desenho de interface do que valor para um app de voz.
- **Dividir voz no cursor:** nova operação do modelo (`splitTake`), só mexe nas marcações das vozes.

## Rodada 21 (04/12/2026): ChatGPT sobre a 1.2.1 e o rumo da 1.3
- **Pedido do dono:** mandar a 1.2.1 ao ChatGPT e perguntar o que falta; se nada faltar, a 1.3 será um **redesign e rebranding completos** (não refinamento).
- **Veredito do ChatGPT:** nenhuma lacuna funcional obrigatória no Gravador; recomenda congelar novas funções. Falta **validar**: ouvir Remover cliques, Rampa e a emenda do Regravar trecho, e abrir o pacote no DaVinci Resolve (só o dono e o amigo podem).
- **Dois erros dele, por não ver o código:** disse que faltava forma de onda (já existe desde a 1.1.0, ele só viu prints sem ela em destaque) e recuperação automática de sessão (já existe desde a 1.1.0, testada). Não entram no plano.
- **"Pode esperar", sem pressa:** forma de onda mais detalhada (cache de picos), regiões com início e fim, exportar regiões, histórico visual de operações, templates de exportação.
- **Proposta de 1.3 (do ChatGPT, a confirmar com o dono):** conceito **Signal Studio** (fundo #111820, superfícies #1B2732 e #253746, principal #39D6C5, destaque #F1B95B, texto #F1F5F9 e #A9BBC8; fontes Manrope e JetBrains Mono, ambas OFL). Alternativas: Creative Sound (claro, quente) e Wave Control (roxo). Manter o nome Sucuzinho. Navegação lateral no lugar das abas; Painel como central de controle; Biblioteca com lista lateral e cards ou lista compacta; Editor como cadeia de módulos; Gravador com a onda como protagonista; Configurações em 5 categorias.
- **Regras acordadas para a 1.3:** é só apresentação, o motor de áudio não é reescrito; as 16 cores dos marcadores do Resolve ficam intactas (e ganham número e nome); janela mínima definida e testes em 1280x720, 1366x768, 1920x1080, 1440p e 4K a 150%; contraste mínimo 4,5:1; fontes e ícones só com licença livre, empacotados; trabalho em branch própria, 1.2.1 segue como versão estável; uma tela por vez, build funcional a cada fatia.
- **Ordem proposta:** fundação visual (cores, fontes, ícone) → casca com barra lateral → Painel e Biblioteca → Editor → Gravador → Configurações, Soundboard e Atalhos → regressão e instalador.

## Rodada 22 (04/12/2026): 1.3, fatia 1 (paleta nova)
- **Branch `dev-1.3`.** A 1.2.1 (tag v1.2.1) segue como versão estável.
- **Dono aprovou Signal Studio**, adaptado ao logo (suquinho com fone; rosa, laranja, menta, roxo-escuro). Valores novos em `app/src/Ui.h`: fundo `#15101F`, cartão `#1E1830`, linha `#352B4D`, campo `#0F0B18`, botão `#2B2142`, texto `#F1EEF8`, texto apagado `#A89FC0`, **destaque menta `#3FE0C5`** (texto escuro `#0F0B18` por cima), laranja `#FF9A4D`, rosa `#FF5C9E`, bom `#6EDC7A`, aviso `#FFB84D`, perigo `#FF5A6E`.
- **Contraste medido** (cálculo WCAG, script próprio): texto 13:1 a 17:1 sobre os quatro fundos; texto apagado 6:1 a 8:1; menta 9:1 a 12:1; texto escuro sobre menta 11,7:1. Tudo acima de 4,5:1. O "bom" (verde) ficou mais amarelado para não se confundir com o menta.
- **O que mudou no código:** só cores (tokens em `Ui.h`, `Theme.cpp` e os cinzas fixos de Painel, Biblioteca, Soundboard, medidor e onda). Texto sobre o destaque agora é escuro, não branco. As 16 cores dos marcadores do Resolve não foram tocadas.
- **Verificado:** compila, 224 testes passam, e as telas Painel, Biblioteca, Editor, Gravador e Configurações foram abertas e vistas na janela real. Não verificado: Soundboard, Atalhos, janelas de diálogo e o modo compacto com a paleta nova.
- **Ainda não feito (próximas fatias):** barra lateral, fontes novas (Manrope e JetBrains Mono), ícone simplificado, layouts novos de cada tela.

## Rodada 23 (04/12/2026): 1.3, fatia 2 (barra lateral)
- **Abas de cima trocadas por barra lateral** (`app/src/SideNav.*`): logo, nome e versão no topo; telas em três grupos (Voz: Painel, Biblioteca, Editor; Produção: Gravador, Soundboard; Sistema: Atalhos, Configurações), cada uma com ícone de linha desenhado no código (sem arquivo de imagem nem biblioteca de ícones). A tela ativa tem fundo menta claro e um traço menta à esquerda.
- **Cartão de estado no rodapé:** ponto verde (ligado), laranja (parado) ou vermelho (mudo), preset ativo e modo da voz; a dica mostra microfone → saída; clicar leva ao Painel. Fica visível em qualquer tela, como pediu a revisão.
- **Janela estreita:** abaixo de 1240 px a barra fica só com ícones (64 px, nome na dica). Largura mínima da janela subiu de 980 para 1044 px, para as telas manterem os 980 px de antes. Tamanho inicial 1328 x 760.
- Cada item é um botão de verdade (teclado e leitor de tela acham pelo nome); as telas continuam atualizando ao ficar visíveis, como nas abas.
- **Verificado:** compila sem aviso, 224 testes passam, barra larga e estreita vistas na janela real (Painel e Gravador). Primeira versão tinha o nome sobreposto à versão no topo (o dono viu no print); corrigido e conferido.
- **Ainda feio de propósito (próximas fatias):** o logo a 40 px fica embolado (falta um ícone simplificado); o conteúdo de cada tela ainda tem o layout antigo.

## Rodada 24 (04/12/2026): 1.3, fatia 3 (fontes e ícone)
- **Fontes embutidas** (o dono autorizou baixar do Google Fonts): Manrope Medium (texto normal), Manrope Bold (negrito) e JetBrains Mono Regular (números e tempos, para as próximas telas). Arquivos estáticos em `assets/fonts`, vindos da lista oficial de download do Google Fonts (`fonts.google.com/download/list`); a versão variável não serve porque o JUCE não escolhe peso em fonte variável. Licença SIL OFL 1.1, texto em `assets/fonts/*-OFL.txt` e no fim de `installer/THIRD-PARTY-NOTICES.txt`. Cerca de 310 KB a mais no programa.
- O tema troca a fonte padrão pela Manrope em `VcLookAndFeel::getTypefaceForFont`; se falhar ao carregar, volta para a Segoe UI. Símbolos que a Manrope não tem (★ ▶ ▾ →) aparecem pela fonte de reserva do Windows: conferido na janela.
- **Ícone simplificado do suquinho**, desenhado em vetor no código (`drawBrandMark` em `SideNav.cpp`): copo laranja com óculos e sorriso, canudo rosa, fone menta, sol e limão atrás. Substitui o logo PNG na barra lateral, que embolava a 40 px. O ícone do programa na barra de tarefas e no instalador ainda é o PNG antigo.
- **Verificado:** compila sem aviso, 224 testes passam; Painel, Biblioteca e Gravador vistos com as fontes novas e o ícone ampliado conferido em print.

## Rodada 25 (04/12/2026): 1.3, fatia 4 (Gravador novo)
- **Cartão de transporte no topo:** Gravar (vermelho forte), Reproduzir, Repetir e Regravar trecho à esquerda; no meio, o **tempo grande em JetBrains Mono** (cursor parado, posição tocando, duração gravando), o medidor de nível e o estado da sessão; à direita, a fonte da gravação e o botão Compacto. Gravando, a borda do cartão e o tempo ficam vermelhos.
- **Uma linha de ferramentas em grupos** separados por traços: desfazer e refazer (setas desenhadas, porque o símbolo de texto saía minúsculo) | Cortar, Copiar, Colar, Apagar, Silenciar, Mais | −, +, Tudo, Seleção. À direita: **Arquivo ▾** (novo, abrir áudio, abrir sessão, salvar, salvar como, restaurar), Exportar áudio e Pacote do Resolve. Em janela estreita o grupo da direita desce para uma segunda linha. Gravando, a linha some, como antes.
- **Marcadores:** título, dica curta e o menu Marcadores na mesma linha; botões com 30 px de altura. As 16 cores do Resolve não mudaram.
- **Rodapé:** mensagem à esquerda, seleção, total e taxa à direita (antes ficavam no alto).
- Nomes mudados: "Modo compacto" virou **Compacto**; "Gerar pacote para o Resolve…" virou **Pacote do Resolve…**; novo, abrir e salvar saíram da barra e foram para o menu Arquivo (Ctrl+S continua salvando direto). Manual atualizado nesses pontos.
- **Verificado na janela real:** vazio, com áudio aberto pelo menu Arquivo, com seleção digitada (Ctrl+G), janela estreita (1060 px) e gravando (borda vermelha, tempo correndo, medidor) até Parar gravação, que criou a voz 1. Compila sem aviso, 224 testes passam. Não verificado de novo nesta fatia: regravar trecho, exportar e o pacote do Resolve (a lógica não mudou, só o lugar dos botões).

## Rodada 26 (04/12/2026): 1.3, fatia 5 (Painel e Biblioteca novos)
- **Painel em cartões:** "Voz ativa" (ícone grande com halo menta, nome, descrição, Favorito e ◀ ▶, e embaixo os três botões grandes Voz modificada / Voz original / Mudo); ao lado, "Sinal" (estado, microfone → saída, medidores de entrada e saída, Detalhes técnicos). Depois "Ajustes rápidos" em duas colunas (tom da saída com Mulher 1,85 / Grossa −4,5 / Zerar | limitador, redução de ruído, retorno no fone), "Usados recentemente" e "Favoritos" (ou "Sugestões para começar") em blocos com ícone, nome e pasta; o bloco em uso fica com borda menta. Cantos dos cartões passaram de 8 para 12 px em todo o app.
- **Biblioteca em três colunas:** pastas à esquerda (ícone de pasta, recuo por nível, contagem em JetBrains Mono); lista no meio em cartões (ícone 38 px, nome, etiqueta "em uso", categoria e descrição, estrela) com o botão **Compacta** (uma linha por preset); à direita o painel **Detalhes** (ícone, nome, categoria, selos Em uso / Fábrica ou Seu preset / Favorito, pasta, descrição, efeitos ligados em etiquetas, data da última alteração) e as ações: **Aplicar** em destaque, Ouvir, Favoritar, **Editar** (novo: aplica e abre o Editor), Duplicar, Renomear, Mover…, Ícone…, Apagar (em vermelho).
- Renomear, mover e apagar pasta foram para o menu **Pasta ▾** (só ligado com uma pasta escolhida), para a coluna das pastas caber. **Enter** na lista aplica o preset, como o clique duplo. Leitor de tela ouve "em uso" e "favorito" no nome de cada linha.
- **Foco:** clicar na barra lateral não deixa mais contorno de foco no item; trocar de tela por um botão de dentro dela (Editar) também não joga o foco num item da barra. Teclado continua navegando normalmente.
- **Verificado na janela real (instância de teste):** Painel a 1328 e 1044 px; Biblioteca a 1328 px com nada escolhido, com preset escolhido (detalhes e efeitos), pasta Clássicos filtrando 23 presets com Pasta ▾ ligado, modo Compacta, e a 1044 px (categoria sobe para o cabeçalho); Editar aplicou o preset e abriu o Editor sem contorno de foco. Compila sem aviso, 224 testes passam. O preset da instância de teste voltou para o que estava (ASMR suave).
- Não verificado nesta fatia: Ouvir, Duplicar, Renomear, Mover, Ícone, Apagar, Nova pasta, Pasta ▾ e zip (a lógica não mudou, só o lugar e o visual dos botões); fica para a regressão do fim da 1.3.

## Rodada 27 (04/12/2026): 1.3, fatia 6 (Editor em módulos)
- **Cabeçalho em cartão:** nome do preset em destaque com etiquetas "de fábrica" e "modificado" (antes o título inteiro ficava laranja); à direita **Salvar como novo** (menta, ação principal), Sobrescrever e Desfazer mudanças. Embaixo, a faixa **Cadeia**: Microfone → efeitos ligados na ordem de processamento → Saída. Clicar num efeito da faixa rola a lista até ele. Se não couber, o resto vira "+N".
- **Módulos em cartões** (`EffectsPanel`): número da posição em JetBrains Mono, liga/desliga com o nome em negrito, ▲ ▼ e Padrão. Ligado: borda e traço menta, controles visíveis. **Desligado: o cartão recolhe** e fica só o cabeçalho, para a lista mostrar o que está em uso (antes os 11 efeitos ficavam sempre abertos, com todos os sliders). Os rótulos dos parâmetros ficaram em cinza claro e os controles mais espaçados (28 px por linha).
- **Teste de voz:** título no estilo dos cartões, Gravar teste em vermelho como no Gravador, "▶ Original" e "▶ Com efeito" lado a lado, "■ Parar".
- `ui::drawChip` e `ui::chipWidth` passaram para `Ui.cpp` (Biblioteca e Editor usam a mesma etiqueta).
- **Verificado na janela real (instância de teste):** Editor a 1328 e 1044 px com ASMR suave; desligar o Compressor recolheu o cartão, tirou ele da Cadeia e mostrou "modificado"; clique em "Reverberação" na Cadeia rolou até o módulo; ▲ subiu a Reverberação para a posição 03; Desfazer mudanças voltou ordem e liga/desliga. Compila, 224 testes passam.
- Não verificado nesta fatia: o "+N" da Cadeia (nenhum preset testado tem efeitos ligados demais para a largura), Gravar teste e ouvir (a lógica não mudou), Salvar como novo e Sobrescrever.
- Pendência anotada: aviso antigo do compilador em `HotkeysPage.cpp` (variável `e` repetida), corrigir na fatia dos Atalhos.

## Rodada 28 (04/12/2026): 1.3, fatia 7 (Configurações, Soundboard e Atalhos)
- **Configurações em 5 categorias** com menu à esquerda (título e uma linha de explicação; a escolhida fica com fundo e traço menta): Áudio (modo, microfone, saída, taxa, buffer e uma linha com a latência atual, mesma conta do Painel: entrada + saída + efeitos), Teste de voz (fone do teste), Aplicativo (Iniciar com o Windows; Fechar vai para a bandeja, cada um com uma linha de ajuda), Presets e backup (caminhos, abrir pastas, backup, restaurar fábrica com aviso), Sobre e ajuda (versão, Guia de configuração, registro do motor). Rótulos encurtados, sem parênteses.
- **Soundboard:** quadros desenhados à mão (`SoundboardPage::Pad`): número da posição em JetBrains Mono, nome em negrito, atalho em teclinhas; vazio com borda tracejada e "+ Adicionar"; tocando, fundo e borda menta com barrinhas. Cartão "Som selecionado" com nome grande, volume, atalho (botão de teclas e **Tirar**), Ouvir no fone, Renomear e Trocar arquivo lado a lado, Remover em vermelho. Contagem "SONS · N de 24".
- **Atalhos:** cartão "Agora" com o estado em cor (menta alterada, verde original, vermelho mudo) e um ponto; lista de ações com nome, ajuda e as teclas desenhadas (`ui::KeyButton`, `ui::drawKeycaps`); à direita "Vozes favoritas por tecla" (teclas + nome, cada linha com nome completo para o leitor de tela) e "Opções" com textos curtos e ajuda embaixo. Capturando, o botão fica com moldura amarela e "Aperte a combinação...". O aviso antigo do compilador em `HotkeysPage.cpp` sumiu com a reescrita.
- Textos que mandavam para "Fone do teste" agora dizem Configurações > Teste de voz (Painel, Editor, retorno). Guia do Discord: "Efeitos ligados" virou "Voz original".
- **Verificado na janela real (instância de teste):** as 5 categorias a 1328 px e Áudio a 1044 px; Soundboard a 1328 e 1044 px (um som e 23 vazios); Atalhos a 1328 e 1044 px; captura de atalho em "Silenciar o microfone" mostrou a moldura amarela e o Esc (segurado 250 ms, porque a captura lê o teclado por consulta periódica e um toque instantâneo de script escapa) cancelou e voltou para Ctrl+Shift+F8. Compila sem aviso, 224 testes passam.
- Não verificado nesta fatia: a lista de vozes favoritas preenchida (os dados de teste são os do dono, que não tem favoritos, e não quis marcar favoritos nos presets dele), um som tocando no Soundboard (borda e barrinhas) e as ações dos botões (a lógica não mudou).

## Rodada 29 (04/12/2026): 1.3, fatia final (diálogos, compacta, ícone, revisão e 1.3.0)
- **Diálogos:** `VcLookAndFeel::drawAlertBox` desenha a caixa como cartão (raio 12, borda clara), com ícone redondo de 36 px ("!" amarelo para aviso, "?" e "i" em menta) e o primeiro botão em menta. Título 17 negrito, texto 14, botões de 34 px.
- **Defeito achado na revisão:** as caixas de digitar do JUCE não põem o cursor no campo. Quem abria *Nova pasta* e digitava não escrevia nada, e o Enter confirmava o nome antigo. Novo `ui::focusFirstField` (chamado em `askText` e nas 3 caixas do Gravador com campo) dá o foco ao primeiro campo e seleciona o texto, logo depois de a caixa aparecer.
- **Modo compacto** refeito como cartão de 420×200: estado com ponto (PARADO ou GRAVANDO VOZ N), tempo grande em JetBrains Mono, pico e volume médio, medidor, Gravar e Abrir o Sucuzinho lado a lado; gravando, borda e tempo vermelhos.
- **Ícone:** o desenho vetorial da barra lateral (`SideNav::drawBrand`) gera os PNGs pelo atalho de desenvolvimento `--gerar-icone <pasta>` (16 a 256 px). `assets/icon-256.png` (janela e bandeja), `assets/icon-32.png` (ícone pequeno) e `assets/icon.ico` (9 tamanhos, para o instalador) foram trocados. O logo antigo segue em `assets/logo.png`. Legível até 16 px no fundo claro e no escuro (prévia comparada lado a lado).
- **Textos:** rótulos sem parênteses no Painel (Proteção contra estouro, Redução de ruído, Ouvir minha voz no fone, Tom da saída em semitons), Configurações (Saída, modos, buffer "960 amostras · 20.0 ms"), Editor (tipos de distorção e modulação), Guia e caixas de diálogo. As explicações foram para as dicas. As dicas do tom de saída não citam mais outro programa.
- **Biblioteca:** lista vazia mostra uma frase (filtro sem resultado, pasta vazia ou biblioteca vazia).
- Versão **1.3.0**.

## Rodada 30 (04/12/2026): 1.3.1, revisão do ChatGPT sobre a 1.3.0
- O ChatGPT viu os 8 prints da 1.3.0, aprovou o redesign ("não faria outro") e pediu uma 1.3.1 só de ajustes. As sugestões foram **conferidas no programa antes de agir**: procederam o contraste de textos pequenos, a timeline vazia do Gravador, o cartão vazio da Biblioteca, a coluna larga do Editor e a altura das sugestões do Painel. **Não procederam** "indicar som tocando no Soundboard" (já existe: quadro menta e três barras) e "mensagem de favoritos sem atalho" (já existe; só ficou maior).
- `ui::kMuted` de `a89fc0` para `c6bedb`. Textos de 12 e 12,5 px viraram 13 px; legendas em maiúsculas de 11 para 11,5 px. Contraste medido do texto apagado: sobre o cartão de 6,8:1 para 9,6:1; no fundo mais claro (botão) de 6,0:1 para 8,4:1.
- Gravador: estado vazio "Pronto para gravar". Tentei uma borda menta no cartão de transporte ao reproduzir, mas o cartão não era redesenhado nessa hora; a ideia foi **retirada** em vez de ficar pela metade.
- Exportar áudio em menta quando há gravação e o app está parado.
- O ChatGPT sugeriu para uma 1.4 falar com a voz alterada só enquanto uma tecla é segurada, mas isso **já existe** (Segurar para alterar a voz, Ctrl+Shift+F10). Sobram para a 1.4 alternar entre dois presets com uma tecla e atalhos por efeito.
- Versão **1.3.1**.

## Rodada 31 (04/12/2026): 1.4.0, atalhos para alternar presets e para cada efeito
- Escopo aprovado pelo dono ("Sim, vamos fazer isso") a partir das sugestões do ChatGPT: alternar entre dois presets com uma tecla e atalhos por efeito.
- **Alternar presets sem configurar dois presets A e B**: o atalho vai ao preset usado logo antes (a lista de recentes, que já existia). Como aplicar põe o preset no topo da lista, apertar de novo volta. Regra pura em `vc::swapTarget` (vc_core), com 5 testes. Se a ideia de "fixar A e B" fizer falta, entra depois.
- **Atalhos por efeito começam vazios**: 11 atalhos novos com teclas padrão ocupariam combinações que o dono já usa em outros programas. A aba "Por efeito" fica ao lado de "Principais" na mesma tela, com lista rolável, em vez de uma tela nova.
- Ligar/desligar um efeito mexe só na cadeia ao vivo (o preset salvo não muda) e sobe o contador de "preset aplicado", para o Editor se redesenhar. Tem o mesmo efeito de mexer no módulo do Editor.
- Armazenamento: chaves `hk.swap` e `hk.fx.0..10` nas configurações. Versões antigas ignoram chaves desconhecidas.
- Ainda de fora, vindos do mesmo review: indicador de clipping em tempo real, medidor de latência mais preciso, limitador e compressor no Gravador, regiões.

## Rodada 32 (04/12/2026): revisão do ChatGPT sobre a 1.4.0
- Aprovou manter "Por efeito" na tela Atalhos (não criar tela nova) e manter "alternar com o anterior" em vez de A/B fixo (A/B fica como modo futuro, se fizer falta).
- **Procede e fica para uma 1.4.1:** mostrar, na aba Por efeito, se cada efeito está ligado ou desligado no preset de agora ("Distorção · desligada"), para o usuário saber o que a tecla fará.
- **Não procede:** "mostrar o nome do atalho em conflito" já existe (a mensagem diz "Essa combinação já é usada em ..."). O histórico guarda ids (não nomes), pula presets apagados e é guardado nas configurações, então sobrevive ao reinício; apertar F6 sem nenhum outro preset recente não faz nada.
- Sugestão para a **1.5 (monitoramento)**: indicador de clipping em tempo real com pico retido e aviso preventivo, e medidor de latência que separa estimativa de medição ponta a ponta. Compressor e limitador no Gravador e regiões ficam para depois. O ChatGPT também pede ouvir os efeitos ligando e desligando e testar com Discord ou jogo na frente: continua **não verificado**.

## Rodada 33 (04/12/2026): 1.5.0, monitoramento
- Escopo vindo da revisão do ChatGPT (Rodada 32): indicador de clipping e latência medida. **Já existia** o pico retido (1,2 s) e o aviso "ESTOUROU" por 1,5 s nos medidores do Painel (limiar -0,5 dB, só com o Painel aberto). A 1.5 acrescenta o que faltava: contagem que vale em qualquer tela, pico da sessão, limpeza e o sinal na barra lateral.
- **Estouro = 3 amostras seguidas em ou acima de -0,1 dBFS**, por canal, contado uma vez por sequência (inclusive entre blocos). Regra em `vc::ClipCounter` (vc_dsp), sem alocação nem lock na thread de áudio; 7 testes.
- Aviso preventivo a -6 dB do ChatGPT: não criado. O degradê dos medidores já vai de verde a laranja e vermelho perto de 0 dB; mais um alerta seria ruído em jogo e chamada.
- **Latência medida**: o app toca o clique na saída, no instante do bloco em que o clique entra, e escuta o CABLE Output em outra entrada de áudio aberta só durante a medida. O clique é achado por correlação normalizada depois de um passa-alta (`vc::findClick`, 6 testes, inclusive com um tom grave forte tocando junto). O que se mede é "bloco de saída do Sucuzinho até a captura do cabo"; o microfone e os efeitos entram como estimativa à parte. Não é o ponto a ponto completo com a voz real.
- O clique vai para o cabo de verdade, então o programa **pergunta antes** (quem escuta o CABLE Output ouve).

## Rodada 34 (04/12/2026): revisão do ChatGPT sobre a 1.4.1 e a 1.5.0
- Aprovou a 1.4.1 e a 1.5.0. Sobre os 129,5 ms: **plausível**. Há uma medição anterior do cabo (em docs/testes.md: mediana 133,7 ms, 20 de 20 cliques, outro método), o que combina com a de agora. Ele lembra que isso é a latência do cabo e não a do sistema todo (falar até alguém ouvir), e que o valor não inclui o app que recebe (Discord, OBS).
- **Procede e fica para uma 1.5.1:** deixar mais explícito no texto da medida que ela não inclui o app receptor, e separar visualmente "Medido" de "Estimado".
- **Proposta dele para a 1.6:** (1) fechar as validações pendentes (instalar por cima, abrir o pacote no Resolve, ouvir Remover cliques, rampa, emenda do punch e os efeitos pelos atalhos); (2) estouros **por take** no Gravador, com pico máximo por take e aviso ao parar; (3) só depois investigar a latência (buffers 960, 480 e 240, outras taxas, WASAPI exclusivo). Não mexer em buffer menor ou modo de baixa latência antes de saber de onde vêm os 129,5 ms; o modo de baixa latência já não abre com este par de dispositivos.
- Validações que ele sugere e **não foram feitas**: repetir a medida em buffers menores e outras taxas, e medir com voz e música tocando no cabo.

## Rodada 35 (04/12/2026): 1.6.0, pedidos do dono para o Gravador
- O dono (com prints do Gravador) pediu: vozes em quadrados com miniatura, pastas por personagem (ex.: Naruto, Sasuke) com "salvar como" dentro delas, foto colável com Ctrl+V, um marcador único por gravação só no começo dela e apagado junto com a voz, botão direito que apaga (e é configurável), desfazer de pelo menos 20, clique selecionando só aquela gravação, volume e fades como no DaVinci/Premiere e uma visão geral da trilha embaixo.
- **Marcador:** o defeito dos prints vinha de dois lugares. (1) `shiftLabels` fazia o marcador de uma voz apagada colapsar no ponto da emenda em vez de sumir; (2) marcador de região criado a partir de seleção qualquer. Agora `Recording::setTakeMarker` mantém um ponto por voz e `apply` descarta os marcadores das vozes que somem por inteiro.
- **Desfazer:** `endTake` limpava o histórico. Agora grava um passo "acrescentado" que não copia o áudio (ele já está no vetor); a cópia só existe enquanto o passo está desfeito, para o refazer funcionar. Testes de "gravar zera o desfazer" foram trocados pelos de "gravar entra no desfazer".
- **Alças:** decidido **gravar no áudio ao soltar** (entra no desfazer) em vez de ganho/fade não destrutivo por voz. Motivo: tudo que lê o áudio (reproduzir, exportar, pacote do Resolve, aplicar preset, recuperação) usa o vetor direto; um ganho por voz exigiria renderizar em todos esses caminhos de uma vez. Para não somar por cima ao mexer de novo, o passo anterior da mesma alça é desfeito antes. **Limitação conhecida:** a alça volta a zero depois de qualquer outra edição ou de Ctrl+Z; o efeito já aplicado fica no áudio. Um ganho/fade não destrutivo fica como possível evolução.
- **Vozes:** a lista virou grade (`VoiceGrid`) e as pastas são as pastas da biblioteca que já existiam; nada novo no formato dos presets. Foto = `importIcon` da biblioteca (PNG/JPEG até 2 MB), então vai junto nos pacotes zip.
- **Botão direito:** padrão apagar a voz na hora (pedido do dono), com Ctrl+Z para voltar; as outras ações ficam em Mais ▾.

## Rodada 36 (04/12/2026): revisão do ChatGPT sobre a 1.6.0
- Considera a 1.6.0 um avanço real do Gravador (visão geral da trilha "excelente", seleção por voz "correta", grade de vozes "boa"). Sugere que a **1.6.1 seja de confiabilidade e segurança, sem recurso novo grande**.
- **(a) Alças que gravam no áudio:** aceitável por enquanto, mas recomenda evoluir para volume e fade **não destrutivos** por voz (parâmetros guardados, renderizados só na exportação). Ressalva dele: não fazer às pressas na 1.6.1; primeiro ouvir o resultado atual. Coincide com a limitação já registrada na Rodada 35.
- **(b) Botão direito apagando por padrão:** discorda do padrão. Recomenda **menu de contexto como padrão** (selecionar, ouvir, renomear, apagar) e manter "apagar na hora" como opção, mais a tecla **Delete** com a voz selecionada. É decisão do dono (foi pedido dele); não mudei nada ainda.
- **(c) 1.6.1:** (1) ouvir fade in/out e volume, mexer várias vezes na mesma alça, conferir que Ctrl+Z devolve o áudio exato; (2) testar o botão direito nas 4 configurações na janela real, vozes coladas, alça não selecionando outra voz; (3) Salvar aqui, + Pasta, Ctrl+V com PNG/JPEG/imagem inválida e persistência; (4) instalar por cima preservando presets, pastas, fotos e configurações. As validações do Resolve, do clipping por take e da latência da Rodada 34 continuam pendentes.
- **Procede e é barato:** tecla Delete apaga a voz selecionada (não existe ainda). Também sugere zoom vertical da onda para falas baixas (não existe; fica como ideia).
- **Não procede:** ele viu "Sucuzinho 1.5.0 [teste]" nos prints e perguntou se a versão não foi atualizada. Os prints foram tirados de um build de desenvolvimento antes do número 1.6.0 entrar; o executável publicado traz 1.6.0 (CMake VERSION 1.6.0). Mesmo assim, conferir o título do .exe instalado na validação de instalar por cima.

## Rodada 37 (08/12/2026): revisão do ChatGPT sobre a 1.7.0 e o design (10 prints das telas)
Enviei 10 prints de 1280x800 tirados pelo próprio app (modo de desenvolvimento `--instancia-teste --capturar-telas <pasta>`: salva um PNG de cada tela sem usar o mouse). A pedido do dono: primeiro encorpar funções, depois um design bem superior.
- **Funções, na ordem dele:** (1) fechar o ciclo do microfone padrão do Windows: testar o fechamento pela bandeja, o Audacity pelo "Padrão", queda do processo, cabo desconectado, outro programa trocando o padrão; (2) diagnóstico: avisar quando o microfone ou o cabo somem em vez de mostrar "Áudio ligado", contar falhas, histórico de eventos; (3) proteger gravações (recuperação de sessão, aviso de disco, clipping por gravação, proteção contra sobrescrita); (4) perfis de exportação (WAV 16/24/float, 44,1/48 kHz, mono/estéreo); (5) teste de microfone guiado e relatório de diagnóstico exportável sem áudio.
- **Já existe e ele não sabia (conferir o alcance antes de refazer):** recuperação de gravação (existe "Recuperar gravação"), exportação em vários formatos e pacote para o Resolve, reabrir o áudio parado e reconectar (1.6.1), devolver o microfone padrão na abertura seguinte se o app caiu (1.7.0). Isso responde à ideia de um processo auxiliar para devolver o microfone: **não vale a complexidade**, a devolução na próxima abertura já cobre a queda.
- **Design (crítica dele a partir dos prints):** o visual é consistente mas "painéis somados": cartões demais, verde-menta usado em tudo, texto auxiliar pequeno e de pouco contraste, telas com vazio (Soundboard, Teste de voz, Atalhos) e telas carregadas (Gravador). Direção: manter roxo escuro, menta e o suquinho; trocar a linguagem para "estúdio de áudio" (superfícies planas, divisórias discretas, cantos 6–10 px, escala 4/8/12/16/24, texto >= 12 px, menta só para seleção e ação principal, vermelho para gravar/erro, laranja para aviso); fonte de números em mono (JetBrains Mono, gratuita). Por tela: Painel com a voz ativa como centro e sugestões dispensáveis; Biblioteca com ações agrupadas (aplicar/ouvir, organizar, apagar) e prévia maior; Editor com a cadeia de efeitos visual e bordas neutras nos módulos ativos; Gravador com marcadores mais compactos e a onda como protagonista; Soundboard com espaços vazios discretos e indicação de som tocando; Configurações > Áudio com uma seção "Roteamento do Windows" (hoje o interruptor aparece isolado, bem abaixo dos dispositivos); Teste de voz virando um diagnóstico passo a passo.
- **Roadmap dele:** 1.7.1 microfone padrão (testes de bandeja/Audacity/queda); 1.7.2 diagnóstico de dispositivos; 1.7.3 instalar por cima e distribuição; 1.8.0 gravador confiável (salvar com segurança, recuperar, clipping); 1.9.0 exportação com perfis; 2.0.0 redesign completo numa só reconstrução. Ele **não** faria agora: mais efeitos, IA, editor multipista, nuvem, plugins de terceiros.
- **Minha leitura:** concordo com a ordem "confiabilidade antes do redesign" e com o sinal de que o dono quer design melhor. Discordo de esperar até a 2.0.0 para qualquer melhoria visual: as correções baratas (contraste do texto auxiliar, seção de roteamento, vazios do Soundboard e do Teste de voz) cabem em versões pequenas 1.7.x. Ele citou "94 presets" e "249 depois 242 testes" sem base nos prints; não usei esses números.
- **Decisão pendente do dono:** a ordem das próximas versões e se a 1.7.1 já inclui a seção "Roteamento do Windows" e um aviso quando o microfone ou o cabo somem.
