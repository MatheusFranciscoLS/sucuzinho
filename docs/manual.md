# Manual do Sucuzinho

(O Sucuzinho se chamava **VoiceChanger** até a versão 0.1.0. Ao instalar a 1.0.0 por cima, seus presets e configurações são trazidos para o nome novo.)

O Sucuzinho muda a sua voz em tempo real. Ele pega o microfone, passa pelos efeitos e envia o resultado para um
**cabo de áudio virtual**. Nos outros programas (Discord, OBS, jogos) você escolhe esse cabo como microfone.

```
Seu microfone  ->  Sucuzinho (efeitos)  ->  CABLE Input  ==(cabo virtual)==>  CABLE Output  ->  Discord / OBS / jogo
```

Tudo roda **no seu computador**. Seu áudio não é enviado para a internet e o programa não precisa de conta.

## 1. Instalar

1. Instale o **VB-Cable** (cabo de áudio virtual, grátis por doação): <https://vb-audio.com/Cable/>.
   Rode o instalador como administrador e **reinicie o computador**. (O Sucuzinho não o instala por você: é um programa de outra empresa.)
2. Rode `Sucuzinho-Setup-<versão>.exe`. Ele instala só para o seu usuário (não pede administrador) e cria o atalho no Menu Iniciar.
3. O Windows pode avisar "editor desconhecido" (o instalador não tem assinatura digital paga). Clique em **Mais informações → Executar assim mesmo**.
   Se o seu Windows usa o *Controle Inteligente de Aplicativos* (Smart App Control) ligado, ele pode bloquear o programa; nesse caso é preciso desligá-lo
   (Segurança do Windows → Controle de aplicativos e do navegador). Isso não dá para contornar de outro jeito sem pagar um certificado.

Para desinstalar: Configurações do Windows → Aplicativos → Sucuzinho. O desinstalador pergunta se você quer apagar também seus presets (o padrão é **guardar**).

## 2. Primeiro uso

0. Na primeira abertura o **Guia de configuração** confere sozinho microfone, cabo virtual e fone (bolinha verde = ok, laranja = falta algo) e faz um teste de 4 segundos. Para abrir de novo: Configurações > Sobre e ajuda > "Guia de configuração".
1. Abra o Sucuzinho. Em **Configurações > Áudio**, confira:
   - **Microfone:** o seu microfone/headset.
   - **Saída:** o cabo virtual, `CABLE Input (VB-Audio Virtual Cable)`.
   - **Taxa de amostragem:** 48000 Hz e buffer padrão funcionam bem.
2. Na aba **Painel**, a linha verde "Ligado: seu microfone -> CABLE Input" mostra que o áudio está passando. O medidor **Entrada** mexe quando você fala.
3. Escolha um preset (aba **Painel** nos favoritos, ou **Biblioteca**).
4. No Discord/OBS/jogo, escolha **CABLE Output** como microfone (veja `guia-discord.md` e `guia-obs.md`).

Se aparecer "VB-Cable não encontrado" em Configurações, o cabo não está instalado (ou falta reiniciar o computador).

## 3. As telas

**Painel** — o dia a dia.
- **Voz ativa** (cartão grande): ícone, nome e descrição do preset, com ◀ ▶ para trocar (anda pelos favoritos; se não houver favoritos, por todos) e ☆ para favoritar.
- **Voz modificada / Voz original / Mudo:** com efeitos, sem efeitos, ou silêncio para os outros apps.
- **Sinal** (ao lado): estado do áudio, microfone → saída e os medidores de entrada e saída; **Detalhes técnicos** mostra latência, carga do processador e o pico da sessão.
  Abaixo dos medidores, **Estouros: entrada N, saída M** conta os estouros reais (uma sequência de amostras no teto, acima de -0,1 dB; um pico alto isolado não conta) desde a última limpeza, mesmo com outra tela aberta. **Limpar** zera a contagem e o pico. Na barra lateral, o ponto de estado fica vermelho e o texto diz "Sinal estourando" por 3 segundos depois de cada estouro. Se a entrada estoura, afaste o microfone ou baixe o ganho dele no Windows; a proteção contra estouro só segura a saída.
