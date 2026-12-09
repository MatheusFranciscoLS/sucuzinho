# Testes e medições reais

Só entra aqui o que foi executado de verdade, com data.

## 02/12/2026 — Etapa 1 (esqueleto)
- Build Debug, MSVC (VS Build Tools 2026, gerador "Visual Studio 18 2026", x64), Windows 11 Pro build 26300.
- `ctest --test-dir build -C Debug`: **6/6 testes passaram** (LevelMeter: pico, RMS, dB, acumulação, 2 canais).
- `VoiceChanger.exe` (Debug) abriu janela com título "VoiceChanger" e ficou rodando 4 s sem erro; fechado pelo teste.

## 02/12/2026 — Etapa 2 (motor: microfone -> CABLE Input)
Build Debug. Microfone "Microphone (HyperX Cloud III)", saída "CABLE Input (VB-Audio Virtual Cable)".
- `ctest`: **13/13 testes passaram** (LevelMeter, LoadMeter, escolha de dispositivo).
- **Escolha automática:** na primeira abertura o app escolheu o microfone do HyperX e o CABLE Input sozinho.
- **Modo Normal (WASAPI compartilhado):** 48000 Hz, buffer padrão 960 amostras (20 ms), canais 1 -> 2.
  Latência informada pelo driver: entrada 20,0 ms + saída 20,0 ms = 40,0 ms. Processamento (passthrough):
  pior bloco 0,032 a 0,039 ms, carga média 0,1% (pior 0,2%). Falhas de buffer contadas pelo driver: 1 (na abertura).
- **Áudio chega do outro lado do cabo** (`vc_probe level "CABLE Output"`): app fechado = -100 dBFS (silêncio);
  app ligado = pico -61,2 dBFS (ruído ambiente do microfone). Com o dono falando, medidores de entrada e saída
  iguais (-20,3 dB).
- **Latência real do cabo** (`vc_probe loop 20`, app fechado, 48 kHz, buffer 480 nas duas pontas):
  20/20 cliques detectados; mínimo 123,3 ms, mediana 133,7 ms, máximo 133,7 ms. O driver informa só 20 ms
  (10 + 10) dessa conta.
- **Modo Baixa latência:** não abre com este par. JUCE responde "input and output devices don't share a common
  sample rate". O app mostra a explicação em português e não fica tentando de novo sem motivo.
- **Reconexão (USB do headset desconectado de verdade):** 21:38:14 "Aguardando dispositivo"; USB voltou às
  21:38:40 (DEVPKEY_Device_LastArrivalDate); 21:38:41 "LIGADO" de novo, mesmo par. Nenhum outro dispositivo
  foi aberto no intervalo (engine.log). Tirar só o fio do fone do adaptador USB não remove o microfone do Windows,
  então não há reconexão a fazer nesse caso.
- **Não testado ainda:** trocar taxa e buffer clicando nos seletores (o caminho de código é o mesmo da escolha
  salva, mas não houve clique real).

## 02/12/2026 — Etapa 3 (efeitos)
Build **Release** (MSVC, x64, 48 kHz). `ctest --test-dir build -C Release`: **67/67 passaram** (54.257 verificações).
Cada efeito tem testes físicos (não só "roda"): ganho em dB por frequência, atraso exato do eco, vale do flanger,
bandas laterais do modulador em anel, harmônicos da distorção, curva do compressor, etc.
- **Volume:** -6,02 dB = metade da amplitude; -60 dB = silêncio exato; mudança de ganho sem degrau.
- **Redutor de ruído:** som alto passa (0 dB ±0,3); som baixo cai mais de 60 dB depois da liberação; "redução" limita em -20 dB ±1.
- **Compressor:** entrada -9,03 dBFS, limiar -20, razão 4 -> saída -17,26 dBFS ±0,5 (conta teórica); ganho final soma exato.
- **Equalizador:** transparente com tudo em zero (±0,05 dB); graves +12 -> +12 dB ±1,5 em 80 Hz; corte 300 Hz derruba 75 Hz em mais de 30 dB e dá -3 dB em 300 Hz.
- **Eco:** impulso volta em 100 ms com 0,5; segundo eco 0,25; terceiro 0,125 (±0,005).
- **Flanger:** com atraso fixo de 0,3 ms, 1666,7 Hz cai mais de 25 dB (vale do pente). **Reverb:** cauda decai e sala maior dura mais.
- **Distorção:** 3º harmônico 0,8% com ganho 0 dB contra mais de 20% com 30 dB; modo duro limita o pico ao nível de saída.
- **Modulação em anel:** 1000 Hz x 300 Hz vira 700 e 1300 Hz (0,4 cada ±0,02) e o 1000 some (<0,02). **Tremolo:** oscila de quase zero ao cheio.
- **Tom e formant:** +12 st: 220 -> 440 Hz; -12 st: 440 -> 220 Hz; picos nas frequências certas em +12, -12, +7 e -5 st.
  Formant em voz sintética (125 Hz): centroide do espectro sobe/desce mais de 13% com ±6 st sem mudar o tom.
- **Cadeia:** tudo desligado = passagem **bit a bit idêntica**; liga/desliga com cruzamento sem estalo; a ordem muda o resultado
  (volume antes/depois da distorção: pico 0,8 contra 0,1); ordem inválida é recusada; bloco maior que o previsto é fatiado;
  todos os parâmetros no mínimo e no máximo, em todos os efeitos, não geram NaN nem estouro.
- **CPU** (`vc_probe bench`, blocos de 10 ms, 1 canal): média por efeito entre 0,0003 e 0,069 ms (pitch o maior); **todos ligados: média 0,113 ms
  (1,1% do bloco), pior 0,65 ms (6,5%)**. Em 2 canais: média 0,178 ms (1,8%), pior 0,62 ms (6,2%).
- **Latência do Tom e formant: 120 ms** (5760 amostras a 48 kHz, informada pela biblioteca com a configuração padrão dela).
- **Limitação medida do "manter timbre":** voz sintética a +5 st perde 5,6 dB de volume (e a -5 st perde 1,2 dB); seno puro a +12 st perde 8 dB.
  Com "timbre acompanha o tom" o volume se mantém (-0,2 dB), mas o timbre sobe junto (centroide 977 -> 1228 Hz).
- **Ponta a ponta no app real** (microfone HyperX -> app -> CABLE Output, ligando pela interface via automação do Windows):
  Volume desligado: pico -14,1 dBFS; Volume em -60 dB: **-100,0 dBFS (silêncio)**; em -20 dB: -31,2 dBFS; desligado de novo: -10,1 dBFS.
  O Redutor de ruído também derrubou a saída de -20,5 para -53,4 dBFS de pico (medição menos controlada: o ambiente mudou entre as duas).
- **Não testado ainda:** qualidade sonora de cada efeito ao ouvido (depende da sua escuta); estéreo no app real (o microfone é mono, a cadeia roda em 1 canal no app; os testes cobrem 2 canais).

## 03/12/2026 — Etapa 4 (presets e biblioteca)
Build **Release**. `ctest --test-dir build -C Release`: **108/108 passaram** (41 novos). Testes em pasta temporária, apagada no fim.
- **Formato (11 testes):** ida e volta sem perda (ordem, acentos, números); lixo, JSON quebrado e schema errado recusados; versão futura recusada;
  cadeia de migração v1 -> v2 -> v3 simulada e falha clara se faltar um passo; valores fora da faixa limitados com aviso;
  efeito/parâmetro desconhecido ou duplicado; nome vazio ou com 81 caracteres; id com `../`; 7 ícones inseguros recusados; arquivo > 256 KB recusado.
- **Aplicação na cadeia (4):** só os efeitos do preset ficam ligados, na ordem do preset; capturar e reaplicar dá o mesmo estado e a mesma ordem;
  trocar de preset a cada 0,2 s durante áudio: degrau máximo < 0,05 (sem estalo), saída finita.
- **Biblioteca (13):** salvar/reler; nomes iguais não se sobrescrevem; 6 níveis de pasta; nomes de pasta inseguros (`..`, `icons`, `.lixeira`, `CON`) recusados;
  renomear/mover pasta mexe nos presets dentro; mover para dentro de si mesma recusado; apagar vai para a lixeira; duplicar, renomear, favoritar persistem;
  sobrescrever 14 vezes mantém só 10 backups; busca sem acento e com várias palavras, favoritos e categoria; arquivo quebrado e id repetido viram aviso;
  ícone PNG importado (mesmo conteúdo = mesmo nome) e falso/grande/inexistente recusados; backup zip mantém os 3 últimos; fábrica não duplica e restaura mantendo favorito.
- **Zip (10):** exportar pasta com subpastas e ícone e importar em outra biblioteca; importar na mesma biblioteca cria "P (2)" com ids novos;
  **zip-slip** (5 caminhos hostis) ignorado e nada escrito fora da biblioteca; **zip-bomb** (60 MB descompactados em poucos KB) recusado;
  preset inválido pulado e os bons entram; ícone falso ignorado; ícone verdadeiro renomeado pelo conteúdo; arquivo que não é zip, zip sem presets e pasta inexistente recusados.
