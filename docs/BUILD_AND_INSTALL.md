# Сборка и установка

Этот документ сохранён как краткая точка входа. Подробные актуальные инструкции Installer 2.0 находятся здесь:

- [Сборка Windows-инсталляторов](INSTALLER_BUILD_GUIDE.md): инструменты, SDK, PowerShell orchestration, состав server/client bundles, Inno Setup, staging, выходные файлы, SHA-256 и диагностика.
- [Развёртывание Windows сервера и клиента](WINDOWS_DEPLOYMENT_GUIDE.md): требования целевых машин, CryptoPro CSP/CAdES Runtime, service identity, PKI, TLS trust, клиентский mTLS, обновление и удаление.

## Быстрые команды

Из корня репозитория на Windows x64:

Серверный Setup:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-server-installer.ps1
```

Клиентский Setup:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-client-installer.ps1
```

Оба установщика и release manifest:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-all-installers.ps1
```

## Важные компоненты

- Native Bridge компилируется как x64 против общего CryptoPro ЭЦП SDK 2.0.15273 из `docs/pki_sdk_docs/SDK`.
- Signing Service и ServiceProvisioner публикуются self-contained под .NET 10.
- Flutter Client собирается как Windows x64 Release.
- Inno Setup 6/7 компилирует оба Setup EXE.
- Целевая серверная машина должна иметь CryptoPro CSP x64; серверный Setup содержит `cades-x64.msi` и устанавливает его только при необходимости.
- Клиентской машине CryptoPro CSP/CAdES Runtime не нужны. Для mTLS нужен доверенный Root CA и клиентский сертификат с private key в CurrentUser\MY.

Сборка не подтверждает успешную установку или реальную криптографическую операцию. См. acceptance checklist в руководстве развёртывания и `RELEASE_CHECKLIST.md`.
