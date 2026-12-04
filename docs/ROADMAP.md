# План развития службы подписания Medialog CryptoPro

> Цель: завершённый самостоятельный Windows-продукт с CryptoPro CAdES, Windows Service, HTTPS/mTLS, PKI enrollment, прикладной подписью/шифрованием сообщений, административной Flutter-панелью, логами, установщиком и приёмочными тестами.
>
> Интеграцию НетрИки и Medialog не начинаем, пока этот репозиторий не пройдёт приёмочные испытания выпуска.

## Подтверждённое состояние на 29.11.2026

### Подтверждено на реальной Windows x64 конфигурации

- [x] C++ Native Bridge собирается MSVC x64.
- [x] CryptoPro CAdES Runtime x64 загружается.
- [x] CSP providers обнаруживаются.
- [x] Реальный USB ГОСТ Р 34.10-2012 сертификат обнаружен в CurrentUser\MY.
- [x] Detached CAdES-BES создан.
- [x] Detached CAdES-BES успешно проверен после установки недостающего корневого сертификата.
- [x] Изменение исходного документа обнаруживается как bad_signature.

Подробные команды и JSON приведены в [NATIVE_BRIDGE_PRACTICAL_TEST.md](NATIVE_BRIDGE_PRACTICAL_TEST.md). Это подтверждение только detached BES на одной конфигурации и одном токене.

### Реализовано в коде и локально проверено

- [x] Первичный Windows CNG bootstrap Medialog Root CA, Issuing CA и server TLS certificate.
- [x] Проверка клиентской цепочки через CustomRootTrust внутри ASP.NET Core Certificate Authentication: Root CA является trust anchor, Issuing CA передаётся как intermediate; системные хранилища Windows не изменяются.
- [x] Kestrel использует TLS-сертификат, выпущенный Medialog PKI; ручной thumbprint удалён.
- [x] Метод проверки доступности возвращает публичные отпечатки PKI и server certificate.
- [x] Повторный запуск сохраняет прежние Root, Issuing и Server TLS thumbprints.
- [x] Усиленная проверка цепочки, ролей сертификатов, SAN и соответствия CNG private keys.

### Реестр SQLite, жизненный цикл сертификатов и механизмы регистрации: 44 из 44 изолированных интеграционных проверок пройдены локально (2026-11-29). Выпускная сборка службы подписания прошла успешно. HTTPS bootstrap первого администратора, защищённая выдача кода установщиком и Flutter wizard добавлены в исходники; локальная сборка и end-to-end испытания ещё ожидаются.

- [x] Release-сборка служба подписания прошла без предупреждений и ошибок после обновления SQLitePCLRaw; повторная сборка после добавления HTTPS enrollment также прошла без предупреждений и ошибок (2026-11-29).
- [x] Служба запустилась в производственной конфигурации и принимает HTTPS-подключения на порту 8443.
- [x] SQLite-файл создан в `%ProgramData%\\Medialog\\SigningService\\data\\client-registry.db`.
- [x] `PRAGMA integrity_check` вернул `ok`.
- [x] Подтверждены таблицы Clients, ClientCertificates и RegistryAudit, внешний ключ ClientCertificates.ClientId → Clients.ClientId и ожидаемые индексы.
- [x] Метод проверки доступности вернул `status=ok`, `pki.initialized=True`.
- [x] Изолированный C# integration harness: 44 проверки реальных ClientRegistryStore и ClientCertificateIssuer пройдены, включая CSR proof-of-possession, ограничения CSR, приглашения, ротацию/одноразовое потребление токена, регистрацию/отзыв сертификатов и аудит.
- [x] Release-сборка `Medialog.SigningService.csproj` после подключения HTTPS enrollment прошла локально без предупреждений и ошибок.
- [ ] Полный HTTP end-to-end тест через Kestrel: Admin mTLS → создание приглашения → HTTPS CSR enrollment → получение клиентского сертификата.
- [x] Добавлен HTTPS endpoint первичной регистрации Admin с одноразовым bootstrap-кодом, атомарной SQLite-транзакцией и сохранением idempotent response.
- [x] Установщик генерирует bootstrap-код через CSPRNG, ограничивает ACL файла и показывает код на странице завершения установки.
- [x] Flutter-клиент создаёт неэкспортируемый RSA-3072 ключ через Windows CNG/certreq, отправляет CSR, устанавливает публичный сертификат и сохраняет незавершённый запрос для повтора.
- [ ] Локально собрать и проверить Windows Server installer, Signing Service, RegistryTests и Flutter client; проверить доступ службы к bootstrap-файлу.
- [ ] Провести end-to-end тест на двух Windows-машинах: первая регистрация, неверный код, повтор того же запроса после потери ответа, отказ второго bootstrap и последующий mTLS Admin-доступ.