- **Fábrica (4):** 25 presets (13 + 12), ids e nomes únicos, todos passam na validação **sem nenhum valor corrigido**; todos geram áudio finito, audível
  (rms > 0,003) e sem estourar (pico < 3) com uma vogal sintética; os 5 presets só de tom (masculina grave -3 st, profunda -6, aguda +2, feminina +4, infantil +7)
  deslocam a frequência medida por autocorrelação para o valor esperado com erro < 4%; telefone e rádio cortam graves e agudos (1 kHz > 3x mais forte que 80 Hz e que 9 kHz).
- **No app real (automação do Windows):** 1ª execução instala 25 presets e cria o backup zip (13 KB); a lista de presets aparece; escolher um preset
  muda os efeitos e grava `current.json` com o id do preset; o estado volta ao reabrir; "Salvar como novo" abre o diálogo e grava o arquivo em `Meus presets`
  com a categoria certa. **Não verificado:** digitar o nome pela automação saiu truncado ("aaaaTe" em vez do texto completo), problema da ferramenta de teste de
  teclado, não confirmado como problema do app; a gravação do nome pelo diálogo precisa de um teste manual seu.

## 03/12/2026 — Etapa 5 (interface)
Build Release; `ctest`: 109/109 (a lógica de presets não mudou nesta etapa). A interface foi testada **no app real** por automação do Windows (UI Automation) e capturas da janela:
- **Telas:** as 4 abas abrem e foram conferidas por captura (Painel, Biblioteca com 25 presets e pastas Fábrica/Efeitos/Vozes, Editor com sliders e ▲▼, Configurações).
- **Chave geral, ponta a ponta** (microfone -> app -> CABLE Output, medido com `vc_probe level`, preset com Volume em -60 dB): efeitos ligados **-100,0 dBFS**;
  efeitos desligados (voz original) **-25,2 dBFS** de pico; mudo **rms -100,0 dBFS** (pico -84,3 dBFS numa janela de 3 s, resíduo do cabo na troca); tudo de volta **-100,0 dBFS**.
- **Teste de voz:** "Gravar teste" gravou 5 s e habilitou os botões; "Ouvir original" tocou (e "Parar" parou); "Ouvir com efeito" tocou até o fim ("Fim da reprodução").
  **Não verificado:** a qualidade do que sai no fone (eu não ouço) e o conteúdo gravado.
- **Biblioteca:** favoritar grava `"favorite": true` no arquivo; duplicar cria "Eco (cópia)"; aplicar muda o preset atual; apagar pede confirmação e move para `.lixeira`; desfavoritar volta ao original.
- **Editor:** ▼ no primeiro efeito troca a ordem (echo > gate > ... virou gate > echo > ...) e a nova ordem fica salva em `current.json`.
- **Iniciar com o Windows:** ligar grava a chave Run com o caminho do app; desligar apaga a chave (conferido no registro).
- **Não verificado:** digitar nomes nos diálogos (a automação de teclado do teste digita errado), importar/exportar zip pela interface (a lógica de zip está nos 10 testes da etapa 4),
  escolher imagem de ícone, mover pasta, tela em outros tamanhos/DPIs, e o app em outro PC.

## 03/12/2026 — Etapa 6 (instalador)
- `installer\build-installer.ps1` compila em Release, gera o código-fonte e o instalador: `VoiceChanger-Setup-0.1.0.exe` (**5,5 MB**), compilação do Inno Setup sem erros.
- O `VoiceChanger.exe` só depende de DLLs do próprio Windows (conferido com `dumpbin /dependents`; runtime do C++ embutido), então não precisa instalar nada além do VB-Cable.
- **Instalação silenciosa** em pasta temporária (sem administrador): saiu com código 0 e copiou exe, LICENSE, avisos, codigo-fonte.zip, desinstalador e os 3 documentos do manual; criou o atalho do Menu Iniciar;
  **não** criou a chave "iniciar com o Windows" (tarefa desmarcada, como esperado). O app **instalado abriu e ficou rodando**.
- **Desinstalação silenciosa:** código 0; removeu a pasta do programa e o atalho; os **presets continuaram** em `%APPDATA%\VoiceChanger\Presets` (conferido: 25 de fábrica + a cópia apagada na lixeira).
- **Não testado:** o assistente com janelas (textos em português, tela final sem VB-Cable, pergunta de apagar dados), a tarefa "iniciar com o Windows" pelo instalador,
  instalação "para todos" (administrador), aviso do SmartScreen em outro PC, Discord e OBS de verdade.

## 03/12/2026 — Rodada de melhorias (1/n): 68 presets de fábrica
- Vozes 13 → 17 e **6 categorias novas**: Streaming (6), Cinema (6), Jogos (9), Diversão (6), Ambientes (7), Retrô (5). Total **68** (25 antigos + 43 novos).
- Testes: **110/110**. Cada preset novo passa na mesma validação (nenhum valor corrigido), ids e nomes únicos, saída finita, audível (rms > 0,003) e sem estourar. Novo teste: atualizar uma biblioteca antiga instala só os novos e **não recria** os que o usuário apagou.
- **Medição real** (vogal sintética de 125 Hz, `vc_tests "[.medicao]"`, última 1 s): ganho entre **-11,3 dB** (Alienígena) e **+8,8 dB** (Distorção); pico mais alto **-3,6 dBFS** (Streamer energético); nenhum acima de 0 dBFS.
  Presets mais altos que a voz original: Distorção, Orc, Monstro (+8,6 a +8,8 dB, vêm da distorção); mais baixos: Alienígena, Subaquática (-11 dB). Ajuste fino de volume entre presets fica como pendência.
- **Não verificado:** como cada preset soa de verdade (ouvido humano); só números e limites de segurança.

## 03/12/2026 — Rodada de melhorias (2/n): visual e atalhos globais
Build Release; `vc_tests`: **110/110**. Testado **no app real** (UI Automation + teclas simuladas pelo Windows, app na frente):
- **Atalhos:** Ctrl+Shift+F9 desligou (On→Off) e religou (Off→On) "Efeitos ligados"; **segurar** Ctrl+Shift+F10 ligou durante 0,9 s e **desligou ao soltar**; Ctrl+Shift+F8 ligou e desligou o mudo; Ctrl+Shift+F12 aplicou o primeiro preset ("Adolescente").
- **Troca de atalho:** clicar, apertar Ctrl+Alt+K -> botão virou "Ctrl + Alt + K" e "Atalho salvo."; combinação repetida recusada ("já é usada em ..."); tecla K sozinha recusada; Esc cancelou; **Padrão** restaurou Ctrl+Shift+F9; valores gravados em `VoiceChanger.settings` (`hk.*`).
- **Visual:** capturas das telas Painel, Biblioteca, Editor e Atalhos conferidas (tema, switches, sliders, medidores). Medidor com pico retido visível.
- **Não verificado:** atalhos com um jogo/Discord em primeiro plano (só com o próprio app na frente), janela de programa em modo administrador (esperado não funcionar), bipe (não ouvi), telas em outros DPIs, visual em outro PC.
- Observação honesta: numa execução anterior o atalho "Ligar/desligar" apareceu como "Ctrl + R" sem eu ter configurado de propósito; a causa não foi identificada (talvez um clique/tecla fora da automação). Voltei ao padrão e a captura foi retestada com o resultado acima.

## 03/12/2026 — Rodada de melhorias (3/n): limitador, nivelamento, soundboard
Build Release; `vc_tests`: **119/119** passam. Novos testes: 4 do limitador (teto respeitado com ruído +12 dBFS e rajada +18 dBFS, ganho unitário abaixo do teto, release, redução informada), 4 do `ClipPlayer` (soma, recomeço, vários sons, troca segura) e 1 de nivelamento dos 68 presets (±0,6 dB).
- **Nivelamento (medido, vogais sintéticas):** antes de -11,8 a +9,1 dB; depois **-0,25 a 0,0 dB** em todos os 68. Picos ficam abaixo de -9 dBFS na vogal de teste.
- **Soundboard, no app real** (WAV de 1 kHz, 1,5 s, 44,1 kHz estéreo; microfone **mudo**; medido com `vc_probe level "CABLE Output"`): sem tocar **-100 dBFS**; ao clicar no som, pico **-11,7 dBFS** / rms -14,7; depois do som, **-100 dBFS** de novo. O mesmo som disparado pelo atalho **Ctrl+Alt+1** (capturado pela interface) deu o mesmo pico.
- **Calibração do cabo:** `vc_probe tone 4 0.5` (tom de amplitude 0,5 direto no CABLE Input) + `level` no CABLE Output = **-11,7 dBFS**. Ou seja, o caminho do cabo reduz ~5,7 dB; o soundboard chega 1:1 (sem perda própria). Causa exata (volume do dispositivo no Windows ou ajuste do VB-Cable) **não identificada**.
- **Não verificado:** ouvir os sons e o limitador atuando com voz real (só testes numéricos), pré-escuta no fone, arrastar e soltar arquivos, escolher arquivo pelo seletor de arquivos, MP3/FLAC/OGG (testei só WAV), 24 sons ao mesmo tempo, outro PC.
- A primeira medição "mudo, sem tocar nada" do último teste mostrou -13,7 dBFS porque o tom de calibração anterior ainda estava terminando; a medição seguinte, limpa, deu -100.

