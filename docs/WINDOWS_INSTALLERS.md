# Установщики Windows: сборка, развёртывание и приёмка

> Статус: описывает реализацию ветки feature/windows-installers. Сборка обоих setup EXE и staging подтверждена локальным пользователем 30.11.2026. Windows installation acceptance, code signing и готовность к производственной эксплуатации не подтверждены.

## Состав

Два автономный .NET 10 WinForms setup executable для Windows x64:
- Medialog-Server-Setup.exe: разворачивает Signing Service комплект файлов и регистрирует Windows Service.
- Medialog-Client-Setup.exe: устанавливает Flutter Windows client.

Это bootstrapper-приложения проекта, не MSI/WiX packages. Коммерческие дистрибутивы CryptoPro не встраиваются.

## Сборка

Требуются Windows x64, .NET 10 SDK, Flutter SDK в PATH и собранный Native Bridge в native/build-x64/Release/cryptopro_native_bridge.exe.

Из корня репозитория:

~~~powershell
.\scripts\build-bridge.ps1
.\installer\scripts\build-release-artifacts.ps1
~~~

Скрипт публикует Signing Service автономный win-x64, собирает Flutter Windows Комплект выпуска, копирует Native Bridge в серверный комплект файлов, упаковывает оба комплект файлов, публикует оба setup EXE и создаёт release-manifest.json.

Параметры: -Configuration (Release), -Runtime (win-x64), -OutputDirectory (по умолчанию artifacts/installer-staging).

Ожидаемая структура:

~~~text
artifacts/installer-staging/
├── Server/Service/
├── Server/server-комплект файлов.zip
├── Client/Application/
├── Client/client-комплект файлов.zip
├── Installers/Server/Medialog-Server-Setup.exe
├── Installers/Client/Medialog-Client-Setup.exe
└── release-manifest.json
~~~

Успешный publish подтверждает компиляцию и упаковку, но не проверяет запуск setup на чистой Windows, учётная запись службы, CryptoPro или реальную подпись.

## Установщик клиента

| Scope | Каталог по умолчанию | Повышение привилегий |
|---|---|---|
| Per-user | %LOCALAPPDATA%\Programs\Medialog\SigningClient | Не требуется |
| Per-machine | %ProgramFiles%\Medialog\SigningClient | UAC/Admin |

Мастер позволяет выбрать каталог; по умолчанию выбран для текущего пользователя. Установщик распаковывает комплект файлов, создаёт ярлык Medialog Sign, удаление registry entry и копирует setup executable как Uninstall-Medialog.exe. При удалении удаляются файлы из install manifest, ярлык и удаление registry entry; self-delete планируется на reboot.

Ограничения:
- Не спрашивает URL сервера.
- Не устанавливает и не закрепляет Root CA.
- Не создаёт клиентскую ключевую пару/CSR и не выполняет enrollment.
- Не назначает роль Admin.
- Не реализует обновление/откат.
- Не подписан Authenticode и не прошёл installation/удаление acceptance.
- Server Setup пока не запускает его unelevated в исходной пользовательской сессии.

## Установщик сервера

### Поля мастера

| Поле | Default | Назначение |
|---|---|---|
| Адрес прослушивания | 0.0.0.0 | IP интерфейс прослушивания, wildcard |
| Внешний DNS/IP | имя компьютера | Конкретное имя/IP для TLS SAN и клиентского endpoint |
| Порт HTTPS | 8443 | TCP порт |
| Учётная запись службы | .\MedialogSvc | Отдельная Windows identity |
| Пароль | пусто | Пароль identity |

Адрес прослушивания должен быть IP. Для всех IPv4 интерфейсов используется 0.0.0.0. Внешний DNS/IP должен быть конкретным DNS или IP. Он записывается в SigningService:Pki:ServerDnsNames. Wildcard 0.0.0.0 нельзя помещать в SAN или выдавать клиентам.

### Реальные действия текущего bootstrapper

1. Проверяет elevated/admin контекст.
2. Проверяет bind IP, advertised DNS/IP, порт и непустой пароль.
3. Пробует bind выбранного адреса/порта временным сокетом.
4. Отклоняет LocalSystem, SYSTEM и NT AUTHORITY\SYSTEM.
5. Не перезаписывает уже зарегистрированную службу.
6. Распаковывает комплект файлов в %ProgramFiles%\Medialog\SigningService.
7. Создаёт %ProgramData%\Medialog\SigningService\data, logs и backups.
8. Настраивает bind, port, advertised SAN, registry DB/backup, PKI lifecycle state и log paths.
9. Назначает identity Modify на ProgramData и Read/Execute на Program Files через icacls.
10. Регистрирует automatic own-process Windows Service через SCM API.
11. Передаёт пароль SCM через временный unmanaged SecureString buffer, очищаемый после вызова; пароль не помещается в command line или appsettings.
12. Создаёт inbound firewall rule TCP port, remote scope локальная подсеть, профили доменный/частный профили.
13. Запускает службу.

### Политика учётная запись службы

