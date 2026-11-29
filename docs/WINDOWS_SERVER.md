# Windows hosting: Desktop и Server-side

## Единый Signing Service

Desktop и Server-side используют один versioned Signing Service API и одно криптографическое ядро. Отличаются endpoint, host process и security context.

- Desktop: loopback endpoint на рабочей станции.
- Server-side: HTTPS endpoint в доверенной сети.
- Административная Flutter-панель подключается к локальному административному API службы.
- PKI enrollment, mTLS и защита отдельных сообщений описаны в [SERVICE_SECURITY_DESIGN.md](SERVICE_SECURITY_DESIGN.md).

## Server profile: Windows Service

Целевой режим централизованного подписания — Windows Service под явно выбранной Windows domain/local account.

Условия:

1. Администратор выбирает учётную запись, под которой установлены требуемые сертификаты и доступны контейнеры закрытых ключей.
2. Установщик настраивает Log On As, загрузку профиля пользователя, ACL рабочих каталогов и каталогов логов, recovery actions.
3. Служба при запуске проверяет фактическую identity и SID, загруженный профиль, доступность CryptoPro CSP providers, CAdES Runtime и сертификатного хранилища.
4. Хранилище CurrentUser\MY внутри службы должно относиться к service identity.
5. Наличие private-key link не считается доказательством реального доступа к ключу. Нужен контролируемый probe на тестовом сертификате и отдельная проверка при операции.
6. Служба не должна запускаться от LocalSystem по умолчанию.
7. Сетевой endpoint слушает только заданные интерфейсы и использует HTTPS + mTLS, RBAC, allowlist клиентов и защиту от повторов.
8. Ошибки и служебные события пишутся всегда; interaction logging включается отдельным переключателем.

## Собственная PKI Medialog

Signing Service управляет собственной PKI и выпускает сертификаты сервера и зарегистрированных клиентов. При первичной настройке сервер создаёт Medialog Root CA и отдельный Issuing CA для повседневной выдачи. Сервер генерирует собственную ключевую пару и CSR локально; CA подписывает CSR и выдаёт TLS-сертификат сервера.

Клиентское приложение не требует CryptoPro: оно генерирует ключевую пару локально средствами Windows CNG/CryptoAPI и отправляет серверу только CSR. Signing Service проверяет enrollment и выпускает клиентский сертификат, подписанный Medialog CA. Закрытые ключи клиентов и сервера не передаются по сети.

Первичное доверие клиента к Medialog Root CA устанавливается через fingerprint или публичный корневой сертификат, доставленный по независимому доверенному каналу. Получение корневого сертификата по тому же непроверенному соединению не считается установлением доверия. При проверке сертификата проверяются цепочка до закреплённого Root CA, назначение, срок, отзыв и запись выпуска в реестре.

CA private keys защищаются отдельно от обычной учётной записи службы и недоступны Flutter Admin UI. Конкретная схема Windows identity, CNG/CSP provider, ACL, резервного копирования и восстановления должна быть реализована и проверена до production. Клиентские алгоритмы и CSR/TLS совместимость подтверждаются прототипом; поддержку GOST на клиенте не заявлять без фактических тестов.

## SQLite client registry

Signing Service использует встроенную SQLite-базу для локального реестра клиентов, сертификатных metadata и административного аудита. Отдельный SQLite Server, Python или SQLite CLI на Windows Server не требуются. Пакет `Microsoft.Data.Sqlite` поставляется как зависимость приложения.

По умолчанию база располагается в `%ProgramData%\Medialog\SigningService\data\client-registry.db`; путь можно изменить через `SigningService:Registry:DatabasePath`. Учётная запись службы должна иметь Modify на каталог данных: при включённом WAL рядом с базой создаются файлы `-wal` и `-shm`.

До ввода в эксплуатацию необходимо задать NTFS ACL, проверить backup/restore WAL-базы, контролировать свободное место и не размещать файл на SMB/network share. SQLite-файл не зашифрован на диске, а таблица RegistryAudit не является tamper-proof. Подробности и ограничения приведены в [SERVICE_SECURITY_DESIGN.md](SERVICE_SECURITY_DESIGN.md) и [SECURITY.md](SECURITY.md).

## Session 0 и PIN

Windows Service работает в Session 0 и не должна рассчитывать на интерактивные диалоги. Запуск под той же учётной записью, где установлены сертификаты, обеспечивает правильный security context только при корректно загруженном профиле, но не делает PIN UI интерактивным.

Для USB-токенов необходимо отдельно проверить:

- видимость устройства и контейнера для service identity;
- работу CSP и драйвера в Session 0;
- сценарий ввода PIN и кэширования PIN штатными средствами;
- поведение при блокировке токена, извлечении и повторном подключении;
- reboot, RDP disconnect/reconnect и logoff.

Если токен требует интерактивного PIN prompt, применяется отдельный user-session agent/broker. PIN нельзя сохранять в конфигурации, передавать через API, командную строку или логи.

## Desktop profile

Desktop-клиент обращается к loopback endpoint. Если требуется PIN UI, используется пользовательский agent в активной сессии. Локальный endpoint ограничивается loopback, ACL/session token, проверкой Origin/Host и защитой от CSRF/DNS rebinding. Не открывать его на сетевые интерфейсы без отдельной настройки.

## Служебные каталоги и логи

Рекомендуемая структура:

    logs/
      errors/YYYY/MM/DD/errors.jsonl
      interactions/YYYY/MM/DD/interactions.jsonl
      service/YYYY/MM/DD/service.jsonl

Каталог доступен только service identity и администраторам. Нужны дневная ротация, retention, защита от заполнения диска, экспорт диагностического пакета и редактирование чувствительных полей.

## Административная Flutter-панель

Панель показывает состояние службы, CryptoPro CSP/CAdES Runtime, сертификатные хранилища и trust chain; управляет зарегистрированными клиентами, CSR enrollment, renewal/revocation, логированием и диагностикой. Установка root/intermediate сертификатов требует проверки и административного подтверждения. Flutter UI не получает закрытые ключи и не хранит CA private key.

## Приёмочные проверки

- Чистая установка CSP и CAdES Runtime.
- Запуск службы под выбранной identity с загруженным профилем.
- Проверка CurrentUser\MY и доступа к ключевому контейнеру.
- Реальные тесты BES, T и X Long Type 1 на целевом оборудовании.
- PIN UX и Session 0 для каждого типа токена.
- HTTPS/mTLS, authorization, replay protection и блокировка отозванного клиента.
- CSR enrollment, renewal, revoke и key rotation.
- Ошибки, взаимодействия и service logs: дневная структура, ACL, retention, redaction и disk-full behavior.
- Конкурентные операции, cancellation, idempotency, reboot и recovery.
- Одинаковые API contracts для loopback и remote endpoint.

## Целевые ОС

Планируемые системы: Windows 10/11 и Windows Server x64. Поддержка каждой версии подтверждается только после проверки матрицы CSP/CAdES Runtime/драйверов и реальных испытаний.
