# Справочник API службы подписания

> API version: /api/v1. Описывает маршруты текущего кода ветки feature/windows-installers. Это справочник реализации, а не заявление о производственная приёмка.

## Общие правила

- Базовый адрес: https://<server-name>:<port>, например https://signing.example.local:8443.
- Все маршруты используют префикс /api/v1.
- Удалённое подключение выполняется по HTTPS. Flutter-клиент отклоняет обычный HTTP.
- Защищённые методы используют mTLS: клиент предъявляет сертификат Medialog PKI, зарегистрированный в SQLite реестр.
- Сервер проверяет цепочку, срок, статус сертификата, статус клиента и роли.
- Файловые операции используют multipart/form-data; JSON кодируется UTF-8.
- Максимальный размер файла подписания/проверки: 32 MiB. CSR ограничен 64 KiB.
- Не передавайте PIN, пароль CryptoPro, закрытый ключ или путь к приватному ключу через API. Файл передаётся содержимым multipart, не локальным путём.
- Успешный HTTP-ответ verify не обязательно означает валидную подпись: проверяйте поле valid.

## Аутентификация и роли

| Группа | Аутентификация | Роль |
|---|---|---|
| GET /health | Без аутентификации | Нет |
| POST /enrollment/complete | Без аутентификации + одноразовый токен приглашения | Нет |
| GET /pki/revocations | Без аутентификации | Нет |
| POST /signatures/* | mTLS + реестр | SigningOperator или Admin |
| /admin/* | mTLS + реестр | Admin |
| POST /certificates/renew | mTLS + реестр | Активный клиент |

Роли: Client, SigningOperator, Admin. Статусы клиента: Active, Suspended, Revoked. Приостановленный или отозванный клиент не получает доступ даже с ранее выданным сертификатом. Отзыв клиентской записи терминальный.

## Проверка доступности и регистрация

### GET /api/v1/health

Публичная проверка доступности. Возвращает status, имя сервиса, версию и сведения о PKI: отпечатки Root CA, Issuing CA и TLS-сертификата сервера, дату окончания TLS-сертификата и флаг автоматического продления.

Пример (отпечатки сокращены):

~~~json
{
  "status": "ok",
  "service": "Medialog CryptoPro Signing Service",
  "version": "1.0.0",
  "pki": {
    "initialized": true,
    "rootCaThumbprint": "<ROOT_THUMBPRINT>",
    "issuingCaThumbprint": "<ISSUING_THUMBPRINT>",
    "serverCertificateThumbprint": "<TLS_THUMBPRINT>",
    "serverCertificateNotAfterUtc": "2027-11-29T00:00:00Z",
    "automaticRenewalEnabled": true
  }
}
~~~

Проверка доступности не проверяет CryptoPro CSP, наличие приватного ключа подписанта или возможность реальной операции. Для этого нужны admin diagnostics и фактический подписания/проверки тест.

### GET /api/v1/pki/root

Публичный HTTPS endpoint первоначального установления доверия. Возвращает PEM публичных сертификатов Root CA и Issuing CA, SHA-256 отпечатки, subject и сроки действия. Закрытые ключи не передаются.

Получение сертификата по этому endpoint само по себе не устанавливает доверие. Клиент должен независимо сверить SHA-256 Root CA с отпечатком на итоговой странице установки сервера или по другому доверенному каналу. Только после явного подтверждения Root CA добавляется в Windows CurrentUser\\Root, а Issuing CA — в CurrentUser\\CA. Обычная TLS-проверка имени и цепочки после этого остаётся включённой.

### POST /api/v1/admin/clients/{clientId}/enrollment-invitations

mTLS + Admin. Создаёт одноразовое приглашение для существующей записи клиента. Тело:

~~~json
{ "lifetimeMinutes": 15 }
~~~

Срок ограничен 5–60 минутами. Сырой token возвращается только один раз; SQLite хранит SHA-256 hash. Передайте token целевому пользователю по доверенному каналу. Новое приглашение аннулирует предыдущее неиспользованное. Не помещайте token в issue, открытые логи или репозиторий.

Ответ: clientId, token, expiresUtc, note. Неизвестный clientId: 404; некорректный срок: 400; конфликт состояния: 409.

### POST /api/v1/enrollment/first-admin

Публичный HTTPS endpoint для первичной регистрации первого администратора. Требует 256-битный одноразовый bootstrap-код, который генерирует установщик сервера и показывает на странице завершения установки. Endpoint доступен только пока реестр клиентов пуст.

```json
{
  "bootstrapToken": "<ONE_TIME_BOOTSTRAP_TOKEN>",
  "requestId": "32-character-guid-without-hyphens",
  "displayName": "Signing Service Administrator",
  "csrPem": "-----BEGIN CERTIFICATE REQUEST-----\\n...\\n-----END CERTIFICATE REQUEST-----"
}
```

Сервер проверяет bootstrap-код и proof-of-possession CSR, самостоятельно назначает роли `Admin` и `Client`, выпускает clientAuth-сертификат и атомарно регистрирует администратора. Ответ содержит `clientId`, `certificatePem`, `issuingCaCertificatePem`, `rootCaCertificatePem`, отпечатки CA, thumbprint сертификата и срок действия. Закрытый ключ не передаётся серверу.

Клиент сохраняет requestId и CSR локально. Повтор с тем же bootstrap-кодом, requestId и CSR возвращает тот же публичный сертификат, если первый HTTP-ответ был потерян. Любой другой запрос после успешного bootstrap отклоняется. Ограничение частоты: 5 запросов в минуту на IP; максимальный размер тела: 128 KiB.

Ошибки: 400 для некорректного запроса/CSR; 401 для неверного bootstrap-кода; 409 если первый Admin уже зарегистрирован или запрос отличается от сохранённого; 503 если bootstrap-код не настроен.

### POST /api/v1/enrollment/complete

Публичный HTTPS endpoint обычной регистрации по одноразовому invitation token. Поле `invitationToken` обязательно в обоих режимах. Режим выбирается наличием `csrPem`.

#### Режим A: CSR передан

```json
{
  "invitationToken": "<ONE_TIME_TOKEN>",
  "csrPem": "-----BEGIN CERTIFICATE REQUEST-----\\n...\\n-----END CERTIFICATE REQUEST-----"
}
```

Сервер проверяет приглашение и PKCS#10 proof-of-possession, самостоятельно задаёт subject/extensions, выпускает clientAuth сертификат и атомарно регистрирует сертификат с consumption invitation. RSA ключевая пара принадлежит клиенту; закрытый ключ не передаётся серверу. Поле `pfxPassword` в этом режиме запрещено.

Ответ содержит `keyMode=client-generated`, `certificatePem`, `issuingCaCertificatePem`, `rootCaCertificatePem`, `rootCaThumbprint`, `thumbprint`, `notBeforeUtc`, `notAfterUtc`. PFX не возвращается.

#### Режим B: CSR отсутствует

```json
{
  "invitationToken": "<ONE_TIME_TOKEN>",
  "pfxPassword": "<SAME_INVITATION_TOKEN>"
}
```

Flutter Client использует invitation token как PFX password. Токен содержит 256 бит случайности, поэтому он позволяет повторить запрос после потери HTTP-ответа без сохранения дополнительного секрета на рабочей станции. Это не второй фактор: password совпадает с invitation token.

Сервер генерирует RSA-3072 ключевую пару, выпускает clientAuth сертификат, формирует password-protected PKCS#12 и возвращает `pfxBase64`. Recovery artifact хранится в SQLite в зашифрованном виде: PFX шифруется AES-256-GCM, AES-ключ оборачивается открытым ключом Issuing CA с RSA-OAEP-SHA256. В одной транзакции регистрируются сертификат, artifact и consumption invitation.

Ответ содержит `keyMode=server-generated`, `pfxBase64`, публичный сертификат и цепочку, thumbprint, serial и validity. Flutter передаёт PFX нативному Windows runner. Runner вызывает `PFXImportCertStore` с `CRYPT_USER_KEYSET | PKCS12_PREFER_CNG_KSP`, не указывает `CRYPT_EXPORTABLE`, затем добавляет сертификат в `CurrentUser\\MY`. Клиент проверяет thumbprint, наличие private key и выполняет mTLS health probe.

**Recovery:** повтор с тем же invitation token возвращает тот же PFX в течение 30 дней, если PFX password совпадает, клиент активен и сертификат не отозван. Неверный password возвращает 409. Artifact очищается при следующем recovery-запросе после 30-дневного срока. Для расшифрования требуется исходный private key Issuing CA, которым был обёрнут AES-ключ; backup и ротация CA должны учитывать это требование.

CSR-режим не сохраняет recovery artifact. Потеря ответа после consumption invitation в этом режиме требует нового приглашения.

Ограничение частоты: 5 запросов в минуту на IP. CSR не более 64 KiB; общий request body ограничен 128 KiB.

Ошибки: 400 для некорректного запроса/CSR/приглашения; 409 для повторного запроса с неверным PFX password или недоступного приглашения; 429 для превышения rate limit; 503 при недоступности issuer или сбое формирования/расшифрования PFX.

Важно: server-generated ключ является TLS client key для mTLS, а не ключом электронной подписи CryptoPro/CAdES. Не выводить `pfxBase64` в UI/логи и не сохранять plaintext PFX в файлы.

### POST /api/v1/certificates/renew

Требует действующий mTLS сертификат зарегистрированного клиента. Тело:

~~~json
{ "csrPem": "-----BEGIN CERTIFICATE REQUEST-----\\n...\\n-----END CERTIFICATE REQUEST-----" }
~~~

CSR должен содержать новую ключевую пару. Subject/extensions назначает сервер. После успешной атомарной замены прежний сертификат отзывается, новый регистрируется. Ответ включает PEM нового сертификата и CA chain, отпечаток и previousCertificateRevoked: true. Если предъявленный сертификат больше не активен, возвращается 409.

Клиент должен создать и сохранить новый приватный ключ локально до отправки CSR. Закрытый ключ не передаётся. Полный автоматический renewal workflow в Flutter-клиенте пока не подтверждён.

### GET /api/v1/pki/revocations

Публичный подписанный JSON manifest отзыва. Ответ содержит contentType, алгоритм RSASSA-PKCS1-v1_5-SHA256, Base64 полезная нагрузка, Base64 signature и PEM сертификат Issuing CA. Payload: schemaVersion, центр выдачи сертификатовThumbprint, generatedUtc, revokedCertificates.

Потребитель должен декодировать полезная нагрузка и проверить подпись публичным ключом правильного Issuing CA. HTTP 200 сам по себе не подтверждает подлинность manifest. Это manifest endpoint, а не полноценная CRL/OCSP инфраструктура.

## Подписание и проверка

Все четыре метода требуют mTLS и роль SigningOperator или Admin. Поля передаются через multipart/form-data.

### POST /api/v1/signatures/detached

Создаёт отсоединённую подпись.

| Поле | Тип | Обязательное | Описание |
|---|---|---:|---|
| document | файл | Да | Документ, 1 байт–32 MiB |
| отпечаток сертификата | string | Да | Thumbprint сертификата подписанта в хранилище процесса сервиса |
| profile | string | Нет | По умолчанию CAdES-BES |
| tspUrl | string | Нет | URL TSP, если применим к выбранному профилю |

Успешный ответ: бинарный файл .p7s с MIME-типом application/pkcs7-signature. Заголовки: X-Medialog-Operation-Id, X-Medialog-Signature-Format, X-Medialog-Detached: true. Исходный документ остаётся отдельным.

### POST /api/v1/signatures/attached

Создаёт присоединённую подпись. Поля: document, отпечаток сертификата, необязательный profile, необязательный tspUrl. Успешный ответ: бинарный файл .p7m с MIME-типом application/pkcs7-mime, X-Medialog-Detached: false. Документ включён в контейнер.

### POST /api/v1/signatures/verify/detached

Проверяет подпись относительно исходного документа.

| Поле | Тип | Обязательное |
|---|---|---:|
| document | файл | Да |
| signature | файл (.p7s) | Да |
| profile | string | Нет |

JSON содержит valid, apiSucceeded, requestedProfile, statusCode, status, signerSubject, signingTime, signatureTimeStampTime (часть полей может отсутствовать). valid=false означает, что подпись не прошла проверку, даже если HTTP равен 200.

### POST /api/v1/signatures/verify/attached

Проверяет присоединённый .p7m. Поля: signature (файл, обязательно), profile (необязательный). Возвращает ту же структуру JSON результата проверки.

### Ошибки методы подписания

- 400: некорректный multipart, отсутствующий файл, пустой отпечаток сертификата, недопустимые параметры.
- 401/403: отсутствует подходящий клиентский сертификат, клиент не зарегистрирован/не активен или роль недостаточна.
- 500: ошибка Bridge/CryptoPro или внутренняя ошибка.
- Метод проверки может вернуть 200 с valid=false, например bad_signature.

Каждый запрос обрабатывается в отдельном временном каталоге; временные файлы удаляются после ответа. В текущей реализации нет долговременного хранилища операций, фоновой очереди, механизма идемпотентности и защиты от повторов или асинхронного статуса операции.

## Административные методы

Все перечисленные методы требуют mTLS и роль Admin.

| Метод и маршрут | Назначение / контракт |
|---|---|
| GET /api/v1/admin/clients | Список клиентских записей SQLite реестр |
| POST /api/v1/admin/clients | Создать запись до выпуска сертификата: displayName и roles, например {"displayName":"Workstation 01","roles":["SigningOperator"]} |
| PUT /api/v1/admin/clients/{clientId}/status | Статус: {"status":"Active"}; допустимы Active, Suspended, Revoked |
| PUT /api/v1/admin/clients/{clientId}/roles | Полная замена ролей: {"roles":["Client","SigningOperator"]} |
| GET /api/v1/admin/clients/{clientId}/certificates | Сертификаты клиента, отпечаток сертификата, serial, subject/центр выдачи сертификатов, validity и статус |
| GET /api/v1/admin/registry/audit?limit=100 | Аудит реестра; limit по умолчанию 100, диапазон 1–500 |
| POST /api/v1/admin/registry/backup | Создание резервной копии реестра SQLite и проверка целостности |
| GET /api/v1/admin/pki/lifecycle | Состояние жизненного цикла PKI и TLS-сертификата сервера |
| POST /api/v1/admin/pki/server-certificate/rotate | Принудительная ротация TLS-сертификата для новых TLS-соединений |
| GET /api/v1/admin/diagnostics | Windows identity, Bridge path/status, CAdES DLL, CSP providers, CurrentUser\MY readability/count |
| GET /api/v1/admin/status | Краткий статус сервиса и Native Bridge; 503 если runtime Bridge не готов |
| GET /api/v1/admin/certificates | Сертификаты, видимые в CurrentUser\MY процесса сервиса |
| GET /api/v1/admin/logging | Текущие настройки журналирования |
| PUT /api/v1/admin/logging | Изменение настройки во время работы: {"interactionLoggingEnabled":true} |
| GET /api/v1/admin/logs/{category}/{yyyy-MM-dd} | Дневной журнал; категории service, errors, interactions |

Ротация TLS не является ротацией Root CA или Issuing CA. Диагностика сертификатного store не доказывает, что выбранный ключ доступен для реального подписания под service identity. Для этого нужен фактический подписания/проверки тест.

Interaction logging switch действует в памяти процесса и сбрасывается при перезапуске. Не включайте подробное журналирование без оценки чувствительности данных.

## Типовой сценарий регистрации

1. Admin создаёт client record через POST /admin/clients.
2. Admin выпускает одноразовое приглашение через POST /admin/clients/{id}/enrollment-invitations.
3. Token передаётся клиенту по доверенному каналу.
4. Клиент локально создаёт ключевую пару и CSR; приватный ключ остаётся у клиента.
5. Клиент вызывает POST /enrollment/complete.
6. Root CA отпечаток сверяется независимо и только затем устанавливается доверие.
7. Клиент использует клиентский сертификат для взаимной TLS-аутентификации (mTLS).
8. Admin проверяет статус, роли и сертификаты клиента.
9. SigningOperator вызывает подписания/проверки endpoints.

Первый администратор создаётся отдельным endpoint POST /api/v1/enrollment/first-admin по одноразовому bootstrap-коду из установщика. Endpoint /api/v1/enrollment/complete предназначен только для последующих клиентов по приглашениям.

## Ограничения текущей версии

- Подтверждённый CAdES-BES не означает, что CAdES-T и CAdES-X Long Type 1 прошли приёмку.
- JSON revocation manifest не равен полноценной CRL/OCSP инфраструктуре.
- Нет message-level CMS signing/encryption envelope.
- Нет operation queue, idempotency/хранилище защиты от повторов и долговременного operation status.
- Первоначальная настройка PKI в текущей реализации хранит закрытый ключ УЦ в профиле учётной записи службы; до производственной эксплуатации необходим отдельный аудит безопасности и целевая модель автономного Root CA.
- Маршруты описывают код ветки разработки. Проверяйте версию сервера перед интеграцией.
