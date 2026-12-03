# Melhorias: o que outros programas têm e onde o VoiceChanger está

Pesquisa feita em 03/12/2026. **Aviso de honestidade:** os comparativos de apps de voz que achei são listas de sites de baixa autoridade e se contradizem em detalhes
(por exemplo, qual app tem melhor redução de ruído). Usei só para saber *quais recursos existem*, não para afirmar qual app é melhor. Nada abaixo diz que o VoiceChanger "ganha" de outro programa: ele foi
testado só pelas medições de `docs/testes.md`.

## Quadro de recursos

| Recurso | Onde existe (fonte) | VoiceChanger hoje |
|---|---|---|
| Troca de voz por tecla, mesmo com outro app na frente | Voicemod, MorphVOX (atalhos de tom) ([comparativo](https://tech-insider.org/voicemod-vs-clownfish-vs-morphvox-2026/)) | **Sim**: aba Atalhos (ligar/desligar, segurar, mudo, próximo/anterior preset) |
| Soundboard (sons por clique/atalho) | Voicemod ([comparação](https://creati.ai/ai-tools/voicemod/alternatives/voicemod-vs-morphvox-voice-changer-comparison)) | **Sim**: 24 posições, WAV/MP3/FLAC/OGG, atalho por som, volume por som e geral, arrastar arquivos |
| Controle fino de formant e EQ | MorphVOX (mesma fonte) | **Sim**: tom, formant, EQ de 3 bandas com cortes, compressor, gate... |
| Limitador de pico na saída | cadeias de voz de podcast terminam com limitador ([MasteringBOX](https://www.masteringbox.com/learn/podcast-mastering)) | **Sim**: teto -1 dBFS, 1,5 ms, ligado por padrão |
| Meta de volume (~ -16 LUFS em podcast) | mesma fonte (é uma meta de podcast, não de Discord) | **Parcial**: presets nivelados entre si (±0,25 dB, medido por RMS); **não há medidor LUFS** |
| Ordem típica: gate → EQ → compressor → de-esser → limitador | [Audacity forum](https://forum.audacityteam.org/t/for-podcasters-what-order-do-you-apply-effects-on-you-voice/92510), [MusicRadar](https://musicradar.com/how-to/vocal-chain) | Ordem configurável pelo usuário; **falta de-esser** |
| Redução de ruído por IA | RNNoise (Xiph, licença BSD, quadros de 480 amostras a 48 kHz) ([repositório](https://github.com/xiph/rnnoise)) | **Sim** (03/12/2026): RNNoise 0.2, 48 kHz direto ou reamostrado, intensidade ajustável, atalho Ctrl+Shift+F7 |
| EQ paramétrico e plugins VST | Equalizer APO ([site](https://equalizerapo.sourceforge.io/)), Voicemeeter ([VB-Audio](https://vb-audio.com/Voicemeeter/)) | **Não** (EQ de 3 bandas; VST/CLAP está na lista "depois da v1") |
| Mixer de várias entradas/saídas | Voicemeeter | **Não** (fora do escopo: 1 microfone → 1 cabo) |
| Ouvir a própria voz ao vivo (monitoração) | comum em mixers | **Não** (só o teste gravado e a pré-escuta do soundboard) |
| Modo "sistema" sem trocar microfone (APO) | Equalizer APO | **Não** (decidido: depois da v1, experimental). O app cobre o mesmo uso com o cabo + atalhos |

## O que esta rodada entregou
Limitador de saída; nivelamento dos 68 presets; soundboard; atalhos globais (inclui um por som); caixas de seleção nos parâmetros de opção (tipo de distorção/modulação, manter timbre).

## Próximos passos, em ordem de valor
1. **Redução de ruído (RNNoise):** biblioteca BSD, gratuita e local. Exige compilar a lib e reamostrar para 48 kHz quando o dispositivo for outro.
2. **Escutar a si mesmo** com proteção contra microfonia (precisa de uma saída separada e atraso baixo).
3. **De-esser** (chiado do "s") e **EQ paramétrico** de 4 a 5 bandas.
4. **Medidor LUFS** curto (momentâneo) no Painel, para ajustar a voz com número e não só de ouvido.
5. Ícone na bandeja e iniciar minimizado; pitch sem perda de volume e distorção com sobreamostragem (já na lista de pendências).
