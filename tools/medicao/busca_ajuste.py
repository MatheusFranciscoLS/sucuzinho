"""Busca de ajuste: para cada preset ruim, reduz juntos os parametros de 'molhado' (mix, feedback, profundidade)
por um fator s e mede inteligibilidade (Whisper base) limpo e com ruido. Escolhe o MAIOR s que passa nos limites."""
import os, sys, re, csv, json, subprocess, unicodedata, wave, time
import numpy as np
from faster_whisper import WhisperModel

S = os.environ.get('MEDICAO_DIR', os.getcwd())  # pasta de trabalho
EXE = r'C:\dev\VoiceChanger\build\tests\Release\vc_tests.exe'
IN = os.environ.get('VC_IN_WAV', S + r'\speech\maria.wav')
REF = os.environ.get('REF_TXT', S + r'\speech\frases.txt')
OUT = S + r'\render_search'
LEVELS = [1.0, 0.8, 0.65, 0.5, 0.4, 0.3, 0.2, 0.1]
CLEAN_MIN, NOISY_MIN = 92.0, 45.0

# preset -> lista de (efeito, parametro, valor_base)
SPEC = json.load(open(sys.argv[1], encoding='utf8'))

def norm(t):
    t = unicodedata.normalize('NFD', t.lower())
    t = ''.join(c for c in t if unicodedata.category(c) != 'Mn')
    return re.sub(r'[^a-z0-9 ]+', ' ', t).split()

def load16k(path):
    with wave.open(path) as w:
        x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(np.float32) / 32768
    n = len(x) // 3 * 3
    Y = np.fft.rfft(x[:n])[: (n // 3) // 2 + 1].copy()
    return (np.fft.irfft(Y, n // 3) / 3.0).astype(np.float32)

def wer(ref, hyp):
    d = np.zeros((len(ref) + 1, len(hyp) + 1), dtype=np.int32)
    d[:, 0] = np.arange(len(ref) + 1); d[0, :] = np.arange(len(hyp) + 1)
    for i in range(1, len(ref) + 1):
        for j in range(1, len(hyp) + 1):
            d[i, j] = min(d[i - 1, j] + 1, d[i, j - 1] + 1, d[i - 1, j - 1] + (ref[i - 1] != hyp[j - 1]))
    return d[len(ref), len(hyp)] / max(1, len(ref))

model = WhisperModel('base', device='cpu', compute_type='int8', cpu_threads=8)
ref = norm(open(REF, encoding='utf8').read())

def score(path, snr):
    x = load16k(path)
    if snr > 0:
        act = x[np.abs(x) > 0.01]
        rms = np.sqrt(np.mean(act ** 2)) if len(act) else 1e-3
        x = x + np.random.default_rng(1234).standard_normal(len(x)).astype(np.float32) * (rms / 10 ** (snr / 20))
    seg, _ = model.transcribe(x, language='pt', beam_size=5, vad_filter=False, condition_on_previous_text=False, temperature=0.0)
    hyp = norm(' '.join(s.text for s in seg))
    return 100 * (1 - min(1.0, wer(ref, hyp)))

os.makedirs(OUT, exist_ok=True)
lines = []
for pid, knobs in SPEC.items():
    for s in LEVELS:
        edits = ';'.join(f'{e}.{p}={v * s:.4f}' for e, p, v in knobs)
        lines.append(f'{pid.split(".", 1)[1]}__{int(s * 100)}|{pid}|{edits}')
vf = os.path.join(OUT, 'variants.txt')
open(vf, 'w', encoding='utf8').write('\n'.join(lines) + '\n')
env = dict(os.environ, VC_IN=IN, VC_OUT=OUT, VC_VARIANTS=vf)
subprocess.run([EXE, '[.renderizar]'], env=env, check=True, capture_output=True)

result = {}
for pid, knobs in SPEC.items():
    short = pid.split('.', 1)[1]
    rows = []
    for s in LEVELS:
        f = os.path.join(OUT, f'{short}__{int(s * 100)}.wav')
        rows.append((s, score(f, 0), score(f, 8)))
    ok = [r for r in rows if r[1] >= CLEAN_MIN and r[2] >= NOISY_MIN]
    pick = ok[0][0] if ok else None
    result[pid] = {'rows': rows, 'pick': pick}
    print(pid, 'ESCOLHA s=', pick, '|', ' '.join(f'{int(s * 100)}%:{c:.0f}/{n:.0f}' for s, c, n in rows), flush=True)
json.dump(result, open(os.path.join(S, 'search_result.json'), 'w'))
