# Installer 2.0: аудит текущей реализации

**Актуальность:** документ отражает текущую реализацию ветки Installer 2.0. Исторические WinForms и multi-SDK варианты не являются текущим release path.

## Решение

Для Server и Client используются отдельные Inno Setup сценарии:

- `installer/Inno/Server.iss`
- `installer/Inno/Client.iss`

Графические установщики отвечают за wizard, копирование файлов, запись установки и uninstall. Серверные операции Windows Service, service identity, ACL и firewall выполняет отдельный .NET 10 helper `Medialog.ServiceProvisioner.exe`.

## Текущая архитектура сборки

Канонические deployment builders:

- `scripts/build-server.ps1` -> `artifacts/local/server/`
- `scripts/build-client.ps1` -> `artifacts/local/client/`

Сценарии установщиков:

- `scripts/build-server-installer.ps1` — вызывает server builder, подготавливает staging, публикует ServiceProvisioner и компилирует Server.iss.
- `scripts/build-client-installer.ps1` — вызывает client builder и компилирует Client.iss.
- `scripts/build-all-installers.ps1` — запускает оба сценария последовательно и создаёт SHA-256 release manifest.
- `installer/scripts/build-release-artifacts.ps1` — backward-compatible entry point, делегирующий общему сценарию.

Подробные команды и состав артефактов: [Installer Build Guide](../docs/INSTALLER_BUILD_GUIDE.md).

## Native Bridge и CryptoPro SDK

Текущая сборка создаёт **один x64 Native Bridge** против общего CryptoPro ЭЦП SDK 2.0.15273:

- `docs/pki_sdk_docs/SDK/include/cades.h`
- `docs/pki_sdk_docs/SDK/lib/amd64/cades.lib`

Bridge помещается в `artifacts/local/server/native-bridge/cryptopro_native_bridge.exe`. Текущий Server Setup не собирает четыре версии Bridge по CSP SDK и не выбирает бинарник по версии CSP. Старые описания такого варианта считать историческими.

На целевой машине требуется CryptoPro CSP x64. Серверный установщик включает `cades-x64.msi` и устанавливает CAdES C API Runtime только если предварительная проверка Bridge сообщает об отсутствующей CAdES Runtime/Side-by-Side dependency. CSP и лицензия в установщик не входят. `cadescom-x64.msi` не является заменой C API Runtime.

## Текущая реализация Server Setup

- Inno Setup требует UAC elevation и поддерживает Windows x64.
- Мастер собирает bind IP, advertised DNS/IP и HTTPS port. При первой установке advertised DNS/IP по умолчанию равен имени компьютера; `localhost` из пакетного development appsettings не перезаписывает значение. Настройки действующей службы и сохранённая конфигурация ProgramData при переустановке сохраняются.
- До остановки существующей службы выполняется Native Bridge preflight.
- При необходимости устанавливается x64 CAdES Runtime, после чего preflight повторяется.
- Внутреннее имя Windows-службы: `MedialogSign`.
- Мастер предлагает `NT SERVICE\MedialogSign` (по умолчанию), `LocalSystem` или обычную локальную/доменную учётную запись.
- Для пользовательской identity пароль запрашивается отдельным masked WinForms prompt в ServiceProvisioner и передаётся непосредственно в SCM через unmanaged buffer; пароль не передаётся в аргументах процесса и не сохраняется в файлах/логах.
- ServiceProvisioner назначает пользовательской identity право `SeServiceLogonRight` через LSA API.
- При обновлении существующей `MedialogSign` настроенная ранее identity сохраняется, независимо от выбора в мастере.
- Helper включает Service SID типа `UNRESTRICTED`, применяет ACL по SID службы, регистрирует и запускает службу.
- При обновлении legacy-служба `MedialogSigningService` останавливается; она остаётся зарегистрированной, но её автозапуск отключается для безопасного отката.
- Helper настраивает firewall rule и ждёт HTTPS `/api/v1/health`.
- После health check ServiceProvisioner проверяет публичную цепочку и устанавливает Root CA в `LocalMachine\\Root`, Issuing CA в `LocalMachine\\CA`. В machine stores импортируются только публичные сертификаты без private keys; ключи и TLS leaf остаются в `CurrentUser\\MY` службы.
- Публичные копии для повторных обновлений сохраняются в защищённом `%ProgramData%\\Medialog\\SigningService\\trust`. ACL допускает SYSTEM/Administrators и явно запрещает доступ Service SID `NT SERVICE\\MedialogSign`, включая LocalSystem service token.
- После успешного health check итоговая страница показывает advertised URL, localhost, 127.0.0.1, имя компьютера, определённое DNS/FQDN и активные IPv4-адреса сетевых интерфейсов.
- Существующая конфигурация резервируется и объединяется с defaults; ProgramData сохраняется при обычном удалении.

