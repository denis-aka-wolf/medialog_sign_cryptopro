# Служба подписания: безопасность и проектирование развёртывания

> Статус: обязательный проектный контракт перед реализацией сетевого сервиса и PKI enrollment. Любой пункт считается завершённым только после реализации и тестирования на Windows.

## 1. Границы продукта

Продукт состоит из четырёх самостоятельных частей:

1. **Crypto Engine** — Native C++ слой CryptoPro CSP/CAdES: сертификаты, подпись, проверка, upgrade, trust evaluation.
2. **Служба подписания** — долгоживущая служба Windows с версионируемым HTTPS API, очередью операций, авторизацией, аудитом и журналированием.
3. **PKI Enrollment** — выпуск, обновление, блокировка и отзыв сертификатов сервера и клиентов.
4. **Administrator UI** — Flutter Windows приложение для локального администрирования службы. UI не является криптографическим хранилищем и не получает закрытые ключи.

Интеграция НетрИки и Medialog не входит в эту поставку. Сначала служба подписания должна стать самостоятельным устанавливаемым продуктом.

## 2. Идентичность Windows Service

- Служба запускается под явно выбранной Windows domain/local account, которой принадлежат сертификаты и ключевые контейнеры, используемые для подписания.
- Установщик настраивает Log On As, права на каталоги, профиль пользователя и recovery actions.
- Служба должна работать с загруженным профилем service identity, чтобы CurrentUser\MY указывал на ожидаемое хранилище.
- Сервис при старте сообщает фактическую identity, SID, состояние профиля, CryptoPro provider availability и доступность CAdES Runtime. Секреты и PIN не выводятся.
- Служба не должна запускаться от LocalSystem по умолчанию и не должна незаметно переключаться на другой security context.
- Доступ к сертификату проверяется реальной криптографической операцией/контролируемым probe, а не только наличием CERT_KEY_PROV_INFO_PROP_ID.
- Windows Service работает в Session 0. Интерактивный PIN prompt не гарантируется. Если токен требует UI, используется отдельный пользовательский agent/broker; обход через сохранение PIN запрещён.

## 3. PKI hierarchy и выпуск сертификатов

### 3.0 Первоначальная административная identity

Первый администратор создаётся только локальной утилитой `Medialog.SigningService.AdminBootstrap`, а не через HTTP API. Администратор генерирует неэкспортируемый ключ RSA 3072 в Windows CNG на собственной машине и передаёт серверу только PKCS#10 CSR. Утилита запускается от имени учётной записи Windows, имеющей доступ к закрытому ключу Medialog Issuing CA и реестру SQLite, выпускает сертификат только для клиентской аутентификации и одной транзакцией создаёт первую запись Admin и запись сертификата. Операция разрешена только при пустой таблице `Clients`; повторная первоначальная регистрация после появления любой клиентской записи запрещена. Утилита возвращает только публичные сертификаты DER. На компьютере администратора Root CA устанавливается в доверенные только после независимой проверки отпечатка, затем выданный сертификат связывается с локальным ключом CNG командой `certreq -accept -user`. Подробная процедура находится в `service/Medialog.SigningService.AdminBootstrap/README.md`.


### 3.1 Иерархия и ответственность за выпуск

**Целевая модель: Medialog Signing Service управляет собственной PKI и выпускает сертификаты сервера и зарегистрированных клиентов.** Сертификаты, созданные сторонними центрами или вручную вне этой PKI, не принимаются как удостоверение участника Medialog Sign.

