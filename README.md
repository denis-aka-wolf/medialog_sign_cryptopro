# Medialog Sign CryptoPro

Единая система криптографического подписания документов на базе CryptoPro CSP и CAdES SDK для интеграции с Medialog. Репозиторий содержит службу подписания Windows, клиент Flutter для Windows, Native Bridge, API и bootstrapper-установщики.

## Назначение и схема работы

Клиент обращается к единому API службы подписания по HTTPS. Сервер выполняет операции через Native Bridge, CryptoPro CSP и CAdES Runtime. Клиентский сертификат mTLS идентифицирует приложение или рабочую станцию при обращении к API; сертификат подписанта выбирается отдельно в хранилище процесса службы.

Основной сценарий размещения текущей версии: отдельный узел Windows с HTTPS-точкой подключения и службой Windows. Сценарий с рабочим столом и localhost описан архитектурно, но его нельзя считать полностью реализованным режимом производственной эксплуатации. Служба Windows в Session 0 не должна рассчитывать на интерактивный диалог ввода PIN-кода.

## Состояние криптографии

Создание отсоединённых и присоединённых подписей CAdES-BES и их проверка подтверждены на Windows x64 с CryptoPro CSP 5.0.13003, CAdES Runtime x64 и USB-сертификатом ГОСТ в конкретной интерактивной конфигурации. Это не подтверждает доступ к ключам от имени произвольной учётной записи службы.

CAdES-T и CAdES-X Long Type 1 требуют отдельного завершения и интеграционной приёмки, включая TSP/OCSP и независимую проверку. Криптографическая целостность подписи не тождественна проверке доверия цепочки, отзыва сертификата и timestamp.

## Структура репозитория

- service/ — служба подписания на ASP.NET Core/.NET, узел службы Windows, PKI и реестр.
- client/ — Flutter Windows application и API Console.
- native/ — C++ Native Bridge и криптографический слой.
- windows_bridge/ — вспомогательный managed bridge/runtime integration.
- installer/ — установщики сервера и клиента, подготовка комплекта выпуска.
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
- [Узел службы Windows](service/README.md)
- [Руководство клиента Flutter](client/README.md)
- [Протокол взаимодействия с Native Bridge](docs/BRIDGE_PROTOCOL.md)
- [Практическое испытание CAdES-BES](docs/NATIVE_BRIDGE_PRACTICAL_TEST.md)
- [план развития](docs/ROADMAP.md)
- [План тестирования](docs/TESTING.md)

## Сборка установщиков

Сборка выполняется из корня репозитория на Windows x64. Нужны .NET 10 SDK, Flutter SDK с Windows desktop support, MSVC C++ x64 toolchain, Windows SDK, CMake 3.24+, Inno Setup 6/7 и общий CryptoPro ЭЦП SDK 2.0.15273 в `docs/pki_sdk_docs/SDK`.

Отдельно собирать Native Bridge вручную не требуется: серверный builder компилирует его автоматически.

Серверный установщик (локальная сборка без Git pull/commit/push, с предварительной проверкой синтаксиса PowerShell):

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-server-setup.ps1
~~~

Клиентский установщик:

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-client-installer.ps1
~~~

Оба установщика и release manifest:

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-all-installers.ps1
~~~

Итоговые файлы находятся в `artifacts/local/installers/Server` и `artifacts/local/installers/Client`. Полная инструкция: [сборка инсталляторов](docs/INSTALLER_BUILD_GUIDE.md). Установка на целевых Windows системах: [руководство развёртывания сервера и клиента](docs/WINDOWS_DEPLOYMENT_GUIDE.md).

## Важные ограничения и безопасность

- Служба подписания требует отдельную учётную запись Windows. LocalSystem запрещён, переход на LocalSystem в качестве запасного варианта отсутствует.
- CryptoPro CSP и его лицензия не входят в установщик. Серверный Setup включает x64 CAdES C API Runtime MSI и устанавливает его автоматически при необходимости; клиентской машине CryptoPro CSP/CAdES не требуется.
- Пароли service identity, PIN и закрытые ключи не должны попадать в командную строку, конфиги, логи или API.
- CSR-режим не передаёт private key клиента серверу. В server-generated enrollment режиме TLS private key передаётся по HTTPS в password-protected PFX и хранится в серверном recovery artifact в AES-GCM зашифрованном виде 30 дней; Windows импортирует ключ без флага CRYPT_EXPORTABLE. Это отдельный компромисс, не относящийся к ключам электронной подписи CryptoPro.
- Метод проверки доступности подтверждает доступность HTTP-службы и PKI, но не готовность CSP или закрытого ключа к подписанию.
- Факт компиляции установщиков и факт их приёмки на целевых Windows системах фиксируются отдельно. До завершения полного набора Windows/CryptoPro испытаний, реального sign/verify и Authenticode signing пакеты не следует считать production-ready.
- Установщик клиента не настраивает Root CA trust. Dual-mode enrollment доступен в API Console: CSR-режим либо server-generated PFX с автоматическим Windows import. Адрес сервера и выбор установленного клиентского сертификата настраиваются в приложении.
- Установщик сервера пока не проверяет доступ к ключам CryptoPro и не выполняет приёмочные испытания подписания и проверки от имени учётной записи службы.
- Подтверждение CAdES-BES не означает готовность CAdES-T/X Long Type 1 или готовность к производственной эксплуатации.

См. [Безопасность](docs/SECURITY.md), [Справочник API](docs/API_REFERENCE.md) и [Руководство по установщикам Windows](docs/WINDOWS_INSTALLERS.md).
