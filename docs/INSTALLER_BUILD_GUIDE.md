# Сборка Windows-инсталляторов Medialog Sign CryptoPro

## 1. Назначение и итоговые файлы

Installer 2.0 использует Inno Setup. Сборка состоит из двух уровней: сначала создаются автономные папки приложений, затем они упаковываются в установщики Windows.

| Артефакт | Назначение |
|---|---|
| artifacts/local/server/ | Полная папка развёртывания сервера |
| artifacts/local/client/ | Полная папка развёртывания Flutter-клиента |
| artifacts/local/installers/Server/Medialog-Server-Setup.exe | Установщик серверной службы |
| artifacts/local/installers/Client/Medialog-Client-Setup.exe | Установщик клиента |
| artifacts/local/installers/release-manifest.json | Локальная накопительная история всех серверных, клиентских и полных сборок с параметрами и SHA-256 |

Сборка выполняется локально на Windows x64. Инструкции не требуют запуска GitHub Actions.

## 2. Инструменты и исходные компоненты

| Инструмент | Требование | Использование |
|---|---|---|
| PowerShell | Windows PowerShell, доступен powershell.exe | Оркестрация |
| .NET SDK | .NET 10 SDK | Signing Service и ServiceProvisioner |
| Flutter SDK | Windows desktop support; Dart соответствует client/pubspec.yaml (constraint ^3.14.0) | Клиент |
| Visual Studio Build Tools | MSVC C++ x64 toolchain и Windows SDK | Native Bridge |
| CMake | 3.24 или новее | Native Bridge |
| Inno Setup | 6 или 7, ISCC.exe в PATH или стандартном каталоге | Компиляция .iss |
| CryptoPro ЭЦП SDK | Общий SDK 2.0.15273 в docs/pki_sdk_docs/SDK | Заголовок CAdES API и x64 import library |

Проверка:

~~~powershell
dotnet --info
flutter --version
dart --version
cmake --version
Get-Command ISCC.exe -ErrorAction SilentlyContinue
~~~

Сборочные скрипты ищут ISCC.exe в стандартных каталогах Program Files для Inno Setup 7 и 6, если он не найден в PATH.

### CryptoPro SDK

Для Native Bridge используются:

~~~text
docs/pki_sdk_docs/SDK/
  include/cades.h
  lib/amd64/cades.lib
  bin/cades-x64.msi
~~~

Это общий CryptoPro ЭЦП SDK 2.0.15273. Каталоги sdk_5.0.* содержат материалы CSP SDK и не заменяют cades.h/cades.lib из общего CAdES SDK.

Различайте пакеты:
- cades-x64.msi — x64 CAdES C API Runtime. Включается в серверный установщик и может устанавливаться автоматически при необходимости.
- cadescom-x64.msi — COM Runtime, не заменяет C API Runtime: Native Bridge использует C API.
- cadessdk_2.0.15273.msi — developer package, не является обязательной зависимостью целевой серверной машины и не используется как способ установки x64 Runtime.

CryptoPro CSP, его лицензионный установщик и лицензия в Setup не включаются. Распространять cades-x64.msi можно только с учётом лицензионных условий CryptoPro.

## 3. Точки входа сборки

Команды выполняются из корня репозитория.

### Рекомендуемая локальная сборка Server Setup без Git-операций

