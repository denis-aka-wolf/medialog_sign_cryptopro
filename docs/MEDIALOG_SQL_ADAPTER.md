# Интеграция Signing Service с MS SQL Медиалога

## Архитектура

Desktop-клиент не подключается к MS SQL напрямую. Он вызывает административный API Signing Service по HTTPS/mTLS. Signing Service читает MEDECINS и CRYPTO_DATA отдельной read-only учётной записью SQL Server и возвращает нормализованный снимок.

~~~text
MEDIALOG N3 Desktop
    │ HTTPS + mTLS, роль Admin
    ▼
Medialog Signing Service
    │ SQL Server connection (read-only)
    ▼
MS SQL Медиалога
    ├── MEDECINS
    └── CRYPTO_DATA
~~~

## Настройка на сервере

В `SigningService/appsettings.json` есть раздел `SigningService:MedialogDatabase`. По умолчанию `Enabled=false`, поэтому существующая служба продолжает работать без подключения к Медиалогу.

Параметры подключения:

| Поле | Назначение | Пример |
|---|---|---|
| Enabled | Включить SQL-адаптер | `true` |
| Server | DNS-имя или IP SQL Server, без `\INSTANCE` и без порта | `sql01.medialog.local` |
| Port | TCP-порт SQL Server | `1433` |
| Database | Имя базы | `MEDIALOG` |
| Schema | Схема таблиц | `dbo` |
| AuthenticationMode | `WindowsIntegrated` или `SqlServer` | `WindowsIntegrated` |
| Username | SQL login, только для `SqlServer` | `medialog_reader` |
| PasswordProtectedFilePath | DPAPI-файл пароля, только для `SqlServer` | `%ProgramData%/Medialog/SigningService/data/medialog-sql.password` |
| ConnectTimeoutSeconds | Таймаут установки SQL-соединения | `15` |
| CommandTimeoutSeconds | Таймаут SQL-команд | `60` |
| MaxSnapshotRows | Максимум строк в каждой таблице | `50000` |
| ProtectionKeyDirectoryPath | Каталог ключей ASP.NET Data Protection для шифрования СНИЛС | `%ProgramData%/Medialog/SigningService/data/protection-keys` |

Подключение всегда выполняется по TCP: `tcp:<Server>,<Port>`. SQL Browser и автоматическое разрешение именованных экземпляров не используются. Для экземпляра SQL Server укажите его фактический TCP-порт. Это исключает неоднозначность с SQL Browser и упрощает диагностику сетевого доступа.

### Вариант 1. Windows Integrated Security

Рекомендуемый вариант, если SQL Server и Signing Service находятся в доменной инфраструктуре.

1. Запустите службу Signing Service под отдельной доменной service identity.
2. Создайте для этой identity пользователя SQL Server.
3. Выдайте только `SELECT` на `[schema].[MEDECINS]` и `[schema].[CRYPTO_DATA]`.
4. В `appsettings.json` задайте `AuthenticationMode: WindowsIntegrated`, сервер, порт и базу.
5. Перезапустите службу.

Desktop-клиент не передаёт Windows-учётные данные. SQL Server видит только service identity самого Signing Service. Если служба работает под `NT SERVICE\MedialogSign`, проверьте, что эта identity действительно может аутентифицироваться на удалённом SQL Server; для удалённого доменного SQL обычно требуется доменная учётная запись службы.

### Вариант 2. SQL Server Authentication

Создайте отдельный SQL login с минимальными правами чтения. В `appsettings.json` задайте:

- `AuthenticationMode`: `SqlServer`;
- `Username`: имя SQL login;
- `PasswordProtectedFilePath`: путь к DPAPI-файлу пароля.

Затем запустите на сервере из каталога репозитория:

~~~powershell
.\scripts\set-medialog-sql-connection.ps1
~~~

Скрипт запросит пароль как `SecureString`, зашифрует его Windows DPAPI с областью `LocalMachine` и ограничит ACL файла учётной записью службы, SYSTEM и локальными администраторами. Сам пароль и connection string не записываются в `appsettings.json`, переменные окружения или Desktop.

