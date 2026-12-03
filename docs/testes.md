# Testes e medições reais

Só entra aqui o que foi executado de verdade, com data.

## 02/12/2026 — Etapa 1 (esqueleto)
- Build Debug, MSVC (VS Build Tools 2026, gerador "Visual Studio 18 2026", x64), Windows 11 Pro build 26300.
- `ctest --test-dir build -C Debug`: **6/6 testes passaram** (LevelMeter: pico, RMS, dB, acumulação, 2 canais).
- `VoiceChanger.exe` (Debug) abriu janela com título "VoiceChanger" e ficou rodando 4 s sem erro; fechado pelo teste.

## 02/12/2026 — Etapa 2 (motor: microfone -> CABLE Input)
Build Debug. Microfone "Microphone (HyperX Cloud III)", saída "CABLE Input (VB-Audio Virtual Cable)".
- `ctest`: **13/13 testes passaram** (LevelMeter, LoadMeter, escolha de dispositivo).
- **Escolha automática:** na primeira abertura o app escolheu o microfone do HyperX e o CABLE Input sozinho.
- **Modo Normal (WASAPI compartilhado):** 48000 Hz, buffer padrão 960 amostras (20 ms), canais 1 -> 2.
  Latência informada pelo driver: entrada 20,0 ms + saída 20,0 ms = 40,0 ms. Processamento (passthrough):
  pior bloco 0,032 a 0,039 ms, carga média 0,1% (pior 0,2%). Falhas de buffer contadas pelo driver: 1 (na abertura).
- **Áudio chega do outro lado do cabo** (`vc_probe level "CABLE Output"`): app fechado = -100 dBFS (silêncio);
  app ligado = pico -61,2 dBFS (ruído ambiente do microfone). Com o dono falando, medidores de entrada e saída
  iguais (-20,3 dB).
- **Latência real do cabo** (`vc_probe loop 20`, app fechado, 48 kHz, buffer 480 nas duas pontas):
  20/20 cliques detectados; mínimo 123,3 ms, mediana 133,7 ms, máximo 133,7 ms. O driver informa só 20 ms
  (10 + 10) dessa conta.
- **Modo Baixa latência:** não abre com este par. JUCE responde "input and output devices don't share a common
  sample rate". O app mostra a explicação em português e não fica tentando de novo sem motivo.
- **Reconexão (USB do headset desconectado de verdade):** 21:38:14 "Aguardando dispositivo"; USB voltou às
  21:38:40 (DEVPKEY_Device_LastArrivalDate); 21:38:41 "LIGADO" de novo, mesmo par. Nenhum outro dispositivo
  foi aberto no intervalo (engine.log). Tirar só o fio do fone do adaptador USB não remove o microfone do Windows,
  então não há reconexão a fazer nesse caso.
- **Não testado ainda:** trocar taxa e buffer clicando nos seletores (o caminho de código é o mesmo da escolha
  salva, mas não houve clique real).
