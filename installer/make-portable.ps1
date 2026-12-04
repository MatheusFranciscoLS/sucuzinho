# Gera installer\Output\Sucuzinho-Portatil-<versao>.zip (exe + licenca + manual) a partir da build Release atual.
# Uso: powershell -File installer\make-portable.ps1   (rode depois de build-installer.ps1 ou de compilar o app)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$version = (Select-String -Path (Join-Path $repo 'CMakeLists.txt') -Pattern 'project\(Sucuzinho VERSION ([0-9.]+)').Matches[0].Groups[1].Value
$exe = Join-Path $repo 'build\app\VoiceChangerApp_artefacts\Release\Sucuzinho.exe'
if (-not (Test-Path $exe)) { throw 'Sucuzinho.exe nao encontrado: compile antes.' }
$name = "Sucuzinho-Portatil-$version"
$tmp = Join-Path ([IO.Path]::GetTempPath()) $name
if (Test-Path $tmp) { Remove-Item $tmp -Recurse -Force }
New-Item -ItemType Directory -Path "$tmp\Manual" | Out-Null
Copy-Item $exe $tmp
Copy-Item (Join-Path $repo 'LICENSE') $tmp
Copy-Item (Join-Path $repo 'installer\THIRD-PARTY-NOTICES.txt') $tmp
foreach ($f in 'manual.md', 'guia-discord.md', 'guia-obs.md') { Copy-Item (Join-Path $repo "docs\$f") "$tmp\Manual" }
$out = Join-Path $repo "installer\Output\$name.zip"
if (Test-Path $out) { Remove-Item $out -Force }
Compress-Archive -Path $tmp -DestinationPath $out
Remove-Item $tmp -Recurse -Force
Get-Item $out | Select-Object Name, Length
