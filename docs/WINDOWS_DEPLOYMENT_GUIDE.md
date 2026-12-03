# Развёртывание Medialog Sign CryptoPro: сервер и клиент Windows

## 1. Схема

Medialog Sign CryptoPro состоит из двух отдельных установок.

- **Server Setup** устанавливается на Windows x64 сервер. Он разворачивает ASP.NET Core Signing Service как Windows-службу, Native Bridge и helper настройки службы. Сервер взаимодействует с CryptoPro CSP/CAdES и выполняет подписание.
- **Client Setup** устанавливается на рабочие станции операторов. Это Flutter Windows приложение, обращающееся к серверу по HTTPS с mTLS. Клиент не выполняет CAdES-подписание локально и не требует CryptoPro CSP.

~~~text
Оператор Windows
   |
   v
Medialog Sign Client
   | HTTPS + mTLS
   | клиентский сертификат из CurrentUser\MY
   v
Windows Server: MedialogSign
   | выбранная service identity и её профиль Windows
   v
Native Bridge (отдельный процесс)
   |
   v
CryptoPro CAdES C API Runtime x64 + CryptoPro CSP x64
   |
   v
Сертификат подписанта и закрытый ключ,
доступные контексту Windows-службы
~~~

Клиентский mTLS-сертификат и сертификат подписанта CryptoPro выполняют разные роли. Первый аутентифицирует клиент в API. Второй используется серверным процессом для CAdES-подписи.

## 2. Подготовка целевого сервера

### 2.1. Системные требования

- Windows x64. Конкретную редакцию/сборку сверять с матрицей совместимости и результатами испытаний релиза.
- Отдельная установка .NET Runtime на сервере не требуется: Signing Service, ServiceProvisioner и AdminBootstrap публикуются self-contained.
- Локальные права администратора для установки, настройки службы, ACL и firewall.
- Диск для Program Files и %ProgramData%.
- Свободный TCP-порт HTTPS.
- Корректное системное время.
- Для production — DNS-имя, доступное клиентским машинам и совпадающее с SAN серверного TLS-сертификата.

### 2.2. CryptoPro

Обязательно:
1. Установить CryptoPro CSP x64 подходящей версии.
2. Активировать/проверить лицензию и конфигурацию CSP.
3. Убедиться, что CryptoPro provider зарегистрирован и доступен в 64-разрядном контексте Windows.
4. Подготовить сертификат подписанта и связанный закрытый ключ в контексте service identity, если сервер должен подписывать документы.

CSP не входит в репозиторий и не устанавливается Server Setup автоматически.

Установщик включает cades-x64.msi. До остановки или изменения существующей службы Setup запускает x64 Native Bridge в режиме status. Проверка должна увидеть загруженную CAdES DLL и как минимум один CryptoPro CSP provider. Если preflight сообщает об отсутствующем CAdES Runtime или Side-by-Side dependency, Setup запускает MSI без интерфейса и повторяет проверку. При другой ошибке установка прерывается. MSI-журнал: %ProgramData%\Medialog\SigningService\logs\cades-runtime-install.log.

Полный developer MSI cadessdk_2.0.15273.msi не нужен целевому серверу. cadescom-x64.msi не заменяет cades-x64.msi.

### 2.3. Сертификат подписанта и закрытый ключ

Native Bridge определяет тип identity по SID фактического процесса и выбирает хранилище автоматически:
- обычная пользовательская учётная запись (`DOMAIN\user` или `.\user`): сертификат подписанта размещается в `CurrentUser\MY` профиля этой учётной записи и связывается с её пользовательским контейнером CryptoPro;
- виртуальная учётная запись `NT SERVICE\MedialogSign` или встроенная системная identity: сертификат размещается в `LocalMachine\MY`, связывается с машинным контейнером CryptoPro, а `NT SERVICE\MedialogSign` получает право чтения/использования закрытого ключа через «Управление закрытыми ключами»;
- для аппаратного токена отдельно проверяются драйвер, доступность контейнера в Session 0 и сценарий PIN. Интерактивный PIN prompt нельзя считать доступным службе;
- после установки требуется фактическая тестовая подпись под service identity. Наличие сертификата или hasPrivateKey не заменяет реальную операцию.

Внутренние Root CA, Issuing CA и TLS-сертификат HTTPS-сервера остаются в CurrentUser\MY контекста службы. Не смешивайте их с сертификатами подписантов.

