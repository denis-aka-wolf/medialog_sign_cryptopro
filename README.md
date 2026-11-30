# Medialog Sign CryptoPro

Единая система криптографического подписания документов на базе CryptoPro CSP и CAdES SDK для интеграции с Medialog. Репозиторий содержит службу подписания Windows, клиент Flutter для Windows, Native Bridge, API и bootstrapper-установщики.

## Назначение и схема работы

Клиент обращается к единому Signing Service API по HTTPS. Сервер выполняет операции через Native Bridge, CryptoPro CSP и CAdES Runtime. Клиентский mTLS сертификат идентифицирует приложение/рабочую станцию в API; сертификат подписанта выбирается отдельно в хранилище процесса сервиса.

Основной сценарий размещения текущей версии: отдельный Windows host с HTTPS endpoint и Windows Service. Сценарий с рабочим столом и localhost описан архитектурно, но не следует считать его полностью развёрнутым режимом производственной эксплуатации. Windows Service в Session 0 не должна рассчитывать на интерактивный PIN dialog пользователя.

## Состояние криптографии

CAdES-BES detached/attached signing и verification подтверждены на Windows x64 с CryptoPro CSP 5.0.13003, CAdES Runtime x64 и USB ГОСТ-сертификатом в конкретной интерактивной конфигурации. Это не подтверждает доступ к ключам под произвольной service identity.

CAdES-T и CAdES-X Long Type 1 требуют отдельного завершения и интеграционной приёмки, включая TSP/OCSP и независимую проверку. Криптографическая целостность подписи не тождественна проверке доверия цепочки, отзыва сертификата и timestamp.

## Структура репозитория

- service/ — ASP.NET Core/.NET Signing Service, Windows Service host, PKI и registry.
- client/ — Flutter Windows application и API Console.
- native/ — C++ Native Bridge и криптографический слой.
- windows_bridge/ — вспомогательный managed bridge/runtime integration.
- installer/ — Server Setup, Client Setup и release staging.
- docs/ — архитектура, API, безопасность, тестирование и эксплуатация.
- scripts/ — сборка и тестовые сценарии.

## Документация

Начните с [индекса документации](docs/INDEX.md).

Ключевые документы:
- [Полный справочник API](docs/API_REFERENCE.md)
- [Руководство клиента](docs/CLIENT_GUIDE.md)
- [Установщики Windows: сборка и установка](docs/WINDOWS_INSTALLERS.md)
- [Архитектура](docs/ARCHITECTURE.md)
- [Безопасность сервиса и PKI](docs/SERVICE_SECURITY_DESIGN.md)
- [Windows Service host](service/README.md)
- [Руководство клиента Flutter](client/README.md)
- [Протокол взаимодействия с Native Bridge](docs/BRIDGE_PROTOCOL.md)
- [Практическое испытание CAdES-BES](docs/NATIVE_BRIDGE_PRACTICAL_TEST.md)
- [план развития](docs/ROADMAP.md)
- [План тестирования](docs/TESTING.md)

## Сборка установщиков

Из корня репозитория на Windows x64 с .NET 10 SDK, Flutter SDK и собранным Native Bridge:

~~~powershell
.\scripts\build-bridge.ps1
.\installer\scripts\build-release-artifacts.ps1
~~~

Артефакты staging появляются в artifacts/installer-staging. Подробности и ограничения: [WINDOWS_INSTALLERS.md](docs/WINDOWS_INSTALLERS.md).

## Важные ограничения и безопасность

- Signing Service требует отдельную Windows service identity. LocalSystem запрещён, fallback на LocalSystem отсутствует.
- CryptoPro CSP/CAdES Runtime устанавливаются отдельно из официальных дистрибутивов и не встраиваются в установщики.
- Пароли service identity, PIN и закрытые ключи не должны попадать в командную строку, конфиги, логи или API.
- Закрытые ключи не экспортируются и не передаются между клиентом и сервером.
- Метод проверки доступности подтверждает доступность HTTP service/PKI, но не готовность CSP или приватного ключа для signing.
- Установщики успешно собираются, но пока не прошли полную приёмочные испытания установки Windows, не подписаны Authenticode и не готовы к развёртыванию в производственной среде.
- Client Setup пока не выполняет автоматическую настройку endpoint, доверие к корневому УЦ и регистрацию по CSR.
- Server Setup пока не проверяет CryptoPro key access и не выполняет sign/verify acceptance под service identity.
- Подтверждение CAdES-BES не означает готовность CAdES-T/X Long Type 1 или готовность к производственной эксплуатации.

См. [Безопасность](docs/SECURITY.md), [Справочник API](docs/API_REFERENCE.md) и [Руководство по установщикам Windows](docs/WINDOWS_INSTALLERS.md).
