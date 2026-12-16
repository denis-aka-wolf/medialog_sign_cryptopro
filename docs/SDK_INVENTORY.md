# Инвентаризация CryptoPro SDK

## Источник SDK в репозитории

Локальная поставка документации и runtime installer хранится в `docs/pki_sdk_docs/`:

| Файл | Назначение |
|---|---|
| `cades.chm` | CAdES SDK API reference |
| `CpPkiSdk.chm` | PKI SDK API reference |
| `pkivalidator.chm` | PKI Validator API reference |
| `cadessdk_2.0.15273.msi` | CAdES SDK installer 2.0.15273 |

## SDK headers / libraries

На основе ранее предоставленного SDK package:

| Путь в SDK | Назначение |
|---|---|
| `SDK/include/cades.h` | CAdES C API |
| `SDK/include/ades-core.h` | ADES-типы и статусы |
| `SDK/include/cadescom.h` | COM API declarations, не используется текущим Bridge |
| `SDK/include/pkivalidator.h` | PKI Validator declarations |
| `SDK/lib/amd64/cades.lib` | x64 import library |
| `SDK/lib/cades.lib` | Win32 import library |
| `SDK/samples/cades_samples.zip` | Официальные C++ samples |

## Важные C API операции

- `CadesSignMessage` — создать CAdES сообщение.
- `CadesEnhanceMessage` — повысить выбранный signer.
- `CadesEnhanceMessageAll` — повысить все signer.
- `CadesVerifyMessage` / `CadesVerifyDetachedMessage` — проверить сообщение.
- `CadesFreeBlob` / `CadesFreeVerificationInfo` — освободить SDK результаты.

Примеры из официальной документации включают:
- `SimplifiedSignCadesBes`;
- `SimplifiedVerifyCadesBes`;
- `LowlevelSignDetachedCades`;
- `LowlevelVerifyCades`;
- `LowlevelEnhanceCadesBes`.

## Подтверждённые параметры enhancement

`CADES_SIGN_PARA` задаёт целевой тип, сертификат, hash OID, дополнительное хранилище, TSP connection, proxy и дополнительные OCSP URL. Дополнительные OCSP поля доступны начиная с SDK 2.00.13126.

Официальный simplified C++ sample повышения BES до X Long Type 1 использует:
- `CADES_SERVICE_CONNECTION_PARA`;
- `CADES_SIGN_PARA`;
- `CADES_ENHANCE_MESSAGE_PARA`;
- `CadesEnhanceMessage`;
- `CadesFreeBlob`.

См. [CADES_IMPLEMENTATION_SPEC](CADES_IMPLEMENTATION_SPEC.md).

## Импорт и перенос закрытых ключей CryptoPro

В локальной поставке CSP SDK `sdk_5.0.13840/samples/CSP/` изучены следующие официальные примеры:

| Пример | API и назначение |
|---|---|
| `EncryptKey/EncryptKey.c` | Экспорт закрытого ключа в защищённый CryptoPro `PRIVATEKEYBLOB`; PBKDF2 `CALG_PBKDF2_2012_512`, алгоритм `CALG_PRO12_EXPORT`, salt и IV |
| `DecryptKey/DecryptKey.c` | Обратный импорт: `CryptAcquireContext`, создание контейнера, `CryptImportKey` |
| `KeyCopy/KeyCopy.c` | Перенос ключа между CSP-контейнерами; комментарий SDK подтверждает аналогичный перенос `AT_SIGNATURE` и необходимость переноса соответствующего сертификата |
| `InstallCert/InstallCert.cpp` | Установка PKCS#7 ответа УЦ через `UnixEnroll::acceptPKCS7` |
| `ExportInFile/ExportInFile.c` | Экспорт публичного ключа и сертификата из контейнера |

Текущий API передачи ключа использует стандартный PKCS#12/PFX:
- клиент передаёт `.pfx/.p12` и пароль;
- Signing Service импортирует PKCS#12 с `MachineKeySet | PersistKeySet`, без `Exportable`, под своей Windows identity;
- сертификат помещается в `CurrentUser\\MY` профиля службы, промежуточные CA — в `CurrentUser\\CA`;
- Native Bridge использует профиль службы как основной signer store и оставляет `LocalMachine\\MY` как legacy fallback;
- импорт считается успешным только после CAdES-BES signing + verification.

CryptoPro-пары `EncryptedKeyBlob.enc`, `salt.bin`, `vector.bin` из `EncryptKey/DecryptKey` не являются PKCS#12 и не принимаются этим HTTP endpoint. Для такого протокола нужен отдельный парный экспортёр на клиенте и отдельный multipart контракт.

Подробно: `medialog_sign_docs/API/Импорт закрытого ключа CryptoPro PKCS12.md`.

## Runtime и разрядность

`cades.lib` импортирует `cades.dll`. SDK headers/import library не заменяют CAdES runtime и CryptoPro CSP. x64 сборка должна ссылаться на `lib/amd64/cades.lib`. Не смешивать Win32 и x64 компоненты.

Ранее указанный SDK root:

```text
C:\Program Files (x86)\Crypto Pro\SDK
```

## Лицензирование

Для профилей с timestamp и revocation evidence проверить лицензии CryptoPro TSP Client и OCSP Client на каждой целевой машине. Установленный CAdES SDK MSI сам по себе не подтверждает наличие runtime, CSP, TSP/OCSP лицензий или доступность служб.

## Важные ограничения

- CHM/MSI в репозитории являются локальным reference package; точный ABI проверять по `cades.h` из используемой сборки.
- Не копировать DLL из SDK произвольно.
- Фиксировать версии CSP, CAdES runtime, SDK headers/import library и драйверов.
- Не включать лицензии, PIN, секреты и закрытые ключи в репозиторий.
