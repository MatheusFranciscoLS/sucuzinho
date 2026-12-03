"""Mede inteligibilidade com reconhecimento de fala (faster-whisper, offline).
uso: asr_score.py <pasta_wavs> <referencia.txt|auto> <modelo> [saida.csv]
 - referencia.txt: texto dito (uma frase por linha); 'auto': a referencia e a transcricao de _original.wav
Nota por arquivo = 100 * (1 - WER)  (WER = erro de palavras, limitado a 1)."""
import sys, os, re, glob, csv, unicodedata, wave, time
import numpy as np
from faster_whisper import WhisperModel

folder, refarg, model_name = sys.argv[1], sys.argv[2], sys.argv[3]
outcsv = sys.argv[4] if len(sys.argv) > 4 else None
only = os.environ.get('ASR_ONLY', '')

def norm(t):
    t = unicodedata.normalize('NFD', t.lower())
    t = ''.join(c for c in t if unicodedata.category(c) != 'Mn')
    return re.sub(r'[^a-z0-9 ]+', ' ', t).split()

def load16k(path):
    with wave.open(path) as w:
        x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(np.float32) / 32768
    n = len(x) // 3 * 3
    X = np.fft.rfft(x[:n])
    Y = X[: (n // 3) // 2 + 1].copy()          # decimacao 48k -> 16k por corte no dominio da frequencia
    return (np.fft.irfft(Y, n // 3) / 3.0).astype(np.float32)

def wer(ref, hyp):
    d = np.zeros((len(ref) + 1, len(hyp) + 1), dtype=np.int32)
    d[:, 0] = np.arange(len(ref) + 1); d[0, :] = np.arange(len(hyp) + 1)
    for i in range(1, len(ref) + 1):
        for j in range(1, len(hyp) + 1):
            d[i, j] = min(d[i - 1, j] + 1, d[i, j - 1] + 1, d[i - 1, j - 1] + (ref[i - 1] != hyp[j - 1]))
    return d[len(ref), len(hyp)] / max(1, len(ref))

model = WhisperModel(model_name, device='cpu', compute_type='int8', cpu_threads=8)

def transcribe(path):
    x = load16k(path)
    snr = float(os.environ.get('ASR_SNR', '0'))
    if snr > 0:  # ruido do lado de quem ouve (jogo, ventilador, compressao do chat), relativo ao nivel da fala do arquivo
        act = x[np.abs(x) > 0.01]
        rms = np.sqrt(np.mean(act ** 2)) if len(act) else 1e-3
        rng = np.random.default_rng(1234)
        x = x + rng.standard_normal(len(x)).astype(np.float32) * (rms / 10 ** (snr / 20))
    seg, _ = model.transcribe(x, language='pt', beam_size=5, vad_filter=False, condition_on_previous_text=False, temperature=0.0)
    return ' '.join(s.text for s in seg)

if refarg == 'auto':
    ref = norm(transcribe(os.path.join(folder, '_original.wav')))
    print('REF (auto):', ' '.join(ref))
else:
    ref = norm(open(refarg, encoding='utf8').read())
rows = []
files = sorted(glob.glob(os.path.join(folder, '*.wav')))
t0 = time.time()
for f in files:
    name = os.path.basename(f)[:-4]
    if only and only not in name and name != '_original':
        continue
    hyp = norm(transcribe(f))
    score = 100 * (1 - min(1.0, wer(ref, hyp)))
    rows.append((name, score, ' '.join(hyp)))
    print(f'{score:5.1f}  {name}', flush=True)
print('tempo', round(time.time() - t0), 's')
if outcsv:
    with open(outcsv, 'w', newline='', encoding='utf8') as fh:
        w = csv.writer(fh); w.writerows([('preset', 'nota', 'transcricao')] + rows)
