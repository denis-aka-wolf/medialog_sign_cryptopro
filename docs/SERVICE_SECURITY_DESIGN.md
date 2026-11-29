# Signing Service: security and deployment design

> Статус: обязательный проектный контракт перед реализацией сетевого сервиса и PKI enrollment. Любой пункт считается завершённым только после реализации и тестирования на Windows.

## 1. Границы продукта

Продукт состоит из четырёх самостоятельных частей:

1. **Crypto Engine** — Native C++ слой CryptoPro CSP/CAdES: сертификаты, подпись, проверка, upgrade, trust evaluation.
2. **Signing Service** — долгоживущий Windows Service с versioned HTTPS API, очередью операций, авторизацией, аудитом и журналированием.
3. **PKI Enrollment** — выпуск, обновление, блокировка и отзыв сертификатов сервера и клиентов.
4. **Administrator UI** — Flutter Windows приложение для локального администрирования службы. UI не является криптографическим хранилищем и не получает закрытые ключи.

Интеграция НетрИки и Medialog не входит в эту поставку. Сначала Signing Service должен быть самостоятельным устанавливаемым продуктом.

## 2. Идентичность Windows Service

- Служба запускается под явно выбранной Windows domain/local account, которой принадлежат сертификаты и ключевые контейнеры, используемые для подписания.
- Установщик настраивает Log On As, права на каталоги, профиль пользователя и recovery actions.
- Служба должна работать с загруженным профилем service identity, чтобы CurrentUser\MY указывал на ожидаемое хранилище.
- Сервис при старте сообщает фактическую identity, SID, состояние профиля, CryptoPro provider availability и доступность CAdES Runtime. Секреты и PIN не выводятся.
- Служба не должна запускаться от LocalSystem по умолчанию и не должна незаметно переключаться на другой security context.
- Доступ к сертификату проверяется реальной криптографической операцией/контролируемым probe, а не только наличием CERT_KEY_PROV_INFO_PROP_ID.
- Windows Service работает в Session 0. Интерактивный PIN prompt не гарантируется. Если токен требует UI, используется отдельный пользовательский agent/broker; обход через сохранение PIN запрещён.

## 3. PKI hierarchy и выпуск сертификатов

### 3.1 Иерархия

Рекомендуемая внутренняя PKI:

- Offline Root CA — корневой ключ не хранится в Signing Service и не используется для повседневной выдачи.
- Issuing CA — промежуточный центр выдачи, защищённый ACL и, по возможности, HSM/защищённым контейнером.
- Server certificates — сертификаты конкретного экземпляра Signing Service.
- Client certificates — отдельные сертификаты зарегистрированных клиентских приложений/инсталляций.
- При необходимости отдельные signing и encryption certificates для каждого участника.

Корневой сертификат и промежуточные сертификаты распространяются как публичные сертификаты. Закрытые ключи CA никогда не экспортируются клиентам.

### 3.2 Генерация ключей

- Сервер генерирует свою ключевую пару локально в целевом CSP/защищённом хранилище и формирует CSR.
- Клиент генерирует собственную ключевую пару локально и формирует CSR.
- Issuing CA проверяет CSR, идентичность и разрешённые шаблоны, после чего подписывает запрос и выдаёт публичный сертификат.
- Закрытый ключ никогда не создаётся на сервере для передачи клиенту и не пересылается через API.
- Приватные ключи не экспортируются в PFX по умолчанию. Экспорт допускается только как отдельная контролируемая процедура с явным подтверждением, шифрованием и аудитом, если это разрешено политикой.
- Повторная выдача означает выпуск нового ключа/CSR и сертификата, а не копирование существующего закрытого ключа.

### 3.3 Назначения сертификатов

Не предполагать, что один сертификат подходит для всех задач. Предусмотреть шаблоны/профили:

| Назначение | Требование |
|---|---|
| TLS server authentication | SAN с DNS/IP именами, EKU serverAuth |
| TLS client authentication | EKU clientAuth, идентификатор зарегистрированного клиента |
| Message signing | Key Usage digitalSignature и разрешённый алгоритм подписи |
| Message encryption | Key Usage/key agreement или key encipherment согласно поддерживаемому CryptoPro алгоритму |

Для ГОСТ могут потребоваться отдельные ключи подписи и обмена/шифрования. Конкретные OID, Key Usage, EKU и совместимость CMS/CryptoPro должны быть подтверждены испытаниями. Не использовать сертификат подписи для шифрования только потому, что он уже установлен.

