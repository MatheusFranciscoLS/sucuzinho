# Medição de inteligibilidade dos presets (reconhecimento de fala)

Mede quanto um reconhecedor de fala offline (**faster-whisper, modelo `base`**) ainda entende a fala depois de cada preset.
Nota = 100 x (1 - taxa de erro de palavras). **Não substitui ouvir**: o reconhecedor erra diferente de uma pessoa. Serve
como número repetível para comparar presets e versões.

1. `python -m venv .venv` e `.venv\Scripts\pip install faster-whisper numpy` (gratuito; o modelo é baixado uma vez).
2. `powershell -File gerar_fala.ps1 -out fala` (a voz "Maria" pt-BR do próprio Windows diz 7 frases; sem internet).
3. `.venv\Scripts\python montar_fala.py fala` (junta as frases em `fala\maria.wav`, 48 kHz, nível de microfone).
4. Definir `VC_IN=fala\maria.wav` e `VC_OUT=render` e rodar `vc_tests "[.renderizar]"` (processa a fala com os 68 presets
   pelo mesmo caminho do app, com o limitador de saída). `VC_VARIANTS=arquivo` renderiza variantes (busca de parâmetros).
5. `.venv\Scripts\python asr_score.py render fala\frases.txt base resultado.csv`.
   `ASR_SNR=8` acrescenta ruído branco do lado de quem ouve; com ruído a nota fica instável perto de 0 porque o Whisper
   pode "alucinar" (repetir palavras), então use só para comparar.
