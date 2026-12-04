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

## 1.1.1 (em preparo) — melhorias do Gravador
- Gravar várias vozes em sequência: cada Gravar/Parar vira a voz 1, 2, 3… na lista Takes e na onda.
- Trazer uma voz para trás ou para frente: os números se refazem sozinhos e os marcadores vão junto.
- O marcador cai sempre no início da voz gravada.
- Aba Vozes ao lado de Marcadores: escolhe a voz (preset) sem sair do Gravador.
- Exportar um arquivo por voz, nomeado 1, 2, 3…
- Durante a gravação a onda mostra tudo (os marcadores não somem mais) e aparece o nível, com aviso de sem sinal e de estouro.
- Lista de marcadores (salvar e carregar) agora é um menu; a barra de botões ocupa duas linhas.
