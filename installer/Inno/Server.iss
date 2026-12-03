#define RepoRoot AddBackslash(SourcePath) + "..\..\"
#ifndef InstallerOutputDir
  #define InstallerOutputDir RepoRoot + "artifacts\installer-staging"
#endif
#ifndef InstallerBinaryOutputDir
  #define InstallerBinaryOutputDir RepoRoot + "artifacts\local\installers\Server"
#endif
#ifndef ServerPayloadDir
  #define ServerPayloadDir RepoRoot + "artifacts\installer-staging\Server\Service"
#endif
#ifndef BridgePayloadDir
  #define BridgePayloadDir ServerPayloadDir + "\native-bridge"
#endif
#define AppId "{{F7F9CFF3-7D55-4D29-9C36-6C3D0C82E43A}}"
#define AppName "Medialog Sign CryptoPro Server"
#ifndef AppVersion
  #define AppVersion "1.0.1"
#endif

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
OutputDir={#InstallerBinaryOutputDir}
OutputBaseFilename=medialog_sign_cryptopro_server_{#AppVersion}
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
Source: "{#RepoRoot}scripts\provision-first-admin-token.ps1"; DestDir: "{tmp}"; Flags: dontcopy
Source: "{#BridgePayloadDir}\cryptopro_native_bridge.exe"; DestDir: "{tmp}"; Flags: dontcopy
Source: "{#InstallerOutputDir}\Server\Runtime\cades-x64.msi"; DestDir: "{tmp}"; Flags: dontcopy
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
Name: "{group}\Удалить сервер и данные приложения (сохранить PKI)"; Filename: "{uninstallexe}"; Parameters: "/FULLCLEANUP"

[Code]
var
  ReinstallModePage: TInputOptionWizardPage;
  AccountPage: TInputOptionWizardPage;
  UserAccountPage: TInputQueryWizardPage;
  NetworkPage: TInputQueryWizardPage;
  TempHelperPath: string;
  TempBridgePath: string;
  TempCadesRuntimePath: string;
  TempBootstrapScriptPath: string;
  FirstAdminTokenPath: string;
  ExistingSettingsLoaded: Boolean;
  CompletionPage: TWizardPage;
  CompletionMemo: TNewMemo;
  ConnectionInfoPath: string;
  InstallationInfoPath: string;
  ExistingInstallation: Boolean;
  UpgradeAllowed: Boolean;
  SelectedReinstallMode: Integer;
  RetainedServiceAccount: string;

function InitializeSetup(): Boolean;
begin
  Result := IsWin64;
  if not Result then
    MsgBox('Medialog Signing Service поддерживает только Windows x64.', mbCriticalError, MB_OK);
end;

procedure InitializeWizard;
var
  ResultCode: Integer;
begin
  CompletionPage := CreateCustomPage(wpInstalling,
    'Результат установки',
    'Результат настройки Windows-службы и диагностическая информация:');
  CompletionMemo := TNewMemo.Create(WizardForm);
  CompletionMemo.Parent := CompletionPage.Surface;
  CompletionMemo.SetBounds(0, 0, CompletionPage.SurfaceWidth, CompletionPage.SurfaceHeight);
  CompletionMemo.Anchors := [akLeft, akTop, akRight, akBottom];
  CompletionMemo.ReadOnly := True;
  CompletionMemo.ScrollBars := ssVertical;
  CompletionMemo.WordWrap := True;
  CompletionMemo.Text := 'Ожидание результата настройки Windows-службы...';

  ReinstallModePage := CreateInputOptionPage(wpWelcome,
    'Режим обслуживания сервера',
    'Обнаружена ранее установленная служба Medialog Sign.',
    'Выберите, как поступить с существующими данными. Сертификаты и закрытые ключи Medialog сохраняются во всех режимах.',
    True, False);
  ReinstallModePage.Add('Полная переустановка: удалить базу данных и настройки, затем создать их заново');
  ReinstallModePage.Add('Переустановка с сохранением базы данных и настроек');
  ReinstallModePage.Add('Обновление: только если установленная версия ниже версии пакета');
  ReinstallModePage.SelectedValueIndex := 1;
  SelectedReinstallMode := 1;

  AccountPage := CreateInputOptionPage(ReinstallModePage.ID,
    'Учётная запись Windows-службы',
    'Выберите, от имени какой учётной записи будет работать служба подписания.',
    'При переустановке сохраняется identity, которой принадлежат существующие закрытые ключи PKI. При наличии сохранённой identity она будет выбрана автоматически.',
    True, False);
  AccountPage.Add('Виртуальная учётная запись NT SERVICE\MedialogSign (рекомендуется)');
  AccountPage.Add('LocalSystem (полные локальные системные полномочия)');
  AccountPage.Add('Обычная локальная или доменная учётная запись');
  AccountPage.SelectedValueIndex := 0;

  UserAccountPage := CreateInputQueryPage(AccountPage.ID,
    'Пользовательская учётная запись',
    'Укажите имя учётной записи Windows.',
    'Форматы: DOMAIN\user, .\user или user@domain. Пароль будет запрошен отдельно помощником настройки службы и не попадёт в командную строку.');
  UserAccountPage.Add('Имя учётной записи:', False);

  NetworkPage := CreateInputQueryPage(UserAccountPage.ID,
    'Сетевые параметры сервера',
    'Укажите адреса, по которым будет доступна служба подписания.',
    'Адрес прослушивания может быть 0.0.0.0. Внешний адрес должен быть реальным DNS-именем или IP-адресом и будет включён в TLS SAN.');
  NetworkPage.Add('Адрес прослушивания (IP):', False);
  NetworkPage.Add('Внешний DNS/IP для клиентов и TLS:', False);
  NetworkPage.Add('HTTPS-порт:', False);
  NetworkPage.Values[0] := '0.0.0.0';
  NetworkPage.Values[1] := GetComputerNameString;
  NetworkPage.Values[2] := '8443';

  ExtractTemporaryFile('Medialog.ServiceProvisioner.exe');
  ExtractTemporaryFile('cryptopro_native_bridge.exe');
  ExtractTemporaryFile('cades-x64.msi');
  ExtractTemporaryFile('provision-first-admin-token.ps1');
  TempHelperPath := ExpandConstant('{tmp}\\Medialog.ServiceProvisioner.exe');
  TempBridgePath := ExpandConstant('{tmp}\\cryptopro_native_bridge.exe');
  TempCadesRuntimePath := ExpandConstant('{tmp}\\cades-x64.msi');
  TempBootstrapScriptPath := ExpandConstant('{tmp}\\provision-first-admin-token.ps1');
  FirstAdminTokenPath := ExpandConstant('{commonappdata}\\Medialog\\SigningService\\data\\first-admin-bootstrap.token');
  ExistingSettingsLoaded := False;
  ConnectionInfoPath := ExpandConstant('{tmp}\Medialog.ConnectionInfo.txt');
  InstallationInfoPath := ExpandConstant('{tmp}\Medialog.InstallationInfo.ini');
  ExistingInstallation := False;
  UpgradeAllowed := False;
  SelectedReinstallMode := 1;
  if not Exec(TempHelperPath,
      '--inspect-installation --install-root "' + WizardDirValue +
      '" --package-version "{#AppVersion}" --output "' + InstallationInfoPath + '"',
      '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    RaiseException('Не удалось определить состояние существующей установки сервера.');
  if ResultCode <> 0 then
    RaiseException('Не удалось безопасно определить установленную версию сервера.');
  ExistingInstallation := GetIniInt('Installation', 'Installed', 0, 0, 1, InstallationInfoPath) = 1;
  UpgradeAllowed := GetIniInt('Installation', 'CanUpgrade', 0, 0, 1, InstallationInfoPath) = 1;
  RetainedServiceAccount := GetIniString('Installation', 'RetainedServiceAccount', '', InstallationInfoPath);
  if RetainedServiceAccount <> '' then
  begin
    if Lowercase(RetainedServiceAccount) = 'localsystem' then
      AccountPage.SelectedValueIndex := 1
    else if Lowercase(RetainedServiceAccount) = 'nt service\medialogsign' then
      AccountPage.SelectedValueIndex := 0
    else
    begin
      AccountPage.SelectedValueIndex := 2;
      UserAccountPage.Values[0] := RetainedServiceAccount;
    end;
  end;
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
  if (CurPageID = wpWelcome) and (not ExistingInstallation) then
    LoadExistingSettings;

  if CurPageID = ReinstallModePage.ID then
  begin
    SelectedReinstallMode := ReinstallModePage.SelectedValueIndex;
    if SelectedReinstallMode = 0 then
    begin
      NetworkPage.Values[0] := '0.0.0.0';
      NetworkPage.Values[1] := GetComputerNameString;
      NetworkPage.Values[2] := '8443';
      ExistingSettingsLoaded := True;
    end
    else
      LoadExistingSettings;

    if (SelectedReinstallMode = 2) and (not UpgradeAllowed) then
    begin
      MsgBox(
        'Режим обновления недоступен. Установленная версия должна быть строго ниже версии пакета ' +
        '{#AppVersion}.' + #13#10 +
        'Установленная версия: ' + GetIniString('Installation', 'InstalledVersion', 'не определена', InstallationInfoPath),
        mbError, MB_OK);
      Result := False;
      exit;
    end;
  end;

  if CurPageID = UserAccountPage.ID then
  begin
    if AccountPage.SelectedValueIndex = 2 then
    begin
      if Trim(UserAccountPage.Values[0]) = '' then
      begin
        MsgBox('Укажите локальную или доменную учётную запись Windows.', mbError, MB_OK);
        Result := False;
        exit;
      end;
      if (Pos('"', UserAccountPage.Values[0]) > 0) or (Pos(#13, UserAccountPage.Values[0]) > 0) or
         (Pos(#10, UserAccountPage.Values[0]) > 0) then
      begin
        MsgBox('Имя учётной записи содержит недопустимые символы.', mbError, MB_OK);
        Result := False;
        exit;
      end;
    end;
  end;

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

end;

function EnsureCryptoProRuntime(var NeedsRestart: Boolean; var FailureMessage: String): Boolean;
var
  ResultCode: Integer;
  RuntimeLogPath: String;
  MsiExecPath: String;
begin
  Result := False;
  FailureMessage := '';

  if not FileExists(TempHelperPath) or not FileExists(TempCadesRuntimePath) then
  begin
    FailureMessage := 'Не удалось подготовить помощник или x64 CAdES Runtime. Установка остановлена, существующая служба не изменена.';
    exit;
  end;

  { The Bridge is x64 and was linked against the x64 CAdES SDK import library. }
  if not FileExists(TempBridgePath) then
  begin
    FailureMessage := 'Не найден Native Bridge. Установка остановлена, существующая служба не изменена.';
    exit;
  end;

  { Probe first. If the x64 Bridge cannot activate its CAdES dependency, install
    the architecture-matched cades-x64.msi and repeat the same probe. }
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

procedure ShowCadesInstallLogs;
var
  LogForm: TSetupForm;
  CloseButton: TNewButton;
  RuntimeLogPath: String;
  RuntimeLogMemo: TNewMemo;
begin
  RuntimeLogPath := ExpandConstant('{commonappdata}\Medialog\SigningService\logs\cades-runtime-install.log');

  LogForm := CreateCustomForm(900, 610, False, False);
  try
    LogForm.Caption := 'Medialog Sign CryptoPro: журнал CAdES Runtime';
    LogForm.Position := poScreenCenter;
    LogForm.BorderStyle := bsSizeable;

    RuntimeLogMemo := TNewMemo.Create(LogForm);
    RuntimeLogMemo.Parent := LogForm;
    RuntimeLogMemo.SetBounds(ScaleX(12), ScaleY(12), LogForm.ClientWidth - ScaleX(24), LogForm.ClientHeight - ScaleY(72));
    RuntimeLogMemo.Anchors := [akLeft, akTop, akRight, akBottom];
    RuntimeLogMemo.ReadOnly := True;
    RuntimeLogMemo.MaxLength := MaxInt;
    RuntimeLogMemo.ScrollBars := ssBoth;
    RuntimeLogMemo.WordWrap := False;
    RuntimeLogMemo.Text := ReadDiagnosticLog(RuntimeLogPath);

    CloseButton := TNewButton.Create(LogForm);
    CloseButton.Parent := LogForm;
    CloseButton.SetBounds(LogForm.ClientWidth - ScaleX(112), LogForm.ClientHeight - ScaleY(48), ScaleX(100), ScaleY(30));
    CloseButton.Anchors := [akRight, akBottom];
    CloseButton.Caption := 'Закрыть';
    CloseButton.ModalResult := mrOk;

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

  { Re-check the strict version rule immediately before any service/file mutation. }
  if ExistingInstallation and (SelectedReinstallMode = 2) then
  begin
    if not Exec(TempHelperPath,
        '--validate-upgrade --install-root "' + WizardDirValue +
        '" --package-version "{#AppVersion}"',
        '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    begin
      Result := 'Не удалось повторно проверить версию установленного сервера. Обновление отменено.';
      exit;
    end;
    if ResultCode <> 0 then
    begin
      Result := 'Обновление запрещено: установленная версия не ниже версии пакета или не удалось достоверно определить версию.';
      exit;
    end;
  end;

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
      Result := 'Не удалось корректно остановить существующую службу. Обслуживание отменено, данные не затронуты.';
    if (Result = '') and ExistingInstallation and (SelectedReinstallMode = 0) then
    begin
      if not DelTree(ExpandConstant('{app}'), True, True, True) then
        Result := 'Не удалось полностью очистить каталог предыдущей установки. Переустановка отменена, чтобы не смешивать файлы разных версий.';
    end;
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
    if Exec(ScPath, 'query MedialogSign', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) and (ResultCode = 0) then
    begin
      if not Exec(ScPath, 'stop MedialogSign', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
        Result := 'Не удалось остановить службу MedialogSign.'
      else if (ResultCode <> 0) and (ResultCode <> 1062) then
        Result := 'Не удалось остановить службу MedialogSign. Закройте её вручную и повторите обновление.'
      else if ResultCode = 0 then
        Sleep(3000);
    end;
    if (Result = '') and ExistingInstallation and (SelectedReinstallMode = 0) then
    begin
      if not DelTree(ExpandConstant('{app}'), True, True, True) then
        Result := 'Не удалось полностью очистить каталог предыдущей установки. Переустановка отменена.';
    end;
  end;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  { A full reinstall must always allow the operator to choose the service identity.
    RetainedServiceAccount is only an upgrade/reinstall default, never a reason to
    hide the account page during a destructive reinstall. }
  Result := ((PageID = ReinstallModePage.ID) and (not ExistingInstallation)) or
    ((PageID = AccountPage.ID) and
      (RetainedServiceAccount <> '') and (SelectedReinstallMode <> 0)) or
    ((PageID = UserAccountPage.ID) and
      (AccountPage.SelectedValueIndex <> 2));
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  ResultCode: Integer;
  Params, HelperPath, AccountMode, ServiceAccount, BootstrapToken, PowerShellPath: string;
  BootstrapTokenLines: TArrayOfString;
begin
  if CurStep = ssPostInstall then
  begin
    if not CopyFile(TempBridgePath, ExpandConstant('{app}\cryptopro_native_bridge.exe'), False) then
    begin
      CompletionMemo.Text := 'ОШИБКА УСТАНОВКИ: не удалось скопировать Native Bridge в каталог сервера.';
      exit;
    end;
    HelperPath := ExpandConstant('{app}\tools\Medialog.ServiceProvisioner.exe');
    AccountMode := 'virtual';
    if AccountPage.SelectedValueIndex = 1 then AccountMode := 'system';
    if AccountPage.SelectedValueIndex = 2 then AccountMode := 'user';
    Params := '--install --install-root "' + ExpandConstant('{app}') +
      '" --account-mode "' + AccountMode + '"';
    if ExistingInstallation and (SelectedReinstallMode = 0) then
      Params := Params + ' --full-reinstall';
    if AccountPage.SelectedValueIndex = 2 then
      Params := Params + ' --service-account "' + Trim(UserAccountPage.Values[0]) + '"';
    Params := Params + ' --result-file "' + ConnectionInfoPath + '"';
    Params := Params +
      ' --bind "' + Trim(NetworkPage.Values[0]) +
      '" --advertised "' + Trim(NetworkPage.Values[1]) +
      '" --port "' + Trim(NetworkPage.Values[2]) +
      '"';
    if not Exec(HelperPath, Params, ExpandConstant('{app}'), SW_SHOW, ewWaitUntilTerminated, ResultCode) then
    begin
      CompletionMemo.Text :=
        'ОШИБКА: не удалось запустить помощник настройки Windows-службы.' + #13#10 +
        'Проверьте права администратора и журнал установки.';
      exit;
    end;

    if ResultCode = 2 then
    begin
      if FileExists(ConnectionInfoPath) then
        CompletionMemo.Text := ReadDiagnosticLog(ConnectionInfoPath)
      else
        CompletionMemo.Text := 'НАСТРОЙКА ОТМЕНЕНА. Помощник вернул код 2. Предыдущая служба, если она существовала, восстановлена.';
      exit;
    end;

    if ResultCode <> 0 then
    begin
      if FileExists(ConnectionInfoPath) then
        CompletionMemo.Text := ReadDiagnosticLog(ConnectionInfoPath)
      else
        CompletionMemo.Text :=
          'ОШИБКА НАСТРОЙКИ WINDOWS-СЛУЖБЫ.' + #13#10 +
          'Код завершения помощника: ' + IntToStr(ResultCode) + #13#10 +
          'Файлы установки сохранены. Основной журнал: ' +
          ExpandConstant('{commonappdata}\Medialog\SigningService\logs\installer.log') + #13#10 +
          'Резервный журнал: ' +
          ExpandConstant('{tmp}\Medialog\SigningService\installer.log');
      exit;
    end;

    if FileExists(ConnectionInfoPath) then
      CompletionMemo.Text := ReadDiagnosticLog(ConnectionInfoPath)
    else
      CompletionMemo.Text :=
        'Помощник завершился без ошибки, но файл со списком адресов подключения не создан.' + #13#10 +
        'Проверьте журнал установки.';

    ServiceAccount := 'NT SERVICE\MedialogSign';
    if AccountPage.SelectedValueIndex = 1 then ServiceAccount := 'NT AUTHORITY\SYSTEM';
    if AccountPage.SelectedValueIndex = 2 then ServiceAccount := Trim(UserAccountPage.Values[0]);
    PowerShellPath := ExpandConstant('{sys}\WindowsPowerShell\v1.0\powershell.exe');
    Params := '-NoProfile -NonInteractive -ExecutionPolicy Bypass -File "' +
      TempBootstrapScriptPath + '" -TokenPath "' + FirstAdminTokenPath +
      '" -ServiceAccount "' + ServiceAccount + '"';
    if ExistingInstallation and (SelectedReinstallMode = 0) then
      Params := Params + ' -Regenerate';
    if not Exec(PowerShellPath, Params, '', SW_HIDE, ewWaitUntilTerminated, ResultCode) or
       (ResultCode <> 0) then
    begin
      CompletionMemo.Text :=
        'ОШИБКА: не удалось создать защищённый код первичной регистрации администратора.' + #13#10 +
        'Код завершения PowerShell: ' + IntToStr(ResultCode) + #13#10 +
        'Установка службы не будет продолжена.';
      exit;
    end;
    if not LoadStringsFromFile(FirstAdminTokenPath, BootstrapTokenLines) or
       (GetArrayLength(BootstrapTokenLines) = 0) then
    begin
      CompletionMemo.Text := 'ОШИБКА: код первичной регистрации создан, но не удалось прочитать его для передачи администратору.';
      exit;
    end;
    BootstrapToken := Trim(BootstrapTokenLines[0]);
    if BootstrapToken = '' then
    begin
      CompletionMemo.Text := 'ОШИБКА: файл кода первичной регистрации пуст.';
      exit;
    end;
    if not Exec(ExpandConstant('{sys}\sc.exe'), 'stop MedialogSign', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) then
    begin
      CompletionMemo.Text := CompletionMemo.Text + #13#10 +
        'ОШИБКА: не удалось перезапустить Signing Service после создания кода первичной регистрации.';
      exit;
    end;
    Sleep(3000);
    if not Exec(ExpandConstant('{sys}\\sc.exe'), 'start MedialogSign', '', SW_HIDE, ewWaitUntilTerminated, ResultCode) or
       (ResultCode <> 0) then
    begin
      CompletionMemo.Text := CompletionMemo.Text + #13#10 +
        'ОШИБКА: код регистрации создан, но служба не перезапустилась. Запустите службу MedialogSign вручную.';
      exit;
    end;

    CompletionMemo.Text := CompletionMemo.Text + #13#10 + #13#10 +
      'ПЕРВЫЙ АДМИНИСТРАТОР' + #13#10 +
      'Код первичной регистрации (передайте его только администратору, который выполняет первую регистрацию):' + #13#10 +
      BootstrapToken + #13#10 + #13#10 +
      'Код одноразовый. После регистрации первого администратора он больше не позволит создать новую учётную запись.';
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
      'ВНИМАНИЕ: будут удалены база данных, настройки, журналы и резервные копии. Сертификаты Medialog, закрытые ключи CA/TLS и состояние PKI сохраняются.' + #13#10 + #13#10 +
      'Перед продолжением убедитесь, что у вас есть проверенная резервная копия. Продолжить удаление данных приложения?',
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
    Exec(ScPath, 'stop MedialogSign', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
    Exec(ScPath, 'delete MedialogSign', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
    Exec(ScPath, 'stop MedialogSigningService', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
    Exec(ScPath, 'delete MedialogSigningService', '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
    Exec(ExpandConstant('{sys}\netsh.exe'),
      'advfirewall firewall delete rule name="Medialog Signing Service HTTPS"',
      '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
    if Pos('/FULLCLEANUP', Uppercase(GetCmdTail)) > 0 then
    begin
      MsgBox('Помощник установки не найден. Удаление данных отменено, поскольку невозможно безопасно сохранить сертификаты и закрытые ключи Medialog.', mbCriticalError, MB_OK);
      Result := False;
    end;
  end;
end;

