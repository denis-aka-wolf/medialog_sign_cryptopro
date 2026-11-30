# Документация Medialog Sign CryptoPro

Документация Native Bridge, Signing Service API, Windows-клиента и установщиков. Для быстрого входа выберите роль и нужный сценарий.

## С чего начать

| Роль | Документ | Для чего |
|---|---|---|
| Разработчик интеграции | [API_REFERENCE.md](API_REFERENCE.md) | Все методы HTTP API, аутентификация, форматы запросов, ответы и ограничения |
| Пользователь или оператор клиента | [CLIENT_GUIDE.md](CLIENT_GUIDE.md) | Подключение клиента Flutter, mTLS и диагностика |
| Системный администратор | [WINDOWS_INSTALLERS.md](WINDOWS_INSTALLERS.md) | Сборка, установка сервера/клиента и acceptance |
| Архитектор или разработчик | [ARCHITECTURE.md](ARCHITECTURE.md) | Компоненты, границы безопасности и потоки данных |
| Разработчик криптографической части | [CADES_IMPLEMENTATION_SPEC.md](CADES_IMPLEMENTATION_SPEC.md) | Спецификация реализации CAdES |

## Архитектура и реализация

| Документ | Содержание |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | Архитектура службы подписания |
| [SERVICE_SECURITY_DESIGN.md](SERVICE_SECURITY_DESIGN.md) | PKI, mTLS, выпуск сертификатов, журналы и административные функции |
| [BRIDGE_PROTOCOL.md](BRIDGE_PROTOCOL.md) | JSON-протокол Native Bridge |
| [API_REFERENCE.md](API_REFERENCE.md) | Полный справочник HTTP API |
| [CADES_API.md](CADES_API.md) | CAdES API и управление памятью |
| [CADES_PROFILES.md](CADES_PROFILES.md) | Профили BES, T и X Long Type 1 |
| [CADES_IMPLEMENTATION_SPEC.md](CADES_IMPLEMENTATION_SPEC.md) | Техническая спецификация реализации |
| [ROADMAP.md](ROADMAP.md) | План разработки |

## Клиент

| Документ | Содержание |
|---|---|
| [CLIENT_GUIDE.md](CLIENT_GUIDE.md) | Клиент Flutter для Windows, консоль API, mTLS и диагностика |
| [API_REFERENCE.md](API_REFERENCE.md) | Методы, которые вызывает клиент |

## Сборка, тестирование и эксплуатация

| Документ | Содержание |
|---|---|
| [BUILD_AND_INSTALL.md](BUILD_AND_INSTALL.md) | Сборка Native Bridge, сервиса и SDK/Runtime |
| [WINDOWS_INSTALLERS.md](WINDOWS_INSTALLERS.md) | Server Setup и Client Setup, параметры и ограничения |
| [TESTING.md](TESTING.md) | План тестирования и подтверждённые результаты |
| [NATIVE_BRIDGE_PRACTICAL_TEST.md](NATIVE_BRIDGE_PRACTICAL_TEST.md) | Практический CAdES-BES sign/verify и negative test |
| [TROUBLESHOOTING.md](TROUBLESHOOTING.md) | Диагностика |
| [SECURITY.md](SECURITY.md) | Безопасность ключей, PIN, PKI и протокола |
| [WINDOWS_SERVER.md](WINDOWS_SERVER.md) | Windows Service, Session 0 и service identity |
| [COMPATIBILITY_MATRIX.md](COMPATIBILITY_MATRIX.md) | Матрица совместимости |
| [RELEASE_CHECKLIST.md](RELEASE_CHECKLIST.md) | Контрольный список выпуска |
| [CHANGELOG.md](CHANGELOG.md) | История изменений |

## Компонентные README

- [Signing Service](../service/README.md)
- [Flutter Client](../client/README.md)
- [Installer workspace](../installer/README.md)
- [Server Setup](../installer/Server/README.md)
- [Client Setup](../installer/Client/README.md)
- [Первичное создание администратора](../service/Medialog.SigningService.AdminBootstrap/README.md)

## Справочные материалы SDK

Официальные материалы CryptoPro SDK находятся в docs/pki_sdk_docs. При расхождениях приоритет имеет документация установленной версии SDK.

## Статусы документации

Документы должны различать проектируемое поведение, реализацию в исходниках, успешную сборку и поведение, подтверждённое интеграционным тестом. Наличие функции в коде само по себе не означает production readiness. Текущие ограничения и статус приёмки явно отмечены в руководствах клиента и установщиков.
