# Практическое тестирование Native Bridge

Воспроизводимый сценарий работы с Native Bridge из Windows PowerShell 5.1: список сертификатов, проверка сертификата, detached CAdES-BES, проверка подписи и отрицательный тест после изменения исходного файла. Все команды запускаются из корня репозитория.

## 1. Подготовка и запуск

Убедитесь, что Native Bridge собран, а CryptoPro CAdES Runtime x64 установлен.

~~~powershell
$Bridge = ".\native\build-x64\Release\cryptopro_native_bridge.exe"
Test-Path $Bridge
'{"action":"status"}' | & $Bridge
~~~

**Важно:** list-certificates и другие действия Bridge не являются командами PowerShell. Действие передаётся в JSON через stdin запущенного EXE:

~~~powershell
'{"action":"list-certificates"}' | & $Bridge
~~~

Не вводите list-certificates отдельно в консоль.

## 2. Получение списка сертификатов

Bridge определяет тип identity по SID процесса и перечисляет сертификаты подписантов в соответствующем хранилище: `CurrentUser\MY` для обычной пользовательской учётной записи или `LocalMachine\MY` для `NT SERVICE` и встроенных системных identity. Этот список не доказывает доступность private key для службы. В ответе присутствуют thumbprint, subjectName, issuerName, serialNumber, validFrom, validTo, hasPrivateKey, dateRangeValid и isReadyForSigning.

isReadyForSigning: true является предварительным признаком по наличию связи с ключом и сроку действия. Это не проверка доверия к цепочке, отзыва сертификата или фактической доступности токена. Реальная возможность подписания подтверждается операцией подписания.

## 3. Проверка сертификата и цепочки

Для сертификата из проверенного сценария:

~~~powershell
$Thumbprint = "55A229B307443FD3250F06A3E75A0A1AC5D5EDD6"
Get-Item "Cert:\LocalMachine\My\$Thumbprint" | Format-List Subject,Issuer,Thumbprint,NotBefore,NotAfter,HasPrivateKey
~~~

Экспортировать открытый сертификат и проверить цепочку средствами Windows:

~~~powershell
New-Item -ItemType Directory -Force .\test-data | Out-Null
Export-Certificate -Cert (Get-Item "Cert:\LocalMachine\My\$Thumbprint") -FilePath .\test-data\signer.cer -Force | Out-Null
certutil -verify -urlfetch .\test-data\signer.cer
~~~

Если цепочка не строится, изучите сертификат, отмеченный Windows как проблемный. Устанавливайте недостающие корневые или промежуточные сертификаты только из официального доверенного источника.

## 4. Создание тестового документа

~~~powershell
New-Item -ItemType Directory -Force .\test-data | Out-Null; [IO.File]::WriteAllText((Join-Path (Resolve-Path .\test-data).Path 'test-document.txt'), "Medialog Sign CryptoPro integration test" + [Environment]::NewLine + "Date: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')", [Text.UTF8Encoding]::new($false))
~~~

## 5. Подписание CAdES-BES detached

~~~powershell
@{action='sign-detached';inputPath=(Resolve-Path .\test-data\test-document.txt).Path;outputPath=(Join-Path (Resolve-Path .\test-data).Path 'test-document.p7s');thumbprint='55A229B307443FD3250F06A3E75A0A1AC5D5EDD6';profile='CAdES-BES'} | ConvertTo-Json -Compress | & $Bridge
~~~

При успехе ответ содержит ok: true, signatureFormat: "CAdES-BES", detached: true и bytesWritten. Исходный документ и файл .p7s остаются отдельными файлами.

## 6. Проверка подписи

~~~powershell
@{action='verify-detached';inputPath=(Resolve-Path .\test-data\test-document.txt).Path;signaturePath=(Resolve-Path .\test-data\test-document.p7s).Path;profile='CAdES-BES'} | ConvertTo-Json -Compress | & $Bridge
~~~

Успешная проверка должна вернуть valid: true, apiSucceeded: true, statusCode: 0 и status: "success".

Фактически полученный успешный ответ 29.11.2026:

~~~json
{
  "ok": true,
  "action": "verify-detached",
  "data": {
    "valid": true,
    "apiSucceeded": true,
    "requestedProfile": "CAdES-BES",
    "statusCode": 0,
    "status": "success",
    "signerSubject": "Дикало Екатерина Максимовна",
    "signingTime": "2026-11-29T04:53:08Z",
    "signatureTimeStampTime": ""
  }
}
~~~

## 7. Изменение исходного файла после подписания

Добавить строку в уже подписанный документ:

~~~powershell
[IO.File]::AppendAllText((Resolve-Path .\test-data\test-document.txt).Path, [Environment]::NewLine + "MODIFIED AFTER SIGNING", [Text.UTF8Encoding]::new($false))
~~~

Повторить ту же проверку, не создавая новую подпись:

~~~powershell
@{action='verify-detached';inputPath=(Resolve-Path .\test-data\test-document.txt).Path;signaturePath=(Resolve-Path .\test-data\test-document.p7s).Path;profile='CAdES-BES'} | ConvertTo-Json -Compress | & $Bridge
~~~

Фактический результат после изменения документа:

~~~json
{
  "ok": true,
  "action": "verify-detached",
  "data": {
    "valid": false,
    "apiSucceeded": false,
    "requestedProfile": "CAdES-BES",
    "statusCode": 8,
    "status": "bad_signature",
    "signerSubject": "Дикало Екатерина Максимовна",
    "signingTime": "2026-11-29T04:53:08Z",
    "signatureTimeStampTime": "",
    "win32Error": "0x80091007"
  }
}
~~~

Это ожидаемый отрицательный результат: подписанные данные изменились. bad_signature в данном тесте подтверждает обнаружение изменения исходного документа. Для нового положительного теста создайте новый исходный файл и подпись.

## 8. Диагностика цепочки сертификатов

Первая проверка подписи завершилась valid: false, status: no_chain, statusCode: 5, win32Error: 0x800B010A.

Проверка цепочки Windows показала недостающий корневой сертификат Минцифры России. После установки корневого сертификата повторная проверка той же подписи вернула valid: true, apiSucceeded: true, status: success.

В этом случае ошибка была связана с построением доверенной цепочки, а не с созданием подписи.

## 9. Подтверждённая конфигурация и границы результата

Интеграционный тест выполнен 29.11.2026:

- Windows x64;
- CryptoPro CSP 5.0.13003;
- CryptoPro CAdES Runtime x64;
- сертификат ГОСТ Р 34.10-2012 на USB-носителе;
- сертификат Дикало Екатерины Максимовны;
- thumbprint: 55A229B307443FD3250F06A3E75A0A1AC5D5EDD6.

Подтверждено фактическими вызовами Bridge: сертификат обнаруживается, detached CAdES-BES создаётся, неизменённый документ успешно проверяется после установки корневого сертификата, а изменённый документ получает bad_signature.

Результат подтверждает базовый цикл CAdES-BES на указанной конфигурации. Он не подтверждает CAdES-T, CAdES-X Long Type 1, upgrade подписи, все модели токенов, независимую совместимость с принимающей системой или production readiness.

## 10. Связанные документы

- [JSON-протокол Native Bridge](BRIDGE_PROTOCOL.md)
- [План тестирования](TESTING.md)
- [Сборка и установка](BUILD_AND_INSTALL.md)
- [Диагностика](TROUBLESHOOTING.md)
- [История изменений](CHANGELOG.md)


## Проверка именно под Windows-службой

Запуск `scripts/test-cades-profiles.ps1` из PowerShell проверяет доступность сертификата и ключа для текущего интерактивного пользователя, а не для `NT SERVICE\MedialogSign`. Он не является окончательным тестом установки.

Окончательная проверка выполняется запросом CAdES-подписания через установленный Signing Service. Bridge запускается самим процессом службы и наследует его service token. Успешные detached/attached sign + verify через API подтверждают доступ к сертификату в `LocalMachine\MY` и фактическую возможность использовать соответствующий CryptoPro private key. Повторить после перезагрузки Windows.