- **Ajustes rápidos:** tom da saída (com Mulher 1,85, Grossa −4,5 e Zerar), proteção contra estouro, redução de ruído e monitoração no fone.
- **Redução de ruído (RNNoise):** tira chiado, ventilador, ar-condicionado e barulho de teclado da sua voz com uma rede neural pequena, 100 % no seu PC (desligada por padrão). Adiciona cerca de **30 ms** de atraso e usa ~4 % de um núcleo do processador. A barra ao lado ajusta a intensidade (100 % = tira o máximo; menos = deixa passar um pouco do som original). Atalho padrão: **Ctrl+Shift+F7**. Ela age **antes** dos efeitos. Se você fala muito baixo ou o ruído é de outra voz/música, o resultado pode soar "picotado": reduza a intensidade.
- **Proteção contra estouro:** limitador de pico em -1 dBFS (ligado por padrão). Quando ele atua, o Painel mostra quantos dB está segurando.
- **Usados recentemente** e **Favoritos:** um clique troca de preset.

**Biblioteca** — organiza os presets em três colunas: pastas, lista e detalhes.
- Pastas e subpastas (sem limite) à esquerda; **Pasta ▾** renomeia, move ou apaga a pasta selecionada.
- Busca (ignora acentos), "só favoritos" e filtro por categoria em cima da lista. **Compacta** mostra uma linha por preset. A ☆ de cada linha favorita.
- Selecione um preset: à direita aparecem categoria, pasta, descrição e os efeitos ligados. Use **Aplicar** (ou clique duas vezes, ou Enter), **Ouvir, Favoritar, Editar** (aplica e abre o Editor), **Duplicar, Renomear, Mover…, Ícone…, Apagar**.
  O **Ícone** pode ser um dos 36 internos ou uma imagem PNG/JPEG sua (até 2 MB).
- **Apagar** nunca some de vez: vai para a pasta `.lixeira` dentro da biblioteca.
- **Exportar zip / Importar zip:** passa uma pasta de presets para outra pessoa (ou outro computador). Na importação o programa confere tudo
  e ignora o que for inseguro ou inválido; os presets importados entram numa pasta nova, sem sobrescrever os seus.

**Editor** — mexe nos efeitos do preset atual.
- No alto, a **Cadeia** mostra o caminho da voz: Microfone → efeitos ligados, na ordem → Saída. Clique num efeito da cadeia para ir até ele.
- Cada efeito é um cartão numerado na ordem de processamento. **Desligado, o cartão fica recolhido**: ligue para ver e ajustar os controles.
- Parâmetros de opção (tipo da distorção, tipo da modulação, manter timbre) são caixas de seleção. Cada efeito tem caixa de ligar/desligar, um controle deslizante e um campo numérico (clique no número para digitar), e **Padrão** para voltar ao valor original.
- **▲ ▼** mudam a ordem dos efeitos (a ordem muda o som: por exemplo, distorção antes ou depois do eco).
- Aparece a etiqueta **modificado** ao lado do nome quando você mexeu. **Salvar como novo** cria um preset em "Meus presets"; **Sobrescrever** atualiza o atual
  (os de fábrica não são sobrescritos; guarde uma cópia com "Salvar como novo"); **Desfazer mudanças** volta ao preset salvo.
- **Teste de voz:** *Gravar teste* grava de 3 a 10 s da sua voz já com os efeitos; depois *▶ Original* e *▶ Com efeito* tocam **no seu fone** (escolha o
  dispositivo em Configurações > Teste de voz). O teste nunca vai para o cabo, então ninguém no Discord ouve.