- При первоначальной инициализации сервер создаёт Medialog Root CA: ключевую пару CA и самоподписанный корневой сертификат.
- Закрытый ключ Root CA остаётся под контролем серверной инфраструктуры, не передаётся клиентам и недоступен Flutter Admin UI. Доступ к нему ограничивается отдельной Windows identity/ACL и криптографическим хранилищем. Предусмотреть защищённую резервную копию и процедуру восстановления.
- Для повседневной выдачи рекомендуется отдельный Issuing CA, сертификат которого подписан Root CA. Его ключ используется сервисом выдачи; Root CA используется только для подписи/обновления Issuing CA и операций жизненного цикла корня.
- Сервер генерирует собственную ключевую пару и получает TLS-сертификат, подписанный УЦ Medialog.
- Каждый клиент получает отдельный сертификат, подписанный Medialog CA. Сертификат привязывается к постоянному clientId и записи регистрации.
- Клиентам передаются только публичные сертификаты Root/Intermediate и их собственные публичные сертификаты. Закрытые ключи УЦ и участников никогда не экспортируются клиентам.\n- Регистрация по CSR является единственным поддерживаемым режимом. Генерация или экспорт закрытого ключа клиента на сервере запрещены. Это намеренное ограничение безопасности.
- Сертификат считается выпущенным Medialog только после проверки подписи цепочки до закреплённого Medialog Root CA, а также статуса и записи выпуска в серверном реестре.

Сервер является единственной точкой выпуска и учёта сертификатов в штатном режиме. Если в будущем потребуется внешняя/иерархическая CA, это отдельное архитектурное изменение с обновлением политики доверия и тестов.

### 3.2 Генерация ключей и CSR\n\nПараметры сроков сертификатов задаются в `SigningService:Pki`: Root CA по умолчанию 10 950 дней, Issuing CA 7 300 дней, Server TLS 730 дней (допустимо 30..10 950), клиентский сертификат 365 дней (допустимо 30..397). Срок дочернего сертификата не может превышать срок Issuing CA.

- При первой инициализации сервер локально генерирует ключевую пару Root CA и отдельную ключевую пару сервера. Закрытые ключи создаются непосредственно в защищённом Windows key store/CNG или поддерживаемом CSP и не покидают соответствующую машину.
- Сервер формирует CSR для своего TLS-сертификата. Medialog CA проверяет шаблон и подписывает CSR, выдавая серверный сертификат.
- Клиент без CryptoPro локально генерирует собственную ключевую пару средствами Windows CNG/CryptoAPI через проверенный Windows native adapter из Flutter/Dart и формирует CSR. Конкретный API, формат CSR, алгоритм и совместимость с TLS должны быть подтверждены отдельным прототипом на целевых Windows.
- Клиент отправляет только CSR, идентификатор установки и данные enrollment. Сервер проверяет приглашение/авторизацию, CSR и разрешённый профиль, после чего подписывает запрос и возвращает публичный сертификат и цепочку.
- Закрытый ключ клиента никогда не создаётся сервером, не передаётся серверу и не экспортируется в PFX. Аналогично сервер не передаёт свой закрытый ключ.
- Нельзя считать, что обычная файловая генерация PEM/PFX обеспечивает защищённое хранение. Для клиента требуется CNG key storage с неэкспортируемым ключом, если выбранный алгоритм и TLS-стек это поддерживают.
- Повторная выдача выполняется по новому CSR. Политика должна определять, сохраняется ли прежняя ключевая пара или создаётся новая; предпочтителен новый ключ при плановом перевыпуске и обязательная ротация при компрометации.
- Нельзя обещать GOST на клиенте до подтверждения доступного CNG provider и совместимости Flutter/Dart TLS и CSR реализации. CryptoPro на клиенте не устанавливается.

### 3.2.2 Первичный профиль клиентского TLS CSR

Для первого проверяемого enrollment-профиля зафиксированы следующие ограничения:

