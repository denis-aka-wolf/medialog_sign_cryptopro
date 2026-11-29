# Medialog Sign CryptoPro

Единый сервис криптографического подписания документов на базе CryptoPro CSP и CAdES SDK для интеграции с Medialog.

## Цель продукта

Medialog подключается к одному CryptoPro Signing Service API в двух вариантах размещения:

- **Desktop:** клиент обращается к локальному endpoint на localhost.
- **Server-side:** доверенный клиент обращается к endpoint сервиса по HTTPS.

Это единый продукт, API и криптографическое ядро. Различаются endpoint, host deployment и security context. Desktop сценарий с USB-токеном/PIN может требовать интерактивный пользовательский agent: Windows-служба в Session 0 не должна рассчитывать на показ пользовательских диалогов.

## Обязательные профили подписи

До промышленного релиза необходимо реализовать и проверить:

- CAdES-BES;
- CAdES-T;
- CAdES-X Long Type 1.

**CAdES-BES:** подтверждены реальное detached-подписание и проверка на Windows x64 с CryptoPro CSP 5.0.13003, CAdES Runtime x64 и USB ГОСТ-сертификатом. Подробные команды и результаты приведены в [практическом руководстве Native Bridge](docs/NATIVE_BRIDGE_PRACTICAL_TEST.md).

**CAdES-T и CAdES-X Long Type 1:** остаются следующими этапами интеграционного тестирования, включая TSP/OCSP и независимую проверку.

## Структура

- app/ — Flutter-клиент.
- native/ — C++ Native Bridge / криптографический слой.
- docs/ — архитектура, API, безопасность, тестирование и roadmap.
- docs/pki_sdk_docs/ — локальная официальная документация и дистрибутив CryptoPro SDK.

## Документация

Начните с [индекса документации](docs/INDEX.md). Практический сценарий реального подписания: [NATIVE_BRIDGE_PRACTICAL_TEST.md](docs/NATIVE_BRIDGE_PRACTICAL_TEST.md).

Другие основные документы:

- [Целевая архитектура](docs/ARCHITECTURE.md)\n- [Безопасность Signing Service и PKI](docs/SERVICE_SECURITY_DESIGN.md)\n- [Windows Service host: текущее состояние и запуск](service/README.md)
- [JSON-протокол Native Bridge](docs/BRIDGE_PROTOCOL.md)
- [Roadmap](docs/ROADMAP.md)
- [Профили CAdES](docs/CADES_PROFILES.md)
- [Сборка и установка](docs/BUILD_AND_INSTALL.md)
- [План тестирования и результаты](docs/TESTING.md)

## Важные ограничения

- Среда разработки и целевая Windows-конфигурация должны проверяться отдельно.
- Криптографическая проверка подписи не тождественна проверке доверия к цепочке, отзыва сертификата и timestamp.
- PIN-коды и закрытые ключи не должны передаваться через API или попадать в логи.
- Подтверждение CAdES-BES не означает готовность CAdES-T/X Long Type 1 или production readiness.
