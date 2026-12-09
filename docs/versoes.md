# Versões do Sucuzinho

A versão aparece no título da janela, em Configurações (rodapé) e no nome do instalador (`Sucuzinho-Setup-1.0.0.exe`). Regra: **cada melhoria entregue aos amigos sobe o número** (1.0.0 → 1.1.0 → 1.2.0; correção pequena: 1.0.1). O instalador novo instala por cima do antigo e mantém presets e configurações.

## 1.0.0 (03/12/2026) — primeira versão "oficial"
(a 0.1.0 foi a de testes)
- Bandeja do sistema (fechar a janela só esconde; iniciar com o Windows já escondido; abrir de novo traz a janela).
- Guia de configuração na primeira abertura (confere microfone, cabo virtual, fone) e em Configurações.
- Biblioteca: botão ▶ Ouvir (ouve o preset sem aplicar); ícones únicos; 91 presets, incluindo Mulher 1,85 / Voz grossa −4,5 com Salão e Coro.
- Painel: seletor Voz modificada / Voz original / Mudo; pitch da saída com botões 1,85 / −4,5 / zerar; retorno da própria voz no fone; recentes; detalhes técnicos recolhidos.
- Atalhos Ctrl+Shift+1..9 para os 9 primeiros favoritos.
- Atraso do tom reduzido (120 → 50 ms).
- Corrigido o aviso falso "modificado".

## 1.1.0 (03/12/2026) — Gravador
O Sucuzinho agora também grava e edita.
- Aba **Gravador**: gravar o *microfone modificado* (a voz que sai para o Discord/OBS) ou o *microfone original*; forma de onda com zoom, seleção e régua de tempo; tocar no fone do teste.
- Edição: cortar, copiar, colar, apagar, silenciar, manter só a seleção, fade in/out, ganho, normalizar, inverter, **aplicar o preset ativo a um trecho**, desfazer/refazer sem limite prático.
- **Marcadores coloridos** com as 16 categorias (Water Power, Fire Power, Monsters...), na trilha acima da onda e numa lista; teclas 1-0 e Q-Y marcam na hora, inclusive gravando.
- Abrir áudio (WAV, MP3, FLAC, OGG, OGG Opus, AIFF, WMA, M4A) para editar.
- **Exportar** WAV 16/24/32 bits, FLAC, OGG Vorbis e MP3; a gravação inteira, só a seleção, ou um arquivo por marcador; com lista de marcadores em .txt.
- **Projeto** (.sucuzinho): salvar, abrir, reverter ao último salvamento. Gravação interrompida (programa fechado, queda de energia) é **recuperada** na próxima abertura.
- Avisa antes de sair com gravação não salva.

## 1.1.1 (03/12/2026) — melhorias do Gravador
- Gravar várias vozes em sequência: cada Gravar/Parar vira a voz 1, 2, 3… na lista Takes e na onda.
- Trazer uma voz para trás ou para frente: os números se refazem sozinhos e os marcadores vão junto.
- O marcador cai sempre no início da voz gravada.
- Aba Vozes ao lado de Marcadores: escolhe a voz (preset) sem sair do Gravador.
- Exportar um arquivo por voz, nomeado 1, 2, 3…
- Durante a gravação a onda mostra tudo (os marcadores não somem mais) e aparece o nível, com aviso de sem sinal e de estouro.
- Lista de marcadores (salvar e carregar) agora é um menu; a barra de botões ocupa duas linhas.

## 1.1.2 (04/12/2026) — Gravador mais seguro e mais claro
- **Atalhos globais de marcador**: 16 combinações configuráveis (padrão Alt+Shift+1..0, Q..Y), funcionam com o jogo ou o OBS em primeiro plano, só enquanto grava; um bipe curto confirma, e marcador repetido no mesmo ponto avisa em vez de duplicar. Janela *Marcadores ▾ → Atalhos de marcador*.
- **Aviso de espaço em disco** durante a gravação (2 GB, 500 MB, 100 MB); com menos de 100 MB a gravação é parada sozinha, sem perder o que já foi gravado.
- **Barra de botões por contexto**: gravando, só aparecem os botões que valem para gravar; parado, os botões ficam agrupados (Arquivo, Editar, Zoom). Textos novos: Reproduzir, Parar gravação, Abrir/Salvar sessão, Restaurar versão salva, Exportar áudio.
- **Indicador de sessão** ("● Sessão não salva", "✓ Sessão salva", "● Gravando"), indicador de pico e volume médio (RMS) durante a gravação.
- **Botões dos marcadores** com nomes curtos legíveis e dica com o nome completo, a cor do DaVinci Resolve e a tecla.
- **Aviso na tela** (3 s) quando um marcador é criado ou recusado.
- **Modo compacto**: janela pequena sempre à frente com gravar/parar, tempo e nível (os marcadores seguem pelos atalhos globais); minimiza a janela principal.
- **Limite de gravação** de 2 horas (era 30 min), com memória medida (`docs/testes.md`).
- Por baixo (sem tela ainda): conversão de timecode, EDL, XML, loudness, reamostragem, silêncios e redução de ruído em `vc_core`, com testes; a tela chega na 1.2.0.