## 03/12/2026 — Soundboard: OGG Opus (áudio do WhatsApp)
- Problema real relatado pelo dono: um `.ogg` do WhatsApp não era aceito. Causa: o arquivo era OGG **Opus** (cabeçalho `OpusHead`), e o leitor do JUCE só decodifica OGG Vorbis.
- Correção: libopus 1.5.2 + leitor OGG próprio (`vc_core/src/OggOpus.cpp`). Testes: `vc_tests` **121/121** (2 novos: arquivo codificado de verdade com a libopus e decodificado de volta com duração de 1,000 s ±1 amostra e nível dentro de 0,03 do esperado; arquivos inválidos/cortados/longos demais são recusados).
- **Arquivo real do dono** (2,54 s, 35 KB): decodificou sem erro (121 920 amostras a 48 kHz, rms 0,118). No **app real** (Soundboard, microfone mudo): clicar no quadro fez o som chegar ao `CABLE Output` (pico -6,7 dBFS, rms -15,3 dBFS).
- **Não verificado:** adicionar pelo diálogo "Adicionar som..." ou arrastando (só carreguei o arquivo pelo mesmo caminho de abertura do app), Opus multicanal (recusado de propósito), como o som é ouvido (ouvido humano).

## 03/12/2026 — Instalador regerado (inclui OGG Opus e limitador/Soundboard)
- `VoiceChanger-Setup-0.1.0.exe` = **5,6 MB** (gerado do commit 1de6374). Instalação silenciosa em pasta temporária: código 0; copiou o `VoiceChanger.exe` (idêntico, byte a byte pelo hash, ao do build), `LICENSE`, `THIRD-PARTY-NOTICES.txt` (agora com o Opus), `codigo-fonte.zip`, manual e desinstalador.
- Desinstalação silenciosa: código 0, pasta removida; **presets (69 arquivos) e sons do Soundboard continuaram** em `%APPDATA%\VoiceChanger`.
- **Não verificado nesta rodada:** abrir o app *instalado* (havia outra cópia do app aberta, que impede uma segunda instância; o app instalado abriu normalmente na rodada anterior e o arquivo é idêntico ao do build), o assistente com janelas, instalar em outro PC.

## 03/12/2026 — Preset "Demônio" refeito (estava ininteligível)
- Relato do dono: não dava para entender nada. Causa provável (conferida na cadeia): pitch -9 st + formant -6 + distorção forte (drive 18, tom 3,5 kHz) + coro 50 % + reverb 30 % empurravam o som para o grave e borravam as consoantes.
- Fontes consultadas (tutoriais de voz demoníaca/monstro: Audacity, Premiere, Krotos, VoxBooster, Instructables): pitch entre -4 e -8 st, **distorção leve depois do pitch**, formant moderado para não virar "fita lenta", camadas/dobra discreta, reverb moderado; nenhum diz como manter a fala clara, então a regra aplicada foi "recuar nos efeitos até as consoantes aparecerem".
- Novo: pitch -6 / formant -3, distorção drive 7 (tom 5,5 kHz), EQ grave +4 / médio +2 / agudo +6, coro 30 %, reverb 15 %. Nível ajustado por medição (+0,19 → -0,01 dB).
- **Medição objetiva** (ferramenta `vc_tests "[.inteligibilidade]"`, com uma fala real; compara o envelope de 5 faixas de frequência do original com o resultado; é só um indicador, **não** substitui ouvir): nota **0,861 → 0,950** (Masculina grave: 0,928; Monstro: 0,925; Orc: 0,942); energia das faixas de 2-4 kHz e 4-7 kHz (consoantes) vs original: -5,5/-11,1 dB → -3,4/-5,0 dB.
- Bibliotecas já instaladas recebem a nova versão sozinhas (marcador de fábrica "3": só o Demônio é reescrito; favorito mantido). Teste novo: `refreshFactory` (122/122 testes passam).
- **Não verificado:** como soa de verdade (não consigo ouvir); o dono precisa escutar e dizer se ainda está ruim.

## 03/12/2026 — Redução de ruído (RNNoise)
`vc_tests`: **126/126** (4 novos). Medições reais (RNNoise 0.2, caminho em C puro, MSVC Release):
- Sem a rede (só quadros/reamostragem), seno de 300 Hz, 1 kHz e 4 kHz em **48, 44,1 e 96 kHz** volta igual, atrasado, com erro ≥ 35 dB abaixo do sinal. Resultado idêntico com blocos de 480 ou de 77 amostras. Intensidade 0 % devolve o original atrasado exatamente.
- Ruído branco contínuo sozinho (3 s): redução > 12 dB exigida pelo teste (48 e 44,1 kHz).
- **Fala real (áudio do dono, 2,5 s) + ruído branco, 48 kHz** (`"[.medicao_ruido]"`): atraso medido **1440 amostras = 30 ms**; trecho só com ruído: **-69 dB (SNR de entrada 20 dB) a -90 dB (0 dB)**. SNR de saída contra a fala limpa: 8,4 / 7,3 / 6,7 / 5,8 dB para entradas de 20 / 10 / 5 / 0 dB, ou seja, **ganho de SNR de -12,9 / -4,0 / +0,5 / +4,5 dB**. Leitura honesta: com o microfone já limpo (≥ 10 dB de SNR) o filtro **mexe na própria voz** e piora a comparação de forma de onda; ele só compensa com ruído alto. Por isso é opcional e tem controle de intensidade.
- CPU: **~3,9-4,1 %** de um núcleo (≈ 40 ms de processamento por segundo de áudio), sem otimização SIMD.
- **No app real** (microfone do headset, quarto quieto, voz original): nível no `CABLE Output` **-65,6 dBFS (rms) desligado → -100 dBFS ligado** (ruído de ambiente eliminado); latência do painel **121,5 → 151,5 ms** (+30 ms); carga do processamento média 5,3 % (pior bloco 8,5 %, 1,7 ms). Clique no botão e **Ctrl+Shift+F7** ligam e desligam (conferido pelo estado do botão).
- **Não verificado:** como a **minha voz** soa com o filtro (não falei durante o teste e não consigo ouvir); ruído de outras vozes/música; 44,1 kHz dentro do app (testado só em unidade); outros PCs.

## 03/12/2026 — Instalador final desta rodada (Opus + Demônio novo + RNNoise)
- `VoiceChanger-Setup-0.1.0.exe` = **6,8 MB** (commit da redução de ruído). Instalação silenciosa: código 0; exe idêntico ao do build (hash); **o app instalado abriu e ficou rodando**; desinstalação: código 0, pasta removida, presets preservados (70 arquivos).
- Na biblioteca do dono, o app atualizou sozinho: marcador `3` e **Demônio** com os valores novos (pitch -6, formant -3, drive 7).
- **Não verificado:** o assistente com janelas, instalar em outro PC.

