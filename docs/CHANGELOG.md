# Changelog

## Unreleased - Windows x64 runtime validation

- Устранён конфликт параметров кодировки MSVC с `#pragma setlocale` из заголовков CryptoPro SDK: параметр компиляции `/utf-8` удалён, остальные предупреждения и настройки компилятора сохранены.
- Скрипты `scripts/build-bridge.ps1` и `scripts/test-bridge.ps1` приведены к ASCII-only формату для устойчивой работы в Windows PowerShell 5.1.
- Уточнена проверка SDK при сборке: наличие `cades.h` и x64 import library `cades.lib`.
- Устранена проблема запуска Native Bridge, вызванная отсутствующей Side-by-Side assembly `CryptoPro.PKI.CAdES`: в тестовой среде установлен **CryptoPro CAdES Runtime x64** из `C:\Program Files (x86)\Crypto Pro\SDK\bin\cades-x64.msi`.
- Документация сборки дополнена разделением SDK и Runtime, пошаговой установкой `cades-x64.msi` и требованием устанавливать Runtime на каждой целевой Windows x64 машине.
- В troubleshooting добавлена диагностика Side-by-Side ошибок при отсутствии CAdES Runtime.
- Подтверждена локальная сборка Native Bridge и прохождение smoke test: процесс запускается, CAdES DLL загружается, обнаруживаются три CryptoPro CSP provider, выполняется перечисление сертификатов.
- Smoke test подтверждает доступность runtime и базовых функций Bridge, но **не подтверждает** успешность реального подписания и проверки CAdES-BES, CAdES-T или CAdES-X Long Type 1. Эти криптографические сценарии остаются следующим этапом тестирования.

## Unreleased - CAdES implementation specification

- Добавлена техническая спецификация CAdES C API: BES signing, enhancement до T/X Long Type 1, verification и управление памятью.
- Зафиксирован pipeline BES → T/X Long Type 1 через `CadesEnhanceMessage`.
- Добавлены требования к TSP, OCSP, CRL, лицензиям и серверному security context.
- Roadmap дополнен отдельным этапом реализации и проверки всех профилей.
- Уточнено, что CAdES-X Long Type 1 не является CAdES-A.

## Unreleased - target architecture and production roadmap

- Зафиксирована концепция единого CryptoPro Signing Service API для Desktop (loopback) и Server-side (HTTPS).
- Добавлена целевая архитектура с Mermaid диаграммами контекста, компонентов, потоков подписания и security boundaries.
- Добавлен отдельный план реализации CAdES-BES, CAdES-T и CAdES-X Long Type 1.
- Обновлены README, индекс документации, roadmap, CAdES API, SDK inventory и Windows hosting.
- Устаревшая C#/.NET COM архитектура в lowercase `architecture.md` заменена ссылкой на актуальную схему.
- Зафиксировано, что Desktop user session и Windows Service имеют разные security contexts; единым остаётся криптографическое ядро и API.

## 0.1.0 - initial native bridge implementation preview

- Добавлен C++17 x64 process-per-request Bridge.
- Добавлены CAdES-BES detached/attached sign и verify вызовы.
- Добавлено перечисление сертификатов `CurrentUser\\MY`.
- Добавлены CMake и PowerShell build/smoke scripts.
- Добавлена документация архитектуры, API, протокола, сборки, безопасности, тестирования и Windows Server.
- На момент первоначальной подготовки релиза фактическая сборка и проверка на Windows не были выполнены; последующая проверка описана в разделе Unreleased выше.
