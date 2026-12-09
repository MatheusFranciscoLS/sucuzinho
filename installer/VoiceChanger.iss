; Instalador do Sucuzinho (Inno Setup 6). Gerado por build-installer.ps1, que passa:
;   /DAppVersion=0.1.0  /DExeDir=<pasta com Sucuzinho.exe>  /DRepoDir=<raiz do projeto>  /DOutDir=<saida>
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif

[Setup]
AppId={{B6D3A7E2-5C41-4F0B-9A8E-3D2C1F7A6B90}
AppName=Sucuzinho
AppVersion={#AppVersion}
AppVerName=Sucuzinho {#AppVersion}
AppPublisher=Sucuzinho
DefaultDirName={autopf}\Sucuzinho
DefaultGroupName=Sucuzinho
DisableProgramGroupPage=yes
; Instala só para o usuário (sem pedir administrador). Quem quiser pode escolher "para todos" na janela.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutDir}
OutputBaseFilename=Sucuzinho-Setup-{#AppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\Sucuzinho.exe
SetupIconFile={#RepoDir}\assets\icon.ico
LicenseFile={#RepoDir}\LICENSE
CloseApplications=yes
RestartApplications=no
; Sem assinatura digital (certificado pago): o Windows pode mostrar "editor desconhecido". Ver docs/manual.md.

[Languages]
Name: "brazilianportuguese"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[Tasks]
Name: "desktopicon"; Description: "Criar um atalho na Área de Trabalho"; GroupDescription: "Atalhos:"; Flags: unchecked
Name: "startup"; Description: "Iniciar o Sucuzinho junto com o Windows"; GroupDescription: "Opções:"; Flags: unchecked

[Files]
Source: "{#ExeDir}\Sucuzinho.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RepoDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RepoDir}\installer\THIRD-PARTY-NOTICES.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RepoDir}\installer\codigo-fonte.zip"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RepoDir}\docs\manual.md"; DestDir: "{app}\Manual"; Flags: ignoreversion
Source: "{#RepoDir}\docs\guia-discord.md"; DestDir: "{app}\Manual"; Flags: ignoreversion
Source: "{#RepoDir}\docs\guia-obs.md"; DestDir: "{app}\Manual"; Flags: ignoreversion

[InstallDelete]
; Quem tinha o app com o nome antigo (VoiceChanger): remove o executável e os atalhos antigos ao atualizar.
Type: files; Name: "{app}\VoiceChanger.exe"
Type: files; Name: "{group}\VoiceChanger.lnk"
Type: files; Name: "{group}\Manual do VoiceChanger.lnk"
Type: files; Name: "{group}\Desinstalar o VoiceChanger.lnk"
Type: files; Name: "{autodesktop}\VoiceChanger.lnk"
; Cópia antiga solta em ...\Programs\VoiceChanger (de quando o app tinha outro nome e o Windows não registrou a instalação):
; sai junto com o grupo antigo do Menu Iniciar. Só os arquivos do programa; presets e configurações ficam em
; %APPDATA%\Sucuzinho e não são tocados.
Type: filesandordirs; Name: "{autopf}\VoiceChanger"; Check: LegacyDirIsNotApp
Type: filesandordirs; Name: "{autoprograms}\VoiceChanger"

[Icons]
Name: "{group}\Sucuzinho"; Filename: "{app}\Sucuzinho.exe"
Name: "{group}\Manual do Sucuzinho"; Filename: "{app}\Manual\manual.md"
Name: "{group}\Desinstalar o Sucuzinho"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Sucuzinho"; Filename: "{app}\Sucuzinho.exe"; Tasks: desktopicon
; Quem já tinha o atalho (de qualquer instalação antiga) passa a abrir esta versão, sem marcar a opção de novo.
Name: "{autodesktop}\Sucuzinho"; Filename: "{app}\Sucuzinho.exe"; Check: DesktopShortcutExists

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueName: "VoiceChanger"; Flags: deletevalue
; Mesma chave que o botão "Iniciar com o Windows" do aplicativo usa (o app e o instalador ligam/desligam a mesma coisa).
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "Sucuzinho"; \
    ValueData: """{app}\Sucuzinho.exe"" --minimizado"; Tasks: startup; Flags: uninsdeletevalue

[Run]
Filename: "https://vb-audio.com/Cable/"; Description: "Abrir a página do VB-Cable (necessário para os outros apps ouvirem a sua voz)"; \
    Flags: postinstall shellexec skipifsilent unchecked; Check: not CableInstalled
Filename: "{app}\Sucuzinho.exe"; Description: "Abrir o Sucuzinho"; Flags: postinstall nowait skipifsilent

[Code]
function LegacyDirIsNotApp: Boolean;
begin
  Result := CompareText(RemoveBackslashUnlessRoot(ExpandConstant('{autopf}\VoiceChanger')), RemoveBackslashUnlessRoot(ExpandConstant('{app}'))) <> 0;
end;

function DesktopShortcutExists: Boolean;
begin
  Result := FileExists(ExpandConstant('{autodesktop}\Sucuzinho.lnk'));
end;

function CableInstalled: Boolean;
begin
  // O pacote de instalação do VB-Cable usa esta pasta por padrão.
  Result := DirExists(ExpandConstant('{commonpf64}\VB\CABLE')) or DirExists(ExpandConstant('{commonpf32}\VB\CABLE'));
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = wpFinished) and (not CableInstalled) then
    WizardForm.FinishedLabel.Caption := WizardForm.FinishedLabel.Caption + #13#10#13#10 +
      'ATENÇÃO: o VB-Cable (cabo de áudio virtual, grátis) não foi encontrado neste computador. ' +
      'Sem ele o Sucuzinho não consegue enviar sua voz para o Discord, OBS e jogos. ' +
      'Marque a opção abaixo para abrir a página de download, instale o VB-Cable e reinicie o computador.';
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  DataDir: String;
begin
  if CurUninstallStep = usPostUninstall then
  begin
    DataDir := ExpandConstant('{userappdata}\Sucuzinho');
    if DirExists(DataDir) then
      // Por padrão (e no modo silencioso) os presets e as configurações FICAM.
      if SuppressibleMsgBox('Apagar também seus presets, favoritos, backups e configurações em:' + #13#10 + DataDir + #13#10#13#10 +
         'Escolha "Não" para guardá-los (recomendado, se for reinstalar).', mbConfirmation, MB_YESNO or MB_DEFBUTTON2, IDNO) = IDYES then
        DelTree(DataDir, True, True, True);
  end;
end;
