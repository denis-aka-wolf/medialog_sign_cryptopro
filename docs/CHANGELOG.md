# Changelog

## Unreleased - verified CAdES-BES integration

- Добавлена практическая инструкция docs/NATIVE_BRIDGE_PRACTICAL_TEST.md с командами PowerShell для status, list-certificates, проверки сертификата и цепочки, создания тестового файла, detached CAdES-BES signing/verification и негативного теста после изменения документа.
- Зафиксирован успешный интеграционный тест Native Bridge на реальном ГОСТ Р 34.10-2012 сертификате Дикало Екатерины Максимовны на USB-носителе (thumbprint 55A229B307443FD3250F06A3E75A0A1AC5D5EDD6).
- Подтверждено создание detached CAdES-BES (1218 байт) и успешная проверка неизменённого документа (valid=true, status=success).
- Документирована проблема no_chain / 0x800B010A из-за отсутствовавшего корневого сертификата Минцифры России и успешная повторная проверка той же подписи после установки корневого сертификата.
- Подтверждено обнаружение изменения исходного файла: bad_signature / 0x80091007, valid=false.
- Обновлены индекс документации и план тестирования. CAdES-T, CAdES-X Long Type 1, upgrade и production readiness остаются непроверенными.

## Unreleased - Windows x64 runtime validation

- Устранён конфликт параметров кодировки MSVC с #pragma setlocale из заголовков CryptoPro SDK.
- Скрипты scripts/build-bridge.ps1 и scripts/test-bridge.ps1 приведены к ASCII-only формату для Windows PowerShell 5.1.
- Уточнена проверка SDK при сборке: cades.h и x64 import library cades.lib.
- Установлен CryptoPro CAdES Runtime x64 из C:\Program Files (x86)\Crypto Pro\SDK\bin\cades-x64.msi.
- Подтверждены локальная сборка Native Bridge, загрузка CAdES DLL и перечисление сертификатов. На тот момент реальное подписание ещё не проверялось.

## Unreleased - CAdES implementation specification

- Добавлена техническая спецификация CAdES C API: BES signing, enhancement до T/X Long Type 1, verification и управление памятью.
- Зафиксирован pipeline BES → T/X Long Type 1 через CadesEnhanceMessage.
- Добавлены требования к TSP, OCSP, CRL, лицензиям и серверному security context.
- Roadmap дополнен этапом реализации и проверки профилей.
- Уточнено, что CAdES-X Long Type 1 не является CAdES-A.

## Unreleased - target architecture and production roadmap

- Зафиксирована концепция единого CryptoPro Signing Service API для Desktop (loopback) и Server-side (HTTPS).
- Добавлена целевая архитектура с диаграммами контекста, компонентов, потоков подписания и security boundaries.
- Добавлен план реализации CAdES-BES, CAdES-T и CAdES-X Long Type 1.
- Зафиксировано различие security context Desktop user session и Windows Service / Session 0.

## 0.1.0 - initial native bridge implementation preview

- Добавлен C++17 x64 process-per-request Bridge.
- Добавлены CAdES-BES detached/attached sign и verify вызовы.
- Добавлено перечисление сертификатов CurrentUser\\MY.
- Добавлены CMake и PowerShell build/smoke scripts.
- Добавлена документация архитектуры, API, протокола, сборки, безопасности, тестирования и Windows Server.
