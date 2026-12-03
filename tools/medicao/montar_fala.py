import wave, glob, os, numpy as np
import sys
d = sys.argv[1]  # pasta onde gerar_fala.ps1 gravou f0.wav..f6.wav
parts = []
gap = np.zeros(int(48000 * 0.7), dtype=np.float32)
for i in range(7):
    with wave.open(os.path.join(d, f'f{i}.wav')) as w:
        assert w.getframerate() == 48000 and w.getnchannels() == 1 and w.getsampwidth() == 2
        x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(np.float32) / 32768
    parts += [x, gap]
x = np.concatenate([np.zeros(24000, np.float32)] + parts)
rms = np.sqrt(np.mean(x[np.abs(x) > 0.002] ** 2))
x *= 0.08 / rms  # nivel de fala de microfone
print('duracao', len(x) / 48000, 'pico', np.abs(x).max())
y = (np.clip(x, -1, 1) * 32767).astype(np.int16)
with wave.open(os.path.join(d, 'maria.wav'), 'wb') as w:
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(48000); w.writeframes(y.tobytes())