## 03/12/2026 — Teste de TODOS os presets por reconhecimento de fala (e ajuste dos ruins)
Pedido do dono: testar os outros presets para ver se algum está ruim como o Demônio estava, e ajustar. **Método** (ferramentas em `tools/medicao/`, reproduzível):
a voz pt-BR "Maria" do Windows diz 7 frases (45 s, nível de microfone); cada um dos 68 presets processa essa fala pelo mesmo caminho do app (cadeia + limitador -1 dBFS); o **faster-whisper `base`** (offline) transcreve; nota = 100 x (1 - erro de palavras). Segunda nota: o mesmo áudio com ruído branco de 8 dB de SNR do lado de quem ouve. Referência sem preset: **99 limpo / 88 com ruído**.
- **Antes:** 4 presets com nota **0** limpo (Catedral, Espacial, Terror, Fantasma; o Whisper só repetia palavras), Caverna 35, Alienígena 54, Gigante 59, Estádio 70, Reverberação 71, Trailer épico 76, Subaquática 77, Sussurro 78, Metálica 78, Mago antigo 78, Eco 84, Vilão sombrio 88. O Demônio novo já estava em 93. Quase todos esses somavam **eco + reverb (+ flanger/coro)** altos; Alienígena/Gigante/Monstro tinham também pitch + formant extremos.
- **Como ajustei:** busca por medição (`busca_ajuste.py`): reduzi juntos eco/reverb/flanger/coro por um fator e escolhi o **maior** fator que mantém nota limpa >= 92 e com ruído >= ~40-45; para Alienígena, Gigante e Monstro, grade de pitch/formant e distorção. A "personalidade" não some: a cauda nos vãos entre frases continua entre -7 e -12 dB da fala em Catedral/Espacial/Terror/Fantasma/Caverna/Estádio (sem preset: -46 dB).
- **Depois** (limpo / com ruído): Catedral 93/41, Espacial 96/44, Terror 95/67, Fantasma 93/66, Caverna 93/46, Alienígena 94/(0 no ruído de 8 dB, mas 77 e 66 com ruído de 14 e 11 dB), Gigante 98/21 (67 e 54 com 14 e 11 dB), Estádio 94/50, Reverberação 93/48, Trailer épico 94/54, Subaquática 94/56, Sussurro 93/88, Metálica 98/57, Mago antigo 96/56, Eco 96/56, Vilão sombrio 95/51, Corredor 96/72, Monstro 96/59. Referência: Masculina profunda (só pitch) 99 limpo, 78 e 76 com ruído de 14 e 11 dB.
- Valores novos de pitch/formant: Alienígena +3/-3 (era +5/-5), Gigante -6/-4,2 (era -10/-7), Monstro -6/-4 com distorção 8 e tom 5 kHz (era -8/-6, distorção 14).
- **Volume** refeito por medição para os 14 presets que mudaram (ficam todos dentro de +-0,25 dB da entrada). Teste do app: `vc_tests` **126/126**.
- **Os outros 49 presets não foram alterados**: todos com nota limpa >= 91 (a maioria 94-99); com ruído de 8 dB ficam entre 49 (Garagem) e 91 (Megafone), perto do que um preset só de tom/EQ já faz (Masculina profunda 59). Gramofone: 99 limpo, 0 com ruído (o preset já tem chiado de disco de propósito; o Whisper se perde).
- Bibliotecas já instaladas: marcador de fábrica **"4"**; o app reescreve só os 19 presets revisados (favorito mantido).
- **Limites honestos:** (1) o Whisper não é um ouvido humano: dá um número comparável, não a opinião de uma pessoa; (2) com ruído a nota fica instável perto de 0 (o Whisper às vezes repete palavras), por isso uso o ruído só para comparar; (3) usei **uma voz sintética feminina** (a única voz pt-BR instalada); o áudio que o dono enviou é um som de "aaaa" (não é fala), então não serviu como referência; (4) **não ouvi nada**: o dono precisa escutar Catedral, Fantasma, Espacial, Alienígena e Gigante e dizer se a personalidade ainda agrada.

- **Instalador regerado** com os presets revisados: `VoiceChanger-Setup-0.1.0.exe` = 6,8 MB. Instalação silenciosa código 0, exe idêntico ao do build (hash), app instalado abriu e ficou rodando, **a biblioteca do dono foi atualizada sozinha** (marcador "4"; Catedral com reverb 0,22, antes 0,55), desinstalação código 0.

## 03/12/2026 — Medição do som do Clownfish 2.15 (a pedido do dono; sem mexer no programa)
Método: instalador oficial (assinatura válida, licença MIT na página oficial), função **Process Audio File** do próprio programa, mesma frase de teste (Maria, 45 s). Saída em MP4, decodificada e medida (tom por autocorrelação, nota de reconhecimento de fala igual à dos nossos presets). Não foi instalado nenhum efeito no microfone do Windows.
- **Vozes de tom** (tom mediano vs. original): Male **−3,1 st**, Female **+3,9**, Helium **+8,0**, Baby **+11,9**, Mutation +4,5, Fast Mutation +5,0, Slow Mutation +10,3 (as três com variação de tom maior: desvio ~4 st contra 2 st do original).
- **Personagens sem mudar o tom:** Alien, Robot, Clone, Old radio (tom 183-184 Hz = original); Atari +3,0 st e instável. Alien e Robot enchem os vãos de som (modulação; o Alien deixa ~-2 dB nos vãos).
- **Ambientes** (energia nos vãos entre frases; original -46 dB): Town hall -35 dB (eco ~60 ms), Cave -23 dB (eco ~250 ms), Ghost -16 dB (cauda ~0,9 s), Long echo -11 dB (ecos a cada 250 ms, cada um ~70 % do anterior), Loud echo -4,5 dB (ecos de 250/500/750/1000 ms quase do mesmo volume), Chorus -45 dB.
- **Nota de reconhecimento (limpo):** Male 99, Female 96, Helium 95, Robot 98, Town hall 98, Chorus 96, Cave 95, Radio 96, Atari 92, Fast Mutation 92, Mutation 93, Ghost 88, Slow Mutation 79, Long echo 67, Clone 66, Baby 59, **Alien 0, Loud echo 0**. Ou seja: o próprio Clownfish tem sons de nota 0 que as pessoas usam; a nota do reconhecedor não mede se o som é bom.
- Limites: a estimativa de resposta ao impulso (eco) é ruidosa para Alien/Robot/Atari (efeitos não lineares); a medição do eco só vale para os de eco/reverb. Não foi medido nada com voz real (só a voz sintética).

## 03/12/2026 — Fábrica revisão 6
7 presets refeitos, níveis remedidos (MED 0,00 dB em todos). `vc_tests`: **128/128**. Instalador `VoiceChanger-Setup-0.1.0.exe` gerado; app aberto contra a biblioteca real (marcador 4) migrou para marcador 6, com 85 presets e 17 em Clássicos. Instalador em si (instalar/desinstalar) não foi executado nesta rodada.

## 03/12/2026 — Fábrica revisão 7
6 presets (Mulher 1,85 e Voz grossa −4,5, com Salão/Coro); `vc_tests` 128/128; níveis medidos (≤0,12 dB). Pitch 1,85 vs Clownfish: 0,1 dB; Salão 0,1 dB; Coro ≈2 dB (aproximado).

## 03/12/2026 — Pitch da saída, retorno da voz e recentes
`vc_tests` 131/131 (3 testes novos do MonitorBuffer: relógios iguais, deriva de até 0,4 % sem buracos e sem acúmulo de atraso, onda sem estalos). A interface (slider, botão de retorno, recentes) compila, mas NÃO foi aberta nem ouvida nesta rodada (havia outra instância do app aberta).

## 03/12/2026 — Atraso do tom 120 → 50 ms
Pitch com janela de 50 ms: latência medida na fala (lag) 50 ms; `vc_tests` 131/131; 35 trims remedidos (todos dentro de ±0,6 dB).

## 03/12/2026 — Gravador (1.1.0)
**Executado de verdade**
- `vc_tests`: **159/159** (eram 131). Novos: 24 do modelo de edição (apagar/colar/silenciar/fade/ganho/normalizar/inverter com desfazer e refazer exatos, marcadores acompanhando as edições, limite do histórico, forma de onda igual à varredura simples mesmo após editar, texto de marcadores ida e volta, projeto salvo e aberto idêntico, arquivo cortado/lixo dá erro sem travar), 3 da fila de gravação (ordem, virada do anel, leitor lento perde o mais antigo e conta, duas threads sem perder amostra), 2 do codificador MP3 (48 e 44,1 kHz com tamanho coerente com o bitrate; 22,05 kHz convertido).
- **Exportação nos 6 formatos**, pelo próprio programa (`Sucuzinho.exe --autoteste-exportar <pasta>`): tom de 2 s a 48 kHz gravado e **lido de volta**: WAV 16 bits 192 104 bytes, WAV 24 bits 288 104, WAV 32 bits float 384 104, FLAC 129 119, OGG Vorbis 10 304, MP3 49 391 (2,04 s). Todos com a duração certa e pico de 0,50 no meio (áudio real, não silêncio). O codificador MP3 do Windows gravou em **estéreo** (duas cópias do mono): o modo mono dele foi recusado e o programa tenta estéreo sozinho.
- Interface testada com a instância de teste (`--instancia-teste`), por UI Automation e cliques reais: gravar ~5 s do microfone real, parar, marcadores por botão (aparecem na trilha e na lista, coloridos), seleção arrastando, apagar (os marcadores acompanham e o tempo total diminui), desfazer/refazer, marcador de região com seleção, janela de exportação (aparece com os textos corretos), **recuperação**: a instância de teste foi encerrada de propósito com uma gravação não salva e, ao abrir de novo, ofereceu recuperar (0:05) e recuperou com o marcador.
**Não verificado**
- Não ouvi nenhuma gravação nem a reprodução (Tocar) nem "Aplicar preset ao trecho" (só compila e roda).
- O fluxo completo do seletor de arquivo do Windows ao exportar/salvar projeto pela interface não foi concluído em automação (a janela abre; digitar o caminho por automação não funcionou). Salvar/abrir projeto está coberto pelos testes de lógica, não pelos botões.
- Exportar "um arquivo por marcador", carregar marcadores de .txt e gravações longas (30 min) não foram executados pela interface.
- Não testei no Discord/OBS.