- PKCS#10 CSR передаётся в PEM и проверяется стандартным .NET API CertificateRequest.LoadSigningRequestPem с обязательной проверкой proof-of-possession подписи. CSR без корректной подписи отклоняется.
- Принимается только открытый ключ RSA размером 3072–4096 бит. GOST и ECDSA в первом профиле не поддерживаются. Это ограничение относится к TLS-идентичности клиента и не меняет профиль подписания документов CryptoPro/GOST на сервере.
- Subject, SAN, Basic Constraints, Key Usage и EKU из CSR не копируются. Служба формирует subject из зарегистрированного clientId и сама задаёт расширения сертификата.
- Выпускаемый сертификат является leaf-сертификатом, не CA: Basic Constraints CA=false, Key Usage только DigitalSignature, EKU только clientAuth. Срок действия ограничен 30..397 днями.
- Сертификат подписывается RSA/SHA-256 ключом Medialog Issuing CA и проверяется по цепочке до настроенного Medialog Root CA с application policy clientAuth.
- Сервер получает только CSR и возвращает публичный сертификат. Закрытый ключ клиента не передаётся. Проверка CSR доказывает владение соответствующим закрытым ключом, но сама по себе не доказывает, что ключ создан в CNG или является неэкспортируемым. Это обязанность клиентского адаптера Windows и предмет отдельного приёмочного испытания.
- Этот сертификат предназначен только для mTLS client authentication. Он не является сертификатом CMS-подписи или шифрования сообщений. Для этих назначений потребуются отдельные шаблоны, ключи и тесты совместимости.

ClientCertificateIssuer реализует проверку и выпуск сертификатов этого ограниченного профиля. Это базовый механизм выпуска сертификатов, а не завершённый процесс регистрации: одноразовые приглашения, методы API, ограничение частоты запросов, продление и полноценный отзыв/CRL ещё должны быть реализованы и проверены до включения функции в выпуск.

### 3.2.1 Ограничения первой реализации

Первая реализация PKI bootstrap создаёт Root CA, Issuing CA и серверный TLS-сертификат в CurrentUser\\My учётной записи процесса, используя Windows CNG с неэкспортируемыми RSA-ключами. Это позволяет проверить выпуск и цепочку на целевой Windows-машине, но **не является конечной production-моделью защиты Root CA**: служба временно имеет доступ к ключу Root CA.

До production необходимо:
- вынести закрытый ключ Root CA в автономное хранилище или под отдельную административную учётную запись;
- ограничить доступ службы только закрытым ключом Issuing CA;
- настроить ACL хранилища ключей CNG и проверить их от имени фактической учётной записи службы;
- реализовать безопасную резервную копию/восстановление CA;
- реализовать persistent issuance registry, renewal и revocation;
- проверить, что найденные сертификаты принадлежат именно Medialog PKI, а не выбраны только по совпадающему Subject;
- проверить построение и передачу полной TLS chain клиентам.

Первая реализация не должна считаться завершением PKI acceptance gate и не допускается к production до выполнения этих требований.

Текущая реализация bootstrap дополнительно выполняет fail-closed проверку найденных и только что выпущенных сертификатов:

- Subject должен точно соответствовать конфигурации; несколько сертификатов с одинаковым ожидаемым Subject считаются неоднозначностью и останавливают запуск.
- Root CA должен быть self-issued и строить одноэлементную цепочку в CustomRootTrust.
- Issuing CA должен строить точную цепочку Issuing CA → ожидаемый Root CA; TLS leaf должен строить TLS leaf → ожидаемый Issuing CA → ожидаемый Root CA.
- Для всех трёх ролей проверяются SHA-256 with RSA, размер RSA-ключа, Basic Constraints, Key Usage, наличие закрытого ключа, Microsoft Software KSP, ожидаемое имя CNG key и запрет экспорта ключа.
- Для TLS leaf дополнительно проверяются serverAuth EKU и точное соответствие набора DNS/IP SAN конфигурации ServerDnsNames.
- Ошибка открытия уже существующего CNG key не трактуется как отсутствие ключа. Создание ключа разрешено только когда CngKey.Exists возвращает false; несовместимый или просроченный сертификат не заменяется автоматически.
- Проверка цепочки использует CustomRootTrust с конкретным Root CA и отключённой сетевой загрузкой сертификатов. Revocation пока не реализован и проверка отзыва в этом bootstrap не выполняется.