**Soundboard** — efeitos sonoros que tocam no microfone virtual.
- 24 quadros numerados. Clique num quadro vazio (**+ Adicionar**, ou o botão **+ Adicionar som…**, ou arraste arquivos para a janela) para escolher um WAV, MP3, FLAC, OGG (Vorbis ou Opus, inclusive áudios de voz do WhatsApp) ou AIFF de até 30 s. O arquivo é copiado para `%APPDATA%\Sucuzinho\Sounds`.
- Clique num som para tocar: o quadro fica com borda menta e barrinhas enquanto toca. Ele vai para o Discord/OBS junto com a sua voz, **mesmo com o microfone mudo** e com os efeitos de voz desligados. **Parar todos** corta na hora.
- À direita, em **Som selecionado**: volume do som, **atalho de teclado** só para ele (clique e aperte a combinação; **Tirar** remove), **▶ Ouvir no fone** (nunca no cabo), renomear, trocar o arquivo e remover. O atalho aparece também no quadro. "Ouvir também no fone", no alto, faz você escutar o que está mandando.
- O limitador de saída protege contra estouro quando a voz e o som tocam juntos.

**Atalhos** — troca a voz com uma tecla, sem mexer no microfone dos outros apps.
- No alto, **Agora** mostra o estado da voz (alterada, original ou mudo). Deixe o Discord/OBS/jogo **sempre** com o microfone "CABLE Output" e fale normalmente. O Sucuzinho decide se sai sua voz original ou alterada.
- Atalhos padrão (valem mesmo com outro programa na frente): **Ctrl+Shift+F9** liga/desliga a voz alterada; **Ctrl+Shift+F10** altera a voz **só enquanto você segura**;
  **Ctrl+Shift+F8** silencia o microfone; **Ctrl+Shift+F7** liga/desliga a redução de ruído; **Ctrl+Shift+F12 / F11** próximo/anterior preset (entre os favoritos); **Ctrl+Shift+F6** alterna com o preset usado logo antes (aperte de novo para voltar).
- As teclas aparecem desenhadas (Ctrl, Shift, F9). Para trocar um atalho: clique nele (a moldura fica amarela) e aperte a nova combinação (Esc cancela, Delete remove). Letras precisam de Ctrl, Shift ou Alt junto; teclas F1 a F24 podem ir sozinhas.
  Uma combinação não pode ser usada em duas ações.
- **Por efeito** (aba ao lado de Principais): um atalho opcional para ligar ou desligar só um efeito (por exemplo a reverberação ou a distorção) no preset de agora, sem trocar de preset. Todos começam sem tecla. Depois de usar, o Painel mostra o preset como modificado, como se você tivesse mexido no Editor; escolher o preset de novo desfaz.
- **Vozes favoritas por tecla** (à direita): Ctrl+Shift+1 a 9 e o favorito que cada uma aplica.
- **Opções:** Atalhos ligados; Bipe ao trocar (agudo = voz alterada, grave = original, só no fone); Começar com a voz original.

