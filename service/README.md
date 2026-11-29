# Signing Service host

Текущий проект — первый исполняемый каркас долгоживущего Windows Service host. Он не является готовым production-сервисом.

## Текущие функции

- Windows Service hosting через .NET Worker/ASP.NET Core host.
- HTTPS listener с TLS-сертификатом, автоматически выпускаемым первичной Medialog PKI.
- Клиентский сертификат запрашивается на TLS handshake; health endpoint допускает подключение без него, административные endpoint требуют mTLS.
- Certificate Authentication с проверкой TLS-цепочки и последующей авторизацией по постоянному SQLite-реестру клиентов.
- Роли и состояния клиентов хранятся в реестре; приостановленные и отозванные клиенты не допускаются.
- Первоначальный Admin создаётся отдельной локальной утилитой `Medialog.SigningService.AdminBootstrap`: CSR создаётся на машине администратора через Windows CNG, а bootstrap атомарно регистрирует первую Admin identity и её clientAuth-сертификат только при пустом реестре.
- Проверка состояния Native Bridge и перечисление сертификатов через существующий Native Bridge EXE.
- Отдельные JSONL журналы errors, interactions и service по каталогам год/месяц/день.
- Ошибки логируются всегда. Interaction logging имеет отдельный runtime switch.
- Чтение дневных логов доступно только клиентам с ролью Admin.

HTTP API для attached/detached подписания и проверки файлов добавлен как первый вертикальный срез. Публикация отзыва через CRL/OCSP, message-level CMS signing/encryption, operation manager, installer и полноценная административная Flutter-панель ещё не реализованы. Первичный HTTPS CSR enrollment клиентов и выпуск clientAuth TLS-сертификатов подключены к SQLite registry. Произвольный импорт сертификатов и произвольная выдача EKU/SAN через Admin API отсутствуют. Первичный выпуск Root/Issuing CA и TLS-сертификата сервера остаётся bootstrap-прототипом.

## Требования

- Windows x64.
- .NET 10 SDK для сборки.
- CryptoPro CSP и CryptoPro CAdES Runtime x64 для криптографических операций.
- Native Bridge EXE, собранный из каталога native.
- При первом запуске PKI bootstrap создаёт Root CA, Issuing CA и TLS-сертификат в CurrentUser\My учётной записи процесса.
- Для первоначального Admin используйте процедуру [First administrator bootstrap](Medialog.SigningService.AdminBootstrap/README.md). Она не требует заранее заполненных thumbprint allowlists.

## Конфигурация

Файл appsettings.json содержит настройки:

- SigningService:Https:Port — HTTPS порт.
- SigningService:Https:TrustedClientThumbprints и AdminClientThumbprints — временный legacy allowlist fallback для миграции/аварийного восстановления. Первоначальный Admin штатно создаётся отдельной локальной bootstrap-утилитой и авторизуется по SQLite registry.
- SigningService:Registry:DatabasePath — путь к SQLite базе реестра (по умолчанию `%ProgramData%/Medialog/SigningService/data/client-registry.db`).
- SigningService:Pki — параметры первичной генерации Root CA, Issuing CA и серверного TLS-сертификата. В ServerDnsNames обязательно перечислить DNS-имена/IP, по которым клиенты будут подключаться; localhost оставлен только для локального smoke test.
- SigningService:Bridge:ExecutablePath — путь к cryptopro_native_bridge.exe.
- SigningService:Logging:RootPath — каталог логов.

При первом запуске bootstrap создаёт сертификаты и сохраняет их в CurrentUser\\My, а публичные Root/Issuing сертификаты устанавливает в соответствующие хранилища CurrentUser. Пустой bootstrap allowlist не разрешает административный доступ сам по себе. Первоначальный Admin создаётся локальной утилитой из `service/Medialog.SigningService.AdminBootstrap`: она принимает CSR, подписывает его Medialog Issuing CA и атомарно создаёт первую Admin-запись вместе с сертификатом только если реестр пуст. После этого авторизация выполняется по SQLite-реестру. Kestrel запрашивает клиентский сертификат, но допускает health-запрос без сертификата; защищённые admin endpoints требуют mTLS и роль Admin.