## 03/12/2026 — Gravador: takes numerados, aba de vozes, indicador de sinal (melhorias da 1.1)
**Executado de verdade**
- `vc_tests`: **172/172** (eram 159). Novos (13): takes numerados 1..N em sequência, take vazio não é criado, trazer um take para trás / levar para frente troca o áudio e **renumera sozinho**, marcadores andam junto com o take, desfazer e refazer da troca de ordem, índices inválidos não mudam nada, apagar o áudio de um take remove e renumera, novo take depois de editar zera o desfazer e continua a numeração, takes ficam no projeto mas fora do .txt de marcadores, nomes de arquivo 1..N (01..12 quando passa de 9), projeto malformado com takes sobrepostos ou fora do áudio não quebra (achado de revisão de segurança, corrigido).
- Interface testada pela instância de teste (UI Automation, microfone real em silêncio): 3 vezes Gravar/Parar + marcador no meio da fala → 3 takes na lista e na onda; cada marcador caiu no **início** do take, não no ponto em que o botão foi apertado; "Para trás" duas vezes levou o take 3 para a posição 1, os números foram refeitos e os marcadores foram junto; quarta gravação entrou depois das três sem perguntar nada; aba Vozes lista os presets com busca; durante a gravação a onda mostra a gravação inteira e os marcadores aparecem (antes sumiam por causa do zoom — falha achada pela revisão do ChatGPT e confirmada no print).
**Não verificado**
- Não ouvi nada (sem fala real nos testes); clicar numa voz da aba Vozes e gravar com ela não foi testado ouvindo.
- Exportar "um arquivo por voz" pelo seletor de pasta do Windows não foi executado (os nomes 1..N estão cobertos por teste de lógica).
- Recuperação com várias vozes (apagar o app no meio do segundo take) não foi repetida nesta rodada.
- Arrastar para reordenar não existe: a ordem muda pelos botões Para trás / Para frente.

## 04/12/2026 — Versão 1.1.2 (Gravador)
**Executado de verdade**
- `vc_tests`: **213/213** (eram 172). Novos: guardas de gravação (limites de disco 2 GB / 500 MB / 100 MB, minutos restantes, texto escuro ou claro sobre cada cor), timecode (9 taxas de quadro, drop frame, ida e volta), EDL e XML do Resolve (cores, nomes, escape, caminhos, posições em quadros), operações de voz (nome, regravar, apagar vários trechos, identificador permanente), ferramentas de áudio (loudness, reamostragem, silêncios, redução de ruído). Detalhes dos testes de ferramentas na seção da 1.2.0.
- **Atalho global de marcador com outro programa na frente**: com o Bloco de Notas em primeiro plano e a gravação rodando, Alt+Shift+7 criou o marcador "Sombrio" e Alt+Shift+E criou "Monstros"; repetir a mesma tecla no mesmo ponto mostrou o aviso "Já existe" e não duplicou.
- **Interface (instância de teste, UI Automation e cliques reais)**: modo compacto abre uma janela pequena sempre à frente (a principal é minimizada), Gravar mostra "GRAVANDO voz 1", tempo, barra de nível e "Sem sinal: confira o microfone" (o microfone estava em silêncio), Parar volta ao estado parado, "Abrir o Sucuzinho" restaura a janela principal. Menu Marcadores ▾ abre com Exportar, Importar e Atalhos de marcador; a janela de atalhos lista as 16 combinações. A barra de botões por contexto e o indicador "Sessão não salva" foram vistos em print.
- **Gravação longa (autoteste interno `--autoteste-longa`, microfone real em silêncio, taxa de 48 kHz)**
  - 1 minuto: 60,02 s recebidos em 60,03 s de relógio, 0 amostras perdidas, memória 128 MB.
  - **30 minutos: 1800,10 s recebidos em 1800,17 s de relógio (diferença -0,075 s), 0 amostras perdidas, memória máxima 434,7 MB, arquivo de recuperação 329,6 MB.** Durante esse teste, compilações do projeto e testes de interface rodaram no mesmo computador.
  - **60 minutos: 3600,50 s recebidos em 3600,56 s de relógio (diferença -0,057 s), 0 amostras perdidas, memória máxima 546,6 MB, arquivo de recuperação 659,3 MB.** Compilações, geração de instalador e testes de interface também rodaram durante esse teste. A memória cresce de forma linear (cerca de 11,5 MB por minuto), o que daria cerca de 1,4 GB em 2 horas, o limite do app (extrapolação: 2 horas não foram gravadas).
**Não verificado**
- O sinal gravado foi silêncio (pico -50 dBFS): o teste prova que nenhuma amostra se perde e que a memória cresce de forma linear, não que a voz fica boa.
- Nada foi ouvido por pessoa nesta versão. A janela de aviso de disco com pouco espaço real não foi provocada (só a lógica dos limites foi testada).
- Instalador novo por cima da versão anterior: não repetido nesta rodada.
- Nada disso foi aberto no DaVinci Resolve, no Discord ou no OBS.

## 04/12/2026 — Versão 1.2.0 (edição de voz e entrega)
**Executado de verdade**
- `vc_tests` **213/213** (as ferramentas novas já entraram na contagem da 1.1.2). Principais conferências: seno de 1 kHz com pico de -20 dBFS mede -23 LUFS (±0,15), dobrar a amplitude soma 6,02 dB (48 e 44,1 kHz), a porta ignora silêncio longo, áudio curto ou mudo é recusado, o ganho para o alvo respeita o teto de pico; reamostragem 44,1→48 kHz mantém duração, frequência (2000 cruzamentos por segundo para 1 kHz) e amplitude, ida e volta com três tons fica abaixo de -60 dB de erro, tom acima da nova banda é cortado (mais de 50 dB); silêncios achados nos pontos certos, com folga, sem cortar o início; redução de ruído mantém o tamanho e baixa o chiado branco (RMS abaixo de 70%); regravar voz mais longa/curta empurra as seguintes, mantém marcadores, desfaz e refaz exatos; apagar vários trechos num só passo de desfazer; nome e identificador de voz ficam no projeto.
- **Interface (instância de teste, cliques reais, microfone em silêncio e arquivos de fala)**
  - Gravar 3 vozes → **Dar nome** ("Demônio" com acento) aparece na lista como "Voz 3  Demônio" → **arrastar** a voz 3 para o topo (os números se refizeram, o nome e o marcador foram junto) → **Regravar voz 2** (a voz antiga só trocou depois do "Sim": passou de 3,9 s para 5,0 s e a voz 3 andou, Ctrl+Z é oferecido).
  - Fala real (arquivo de 44 s): **Normalizar por loudness** mediu -23,3 LUFS com pico de -4,3 dBTP, aplicou +3,3 dB e avisou que o teto de pico (-1 dBTP) parou antes do alvo de -16; **Cortar silêncios** achou 7 pausas (8,4 s) e a gravação foi de 44 s para 36 s com um só passo de desfazer; **Reduzir ruído** rodou e manteve a duração.
  - **Gerar pacote para o Resolve** (três vozes, uma com nome, três marcadores): criou a pasta com `_Master.wav` (WAV 24 bits, tamanho coerente com 48 kHz × 3 bytes), `_Vozes.xml` (um clipe por voz, "Voz 2 Narrador", 0 a 81, 81 a 162, 162 a 242 quadros a 24 fps), `_Marcadores.edl` (Yellow, Red, Blue nos inícios das vozes: 01:00:00:00, 01:00:03:09, 01:00:06:18) e `_Informacoes.txt`.
  - Seletor de arquivo e de pasta do Windows funcionaram por automação (colando o caminho no campo).
**Não verificado**
- **Nada foi aberto no DaVinci Resolve**: se as cores, os nomes (inclusive com acento), a posição dos marcadores, a taxa 23,976/29,97 drop frame e o relink do WAV batem lá é só conferindo no programa; o texto do comentário do EDL (`|C:ResolveColor… |M:… |D:…`) vem de fontes de terceiros, não da documentação oficial.
- O resultado sonoro de **Reduzir ruído** em voz real com ruído de fundo não foi ouvido por pessoa; o teste de unidade só mede o chiado branco.
- **Exportar com 48 kHz** pelo diálogo e a opção de taxa de quadros 23,976 / 29,97 / drop frame na janela de entrega não foram clicadas (a lógica tem testes; o clique, não).
- Regravar uma voz com taxa do dispositivo diferente da sessão (reamostragem automática) só tem teste de reamostragem, não foi provocada na tela.
- Gravação longa: as medições de 30 e 60 minutos (seção da 1.1.2) foram feitas no caminho de captura, que a 1.2.0 não mudou; a regravação de voz usa um buffer separado e só foi exercitada por 3 a 5 segundos pela interface.