Не копируйте закрытые ключи в папку приложения и не помещайте пароли/PIN в appsettings, командную строку или логи.

## 3. Установка сервера

Запустить Medialog-Server-Setup.exe от имени администратора. Установщик x64 и требует UAC elevation. Если ServiceProvisioner запускается отдельно без повышенного administrator token, он показывает предупреждение о необходимости повторного запуска от имени администратора; операция установки без elevation всё равно будет отклонена. Автоматический silent preflight не показывает это предупреждение.

### 3.1. Сетевые параметры

Мастер предлагает:
- **Bind IP** — локальный IP интерфейс, на котором служба принимает подключения. Значение по умолчанию 0.0.0.0 означает все IPv4 интерфейсы.
- **Advertised DNS/IP** — имя/IP, которое будут использовать клиенты и которое включается в SAN серверного TLS-сертификата. По умолчанию используется имя компьютера.
- **HTTPS port** — по умолчанию 8443.

Указывайте реальный DNS hostname, если клиенты будут подключаться по DNS. Если подключение выполняется по IP, IP должен быть добавлен как IP SAN. Не используйте wildcard, 0.0.0.0 или имя, которое не разрешается с клиентских машин.

Убедитесь, что порт свободен. Разрешите входящий TCP на выбранный порт в сетевом firewall между клиентами и сервером. Установщик создаёт собственное правило Windows Defender Firewall для порта службы; внешние сетевые ACL/firewall настраиваются отдельно.

При обновлении действующей службы параметры считываются из её appsettings.json и подставляются в мастер. Основной адрес клиента хранится отдельно в `SigningService:Pki:AdvertisedServerName`, поскольку `ServerDnsNames` содержит также `localhost`, loopback и автоматически обнаруженные адреса. Для старых конфигураций, где отдельного поля ещё нет и первым SAN указан `localhost`/loopback, мастер подставляет имя компьютера. После обычного удаления сохранённая конфигурация ProgramData используется при переустановке. При первой установке пакетный appsettings.json с development-значением `localhost` не импортируется: поле DNS остаётся заполненным именем компьютера, полученным от Windows. Проверьте значения до продолжения.

### 3.2. Учётная запись службы

Мастер Server Setup предлагает три варианта identity для службы `MedialogSign`:
- `NT SERVICE\MedialogSign` — виртуальная учётная запись Windows, выбранная по умолчанию. Не создаёт локального пользователя и не требует пароля.
- `LocalSystem` — встроенная системная учётная запись с широкими локальными полномочиями. Используйте только если это осознанное требование инфраструктуры.
- Обычная локальная или доменная учётная запись. Укажите `DOMAIN\user`, `.\user` или UPN. Пароль запрашивается отдельным защищённым окном ServiceProvisioner, не передаётся через командную строку и не сохраняется в конфигурации/логах. ServiceProvisioner назначает право `SeServiceLogonRight` через LSA API.

При обновлении существующей службы `MedialogSign` её фактическая identity сохраняется. Выбор в мастере применяется только при первоначальной регистрации службы. При миграции с legacy-службы `MedialogSigningService` ServiceProvisioner считывает её фактическую identity и использует её для новой службы, чтобы сохранить доступ к существующим PKI-ключам. Для обычной локальной/доменной учётной записи пароль запрашивается заново и проверяется перед регистрацией новой службы. Старый локальный пользователь и профиль не удаляются. После миграции обязательно выполните тестовую подпись под новой службой.

Установщик включает Service SID типа `UNRESTRICTED`, получает SID `NT SERVICE\MedialogSign` и назначает ему ACL:
- Read/Execute для каталога приложения в Program Files;
- Modify для `%ProgramData%\Medialog\SigningService`, включая data, logs и backups.

При обновлении прежняя служба с внутренним именем `MedialogSigningService` останавливается. Установщик регистрирует новую службу `MedialogSign`; старую службу оставляет зарегистрированной, но отключает её автозапуск для безопасного отката.

Служба работает в контексте фактически настроенной Windows identity. Внутренние Root CA, Issuing CA и TLS-сертификат службы используют CurrentUser\MY этого процесса. Native Bridge выбирает хранилище сертификатов подписантов по SID: для обычной пользовательской учётной записи это CurrentUser\MY и её пользовательский контейнер CryptoPro; для NT SERVICE и встроенных системных identity это LocalMachine\MY и машинный контейнер. Установка CryptoPro CSP, наличие сертификата у администратора или успешный machine-level preflight не доказывают, что служба может открыть private key. После установки используйте административную диагностику и signing self-test endpoint.