## Сборка

Из корня репозитория:

    dotnet restore service/Medialog.SigningService/Medialog.SigningService.csproj
    dotnet build service/Medialog.SigningService/Medialog.SigningService.csproj --configuration Release

Публикация self-contained x64:

    dotnet publish service/Medialog.SigningService/Medialog.SigningService.csproj --configuration Release --runtime win-x64 --self-contained true

## Запуск

Для локальной отладки можно запустить опубликованный EXE из интерактивной консоли Windows. Для установки как службы нужен отдельный installer/скрипт, который задаёт Log On As, права ACL, профиль пользователя, recovery actions и firewall rules. Не передавать пароль учётной записи через открытый скрипт или командную строку.

Служба слушает AnyIP на настроенном порту. TLS health endpoint доступен без клиентского сертификата, все административные endpoint требуют mTLS. До production следует ограничить входящий порт Windows Firewall только доверенными подсетями.



## SQLite client registry

Реестр клиентов реализован на SQLite через пакет `Microsoft.Data.Sqlite` 10.x. Отдельный SQLite Server или Python на целевой машине не требуется: база обслуживается непосредственно Signing Service.

### Файл базы и конфигурация

Путь задаётся параметром:

```json
{
  "SigningService": {
    "Registry": {
      "DatabasePath": "%ProgramData%/Medialog/SigningService/data/client-registry.db"
    }
  }
}
```

Переменные окружения раскрываются службой, путь нормализуется до абсолютного, родительский каталог создаётся при инициализации. По умолчанию база находится в:

`%ProgramData%\Medialog\SigningService\data\client-registry.db`

Процесс службы должен иметь права на создание каталога и файла, чтение, запись и изменение файлов SQLite рядом с базой. В режиме WAL SQLite использует также служебные файлы `-wal` и `-shm`, поэтому нельзя выдавать ACL только на основной файл и запрещать запись в каталог.

### Схема

| Таблица | Содержимое |
|---|---|
| `Clients` | `ClientId`, отображаемое имя, статус, роли JSON, даты создания/изменения и субъект, создавший запись |
| `ClientCertificates` | Thumbprint, ClientId, серийный номер, Subject/Issuer, сроки действия, статус, дата регистрации и сведения об отзыве |
| `RegistryAudit` | Время UTC, actor, action, тип/ID объекта и JSON-детали административного события |

Статусы клиента: `Active`, `Suspended`, `Revoked`. Отзыв клиентской записи терминальный. Статусы сертификата: `Active`, `Revoked`. Допустимые роли: `Client`, `SigningOperator`, `Admin`.

Для `ClientCertificates.ClientId` задан внешний ключ на `Clients.ClientId`. Созданы индексы по статусу клиента, ClientId сертификатов и времени аудита. Ограничения CHECK фиксируют допустимые статусы. Thumbprint сертификата является первичным ключом без учёта регистра.

### Транзакции и режим работы

- Включён режим журналирования SQLite WAL.
- Для каждого соединения включаются `foreign_keys=ON` и `synchronous=FULL`.
- Операции создания клиента/изменения ролей и статуса вместе с записью соответствующего audit event выполняются в одной транзакции.
- Таймстемпы сохраняются в UTC в ISO 8601 round-trip формате.
- Для чтения аудита API ограничивает размер выдачи диапазоном 1–500 записей.

### Авторизация по реестру

После проверки TLS-сертификата и цепочки служба ищет его thumbprint в `ClientCertificates` и связывает с записью `Clients`. Доступ разрешается только при активном статусе клиента, активном статусе сертификата и неистёкшем сертификате. Роли берутся из записи клиента.

Статические `TrustedClientThumbprints` и `AdminClientThumbprints` сохранены как временный legacy fallback для миграции/аварийного восстановления. Первоначальный Admin создаётся локальной утилитой и после регистрации авторизуется по SQLite. Если сертификат найден в реестре, но неактивен, allowlist не может вернуть ему доступ.

### Текущие ограничения и production требования