## 1.2.0 (04/12/2026) — edição de voz e entrega para o editor de vídeo
- **Regravar voz**: escolha uma voz na lista, aperte *Regravar voz*, grave de novo e aperte Parar. A nova toca no fone de teste e só troca a antiga se você confirmar. Número, nome e marcadores ficam; as vozes seguintes se ajustam ao novo tamanho. Ctrl+Z volta.
- **Dar nome à voz** (botão ou duplo clique): o nome aparece na lista, nos arquivos exportados e no editor de vídeo. Fica no projeto.
- **Arrastar para reordenar** as vozes na lista (além de Para trás / Para frente); os números se refazem e os marcadores vão junto.
- **Mais ▾ → Normalizar por loudness**: mede o volume pelo padrão BS.1770 (LUFS), leva ao alvo (padrão -16) sem passar de -1 dBTP de pico.
- **Mais ▾ → Reduzir ruído**: tira o chiado do trecho (mesma duração).
- **Mais ▾ → Cortar silêncios**: remove pausas longas (acima de 0,6 s e abaixo de -45 dB), deixando 0,25 s de folga e mantendo o silêncio do início. Um só Ctrl+Z desfaz tudo. Avisa que o áudio deixa de bater com um vídeo já montado.
- **Exportar áudio** com *Taxa de amostragem*: a da sessão ou 48 kHz (reamostragem de qualidade).
- **Gerar pacote para o Resolve…**: cria uma pasta com o áudio (WAV 24 bits, 48 kHz), as vozes em XML, os marcadores coloridos em EDL e um texto de informações com o passo a passo. Taxa de quadros (inclui 23,976, 29,97 e drop frame) e timecode inicial à escolha.
- **Marcador de sincronismo (SYNC)** no cursor: *Marcadores ▾ → Marcar ponto de sincronismo*.

## 1.2.1 (04/12/2026) — atalhos que funcionam, repetir, regravar trecho e mais ferramentas de edição
- **Correção importante:** os atalhos com Ctrl do Gravador (Ctrl+Z, Ctrl+Y, Ctrl+S, Ctrl+E, Ctrl+X, Ctrl+C, Ctrl+V, Ctrl+A) **não funcionavam** desde a 1.1.0: o Windows entrega Ctrl+letra como caractere de controle e o programa esperava a letra. Descoberto ao testar os atalhos novos; agora funcionam e foram conferidos na janela.
- **Repetir** (botão ou tecla L): toca a seleção, ou a gravação toda, sem parar e sem pausa entre as voltas, até você parar (Espaço ou Esc).
- **Regravar trecho** (punch and roll): selecione um trecho (ou ponha o cursor onde começa), aperte o botão, ouça os 2 segundos antes e a gravação começa sozinha; ao parar, o trecho novo toca no fone e só troca o antigo se você confirmar. As emendas são suavizadas (5 ms). Sem seleção, o trecho novo sobrescreve a partir do cursor pelo tempo gravado.
- **Selecionar por tempo** (Mais ▾ ou Ctrl+G): digite início e fim, por exemplo 0:12,5 0:20; com um valor só, o cursor vai para lá. A barra de informações agora mostra início, fim e duração da seleção.
- **Atalhos de edição**: setas movem o cursor (0,1 s; Ctrl 1 s; Alt 0,01 s) e com Shift estendem a seleção; Shift+Home e Shift+End; Page Up e Page Down pulam para o marcador anterior e o seguinte; Ctrl+I divide a voz no cursor; Ctrl+L silencia; Ctrl+T mantém só a seleção; Ctrl+G; Ctrl+1, Ctrl+3 e Ctrl+F (zoom). Lista completa em Mais ▾ → Atalhos de edição.
- **Mais ▾ → Remover cliques**: acha estalos curtos (até 3 ms, como clique de boca) que se destacam do som em volta e os troca por uma curva que liga o antes e o depois. Fala normal e chiado não são mexidos.
- **Mais ▾ → Rampa de volume**: o ganho vai de um valor a outro (em dB) ao longo do trecho, por exemplo 0 e -12 para sumir aos poucos. É uma rampa de dois pontos, não um envelope com pontos editáveis.
- **Mais ▾ → Dividir voz no cursor**: uma voz vira duas (o áudio não muda); o nome fica na primeira.