ServiceProvisioner включает в TLS SAN advertised name, имя компьютера, DNS/FQDN, IPv4/IPv6 активных сетевых интерфейсов, localhost, 127.0.0.1 и ::1. Link-local/APIPA, multicast, unspecified и loopback интерфейсы исключаются, loopback имена/адреса добавляются отдельно. IP записываются как IPAddress SAN, DNS-имена — как DNS SAN. При изменении списка SAN существующий leaf перевыпускается с тем же CNG-ключом и Issuing CA. Сетевой доступ всё равно зависит от маршрута, TCP-порта и Windows Firewall.

Health check не подтверждает доступ к приватному ключу и реальное подписание. Native Bridge определяет тип identity по SID процесса: для обычной пользовательской учётной записи открывает `CurrentUser\MY`, для `NT SERVICE` и встроенных системных identity открывает `LocalMachine\MY`. Сертификат должен быть связан с контейнером соответствующего типа и доступен фактической identity. Внутренние Root CA, Issuing CA и TLS-сертификат остаются в `CurrentUser\MY` процесса службы.

`GET /api/v1/admin/diagnostics` показывает service identity, SID, тип учётной записи, фактический профиль, выбранное хранилище, соответствие выбора Native Bridge, доступность хранилищ и runtime. `GET /api/v1/admin/certificates` перечисляет сертификаты подписантов из автоматически выбранного хранилища. `POST /api/v1/admin/diagnostics/signing-test/{thumbprint}` выполняет CAdES-BES detached sign + verify внутри процесса службы и является обязательным тестом ключа.

## Текущая реализация Client Setup

- Flutter Windows x64 Release bundle упаковывается целиком.
- Установка для текущего пользователя по умолчанию использует LocalAppData и не требует elevation.
- Установка для всех пользователей использует Program Files и требует UAC.
- Создаются Start Menu shortcut и необязательный desktop shortcut.
- Обычное удаление сохраняет пользовательские настройки; отдельная полная очистка удаляет client-owned settings directory.
- Клиент использует WinHTTP/HTTPS/mTLS и сертификат текущего пользователя из `CurrentUser\MY`.

Установщик не генерирует клиентский private key/CSR, не устанавливает Root CA и не выполняет enrollment. Эти шаги остаются отдельным PKI onboarding процессом.

## Сохранение данных и удаление

Server:
- обычное удаление удаляет службу, продуктовую firewall rule и бинарные файлы, но сохраняет ProgramData, PKI, закрытые ключи и установленные Medialog machine-trust сертификаты;
- full cleanup удаляет базу данных, настройки, логи и резервные копии, но сохраняет `pki/`, `trust/`, `data/pki-lifecycle.json`, закрытые ключи и machine trust;
- при полной переустановке программный каталог очищается перед копированием нового payload; PKI и identity службы сохраняются;
- режим обновления разрешается только при `FileVersion(installed) < FileVersion(package)`; сравнение выполняется дважды и блокирует равную/более старую сборку;
- Виртуальная service identity не создаёт локального пользователя и не требует отдельного управления паролем или `SeServiceLogonRight`.