## 04/12/2026 — Versão 1.2.1
**Executado de verdade**
- `vc_tests`: **224/224** (eram 213). Novos: rampa de volume em dB (primeiro, meio e último valor, desfazer, só o trecho escolhido), dividir voz (números refeitos, nome na primeira metade, limites recusados, desfazer), trocar um trecho dentro de uma voz (marcadores e vozes seguintes andam; gravar além do fim estende a última voz), remover cliques (estalo de 1 e de 3 amostras removidos com erro abaixo de 0,02, nada muda longe deles, fala limpa e chiado ficam iguais, rajada de 20 ms não é estalo, pulsos agudos repetidos não contam), emenda de regravação, leitura de tempo digitado (vírgula, minutos, horas, inválidos).
- **Janela real (instância de teste, 1.2.1)**
  - Arquivo de fala de 10,5 s com 4 estalos injetados: *Remover cliques* achou **4** (a primeira versão achava 81; ver Rodada 20). O áudio não foi ouvido por pessoa.
  - **Repetir**: ligado e tocando uma seleção de 10,5 s, o botão seguiu como "■ Parar" depois de 14 s; Esc parou e voltou para "▶ Reproduzir".
  - **Ctrl+E** (abriu a janela Exportar áudio), **Ctrl+X** (total 10 s → 9 s) e **Ctrl+V** (voltou a 10 s) conferidos depois da correção; Ctrl+S e Ctrl+C não foram apertados um a um.
  - **Ctrl+A, Ctrl+L, Ctrl+Z, Ctrl+Y** (estado dos botões Desfazer e Refazer conferido), **Ctrl+G** (digitado "2,5 4": selecionou 0:02.500 a 0:04.000 e o cursor foi para o início), **Ctrl+I** (duas vozes viraram três: 0-2 s, 2-4 s, 4-9 s), setas (0,1 s e Ctrl 1 s), Page Up e Page Down (pararam nos marcadores e avisaram no fim), Shift+End.
  - **Regravar trecho** com seleção de 1,5 s: tocou a pré-escuta ("■ Cancelar" no botão), começou a gravar sozinho ("● REGRAVANDO trecho"), o diálogo disse "O trecho novo (8,6 s)… substitui o trecho de 0:02.500 (1,5 s)", o Sim trocou (total passou de 10 para 17 s) e Ctrl+Z voltou ao total de 10 s.
  - **Rampa de volume** 0 → -12 dB aplicada pelo menu (mensagem de confirmação conferida; o resultado sonoro não foi ouvido).
  - Janela "Atalhos de edição" aberta e relida.
**Não verificado**
- O resultado sonoro de **Remover cliques**, **Rampa de volume** e da **emenda do trecho regravado** não foi ouvido por pessoa. O microfone do teste estava em silêncio: a regravação de trecho provou o fluxo (pré-escuta, gravação, confirmação, troca, desfazer), não a qualidade da voz.
- Em fala sintética sem estalos (8 arquivos, cerca de 85 s) o detector marcou 4 pontos na simulação em JavaScript do algoritmo (consoantes secas); no programa real só foi medido o arquivo com os 4 estalos. Em voz humana real o número de falsos pontos pode ser diferente.
- Regravar trecho com taxa do dispositivo diferente da sessão (reamostragem) só tem teste de reamostragem. Cancelar a pré-escuta pelo botão não foi clicado (só o caminho normal).
- Nada foi aberto no DaVinci Resolve; a janela de instalação sobre a versão anterior não foi repetida.

## 04/12/2026 — Versão 1.3.0 (visual novo)
**Executado de verdade**
- `vc_tests`: **224/224**. A 1.3 só mexe na interface; o motor de áudio e a biblioteca não mudaram.
- App compila sem aviso. Instalador `Sucuzinho-Setup-1.3.0.exe` (8,77 MB) e `Sucuzinho-Portatil-1.3.0.zip` (6,44 MB) gerados. O zip foi aberto, o `Sucuzinho.exe` de dentro rodou com o título "Sucuzinho 1.3.0 [teste]", e os ícones do exe e do instalador são o suquinho novo.
- **Janela real (instância de teste, que usa a biblioteca e as configurações do dono)**
  - Todas as páginas a 1328 px e Painel e Gravador a 1000 px (barra lateral só com ícones).
  - **Diálogos:** Nova pasta, Renomear preset, Apagar preset e Apagar pasta abriram no visual novo. Sim e Não conferidos.
  - **Defeito achado e corrigido:** digitar logo depois de abrir *Renomear* não escrevia nada, porque o campo não tinha o cursor, e o Enter salvava o nome antigo com a mensagem "Preset renomeado.". Depois da correção, o texto digitado direto ("Teste regressao 13") virou o nome do preset.
  - **Biblioteca:** Ouvir ("Gravando 4 segundos: fale uma frase agora…"), Duplicar (criou "Adolescente (cópia)"), Renomear, Apagar (foi para a lixeira interna), Nova pasta por digitação ("Pasta criada.") e Pasta ▾ → Apagar pasta. Depois do teste, a cópia e a pasta foram tiradas da lixeira interna. A lista de arquivos da biblioteca foi comparada com a de antes do teste: **0 diferenças**.
  - Busca sem resultado mostra "Nenhum preset com esses filtros…".
  - **Modo compacto:** parado ("PARADO", 0:00.000) e gravando 3 s pelo próprio botão da janela ("GRAVANDO VOZ 1", 0:03.319, pico -48 dB e médio -57 dB, borda e tempo vermelhos). Parar voltou ao estado parado.
**Não verificado**
- A instalação por cima da versão anterior não foi feita, porque a 1.1.1 do dono estava aberta e não foi fechada.
- Os botões Mover, Ícone, Importar zip e Exportar zip da Biblioteca nova, e Salvar como novo, Sobrescrever e Gravar teste do Editor novo, não foram clicados nesta rodada. A lógica deles não mudou desde a 1.2.1 e tem testes.
- No Gravador novo não foram clicados Exportar, Pacote do Resolve e Regravar trecho. Na lista de vozes favoritas por tecla não houve teste com favoritos, porque o dono não tem nenhum e não foram marcados por ele. Também não houve teste com um som tocando no Soundboard.
- Leitor de tela: os nomes dos controles foram lidos pela automação do Windows, mas nenhum leitor de tela real foi usado.

## 04/12/2026 — Versão 1.3.1 (ajustes de leitura e telas vazias)
**Executado de verdade**
- `vc_tests`: **224/224**. App compila sem aviso.
- **Janela real (instância de teste)**: Painel, Biblioteca sem seleção, Editor, Gravador vazio e com áudio, Soundboard, Atalhos e Configurações a 1344 px; Editor a 1000 px. Nenhum texto cortado com as letras maiores.
- **Exportar áudio** (antes na lista de não testados): abriu o arquivo `f0.wav` (4,776 s, 48 kHz, mono, 16 bits), escolheu WAV 16 bits, Gravação inteira, Taxa da sessão, salvou pela caixa "Exportar como". O arquivo exportado tem os mesmos 229224 quadros, 48 kHz, mono, 16 bits, 4,776 s; a barra de estado mostrou "Exportado: … (447.8 KB)".
- **Pacote do Resolve** (antes na lista de não testados): gerou a pasta `…_Entrega` com Master.wav (mono, 24 bits, 48 kHz, 4,776 s), Vozes.xml (bem-formado, 1 clipe), Marcadores.edl (cabeçalho, 0 marcadores, como esperado sem marcadores) e Informacoes.txt (formato, duração, 24 fps, início 01:00:00:00 e passo a passo de importação).
**Achado**
- O XML aponta o WAV por **caminho absoluto** (`file:///C:/…`). Se a pasta de entrega for movida para outro computador, o Resolve vai pedir para localizar o arquivo; o TXT já diz "Se pedir, aponte a pasta onde está o WAV". Não foi mudado nesta versão.
**Não verificado**
- Instalar por cima da versão anterior (a 1.1.1 do dono está aberta). Mover, Ícone e Importar/Exportar zip na Biblioteca; Salvar como novo, Sobrescrever e Gravar teste no Editor; Regravar trecho no Gravador; favoritos por tecla preenchidos; um som tocando no Soundboard; leitor de tela real.
- **Nada foi aberto no DaVinci Resolve** e o som do Remover cliques, da rampa e da emenda do punch continua sem ser ouvido por pessoa.