## 1.3.0 (04/12/2026) — visual novo
O Sucuzinho foi redesenhado do zero, tela por tela. Nada mudou no som: os presets, a biblioteca, as configurações e as gravações continuam como estavam.
- **Visual novo**: fundo escuro, cartões arredondados, cor menta das cores do logo, fontes Manrope e JetBrains Mono embutidas no programa e o **ícone do suquinho** desenhado (janela, barra de tarefas, bandeja e instalador).
- **Barra lateral** no lugar das abas, com seções Voz, Produção e Sistema e o estado do áudio embaixo; numa janela estreita ela vira só ícones.
- **Painel** em cartões: Voz ativa (Voz modificada, Voz original, Mudo), Sinal com os medidores, Ajustes rápidos, usados recentemente e favoritos ou sugestões.
- **Biblioteca** em três colunas: pastas com contagem, lista com ícone, categoria e descrição (ou *Compacta*), e o cartão de detalhes com os efeitos ligados e todas as ações. Quando a lista fica vazia, ela diz o porquê.
- **Editor** em módulos numerados, com a **cadeia do sinal** no alto (Microfone → efeitos → Saída). Módulo desligado se recolhe; clicar na cadeia leva ao módulo.
- **Gravador**: cartão de transporte com o tempo grande e as ferramentas em grupos. **Modo compacto** novo com estado, tempo, medidor e borda vermelha gravando.
- **Configurações** em 5 categorias, **Soundboard** com quadros desenhados e **Atalhos** com as teclas desenhadas e o estado atual da voz.
- **Caixas de diálogo** no visual novo. As caixas de digitar (Nova pasta, Renomear, Ganho…) já abrem com o cursor no campo e o texto selecionado; antes era preciso clicar no campo.
- Rótulos mais curtos, sem explicações entre parênteses; os detalhes foram para as dicas do mouse e para o manual.

## 1.3.1 (04/12/2026) — ajustes de leitura e telas vazias
Só visual, a partir da revisão da 1.3.0. O som, os presets e as gravações não mudaram.
- **Textos mais claros e maiores**: o cinza dos textos de apoio ficou mais claro e as letras de 12 px passaram para 13 px (descrições, categorias, dicas e legendas).
- **Gravador**: a timeline vazia agora diz "Pronto para gravar" com um botão de gravação desenhado e a orientação de como começar. Com áudio carregado, **Exportar áudio** fica em menta, como a ação principal da entrega.
- **Biblioteca**: o cartão de detalhes sem preset escolhido ganhou ícone e uma explicação em vez de ficar quase em branco.
- **Editor**: a coluna do Teste de voz ficou mais estreita e os módulos ganharam espaço.
- **Painel**: as sugestões ocupam uma fileira (duas, se não há usados recentemente) e o cartão tem só a altura do conteúdo.

## 1.4.0 (04/12/2026) — atalhos para alternar presets e para cada efeito
- **Alternar com o preset anterior** (padrão Ctrl+Shift+F6): troca entre o preset de agora e o usado logo antes. Aperte de novo e volta; serve para ir e voltar entre duas vozes com uma tecla. Usa a lista de usados recentemente e ignora presets apagados.
- **Atalhos por efeito** (aba Por efeito na tela Atalhos): um atalho opcional para ligar ou desligar só um dos 11 efeitos, sem trocar de preset. Todos começam vazios; Limpar remove. Bipe agudo ao ligar e grave ao desligar, como nos outros atalhos. O Editor e o Painel acompanham a mudança (o Painel marca "modificado" até você escolher o preset de novo).
- Versão **1.4.0**.

## 1.4.1 (04/12/2026) — estado de cada efeito na aba Por efeito
- Na aba **Por efeito**, cada linha mostra se o efeito está **Ligado agora** (verde) ou **Desligado agora** no preset de agora, atualizado na hora, para saber o que a tecla vai fazer. Sugestão da revisão do ChatGPT sobre a 1.4.0.
- Versão **1.4.1**.

