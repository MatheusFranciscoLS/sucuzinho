param([string]$out = (Join-Path $PSScriptRoot 'fala'))
Add-Type -AssemblyName System.Speech
New-Item -ItemType Directory -Force $out | Out-Null
$frases = @(
 'O gato subiu no telhado e fugiu da chuva forte.',
 'Amanhã cedo vamos encontrar os amigos na praia para jogar bola.',
 'Por favor, abra a porta e feche a janela, porque está muito frio.',
 'Quero comprar três pães, um litro de leite e duas dúzias de ovos.',
 'O jogo começa às oito horas, então prepare o microfone e o fone.',
 'A reunião foi adiada para a próxima quinta-feira de manhã.',
 'Cuidado com o dragão que dorme no fundo da caverna escura.')
$s = New-Object System.Speech.Synthesis.SpeechSynthesizer
$s.SelectVoice('Microsoft Maria Desktop')
$fmt = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(48000, [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Mono)
for ($i = 0; $i -lt $frases.Count; $i++) {
  $s.SetOutputToWaveFile((Join-Path $out ("f{0}.wav" -f $i)), $fmt)
  $s.Speak($frases[$i])
  $s.SetOutputToNull()
}
$s.Dispose()
[IO.File]::WriteAllLines((Join-Path $out 'frases.txt'), $frases, (New-Object System.Text.UTF8Encoding($false)))
Get-ChildItem $out | Select-Object Name, Length