### 3.3. Что делает установщик

1. Проверяет пакет, сетевые параметры, доступность порта и CryptoPro Bridge.
2. Выполняет CryptoPro preflight до остановки существующей службы.
3. При необходимости устанавливает CAdES Runtime x64 и повторяет preflight.
4. При обновлении останавливает прежнюю службу.
5. Копирует приложение и Native Bridge.
6. Helper объединяет новые defaults с существующим appsettings.json, создаёт резервную копию конфигурации и сохраняет пользовательские значения.
7. Создаёт каталоги данных, логов и резервных копий в ProgramData.
8. Применяет ACL для service identity.
9. Регистрирует/обновляет Windows-службу и правило firewall.
10. Запускает службу и ждёт HTTPS /api/v1/health.

После успешного health check ServiceProvisioner формирует данные для последней страницы мастера. На ней отображаются:
- основной advertised DNS/IP URL;
- `https://localhost:<port>` и `https://127.0.0.1:<port>`;
- имя компьютера и полное DNS/FQDN-имя, если его удалось определить;
- все обнаруженные активные IPv4-адреса сетевых интерфейсов (кроме loopback, APIPA/link-local и multicast).

Серверный TLS leaf-сертификат содержит SAN для advertised DNS/IP, localhost, 127.0.0.1, имени компьютера, доступного FQDN и всех активных IPv4-адресов на момент выпуска. Это один сертификат, используемый Kestrel на всех IPv4-интерфейсах. При событии изменения сетевых адресов PKI lifecycle пересчитывает SAN и перевыпускает leaf с тем же непередаваемым CNG-ключом и прежней Issuing CA, если набор имён изменился. Дополнительная периодическая проверка выполняется по настроенному интервалу.

Адреса обнаруживаются на целевой машине непосредственно во время установки. Серверный TLS leaf содержит SAN для advertised DNS/IP, localhost, 127.0.0.1, имени компьютера, доступного FQDN и всех активных IPv4-адресов интерфейсов. Loopback интерфейсы, APIPA/link-local, multicast и unspecified адреса интерфейсов исключаются. При изменении сетевых адресов PKI lifecycle пересчитывает SAN и перевыпускает leaf с тем же CNG-ключом и Issuing CA. IPv6 пока не включён, поскольку текущий Kestrel bind настроен на IPv4.

Публичные Root CA и Issuing CA сохраняются в `%ProgramData%\\Medialog\\SigningService\\pki\\root-ca.cer` и `issuing-ca.cer`. После успешного HTTPS health check elevated ServiceProvisioner проверяет Subject, CA Basic Constraints, Key Usage и криптографическую цепочку, затем устанавливает публичный Root CA сервера в `LocalMachine\\Root`, а Issuing CA в `LocalMachine\\CA`. Это системное доверие относится только к серверной машине и не распространяется на клиентские рабочие станции.

Приватные ключи Root CA/Issuing CA и TLS leaf не экспортируются и не перемещаются: они остаются в `CurrentUser\\MY` контекста службы. Защищённые публичные копии хранятся в `%ProgramData%\\Medialog\\SigningService\\trust`. Удаление и полная переустановка сохраняют PKI, закрытые ключи и записи доверия Medialog в `LocalMachine\\Root`/`LocalMachine\\CA`. При обновлении защищённые thumbprint сверяются с активной PKI службы; при несовпадении установка останавливается, автоматическая замена Root CA запрещена.

На каждом клиентском ПК Root CA всё равно нужно установить отдельно после независимой проверки fingerprint. Клиентская операция «Установить доверие» импортирует Root CA в `CurrentUser\\Root` и Issuing CA в `CurrentUser\\CA`. Проверка TLS-сертификата и имени узла остаётся включённой.

Локальное правило Windows Defender Firewall открывает выбранный TCP-порт для локальной подсети во всех профилях сети. Внешние firewall, маршрутизация и DNS настраиваются отдельно. Наличие SAN не гарантирует сетевую доступность.