## 1.5.0 (04/12/2026) — monitoramento: estouros reais e latência medida
- **Estouros reais**: o motor conta, na entrada e na saída, sequências de amostras no teto (acima de -0,1 dB). Um pico alto isolado não é estouro. A contagem e o **pico da sessão** aparecem no Painel (com **Limpar**), valem mesmo com outra tela aberta, e na barra lateral o ponto fica vermelho com "Sinal estourando" por 3 s depois de cada estouro.
- **Medir latência pelo cabo** (Configurações, Áudio): 5 cliques de 3 ms no CABLE Input, procurados no CABLE Output por correlação (uma voz tocando no cabo não atrapalha). Mostra mediana, mínimo e máximo, e soma o microfone (informado pelo driver) e os efeitos. Antes só havia a latência informada pelo driver.
- Versão **1.5.0**.

## 1.6.0 (04/12/2026) — Gravador: vozes selecionáveis, marcador por voz, alças e vozes em grade
- **Um marcador por voz, no começo dela.** Apertar outra categoria troca a que já existe (o texto fica). Com seleção, o marcador vai para o início da voz onde a seleção começa; não se cria mais região solta. **Apagar a voz apaga o marcador dela** (apagar só um pedaço do começo não apaga). Marcadores de arquivos de áudio abertos, sem voz, continuam como eram.
- **Clique seleciona a voz**: um clique na onda seleciona a voz inteira; cortar, copiar, silenciar, fade, ganho e efeito valem só para ela. Arrastar continua criando um trecho; Shift e Ctrl mantêm o jeito antigo.
- **Botão direito na onda**, configurável em **Mais ▾ → Botão direito na onda**: apagar a voz na hora (padrão), abrir um menu da voz (apagar, dividir aqui, dar nome), só selecionar ou não fazer nada. Ctrl+Z desfaz.
- **Gravar entra no desfazer.** Antes, cada gravação limpava o histórico. Agora desfazer tira a voz gravada e refazer devolve o áudio. O histórico guarda até 200 passos (o pedido era 20 ou mais).
- **Alças da voz selecionada** (como no DaVinci Resolve e no Premiere): quadradinhos no canto de cima para o **fade in** e o **fade out** e uma linha tracejada com uma alça para o **volume** da voz (de -36 a +24 dB, 3 pixels por dB). O efeito é gravado no áudio ao soltar, entra no desfazer e, se você mexer de novo na mesma alça, o ajuste anterior é refeito em vez de somado.
- **Visão geral da trilha** logo abaixo da onda: a gravação inteira com as vozes, os marcadores, a seleção e a janela que a onda mostra. Arraste o retângulo para rolar, arraste fora dele para selecionar aquele trecho, clique para ir até lá.
- **Vozes em grade**: a aba Vozes do Gravador mostra quadrados com a miniatura e o nome embaixo. Escolha uma **pasta** (por exemplo, o nome do projeto), **+ Pasta** cria outra e **Salvar aqui** guarda a voz ativa, com os ajustes de agora, como um preset novo dentro da pasta. Clique no nome do personagem para trocar de voz. Botão direito: usar, colar imagem, escolher imagem, favoritar, renomear, duplicar, mover de pasta, lixeira.
- **Foto da voz colável**: copie uma imagem (PNG ou JPEG do navegador, do Recortes, um arquivo copiado no Explorador ou Print Screen), escolha a voz e aperte **Ctrl+V**. A imagem é recortada em quadrado, reduzida a 256 pixels e guardada na biblioteca.
- Autoteste novo: `Sucuzinho.exe --autoteste-colar <pasta>`.
- Versão **1.6.0**.

## 1.6.1 (08/12/2026) — reconecta o áudio parado
- O Sucuzinho passa a **reabrir o áudio sozinho** quando o dispositivo continua "aberto", mas deixou de processar sons. Isso acontece, por exemplo, depois que o serviço de áudio do Windows é reiniciado: antes o Painel ficava "Ligado" com o cabo mudo até fechar e abrir o app. Agora, depois de uns 3 segundos sem som processado, o Painel avisa "Áudio parado. Reconectando..." e volta.
- Manual e guia do Discord: se o Discord diz "não está detectando nenhuma entrada" com o cabo certo, ponha a **Supressão de ruído em Nenhum** e desligue o **Cancelamento de eco** (o Krisp e o eco do Discord cortam voz alterada).
- Versão **1.6.1**.