Для обычной пересборки серверного EXE используйте отдельную безопасную точку входа:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-server-setup.ps1
```

Этот сценарий:
- сначала проверяет синтаксис всех PowerShell-скриптов, участвующих в серверной сборке, включая `provision-first-admin-token.ps1`, который встраивается в Server Setup и запускается на целевом сервере;
- проверяет наличие .NET SDK, CMake, общего CAdES SDK, CAdES Runtime MSI, проекта ServiceProvisioner и Inno Setup source;
- запускает штатную сборку Server bundle и компиляцию `installer/Inno/Server.iss`;
- передаёт `-SkipGitPull -DeferReleaseCommit`: не выполняет Git pull, не меняет файл `version`, не создаёт коммит и не отправляет изменения в Git;
- проверяет наличие итогового EXE, его размер и выводит SHA-256.

Итоговый файл: `artifacts/local/installers/Server/medialog_sign_cryptopro_server_<версия>.exe`.

Можно задать версию (она должна совпадать с первой строкой файла `version`) и каталог результата:

```powershell
.\scripts\build-server-setup.ps1 -ProductVersion 1.0.25
.\scripts\build-server-setup.ps1 -OutputRoot 'D:\Releases\MedialogSign'
```

Это предпочтительная команда для разработчика, который забирает изменения из репозитория и самостоятельно компилирует установщик. Она не требует отправки сборочных артефактов в Git.

### Только серверный установщик

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-server-installer.ps1
~~~

Параметры:
- Configuration: Release по умолчанию.
- Runtime: win-x64, единственная поддерживаемая сейчас архитектура.
- OutputRoot: каталог итоговых установщиков; по умолчанию artifacts/local/installers.
- ProductVersion: серверная версия берётся из первой строки файла version (`sX.Y.Z`). Явно переданное значение должно совпадать с файлом version. Версия записывается в Signing Service и Inno Setup и используется для строгой проверки обновления. Клиентская версия берётся из второй строки (`cX.Y.Z`).

Сценарий вызывает build-server.ps1, проверяет серверный bundle, копирует его во временный staging, добавляет CAdES Runtime MSI, публикует self-contained .NET 10 ServiceProvisioner, генерирует ресурсы мастера и компилирует installer/Inno/Server.iss. Исходная папка развёртывания сервера не изменяется.

### Только клиентский установщик

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-client-installer.ps1
~~~

Сценарий вызывает build-client.ps1, проверяет Flutter bundle, генерирует графические ресурсы, компилирует installer/Inno/Client.iss и копирует готовый EXE в итоговый каталог.

#### Локальная сборка без обмена данными с Git

Если терминал PowerShell уже открыт в каталоге `client`, скрипт можно запустить относительным путём:

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File ..\scripts\build-client-installer.ps1 -SkipGitPull -DeferReleaseCommit
~~~

Эта команда предназначена для локальной пересборки клиента без синхронизации с удалённым Git-репозиторием и без публикации изменений. Параметры работают совместно:

- `-SkipGitPull` отключает предварительный `git pull --ff-only`.
- `-DeferReleaseCommit` отключает весь этап фиксации релиза: не обновляется клиентская версия в файле `version`, не создаётся локальный Git-коммит, не выполняется `git push`. Также пропускается запись новой сборки в `release-manifest.json`.

Сборка, deployment bundle, EXE установщика и SHA-256 формируются локально. При такой комбинации скрипт не выполняет Git pull, commit или push. Для штатного релизного процесса используйте обычную команду без этих параметров.

### Полный релиз

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-all-installers.ps1
~~~

Оркестратор вызывает серверный и клиентский сценарии последовательно, проверяет оба EXE и добавляет одну запись типа `full` в `artifacts/local/installers/release-manifest.json`.

Параметры:

~~~powershell
.\scripts\build-all-installers.ps1 -Configuration Release -Runtime win-x64
.\scripts\build-all-installers.ps1 -OutputRoot 'D:\Releases\MedialogSign'
.\scripts\build-all-installers.ps1 -ProductVersion 2.1.0
~~~

Относительный OutputRoot разрешается относительно корня репозитория, абсолютный используется как задан.

## 4. Состав и порядок сборки

### Серверный deployment bundle

Канонический сценарий: scripts/build-server.ps1.

Он:
1. Публикует service/Medialog.SigningService для win-x64 с self-contained publish.
2. Публикует service/Medialog.SigningService.AdminBootstrap в admin-bootstrap/.
3. Конфигурирует CMake с архитектурой x64 и CRYPTOPRO_SDK_ROOT=docs/pki_sdk_docs/SDK.
4. Компилирует один Native Bridge против lib/amd64/cades.lib.
5. Проверяет и помещает Bridge в artifacts/local/server/native-bridge/cryptopro_native_bridge.exe.
6. Создаёт README-SERVER.txt.
7. Использует отдельный короткий рабочий каталог в LocalAppData для CMake/MSBuild, чтобы intermediate/output не попадали в Windows TEMP и глубокие пути репозитория.
8. Публикует результат через staging и резервную копию предыдущей папки, чтобы не потерять прежний bundle при ошибке замены.

Основная структура:

~~~text
artifacts/local/server/
  Medialog.SigningService.exe
  Medialog.SigningService.dll
  Medialog.SigningService.deps.json
  Medialog.SigningService.runtimeconfig.json
  appsettings.json
  admin-bootstrap/
    Medialog.SigningService.AdminBootstrap.exe
    ...
  native-bridge/
    cryptopro_native_bridge.exe
  README-SERVER.txt
  ...
~~~

Весь каталог является deployment bundle. Нельзя копировать только главный EXE: нужны self-contained publish-файлы, конфигурация, AdminBootstrap и Native Bridge.

### Клиентский deployment bundle

Канонический сценарий: scripts/build-client.ps1.

Он выполняет flutter pub get и flutter build windows --release в каталоге client/, проверяет результат и формирует artifacts/local/client/. Весь Flutter Release output копируется целиком.

~~~text
artifacts/local/client/
  medialog_signing_client.exe
  flutter_windows.dll
  data/
    flutter_assets/
  README-CLIENT.txt
  ...
~~~

Нельзя распространять один EXE без Flutter DLL, папки data, плагинов и остальных файлов Flutter. Это автономная папка приложения, не Windows-служба.

### Серверный Setup payload

scripts/build-server-installer.ps1 создаёт staging:
- Server/Service — копия server bundle без вложенного native-bridge и с appsettings.defaults.json вместо appsettings.json;
- Server/ServiceProvisioner/Medialog.ServiceProvisioner.exe — self-contained .NET 10 helper;
- Server/Runtime/cades-x64.msi — x64 CAdES Runtime;
- Native Bridge берётся отдельно из artifacts/local/server/native-bridge/.

Inno Setup включает файлы приложения в {app}, а helper, Bridge и MSI помещает во временную область установщика для соответствующих операций. Выбранный Bridge затем копируется в корень установленного сервера как cryptopro_native_bridge.exe.

### Inno Setup

Сценарии:
- installer/Inno/Server.iss
- installer/Inno/Client.iss

Графические ресурсы создаются installer/scripts/generate-wizard-assets.ps1 в installer/assets/.

Server Setup требует UAC elevation (PrivilegesRequired=admin). В мастере сервера задаются bind IP, advertised DNS/IP и HTTPS port, а также выбирается identity службы. После успешного запуска и HTTPS health check итоговая страница показывает advertised URL, localhost, 127.0.0.1, имя компьютера, определённое DNS/FQDN и активные IPv4-адреса. Список адресов информационный: в TLS SAN автоматически добавляется настроенный advertised DNS/IP, но не все обнаруженные IP и имена. Client Setup запускается с минимальными привилегиями и предлагает установку для всех пользователей с повышением UAC.

## 5. Выходные и промежуточные каталоги

~~~text
artifacts/local/
  server/                         # автономная папка сервера
  client/                         # автономная папка клиента
  installer-staging/
    server/
      Server/
        Service/
        ServiceProvisioner/
        Runtime/
      Installers/Server/          # промежуточный Server Setup
  installers/
    Server/Medialog-Server-Setup.exe
    Client/Medialog-Client-Setup.exe
    Installers/Client/             # промежуточный Client Setup от ISCC
installers/release-manifest.json   # локальная история сборок, не отслеживается Git
~~~

artifacts/local — результаты сборки, они не должны коммититься в Git. Передавать следует итоговые EXE из installers/Server и installers/Client, а не промежуточные файлы. `installers/release-manifest.json` содержит только метаданные и SHA-256, без EXE и deployment bundle; файл остаётся локальным и не отправляется в Git.

## 6. Проверка результата

~~~powershell
$server = '.\artifacts\local\installers\Server\Medialog-Server-Setup.exe'
$client = '.\artifacts\local\installers\Client\Medialog-Client-Setup.exe'
Get-Item $server, $client | Select-Object FullName, Length, LastWriteTime
Get-FileHash $server, $client -Algorithm SHA256
Get-Content '.\artifacts\local\installers\release-manifest.json'
~~~

Проверить наличие обоих файлов, ненулевой размер, совпадение SHA-256 с манифестом и запуск на чистой тестовой Windows x64 машине. Манифест фиксирует хеши, но не является цифровой подписью. Описанные скрипты не выполняют Authenticode signing. Для публичного релиза следует отдельно подписать EXE доверенным сертификатом и проверить подпись.

## 7. Частые ошибки

| Ошибка | Проверка |
|---|---|
| .NET 10 SDK не найден | dotnet --info; установлен SDK 10, а не только runtime |
| Flutter SDK не найден | flutter --version, PATH, Windows desktop support, Dart constraint |
| CMake не найден | cmake --version и PATH |
| cades.h/cades.lib не найдены | docs/pki_sdk_docs/SDK/include и lib/amd64; не подменять x64 библиотеку x86 |
| Ошибка MSVC/CMake | MSVC C++ x64 toolchain, Windows SDK и корректный generator |
| ISCC.exe не найден | Установка Inno Setup 6/7 и PATH |
| cades-x64.msi не найден | docs/pki_sdk_docs/SDK/bin/cades-x64.msi |
| Неполный bundle | Исправить базовый builder; installer builder останавливается на отсутствующих файлах |
| Файлы заняты при замене bundle | Закрыть приложение/службу, проверить блокировку файла и повторить сборку |

Сценарии прекращают работу при ненулевом коде дочерней команды. Успешный запуск PowerShell без проверки результата не является подтверждением сборки.


## 9. История сборок, коммит и отправка в Git

Каждая успешная самостоятельная сборка добавляет одну запись в `artifacts/local/installers/release-manifest.json`:
- `buildType: server` — серверный установщик;
- `buildType: client` — клиентский установщик;
- `buildType: full` — оба установщика в рамках одного полного релиза.

Манифест дополняется, а не перезаписывается. Если файл в `artifacts/local/installers/` отсутствует, общий helper переносит историю из прежнего корневого `release-manifest.json`, если он существует. Затем новая запись добавляется в локальный файл атомарной заменой.

При штатном запуске сценарии установщиков перед сборкой проверяют чистоту рабочего дерева и выполняют `git pull --ff-only`. После успешной сборки клиентского, серверного или полного релиза соответствующий сценарий обновляет файл `version`, записывает локальную историю сборки в манифест, создаёт Git-коммит и выполняет `git push` в удалённую ветку. Если push завершается ошибкой, локальный коммит уже может существовать, но удалённая ветка не обновлена.

Для локальной сборки без Git-операций используйте для клиентского сценария одновременно `-SkipGitPull -DeferReleaseCommit` (пример и точная команда приведены выше). При этом не выполняются ни `git pull`, ни обновление версии, ни запись в release manifest, ни Git-коммит, ни `git push`. Это безопасный режим для проверки сборки, когда не требуется оформлять новый релиз.

EXE, deployment bundles и staging находятся в игнорируемом `artifacts/local/` и сами по себе в Git не отправляются.

## 8. Границы проверки

Компиляция Setup не доказывает совместимость каждой Windows редакции, работу CryptoPro CSP, доступ службы к приватным ключам, доверие клиента к Root CA, успешную CAdES подпись, а также корректность обновления/удаления. Для этого нужны целевые испытания по [руководству развёртывания](WINDOWS_DEPLOYMENT_GUIDE.md) и [контрольному списку релиза](RELEASE_CHECKLIST.md).


## Режимы переустановки и версия релиза

При обнаружении существующей службы Server Setup предлагает:
- полную переустановку с очисткой программных файлов, SQLite registry, настроек, логов и резервных копий;
- переустановку с сохранением базы, конфигурации и состояния ProgramData;
- обновление, только если FileVersion установленного Signing Service строго ниже FileVersion нового пакета.

Равная, более высокая или неопределяемая версия блокирует режим обновления. Проверка выполняется при открытии мастера и повторяется непосредственно перед остановкой службы.

Все режимы сохраняют Root CA, Issuing CA, TLS-сертификат и закрытые ключи, каталоги pki/ и trust/, data/pki-lifecycle.json, машинное доверие Medialog и сертификаты подписантов CryptoPro. Полная переустановка удаляет клиентскую SQLite registry, поэтому клиентские регистрации потребуется создать заново. Исходная service identity хранится в защищённом trust/service-identity.txt и восстанавливается при повторной установке, чтобы сохранить доступ к существующим PKI-ключам. Пароль обычной пользовательской учётной записи не сохраняется и при необходимости вводится заново.

Для каждого нового релиза задавайте новую версию, например:

```powershell
.\scripts\build-server-installer.ps1 -ProductVersion 2.1.0
.\scripts\build-all-installers.ps1 -ProductVersion 2.1.0
```

Не выпускайте новую сборку с прежним ProductVersion, если требуется разрешить режим «Обновление».