При отмене установки helper пытается восстановить запуск ранее зарегистрированной службы. При ошибке настройки изучите установочный журнал и не удаляйте ProgramData до выяснения причины.

## 4. Каталоги сервера

| Путь | Содержимое |
|---|---|
| %ProgramFiles%\Medialog\SigningService\ | Бинарные файлы приложения, appsettings.json, cryptopro_native_bridge.exe, tools\Medialog.ServiceProvisioner.exe |
| %ProgramData%\Medialog\SigningService\data\ | SQLite client registry, PKI lifecycle state и другие изменяемые данные |
| %ProgramData%\Medialog\SigningService\logs\ | Логи службы и установщика, MSI-журнал CAdES Runtime |
| %ProgramData%\Medialog\SigningService\backups\ | Резервные копии конфигурации и registry backup |

Права на каталог приложения предоставляют service identity чтение/выполнение, а на ProgramData — изменение.

Основные параметры appsettings.json:
- SigningService:Https:BindAddress и Port;
- SigningService:Pki:ServerDnsNames;
- SigningService:Bridge:ExecutablePath;
- SigningService:Registry:DatabasePath;
- SigningService:Logging:RootPath;
- SigningService:Pki:Lifecycle:StatePath.

При обновлении Setup сохраняет существующие параметры и добавляет отсутствующие значения из defaults. Существующий appsettings.json резервируется перед изменением.

## 5. PKI и доверие TLS

При первом запуске Signing Service инициализирует собственную PKI в Windows-контексте service identity. Текущая реализация создаёт/использует Root CA, Issuing CA и серверный TLS-сертификат. Сертификаты и связанные CNG-ключи хранятся в `CurrentUser\\MY` профиля службы. Root CA не добавляется автоматически в Windows Root/CA trust stores: сервер использует `CustomRootTrust` для собственной TLS-проверки. Клиентское приложение должно отдельно реализовать безопасное установление доверия к Root CA с проверкой отпечатка.

При установке `ServiceProvisioner` формирует `SigningService:Pki:ServerDnsNames` из advertised name, имени компьютера, DNS/FQDN, IPv4/IPv6 активных сетевых интерфейсов, а также `localhost`, `127.0.0.1` и `::1`. Link-local/APIPA, multicast, unspecified и loopback интерфейсы не включаются. IP-адреса добавляются в сертификат как IP SAN, DNS-имена — как DNS SAN. Если набор SAN изменился при обновлении, существующий серверный leaf перевыпускается с тем же непередаваемым CNG-ключом и прежней Issuing CA. Это решает проверку имени, но не открывает сетевой доступ автоматически: по-прежнему требуются маршрут, TCP-порт и корректное правило Windows Firewall.

**Критическое ограничение текущей реализации:** комментарий в PkiBootstrapService прямо отмечает, что Root CA private key остаётся online в bootstrap и должен быть перенесён в отдельную offline/admin identity до production. Не считать текущую автоматическую инициализацию готовой production-моделью защиты корневого ключа. До production необходимы утверждённые процедуры защиты CA private key, резервного копирования/восстановления PKI, контроля доступа и ротации. Не удаляйте профиль service identity и не меняйте учётную запись службы без плана миграции ключей и сертификатов.

Root CA сертификат для клиентских машин передаётся по отдельному доверенному каналу. На клиенте независимо сверить fingerprint с администратором по другому каналу и только после этого добавить публичный Root CA сертификат в доверенные корневые центры Windows. Загрузка Root CA с ещё не доверенного endpoint сама по себе не создаёт доверия.

Для проверки полученного публичного сертификата администратор может сверить Subject, срок и thumbprint:

~~~powershell
Get-PfxCertificate .\MedialogRootCA.cer | Format-List Subject, Thumbprint, NotBefore, NotAfter
certutil -hashfile .\MedialogRootCA.cer SHA256
~~~

Сравнивайте fingerprint с опубликованным администратором значением, полученным независимым каналом. После подтверждения для установки доверия всем пользователям рабочей станции (из elevated PowerShell):

~~~powershell
Import-Certificate -FilePath .\MedialogRootCA.cer -CertStoreLocation Cert:\LocalMachine\Root
~~~

Если политика организации предусматривает доверие только для одного профиля, администратор может использовать CurrentUser\Root из PowerShell этого пользователя. Для централизованной рабочей станции предпочтительно управлять Root CA через доменную Group Policy/MDM. Не импортируйте сертификат, пока fingerprint не сверён.