## 1.7.0 (08/12/2026) — microfone padrão do Windows
- **Usar o Sucuzinho como microfone padrão do Windows** (Configurações > Áudio e no Guia de configuração): enquanto o áudio estiver passando para o cabo, o **CABLE Output** vira o microfone padrão do Windows. Audacity, editores e qualquer programa que use o microfone "Padrão" recebem a voz alterada sem escolher dispositivo. O microfone original volta quando você desliga a opção, quando o áudio para ou quando fecha o app. No primeiro uso a opção vem marcada; quem já usa o app liga em Configurações.
- **Se o app cair ou for fechado à força**, o padrão original fica guardado e é devolvido na próxima abertura. Se você trocar o padrão por conta própria, o Sucuzinho não briga: esquece o que guardou.
- Não liga quando o microfone do Sucuzinho é o próprio cabo (faria um laço).
- Guia de configuração: o item 4 explica a opção e lembra de pôr a Supressão de ruído do Discord em Nenhum.
- Autotestes novos: `Sucuzinho.exe --instancia-teste --autoteste-padrao <pasta>` (troca e devolve de verdade) e `--ler-padrao <pasta>` (só lê).
- Versão **1.7.0**.

## 1.7.1 (08/12/2026) — confiabilidade do microfone padrão
- **Se você trocar o microfone padrão do Windows por conta própria** enquanto o Sucuzinho está ligado, ele **respeita** e não briga mais. Antes, na 1.7.0, ele esquecia o original mas, um segundo depois, voltava a pôr o cabo como padrão e guardava a SUA escolha como "original". Agora ele para de mexer até o áudio parar ou você religar a opção, e Configurações > Áudio avisa o motivo.
- Conferido na prática: fechar pelo "Sair" devolve o microfone original, e programas que usam o microfone "Padrão" recebem o cabo com a opção ligada (veja docs/testes.md).
- Desenvolvimento: `--sair-em <segundos>`, `--definir-padrao <nome>`, `--capturar-telas <pasta>`. Novos docs: docs/efeitos.md e docs/presets-fabrica.md.
- Versão **1.7.1**.

## 1.7.2 (08/12/2026) — diagnóstico de áudio
- **Aviso de microfone sem sinal:** se a entrada ficar em silêncio total (zero digital) por 10 s com o áudio ligado, o Painel troca "Ligado" por um aviso laranja (headset mudo, permissão do Windows, microfone errado). Ruído de sala não conta como silêncio. Some sozinho quando o sinal volta.
- **Relatório de diagnóstico** em Configurações > Sobre e ajuda: copia versão, Windows, dispositivos, taxa, buffer, latência, falhas de buffer, estouros, contadores da sessão (reaberturas, áudio parado, dispositivo sumido, avisos de silêncio), estado do microfone padrão do Windows e os últimos 40 eventos. Sem áudio e sem gravações.
- Desenvolvimento: `--relatorio-em <segundos> <arquivo>`.
- Versão **1.7.2**.

## 1.7.3 (08/12/2026) — instalar por cima
- **O instalador agora limpa a cópia antiga solta** em `...ProgramsVoiceChanger` (de quando o app tinha outro nome e o Windows não tinha registro da instalação) e o grupo antigo do Menu Iniciar. Antes, a 1.7.2 instalava numa pasta nova ao lado e o atalho da Área de Trabalho continuava abrindo a versão velha.
- **O atalho da Área de Trabalho que já existia passa a abrir a versão nova**, sem marcar a opção de novo.
- Presets, favoritos, backups, gravações a recuperar e configurações (`%APPDATA%Sucuzinho`) não são tocados.
- Versão **1.7.3**.

## 1.8.0 (08/12/2026) — gravador mais seguro
- **Queda do áudio durante a gravação:** se o motor de áudio ficar parado por 1,5 s (microfone ou cabo desconectados, serviço de áudio reiniciado), a gravação **para sozinha**, avisa e mantém o que foi gravado. Antes ela continuava "gravando" em silêncio, ficando mais curta que o tempo real, com os marcadores fora do lugar.
- **Estouro por voz:** ao parar a gravação o aviso diz se a voz estourou e quantas vezes; a lista de Takes mostra "estourou Nx" ou o pico em dB de cada voz (recalculado depois de cada edição). Mesma regra do Painel.
- Já existiam e foram conferidos no código: arquivo de recuperação durante a gravação, aviso e parada por pouco espaço em disco, salvamento da sessão por arquivo temporário e troca atômica, e confirmação ao sobrescrever na exportação e no salvar sessão.
- Desenvolvimento: `--autoteste-queda <arquivo>`, `--demo-gravador` (com `--capturar-telas`).
- Versão **1.8.0**.
