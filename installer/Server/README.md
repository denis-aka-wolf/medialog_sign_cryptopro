# Server Setup 2.0

Актуальный Inno Setup сценарий: `installer/Inno/Server.iss`. Установщик включает self-contained Signing Service, один x64 Native Bridge, .NET 10 ServiceProvisioner и x64 CAdES C API Runtime MSI.

Подробные инструкции:
- [Сборка инсталляторов](../../docs/INSTALLER_BUILD_GUIDE.md)
- [Развёртывание сервера и клиента](../../docs/WINDOWS_DEPLOYMENT_GUIDE.md)
- [Аудит и приёмочные требования](../INSTALLER_2_0_AUDIT.md)

## Требования CryptoPro

Целевая серверная машина должна иметь:
- CryptoPro CSP x64, установленный, лицензированный и настроенный.
- CryptoPro CAdES C API Runtime x64. Server Setup включает `docs/pki_sdk_docs/SDK/bin/cades-x64.msi` и устанавливает его автоматически, если Native Bridge preflight определяет отсутствие Runtime или Side-by-Side dependency.
- Доступный выбранной service identity сертификат подписанта и закрытый ключ, если сервер должен выполнять подписание.

Отдельный Microsoft Visual C++ Redistributable для Native Bridge не требуется: Bridge собран со статически подключённым MSVC runtime.

Полный developer package `cadessdk_2.0.15273.msi` не является runtime prerequisite сервера и намеренно не устанавливается. Он не заменяет x64 C API Runtime. `cadescom-x64.msi` также не является заменой, поскольку Bridge использует C API, а не COM.

CryptoPro CSP не входит в репозиторий и не устанавливается автоматически. Распространять bundled CAdES Runtime MSI можно только в соответствии с лицензией CryptoPro.

## Preflight

До остановки/изменения существующей службы Setup запускает Native Bridge в режиме status. Проверяется загрузка CAdES DLL и наличие хотя бы одного CryptoPro CSP provider.

Если обнаружена отсутствующая CAdES Runtime/Side-by-Side dependency, Setup запускает bundled `cades-x64.msi` без интерфейса с `/qn /norestart`, сохраняет MSI log в `%ProgramData%\Medialog\SigningService\logs\cades-runtime-install.log` и повторяет preflight. Отсутствие CSP provider и прочие ошибки приводят к остановке установки без попытки заменить CSP. Ошибка 14001 относится к Side-by-Side activation; 0xC000007B обычно указывает на архитектуру или бинарный формат.

Та же проверка повторяется ServiceProvisioner перед настройкой службы. Это machine-level preflight под elevated installer identity. Он не доказывает, что service identity может открыть пользовательское хранилище сертификатов или закрытый ключ.

## Права администратора

Inno Setup объявляет `PrivilegesRequired=admin` и требует UAC elevation. ServiceProvisioner дополнительно проверяет administrator role. Автоматический silent Native Bridge preflight не показывает предупреждение о повышении прав, чтобы не блокировать работу Inno Setup.

## Учётная запись службы

На странице «Учётная запись Windows-службы» можно выбрать виртуальную учётную запись `NT SERVICE\MedialogSign` (вариант по умолчанию), `LocalSystem` или обычную локальную/доменную учётную запись. Для пользовательской identity мастер запрашивает имя, а ServiceProvisioner отдельно показывает защищённое поле пароля. Пароль передаётся непосредственно в Windows Service Control Manager через unmanaged buffer, не помещается в аргументы процесса и не записывается в конфигурацию, логи или release manifest. ServiceProvisioner назначает выбранному пользователю локальное право `SeServiceLogonRight` через LSA API. Установка выполняется только с административными правами.

При обновлении уже существующей службы `MedialogSign` её настроенная учётная запись сохраняется. Это позволяет не сбрасывать пользовательскую identity на виртуальную при последующих обновлениях. ServiceProvisioner включает Service SID типа `UNRESTRICTED` и назначает ACL ProgramData/Program Files через SID службы.

Диагностика ServiceProvisioner показывает имя и тип настроенной учётной записи. Диагностика Signing Service дополнительно определяет тип по SID фактического процесса:
- `VirtualServiceAccount`: виртуальная учётная запись `NT SERVICE\...`;
- `UserAccount`: обычная локальная или доменная учётная запись;
- `BuiltInServiceAccount`: LocalSystem, LocalService или NetworkService.

Native Bridge выбирает хранилище сертификата подписанта автоматически: `CurrentUser\MY` для обычной пользовательской identity; `LocalMachine\MY` для виртуальных и встроенных системных identity. Внутренние Root CA, Issuing CA и TLS-сертификат службы по-прежнему находятся в `CurrentUser\MY` процесса службы. Для пользовательской identity требуется доступный загруженный профиль и пользовательский контейнер CryptoPro; для `NT SERVICE` требуется машинный контейнер и ACL на закрытый ключ.

