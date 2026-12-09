# Efeitos do Sucuzinho (para consulta de design)

Lista tirada do código (`vc_dsp/src/*.cpp`), na ordem padrão da cadeia de processamento. A ordem pode ser trocada pelo usuário no Editor. Cada efeito liga e desliga sozinho e tem botão "restaurar padrão". Os campos mostram **nome na tela · unidade · mínimo a máximo · valor padrão**.

## Os 11 efeitos da cadeia

### 1. Redutor de ruído (noise gate)
Corta o som quando a voz fica abaixo do limiar.
- Limiar · dB · -80 a 0 · -50
- Ataque · ms · 0,1 a 50 · 1
- Liberação · ms · 5 a 500 · 100
- Redução · dB · -80 a 0 · -80

### 2. Tom e formant
Muda o tom (grave/agudo) e o timbre da voz, de forma independente.
- Tom · semitons · -12 a 12 · 0
- Formant (timbre) · semitons · -12 a 12 · 0
- Manter timbre ao mudar o tom · liga/desliga · padrão ligado

### 3. Distorção
- Ganho de entrada · dB · 0 a 40 · 12
- Tom · Hz · 500 a 12000 · 6000
- Nível de saída · dB · -24 a 6 · -6
- Tipo · 0 suave, 1 dura, 2 dobra · padrão 0

### 4. Modulação
- Tipo · 0 anel (voz de robô), 1 tremolo · padrão 0
- Frequência · Hz · 0,1 a 5000 · 30
- Profundidade · 0 a 1 · 1

### 5. Equalizador
Três bandas mais dois filtros de corte.
- Graves · dB · -18 a 18 · 0
- Médios · dB · -18 a 18 · 0
- Agudos · dB · -18 a 18 · 0
- Corte de graves · Hz · 20 a 500 · 20
- Corte de agudos · Hz · 2000 a 20000 · 20000

### 6. Compressor
- Limiar · dB · -60 a 0 · -18
- Razão · :1 · 1 a 20 · 4
- Ataque · ms · 0,1 a 100 · 10
- Liberação · ms · 10 a 1000 · 120
- Ganho final · dB · 0 a 24 · 0

### 7. Coro (chorus)
- Velocidade · Hz · 0,1 a 5 · 0,8
- Profundidade · ms · 0 a 8 · 3
- Mistura · 0 a 1 · 0,5

### 8. Flanger
- Velocidade · Hz · 0,05 a 5 · 0,25
- Profundidade · 0 a 1 · 0,7
- Realimentação · -0,9 a 0,9 · 0,4
- Mistura · 0 a 1 · 0,5

### 9. Eco
- Tempo · ms · 1 a 1500 · 350
- Repetições · 0 a 0,95 · 0,35
- Mistura · 0 a 1 · 0,35
- Tom dos ecos · Hz · 1000 a 20000 · 6000

### 10. Reverberação
- Tamanho · 0 a 1 · 0,5
- Abafamento · 0 a 1 · 0,5
- Mistura · 0 a 1 · 0,3

### 11. Volume
- Volume · dB · -60 a 12 · 0

## Controles fora da cadeia (no Painel)
- **Proteção contra estouro** (limitador): liga/desliga.
- **Redução de ruído** (RNNoise): liga/desliga e quantidade de 0 a 100 %.
- **Ouvir minha voz no fone** (monitoração): liga/desliga e volume do retorno de 0 a 100 %.
- **Tom da saída em semitons**, com atalhos "Mulher 1,85", "Grossa -4,5" e "Zerar".
- Estados da voz: **Voz modificada**, **Voz original**, **Mudo**.

## Presets de fábrica (nomes de referência, do CLAUDE.md)
- **Vozes:** masculina grave, masculina profunda, masculina aguda, feminina, infantil estilizada, robótica, alienígena, monstro, gigante, personagem de desenho, sintética, narrador, distorcida.
- **Efeitos:** rádio comunicador, megafone, telefone, eco, reverberação, distorção, subaquática, espacial, metálica, criatura, transmissão antiga, terror.
- A biblioteca atual também tem outras pastas e presets de fábrica e do usuário; a lista completa fica em Biblioteca.

## Ícones internos disponíveis
mic, male, female, child, robot, alien, monster, giant, cartoon, synth, narrator, distortion, radio, megaphone, phone, echo, reverb, wave, water, space, metal, creature, tape, ghost, star, heart, fire, bolt, music, skull, computer, game, clone, wizard, stadium, whisper (36 ícones; o usuário também pode importar imagem).