Если служба работает под другой identity, передайте её через параметр `-ServiceAccount`:

~~~powershell
.\scripts\set-medialog-sql-connection.ps1 -ServiceAccount "DOMAIN\MedialogSigningSvc"
~~~

Скрипт создаёт только защищённый файл пароля. Адрес сервера, порт, имя базы, SQL login и режим аутентификации задаются отдельно в конфигурации службы.

### TLS и параметры безопасности

Адаптер принудительно задаёт:

- `Encrypt=true`;
- `TrustServerCertificate=false`;
- `PersistSecurityInfo=false`;
- `ApplicationIntent=ReadOnly`.

Сертификат SQL Server должен быть доверенным для Windows-службы и соответствовать имени сервера в поле `Server`. Не включайте `TrustServerCertificate` для обхода ошибки TLS. Не используйте IP-адрес, если сертификат SQL Server выпущен только на DNS-имя, либо обеспечьте корректное имя в сертификате и DNS.

Сетевой экран должен разрешать исходящее TCP-соединение от сервера Signing Service к указанному `Server:Port`. Укажите фиксированный TCP-порт экземпляра SQL Server; не полагайтесь на динамический порт или SQL Browser.

## Права SQL Server

Создайте отдельного пользователя с минимальными правами SELECT только на необходимые таблицы:
- [schema].[MEDECINS]
- [schema].[CRYPTO_DATA]

Адаптер выполняет только SELECT. Команды INSERT, UPDATE, DELETE и DDL отсутствуют. На стороне SQL Server также рекомендуется запретить запись этой учётной записи.

## Персональные данные

SNILS и SYS_SNILS читаются только на сервере и шифруются ASP.NET Data Protection до передачи клиенту. Ключи сохраняются в ProtectionKeyDirectoryPath и защищаются Windows DPAPI machine scope. В SQLite передаются только значения с префиксом enc:v1:. API не предоставляет расшифрование этих значений. Закрытые ключи CryptoPro, PIN и пароли в этот механизм не входят.

## API

Оба маршрута требуют mTLS и роль Admin:
- GET /api/v1/admin/medialog/status — отдельно проверить TCP Server:Port, SQL-аутентификацию и наличие ожидаемых колонок; вернуть connected, tcpReachable, server, port, database, schema, authenticationMode и безопасную диагностическую строку. При завершённой сетевой проверке HTTP 200 возвращается и при недоступном TCP, и при ошибке SQL: смотрите tcpReachable, connected, sqlErrorNumber и diagnostic. HTTP 503 означает отключённый адаптер или некорректную серверную конфигурацию;
- GET /api/v1/admin/medialog/snapshot — получить полный снимок врачей и назначенных сертификатов.

Snapshot содержит:
- doctors: MEDECINS_ID, SURNAME_IO, NOM, PRENOM, SPECIALISATION, DATA_ROGDENIQ, зашифрованные SNILS, CRT_ID, CRT_PROVIDER_CODE, CRT_ALG_ID, CRT_STORAGE_CODE;
- certificates: crypto_data_id, certificate, owner, date_to, date_from, все предоставленные KRN-поля, doctor_id, active, fio.

В журнале службы фиксируются отпечаток администратора, число строк и безопасные диагностические поля подключения (узел, порт, база, режим аутентификации, код SQL-ошибки). Значения ФИО, СНИЛС, сертификатов и пароль SQL в журнал не записываются.

## Ограничения текущей версии

- По умолчанию используется схема dbo; если в конкретной базе схема иная, задайте SigningService:MedialogDatabase:Schema.
- Предполагаются таблицы MEDECINS и CRYPTO_DATA с перечисленными полями. Различия структуры будут выявлены при тестовом запросе и попадут в серверный журнал как тип ошибки, без раскрытия пароля клиенту.
- API только читает данные. Изменение CRT_ID и записей CRYPTO_DATA пока не реализовано.
- Полный снимок читается двумя последовательными SELECT. Для согласованности на время синхронизации рекомендуется использовать read-only SQL login и согласованный snapshot isolation режим базы; текущая реализация не открывает общую snapshot-транзакцию между двумя запросами.