Client:
- обычное удаление сохраняет пользовательские настройки;
- full cleanup удаляет каталог настроек приложения, но не сертификаты Windows.

## Критические security gates

1. **Service identity и private key access.** Внутренняя PKI службы использует `CurrentUser\MY`; хранилище сертификатов подписантов выбирается по SID фактической identity (`CurrentUser\MY` для обычного пользователя, `LocalMachine\MY` для `NT SERVICE`/системных identity). Нужно доказать доступ к CryptoPro CSP, CAdES и соответствующему контейнеру ключа под конечной identity, включая Session 0 и токены. Обязателен `POST /api/v1/admin/diagnostics/signing-test/{thumbprint}`.
2. **Root CA private key.** Текущий `PkiBootstrapService` оставляет Root CA private key online в bootstrap. Комментарий в исходнике требует перенести его в отдельную offline/admin identity до production. Это не решается установщиком.
3. **Client trust and enrollment.** Root CA fingerprint должен быть проверен независимым каналом. Автоматический мастер выпуска/установки клиентского сертификата не входит в текущий installer flow.
4. **Backups and recovery.** ProgramData backup не равен резервной копии CNG/CryptoPro private keys. Нужен отдельный проверенный план восстановления PKI и signing keys.

## Приёмка

Не считать релиз принятым только по факту компиляции Inno Setup или успешного health endpoint. До production проверить:

- Server и Client Setup на чистых целевых Windows x64 машинах.
- Client per-user/per-machine, upgrade, normal uninstall и full cleanup.
- Server first install с NT SERVICE\MedialogSign, создание Service SID и ACL, занятый порт, preflight failure, upgrade с legacy-службой и старым локальным профилем, rollback, отмену и uninstall.
- Все три режима обслуживания: полная переустановка очищает Program Files и SQLite/settings, но сохраняет PKI/ключи/trust/service identity; переустановка с сохранением данных сохраняет SQLite/settings; upgrade разрешён только при строго меньшей установленной FileVersion.
- Версионные сценарии upgrade: installed ниже package (разрешено), равно package (запрещено), выше package (запрещено), отсутствующая/невалидная FileVersion (запрещено). Проверить, что версия в EXE совпадает с AppVersion Setup.
- Reboot persistence и сохранность ProgramData.
- TLS SAN, Root CA trust, mTLS и роли.
- CryptoPro CSP/CAdES, выбранное по типу identity хранилище signer certificates, ACL private key и реальную CAdES подпись/проверку через signing self-test endpoint под service identity.
- Session 0, hardware token, PIN и поведение после reboot/RDP/logoff.
- Authenticode signing итоговых EXE, если доступен release signing certificate.

Сборка выполняется локально на Windows по [Installer Build Guide](../docs/INSTALLER_BUILD_GUIDE.md). Развёртывание описано в [Windows Deployment Guide](../docs/WINDOWS_DEPLOYMENT_GUIDE.md).



### Режимы обслуживания Server Setup

При обнаружении существующей службы мастер предлагает полную переустановку, переустановку с сохранением данных и обновление. Полная переустановка очищает Program Files и прикладное состояние (SQLite registry, настройки, логи, backups), но сохраняет `pki/`, `trust/`, `data/pki-lifecycle.json`, сертификаты и закрытые ключи Medialog, машинные записи доверия и сертификаты подписантов CryptoPro. Переустановка с сохранением данных оставляет всю базу и конфигурацию. Обновление доступно только при строго меньшей установленной числовой FileVersion; неизвестная версия блокирует операцию. Версия пакета задаётся через `-ProductVersion` в `build-server-installer.ps1`/`build-all-installers.ps1` и штампуется в EXE и Inno Setup.