- Первичный CSR enrollment API регистрирует выданные клиентские сертификаты в `ClientCertificates`. `POST /api/v1/certificates/renew` требует действующий зарегистрированный mTLS-сертификат и CSR нового ключа; новая запись и отзыв предыдущего сертификата фиксируются одной SQLite-транзакцией.
- `GET /api/v1/pki/revocations` публикует подписанный Issuing CA манифест отозванных сертификатов. Клиент должен проверять подпись по заранее доверенному Issuing CA. Это прикладной подписанный feed, а не стандартный DER CRL и не OCSP responder.
- Полноценная смена Root CA/Issuing CA с cross-signing и двухфазным подтверждением доверия клиентами, стандартный CRL/OCSP, автоматическая ротация ключей CA, восстановление активного TLS thumbprint после рестарта и production ACL/installer всё ещё требуют реализации и интеграционных испытаний.
- SQLite не обеспечивает шифрование файла базы данных на диске. Защита конфиденциальности и целостности файла зависит от Windows ACL, защиты диска/тома и безопасности учётной записи службы.
- До production необходимо настроить минимальные NTFS ACL для каталога данных и файлов SQLite, включая WAL/SHM.
- Необходимо определить и проверить процедуру согласованного backup/restore. Для WAL-базы нельзя считать копирование только основного `.db` файла во время работы достаточной резервной копией. Использовать SQLite backup API либо согласованный snapshot после корректной остановки службы.
- Нужны проверенные процедуры восстановления, retention, мониторинга размера и свободного места, а также тесты аварийного завершения и восстановления WAL.
- `RegistryAudit` является журналом событий на уровне приложения, но не защищённым от локального администратора/процесса с правами записи в файл. Для требований неизменяемого аудита потребуется отдельное защищённое хранилище или удалённая система аудита.
- SQLite рассчитан на локальное хранилище одного экземпляра службы. Не размещать файл на сетевой SMB-папке и не открывать одну базу для нескольких серверов без отдельного архитектурного решения.

Локальная проверка на Windows 11/Windows x64: база создана по умолчанию в `%ProgramData%`, `PRAGMA integrity_check` вернул `ok`; обнаружены три таблицы, внешний ключ и ожидаемые индексы. Изолированный C# integration harness: базовые 20/20 и расширенные 34/34 проверки issuer/registry прошли локально 2026-11-29. Текущие тесты enrollment invitations добавлены после этого прогона и ожидают проверки. Это не заменяет тестирование HTTP API, конкурентной нагрузки, backup/restore и production ACL.



### Изолированные integration tests

Тестовый проект service/Medialog.SigningService.RegistryTests использует временную базу в %TEMP% и удаляет её после завершения. Рабочая база из %ProgramData% не открывается.

Запуск из корня репозитория:

    dotnet run --project service/Medialog.SigningService.RegistryTests/Medialog.SigningService.RegistryTests.csproj --configuration Release

Тесты вызывают настоящий ClientRegistryStore, а не подмену SQL-репозиторием. Проверяются схема, создание клиентов, роли, статусы, terminal revoke, сертификатная регистрация/отзыв и аудит. Набор расширяется вместе с реализацией enrollment.

## API первого каркаса

- GET /api/v1/health — health status и публичные отпечатки Medialog Root CA, Issuing CA и TLS-сертификата сервера.
- GET /api/v1/admin/status — identity процесса, HTTPS port и Native Bridge status.
- GET /api/v1/admin/certificates — сертификаты CurrentUser\MY service identity.
- GET /api/v1/admin/logging — текущее состояние logging switches.
- PUT /api/v1/admin/logging — изменить interaction logging до перезапуска службы.
- GET /api/v1/admin/logs/{category}/{yyyy-MM-dd} — чтение дневного журнала.
- GET /api/v1/admin/clients — список клиентов реестра.
- POST /api/v1/admin/clients — создание клиентской записи (без выдачи сертификата).
- PUT /api/v1/admin/clients/{clientId}/status — Active, Suspended или Revoked.
- PUT /api/v1/admin/clients/{clientId}/roles — изменение ролей Client, SigningOperator, Admin.
- GET /api/v1/admin/clients/{clientId}/certificates — список сертификатов клиента.
- GET /api/v1/admin/registry/audit — журнал административных действий реестра.
- POST /api/v1/admin/clients/{clientId}/enrollment-invitations — создать одноразовое приглашение (5..60 минут); сырой токен возвращается только один раз.
- POST /api/v1/enrollment/complete — публичный HTTPS endpoint первичной регистрации по invitation token и PKCS#10 CSR; выдаёт только публичный сертификат и CA chain.\n- POST /api/v1/signatures/detached — multipart/form-data (`document`, `thumbprint`, optional `profile`, `tspUrl`); возвращает detached CAdES артефакт.\n- POST /api/v1/signatures/attached — multipart/form-data (`document`, `thumbprint`, optional `profile`, `tspUrl`); возвращает attached CAdES артефакт.\n- POST /api/v1/signatures/verify/detached — multipart/form-data (`document`, `signature`, optional `profile`); возвращает структурированный результат проверки.\n- POST /api/v1/signatures/verify/attached — multipart/form-data (`signature`, optional `profile`); возвращает структурированный результат проверки.