Проверки 44/44 подтверждают внутреннюю логику реестра, механизма выпуска сертификатов и жизненного цикла регистрации, но не прохождение HTTP-маршрутов через Kestrel. Операции создания, чтения, изменения и удаления через API, запись событий аудита через HTTP, параллельная нагрузка, резервное копирование и восстановление ещё не проверены. CRL/OCSP и настройка ACL и резервного копирования для производственной среды остаются незавершёнными. Не использовать в производственной эксплуатации.

### Реализовано в исходниках, но не считается подтверждённым

- [x] Вызовы attached/detached BES signing.
- [x] Enhancement BES → T / X Long Type 1 через CadesEnhanceMessage.
- [x] Upgrade существующего CMS для выбранного signer.
- [x] Attached/detached verify API.
- [x] Выбор ожидаемого CAdES профиля в verification request.
- [x] Извлечение signature timestamp field.
- [x] JSON process-per-request Native Bridge.

Наличие реализации в исходном коде не доказывает успешную компиляцию конкретного изменения, корректность результата или готовность к производственной эксплуатации.

## Общая последовательность работ

1. Завершить криптографическое ядро и профили CAdES.
2. Завершить проверку PKI, trust, revocation и timestamp.
3. Укрепить Native Bridge и выделить стабильный Crypto Engine API.
4. Реализовать долгоживущий служба подписания и сетевой API.
5. Реализовать Windows Service hosting под заданной identity.
6. Реализовать внутреннюю PKI, CSR enrollment, renewal и revocation.
7. Реализовать mTLS и прикладную подпись/шифрование сообщений.
8. Реализовать дневное логирование и аудит.
9. Реализовать административную Flutter-панель.
10. Реализовать installer, security review и приёмочные испытания выпуска.

## Этап 1. Завершить CAdES engine

- [x] Detached CAdES-BES: реальный тест подписания и проверки.
- [ ] Attached CAdES-BES: sign + verify на реальном сертификате.
- [ ] Detached CAdES-T: sign + timestamp + verify.
- [ ] Attached CAdES-T: sign + timestamp + verify.
- [ ] Detached CAdES-X Long Type 1: sign + verify.
- [ ] Attached CAdES-X Long Type 1: sign + verify.
- [ ] Upgrade BES → T без перезаписи исходного CMS.
- [ ] Upgrade BES/T → X Long Type 1 без перезаписи исходного CMS.
- [ ] Multi-signer: signerIndex, выбор signer и проверка результата.
- [ ] Независимая проверка каждого артефакта.
- [ ] Проверка форматов в целевой принимающей системе.
- [ ] RAII для всех ресурсов, принадлежащих SDK, и проверка освобождения ресурсов при успехе и ошибках.

**Выход этапа:** все обязательные профили создаются и проходят CAdES API и независимую проверку на целевой конфигурации.

## Этап 2. Trust, PKI validation и timestamp

- [ ] Разделить криптографическую целостность подписи и доверие к сертификату.
- [ ] Ввести единый VerificationReport со сведениями о целостности, профиле, подписанте, сертификате, цепочке, отзыве, метке времени и применённой политике.
- [ ] Проверять NotBefore/NotAfter, Basic Constraints, Key Usage, EKU и алгоритмы.
- [ ] Проверить root/intermediate stores и построение цепочки.
- [ ] CRL: загрузка, сроки, недоступность, неверная подпись и revoked certificate.
- [ ] OCSP: good/revoked/unknown, timeout, proxy и недоступность responder.
- [ ] TSA: валидный timestamp, недоступность, неверный ответ, истёкший/недоверенный TSA certificate.
- [ ] Проверить проверку на момент подписания и на текущий момент.
- [ ] Согласовать TSP/OCSP endpoints, лицензии и proxy policy.
- [ ] Административная диагностика доверенных root/intermediate сертификатов.
- [ ] Безопасная установка недостающих сертификатов после проверки fingerprint и chain.

