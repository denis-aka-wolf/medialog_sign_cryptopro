#define RepoRoot AddBackslash(SourcePath) + "..\.."
#ifndef InstallerOutputDir
  #define InstallerOutputDir RepoRoot + "artifacts\installer-staging"
#endif
#ifndef ServerPayloadDir
  #define ServerPayloadDir RepoRoot + "artifacts\installer-staging\Server\Service"
#endif
#define AppId "{{F7F9CFF3-7D55-4D29-9C36-6C3D0C82E43A}}"
#define AppName "Medialog Sign CryptoPro Server"
#define AppVersion "1.0.0"

[Setup]
AppId={#AppId}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Medialog
AppPublisherURL=https://github.com/denis-aka-wolf/medialog_sign_cryptopro
DefaultDirName={autopf}\Medialog\SigningService
DefaultGroupName=Medialog Sign
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
WizardStyle=modern
WizardResizable=yes
WizardSizePercent=100
SetupIconFile={#RepoRoot}client\windows\runner\resources\app_icon.ico
UninstallDisplayIcon={app}\Medialog.SigningService.exe
OutputDir={#InstallerOutputDir}\Installers\Server
OutputBaseFilename=Medialog-Server-Setup
Compression=lzma2
SolidCompression=yes
CloseApplications=yes
RestartApplications=no
Uninstallable=yes
VersionInfoCompany=Medialog
VersionInfoDescription=Medialog Sign CryptoPro Server Setup
VersionInfoProductName=Medialog Sign CryptoPro
VersionInfoProductVersion={#AppVersion}

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"

[Files]
Source: "{#ServerPayloadDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RepoRoot}installer\Server\ServiceProvisioner\bin\Release\net10.0-windows\win-x64\publish\Medialog.ServiceProvisioner.exe"; DestDir: "{app}\tools"; Flags: ignoreversion

[Dirs]
Name: "{commonappdata}\Medialog\SigningService\data"
Name: "{commonappdata}\Medialog\SigningService\logs"
Name: "{commonappdata}\Medialog\SigningService\backups"

[Icons]
Name: "{group}\Диагностика сервера"; Filename: "{app}\tools\Medialog.ServiceProvisioner.exe"; Parameters: "--diagnostics"
Name: "{group}\Удалить сервер (сохранить данные)"; Filename: "{uninstallexe}"
Name: "{group}\Удалить сервер и все данные"; Filename: "{uninstallexe}"; Parameters: "/FULLCLEANUP"

[Code]
var
  NetworkPage: TInputQueryWizardPage;
  ServiceAccountPage: TInputQueryWizardPage;

function InitializeSetup(): Boolean;
begin
  Result := IsWin64;
  if not Result then
    MsgBox('Medialog Signing Service поддерживает только Windows x64.', mbCriticalError, MB_OK);
end;

procedure InitializeWizard;
begin
  NetworkPage := CreateInputQueryPage(wpWelcome,
    'Сетевые параметры сервера',
    'Укажите адреса, по которым будет доступна служба подписания.',
    'Адрес прослушивания может быть 0.0.0.0. Внешний адрес должен быть реальным DNS-именем или IP-адресом и будет включён в TLS SAN.');
  NetworkPage.Add('Адрес прослушивания (IP):', False);
  NetworkPage.Add('Внешний DNS/IP для клиентов и TLS:', False);
  NetworkPage.Add('HTTPS-порт:', False);
  NetworkPage.Values[0] := '0.0.0.0';
  NetworkPage.Values[1] := GetComputerNameString;
  NetworkPage.Values[2] := '8443';

  ServiceAccountPage := CreateInputQueryPage(NetworkPage.ID,
    'Учётная запись службы',
    'Выберите отдельную учётную запись Windows.',
    'LocalSystem запрещён. Учётная запись должна иметь доступ к CryptoPro CSP, CAdES Runtime и нужным закрытым ключам. Пароль будет запрошен отдельным защищённым окном и не попадёт в командную строку.');
  ServiceAccountPage.Add('Учётная запись (например, .\MedialogSign):', False);
  ServiceAccountPage.Values[0] := '.\MedialogSign';

  InstallLogPath := ExpandConstant('{commonappdata}\Medialog\SigningService\logs\installer.log');
end;

function GetComputerNameString: string;
begin
  Result := GetEnv('COMPUTERNAME');
  if Result = '' then Result := 'localhost';
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  PortValue: Integer;
begin
  Result := True;
  if CurPageID = NetworkPage.ID then
  begin
    if (Trim(NetworkPage.Values[0]) = '') or (Trim(NetworkPage.Values[1]) = '') then
    begin
      MsgBox('Заполните адрес прослушивания и внешний DNS/IP.', mbError, MB_OK);
      Result := False;
      exit;
    end;
    if (Trim(NetworkPage.Values[1]) = '0.0.0.0') or (Pos('*', NetworkPage.Values[1]) > 0) then
    begin
      MsgBox('Внешний DNS/IP должен быть конкретным адресом, а не wildcard.', mbError, MB_OK);
      Result := False;
      exit;
    end;
    if (not TryStrToInt(Trim(NetworkPage.Values[2]), PortValue)) or (PortValue < 1) or (PortValue > 65535) then
    begin
      MsgBox('HTTPS-порт должен быть числом от 1 до 65535.', mbError, MB_OK);
      Result := False;
      exit;
    end;
  end;
  if CurPageID = ServiceAccountPage.ID then
  begin
    if Trim(ServiceAccountPage.Values[0]) = '' then
    begin
      MsgBox('Укажите отдельную учётную запись службы.', mbError, MB_OK);
      Result := False;
      exit;
    end;
    if (CompareText(Trim(ServiceAccountPage.Values[0]), 'LocalSystem') = 0) or
       (CompareText(Trim(ServiceAccountPage.Values[0]), 'SYSTEM') = 0) or
       (CompareText(Trim(ServiceAccountPage.Values[0]), 'NT AUTHORITY\SYSTEM') = 0) then
    begin
      MsgBox('Запуск службы от LocalSystem запрещён политикой Medialog Sign.', mbCriticalError, MB_OK);
      Result := False;
    end;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  ResultCode: Integer;
  HelperPath: string;
  ScPath: string;
begin
  Result := '';
  HelperPath := ExpandConstant('{app}\tools\Medialog.ServiceProvisioner.exe');
  ScPath := ExpandConstant('{sys}\sc.exe');
  if FileExists(HelperPath) then
  begin
    if not Exec(HelperPath, '--stop', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
      Result := 'Не удалось запустить помощник остановки службы.'
    else if ResultCode <> 0 then
      Result := 'Не удалось корректно остановить существующую службу. Обновление отменено, данные не затронуты.';
  end
  else
  begin
    if Exec(ScPath, 'query MedialogSigningService', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) and (ResultCode = 0) then
    begin
      Exec(ScPath, 'stop MedialogSigningService', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
      if (ResultCode <> 0) and (ResultCode <> 1062) then
        Result := 'Не удалось остановить ранее установленную службу. Закройте её вручную и повторите обновление.';
    end;
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  ResultCode: Integer;
  Params, HelperPath: string;
begin
  if CurStep = ssPostInstall then
  begin
    HelperPath := ExpandConstant('{app}\tools\Medialog.ServiceProvisioner.exe');
    Params := '--install --install-root "' + ExpandConstant('{app}') +
      '" --bind "' + Trim(NetworkPage.Values[0]) +
      '" --advertised "' + Trim(NetworkPage.Values[1]) +
      '" --port "' + Trim(NetworkPage.Values[2]) +
      '" --account "' + Trim(ServiceAccountPage.Values[0]) + '"';
    if not Exec(HelperPath, Params, ExpandConstant('{app}'), SW_SHOW, ewWaitUntilTerminated, ResultCode) then
      RaiseException('Не удалось запустить помощник настройки Windows-службы.');
    if ResultCode <> 0 then
      RaiseException('Настройка службы не завершилась успешно. Файлы установщика и ProgramData сохранены для диагностики. Откройте журнал установки.');
  end;
end;

function InitializeUninstall(): Boolean;
var
  ResultCode: Integer;
  Params, HelperPath, ScPath: string;
begin
  Result := True;
  if Pos('/FULLCLEANUP', Uppercase(GetCmdTail)) > 0 then
  begin
    Result := MsgBox(
      'ВНИМАНИЕ: будут удалены база реестра клиентов, состояние PKI, журналы и резервные копии из ProgramData. Закрытые ключи в хранилище Windows не удаляются автоматически.' + #13#10 + #13#10 +
      'Перед продолжением убедитесь, что у вас есть проверенная резервная копия. Продолжить полное удаление?',
      mbCriticalError, MB_YESNO) = IDYES;
    if not Result then exit;
  end;

  HelperPath := ExpandConstant('{app}\tools\Medialog.ServiceProvisioner.exe');
  Params := '--uninstall';
  if Pos('/FULLCLEANUP', Uppercase(GetCmdTail)) > 0 then
    Params := Params + ' --full-cleanup';

  if FileExists(HelperPath) then
  begin
    if not Exec(HelperPath, Params, ExpandConstant('{app}'), SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    begin
      MsgBox('Не удалось запустить помощник удаления службы. Удаление отменено, чтобы не оставить осиротевшую Windows-службу.', mbCriticalError, MB_OK);
      Result := False;
    end
    else if ResultCode <> 0 then
    begin
      MsgBox('Помощник не смог удалить Windows-службу. Удаление отменено. Проверьте права и журнал установки.', mbCriticalError, MB_OK);
      Result := False;
    end;
  end
  else
  begin
    ScPath := ExpandConstant('{sys}\sc.exe');
    Exec(ScPath, 'stop MedialogSigningService', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
    Exec(ScPath, 'delete MedialogSigningService', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
    Exec(ExpandConstant('{sys}\netsh.exe'),
      'advfirewall firewall delete rule name="Medialog Signing Service HTTPS"',
      '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  ResultCode: Integer;
  Params, HelperPath: string;
begin
  if CurUninstallStep = usUninstall then
  begin
    HelperPath := ExpandConstant('{app}\tools\Medialog.ServiceProvisioner.exe');
    Params := '--uninstall';
    if Pos('/FULLCLEANUP', Uppercase(GetCmdTail)) > 0 then
      Params := Params + ' --full-cleanup';
    if FileExists(HelperPath) then
      Exec(HelperPath, Params, ExpandConstant('{app}'), SW_HIDE, ewWaitUntilTerminated, ResultCode);
  end;
end;