**Configurações** — cinco categorias no menu à esquerda:
- **Áudio:** modo do Windows, microfone, saída (cabo virtual), taxa e buffer, com a latência atual embaixo. **Copiar relatório de diagnóstico** (Configurações > Sobre e ajuda) copia um texto com versão, Windows, dispositivos, estado do áudio, contadores e últimos eventos; não leva áudio nem gravações. Se o microfone mandar silêncio total por 10 s, o Painel avisa em laranja (confira o mudo do headset e a permissão de microfone do Windows). **Medir latência pelo cabo** toca 5 cliques curtos no CABLE Input e procura cada um no CABLE Output; mostra o valor medido (mediana, mínimo e máximo) e a soma estimada com o microfone e os efeitos. Quem estiver ouvindo o CABLE Output (Discord, OBS) escuta os cliques, por isso o programa pergunta antes. Precisa do VB-Cable, de a saída ser o CABLE Input e de os dois estarem na mesma taxa. **Usar o Sucuzinho como microfone padrão do Windows:** enquanto o áudio estiver passando para o cabo, o CABLE Output vira o microfone padrão do Windows, e o seu microfone original volta quando você desliga a opção, para o áudio ou fecha o app. Assim programas que usam o microfone "Padrão" (Audacity, editores) recebem a voz alterada sem configurar nada. Programas em que você escolheu um microfone de propósito (por exemplo o Discord) continuam com a sua escolha. Na primeira abertura a opção já vem marcada; quem já usa o app liga em Configurações > Áudio.
- **Teste de voz:** o fone onde o teste de voz toca.
- **Aplicativo:** Iniciar com o Windows; Fechar vai para a bandeja.
- **Presets e backup:** caminhos das pastas, abrir as pastas, **Fazer backup agora** e **Restaurar presets de fábrica**.
- **Sobre e ajuda:** versão, **Guia de configuração** e o registro do motor (`engine.log`).

## 4. Os efeitos

| Efeito | O que faz |
|---|---|
| Redutor de ruído | Fecha o som quando você fica quieto (corta ruído de fundo). Ajuste o *Limiar*. |
| Tom e formant | *Tom* sobe/desce a altura da voz; *Formant* muda o timbre (voz maior/menor); *Manter timbre* separa os dois. |
| Distorção | Suja o som. Suave arredonda, Dura corta seco, Dobra dobra a onda sobre si mesma. |
| Modulação | Anel dá voz de robô; Tremolo faz o volume oscilar. |
| Equalizador | Graves, médios, agudos e cortes de graves e de agudos (telefone, rádio). |
| Compressor | Deixa a voz mais uniforme. |
| Coro e Flanger | Dobram/ondulam a voz. |
| Eco | Repete a voz. |
| Reverberação | Som de sala (pequena ou igreja). |
| Volume | Ganho final. |

O app vem com **91 presets de fábrica** em 9 categorias (Vozes, Efeitos, Streaming, Cinema, Jogos, Diversão, Ambientes, Retrô e Clássicos — estes 17 reproduzem, por medição, os efeitos mais usados do Clownfish). Os de fábrica foram ajustados por medição (nivelados para o mesmo volume médio da sua voz), não de ouvido: duplique e afine ao seu gosto.

## 5. Onde ficam seus arquivos

- Presets: `%APPDATA%\Sucuzinho\Presets` (um arquivo `.vcpreset` por preset, texto JSON).
- Backups: `%APPDATA%\Sucuzinho\Backups` (um zip da biblioteca por dia, guarda os 10 últimos).
- Estado atual dos efeitos: `current.json` (volta ao abrir o programa). Configurações e registro: `Sucuzinho.settings`, `engine.log`.
- Seus presets e favoritos ficam quando você atualiza ou desinstala o programa (a desinstalação pergunta antes de apagar).

## 6. Se algo der errado

| Sintoma | O que fazer |
|---|---|
| Painel mostra "Parado" ou mensagem em laranja | Confira microfone e saída em Configurações. Se o microfone foi desligado/plugado, o app reconecta sozinho em poucos segundos. |
| Os outros não me ouvem | No Discord/OBS o microfone tem que ser **CABLE Output**. No Painel, o medidor **Saída** precisa mexer quando você fala. Veja se "Microfone mudo" está desmarcado. |
| O Sucuzinho mostra voz, mas o Discord diz "não está detectando nenhuma entrada" (ou funciona um instante e para) | No Discord, em Voz e vídeo, ponha a **Supressão de ruído** em **Nenhum** e desligue o **Cancelamento de eco**. O Krisp e o cancelamento de eco do Discord tratam uma voz alterada ou um tom como ruído ou eco e cortam o som. Sinal de que é isso: o medidor **Saída** do Painel mexe e o Discord não. |
| Ouço eco de mim mesmo | O Discord/OBS está devolvendo o áudio, ou o "Ouvir este dispositivo" do Windows está ligado no microfone/cabo. Desligue. |
| Voz atrasada | A latência soma: driver (~40 ms) + efeito de Tom (~50 ms) + cabo virtual (~120 ms medidos). Sem o efeito de Tom ela cai bastante. Veja a linha "Latência" no Painel. |
| Voz picotando | Aumente o buffer em Configurações > Áudio (ex.: 960 ou 1440 amostras). Veja "falhas de buffer" no Painel. |
| Fone do teste não toca | Em Configurações escolha o fone em "Fone do teste". O app recusa de propósito o CABLE Input para o teste não vazar. |
| Preset estragado | Biblioteca → apague; ou Configurações > Presets e backup > Restaurar presets de fábrica. Cópias antigas ficam em `.backups` (por preset) e em Backups (zip). |

