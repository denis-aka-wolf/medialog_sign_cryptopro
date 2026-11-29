# Документация Medialog Sign CryptoPro

Документация CryptoPro Native Bridge и Signing Service. Для обзора архитектуры и реализации используйте следующие документы.

## Архитектура и реализация

| Документ | Содержание |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | Целевая архитектура Signing Service |
| [SERVICE_SECURITY_DESIGN.md](SERVICE_SECURITY_DESIGN.md) | PKI, mTLS, прикладная защита сообщений, выпуск сертификатов, логи и admin UI |
| [BRIDGE_PROTOCOL.md](BRIDGE_PROTOCOL.md) | JSON-протокол Native Bridge |
| [NATIVE_BRIDGE_PRACTICAL_TEST.md](NATIVE_BRIDGE_PRACTICAL_TEST.md) | Практика: сертификаты, CAdES-BES, проверка и негативный тест |
| [CADES_API.md](CADES_API.md) | CAdES API и управление памятью |
| [CADES_PROFILES.md](CADES_PROFILES.md) | Профили BES, T и X Long Type 1 |
| [CADES_IMPLEMENTATION_SPEC.md](CADES_IMPLEMENTATION_SPEC.md) | Техническая спецификация реализации |
| [ROADMAP.md](ROADMAP.md) | План разработки |

## Сборка, тестирование и эксплуатация

| Документ | Содержание |
|---|---|
| [BUILD_AND_INSTALL.md](BUILD_AND_INSTALL.md) | Сборка и установка SDK/Runtime |
| [TESTING.md](TESTING.md) | План тестирования и подтверждённые результаты |
| [TROUBLESHOOTING.md](TROUBLESHOOTING.md) | Диагностика |
| [SECURITY.md](SECURITY.md) | Безопасность ключей, PIN, PKI и протокола |
| [WINDOWS_SERVER.md](WINDOWS_SERVER.md) | Windows Service, Session 0, service identity и администрирование |
| [COMPATIBILITY_MATRIX.md](COMPATIBILITY_MATRIX.md) | Матрица совместимости |
| [RELEASE_CHECKLIST.md](RELEASE_CHECKLIST.md) | Контрольный список выпуска |
| [CHANGELOG.md](CHANGELOG.md) | История изменений |

## SDK reference

Официальные материалы CryptoPro SDK находятся в каталоге docs/pki_sdk_docs. При расхождениях приоритет имеет документация SDK той версии, которая используется при сборке.

## Статусы

Документы различают проектируемое поведение, реализацию в исходниках, успешную сборку и поведение, подтверждённое интеграционным тестом. Наличие функции в коде само по себе не означает production readiness.