## 6. Проверка сервера

1. Убедиться, что служба существует и запущена:

~~~powershell
Get-Service MedialogSign
sc.exe qc MedialogSign
~~~

2. Проверить локальный health endpoint:

~~~powershell
Invoke-WebRequest 'https://localhost:8443/api/v1/health'
~~~

Если TLS сертификат не содержит localhost или цепочка не доверена, используйте правильное DNS-имя и корректно установленный Root CA. Не отключайте TLS validation как постоянное решение.

3. Открыть ярлык «Диагностика сервера» или вызвать:

~~~powershell
& 'C:\Program Files\Medialog\SigningService\tools\Medialog.ServiceProvisioner.exe' --diagnostics
~~~

4. Проверить GET /api/v1/admin/diagnostics: process identity, SID, тип учётной записи, путь профиля, выбранное signer store, соответствие выбора Native Bridge, CSP/CAdES Runtime и доступность хранилищ.
5. Убедиться, что сертификат подписанта находится в хранилище, выбранном по типу identity, и что закрытый ключ доступен этой identity.
6. Вызвать POST /api/v1/admin/diagnostics/signing-test/{thumbprint} с mTLS-сертификатом администратора. Endpoint создаст временный документ, подпишет его CAdES-BES detached и проверит подпись в контексте службы.
7. Перезагрузить сервер и повторить health/diagnostics/sign test.

Установщик считает установку завершённой после ответа health endpoint. Health подтверждает запуск ASP.NET Core и доступность HTTPS, но не доказывает доступ к закрытому ключу или готовность CAdES-подписания.

## 7. Первоначальная регистрация администратора

После первого запуска сервера нужно создать первую запись администратора в SQLite registry. Для этого в составе серверной папки опубликована отдельная утилита:

**%ProgramFiles%\Medialog\SigningService\admin-bootstrap\Medialog.SigningService.AdminBootstrap.exe**

Bootstrap выполняется локально на сервере и не является удалённым HTTP endpoint. Он разрешён только пока таблица Clients пуста. Закрытый ключ администратора создаётся на его рабочей станции, а на сервер передаётся только CSR.

### 7.1. Создание CSR на компьютере администратора

На компьютере и под тем Windows-пользователем, который будет запускать Medialog Sign, выполните из копии репозитория:

~~~powershell
.\scripts\create-admin-csr.ps1 -OutputDirectory C:\MedialogAdminEnrollment
~~~

Сценарий создаёт неэкспортируемый RSA 3072 private key в CNG текущего пользователя и файлы:
- medialog-admin.csr — публичный PKCS#10 CSR;
- medialog-admin.inf — параметры запроса.

Передайте на сервер только medialog-admin.csr по защищённому каналу и поместите его в каталог bootstrap-transfer под ProgramData (пример команды ниже). Не копируйте закрытый ключ и не экспортируйте его в PFX.

### 7.2. Выпуск сертификата на сервере

Утилита должна запускаться от имени той же Windows identity, которой принадлежит закрытый ключ Medialog Issuing CA и доступна база SQLite. Обычно это выбранная service identity. Если служба работает под NT SERVICE\MedialogSign, диагностируйте доступ к ключам именно в контексте этой виртуальной учётной записи; не запускайте bootstrap от имени произвольного администратора, у которого нет CA private key.

Пример команды из PowerShell, запущенного под нужной service identity:

~~~powershell
$root = "$env:ProgramFiles\Medialog\SigningService"
$bootstrap = Join-Path $root 'admin-bootstrap\Medialog.SigningService.AdminBootstrap.exe'
$config = Join-Path $root 'appsettings.json'
$transfer = Join-Path $env:ProgramData 'Medialog\SigningService\bootstrap-transfer'
New-Item -ItemType Directory -Path $transfer -Force | Out-Null
& $bootstrap --config $config --csr (Join-Path $transfer 'medialog-admin.csr') --display-name 'Medialog Signing Administrator' --certificate-out (Join-Path $transfer 'medialog-admin.cer') --issuing-ca-out (Join-Path $transfer 'medialog-issuing-ca.cer') --root-ca-out (Join-Path $transfer 'medialog-root-ca.cer')
if ($LASTEXITCODE -ne 0) { throw "Admin bootstrap failed: $LASTEXITCODE" }
~~~