## 7. Limites conhecidos

- A qualidade do pitch tem um custo de **~50 ms** de atraso. Presets sem *Tom e formant* respondem mais rápido.
- Os atalhos leem o teclado do Windows e não funcionam sobre janelas de programas abertos "como administrador" (o Windows isola as teclas deles).
- Não funciona como "microfone do sistema" sem o VB-Cable. Sem o cabo, nenhum outro app recebe a voz.
- Alguns jogos com anti-cheat podem não gostar de drivers de áudio de terceiros (o VB-Cable). O Sucuzinho em si é um programa comum, sem driver próprio.

## Gravador
A aba **Gravador** grava a sua voz e edita.
- **Gravar**: escolha "Microfone modificado" (a voz como sai para o Discord/OBS, com o preset ativo) ou "Microfone original" e aperte Gravar. Parar mostra a gravação inteira. O limite é 2 horas.
- **Selecionar**: arraste sobre a onda; duplo clique seleciona tudo. Zoom com Ctrl + roda do mouse. Espaço toca (no fone do teste).
- **Editar**: Cortar, Copiar, Colar, Apagar, Silenciar, Manter só a seleção, Fade in/out, Ganho, Normalizar, Inverter e *Aplicar preset ativo* (passa o trecho pelo preset). Ctrl+Z desfaz, Ctrl+Y refaz.
- **Marcadores**: clique numa das 16 cores (ou a tecla indicada) para marcar a seleção, ou o início da voz onde está o cursor, ou o início da voz que está sendo gravada. Duplo clique no marcador edita texto, categoria e tempos; botão direito troca a categoria.
- **Exportar** (Ctrl+E): WAV, FLAC, OGG ou MP3; gravação inteira, só a seleção ou um arquivo por marcador; pode incluir a lista de marcadores em .txt.
- **Projeto** (Ctrl+S): guarda o áudio sem perda e os marcadores num arquivo `.sucuzinho`. *Reverter* volta ao último salvamento.
- Se o programa fechar no meio de uma gravação, na próxima abertura ele oferece recuperá-la.
- **Várias vozes em sequência**: cada vez que você aperta Gravar e Parar, nasce uma voz numerada (1, 2, 3…) no fim da mesma gravação. Elas aparecem na aba **Takes** e em faixas numeradas na base da onda. Clique numa voz da lista para selecioná-la; **Para trás** e **Para frente** mudam a ordem, e os números se refazem sozinhos (os marcadores vão junto). **Apagar take** remove a voz e renumera as seguintes. *Novo* começa uma sequência do zero.
- **Aba Vozes**: ao lado de Marcadores, lista as vozes (presets) com busca e favoritos primeiro. Clique para ativar; vale para a próxima gravação.
- **Marcador no início da voz**: ao marcar enquanto grava, ele cai no início da voz que está sendo gravada, mesmo que você aperte no meio da fala. Parado, cai no início da voz onde está o cursor. Com um trecho selecionado, marca o trecho.
- **Exportar um arquivo por voz**: em Exportar, escolha "Um arquivo por voz, numerados"; os arquivos saem como 1, 2, 3… (01, 02… quando passam de 9).
- **Durante a gravação** aparecem o número da voz, o tempo e o nível; há aviso de "sem sinal" e de sinal estourando.