При переходе со старой версии прежняя локальная учётная запись `.\MedialogSign` и её профиль автоматически не удаляются и не переносятся. Не удаляйте их, пока не выполнены backup, миграция/перевыпуск ключей и тестовая подпись под конечной identity.

## Размещение и сохранение данных

- Бинарные файлы: `%ProgramFiles%\Medialog\SigningService`.
- Mutable state, SQLite registry, PKI lifecycle state: `%ProgramData%\Medialog\SigningService\data`.
- Логи: `%ProgramData%\Medialog\SigningService\logs`.
- Резервные копии: `%ProgramData%\Medialog\SigningService\backups`.

Helper применяет ACL по SID service identity: чтение/выполнение для каталога приложения и Modify для ProgramData. При обновлении существующий `appsettings.json` резервируется, сохраняется и объединяется с новыми defaults. Настройки bind/port/advertised name подставляются из мастера.

## Проверка после установки

При новой установке используется выбранная в мастере identity (по умолчанию виртуальная `NT SERVICE\MedialogSign`); при обновлении сохраняется уже настроенная identity. Установщик ждёт HTTPS `/api/v1/health`. Только после успешного health check помощник формирует данные для последней страницы мастера. Она показывает основной advertised URL, `localhost`, `127.0.0.1`, имя компьютера, полное DNS-имя (если его удалось определить) и активные IPv4-адреса сетевых интерфейсов. Для каждого адреса указывается HTTPS и настроенный порт. При ошибке запуска/health check успешная страница не показывается.

Health подтверждает запуск приложения и HTTPS endpoint, но не реальную доступность ключей и не успешное CAdES-подписание. Серверный TLS leaf содержит единый SAN-набор: advertised DNS/IP, имя компьютера, доступное DNS/FQDN-имя, localhost, 127.0.0.1 и все активные IPv4-адреса сетевых интерфейсов. Loopback интерфейсы, APIPA/link-local, multicast и unspecified адреса интерфейсов исключаются. IPv6 не включается, пока Kestrel настроен на IPv4 bind (0.0.0.0). При изменении адресов Windows NetworkChange event инициирует проверку; если SAN изменился, leaf перевыпускается с тем же непередаваемым CNG-ключом и прежней Issuing CA.

Публичные Root CA и Issuing CA сохраняются в `%ProgramData%\\Medialog\\SigningService\\pki\\root-ca.cer` и `issuing-ca.cer`. После успешного HTTPS health check elevated ServiceProvisioner проверяет Subject, CA Basic Constraints, Key Usage и криптографическую цепочку, затем устанавливает публичный Root CA в `LocalMachine\\Root`, а Issuing CA в `LocalMachine\\CA`. Приватные ключи CA и TLS leaf не экспортируются и не перемещаются: они остаются в `CurrentUser\\MY` контекста службы. Защищённые публичные копии для последующих обновлений хранятся в `%ProgramData%\\Medialog\\SigningService\\trust`; ACL каталога разрешает доступ SYSTEM и Administrators, но явно запрещает доступ Service SID `NT SERVICE\\MedialogSign`, в том числе когда служба запущена под LocalSystem. Уже существовавший вручную сертификат с тем же thumbprint не помечается как принадлежащий установщику и не удаляется при деинсталляции. При обновлении защищённые thumbprint сверяются с активной PKI службы; при несовпадении установка останавливается, автоматическая замена Root CA запрещена.

Итоговая страница показывает SHA-256 отпечаток Root CA. Установка Root CA на сервере не распространяет доверие на клиентские ПК. На каждом клиенте Root CA по-прежнему должен быть установлен после независимой проверки fingerprint; операция «Установить доверие» импортирует Root CA в `CurrentUser\\Root` и Issuing CA в `CurrentUser\\CA`. Проверка TLS-сертификата и имени узла остаётся включённой.

Правило Windows Firewall открывает выбранный TCP-порт для локальной подсети во всех профилях сети. Внешние ACL, маршрутизация и DNS по-прежнему должны быть настроены отдельно. Наличие SAN не гарантирует сетевую доступность: нужны маршрут и разрешённый TCP-порт.

После установки требуется:
1. Проверить службу и сетевую доступность.
2. Выполнить административную диагностику под конечной service identity.
3. Проверить загрузку CryptoPro CSP provider и CAdES DLL в service process context.
4. Проверить `identityType` и `signerCertificateStoreLocation` в административной диагностике. Установить сертификат в выбранное хранилище и связать его с пользовательским или машинным контейнером CryptoPro соответственно.
5. Убедиться, что фактическая identity службы имеет право чтения/использования закрытого ключа.
6. Выполнить реальную тестовую подпись и проверку через Signing API, затем повторить тест после reboot.

Ярлык «Диагностика сервера» запускает ServiceProvisioner с параметром `--diagnostics`.

## Разделение хранилищ сертификатов

