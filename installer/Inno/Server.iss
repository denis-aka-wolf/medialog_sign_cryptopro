#define RepoRoot AddBackslash(SourcePath) + "..\..\"
#ifndef InstallerOutputDir
  #define InstallerOutputDir RepoRoot + "artifacts\installer-staging"
#endif
#ifndef ServerPayloadDir
  #define ServerPayloadDir RepoRoot + "artifacts\installer-staging\Server\Service"
#endif
#ifndef BridgePayloadDir
  #define BridgePayloadDir ServerPayloadDir + "\native-bridge"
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
DisableDirPage=yes
DefaultGroupName=Medialog Sign
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
WizardStyle=modern
WizardImageFile={#RepoRoot}installer\assets\wizard-side.bmp
WizardSmallImageFile={#RepoRoot}installer\assets\wizard-small.bmp
WizardSizePercent=120,120
SetupLogging=yes
UninstallLogging=yes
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
Source: "{#InstallerOutputDir}\Server\ServiceProvisioner\Medialog.ServiceProvisioner.exe"; DestDir: "{tmp}"; Flags: dontcopy
Source: "{#BridgePayloadDir}\cryptopro_native_bridge.exe"; DestDir: "{tmp}"; Flags: dontcopy
Source: "{#InstallerOutputDir}\Server\Runtime\cades-x64.msi"; DestDir: "{tmp}"; Flags: dontcopy
Source: "{#InstallerOutputDir}\Server\Runtime\cadessdk_2.0.15273.msi"; DestDir: "{tmp}"; Flags: dontcopy
Source: "{#ServerPayloadDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#InstallerOutputDir}\Server\ServiceProvisioner\Medialog.ServiceProvisioner.exe"; DestDir: "{app}\tools"; Flags: ignoreversion
[Dirs]
Name: "{app}\tools"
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
  TempHelperPath: string;
  TempBridgePath: string;
  TempCadesRuntimePath: string;
  TempCadesSdkPath: string;
  ExistingSettingsLoaded: Boolean;
  CadesSdkLogMemo: TNewMemo;
  CadesRuntimeLogMemo: TNewMemo;
  CadesSdkTabButton: TNewButton;
  CadesRuntimeTabButton: TNewButton;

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
    'LocalSystem запрещён. При обновлении существующая учётная запись сохраняется. При первой установке или если Windows отклонит сохранённый пароль, пароль будет запрошен в защищённом окне. Убедитесь, что учётная запись имеет доступ к CryptoPro CSP, CAdES Runtime и закрытым ключам.');
  ServiceAccountPage.Add('Учётная запись (например, .\MedialogSign):', False);
  ServiceAccountPage.Values[0] := '.\MedialogSign';

  ExtractTemporaryFile('Medialog.ServiceProvisioner.exe');
  ExtractTemporaryFile('cryptopro_native_bridge.exe');
  ExtractTemporaryFile('cades-x64.msi');
  ExtractTemporaryFile('cadessdk_2.0.15273.msi');
  TempHelperPath := ExpandConstant('{tmp}\\Medialog.ServiceProvisioner.exe');
  TempBridgePath := ExpandConstant('{tmp}\\cryptopro_native_bridge.exe');
  TempCadesRuntimePath := ExpandConstant('{tmp}\\cades-x64.msi');
  TempCadesSdkPath := ExpandConstant('{tmp}\\cadessdk_2.0.15273.msi');
  ExistingSettingsLoaded := False;
end;

procedure LoadExistingSettings;
var
  SettingsPath, ExportParams, InstallRoot: string;
  ResultCode: Integer;
begin
  if ExistingSettingsLoaded then
    exit;

  InstallRoot := WizardDirValue;
  SettingsPath := ExpandConstant('{tmp}\\Medialog.ServerSetup.ini');
  ExportParams := '--export-settings --install-root "' + InstallRoot +
    '" --output "' + SettingsPath + '"';
  if not Exec(TempHelperPath, ExportParams, '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    RaiseException('Не удалось прочитать существующую конфигурацию сервера.');
  if ResultCode <> 0 then
    RaiseException('Не удалось безопасно прочитать существующую конфигурацию. Установка остановлена, чтобы не перезаписать настройки.');
  if FileExists(SettingsPath) then
  begin
    NetworkPage.Values[0] := GetIniString('Network', 'BindAddress', NetworkPage.Values[0], SettingsPath);
    NetworkPage.Values[1] := GetIniString('Network', 'AdvertisedName', NetworkPage.Values[1], SettingsPath);
    NetworkPage.Values[2] := GetIniString('Network', 'Port', NetworkPage.Values[2], SettingsPath);
  end;
  ExistingSettingsLoaded := True;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  PortValue: Integer;
begin
  Result := True;
  if CurPageID = wpWelcome then
    LoadExistingSettings;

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
    PortValue := StrToIntDef(Trim(NetworkPage.Values[2]), 0);
    if (PortValue < 1) or (PortValue > 65535) then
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

function IsCadesSdkAssemblyInstalled: Boolean;
var
  AssemblyPath: String;
begin
  AssemblyPath := ExpandConstant('{win}\\assembly\\GAC_64\\CryptoPro.PKI.CAdES\\2.0.0.0__a6d31b994cfcddc4\\CryptoPro.PKI.CAdES.DLL');
  Result := FileExists(AssemblyPath);
end;

function EnsureCryptoProRuntime(var NeedsRestart: Boolean; var FailureMessage: String): Boolean;
var
  ResultCode: Integer;
  RuntimeLogPath: String;
  SdkLogPath: String;
  MsiExecPath: String;
begin
  Result := False;
  FailureMessage := '';

  if not FileExists(TempHelperPath) or
     not FileExists(TempCadesRuntimePath) or
     not FileExists(TempCadesSdkPath) then
  begin
    FailureMessage := 'Не удалось подготовить помощник, Native Bridge, CAdES Runtime или CAdES SDK. Установка остановлена, существующая служба не изменена.';
    exit;
  end;

  { Use the single Bridge built against the shared CAdES SDK. }
  if not FileExists(TempBridgePath) then
  begin
    FailureMessage := 'Не найден Native Bridge. Установка остановлена, существующая служба не изменена.';
    exit;
  end;

  { The Native Bridge manifest has a hard Side-by-Side dependency on the
    CryptoPro.PKI.CAdES 2.0.0.0 assembly installed by the full CAdES SDK MSI.
    Install the SDK only when that exact x64 GAC assembly is absent. }
  if not IsCadesSdkAssemblyInstalled then
  begin
    SdkLogPath := ExpandConstant('{commonappdata}\\Medialog\\SigningService\\logs\\cades-sdk-install.log');
    ForceDirectories(ExtractFileDir(SdkLogPath));
    MsiExecPath := ExpandConstant('{sys}\\msiexec.exe');
    Log('CryptoPro.PKI.CAdES 2.0.0.0 assembly is missing. Installing cadessdk_2.0.15273.msi silently.');
    if not Exec(MsiExecPath,
        '/i "' + TempCadesSdkPath + '" /qn /norestart /L*v "' + SdkLogPath + '"',
        '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    begin
      FailureMessage := 'Не удалось запустить установку CryptoPro CAdES SDK 2.0.15273. Журнал: ' + SdkLogPath;
      exit;
    end;
    if (ResultCode <> 0) and (ResultCode <> 3010) and (ResultCode <> 1638) then
    begin
      FailureMessage := 'Не удалось установить CryptoPro CAdES SDK 2.0.15273. Код Windows Installer: ' +
        IntToStr(ResultCode) + '. Журнал: ' + SdkLogPath;
      exit;
    end;
    if ResultCode = 3010 then
      NeedsRestart := True;
    if not IsCadesSdkAssemblyInstalled then
    begin
      FailureMessage := 'Установщик CryptoPro CAdES SDK завершился с кодом ' + IntToStr(ResultCode) +
        ', но сборка CryptoPro.PKI.CAdES 2.0.0.0 не появилась в x64 GAC. Журнал: ' + SdkLogPath;
      exit;
    end;
    Log('CryptoPro CAdES SDK assembly is present after SDK installation.');
  end
  else
    Log('CryptoPro CAdES SDK assembly is already installed. Skipping SDK MSI.');

  { First probe: do not run the C API runtime MSI when the Bridge is already healthy. }
  if not Exec(TempHelperPath, '--preflight --bridge "' + TempBridgePath + '"',
      '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
  begin
    FailureMessage := 'Не удалось запустить предварительную проверку Native Bridge. Установка остановлена.';
    exit;
  end;
  if ResultCode = 0 then
  begin
    Log('CryptoPro preflight passed. CAdES Runtime installation is not required.');
    Result := True;
    exit;
  end;
  if ResultCode <> 10 then
  begin
    FailureMessage := 'Предварительная проверка CryptoPro не пройдена. Код: ' + IntToStr(ResultCode) + '. Подробности: ' + ExpandConstant('{commonappdata}\\Medialog\\SigningService\\logs\\installer.log') + '. Проверьте регистрацию CryptoPro CSP x64.';
    exit;
  end;

  { Exit code 10 means cades.dll/CAdES C API Runtime is missing. Install the bundled MSI. }
  RuntimeLogPath := ExpandConstant('{commonappdata}\\Medialog\\SigningService\\logs\\cades-runtime-install.log');
  ForceDirectories(ExtractFileDir(RuntimeLogPath));
  MsiExecPath := ExpandConstant('{sys}\\msiexec.exe');
  Log('CAdES C API Runtime is missing. Installing bundled cades-x64.msi silently.');
  if not Exec(MsiExecPath,
      '/i "' + TempCadesRuntimePath + '" /qn /norestart /L*v "' + RuntimeLogPath + '"',
      '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
  begin
    FailureMessage := 'Не удалось запустить Windows Installer для установки CAdES Runtime. Журнал: ' + RuntimeLogPath;
    exit;
  end;

  { 0 = success, 3010 = success/reboot required, 1638 = another version is installed.
    For 1638, the final Bridge probe decides whether the installed version is usable. }
  if (ResultCode <> 0) and (ResultCode <> 3010) and (ResultCode <> 1638) then
  begin
    FailureMessage := 'Не удалось установить CAdES Runtime (cades-x64.msi). Код Windows Installer: ' +
      IntToStr(ResultCode) + '. Журнал: ' + RuntimeLogPath;
    exit;
  end;
  if ResultCode = 3010 then
    NeedsRestart := True;

  Log('CAdES Runtime MSI finished with code ' + IntToStr(ResultCode) + '. Re-running CryptoPro preflight.');
  if not Exec(TempHelperPath, '--preflight --bridge "' + TempBridgePath + '"',
      '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
  begin
    FailureMessage := 'CAdES Runtime установлен, но не удалось повторно запустить Native Bridge. Проверьте CryptoPro CSP x64 и журнал установки: ' + RuntimeLogPath;
    exit;
  end;
  if ResultCode <> 0 then
  begin
    FailureMessage := 'CAdES Runtime установлен, но повторная проверка CryptoPro не пройдена. Убедитесь, что CryptoPro CSP x64 установлен и настроен. Журнал CAdES Runtime: ' + RuntimeLogPath;
    exit;
  end;

  Log('CryptoPro preflight passed after CAdES Runtime installation.');
  Result := True;
end;


function ReadDiagnosticLog(const FileName: String): String;
var
  LogLines: TStringList;
begin
  if not FileExists(FileName) then
  begin
    Result := 'Файл журнала ещё не создан:' + #13#10 + FileName;
    exit;
  end;

  LogLines := TStringList.Create;
  try
    try
      LogLines.LoadFromFile(FileName);
      if LogLines.Count = 0 then
        Result := '(Файл журнала пуст)' + #13#10 + FileName
      else
        Result := LogLines.Text;
    except
      Result := 'Не удалось прочитать файл журнала:' + #13#10 + FileName;
    end;
  finally
    LogLines.Free;
  end;
end;

procedure SelectCadesSdkLogTab(Sender: TObject);
begin
  CadesSdkLogMemo.Visible := True;
  CadesRuntimeLogMemo.Visible := False;
  CadesSdkTabButton.Enabled := False;
  CadesRuntimeTabButton.Enabled := True;
end;

procedure SelectCadesRuntimeLogTab(Sender: TObject);
begin
  CadesSdkLogMemo.Visible := False;
  CadesRuntimeLogMemo.Visible := True;
  CadesSdkTabButton.Enabled := True;
  CadesRuntimeTabButton.Enabled := False;
end;

procedure ShowCadesInstallLogs;
var
  LogForm: TSetupForm;
  CloseButton: TNewButton;
  SdkLogPath: String;
  RuntimeLogPath: String;
begin
  SdkLogPath := ExpandConstant('{commonappdata}\\Medialog\\SigningService\\logs\\cades-sdk-install.log');
  RuntimeLogPath := ExpandConstant('{commonappdata}\\Medialog\\SigningService\\logs\\cades-runtime-install.log');

  LogForm := CreateCustomForm(900, 610, False, False);
  try
    LogForm.Caption := 'Medialog Sign CryptoPro: журналы диагностики';
    LogForm.Position := poScreenCenter;
    LogForm.BorderStyle := bsSizeable;

    CadesSdkTabButton := TNewButton.Create(LogForm);
    CadesSdkTabButton.Parent := LogForm;
    CadesSdkTabButton.SetBounds(ScaleX(12), ScaleY(12), ScaleX(150), ScaleY(30));
    CadesSdkTabButton.Caption := 'CAdES SDK';
    CadesSdkTabButton.OnClick := @SelectCadesSdkLogTab;

    CadesRuntimeTabButton := TNewButton.Create(LogForm);
    CadesRuntimeTabButton.Parent := LogForm;
    CadesRuntimeTabButton.SetBounds(ScaleX(168), ScaleY(12), ScaleX(170), ScaleY(30));
    CadesRuntimeTabButton.Caption := 'CAdES Runtime';
    CadesRuntimeTabButton.OnClick := @SelectCadesRuntimeLogTab;

    CadesSdkLogMemo := TNewMemo.Create(LogForm);
    CadesSdkLogMemo.Parent := LogForm;
    CadesSdkLogMemo.SetBounds(ScaleX(12), ScaleY(52), LogForm.ClientWidth - ScaleX(24), LogForm.ClientHeight - ScaleY(112));
    CadesSdkLogMemo.Anchors := [akLeft, akTop, akRight, akBottom];
    CadesSdkLogMemo.ReadOnly := True;
    CadesSdkLogMemo.MaxLength := MaxInt;
    CadesSdkLogMemo.ScrollBars := ssBoth;
    CadesSdkLogMemo.WordWrap := False;
    CadesSdkLogMemo.Text := ReadDiagnosticLog(SdkLogPath);

    CadesRuntimeLogMemo := TNewMemo.Create(LogForm);
    CadesRuntimeLogMemo.Parent := LogForm;
    CadesRuntimeLogMemo.SetBounds(ScaleX(12), ScaleY(52), LogForm.ClientWidth - ScaleX(24), LogForm.ClientHeight - ScaleY(112));
    CadesRuntimeLogMemo.Anchors := [akLeft, akTop, akRight, akBottom];
    CadesRuntimeLogMemo.ReadOnly := True;
    CadesRuntimeLogMemo.MaxLength := MaxInt;
    CadesRuntimeLogMemo.ScrollBars := ssBoth;
    CadesRuntimeLogMemo.WordWrap := False;
    CadesRuntimeLogMemo.Text := ReadDiagnosticLog(RuntimeLogPath);
    CadesRuntimeLogMemo.Visible := False;

    CloseButton := TNewButton.Create(LogForm);
    CloseButton.Parent := LogForm;
    CloseButton.SetBounds(LogForm.ClientWidth - ScaleX(112), LogForm.ClientHeight - ScaleY(48), ScaleX(100), ScaleY(30));
    CloseButton.Anchors := [akRight, akBottom];
    CloseButton.Caption := 'Закрыть';
    CloseButton.ModalResult := mrOk;

    SelectCadesSdkLogTab(nil);
    LogForm.ShowModal;
  finally
    LogForm.Free;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  ResultCode: Integer;
  HelperPath: string;
  ScPath: string;
  FailureMessage: String;
begin
  Result := '';
  HelperPath := ExpandConstant('{app}\tools\Medialog.ServiceProvisioner.exe');
  ScPath := ExpandConstant('{sys}\sc.exe');

  { Install/validate CryptoPro prerequisites before stopping or changing an existing service. }
  if not EnsureCryptoProRuntime(NeedsRestart, FailureMessage) then
  begin
    if not WizardSilent then
      ShowCadesInstallLogs;
    Result := FailureMessage + ' Существующая служба не была остановлена.';
    exit;
  end;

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
      if not Exec(ScPath, 'stop MedialogSigningService', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
        Result := 'Не удалось запустить Windows Service Control Manager.'
      else if (ResultCode <> 0) and (ResultCode <> 1062) then
        Result := 'Не удалось остановить ранее установленную службу. Закройте её вручную и повторите обновление.'
      else if ResultCode = 0 then
        Sleep(3000);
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
    if not CopyFile(TempBridgePath, ExpandConstant('{app}\cryptopro_native_bridge.exe'), False) then
      RaiseException('Не удалось установить выбранный Native Bridge в каталог сервера.');
    HelperPath := ExpandConstant('{app}\tools\Medialog.ServiceProvisioner.exe');
    Params := '--install --install-root "' + ExpandConstant('{app}') +
      '" --bind "' + Trim(NetworkPage.Values[0]) +
      '" --advertised "' + Trim(NetworkPage.Values[1]) +
      '" --port "' + Trim(NetworkPage.Values[2]) +
      '" --account "' + Trim(ServiceAccountPage.Values[0]) + '"';
    if not Exec(HelperPath, Params, ExpandConstant('{app}'), SW_SHOW, ewWaitUntilTerminated, ResultCode) then
      RaiseException('Не удалось запустить помощник настройки Windows-службы.');
    if ResultCode = 2 then
      RaiseException('Настройка службы отменена. Установочные файлы сохранены, служба не изменена.');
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
    if Pos('/FULLCLEANUP', Uppercase(GetCmdTail)) > 0 then
      DelTree(ExpandConstant('{commonappdata}\Medialog\SigningService'), True, True, True);
  end;
end;