## 8. Licença e código-fonte

O Sucuzinho é software livre sob a **AGPLv3** (arquivo `LICENSE`). O código-fonte completo vem junto no `codigo-fonte.zip` (na pasta do programa).
Os avisos das bibliotecas usadas estão em `THIRD-PARTY-NOTICES.txt`.

## Painel: pitch da saída, retorno da voz e recentes
- **Pitch da saída** (slider no Painel): muda tom e timbre da sua voz depois do preset, em semitons, como o "Custom pitch" do Clownfish. Exemplos medidos no Clownfish: voz de mulher **1,85**; voz grossa **-4,5**. Duplo clique ou "Zerar" volta a 0 (desligado, sem atraso). Faixa -12 a +12.
- **Ouvir minha voz no fone**, o retorno: toca a sua voz já com os efeitos no fone escolhido em Configurações > Teste de voz. Use fone; com caixas de som dá microfonia. O app recusa o CABLE Input como fone. O retorno não liga sozinho ao abrir o app. O atraso é o do microfone + efeitos (o tom soma ~50 ms).
- **Usados recentemente**: os últimos 8 presets que você aplicou, com um clique para voltar.

## Bandeja, atalhos por voz e Ouvir (novidades)
- **Bandeja do sistema**: o ícone do suquinho fica perto do relógio. Clique abre a janela; botão direito: Abrir, Voz alterada ligada, Mudo, Sair. **Fechar a janela (X) só esconde** o app e a voz continua funcionando; para fechar de verdade use "Sair" no menu da bandeja (ou desligue "Fechar vai para a bandeja" em Configurações > Aplicativo). "Iniciar com o Windows" abre já escondido na bandeja. Abrir o Sucuzinho de novo traz a janela que já está aberta.
- **Vozes favoritas por tecla**: Ctrl + Shift + 1 a 9 aplicam o 1º a 9º favorito (ordem da Biblioteca). A aba Atalhos mostra qual voz cada tecla chama agora.
- **Biblioteca > ▶ Ouvir**: toca o preset selecionado com a sua voz (gravada 4 s na primeira vez; Shift+clique grava outra) só no fone, sem trocar a voz atual e sem ir para o Discord.
- **Painel**: botões "Mulher 1,85", "Grossa −4,5" e "Zerar" ao lado do pitch.

## Gravador: novidades da 1.1.2
- **Marcar com o jogo na frente**: *Marcadores ▾ → Atalhos de marcador* mostra as 16 combinações (padrão Alt+Shift+1..9, 0, Q, W, E, R, T, Y). Cada uma pode ser trocada (clique na linha e aperte a combinação nova), limpa ou voltar ao Padrão. Só valem enquanto você grava; um bipe curto confirma. As teclas não são tomadas do outro programa (o Sucuzinho só observa o teclado): se a combinação já faz algo no jogo, os dois acontecem; escolha uma que o jogo não use.
- **Queda do áudio**: se o microfone ou o cabo forem desconectados (ou o áudio do Windows reiniciar) por mais de 1,5 s durante a gravação, ela **para sozinha** e o que já foi gravado fica na aba Takes. Sem isso a gravação ficaria mais curta que o tempo real e os marcadores sairiam do lugar.
- **Estouro por voz**: ao parar, se a voz passou do teto (3 amostras seguidas a -0,1 dB ou mais), o aviso diz quantas vezes. A lista de Takes mostra "estourou Nx" em vermelho ou o pico da voz em dB. Regrave mais longe do microfone ou com menos ganho.
- **Espaço em disco**: durante a gravação o programa confere o disco. Com menos de 2 GB livres aparece um aviso; com menos de 500 MB, um aviso forte; com menos de 100 MB a gravação para sozinha e o que foi gravado fica salvo. 1 minuto de gravação ocupa cerca de 11 MB na memória (mono, 48 kHz).
- **Modo compacto** (botão *Compacto*, no alto do Gravador): uma janela pequena que fica sempre por cima, com o estado (PARADO ou GRAVANDO VOZ N), o tempo grande, o pico e o volume médio, o medidor e os botões Gravar/Parar e Abrir o Sucuzinho. Gravando, a borda e o tempo ficam vermelhos. Os marcadores continuam pelos atalhos globais (Marcadores ▾ → Atalhos de marcador). Feche-a, ou use Abrir o Sucuzinho, para voltar à janela principal.
- **Indicadores**: "● Sessão não salva" lembra de salvar; durante a gravação a barra mostra pico e volume médio, "sem sinal" e estouro.
- O limite de uma gravação agora é de **2 horas**.