- LocalSystem запрещён. Fallback на LocalSystem запрещён.
- Указывается отдельная учётная запись, например .\MedialogSvc или DOMAIN\MedialogSvc.
- Учётная запись должна существовать заранее и иметь право Log on as a service.
- Пароль не хранить в скриптах, конфигурации, response files или логах.
- Служба использует профиль своей identity. CurrentUser\MY внутри службы означает хранилище именно этой учётной записи.
- CryptoPro CSP/CAdES Runtime и приватные key containers должны быть доступны из service context.
- Запуск службы не доказывает доступность приватного ключа.
- Не экспортируйте закрытые ключи для передачи службе.

### Пути и сохранность

| Назначение | Путь |
|---|---|
| Service binaries/config | %ProgramFiles%\Medialog\SigningService |
| SQLite registry | %ProgramData%\Medialog\SigningService\data\client-registry.db |
| PKI lifecycle state | %ProgramData%\Medialog\SigningService\data\pki-lifecycle.json |
| Logs | %ProgramData%\Medialog\SigningService\logs |
| Backups | %ProgramData%\Medialog\SigningService\backups |

Program Files содержит комплект файлов. ProgramData содержит mutable state, который нельзя терять при обновление/удаление. PKI key material текущей реализации находится в certificate store CurrentUser выбранной учётная запись службы, а не в этих каталогах. Backup ProgramData не является полной резервной копией PKI.

### Что не реализовано

Server Setup пока не:
- назначает и не проверяет LSA право Log on as a service;
- проверяет существование identity и пароль отдельным preflight до распаковки;
- проверяет загруженный user profile;
- обнаруживает версии CryptoPro CSP/CAdES Runtime;
- проверяет доступ identity к CryptoPro private key containers;
- выполняет реальное тестовое подписание и проверку под учётная запись службы;
- ожидает успешный проверку доступности и административную диагностику после запуска;
- запускает Client Setup unelevated в исходной пользовательской сессии;
- выполняет Root CA trust onboarding или CSR enrollment клиента;
- реализует обновление, восстановление, удаление, откат или recovery;
- подписывает setup binaries Authenticode.

Не устанавливайте на production до завершения перечисленного и Windows приёмочные испытания.

## Предварительные требования CryptoPro

CryptoPro CSP x64 и CAdES Runtime x64 устанавливаются отдельно из официальных, лицензированных и утверждённых организацией дистрибутивов. Они не входят в комплект файлов. Проверяйте разрядность, версии, лицензирование и совместимость Native Bridge.

Установка CryptoPro под интерактивным администратором не означает, что CSP provider, CAdES DLL и контейнеры ключей доступны учётная запись службы. Проверяйте из фактического service context.

## Ручная приёмка на тестовой Windows

1. Подготовьте service account заранее, назначьте Log on as a service.
2. Установите CryptoPro CSP/CAdES Runtime из доверенных vendor packages.
3. Запустите Server Setup elevated; укажите bind IP, реальный DNS/IP для SAN, порт и учётная запись службы.
4. Проверьте SCM: account, Automatic start, Running.
5. Проверьте firewall scope и доступность порта из разрешённой сети.
6. Проверьте Event Viewer и service logs.
7. Вызовите GET /api/v1/health с клиента с доверенной Root CA.
8. Вызовите GET /api/v1/admin/diagnostics с Admin mTLS сертификатом; проверьте processIdentity, Bridge runtime и CurrentUser store.
9. Выполните detached и attached CAdES-BES sign/verify именно под выбранной учётная запись службы.
10. Измените байт исходного документа и убедитесь, что detached verify возвращает valid=false.
11. Перезагрузите Windows и повторите health, diagnostics, sign/verify.
12. Отдельно проверьте backup/restore SQLite и PKI key material.

Не отключайте TLS validation. Не используйте реальные юридически значимые документы до завершения испытаний.

## Риски и восстановление

- При ошибке после распаковки/ACL/регистрации службы могут остаться частичные файлы или service entry. ProgramData автоматически не удаляется.
- Не удаляйте %ProgramData%\Medialog\SigningService, SQLite DB, PKI store, CA keys или backups для диагностики.
- Повторный запуск setup при уже зарегистрированной службе отклоняется. Upgrade не поддержан.
- Firewall rule может остаться после неудачной установки.
- Перед ручной очисткой зафиксируйте состояние службы, конфигурацию, registry DB, PKI certificates/keys и logs; destructive cleanup выполняйте только по утверждённой процедуре.

## Комплект выпуска

Планируемая структура:

~~~text
Medialog-Sign-CryptoPro-Release/
├── Server/Medialog-Server-Setup.exe
├── Server/prerequisites/
├── Client/Medialog-Client-Setup.exe
├── Documentation/Administrator-Guide.pdf
├── Documentation/Client-Guide.pdf
└── release-manifest.json
~~~

Сейчас staging формирует Server/Client/Installers и manifest; PDF guides и подписанный release bundle автоматически не генерируются. Перед передачей проверьте manifest, версии, хеши и подпись файлов.
