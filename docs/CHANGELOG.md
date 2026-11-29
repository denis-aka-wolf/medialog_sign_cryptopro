## Unreleased - PKI lifecycle foundation

- Added persistent PKI lifecycle state and rotation history under ProgramData.
- Added a background monitor that checks Server TLS expiry every 6 hours by default and starts renewal 30 days before expiry.
- Added automatic Server TLS re-issuance under the existing Issuing CA, retaining the existing non-exportable CNG key and keeping the previous certificate in the Windows store.
- Kestrel now selects the active Server TLS certificate for new TLS handshakes without requiring a service restart.
- Added Admin endpoints to inspect PKI lifecycle state and trigger a Server TLS rotation.
- Issued Server TLS certificates are capped at the Issuing CA NotAfter date.
- Issuing CA and Root CA automated rollover, client manifest distribution/acknowledgement, and client-side trust installation are not yet implemented. This commit is the first server-side lifecycle slice and must not be treated as complete CA rollover.

## Unreleased - first administrator bootstrap foundation\n\n- Added a local-only bootstrap utility that issues the first Admin clientAuth certificate from a PKCS#10 CSR generated on the administrator's machine.\n- Added an atomic SQLite operation that creates the first Admin client and registers its certificate only while the Clients table is empty; subsequent bootstrap attempts are rejected.\n- Added a Windows CNG CSR generation script using Microsoft Software Key Storage Provider with a non-exportable RSA 3072 key.\n- Documented the out-of-band Root CA fingerprint verification, certificate-chain installation and certreq acceptance procedure.\n- Local build and integration test results for the new bootstrap utility are pending.\n\n## Unreleased - verified HTTPS enrollment foundation

- Локально подтверждены 44/44 изолированные проверки `ClientRegistryStore` и `ClientCertificateIssuer`, включая CSR proof-of-possession, ограничения профиля CSR, одноразовые enrollment invitations, ротацию токенов, атомарное потребление, регистрацию/отзыв сертификатов и аудит.
- `Medialog.SigningService.csproj` успешно собран в Release после подключения HTTP enrollment: 0 warnings, 0 errors (2026-11-29).
- Полный HTTP end-to-end сценарий через Kestrel, включая Admin mTLS и публичный CSR enrollment, ещё не проверен.

## Unreleased - HTTPS client CSR enrollment workflow

- Added one-time 256-bit enrollment invitations with 5..60 minute lifetime, SHA-256-only token storage, previous-token invalidation and audit.
- Added Admin API to create invitations and public HTTPS enrollment endpoint to submit PKCS#10 CSR.
- Connected ClientCertificateIssuer to SQLite certificate registration and atomic invitation consumption.
- Added per-IP rate limit (5 requests/minute) and 128 KiB request body limit for the enrollment API.
- Enrollment response returns only public client/CA certificates and warns that the Medialog Root fingerprint must be verified independently.
- Expanded isolated tests for invitation rotation, one-time consumption, client revocation, token secrecy and audit attribution. The complete isolated harness subsequently passed 44/44 checks locally on 2026-11-29.

## Unreleased - client CSR issuer foundation

- Added a constrained RSA PKCS#10 client TLS certificate issuer.
- Validates CSR proof-of-possession and accepts RSA public keys from 3072 to 4096 bits.
- Ignores CSR-supplied subject and extensions; assigns the subject from the registered clientId and issues a clientAuth-only leaf certificate.
- Validates the issued certificate against the configured Medialog Root/Issuing CA chain.
- Documented that the issuer primitive is not yet connected to one-time enrollment invitations or HTTP endpoints. Renewal, CRL/OCSP and production key-storage validation remain pending.
- Updated the local registry integration test baseline to 28 passing checks.

# Changelog

## Unreleased - SQLite certificate registry lifecycle

- Добавлена внутренняя регистрация метаданных сертификата после его выпуска и проверки: thumbprint, serial, subject/issuer, validity.
- Добавлен индивидуальный отзыв сертификата с причиной и audit event в одной транзакции.
- Отзыв клиента теперь в той же транзакции отзывает все его активные сертификаты.
- Добавлены проверки формата SHA-1 thumbprint и запрет регистрации сертификата для отсутствующего или неактивного клиента.
- Расширен изолированный C# integration harness для проверки сертификатного жизненного цикла. Результаты нового прогона ожидаются.
- CSR enrollment, проверка CSR, криптографический выпуск X.509 и публикация CRL/OCSP ещё не реализованы.


