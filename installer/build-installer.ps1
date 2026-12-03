# Gera installer\Output\VoiceChanger-Setup-<versao>.exe a partir do código atual (usa o último commit para o código-fonte).
# Uso: powershell -File installer\build-installer.ps1
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo
$iscc = "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $iscc)) { $iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe" }
if (-not (Test-Path $iscc)) { throw 'Inno Setup 6 nao encontrado.' }

$version = (Select-String -Path CMakeLists.txt -Pattern 'project\(VoiceChanger VERSION ([0-9.]+)').Matches[0].Groups[1].Value
"Versao: $version"

# o cmake escreve avisos no stderr; no PowerShell 5.1 isso viraria erro com 'Stop'
$ErrorActionPreference = 'Continue'
& cmake -S . -B build 2>&1 | Out-Null
if ($LASTEXITCODE -ne 0) { throw 'cmake falhou.' }
& cmake --build build --config Release --target VoiceChangerApp -j 8
if ($LASTEXITCODE -ne 0) { throw 'Build falhou.' }
$ErrorActionPreference = 'Stop'
$exeDir = Join-Path $repo 'build\app\VoiceChangerApp_artefacts\Release'

# Código-fonte do último commit (a AGPL exige oferecer o código junto com o programa).
if ((git status --porcelain) ) { Write-Warning 'Ha alteracoes nao commitadas: o codigo-fonte do instalador e do ultimo commit.' }
& git archive --format=zip --prefix="VoiceChanger-$version/" -o installer\codigo-fonte.zip HEAD
if ($LASTEXITCODE -ne 0) { throw 'git archive falhou.' }

& $iscc "/DAppVersion=$version" "/DExeDir=$exeDir" "/DRepoDir=$repo" "/DOutDir=$repo\installer\Output" installer\VoiceChanger.iss
if ($LASTEXITCODE -ne 0) { throw 'Inno Setup falhou.' }
Get-ChildItem installer\Output | Select-Object Name, Length