**Выход этапа:** воспроизводимый VerificationReport и согласованная PKI policy.

## Этап 3. Native Bridge hardening

- [ ] Строгая JSON schema validation и negative tests.
- [ ] Ограничение размера входного JSON во время чтения.
- [ ] Unicode paths, пробелы, длинные пути и reparse point.
- [ ] Проверка больших файлов и текущего 4 GiB ограничения CAdES buffer API.
- [ ] Безопасные временные файлы и атомарная запись.
- [ ] Запрет опасного overwrite и input/output collision.
- [ ] Ограничения параллелизма и защита от гонок.
- [ ] Timeout, cancellation и завершение зависшего CSP вызова.
- [ ] Обработка извлечения/блокировки токена во время операции.
- [ ] Проверка фактического доступа к закрытому ключу, а не только наличия связи сертификата с ключом.
- [ ] Единый каталог ошибок и диагностические коды.
- [ ] RAII, COM/SDK resource cleanup и тесты error paths.
- [ ] Отдельный Crypto Engine interface, не зависящий от транспорта.
- [ ] Автоматические unit/contract tests.

**Выход этапа:** стабильный Crypto Engine, который может вызываться из долгоживущего Service Host.

## Этап 4. служба подписания API

- [ ] Долгоживущий service host вместо запуска EXE на каждую операцию.
- [ ] Версионируемый HTTP/JSON API.
- [ ] Локальный и удалённый HTTPS-адаптеры используют единые контракты.
- [ ] Диспетчер операций: operationId, correlationId, status, result, тайм-аут и отмена.
- [ ] Потоковая передача документов или защищённое временное хранилище; запрет клиентских локальных путей.
- [ ] Idempotency keys и защита от повторного выполнения.
- [ ] Ограничение параллелизма, размера payload и времени операций.
- [ ] Аутентификация, ролевая модель доступа, список разрешённых клиентов и профили разрешённых операций.
- [ ] API проверки доступности с состоянием службы, CSP, CAdES и PKI.
- [ ] Корректное завершение работы, восстановление и устойчивость к сетевым сбоям.

**Результат этапа:** стабильный API, доступный локально и по сети.

## Этап 5. Windows Service и execution identity

- [ ] Установщик службы Windows и регистрация службы.
- [ ] Выбор доменной или локальной учётной записи Windows при установке.
- [ ] Право запуска службы, загрузка профиля пользователя, ACL и действия при сбоях.
- [ ] CurrentUser\MY именно выбранной service identity.
- [ ] Проверка CryptoPro CSP, CAdES Runtime, провайдера и фактического доступа к тестовому ключу.
- [ ] Автоматический запуск, перезагрузка, восстановление после сбоя и обновление.
- [ ] Session 0 и ввод PIN-кода: испытание каждого целевого токена.
- [ ] Агент или посредник в пользовательском сеансе, если требуется интерактивный ввод PIN-кода.
- [ ] Не хранить PIN-код в конфигурации и не передавать его через API.
- [ ] Брандмауэр, адрес и порт прослушивания, безопасная настройка адреса подключения.

**Выход этапа:** служба запускается после reboot под заданной identity и подписывает реальным целевым ключом в поддерживаемом non-interactive сценарии.

## Этап 6. Собственная PKI Medialog и управление клиентами