## 04/12/2026 — Versão 1.4.0 (alternar presets e atalhos por efeito)
**Executado de verdade**
- `vc_tests`: **229 casos**, todos passam (5 novos em `test_preset_swap.cpp`: volta ao anterior, alterna ao repetir, sem histórico, preset apagado, preset atual fora da lista). App compila sem aviso.
- **Janela real (instância de teste, 1100x720)**: a tela Atalhos mostra a nova linha "Alternar com o preset anterior" (Ctrl+Shift+F6) e a aba "Por efeito" com os 11 efeitos, "Sem atalho" e Limpar apagado; a lista rola.
- **Captura de tecla por efeito**: cliquei em Reverberação e segurei Ctrl+Shift+F4 por 350 ms; a tecla ficou salva ("Atalho salvo.") e Limpar foi habilitado.
- **Atalho por efeito funcionando**: com o preset ASMR suave aplicado, Ctrl+Shift+F4 fez o Painel mostrar "modificado no Editor, ainda não salvo"; apertando de novo, o aviso sumiu.
- **Alternar presets funcionando**: Ctrl+Shift+F12 foi de Alienígena para Anão; Ctrl+Shift+F6 voltou para Alienígena; F6 de novo foi para Anão.
- Os atalhos foram acionados por teclas seguradas (keybd_event). SendKeys não serve: aperta e solta rápido demais para a leitura a 40 Hz.
**Não verificado**
- O **som** da reverberação (ou de outro efeito) ligando e desligando não foi ouvido; só o estado da cadeia e o aviso do Painel.
- Bipes ao trocar não foram ouvidos nesta rodada.
- Instalar por cima da versão anterior (a 1.1.1 do dono está aberta), e os itens antigos da lista de não verificados.
- A instância de teste usa as configurações do dono: depois do teste, tirei as chaves novas, voltei a lista de recentes e o estado atual para ASMR suave.

## 04/12/2026 — Versão 1.4.1 (estado de cada efeito)
**Executado de verdade**
- App compila sem aviso; `vc_tests` 229/229 (nada mudou na lógica testável).
- Janela real (instância de teste, 1100x720): a aba Por efeito mostrou Ligado agora em Redutor de ruído, Equalizador, Compressor e Reverberação, e Desligado agora nos demais, no preset ASMR suave.
**Não verificado**
- A mudança do texto ao apertar um atalho por efeito com a aba aberta não foi vista de novo nesta versão (a atualização é a mesma verificação a 5 Hz que atualiza o resto da tela).

## 04/12/2026 — Versão 1.5.0 (estouros reais e latência medida)
**Executado de verdade**
- `vc_tests`: **242 casos**, todos passam (13 novos: 7 de `ClipCounter`, 6 de `ClickProbe`). App compila sem aviso.
- **Janela real**: o Painel mostra "Estouros: entrada 0, saída 0" e Limpar; Detalhes técnicos mostra "Pico da sessão: entrada -44,8 dB, saída -40,4 dB". Configurações, Áudio mostra o botão e o resultado.
- **Medir latência pelo cabo** (clicado de verdade, saída CABLE Input, 48 kHz, buffer de 960 amostras): **129,5 ms** de mediana (mínimo 128,0, máximo 130,7), 5 de 5 cliques achados. O driver informa 20,0 ms de saída; a diferença é o cabo e os buffers de captura. O manual já citava cerca de 120 ms medidos para o cabo, em outra ocasião, o que combina com este valor. O total estimado ficou em 151,0 ms (microfone 20,0 + efeitos 1,5 + medido 129,5).
**Não verificado**
- O **estouro real** não foi provocado na janela (não dá para estourar o microfone daqui): a contagem está provada só pelos testes automáticos. O ponto vermelho e o texto "Sinal estourando" na barra lateral não foram vistos.
- A medida de latência não foi comparada com um instrumento externo; ela mede um trecho (saída até captura do cabo). Com outra taxa no CABLE Output a medida recusa (mensagem), mas esse caso não foi exercitado.
- Os cliques passaram pelo CABLE Input com o app do dono e o Discord abertos; não sei se alguém estava ouvindo.

## 04/12/2026 — Versão 1.6.0 (Gravador: vozes, marcadores, alças e grade)
**Executado de verdade**
- `vc_tests`: **249 casos**, todos passam (7 novos): apagar a voz apaga o marcador do início dela; apagar só o começo não apaga; apagar vários trechos leva os marcadores das vozes inteiras apagadas; um marcador por voz (trocar categoria mantém o texto, mesma categoria não muda nada, fora de voz não cria); gravar entra no desfazer e o refazer devolve o áudio; 20 níveis misturando gravações e edições. Os testes antigos de "gravar zera o desfazer" foram trocados pelos novos.
- `Sucuzinho.exe --autoteste-onda` (eventos de mouse **sintéticos** mandados direto à onda e à visão geral, sem usar o mouse do PC), 13 de 13: clique escolhe a voz certa e a seleção é exatamente ela; o cursor fica onde se clicou; botão direito avisa uma amostra dentro da voz e não mexe na seleção; as três alças (fade in, fade out, volume) são achadas e arrastadas e devolvem a voz e o valor (arrastar 30 px para cima = +10,00 dB); clique na visão geral leva a onda; arrastar fora da janela da visão geral seleciona.
- `Sucuzinho.exe --autoteste-colar`, 13 de 13: decodifica bitmap do Windows de 24 e de 32 bits, de baixo para cima e de cima para baixo, com as cores e as linhas certas; recusa bitmap truncado e buffer menor que o cabeçalho; grava o PNG quadrado de 256 px com o recorte central, abaixo do limite de 2 MB.
- **Janela real** (instância de teste, antes dos ajustes finais): gravei 3 vozes, o painel mostrou as alças da voz selecionada (fades e linha de volume em 0,0 dB), a visão geral embaixo com a divisão das vozes e o retângulo da janela, o marcador no início da voz 3, e a aba Vozes com a grade de miniaturas, o seletor de pastas, "+ Pasta" e "Salvar aqui". Clique na onda selecionou a voz 2 (alças e destaque na visão geral).
**Não verificado**
- **Botão direito apagando a voz, Salvar aqui, + Pasta e colar imagem com Ctrl+V na janela real**: não foram clicados de verdade. Os cliques automáticos pelo Windows se perderam (o PC estava em uso e a janela de teste foi minimizada por fora). O que cobre esses caminhos: os testes do modelo (apagar a voz e o marcador), os autotestes acima (eventos, decodificação e PNG) e a revisão do código.
- **Ler a imagem da área de transferência de verdade** (formatos PNG, arquivo copiado, bitmap): só a decodificação do bitmap e a gravação do PNG foram exercitadas; o acesso à área de transferência do Windows não foi testado para não mexer no que o dono tem copiado.
- A alça de volume e os fades não foram ouvidos; só os valores e o efeito matemático (testes de `fadeIn`, `fadeOut` e `amplify` já existentes).
- Instalar por cima da versão anterior não foi repetido para a 1.6.0.
- Ao testar, a instância de teste compartilhou a biblioteca do dono e uma gravação de teste de 10,6 s ficou na pasta de recuperação (a instância foi encerrada por fora); o app pode oferecer "Recuperar gravação": responder "Não".

## 08/12/2026 — Discord sem detectar a voz pelo CABLE Output (diagnóstico no PC do dono)
**Executado de verdade**
- Um programa de teste fora do Sucuzinho e do Discord (leitura MME do CABLE Output) mediu a voz e um tom tocado direto no CABLE Input (pico de cerca de -16 dBFS). O Discord (versão 1.0.9271, atualizado em 08/12) mostrava "não está detectando nenhuma entrada" com o mesmo sinal presente.
- Com **Supressão de ruído em Krisp** e **Cancelamento de eco** ligados, o tom não aparecia na barra do Discord. Com a supressão em Nenhum e o eco desligado, o mesmo tom passou a aparecer, estável, na metade da barra. Reiniciar o serviço de áudio do Windows deixou o Sucuzinho sem sinal no cabo até ser reaberto.
**Não verificado**
- A voz real do dono com o preset Demônio nessa configuração do Discord (só o tom foi testado).
- Se a atualização do Discord foi quem ligou ou reativou o Krisp.
- O problema do Audacity (não investigado).
- Defeito conhecido, ainda não corrigido: o Sucuzinho não reconecta sozinho ao áudio depois que o serviço de áudio do Windows é reiniciado (precisa fechar e abrir).

## 08/12/2026 — Versão 1.6.1 (reconexão do áudio parado)
**Executado de verdade**
- `vc_tests`: **254 casos**, todos passam (5 novos do `StallDetector`: contador que avança nunca acusa; acusa depois de N leituras iguais; um avanço zera a contagem; `reset` esquece o passado; limite 1).
- Instância de teste da 1.6.1 aberta por cerca de 40 s com o microfone e o cabo reais: ligou, o contador seguiu avançando e **não houve reabertura falsa** (nenhuma linha "PARADO" no `engine.log`).
**Não verificado**
- A reconexão num caso real: reiniciar o serviço de áudio do Windows exige administrador e não foi feito. O que prova a regra é o teste do detector; o que falta é ver o app voltar sozinho depois de `Restart-Service Audiosrv`.
- A causa do Audacity do dono (não investigada).

