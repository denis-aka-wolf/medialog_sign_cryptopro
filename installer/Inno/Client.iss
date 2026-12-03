#define RepoRoot AddBackslash(SourcePath) + "..\..\"
#ifndef InstallerOutputDir
  #define InstallerOutputDir RepoRoot + "artifacts\installer-staging"
#endif
#ifndef ClientPayloadDir
  #define ClientPayloadDir RepoRoot + "artifacts\installer-staging\Client\Application"
#endif
#define AppId "{{A4F5C4E1-86E7-4C51-9A2D-6B28A90B82F1}}"
#define AppName "Medialog Sign CryptoPro"
#ifndef AppVersion
  #define AppVersion "1.0.1"
#endif

[Setup]
AppId={#AppId}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Medialog
AppPublisherURL=https://github.com/denis-aka-wolf/medialog_sign_cryptopro
DefaultDirName={code:GetDefaultDir}
DefaultGroupName=Medialog Sign
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
WizardStyle=modern
WizardImageFile={#RepoRoot}installer\assets\wizard-side.bmp
WizardSmallImageFile={#RepoRoot}installer\assets\wizard-small.bmp
WizardSizePercent=120,120
SetupLogging=yes
UninstallLogging=yes
SetupIconFile={#RepoRoot}client\windows\runner\resources\app_icon.ico
UninstallDisplayIcon={app}\medialog_signing_client.exe
OutputDir={#InstallerOutputDir}\Installers\Client
OutputBaseFilename=medialog_sign_cryptopro_client_{#AppVersion}
Compression=lzma2
SolidCompression=yes
CloseApplications=yes
RestartApplications=no
Uninstallable=yes
VersionInfoCompany=Medialog
VersionInfoDescription=Medialog Sign CryptoPro Client Setup
VersionInfoProductName=Medialog Sign CryptoPro
VersionInfoProductVersion={#AppVersion}

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Tasks]
Name: "desktopicon"; Description: "Создать ярлык на рабочем столе"; GroupDescription: "Дополнительные параметры:"; Flags: unchecked

[InstallDelete]
Type: files; Name: "{app}\Uninstall-Medialog.exe"

[Files]
Source: "{#ClientPayloadDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Medialog Sign"; Filename: "{app}\medialog_signing_client.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\Medialog Sign"; Filename: "{app}\medialog_signing_client.exe"; WorkingDir: "{app}"; Tasks: desktopicon
Name: "{group}\Удалить Medialog Sign"; Filename: "{uninstallexe}"
Name: "{group}\Удалить Medialog Sign вместе с настройками"; Filename: "{uninstallexe}"; Parameters: "/FULLCLEANUP"

[Run]
Filename: "{app}\medialog_signing_client.exe"; Description: "Запустить Medialog Sign"; Flags: postinstall nowait skipifsilent

[Code]
function GetDefaultDir(Param: string): string;
begin
  if IsAdminInstallMode then
    Result := ExpandConstant('{autopf}\Medialog\SigningClient')
  else
    Result := ExpandConstant('{localappdata}\Programs\Medialog\SigningClient');
end;

procedure RemoveLegacyUninstallEntry(RootKey: HKEY);
var
  LegacyLocation: string;
  CurrentLocation: string;
begin
  CurrentLocation := RemoveBackslashUnlessRoot(ExpandConstant('{app}'));
  if RegQueryStringValue(RootKey,
    'Software\Microsoft\Windows\CurrentVersion\Uninstall\MedialogSignCryptoProClient',
    'InstallLocation', LegacyLocation) then
  begin
    LegacyLocation := RemoveBackslashUnlessRoot(LegacyLocation);
    if CompareText(LegacyLocation, CurrentLocation) = 0 then
      RegDeleteKeyIncludingSubkeys(RootKey,
        'Software\Microsoft\Windows\CurrentVersion\Uninstall\MedialogSignCryptoProClient');
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    RemoveLegacyUninstallEntry(HKLM);
    RemoveLegacyUninstallEntry(HKCU);
  end;
end;

function InitializeUninstall(): Boolean;
begin
  Result := True;
  if Pos('/FULLCLEANUP', Uppercase(GetCmdTail)) > 0 then
    Result := MsgBox(
      'Будут удалены приложение и локальные пользовательские настройки Medialog Sign. Серверные данные и сертификаты не затрагиваются.' + #13#10 + #13#10 +
      'Это действие нельзя отменить. Продолжить?',
      mbConfirmation, MB_YESNO) = IDYES;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  UserDataDir: string;
begin
  if (CurUninstallStep = usPostUninstall) and (Pos('/FULLCLEANUP', Uppercase(GetCmdTail)) > 0) then
  begin
    UserDataDir := ExpandConstant('{userappdata}\Medialog\SigningClient');
    if DirExists(UserDataDir) then
      DelTree(UserDataDir, True, True, True);
  end;
end;