Bootstrap инициализирует/проверяет PKI, выпускает клиентский сертификат для переданного CSR и атомарно регистрирует первую запись с ролью Admin. На выходе создаются публичные DER сертификаты:
- medialog-admin.cer;
- medialog-issuing-ca.cer;
- medialog-root-ca.cer.

Утилита выводит ClientId и thumbprint. Сохраните эти значения в защищённой административной документации. Если в Clients уже есть хотя бы одна запись, bootstrap откажет; не очищайте registry ради повторного создания администратора.

Скопируйте три публичных .cer файла из bootstrap-transfer обратно на компьютер администратора по доверенному каналу. После завершения удалите временный каталог, если в нём больше нет необходимости. Закрытый ключ администратора остаётся на компьютере, где создавался CSR.

### 7.3. Установка доверия и принятие сертификата администратора

На компьютере администратора сначала проверьте Subject, срок и fingerprint Root CA:

~~~powershell
certutil.exe -dump C:\MedialogAdminEnrollment\medialog-root-ca.cer
~~~

Сверьте отпечаток с независимым значением, переданным администратором сервера по отдельному доверенному каналу. Только после этого установите цепочку и примите клиентский сертификат:

~~~powershell
certutil.exe -user -addstore Root C:\MedialogAdminEnrollment\medialog-root-ca.cer
certutil.exe -user -addstore CA C:\MedialogAdminEnrollment\medialog-issuing-ca.cer
certreq.exe -accept -user C:\MedialogAdminEnrollment\medialog-admin.cer
~~~

Команда certreq -accept связывает выданный сертификат с ранее созданным неэкспортируемым private key в профиле текущего пользователя.

Проверьте сертификат:

~~~powershell
Get-ChildItem Cert:\CurrentUser\My |
  Where-Object Thumbprint -eq '<THUMBPRINT_FROM_BOOTSTRAP>' |
  Format-List Subject, Thumbprint, NotBefore, NotAfter, HasPrivateKey
~~~

Он должен находиться в CurrentUser\MY, иметь доступный private key, EKU clientAuth и быть активен в серверном registry с ролью Admin. После этого администратор может выбрать его в Medialog Sign и обращаться к административному API по mTLS.

Подробная первичная процедура и её ограничения: [README AdminBootstrap](../service/Medialog.SigningService.AdminBootstrap/README.md).

## 8. Подготовка клиентской рабочей станции

### 7.1. Требования

- Windows x64.
- Профиль Windows пользователя, в котором будут храниться настройки и клиентский сертификат.
- Microsoft Visual C++ Redistributable 2015–2022 x64, если нужные MSVC runtime libraries ещё не установлены.
- Сетевой доступ к серверному DNS/IP и TCP-порту.
- Доверенный Root CA серверной PKI в Windows.
- Клиентский сертификат с доступным private key в CurrentUser\MY, EKU Client Authentication и действующим сроком; сертификат должен быть зарегистрирован/разрешён сервером.

CryptoPro CSP и CAdES Runtime на клиентской рабочей станции не требуются для обычного клиент-серверного режима. Подписание выполняется на сервере.

### 7.2. Установка Client Setup

Запустить Medialog-Client-Setup.exe.

- **Для текущего пользователя** — по умолчанию, %LOCALAPPDATA%\Programs\Medialog\SigningClient, обычно без UAC.
- **Для всех пользователей** — Program Files, требует повышения UAC.

Создаются ярлык в меню «Пуск» и, если отмечена задача, ярлык на рабочем столе. После установки мастер предлагает запустить приложение.

Стандартное удаление удаляет приложение и ярлыки, но сохраняет пользовательские настройки. Отдельный ярлык «Удалить Medialog Sign вместе с настройками» запускает полную очистку каталога %APPDATA%\Medialog\SigningClient. Это не удаляет серверные данные, Root CA или сертификаты Windows.

### 7.3. Клиентский сертификат mTLS

Клиентский Windows runner перечисляет сертификаты только из CurrentUser\MY текущего вошедшего пользователя. В списке показываются сертификаты, которые:
- имеют доступный закрытый ключ;
- имеют EKU clientAuth;
- уже действуют и не просрочены.

