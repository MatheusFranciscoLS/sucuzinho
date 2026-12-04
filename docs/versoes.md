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
