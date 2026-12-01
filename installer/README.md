# Windows installers: Medialog Sign Installer 2.0

## Назначение

Репозиторий собирает два отдельных Windows x64 установщика на Inno Setup:

- `Medialog-Server-Setup.exe` — Signing Service, Native Bridge и helper регистрации Windows-службы.
- `Medialog-Client-Setup.exe` — Flutter Windows Client.

**Важно:** успешная компиляция установщика не является подтверждением production readiness. Перед выпуском необходимы испытания установки, обновления, удаления, CryptoPro и реального подписания на целевых Windows системах.

## Основная документация

- [Подробная инструкция сборки инсталляторов](../docs/INSTALLER_BUILD_GUIDE.md)
- [Подробное развёртывание сервера и клиента](../docs/WINDOWS_DEPLOYMENT_GUIDE.md)
- [Аудит Installer 2.0 и acceptance gates](INSTALLER_2_0_AUDIT.md)
- [Серверный Setup](Server/README.md)
- [Клиентский Setup](Client/README.md)

## Технологии и компоненты

- Inno Setup 6/7 — мастер установки, копирование файлов, регистрация и удаление.
- .NET 10 self-contained Signing Service и отдельный self-contained ServiceProvisioner.
- Flutter Windows x64 Release — клиент.
- CMake/MSVC x64 — сборка Native Bridge.
- CryptoPro ЭЦП SDK 2.0.15273 — общий CAdES header/import library и x64 Runtime MSI.

CryptoPro CSP x64 — внешняя лицензионная зависимость и не включается в установщик. Серверный Setup содержит `cades-x64.msi` и устанавливает его без интерфейса только если Native Bridge preflight определяет отсутствие CAdES C API Runtime/Side-by-Side dependency. Полный developer SDK MSI и `cadescom-x64.msi` не являются заменой C API Runtime.

## Канонические сценарии

Все команды запускать из корня репозитория на Windows x64.

Серверный установщик:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-server-installer.ps1
```

Клиентский установщик:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-client-installer.ps1
```

Полный релиз:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-all-installers.ps1
```

Полный релиз создаёт:
- `artifacts/local/server/`
- `artifacts/local/client/`
- `artifacts/local/installers/Server/Medialog-Server-Setup.exe`
- `artifacts/local/installers/Client/Medialog-Client-Setup.exe`
- `artifacts/local/installers/release-manifest.json`

Подробные версии инструментов, внутренние шаги, staging-каталоги, проверки SHA-256 и диагностика ошибок описаны в руководстве сборки.

## Установка сервера

Server Setup:
- требует UAC elevation и Windows x64;
- собирает сетевые параметры Bind IP, advertised DNS/IP и HTTPS port;
- выполняет CryptoPro Bridge preflight до остановки существующей службы;
- при необходимости устанавливает CAdES C API Runtime x64;
- показывает текущую service identity при обновлении;
- предлагает `NT SERVICE\MedialogSign` (по умолчанию), `LocalSystem` или обычную локальную/доменную учётную запись; при обновлении существующей `MedialogSign` сохраняет её фактическую identity;
- настраивает service logon right, ACL, Windows service и firewall rule;
- запускает службу и ожидает HTTPS `/api/v1/health`;
- после успешной проверки показывает итоговую страницу с advertised URL, localhost, 127.0.0.1, именем компьютера, найденным DNS/FQDN и активными IPv4-адресами.

Preflight выполняется под elevated identity установщика и не доказывает, что выбранная service identity имеет доступ к сертификату/закрытому ключу. Health check подтверждает запуск приложения, но не реальное подписание. После установки обязательны диагностика и тестовая CAdES подпись под service identity.

Обычное удаление сохраняет `%ProgramData%\Medialog\SigningService`. Полная очистка отдельная, требует подтверждения и удаляет ProgramData. Ключи в хранилищах Windows/CryptoPro автоматически не удаляются.

## Установка клиента

Client Setup поддерживает:
- установку для текущего пользователя в LocalAppData без обязательного UAC;
- установку для всех пользователей в Program Files с повышением UAC;
- ярлык меню «Пуск» и необязательный ярлык рабочего стола;
- обычное удаление с сохранением пользовательских настроек;
- отдельную полную очистку настроек приложения.

CryptoPro CSP/CAdES на рабочей станции клиента не требуются. Клиент использует WinHTTP, HTTPS и mTLS. Клиентский сертификат должен находиться в `CurrentUser\MY` пользователя, запускающего приложение, иметь доступный private key и EKU clientAuth. Root CA сервера должен быть установлен в доверенное хранилище Windows после независимой проверки fingerprint.

Установщик клиента не генерирует ключевую пару/CSR, не устанавливает Root CA и не выполняет автоматическое enrollment. Эти операции требуют отдельного доверенного процесса PKI onboarding.

## Текущие ограничения

- Один Native Bridge собирается против общего CAdES SDK 2.0.15273. Установщик не выбирает Bridge по версии CSP и не содержит четыре CSP-specific Bridge сборки.
- CryptoPro CSP и его лицензия не входят в пакет.
- Текущий PKI bootstrap оставляет Root CA private key online в контексте службы. До production необходима отдельная offline/admin модель защиты корневого ключа.
- Полная автоматизация создания и установки клиентского сертификата не входит в installer flow.
- Успешная сборка не заменяет тестирование на целевой Windows, проверку Session 0/token/PIN и реальную CAdES подпись.

Старые WinForms setup проекты сохранены в репозитории как исторические материалы и не являются частью текущего Inno release path.