При HTTPS запросе приложение передаёт выбранный сертификат в WinHTTP. Проверка TLS сервера остаётся включённой. Поэтому сертификат сервера должен строить цепочку до доверенного Root CA, а имя сервера должно совпадать с DNS SAN/IP SAN.

Установка клиентского сертификата выполняется в профиль того Windows-пользователя, который запускает приложение. Установка приложения «для всех пользователей» не делает клиентский сертификат автоматически доступным всем профилям: CurrentUser хранилище индивидуально.

Проверить наличие сертификатов текущего пользователя можно так:

~~~powershell
Get-ChildItem Cert:\CurrentUser\My |
  Select-Object Subject, Thumbprint, NotBefore, NotAfter, HasPrivateKey |
  Format-Table -AutoSize
~~~

Для пригодности к mTLS приложение дополнительно проверяет clientAuth EKU, срок действия и возможность открыть private key. Если сертификат не появляется в списке, откройте его в certmgr.msc и проверьте наличие закрытого ключа и EKU Client Authentication. Импорт PFX выполняйте в хранилище Personal текущего пользователя с private key; пароль PFX вводится только в штатном диалоге Windows и не передаётся приложению/серверу.

**Граница текущего функционала:** установщик не создаёт ключевую пару, не формирует CSR, не устанавливает Root CA и не выполняет enrollment автоматически. Приложение содержит API-консоль с полями для ручного вызова enrollment API и выбора уже установленного сертификата, но законченный мастер генерации/установки ключа и сертификата не входит в текущий installer flow. Для выдачи сертификата используйте утверждённый процесс администрирования PKI и обеспечьте, чтобы private key создавался и оставался на клиентской машине.

### 7.4. Первое подключение

1. Установить публичный Medialog Root CA в доверенное хранилище Windows только после независимой проверки fingerprint.
2. Получить/установить клиентский сертификат с private key в CurrentUser\MY нужного пользователя.
3. Убедиться, что клиентская запись активна и сертификат разрешён в реестре Signing Service.
4. Запустить Medialog Sign.
5. Ввести базовый HTTPS URL, например https://signing.example.local:8443. Не добавлять /api/v1.
6. Использовать DNS имя/IP, совпадающее с SAN сертификата сервера.
7. Выбрать подходящий клиентский сертификат из списка.
8. Выполнить GET /api/v1/health, затем разрешённую ролью операцию.

Административные API требуют клиентского сертификата, зарегистрированного с ролью Admin. Обычному клиенту выдавайте минимально необходимые роли.

## 9. Обновление и удаление

### 9.1. Режимы переустановки и обновления

Если служба уже установлена, Server Setup предлагает три режима:

1. **Полная переустановка** — очищает старый каталог Program Files, SQLite registry, настройки, логи и резервные копии. Новая база и конфигурация создаются заново. PKI и все сертификаты/ключи Medialog сохраняются.
2. **Переустановка с сохранением данных** — заменяет программные файлы и обновляет конфигурацию, сохраняя SQLite registry, настройки, PKI, логи и backups.
3. **Обновление** — доступно только когда числовая FileVersion установленного `Medialog.SigningService.exe` строго меньше версии нового пакета. Равная, более высокая или неопределяемая версия блокирует обновление. Проверка выполняется при открытии мастера и повторяется непосредственно перед остановкой службы.

Версия указывается при сборке и записывается одновременно в Signing Service и Inno Setup:

```powershell
.\\scripts\\build-server-installer.ps1 -ProductVersion 2.1.0
.\\scripts\\build-all-installers.ps1 -ProductVersion 2.1.0
```

Все три режима сохраняют Root CA, Issuing CA, TLS-сертификат и их закрытые ключи, `pki-lifecycle.json`, защищённые копии CA и машинные записи доверия. Полная переустановка удаляет клиентскую SQLite registry, поэтому регистрации клиентов потребуется восстановить/создать заново. Сертификаты подписантов и ключи CryptoPro не удаляются.


### Сервер

Обычное удаление останавливает и удаляет Windows-службу, продуктовую firewall rule и бинарные файлы. ProgramData, SQLite registry, PKI lifecycle state, логи, backups и сохранённая конфигурация остаются на диске. Публичные CA-сертификаты, установленные Medialog в `LocalMachine\\Root`/`LocalMachine\\CA`, также сохраняются.

