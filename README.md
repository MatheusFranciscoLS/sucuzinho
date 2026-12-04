<p align="center"><img src="assets/logo.png" alt="Sucuzinho" width="320"></p>

# Sucuzinho

Alterador de voz em tempo real e gravador de áudio para Windows. Feito para jogar e conversar no Discord, OBS e jogos mudando a voz, e para gravar e editar com marcadores coloridos (exporta WAV, MP3, FLAC e OGG): mulher, voz grossa, demônio, monstro, robô, criança e mais de 90 presets. Tudo roda no seu computador, **offline e grátis**; o áudio nunca sai do PC.

## Baixar
Pegue o instalador mais novo em **[Releases](../../releases/latest)** (`Sucuzinho-Setup-<versão>.exe`) ou o `.zip` portátil (sem instalar).

> O instalador **não tem assinatura digital** (certificado pago). O Windows pode mostrar "editor desconhecido": clique em "Mais informações" > "Executar assim mesmo". Se o Discord/antivírus bloquear o arquivo enviado, baixe direto daqui.

## Como usar
1. Instale o **[VB-Cable](https://vb-audio.com/Cable/)** (cabo de áudio virtual, grátis) e reinicie o PC.
2. Abra o Sucuzinho: o **Guia de configuração** confere microfone, cabo e fone.
3. No Discord/OBS/jogo, escolha como microfone **CABLE Output (VB-Audio Virtual Cable)**.
4. Escolha uma voz na aba Painel ou Biblioteca (botão ▶ Ouvir toca a voz antes de aplicar).

Manual completo: [`docs/manual.md`](docs/manual.md). Histórico de versões: [`docs/versoes.md`](docs/versoes.md).

## Compilar
Windows, Visual Studio Build Tools (C++), CMake. `cmake -S . -B build && cmake --build build --config Release`. Testes: `build/tests/Release/vc_tests.exe`. Instalador: `installer/build-installer.ps1` (Inno Setup 6).

## Licença
AGPLv3 (veja `LICENSE`), porque usa o [JUCE](https://juce.com) sob essa licença. Bibliotecas de terceiros: `installer/THIRD-PARTY-NOTICES.txt`.