Эти проверки укрепляют bootstrap, но не заменяют offline Root CA, ACL/identity separation, issuance registry, CRL/OCSP и Windows service deployment tests. Их наличие в коде само по себе не означает production readiness.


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
- Удалённый API требует mTLS: клиент предъявляет зарегистрированный клиентский сертификат, сервер предъявляет серверный сертификат.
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

## 4.4 Persistent client registry

The Signing Service maintains a local SQLite registry at the configured
`SigningService:Registry:DatabasePath` (default:
`%ProgramData%/Medialog/SigningService/data/client-registry.db`).

The initial schema contains:

- `Clients`: stable clientId, display name, status, roles and creation/update metadata.
- `ClientCertificates`: certificate thumbprint, serial, subject/issuer, validity, status and revocation metadata.
- `RegistryAudit`: append-only administrative events with actor, action, target and structured details.

Client states are `Active`, `Suspended` and `Revoked`. Certificate states are
`Active` and `Revoked`. A certificate is accepted only when its registry row
exists, its certificate status is Active, its client status is Active and its
NotAfter timestamp is in the future. The TLS certificate-chain and validity
checks remain mandatory and are performed before registry authorization.

The administrator API currently supports client creation, role changes, state
changes, certificate inventory lookup and audit lookup. Client certificates
are not manually imported by this API. CSR enrollment is the only planned
normal issuance path and will populate ClientCertificates after server-side
issuance and validation.

For initial bootstrap only, the existing
`TrustedClientThumbprints` / `AdminClientThumbprints` configuration remains
as a fallback. It allows a pre-provisioned administrator to enter the API and
create registry records before enrollment exists. Once clients are enrolled,
their registry records become the authorization source. A thumbprint already
present in the registry but suspended/revoked is denied and cannot fall back
to the bootstrap allowlist.

The SQLite file and its parent directory must be ACL-restricted to the service
identity and designated server administrators. The database is local service
state, not a network share. Backup, restore, integrity checking, encryption at
rest and retention are operational hardening tasks before production.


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

Статические `TrustedClientThumbprints` и `AdminClientThumbprints` остаются временным bootstrap-механизмом для первоначального администратора. Если сертификат найден в реестре, но неактивен, он не может получить доступ через bootstrap allowlist.

### Текущие ограничения и production требования

- Первичный CSR enrollment API и регистрация выпущенных clientAuth сертификатов подключены. Renewal, key rotation, CRL/OCSP и клиентский CNG adapter ещё не реализованы.
- SQLite не обеспечивает шифрование файла базы данных на диске. Защита конфиденциальности и целостности файла зависит от Windows ACL, защиты диска/тома и безопасности учётной записи службы.
- До production необходимо настроить минимальные NTFS ACL для каталога данных и файлов SQLite, включая WAL/SHM.
- Необходимо определить и проверить процедуру согласованного backup/restore. Для WAL-базы нельзя считать копирование только основного `.db` файла во время работы достаточной резервной копией. Использовать SQLite backup API либо согласованный snapshot после корректной остановки службы.
- Нужны проверенные процедуры восстановления, retention, мониторинга размера и свободного места, а также тесты аварийного завершения и восстановления WAL.
- `RegistryAudit` является журналом событий на уровне приложения, но не защищённым от локального администратора/процесса с правами записи в файл. Для требований неизменяемого аудита потребуется отдельное защищённое хранилище или удалённая система аудита.
- SQLite рассчитан на локальное хранилище одного экземпляра службы. Не размещать файл на сетевой SMB-папке и не открывать одну базу для нескольких серверов без отдельного архитектурного решения.

Локальная проверка на Windows 11/Windows x64: база создана по умолчанию в `%ProgramData%`, `PRAGMA integrity_check` вернул `ok`; обнаружены три таблицы, внешний ключ и ожидаемые индексы. Это подтверждает создание и структурную целостность базы, но не заменяет тестирование CRUD API, конкурентной нагрузки, backup/restore и production ACL.