Полное удаление запускается отдельным ярлыком, требует подтверждения и удаляет базу данных, настройки, логи и резервные копии, но сохраняет каталоги `pki` и `trust`, `data/pki-lifecycle.json`, закрытые ключи Windows/CNG/CryptoPro и системные записи доверия Medialog. Поэтому после переустановки сервер может продолжить использовать прежние Root CA, Issuing CA и TLS-ключи; клиентам не требуется повторно устанавливать Root CA. Сертификаты подписантов CryptoPro не затрагиваются.

Перед обновлением/удалением:
- сделать проверенную резервную копию ProgramData и отдельно спланировать резервирование ключей/сертификатов;
- зафиксировать service identity;
- убедиться, что доступ к её профилю и PKI ключам сохранится;
- не использовать full cleanup как обычный способ обновления.

При обновлении Setup считывает прежние сетевые параметры, сохраняет текущую identity независимо от выбора оператора, резервирует appsettings и объединяет defaults, не заменяя пользовательские значения.

### Клиент

Обычное удаление сохраняет пользовательские настройки. Полная очистка удаляет только каталог настроек приложения в профиле текущего пользователя. Сертификаты Windows и ключи не удаляются.

## 10. Журналы

- Inno Setup ведёт setup/uninstall logs.
- ServiceProvisioner пишет %ProgramData%\Medialog\SigningService\logs\installer.log.
- CAdES MSI пишет %ProgramData%\Medialog\SigningService\logs\cades-runtime-install.log.
- Служба пишет ежедневные служебные, error и interaction logs в настроенный ProgramData log root.
- SQLite registry и backups находятся в ProgramData.

Перед передачей журналов проверьте их на invitation tokens, идентификаторы клиентов, персональные данные, пути и сведения о сертификатах. Пароли, PIN и private key material не должны попадать в логи.

## 11. Приёмочный чек-лист

### Сервер
- [ ] CryptoPro CSP x64, лицензия и provider проверены.
- [ ] CAdES Runtime x64 присутствует; Bridge preflight проходит.
- [ ] Setup выполнен с UAC elevation.
- [ ] Выбрана и зафиксирована service identity.
- [ ] Служба работает под NT SERVICE\MedialogSign, Service SID включён, ACL Program Files и ProgramData корректны.
- [ ] Служба запускается после reboot.
- [ ] Bind IP, DNS/IP SAN, порт и firewall проверены с клиентской сети.
- [ ] HTTPS health доступен с доверенной клиентской машины.
- [ ] Root CA fingerprint передан и проверен независимым каналом.
- [ ] PKI private keys защищены, существует проверенный backup/recovery plan.
- [ ] Сертификат подписанта установлен в хранилище, соответствующем типу identity службы, и связан с доступным ей контейнером CryptoPro.
- [ ] У фактической identity службы есть право использования закрытого ключа.
- [ ] POST /api/v1/admin/diagnostics/signing-test/{thumbprint} успешно выполняет CAdES-BES sign + verify под service identity.
- [ ] Обычное удаление сохраняет ProgramData; full cleanup отдельно проверен на тестовой машине.

### Клиент
- [ ] Установлен per-user или per-machine вариант согласно политике организации.
- [ ] Приложение запускается из Start Menu.
- [ ] Root CA установлен после проверки fingerprint.
- [ ] Сертификат клиента с private key и clientAuth EKU находится в CurrentUser\MY.
- [ ] Сертификат зарегистрирован/активен на сервере.
- [ ] URL и SAN совпадают, TLS validation не отключена.
- [ ] Health и разрешённая API операция успешны.
- [ ] Обычное удаление сохраняет настройки, full cleanup удаляет только клиентские настройки.

## 12. Ограничения готовности

Сборка Setup EXE не заменяет установочные испытания на целевой Windows. До production необходимо подтвердить совместимость выбранной Windows, CryptoPro CSP, CAdES Runtime, токенов и драйверов; доступ к ключам из Session 0; реальную подпись под конечной service identity; защищённую production-модель Root CA private key; безопасный выпуск клиентских сертификатов; обновление, восстановление и удаление.

Связанные документы: [Сборка инсталляторов](INSTALLER_BUILD_GUIDE.md), [API Reference](API_REFERENCE.md), [Client Guide](CLIENT_GUIDE.md), [Windows Server](WINDOWS_SERVER.md), [Security](SECURITY.md), [Release Checklist](RELEASE_CHECKLIST.md).
