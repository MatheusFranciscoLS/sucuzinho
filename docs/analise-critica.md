# Análise crítica do VoiceChanger (03/12/2026)

Base: telas reais da versão atual (Painel, Biblioteca, Editor, Soundboard, Atalhos, Configurações, abertas e fotografadas) + leitura do código.
**O que NÃO foi feito:** ouvir os presets, usar o retorno de voz, testar no Discord/OBS de verdade, testar com outra pessoa.

## Olhar 1: engenheiro de UI/UX

**O que está bom**
- Tema escuro consistente, abas claras, cartões bem separados; Painel mostra o essencial (preset, mudo, efeitos, medidores, latência).
- Textos em português simples e com explicação ("segurar para alterar a voz"); atalhos com "Padrão"; proteções (limitador, recusa do CABLE como fone).

**Problemas (do mais incômodo ao menor)**
1. **Fechar a janela encerra o app.** Para quem joga/usa Discord isso derruba a voz sem querer. Não há ícone na bandeja nem "iniciar minimizado".
2. **Primeira abertura sem guia.** Não existe passo a passo "1) instale o VB-Cable 2) escolha o microfone 3) no Discord escolha CABLE Output 4) teste". O amigo que "não consegue instalar" é exatamente esse usuário.
3. **Aviso falso de "modificado".** Ao abrir depois de uma atualização de presets, o Painel e o Editor dizem "(modificado no Editor, ainda não salvo)" sem o usuário ter mexido (visto na tela com o Demônio). Assusta e parece bug.
4. **Biblioteca não deixa ouvir antes de aplicar.** Para achar uma voz o usuário aplica, fala, volta. 91 presets em lista alfabética, com descrições longas e o caminho "Fábrica/Vozes" repetido em cada linha.
5. **Ícones repetidos e sem sentido:** Atari, Computador de bordo e outros usam o mesmo teclado/piano; Clone e Coro usam a mesma nota musical.
6. **Painel desperdiça espaço:** o cartão "Usados recentemente" vazio ocupa 100 px para uma frase; "Sugestões" mostra uma fileira de 6. O slider de pitch não tem os dois valores que você realmente usa (1,85 e -4,5) como botões.
7. **Configurações técnicas demais:** "WASAPI compartilhado", "Buffer 960 amostras". Falta um botão "Recomendado" e um "Menos atraso".
8. **Retorno da voz:** usa a "Saída padrão do Windows" por padrão; se o padrão for caixa de som, dá microfonia. Deveria sugerir/auto-escolher o fone (ex.: o mesmo aparelho do microfone, "HyperX Cloud III") e avisar.
9. **Leitura difícil:** textos de 13 px em cinza sobre escuro, sem opção de aumentar; sem tema claro.
10. **Medidor de falhas** mostra "falhas de buffer: 1" logo ao abrir, sem explicar se é ruim.

## Olhar 2: editor de áudio/vídeo (quem mexe nos efeitos)

**Falta / pode melhorar**
1. **Comparar antes/depois em tempo real** (A/B): hoje só se grava um teste de 5 s e ouve depois.
2. **Gravação de teste não pode ser salva** em WAV nem processar um arquivo pronto (o Clownfish tem "Process Audio File"). É o que um editor usa para pôr voz em vídeo.
3. **Ordem dos efeitos é só por setas ▲▼**, sem desenho do caminho do sinal; difícil ver o que está ativo.
4. **Sem desfazer/refazer** no Editor (só "Desfazer mudanças" até o último salvo).
5. **Sem analisador de espectro/forma de onda** e sem medidor de loudness (LUFS); o nivelamento dos presets é por RMS de vogais, uma aproximação.
6. **EQ de só 3 bandas**; falta de-esser e EQ paramétrico (já listado em `docs/melhorias.md`).
7. **Sem valores com unidades editáveis por teclado em todos os campos?** Existem campos numéricos (bom); falta arrastar com fino ajuste (Shift) e setas.
8. Presets sem **tags** nem "baseado em" visível; "Salvar como novo" não pergunta pasta/categoria.

## Olhar 3: usuário diário (Discord/jogo/live)
- Atalhos só para ligar/desligar, segurar, mudo, próximo/anterior, ruído. **Falta atalho por preset favorito** (ex.: Ctrl+Alt+1..9).
- Latência mostrada: 20 + 20 + 51,5 = **91,5 ms** (+ cabo ~120 ms medidos antes). Os 40 ms vêm dos buffers; o modo de baixa latência do Windows pode baixar isso, mas o app não sugere nem mede.
- Não há **"estou funcionando?"** (autoteste: fala, vê a barra do cabo mexer, confirma).
- Atualização manual: sem verificação de versão nova (o GitHub Releases resolve).

## Qualidade do som (honesto)
- Alienígena, Mutação e Atari são aproximações do Clownfish; Eco forte (5 dB) e Rádio velho (3 dB) ainda diferem na medição.
- Nenhum preset foi julgado por ouvido meu; as escolhas seguem suas notas e medições.

## Plano proposto (ordem de valor para o dia a dia)
**Rodada A (sem risco, muito valor):** bandeja + fechar minimiza + iniciar minimizado; corrigir o falso "modificado"; botões de atalho do pitch (1,85 / -4,5 / 0); Painel mais compacto (recentes em uma linha); ícones únicos.
**Rodada B:** assistente de primeira abertura + autoteste; ouvir preset na Biblioteca sem aplicar (prévia no fone); atalhos por favorito; fone do retorno escolhido automaticamente com aviso.
**Rodada C:** salvar teste em WAV e processar arquivo; A/B ao vivo; desfazer no Editor; atualização via GitHub Releases (com SignPath se o repositório for público).
**Rodada D:** EQ paramétrico + de-esser; medidor LUFS; modo "Menos atraso" nas Configurações.