Все /admin endpoints требуют mTLS и роль Admin. Все /api/v1/signatures endpoints требуют mTLS и роль SigningOperator либо Admin. Первый администратор выпускается локальной bootstrap-утилитой из CSR и регистрируется в SQLite; последующая авторизация, включая первого Admin, выполняется по записи сертификата в реестре. Enrollment endpoint не требует клиентского сертификата, поскольку предназначен для первичного подключения, но требует одноразовый 256-bit invitation token, ограничен 5 запросами в минуту на IP и принимает запросы не более 128 KiB. В SQLite хранится только SHA-256 hash токена; новое приглашение отзывает предыдущее неиспользованное.

## Целевая модель выпуска сертификатов

Сертификаты Medialog Sign выпускает серверная PKI. При первой инициализации сервер создаёт Medialog Root CA и отдельный Issuing CA. Сервер создаёт собственную ключевую пару и CSR локально, затем получает TLS-сертификат, подписанный Medialog CA. Клиентское приложение без CryptoPro генерирует ключевую пару локально через Windows CNG/CryptoAPI и отправляет только CSR. Сервер проверяет enrollment и выпускает клиентский сертификат.

Закрытые ключи CA, сервера и клиентов не передаются по сети. Клиенту выдаются только его публичный сертификат и публичная цепочка CA. Доверие к Root CA устанавливается через независимо проверенный fingerprint/канал. Проверка «сертификат выпущен Medialog» означает проверку цепочки до закреплённого Medialog Root CA, статуса отзыва и серверной записи выпуска.

Первичный серверный bootstrap Root/Issuing CA и TLS-сертификата уже добавлен в код. Это начальная реализация, не production-ready: сейчас Root CA private key хранится в CurrentUser\\My той же identity, что и служба. До production необходимо вынести Root CA private key под отдельную административную/offline identity, ограничить ACL Issuing CA, добавить устойчивый реестр выдачи и CRL/OCSP. Поддержка клиентских алгоритмов, CNG key storage, CSR и TLS interoperability должна быть подтверждена прототипом на Windows. GOST на клиенте не предполагается без отдельной проверки.

## Ограничения безопасности первого каркаса

- Bootstrap thumbprints остаются только временным legacy fallback; первый Admin и остальные клиенты авторизуются через SQLite registry.
- Реестр получает метаданные сертификатов через первичный CSR enrollment; renewal и CRL/OCSP пока отсутствуют.
- SQLite-файл требует отдельной настройки ACL, резервного копирования и восстановления для production.
- Switch interaction logging пока runtime-only и сбрасывается при перезапуске.
- Первичный HTTPS CSR enrollment реализован. Клиентский CNG key adapter, renewal, CRL/OCSP и production trust/ACL ещё не реализованы.
- TLS допускает соединение без клиентского сертификата для health и первичного enrollment endpoint; enrollment защищён одноразовым приглашением, административные endpoint требуют зарегистрированный клиентский сертификат и роль Admin.
- Application-level CMS/CAdES sign-then-encrypt envelope ещё не реализован.
- Signing API принимает файлы только через multipart upload, не принимает клиентские локальные пути, ограничивает каждый файл 32 MiB и использует уникальный временный каталог на операцию. Результаты и временные файлы удаляются после ответа.\n- Signing API является первым вертикальным срезом: нет operation manager, асинхронных задач, idempotency/replay store и отдельной application-level CMS подписи/шифрования. Не считать его завершённым production API.
- TLS server certificate автоматически создаётся PKI bootstrap в CurrentUser\My service identity.
- Для целевого токена требуется отдельная проверка Session 0 и PIN UX.

