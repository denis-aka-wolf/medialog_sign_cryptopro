# Руководство по клиенту Medialog Sign CryptoPro

## Назначение

Windows-клиент написан на Flutter/Dart и взаимодействует со Signing Service по HTTPS. Он не реализует отдельный криптографический сервер и не заменяет CryptoPro CSP на сервере. Криптографические операции выполняет Signing Service через Native Bridge и CryptoPro CSP/CAdES Runtime в security context процесса сервиса.

Текущая версия приложения содержит консоль API для подключения к серверу, выбора клиентского сертификата mTLS и ручного вызова API. Это операторская/интеграционная консоль, а не законченный пользовательский документооборот с файловым менеджером, пакетной подписью и автоматическим мастер первоначальной настройки.

## Компоненты

| Компонент | Путь | Назначение |
|---|---|---|
| Flutter entry point | client/lib/main.dart | Запуск и основной экран |
| консоль API | client/lib/screens/api_console_screen.dart | адрес сервера, формы API, загрузка файлов, просмотр ответов |
| mTLS client | client/lib/services/native_mtls_client.dart | Поиск клиентских сертификатов и TLS-транспорт |
| Signing Service client | client/lib/services/signing_service_client.dart | метод проверки доступности и обработка HTTP/TLS ошибок |
| проверка доступности model | client/lib/models/health_response.dart | Десериализация health response |
| оболочка Windows | client/windows/runner | Нативная оболочка Flutter для Windows |

## Операции консоли API

- проверка доступности: GET /api/v1/health.
- Enrollment complete: POST /api/v1/enrollment/complete.
- Создание enrollment invitation: POST /api/v1/admin/clients/{clientId}/enrollment-invitations.
- Список, создание и управление клиентами: GET/POST /api/v1/admin/clients, PUT .../{clientId}/status, PUT .../{clientId}/roles.
- Сертификаты клиента: GET /api/v1/admin/clients/{clientId}/certificates.
- Аудит и backup registry: GET /api/v1/admin/registry/audit, POST /api/v1/admin/registry/backup.
- PKI lifecycle/ротация TLS: GET /api/v1/admin/pki/lifecycle, POST /api/v1/admin/pki/server-certificate/rotate.
- Admin status/diagnostics/certificates: GET /api/v1/admin/status, GET /api/v1/admin/diagnostics, GET /api/v1/admin/certificates.
- Logging: GET/PUT /api/v1/admin/logging, GET /api/v1/admin/logs/{category}/{date}.
- Подписание и проверка: detached/attached sign и verify.

Подробные контракты приведены в API Reference.

## Подключение

1. Запустите Medialog Sign из меню «Пуск».
2. Укажите полный HTTPS base URL, например https://signing.example.local:8443. Не добавляйте /api/v1: клиент сам добавляет путь операции.
3. Имя узла должно совпадать с DNS SAN/IP SAN TLS-сертификата сервера.
4. Root CA Medialog должен быть установлен после независимой проверки fingerprint.
5. Выберите зарегистрированный client certificate, доступный текущему пользователю Windows и активный в серверном registry.
6. Выполните проверка доступности, затем разрешённую ролью операцию.

Клиент отклоняет HTTP и URL с user-info, query или fragment. TLS handshake error обычно означает недоверенную цепочку, несовпадение имени узла, истёкший сертификат или отсутствие подходящего client certificate.

## Два разных сертификата

- mTLS client certificate идентифицирует приложение/рабочую станцию при обращении к API.
- Сертификат подписанта выбирается на сервере из CurrentUser\MY service identity и используется CryptoPro для подписания документа.

Клиентский TLS сертификат не является сертификатом подписанта. Роли назначаются серверной записью, не локальным UI. Наличие сертификата в хранилище Windows не гарантирует, что сервер зарегистрировал его или что клиент активен.

Enrollment endpoint выдаёт публичный сертификат и CA chain. Приватный ключ должен создаваться и оставаться на клиентской машине. консоль API содержит формы для invitation/CSR, но полный автоматический lifecycle создания/защищённого хранения CNG key, установки CA trust с подтверждением fingerprint и автоматического renewal пока не следует считать завершённым onboarding flow.

## Сертификат подписанта

Поле thumbprint в sign API относится к сертификату, доступному серверному процессу. Список можно получить через GET /api/v1/admin/certificates (роль Admin). Наличие сертификата или hasPrivateKey=true не заменяет реальный signing test.

## Диагностика

| Симптом | Возможная причина | Действие |
|---|---|---|
| отклонён HTTP | Использован HTTP | Укажите HTTPS URL |
| ошибка согласования TLS | Root CA не доверен, SAN не совпадает, срок истёк | Сверьте fingerprint, SAN и сроки |
| соединение отклонено или истекло время ожидания | Служба остановлена, порт/брандмауэр недоступен | Проверьте SCM, порт и firewall |
| 401/403 | Нет client certificate, клиент не активен или роль недостаточна | Проверьте registry, статус и роли |
| проверка доступности 200, sign не работает | проверка доступности не проверяет CSP/ключ подписанта | Admin diagnostics и подписание/проверка под service identity |
| valid=false при HTTP 200 | Подпись не прошла проверку | Изучите status, statusCode, исходный документ и контейнер |

## Установка

Используйте руководство по установщикам Windows. Client Setup поддерживает для текущего пользователя и для всех пользователей scope. Для обычной рабочей станции рекомендуется для текущего пользователя установка без повышение привилегий. Текущий Client Setup не настраивает server URL, доверие к корневому УЦ и автоматический CSR enrollment.

## Безопасность

- Не отправляйте приватный ключ клиента или подписанта на сервер.
- Не публикуйте invitation token.
- Не отключайте TLS validation.
- Не назначайте Admin обычной рабочей станции.
- Устанавливайте Root CA только после независимой проверки fingerprint.
- Не считайте проверка доступности доказательством готовности CryptoPro.
