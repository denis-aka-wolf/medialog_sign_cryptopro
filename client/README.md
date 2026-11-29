# Medialog Signing Client

Windows Flutter-клиент для Medialog Signing Service. Включает API-консоль управления клиентским реестром, приглашениями, сертификатами, аудитом, PKI, журналами и операциями CAdES.

## Возможности

- Проверка доступности службы через `GET /api/v1/health`.
- Выбор клиентского сертификата из `CurrentUser\\MY`. В список попадают сертификаты с доступным закрытым ключом и EKU `clientAuth`.
- Административные и signing-запросы через нативный Windows WinHTTP/Schannel transport с использованием CNG/CAPI private key. Закрытый ключ не экспортируется.
- Обычная системная проверка TLS сервера остаётся включённой. Нет обхода проверки цепочки, имени узла или срока действия сертификата.
- Поддержка JSON и multipart/form-data запросов, включая операции подписи и проверки CAdES.
- API endpoints для создания клиента, выдачи Invitation Token, завершения enrollment, управления статусом/ролями, сертификатами, аудитом, PKI lifecycle, ротации TLS и журналами.

## Первичная регистрация администратора

Первый администратор регистрируется только доверенной локальной процедурой на компьютере Signing Service. Она не является открытым API и не может быть вызвана удалённым клиентом.

Процедура состоит из двух доверенных машинных шагов. CSR создаётся на рабочей станции администратора, где будет использоваться Flutter-клиент. Сам выпуск и запись первой Admin-записи выполняются локально на компьютере Signing Service.

1. На рабочей станции администратора, из корня репозитория, создать CSR и неэкспортируемый ключ в Windows CNG текущего пользователя:

```powershell
powershell -ExecutionPolicy Bypass -File .\\scripts\\create-admin-csr.ps1 -OutputDirectory .\\admin-bootstrap
```

2. Передать только файл `medialog-admin.csr` на компьютер Signing Service по доверенному каналу. На сервере, из корня репозитория, выпустить сертификат и зарегистрировать первую запись Admin в локальном реестре. Указать фактический путь к конфигурации сервиса:

```powershell
dotnet run --project .\\service\\Medialog.SigningService.AdminBootstrap\\Medialog.SigningService.AdminBootstrap.csproj -- --config .\\service\\Medialog.SigningService\\appsettings.json --csr .\\admin-bootstrap\\medialog-admin.csr --display-name "Medialog Administrator" --certificate-out .\\admin-bootstrap\\medialog-admin.cer --issuing-ca-out .\\admin-bootstrap\\medialog-issuing-ca.cer --root-ca-out .\\admin-bootstrap\\medialog-root-ca.cer
```

Утилита откажется регистрировать первого администратора, если bootstrap уже выполнен/в реестре уже есть администратор. Сервер возвращает только публичные сертификаты. Закрытый ключ остаётся в CNG на машине, где был создан CSR.

3. Передать публичный файл `medialog-admin.cer` обратно на рабочую станцию администратора. Там установить сертификат, чтобы Windows связала его с ранее созданным CNG-ключом:

```powershell
certreq.exe -accept -user .\\admin-bootstrap\\medialog-admin.cer
```

4. Независимо сверить отпечаток Root CA и установить его в доверенное хранилище Windows на клиентской машине. Не устанавливать корневой сертификат в доверенные только потому, что он пришёл в bootstrap-ответе. После установки сертификатов перезапустить клиент, обновить список mTLS-сертификатов и выбрать Admin-сертификат.

Далее создание клиентов, выдача приглашений, управление ролями, сертификатами и PKI выполняются через mTLS API с сертификатом, которому в реестре назначена роль `Admin`. Не добавляйте административный endpoint без mTLS для обхода bootstrap.

## Регистрация обычного клиента

1. Администратор создаёт клиента через `POST /api/v1/admin/clients`.
2. Администратор создаёт одноразовое приглашение через `POST /api/v1/admin/clients/{clientId}/enrollment-invitations`. Токен показывается один раз, его следует передать клиенту по доверенному каналу.
3. Клиент создаёт собственный ключ и CSR. CSR содержит только публичный ключ.
4. Клиент вызывает `POST /api/v1/enrollment/complete` с `invitationToken` и `csrPem`. Сервер выдаёт сертификат и отмечает приглашение использованным.
5. Клиент устанавливает полученный публичный сертификат в Windows Store, сохраняя связь с локальным private key. Для производственного клиентского enrollment отдельный мастер генерации CSR/установки сертификата в GUI ещё требует завершения.

## Запуск и проверка

Из корня репозитория:

```powershell
flutter pub get --directory .\\client
flutter analyze .\\client
flutter test .\\client
flutter run -d windows --project-dir .\\client
```

Release-сборка:

```powershell
flutter build windows --release --project-dir .\\client
```

## Границы текущей реализации

- Bootstrap первого Admin остаётся отдельной доверенной процедурой на сервере.
- Native mTLS transport работает с хранилищем `CurrentUser\\MY`; `LocalMachine\\MY` пока не поддерживается.
- Клиентский сертификат должен быть действующим, иметь private key, EKU `clientAuth`, быть выдан доверенным CA и зарегистрирован в серверном реестре.
- Enrollment UI, который сам генерирует клиентский CNG-ключ/CSR, устанавливает выданный сертификат и автоматически настраивает доверие к CA, ещё не реализован. Доступен API-вызов завершения enrollment с готовым CSR.
- Для бинарных ответов подписи/проверки отображается размер и MIME; сохранение бинарного результата в файл требует отдельного UI-шага.
- Health endpoint подтверждает доступность HTTP API, но не подтверждает возможность подписания или авторизацию.
