# Guia: usar o VoiceChanger no OBS Studio

**Status de teste (importante):** o caminho técnico (VoiceChanger -> `CABLE Input` -> `CABLE Output`) foi medido nesta máquina. **O OBS não está
instalado aqui, então os passos abaixo NÃO foram executados por mim.** Siga-os e, se um nome de menu for diferente na sua versão, o princípio é:
*crie uma fonte de áudio que capture o `CABLE Output`*.

## Passo a passo

1. Abra o **VoiceChanger** (Painel: "Ligado: seu microfone -> CABLE Input").
2. No **OBS**, na caixa **Fontes**, clique em **+** → **Captura de entrada de áudio** → crie uma fonte (ex.: "Voz com efeito").
3. Em **Dispositivo**, escolha **CABLE Output (VB-Audio Virtual Cable)** → OK.
4. No **Mixer de áudio** do OBS aparece a fonte: fale e confira que a barra mexe.
5. **Importante:** desative o seu microfone "de verdade" no OBS (Configurações → Áudio → "Áudio do microfone" = *Desativado*, ou silencie essa fonte),
   senão o público ouve a voz sem efeito junto com a voz com efeito.
6. Para você se ouvir na gravação/live: em Configurações → Áudio → **Monitoramento**, ou na fonte (engrenagem do Mixer → *Propriedades avançadas de áudio*)
   escolha "Monitorar e saída" / "Somente monitorar". Atenção: monitorar no fone soma a latência; se ouvir eco de si mesmo, use só "Somente monitorar".

## Dicas

- Se a voz sair atrasada em relação ao vídeo, em **Propriedades avançadas de áudio** use **Deslocamento de sincronização** na fonte (ms) para alinhar.
  Meça a diferença numa gravação curta: o atraso total é a soma da latência mostrada no Painel + o cabo virtual (~120 ms medidos).
- **Taxa de amostragem:** use 48 kHz no OBS (Configurações → Áudio) para combinar com o VoiceChanger e o VB-Cable.