Native Bridge для CAdES-подписания выбирает хранилище по SID процесса. Для обычной пользовательской identity это `CurrentUser\MY` и пользовательский контейнер CryptoPro; для `NT SERVICE` и встроенных системных identity это `LocalMachine\MY` и машинный контейнер. Для виртуальной identity право использования закрытого ключа назначается `NT SERVICE\MedialogSign`. Нельзя автоматически назначать ACL на произвольный путь контейнера: CryptoPro поддерживает разные типы носителей и провайдеров, поэтому права проверяются на фактическом контейнере.

Внутренние Root CA, Issuing CA и TLS-сертификат HTTPS-сервера остаются в `CurrentUser\MY` контекста службы и управляются `PkiBootstrapService`. Не смешивать эти сертификаты с сертификатами подписантов документов.

Административная диагностика `GET /api/v1/admin/diagnostics` определяет тип фактической identity службы по SID. Для обычной пользовательской учётной записи Native Bridge использует `CurrentUser\MY`; для `NT SERVICE\...` и встроенных системных identity используется `LocalMachine\MY`. Внутренняя PKI/TLS службы остаётся в `CurrentUser\MY`. Диагностика показывает выбранное хранилище и сверяет его с Native Bridge. `GET /api/v1/admin/certificates` перечисляет сертификаты из выбранного хранилища.

Для проверки фактического доступа к ключу добавлен endpoint `POST /api/v1/admin/diagnostics/signing-test/{thumbprint}`. Он создаёт временный документ, подписывает его CAdES-BES detached и проверяет подпись в контексте процесса службы. Запрос требует mTLS-клиентский сертификат с ролью Admin. Это и есть решающая проверка под фактической identity службы; повторить её после перезагрузки Windows.

## PKI security gate

Текущий PKI bootstrap создаёт/использует Root CA, Issuing CA и TLS certificate в Windows user context службы. В исходнике `PkiBootstrapService` отмечено, что Root CA private key остаётся online в bootstrap и должен быть перенесён в отдельную offline/admin identity до production. Это отдельный обязательный security gate, а не функция инсталлятора.

## Удаление

Обычное удаление останавливает и удаляет службу, принадлежащее продукту firewall rule и установленные самим ServiceProvisioner публичные CA-сертификаты из `LocalMachine\Root` и `LocalMachine\CA`. `%ProgramData%\Medialog\SigningService` и копия конфигурации сохраняются для последующей установки. При обычном удалении защищённая папка `trust` сохраняется вместе с ProgramData для безопасной последующей переустановки; full cleanup удаляет её вместе с остальными данными. Сертификаты, уже находившиеся в системных хранилищах и не помеченные установщиком, не удаляются. Full cleanup выполняется отдельным ярлыком, требует подтверждения и удаляет ProgramData. Закрытые ключи Windows/CryptoPro автоматически не удаляются. Виртуальная service identity не создаёт локального пользователя и не требует отдельного управления паролем.

## Режимы переустановки и обновления

Если на компьютере уже зарегистрирована служба Medialog Sign, мастер предлагает три режима:

1. **Полная переустановка** очищает каталог предыдущей версии, базу данных, пользовательские настройки, логи и резервные копии приложения. После очистки создаются новая конфигурация и пустая база данных.
2. **Переустановка с сохранением данных** заменяет программные файлы и пересоздаёт конфигурацию службы, сохраняя базу данных, настройки, PKI и прочее состояние ProgramData.
3. **Обновление** разрешено только если версия установленного `Medialog.SigningService.exe` строго ниже версии нового пакета. Сравнение выполняется по числовому FileVersion. Равная, более высокая или неопределяемая версия блокирует обновление до остановки службы и изменения файлов. Проверка повторяется непосредственно перед обслуживанием.

Во всех трёх режимах сохраняются:
- Root CA, Issuing CA и TLS-сертификаты Medialog;
- их закрытые ключи в Windows/CNG-хранилищах;
- публичные копии CA в `ProgramData\\Medialog\\SigningService\\pki` и защищённые копии в `trust`;
- записи доверия Medialog в `LocalMachine\\Root` и `LocalMachine\\CA`;
- сертификаты подписантов и ключи CryptoPro.

Полная переустановка дополнительно сохраняет `data/pki-lifecycle.json`, поскольку он связывает состояние PKI с существующими ключами и сертификатами. База реестра клиентов и остальные файлы каталога `data` удаляются. Поэтому после полной переустановки клиентские регистрации/учётные записи базы потребуется создать заново, но TLS-доверие к серверу не должно требовать повторной установки Root CA.

Версия пакета задаётся при сборке параметром `-ProductVersion`. Примеры:

```powershell
.\\scripts\\build-server-installer.ps1 -ProductVersion 2.1.0
.\\scripts\\build-all-installers.ps1 -ProductVersion 2.1.0
```

Эта версия одновременно записывается в сборку Signing Service и в метаданные Inno Setup. Не выпускайте новую сборку с прежней версией, если ожидается, что режим «Обновление» отличит её от уже установленной.
