# Testes e medições reais

Só entra aqui o que foi executado de verdade, com data.

## 02/12/2026 — Etapa 1 (esqueleto)
- Build Debug, MSVC (VS Build Tools 2026, gerador "Visual Studio 18 2026", x64), Windows 11 Pro build 26300.
- `ctest --test-dir build -C Debug`: **6/6 testes passaram** (LevelMeter: pico, RMS, dB, acumulação, 2 canais).
- `VoiceChanger.exe` (Debug) abriu janela com título "VoiceChanger" e ficou rodando 4 s sem erro; fechado pelo teste.