- [x] Первичная инициализация Medialog Root CA на сервере (bootstrap implementation; Root key пока online).
- [ ] Защищённое хранение CA private keys, отдельная Windows identity/ACL, backup и recovery.
- [x] Отдельный Issuing CA для повседневного выпуска сертификатов (bootstrap implementation).
- [x] Серверная генерация собственной ключевой пары и выпуск server TLS-сертификата Medialog CA.
- [x] Server-generated TLS client key enrollment: сервер создаёт RSA-3072 ключ, формирует PFX, а Windows runner импортирует его в CurrentUser\\MY через CNG без CRYPT_EXPORTABLE и проверяет NCRYPT_EXPORT_POLICY_PROPERTY. Реальная Windows сборка/проверка ожидается.
- [ ] Отдельный графический CSR wizard для клиентской генерации ключа средствами Windows CNG/CryptoAPI.
- [ ] Прототип и проверка клиентского CNG provider, CSR/X.509, алгоритмов и совместимости с Flutter/Dart TLS-стеком. GOST не заявлять до успешного interoperability test.
- [x] Enrollment invitations: одноразовые 256-bit токены, срок 5..60 минут, хранение только SHA-256 hash, ротация предыдущего приглашения, аудит и административное создание.
- [x] Подключить ClientCertificateIssuer к HTTPS enrollment API: CSR mode и server-generated PFX mode; атомарное потребление приглашения и регистрация сертификата в SQLite; endpoint ограничен 5 запросами в минуту на IP и 128 KiB body.
- [x] CSR mode возвращает публичный client certificate и CA chain. Server-generated mode возвращает password-protected PFX и публичную цепочку, сохраняет encrypted recovery artifact на 30 дней и восстанавливает тот же PFX после потерянного HTTP-ответа. Root fingerprint требуется проверить через независимый доверенный канал.
- [x] Добавлен клиентский First Admin Bootstrap: установщик выдаёт одноразовый секрет, HTTPS endpoint выпускает clientAuth certificate из CSR и атомарно регистрирует первого Admin; bootstrap закрывается при непустом реестре. Локальная сборка/проверка ожидается.
- [ ] Шаблоны TLS server/client, message signing и message encryption.
- [ ] Раздельные signing/encryption certificates там, где это требуют Key Usage и алгоритмы.
- [x] Базовый SQLite реестр clientId, ролей, статусов и административной истории; схема и индексы созданы.
- [x] Внутренние операции регистрации выданного сертификата и индивидуального отзыва с атомарным аудитом.
- [x] Отзыв клиентской записи каскадно отзывает все активные сертификаты в одной транзакции.
- [x] ClientCertificateIssuer: PKCS#10 proof-of-possession, RSA 3072..4096, server-controlled subject/extensions, clientAuth-only EKU и проверка цепочки. HTTP enrollment endpoint подключён; произвольная ручная выдача через Admin API отсутствует.
- [ ] Реестр серийных номеров/thumbprints выпущенных сертификатов и история выдачи/renewal.
- [ ] Renewal с CSR, key rotation, disable/revoke, CRL/OCSP publication.
- [ ] Проверка происхождения сертификата по цепочке до закреплённого Medialog Root CA и серверному реестру.
- [ ] Запрет произвольной выдачи EKU/SAN и самоназначения ролей.
- [ ] Тесты поддельного CA, чужого сертификата, отозванного сертификата, истечения срока и повторной регистрации.
- [x] Локально прогнать расширенные тесты enrollment invitation lifecycle: 44/44 passed (2026-11-29).
- [x] Собрать служба подписания после подключения HTTP workflow: Release build passed, 0 warnings, 0 errors (2026-11-29).
- [ ] Выполнить HTTP end-to-end проверку Admin invitation и обоих enrollment modes через реальный Kestrel listener.
- [ ] На Windows проверить PFX import, RSA-3072 key profile, отсутствие NCRYPT_ALLOW_EXPORT_FLAG/NCRYPT_ALLOW_PLAINTEXT_EXPORT_FLAG, mTLS handshake, retry после потери HTTP-ответа, отказ recovery после отзыва и 30-дневную очистку.
- [ ] Проверить recovery после backup/restore и при сохранении исходного Issuing CA private key.

**Выход этапа:** серверная PKI Medialog выпускает и учитывает сертификаты сервера и каждого клиента. Для TLS client certificate доступны два режима custody: CSR с локальным ключом клиента и server-generated PFX с зашифрованным recovery artifact. Второй режим передаёт только TLS client key по HTTPS и не меняет модель ключей электронной подписи CryptoPro. Оба режима требуют целевых Windows испытаний.

## Этап 7. Защита соединения и сообщений