### 3.4 Enrollment lifecycle

1. Администратор создаёт одноразовое приглашение с коротким сроком действия и ограниченным числом использований.
2. Клиент локально генерирует ключевую пару и CSR.
3. Клиент передаёт CSR по защищённому enrollment endpoint вместе с одноразовым приглашением.
4. Сервер проверяет приглашение, CSR, допустимый шаблон и политику идентичности.
5. Issuing CA выпускает сертификат; клиент получает только публичный сертификат и цепочку.
6. Сервер регистрирует clientId, serial number, thumbprint, срок действия, роли, статус и историю выдачи.
7. Продление выполняется новым CSR. Отзыв меняет статус клиента и публикует revocation evidence согласно выбранной PKI policy.
8. Удалённый клиент не получает права сам себе назначать роли или выпускать сертификаты с произвольными EKU/SAN.

Загрузка произвольного CA-сертификата из панели не должна автоматически делать его доверенным. Перед установкой проверяются тип сертификата, Basic Constraints, Key Usage, цепочка, отпечаток, источник и административное подтверждение. Установка в Trusted Root может требовать повышенных прав Windows.

## 4. Защита соединения и сообщений

### 4.1 Transport security

- Все сетевые соединения используют HTTPS с TLS 1.2+ (предпочтительно TLS 1.3, если совместим стек).
- Remote API требует mTLS: клиент предъявляет зарегистрированный client certificate, сервер предъявляет server certificate.
- Проверяются цепочка, срок действия, EKU, отзыв и статус регистрации клиента.
- Разрешённые TLS версии и cipher suites задаются политикой и тестируются с целевыми Windows/CryptoPro версиями.
- HTTP без TLS разрешён только для loopback административного/desktop сценария при отдельной защите доступа; удалённый интерфейс без TLS запрещён.

### 4.2 Application message protection

Для каждого прикладного сообщения, которое требует end-to-end защиты:

1. Сформировать канонический payload с protocolVersion, messageId, requestId, createdAt, expiresAt, senderId, recipientId, keyId и данными операции.
2. Подписать payload закрытым ключом отправителя через согласованный CMS/CAdES SignedData профиль.
3. Зашифровать подписанный контейнер на публичный encryption certificate получателя (CMS EnvelopedData / согласованный CryptoPro GOST профиль).
4. Получатель расшифровывает контейнер своим закрытым ключом, проверяет подпись по зарегистрированному сертификату отправителя и проверяет срок, адресата, nonce/messageId и anti-replay policy.
5. Ответ строится симметрично: сервер подписывает своим ключом и шифрует на encryption certificate клиента.

mTLS остаётся обязательным и не заменяется прикладной подписью/шифрованием. Прикладная защита добавляет криптографическую защиту отдельных сообщений и сохраняет проверяемость после завершения TLS-сессии.

Не путать CAdES-подписание документов с envelope для API-сообщений. Формат, алгоритмы, порядок sign-then-encrypt, сериализация и совместимость с CryptoPro должны быть отдельным протоколом с тестовыми vectors. Не реализовывать собственную криптографию или самодельный формат контейнера.

### 4.3 Anti-replay и authorization

- Каждое сообщение имеет уникальный messageId и ограниченное окно времени.
- Повторно поступившие messageId отклоняются; для операций подписания дополнительно действует idempotency key.
- Авторизация выполняется по clientId, ролям, разрешённым сертификатам, профилям CAdES и типам операций.
- Enrollment, управление CA, установка корневых сертификатов и изменение security settings доступны только администратору.
- Смена/отзыв сертификата немедленно блокирует дальнейшие операции по старому сертификату после обновления состояния доверия.

## 5. API и операции

Минимальные группы endpoint:

- /api/v1/health — состояние службы и компонентов без раскрытия секретов.
- /api/v1/certificates — сертификаты, доступные Signing Service identity.
- /api/v1/operations — создание операции, получение статуса/результата, отмена.
- /api/v1/verify — проверка подписи и VerificationReport.
- /api/v1/enrollment/* — CSR enrollment, выдача, renewal и revocation с отдельной авторизацией.
- /api/v1/admin/clients — регистрация, блокировка, роли, сертификаты клиентов.
- /api/v1/admin/logging — переключатели режимов логирования.
- /api/v1/admin/trust — диагностика и управляемая установка trust anchors/intermediates.

Все операции имеют operationId, correlationId, clientId, status, timestamps и безопасный audit outcome. Документы передаются потоково или через временное хранилище с ACL; произвольные локальные пути клиента не принимаются сетевым API.

## 6. Logging и audit

Структура каталога по локальному времени сервера:

    logs/
      errors/YYYY/MM/DD/errors.jsonl
      interactions/YYYY/MM/DD/interactions.jsonl
      service/YYYY/MM/DD/service.jsonl

- errors — исключения, коды CryptoPro/Win32/HTTP, stack/context, operationId и диагностические поля.
- interactions — запросы/ответы, clientId, endpoint, operationId, длительность, результат и размеры/хеши payload; тело документов и секреты не сохраняются.
- service — старт/остановка, health transitions, конфигурация без секретов, recovery и фоновые задачи.
- Ошибки логируются всегда. Interaction logging и расширенная диагностика включаются раздельными переключателями в admin UI.
- Запись логов не должна блокировать криптографическую операцию; используется ограниченная очередь с поведением при переполнении.
- ACL каталога ограничивает чтение учётной записью службы и администраторами.
- Предусмотреть retention, ротацию, защиту от заполнения диска и экспорт диагностического пакета.
- Запрещено логировать PIN, private key material, токены доступа, одноразовые enrollment secrets, полные документы, decrypted message bodies и пароли.
- Audit событий управления сертификатами и клиентами сохраняется независимо от выключателя подробного interaction logging.

## 7. Administrator Flutter UI

Панель подключается к локальному административному API службы с повышенной авторизацией. Минимальные разделы:

1. **Dashboard:** состояние Windows Service, uptime, версия, порт, TLS, время последнего health check.
2. **CryptoPro:** наличие CSP, providers, CAdES Runtime, SDK/runtime versions, доступность сертификатного хранилища и фактический probe ключа.
3. **Installation help:** официальные ссылки CryptoPro CSP/SDK/Runtime, краткая инструкция, проверка prerequisites. Не встраивать и не распространять проприетарные дистрибутивы без разрешения правообладателя.
4. **Trust store:** root/intermediate inventory, сроки, chain status, CRL/OCSP status, загрузка сертификата, проверка и установка с подтверждением.
5. **Clients:** clientId, владелец/описание, роли, статус, последний запрос, сертификаты, serial/thumbprint, expiry, revoke/disable.
6. **Server identity:** server certificate, chain, expiry, renewal/CSR workflow.
7. **Client certificates:** просмотр, продление, отзыв и повторная выдача через CSR.
8. **Logs:** фильтр по дате/уровню/operationId/clientId, просмотр error и interaction logs, экспорт.
9. **Settings:** отдельные switches для error diagnostics (всегда включены критические ошибки) и interaction logging; retention, bind address/port, TLS policy и concurrency limits.
10. **Installation guide:** запуск/остановка службы, учётная запись Log On As, права CurrentUser store, CSP/CAdES Runtime, Session 0 и PIN ограничения.

Flutter UI не хранит CA private key и не получает private keys клиентов/сервера.

## 8. Acceptance gates

Нельзя объявлять продукт завершённым, пока не выполнено всё перечисленное:

- CAdES-BES/T/X Long Type 1: attached/detached sign, verify, upgrade и независимая проверка.
- Trust: chain, validity, CRL/OCSP, TSA, revoked/expired/untrusted cases и раздельный VerificationReport.
- Bridge: malformed input, Unicode paths, limits, cancellation, timeout, token removal, concurrency, atomic writes и resource cleanup.
- Windows Service: установка, запуск под заданной identity, загруженный профиль, reboot/recovery, Session 0 и доступ к реальным ключам.
- Network: HTTPS/mTLS, authorization, replay protection, idempotency, network failures и concurrency.
- PKI: CSR issuance, renewal, revoke, trust distribution, client disable и key rotation.
- Message security: sign/encrypt/decrypt/verify для запросов и ответов, tampering, wrong recipient, expired message, replay и key rollover.
- Logging: дневная структура каталогов, раздельные error/interaction/service logs, toggles, ACL, retention, redaction и disk-full behavior.
- Admin UI: все перечисленные экраны работают через API и покрыты тестами.
- CI, installer, upgrade/uninstall, compatibility matrix, security review, operational runbook и release acceptance report.

Реальные CryptoPro/TSP/OCSP и Windows Service тесты должны выполняться на целевой Windows-машине с установленными CSP, CAdES Runtime и подходящими тестовыми сертификатами. Наличие исходников или успешной CI-компиляции не заменяет эти проверки.