## 08/12/2026 — Versão 1.7.0 (microfone padrão do Windows)
**Executado de verdade**
- `vc_tests`: **262 casos**, todos passam (8 novos de `DefaultMicPolicy`: aplica quando tudo está pronto; recurso desligado, motor parado, saída fora do cabo, microfone que é o próprio cabo e cabo ausente não aplicam; aplicado e tudo certo não faz nada; devolve ao parar ou ao desligar; esquece se o usuário trocou o padrão; não mexe se o cabo já era o padrão antes).
- `Sucuzinho.exe --autoteste-padrao` no PC do dono, 6 de 6: leu os três padrões de captura, achou o CABLE Output ativo, pôs os três como padrão, leu de volta, devolveu os originais e conferiu que voltaram (console e multimídia: Microphone (HyperX Cloud III); comunicação: CABLE Output).
- Instância de teste inteira: com a opção ligada, o app aplicou o CABLE Output nos três papéis em até 9 s e guardou os originais. **Matei o processo** (simulando queda): o padrão ficou no cabo e os originais ficaram guardados. Abri outra instância com a opção desligada: ela devolveu os originais sozinha em até 6 s e apagou o que estava guardado. Configurações do dono restauradas byte a byte.
**Não verificado**
- Fechar o app pelo "Sair" da bandeja devolver o padrão (o código usa o mesmo caminho de devolução, mas não executei esse fechamento).
- A janela de Configurações e do Guia de configuração vistas na tela (o app compilou e a opção funciona; não olhei o desenho dos controles novos nem o tamanho do guia, que ficou 24 px mais alto).
- Audacity ou outro programa gravando pelo microfone "Padrão" com a opção ligada; só a troca do padrão do Windows foi medida.
- Windows diferente do 11 do dono (a troca usa uma interface do Windows que não é documentada).

## 08/12/2026 — Versão 1.7.1 (microfone padrão: bandeja, captura pelo "Padrão", troca por fora)
**Executado de verdade, no PC do dono (instância de teste; configurações e padrões devolvidos ao final)**
- **"Sair" da bandeja:** o app chama o mesmo `systemRequestedQuit` que o menu usa (`--sair-em`). Com a opção ligada, os três papéis ficaram no CABLE Output durante o uso e voltaram para Microphone (HyperX Cloud III) ao sair; a chave `systemMic.prev` foi apagada. Não cliquei no ícone da bandeja em si.
- **Captura pelo "Padrão" (o que o Audacity usa):** toquei um tom de 1 kHz no CABLE Input e gravei pelo dispositivo padrão do Windows (winmm, WAVE_MAPPER, 2,5 s). Opção desligada: pico -65,7 dBFS (silêncio do microfone). Opção ligada: pico -23,2 dBFS, com o tom. Não abri o Audacity nem o Discord em "Padrão" nesta rodada.
- **Troca por fora:** com a opção ligada e o padrão aplicado, troquei o padrão para o microfone físico (`--definir-padrao`). 8 s depois continuava no físico (a 1.7.0 teria voltado ao cabo), a chave `systemMic.prev` ficou apagada e, ao sair, nada foi mexido. Depois devolvi os três papéis ao estado original do dono (console e multimídia: HyperX; comunicação: CABLE Output).
- `vc_tests`: 262 casos passam (a mudança é no app, não na regra pura).
**Não verificado**
- Queda do processo com a opção ligada na 1.7.1 (foi medida na 1.7.0; o código dessa parte não mudou).
- Cabo ou microfone desconectados de verdade (exige desativar o dispositivo como administrador); o aviso "Dispositivo desconectado. Tentando reconectar..." existe no código mas não foi provocado.
- O texto novo de Configurações na tela e o Audacity/Discord reais gravando pelo "Padrão".

## 08/12/2026 — Versão 1.7.2 (diagnóstico de áudio)
**Executado de verdade**
- `vc_tests`: **267 casos**, todos passam (5 novos de `SilenceWatch`: voz e ruído de quarto a -68 dBFS não acusam; zero digital acusa na N-ésima leitura e continua; um som zera a contagem; áudio parado não conta; limite mínimo 1).
- Relatório com o microfone real do dono (HyperX), 14 s depois de abrir: estado ligado, aviso "nenhum", todos os contadores em 0 (**sem falso alarme** com o microfone ligado), estouros 0, VB-Cable instalado, padrões do Windows e o evento de ligação. Mostrou também "falhas de buffer (driver): 1".
- Silêncio de verdade: troquei a entrada para o CABLE Output (que ninguém alimenta), por 18 s. O motor avisou "silêncio total" por volta dos 10 s, registrou o evento e o relatório mostrou "Avisos de silêncio total: 1" com a mensagem completa. Configurações e padrões do dono devolvidos iguais.
- A tela Sobre e ajuda com o botão novo foi vista num print de 1280x800.
**Não verificado**
- O aviso laranja desenhado no Painel (testei o texto no relatório, não a tela) e o clique no botão de copiar com a caixa de confirmação.
- Volta do sinal apagando o aviso (só nos testes automáticos da regra, não ao vivo).
- Microfone ou cabo desconectados de verdade e o contador "dispositivo sumiu" (exige desativar o dispositivo como administrador).
- Headset com mudo físico: ele pode mandar ruído em vez de zero digital; nesse caso o aviso não dispara.

## 08/12/2026 — Versão 1.7.3 (instalar por cima, no PC do dono)
**Executado de verdade** (instalação silenciosa `/SILENT`, com registro em `instsetup*.log` no rascunho; dados do dono salvos antes em cópia e por SHA-256 de 231 arquivos, fora o engine.log)
- **Setup 1.7.2 sobre a 1.6.0 do dono:** o Windows não tinha registro da instalação antiga (a chave de desinstalação não existia), então o instalador criou `ProgramsSucuzinho` ao lado de `ProgramsVoiceChanger`. A Área de Trabalho e o Menu Iniciar antigo continuaram abrindo a 1.6.0. **Isso foi um defeito do instalador.** Os dados ficaram idênticos.
- **Setup 1.7.3 depois da correção:** a pasta antiga `ProgramsVoiceChanger` e o grupo antigo do Menu Iniciar sumiram; o atalho da Área de Trabalho passou a apontar para `ProgramsSucuzinhoSucuzinho.exe`; a chave de desinstalação mostra "Sucuzinho 1.7.3"; o executável instalado é 1.7.3. Os 231 arquivos de `%APPDATA%Sucuzinho` continuaram **idênticos** (mesmo hash).
- **Setup 1.7.3 de novo sobre a 1.7.3** (instalação já registrada): continuou em `ProgramsSucuzinho`, sem criar outra pasta.
- **Abrir o app instalado** com os dados do dono: iniciou, ligou o áudio (HyperX → CABLE Input, 48000 Hz, buffer 480), mostrou "Recuperar gravação" por causa dos arquivos que o dono nunca quis recuperar, saiu pelo `--sair-em`, e os dados ficaram idênticos depois.
**Não verificado**
- Atualizar uma instalação **registrada** de versão mais antiga (a 1.7.2 registrada para a 1.7.3 foi coberta só pelo caso acima; não existe uma instalação antiga registrada neste PC para testar).
- Instalação limpa (sem nada antes), instalação "para todos" (administrador) e desinstalação nesta rodada.
- Opção "Iniciar com o Windows" marcada no instalador e atualização com o app aberto (o instalador pede para fechar).
- O aviso do Windows "editor desconhecido" (o instalador não é assinado).

## 08/12/2026 — Versão 1.8.0 (gravador mais seguro)
**Executado de verdade**
- `vc_tests`: **273 casos**, todos passam (6 novos: `OutageWatch` não acusa com o motor rodando, acusa entre 1,5 e 1,6 s de parada e volta rápida zera; `measureClipping` não acusa voz normal, conta sequências de 3 amostras no teto em positivo e negativo, e aceita vazio).
- **Queda do áudio de ponta a ponta no PC do dono** (`--autoteste-queda`): o app gravou, 3 s depois tirei o microfone da escolha (o motor fechou: "PARADO Escolha o microfone e a saída" no registro). A gravação **parou sozinha**, mostrou o aviso "Áudio caiu: gravação parada" e a voz gravada ficou guardada (há gravação não salva). Antes de testar, guardei os arquivos de recuperação antigos do dono e depois devolvi; configurações e os 231 arquivos de dados voltaram idênticos (mesmo hash).
- **Estouro por voz na tela:** com 3 vozes de teste (normal, estourada, baixa) a lista de Takes mostrou "pico -8,0 dB", "estourou 3209x" em vermelho e "pico -34,0 dB". Print 1280x800.
**Não verificado**
- Queda por desconexão física real do headset ou do cabo (simulei tirando o microfone da escolha, que também deixa o motor parado).
- O aviso de estouro no texto de status logo depois de gravar de verdade com um microfone estourando (só testei a mesma regra na lista).
- Como a lista de Takes se comporta com gravações de muitas horas (o cálculo passa pelo áudio todo, uma vez por edição; não medi o tempo).
