# Windows installers

Актуальная реализация Installer 2.0 использует Inno Setup 6/7.

- [Подробная сборка инсталляторов](INSTALLER_BUILD_GUIDE.md)
- [Развёртывание сервера и клиента на целевых Windows системах](WINDOWS_DEPLOYMENT_GUIDE.md)
- [Аудит Installer 2.0](../installer/INSTALLER_2_0_AUDIT.md)

Старые описания WinForms инсталляторов и проектные эскизы не являются инструкцией текущего релизного процесса. Успешная компиляция Setup EXE не подтверждает production acceptance. Необходимо отдельно проверить установку, обновление, удаление, CryptoPro CSP/CAdES, service identity, TLS/mTLS и реальное тестовое подписание.