## Unreleased - Signing Service foundation and CAdES test matrix

- Добавлен SERVICE_SECURITY_DESIGN.md: внутренняя PKI, CSR enrollment, server/client certificates, mTLS, прикладная подпись и шифрование сообщений, anti-replay, API, logging и административная Flutter-панель.
- Уточнена модель закрытых ключей: каждая сторона генерирует ключевую пару локально; через API передаются CSR и публичные сертификаты, private keys не передаются.
- Зафиксировано разделение сертификатов TLS, подписи и шифрования с проверкой Key Usage/EKU и CryptoPro GOST compatibility.
- Добавлен начальный .NET 10 Windows Service host с HTTPS, необязательным клиентским сертификатом на TLS-уровне, certificate allowlists, admin status, certificate inventory и дневными JSONL logs.
- Усилена PKI bootstrap validation: проверяются ожидаемые Subject, цепочка до конкретного Medialog Root CA, роль CA/leaf, Basic Constraints, Key Usage, EKU serverAuth, SAN, RSA key size, CNG provider/key name и non-exportable private key. Неоднозначные или несовместимые существующие сертификаты приводят к остановке запуска вместо автоматической замены.
- Добавлен runtime switch для interaction logging и API чтения дневных логов.
- GitHub Actions не используются и не входят в процесс сборки/проверки проекта; все проверки выполняются локально на целевых Windows-машинах.
- Добавлен scripts/test-cades-profiles.ps1 для attached/detached BES/T/X Long Type 1 и upgrade BES → T/X Long Type 1. Реальные результаты ещё не получены.
- Roadmap переписан как release plan самостоятельного Signing Service; интеграция НетрИки отложена до прохождения release gate.
- Обновлены SECURITY.md, WINDOWS_SERVER.md, INDEX.md, README.md, TESTING.md и статусы CADES_PROFILES.md.

## Unreleased - verified CAdES-BES integration

- Добавлена практическая инструкция docs/NATIVE_BRIDGE_PRACTICAL_TEST.md с командами PowerShell для status, list-certificates, проверки сертификата и цепочки, создания тестового файла, detached CAdES-BES signing/verification и негативного теста после изменения документа.
- Зафиксирован успешный интеграционный тест Native Bridge на реальном ГОСТ Р 34.10-2012 сертификате Дикало Екатерины Максимовны на USB-носителе (thumbprint 55A229B307443FD3250F06A3E75A0A1AC5D5EDD6).
- Подтверждено создание detached CAdES-BES (1218 байт) и успешная проверка неизменённого документа (valid=true, status=success).
- Документирована проблема no_chain / 0x800B010A из-за отсутствовавшего корневого сертификата Минцифры России и успешная повторная проверка той же подписи после установки корневого сертификата.
- Подтверждено обнаружение изменения исходного файла: bad_signature / 0x80091007, valid=false.
- CAdES-T, CAdES-X Long Type 1, upgrade и production readiness остаются непроверенными.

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

## Unreleased - SQLite registry runtime validation and documentation

- Документированы схема SQLite Registry, параметры конфигурации, WAL, foreign keys, транзакции и правила авторизации по реестру.
- Добавлены требования Windows ACL для каталога базы, backup/restore WAL, ограничения локального размещения и отсутствие шифрования SQLite-файла на диске.
- Зафиксирована локальная проверка: Release build без предупреждений, успешный запуск службы, создание базы, `PRAGMA integrity_check = ok`, три основные таблицы, внешний ключ и ожидаемые индексы, успешный health endpoint.
- CRUD API, запись аудита через HTTP, конкурентная нагрузка, backup/restore и production ACL пока не подтверждены.

## Unreleased - persistent client registry foundation

- Added a SQLite-backed persistent client registry with client, certificate metadata and administrative audit tables.
- Added administrator API endpoints to create clients, change client roles/status, inspect registered certificates and read registry audit events.
- mTLS authorization now checks the persistent registry after TLS certificate-chain validation; suspended/revoked clients and inactive/expired registry certificates are denied.
- Retained configured thumbprints only as a temporary bootstrap path for the initial administrator and migration; registry-denied certificates cannot fall back to it.
- Added registry database path configuration under SigningService:Registry.
- CSR enrollment and server-side certificate issuance are not yet implemented; no certificate can be registered through a manual import endpoint in this stage.
- SQLite ACL, backup/restore, service-identity permissions and local Windows build/runtime validation remain outstanding.