Не использовать этот каркас для production signing до закрытия acceptance gates в docs/SERVICE_SECURITY_DESIGN.md и docs/ROADMAP.md.

## Автоматический жизненный цикл PKI

В первой серверной итерации включён мониторинг Server TLS: по умолчанию проверка выполняется каждые 6 часов, а перевыпуск начинается за 30 дней до окончания срока. Новый TLS-сертификат подписывается текущим Issuing CA и использует существующий non-exportable CNG key. Kestrel переключает новые TLS handshake на новый сертификат без перезапуска службы. Старый сертификат сохраняется в хранилище для переходного периода.

Состояние и история ротаций сохраняются в `%ProgramData%/Medialog/SigningService/data/pki-lifecycle.json`. Путь, период проверки, порог продления и включение автоматики задаются в `SigningService:Pki:Lifecycle`.

Текущая итерация не выполняет автоматическую замену Issuing CA или Root CA и пока не распространяет подписанные обновления клиентам. Эти операции требуют клиентского механизма проверки манифеста, подтверждения установки новой цепочки и staged renewal клиентских сертификатов. Не отзывать и не удалять старые CA до завершения этих этапов.


## PKI lifecycle и обновление клиентского сертификата

- `POST /api/v1/certificates/renew` принимает `{ "csrPem": "..." }` от уже аутентифицированного клиента. CSR проходит проверку proof-of-possession; subject и extensions назначаются сервером.
- Продление доступно только клиенту с зарегистрированным активным сертификатом. Режим `CertificateOnly` намеренно не поддерживает renewal, так как в нём нет устойчивой registry identity.
- Новый сертификат регистрируется для того же `clientId`, предыдущий сертификат отзывается в той же транзакции. При ошибке транзакции прежний сертификат остаётся активным.
- `GET /api/v1/pki/revocations` возвращает Base64 payload и RSA-SHA256 подпись Issuing CA. Для проверки подписи декодировать `payloadBase64` и `signatureBase64`, затем проверить `VerifyData(payload, signature, SHA256, Pkcs1)` сертификатом Issuing CA, чей thumbprint заранее закреплён в доверенной конфигурации клиента.
- Манифест пока не является RFC 5280 CRL: он не подключён к Windows CryptoAPI revocation checking и не заменяет OCSP. До появления стандартного CRL/OCSP клиенты обязаны периодически получать и проверять этот feed самостоятельно.


## Registry protection and backup

The admin API prevents suspending, revoking, or removing the Admin role from the last active administrator. The operation returns HTTP 409 until another active administrator exists.

An administrator can create a consistent SQLite online backup:

```http
POST /api/v1/admin/registry/backup
```

The service uses SQLite's online backup API, then runs `PRAGMA integrity_check` against the backup before reporting success. The default destination is `%ProgramData%/Medialog/SigningService/backups`; configure it with `SigningService:Registry:BackupDirectoryPath`. Backup files inherit the destination directory's Windows ACL. Configure and verify restrictive ACLs for that directory, copy backups to a separate protected system, and periodically test restore while the service is stopped. This endpoint creates a backup but does not implement automated scheduling, off-host replication, or restore.


## Runtime diagnostics

The admin-only `GET /api/v1/admin/diagnostics` endpoint reports the Windows service identity and session, configured Bridge executable presence, Bridge status probe result, and whether the service identity can read its `CurrentUser\\My` certificate store. It returns HTTP 200 with `status: degraded` when the service is running but the Bridge probe fails, so infrastructure diagnostics remain available while CryptoPro is unavailable. The endpoint reports certificate counts only and does not expose certificate private keys or PINs.
