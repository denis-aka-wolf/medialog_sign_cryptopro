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

В SigningService/appsettings.json есть раздел SigningService:MedialogDatabase. По умолчанию Enabled=false, поэтому существующая служба продолжает работать без подключения к Медиалогу.

Параметры:
- Enabled: включить адаптер;
- ConnectionStringEnvironmentVariable: имя переменной окружения с connection string, по умолчанию MEDIALOG_SQL_CONNECTION_STRING; используйте её для Windows Integrated Security без пароля;
- ConnectionStringProtectedFilePath: путь к connection string, зашифрованной Windows DPAPI machine scope; используйте для SQL Authentication;
- Schema: схема таблиц, по умолчанию dbo;
- ConnectTimeoutSeconds / CommandTimeoutSeconds: таймауты;
- MaxSnapshotRows: максимальное число строк в каждой таблице; при превышении запрос завершается ошибкой и не отдаёт частичный снимок;
- ProtectionKeyDirectoryPath: каталог ключей ASP.NET Data Protection.

Секрет подключения не хранится в appsettings.json, исходниках или Desktop. Если DPAPI-файл существует, он имеет приоритет над переменной окружения. Предпочтительный вариант, если инфраструктура позволяет, Windows Integrated Security под отдельной доменной service identity. Для SQL Authentication используйте отдельную учётную запись только для чтения и DPAPI-защищённый файл, а не системную переменную окружения.

Пример строки для Windows Integrated Security (замените сервер, экземпляр и базу):

~~~text
Server=SQLHOST\\INSTANCE;Database=MEDIALOG;Integrated Security=true;Encrypt=true;TrustServerCertificate=false;
~~~

Для SQL Authentication создайте защищённый файл от имени администратора, указав фактическую учётную запись службы. Для стандартной установки по умолчанию используется NT SERVICE\\MedialogSign:

~~~powershell
.\\scripts\\set-medialog-sql-connection.ps1
~~~

Если служба работает под другой identity, передайте её через параметр -ServiceAccount.

Скрипт запрашивает connection string как SecureString, шифрует её DPAPI machine scope и ограничивает ACL файла учётной записью службы и локальными администраторами.

Пример SQL Authentication (пароль вводится только в защищённый запрос скрипта):

~~~text
Server=SQLHOST;Database=MEDIALOG;User ID=medialog_reader;Password=<secret>;Encrypt=true;TrustServerCertificate=false;
~~~

Адаптер принудительно включает Encrypt, отключает TrustServerCertificate и задаёт ApplicationIntent=ReadOnly. SQL Server должен предъявлять сертификат, доверенный Windows-службой. Не включайте TrustServerCertificate ради обхода ошибки TLS.

## Права SQL Server

Создайте отдельного пользователя с минимальными правами SELECT только на необходимые таблицы:
- [schema].[MEDECINS]
- [schema].[CRYPTO_DATA]

Адаптер выполняет только SELECT. Команды INSERT, UPDATE, DELETE и DDL отсутствуют. На стороне SQL Server также рекомендуется запретить запись этой учётной записи.

## Персональные данные

SNILS и SYS_SNILS читаются только на сервере и шифруются ASP.NET Data Protection до передачи клиенту. Ключи сохраняются в ProtectionKeyDirectoryPath и защищаются Windows DPAPI machine scope. В SQLite передаются только значения с префиксом enc:v1:. API не предоставляет расшифрование этих значений. Закрытые ключи CryptoPro, PIN и пароли в этот механизм не входят.

## API

Оба маршрута требуют mTLS и роль Admin:
- GET /api/v1/admin/medialog/status — проверить подключение, доступность обеих таблиц и наличие ожидаемых колонок, сообщить сервер/базу/схему;
- GET /api/v1/admin/medialog/snapshot — получить полный снимок врачей и назначенных сертификатов.

Snapshot содержит:
- doctors: MEDECINS_ID, SURNAME_IO, NOM, PRENOM, SPECIALISATION, DATA_ROGDENIQ, зашифрованные SNILS, CRT_ID, CRT_PROVIDER_CODE, CRT_ALG_ID, CRT_STORAGE_CODE;
- certificates: crypto_data_id, certificate, owner, date_to, date_from, все предоставленные KRN-поля, doctor_id, active, fio.

В журнале службы фиксируются только отпечаток администратора, число строк и результат операции. Значения ФИО, СНИЛС, сертификатов и connection string в журнал не записываются.

## Ограничения текущей версии

- По умолчанию используется схема dbo; если в конкретной базе схема иная, задайте SigningService:MedialogDatabase:Schema.
- Предполагаются таблицы MEDECINS и CRYPTO_DATA с перечисленными полями. Различия структуры будут выявлены при тестовом запросе и попадут в серверный журнал как тип ошибки, без раскрытия connection string клиенту.
- API только читает данные. Изменение CRT_ID и записей CRYPTO_DATA пока не реализовано.
- Полный снимок читается двумя последовательными SELECT. Для согласованности на время синхронизации рекомендуется использовать read-only SQL login и согласованный snapshot isolation режим базы; текущая реализация не открывает общую snapshot-транзакцию между двумя запросами.