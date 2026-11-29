# Medialog Signing Client

Отдельное Windows Flutter-приложение для подключения к Medialog Signing Service с другого компьютера. Не является CryptoPro Workbench и не содержит Native Bridge.

## Первый вертикальный срез

- Ввод HTTPS-адреса Signing Service.
- Проверка `GET /api/v1/health`.
- В API-консоли доступны административные операции `GET /api/v1/admin/pki/lifecycle` и `POST /api/v1/admin/pki/server-certificate/rotate` (отправка ожидает интеграции Windows CNG mTLS transport).
- Отображение версии службы и публичных отпечатков Root CA, Issuing CA и TLS-сертификата.
- Журнал сетевых попыток и диагностических сообщений в пределах текущего запуска приложения.
- Таймауты и понятная классификация сетевых/TLS ошибок.

## Безопасность TLS

Клиент использует стандартную проверку сертификатов Dart `HttpClient` и системную цепочку доверия Windows. Проверка TLS не отключается и не обходится. Самоподписанный, недоверенный, просроченный сертификат или несовпадение имени узла должны приводить к ошибке TLS.

Адрес должен использовать HTTPS. HTTP намеренно отклоняется. Для удалённого подключения DNS-имя или IP-адрес должны присутствовать в SAN серверного TLS-сертификата, а Medialog Root CA должен быть установлен в доверенное хранилище Windows после независимой проверки fingerprint.

## Запуск и проверка

Из корня репозитория:

```powershell
flutter pub get --directory .\client
flutter analyze .\client
flutter test .\client
flutter run -d windows --project-dir .\client
```

Сборка:

```powershell
flutter build windows --release --project-dir .\client
```

## Ограничения текущего этапа

Реализована анонимная health-проверка и интерфейс API-консоли для остальных endpoints. Операции, требующие mTLS (включая просмотр PKI lifecycle и ротацию TLS), пока не отправляются: Windows CNG mTLS transport ещё не подключён. Административные и signing endpoints требуют зарегистрированный клиентский сертификат и mTLS. Клиентский enrollment, создание ключа/CSR в Windows CNG, безопасное хранение non-exportable private key и native mTLS transport ещё не реализованы. Не экспортировать закрытый ключ в PEM ради обхода этого ограничения.

Health endpoint подтверждает только доступность HTTP API и сообщает публичные PKI fingerprints. Он не подтверждает возможность подписания, доступность CryptoPro CSP/CAdES или авторизацию клиента.
