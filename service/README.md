# Signing Service host

Текущий проект — первый исполняемый каркас долгоживущего Windows Service host. Он не является готовым production-сервисом.

## Текущие функции

- Windows Service hosting через .NET Worker/ASP.NET Core host.
- HTTPS listener с TLS-сертификатом, автоматически выпускаемым первичной Medialog PKI.
- Клиентский сертификат запрашивается на TLS handshake; health endpoint допускает подключение без него, административные endpoint требуют mTLS.
- Certificate Authentication с проверкой цепочки и allowlist thumbprints.
- Разделение обычного доверенного клиента и администратора по thumbprint allowlists.
- Проверка состояния Native Bridge и перечисление сертификатов через существующий Native Bridge EXE.
- Отдельные JSONL журналы errors, interactions и service по каталогам год/месяц/день.
- Ошибки логируются всегда. Interaction logging имеет отдельный runtime switch.
- Чтение дневных логов доступно только клиентам с ролью Admin.

Подписывание документов через HTTP, проверка документов, CSR enrollment клиентов, client registry, отзыв сертификатов, message-level CMS signing/encryption, installer и полноценная административная Flutter-панель ещё не реализованы. Первичный выпуск Root/Issuing CA и TLS-сертификата сервера реализован как bootstrap-прототип.

## Требования

- Windows x64.
- .NET 10 SDK для сборки.
- CryptoPro CSP и CryptoPro CAdES Runtime x64 для криптографических операций.
- Native Bridge EXE, собранный из каталога native.
- При первом запуске PKI bootstrap создаёт Root CA, Issuing CA и TLS-сертификат в CurrentUser\My учётной записи процесса.
- Для административного доступа пока требуется клиентский сертификат, доверенный локальной Medialog CA, и его thumbprint в allowlist.

## Конфигурация

Файл appsettings.json содержит настройки:

- SigningService:Https:Port — HTTPS порт.
- SigningService:Https:TrustedClientThumbprints — allowlist зарегистрированных клиентов (временный механизм до внедрения persistent registry).
- SigningService:Https:AdminClientThumbprints — allowlist администраторов; эти thumbprints должны также присутствовать в TrustedClientThumbprints.
- SigningService:Pki — параметры первичной генерации Root CA, Issuing CA и серверного TLS-сертификата. В ServerDnsNames обязательно перечислить DNS-имена/IP, по которым клиенты будут подключаться; localhost оставлен только для локального smoke test.
- SigningService:Bridge:ExecutablePath — путь к cryptopro_native_bridge.exe.
- SigningService:Logging:RootPath — каталог логов.

При первом запуске bootstrap создаёт сертификаты и сохраняет их в CurrentUser\\My, а публичные Root/Issuing сертификаты устанавливает в соответствующие хранилища CurrentUser. Пустой allowlist не разрешает административный доступ. Kestrel запрашивает клиентский сертификат, но допускает health-запрос без сертификата; защищённые admin endpoints требуют mTLS и роль Admin.

## Сборка

Из корня репозитория:

    dotnet restore service/Medialog.SigningService/Medialog.SigningService.csproj
    dotnet build service/Medialog.SigningService/Medialog.SigningService.csproj --configuration Release

Публикация self-contained x64:

    dotnet publish service/Medialog.SigningService/Medialog.SigningService.csproj --configuration Release --runtime win-x64 --self-contained true

## Запуск

Для локальной отладки можно запустить опубликованный EXE из интерактивной консоли Windows. Для установки как службы нужен отдельный installer/скрипт, который задаёт Log On As, права ACL, профиль пользователя, recovery actions и firewall rules. Не передавать пароль учётной записи через открытый скрипт или командную строку.

Служба слушает AnyIP на настроенном порту. TLS health endpoint доступен без клиентского сертификата, все административные endpoint требуют mTLS. До production следует ограничить входящий порт Windows Firewall только доверенными подсетями.

## API первого каркаса

- GET /api/v1/health — health status и публичные отпечатки Medialog Root CA, Issuing CA и TLS-сертификата сервера.
- GET /api/v1/admin/status — identity процесса, HTTPS port и Native Bridge status.
- GET /api/v1/admin/certificates — сертификаты CurrentUser\MY service identity.
- GET /api/v1/admin/logging — текущее состояние logging switches.
- PUT /api/v1/admin/logging — изменить interaction logging до перезапуска службы.
- GET /api/v1/admin/logs/{category}/{yyyy-MM-dd} — чтение дневного журнала.

Все /admin endpoints требуют клиентский сертификат из allowlist и роль Admin.

## Целевая модель выпуска сертификатов

Сертификаты Medialog Sign выпускает серверная PKI. При первой инициализации сервер создаёт Medialog Root CA и отдельный Issuing CA. Сервер создаёт собственную ключевую пару и CSR локально, затем получает TLS-сертификат, подписанный Medialog CA. Клиентское приложение без CryptoPro генерирует ключевую пару локально через Windows CNG/CryptoAPI и отправляет только CSR. Сервер проверяет enrollment и выпускает клиентский сертификат.

Закрытые ключи CA, сервера и клиентов не передаются по сети. Клиенту выдаются только его публичный сертификат и публичная цепочка CA. Доверие к Root CA устанавливается через независимо проверенный fingerprint/канал. Проверка «сертификат выпущен Medialog» означает проверку цепочки до закреплённого Medialog Root CA, статуса отзыва и серверной записи выпуска.

Первичный серверный bootstrap Root/Issuing CA и TLS-сертификата уже добавлен в код. Это начальная реализация, не production-ready: сейчас Root CA private key хранится в CurrentUser\\My той же identity, что и служба. До production необходимо вынести Root CA private key под отдельную административную/offline identity, ограничить ACL Issuing CA, добавить устойчивый реестр выдачи и CRL/OCSP. Поддержка клиентских алгоритмов, CNG key storage, CSR и TLS interoperability должна быть подтверждена прототипом на Windows. GOST на клиенте не предполагается без отдельной проверки.

## Ограничения безопасности первого каркаса

- Список trusted/admin thumbprints пока задаётся конфигурацией, а не persistent PKI client registry.
- Switch interaction logging пока runtime-only и сбрасывается при перезапуске.
- Enrollment listener и CSR issuance ещё не реализованы.
- TLS допускает соединение без клиентского сертификата только для публичного health endpoint; административные endpoint требуют сертификат, allowlist и роль Admin.
- Application-level CMS/CAdES sign-then-encrypt envelope ещё не реализован.
- API пока не принимает документы и не выполняет операции подписания через HTTP.
- TLS server certificate автоматически создаётся PKI bootstrap в CurrentUser\My service identity.
- Для целевого токена требуется отдельная проверка Session 0 и PIN UX.

Не использовать этот каркас для production signing до закрытия acceptance gates в docs/SERVICE_SECURITY_DESIGN.md и docs/ROADMAP.md.