## Gravador: novidades da 1.2.0
- **Regravar uma voz**: selecione a voz na lista e aperte **Regravar voz**. Grave e aperte Parar gravação. A nova gravação toca no fone de teste e uma janela pergunta se ela troca a antiga. Dizendo Sim, o número, o nome e os marcadores da voz ficam; as vozes seguintes andam para ajustar ao novo tamanho. Ctrl+Z desfaz. Marcadores feitos durante a regravação caem no início da voz.
- **Dar nome**: selecione a voz e aperte **Dar nome** (ou dê duplo clique). O nome aparece na lista, no nome dos arquivos exportados e nos clipes do editor de vídeo. Deixe vazio para tirar o nome.
- **Arrastar**: arraste uma voz na lista para outra posição.
- **Mais ▾ → Normalizar por loudness**: pede o volume alvo em LUFS (-16 é comum em vídeo e podcast, -14 em redes sociais). O programa mede o trecho (ou a gravação toda) e aplica o ganho. O pico nunca passa de -1 dBTP; se o pico limitar, o resultado fica abaixo do alvo e o aviso diz isso.
- **Mais ▾ → Reduzir ruído**: aplica a redução de ruído ao trecho (ou à gravação toda). Ouça depois, e use Ctrl+Z se não gostar.
- **Mais ▾ → Cortar silêncios**: mostra quantas pausas serão removidas e quanto tempo sai. Depois de cortar, o que vinha depois anda para trás: use antes de entregar ao editor, nunca depois de ele já ter montado o vídeo.
- **Exportar áudio → Taxa de amostragem**: *Taxa da sessão* ou *48 kHz* (padrão de vídeo).
- **Pacote do Resolve…** (veja também o arquivo Informacoes.txt gerado): informe o nome base, a taxa de quadros do projeto de vídeo e o timecode onde a gravação começa (o padrão 01:00:00:00 é o início usual de uma linha do tempo do Resolve), escolha a pasta e o programa cria `<nome>_Entrega` com `_Master.wav`, `_Vozes.xml`, `_Marcadores.edl` e `_Informacoes.txt`. No Resolve: *File > Import > Timeline* para o XML e *Timelines > Import > Timeline Markers from EDL* para o EDL. **Esses arquivos seguem convenções públicas, mas ainda não foram abertos no Resolve: se uma cor, nome ou posição não bater, avise.**
- **SYNC**: *Marcadores ▾ → Marcar ponto de sincronismo no cursor* põe um marcador "SYNC" para alinhar com uma palma ou batida do vídeo.