- [ ] HTTPS TLS 1.2+ и mTLS для remote API.
- [ ] Проверка client certificate, EKU, chain, expiry, revocation и registry status.
- [ ] Прикладной CMS/CAdES SignedData для сообщений клиента и сервера.
- [ ] CMS EnvelopedData или согласованный CryptoPro GOST envelope для адресного шифрования.
- [ ] Клиент подписывает запрос и шифрует его на серверный encryption certificate.
- [ ] Сервер подписывает ответ и шифрует его на клиентский encryption certificate.
- [ ] Canonical payload, messageId, requestId, timestamps, expiry, sender/recipient/key IDs.
- [ ] Anti-replay, wrong-recipient, tampering и key rollover tests.
- [ ] Согласованные алгоритмы, контейнеры и interoperability test vectors.
- [ ] mTLS остаётся обязательным и не заменяется прикладной защитой сообщений.

**Выход этапа:** запросы и ответы имеют проверяемое авторство, целостность и конфиденциальность на уровне транспорта и сообщения.

## Этап 8. Logging и audit

- [ ] errors/YYYY/MM/DD — отдельные дневные файлы ошибок.
- [ ] interactions/YYYY/MM/DD — отдельные дневные файлы взаимодействий.
- [ ] service/YYYY/MM/DD — старт, остановка, health и recovery события.
- [ ] Ошибки логируются всегда.
- [ ] Interaction logging включается/выключается отдельно в admin UI.
- [ ] Audit операций подписи и PKI management нельзя отключить.
- [ ] operationId, correlationId, clientId, timestamps, duration и safe error context.
- [ ] Редактирование PIN, ключей, токенов, документов и decrypted payload.
- [ ] ACL, retention, rotation, disk-full handling и export diagnostics.
- [ ] Тесты повреждения/недоступности каталога логов и переполнения диска.

**Выход этапа:** диагностируемый сервис без утечки секретов и содержимого документов.

## Этап 9. Административная Flutter-панель

- [ ] Dashboard: служба, uptime, endpoint, версия и health.
- [ ] CryptoPro status: CSP providers, CAdES Runtime, store и key probe.
- [ ] Ссылки на официальные CSP/SDK/Runtime дистрибутивы и инструкция установки.
- [ ] Trust store: root/intermediate, сроки, chain, CRL/OCSP и установка после подтверждения.
- [ ] Clients: список, роли, статус, последний запрос и сертификаты.
- [ ] Server certificate: просмотр, CSR, renewal и expiry warnings.
- [ ] Client certificates: просмотр, повторный выпуск, renewal и revoke.
- [ ] Logs: просмотр, фильтр, поиск по operationId/clientId и экспорт.
- [ ] Отдельные switches для error diagnostics и interaction logging.
- [ ] Settings: endpoint, TLS, concurrency, retention и service account diagnostics.
- [ ] Admin authorization; CA/private keys недоступны Flutter UI.
- [ ] Flutter unit/widget tests.

**Выход этапа:** администратор управляет жизненным циклом службы и клиентских сертификатов без ручного редактирования конфигурации.

## Этап 10. Installer и производственной эксплуатации acceptance

- [ ] Windows Service install/upgrade/uninstall tests.
- [ ] Integration runner с установленными CryptoPro CSP и CAdES Runtime.
- [ ] Совместимость Windows 10/11 и Windows Server отдельно.
- [ ] Поддерживаемые токены, CSP, SDK, Runtime и лицензии в compatibility matrix.
- [ ] Code signing бинарников и установщика.
- [ ] Installer prerequisites и проверка конфигурации service identity.
- [ ] Upgrade/rollback и восстановление после сбоя.
- [ ] Security review, threat model и penetration tests API.
- [ ] Runbook, troubleshooting, backup/recovery и release manifest.
- [ ] Приёмочный отчёт по всем обязательным сценариям.

## Release gate

Репозиторий считается завершённым только когда все этапы 1–10 прошли проверки. Нельзя объявлять готовность по наличию кода или документации. Реальные CryptoPro операции, Windows Service identity, PKI enrollment, mTLS, message protection и логи должны быть проверены на целевой Windows конфигурации.

Модуль НетрИки разрабатывается только после прохождения этого критерии выпуска.