## Gravador: novidades da 1.2.1
- **Atalhos com Ctrl corrigidos**: Ctrl+Z, Ctrl+Y, Ctrl+S, Ctrl+E, Ctrl+X, Ctrl+C, Ctrl+V e Ctrl+A passam a funcionar (antes não respondiam). A lista completa está em **Mais ▾ → Atalhos de edição**.
- **Repetir** (botão ou tecla L): ao reproduzir, a seleção (ou a gravação toda, se nada estiver selecionado) toca em volta sem pausa até você apertar Parar, Espaço ou Esc. Desligue o botão para voltar ao normal.
- **Regravar trecho**: serve para corrigir uma frase sem regravar a voz inteira. Selecione o trecho errado (ou ponha o cursor onde a nova fala começa) e aperte **Regravar trecho**. O programa toca os 2 segundos antes e começa a gravar sozinho. Aperte **Parar gravação** quando terminar: o trecho novo toca no fone de teste e uma janela pergunta se ele troca o antigo. Com seleção, o trecho novo ocupa o lugar dela (pode ficar maior ou menor, e o que vem depois se ajusta); sem seleção, ele sobrescreve a partir do cursor pelo tempo que você gravou. Ctrl+Z desfaz.
- **Selecionar por tempo** (Mais ▾ ou Ctrl+G): digite o início e o fim separados por espaço, como 0:12,5 0:20. Um valor só leva o cursor até ali.
- **Mover pelo teclado**: setas movem o cursor (0,1 s; com Ctrl 1 s; com Alt 0,01 s); com Shift a seleção cresce. Page Up e Page Down vão ao marcador anterior e ao seguinte. Ctrl+I divide a voz no cursor.
- **Mais ▾ → Remover cliques**: procura estalos curtos que se destacam do resto (clique de boca, estalo de cabo) e os apaga. Só pega estalos bem marcados, para não estragar a fala; diz quantos tirou. Ouça depois; Ctrl+Z desfaz.
- **Mais ▾ → Rampa de volume**: dois valores em dB (começo e fim do trecho). Exemplo: 0 -12 faz o som sumir aos poucos; -12 0 faz aparecer aos poucos.
- **Mais ▾ → Dividir voz no cursor**: separa uma voz em duas, sem mexer no áudio.

## Gravador: novidades da 1.6.0
- **Clique na onda seleciona a voz.** Cortar, copiar, silenciar, fade, ganho e efeito passam a valer só para ela. Arraste para escolher um trecho qualquer.
- **Botão direito na onda apaga a voz que você clicou, na hora.** Ctrl+Z traz de volta (o histórico guarda até 200 passos, e gravar uma voz nova também entra nele). Para mudar, vá em **Mais ▾ → Botão direito na onda**: apagar a voz, abrir um menu da voz, só selecionar ou não fazer nada.
- **Marcador por voz.** Cada voz tem um marcador só, no começo dela. Apertar outra cor troca a que já existe. Se a voz for apagada, o marcador vai junto.
- **Volume e fades da voz.** Com uma voz selecionada aparecem alças: os quadradinhos de cima são o fade in (esquerda) e o fade out (direita); a linha tracejada no meio sobe e desce o volume da voz (aparece o valor em dB). O ajuste é aplicado ao soltar o mouse. Se você mexer na mesma alça de novo logo em seguida, o ajuste anterior é refeito, não somado. Ctrl+Z desfaz.
- **Visão geral da trilha** embaixo da onda: mostra a gravação toda. Arraste o retângulo claro para rolar, arraste em outro ponto para selecionar aquele trecho, ou clique para ir até lá. Os traços coloridos no topo são os marcadores.
- **Vozes em grade, por pasta.** Na aba Vozes, escolha a pasta no seletor (por exemplo, uma pasta por série ou personagem). **+ Pasta** cria uma nova. Para guardar um personagem: escolha a voz base, ajuste, escolha a pasta e aperte **Salvar aqui**. Para narrar outro personagem, clique no nome dele.
- **Foto da voz.** Copie uma imagem (Ctrl+C em outro programa ou arquivo), clique na voz e aperte **Ctrl+V** (ou botão direito → Colar imagem). Também dá para escolher um arquivo no mesmo menu.
