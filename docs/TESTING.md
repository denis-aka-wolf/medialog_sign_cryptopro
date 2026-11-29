# План тестирования и приёмки

## Общие правила

- Использовать тестовый документ, тестовый сертификат и тестовый контейнер/токен.
- Не использовать production private key для первичной отладки.
- Сохранять версии Windows, CSP, CAdES runtime, SDK, Flutter и Bridge build.
- Успешная сборка не равна успешной криптографической интеграции.
- Подробный воспроизводимый сценарий реального CAdES-BES находится в [NATIVE_BRIDGE_PRACTICAL_TEST.md](NATIVE_BRIDGE_PRACTICAL_TEST.md).

## Подтверждённые результаты Native Bridge

**Дата:** 29.11.2026  
**Конфигурация:** Windows x64, CryptoPro CSP 5.0.13003, CryptoPro CAdES Runtime x64, USB-носитель с сертификатом ГОСТ Р 34.10-2012.  
**Сертификат:** Дикало Екатерина Максимовна. Thumbprint: 55A229B307443FD3250F06A3E75A0A1AC5D5EDD6.

- [x] status: Bridge запускается, CAdES Runtime загружен.
- [x] list-certificates: сертификат обнаружен в CurrentUser\My.
- [x] Для сертификата получены hasPrivateKey=true, dateRangeValid=true, isReadyForSigning=true.
- [x] Создана detached-подпись CAdES-BES, размер файла подписи 1218 байт.
- [x] Неизменённый исходный файл успешно проверен: valid=true, apiSucceeded=true, status=success, statusCode=0.
- [x] Первичная проверка до установки недостающего корневого сертификата Минцифры России завершилась no_chain / 0x800B010A.
- [x] После установки корневого сертификата повторная проверка той же подписи прошла успешно.
- [x] После изменения исходного документа проверка вернула bad_signature / 0x80091007, valid=false.

Это подтверждает реальное подписание и проверку CAdES-BES данным ГОСТ-сертификатом на указанной конфигурации. Это не является подтверждением CAdES-T, CAdES-X Long Type 1 или production readiness.

## Матрица оставшихся сценариев

| ID | Сценарий | Ожидаемый результат |
|---|---|---|
| B-002 | list-certificates без сертификатов | Пустой массив |
| B-003 | Сертификат без private key | hasPrivateKey=false |
| S-002 | Attached CAdES-BES | Создан контейнер с содержимым |
| S-003 | Неверный thumbprint | CERTIFICATE_NOT_FOUND |
| S-004 | Закрытый ключ недоступен | Контролируемая ошибка CSP/key provider |
| S-005 | Неподдержанный OID | UNSUPPORTED_KEY_ALGORITHM |
| S-006 | Detached CAdES-T | Timestamp присутствует, независимый валидатор принимает |
| S-007 | Attached CAdES-T | Создан и проверен attached T artifact |
| S-008 | Detached CAdES-X Long Type 1 | Validation evidence присутствует |
| S-009 | Attached CAdES-X Long Type 1 | Создан и проверен attached X Long Type 1 |
| S-010 | Некорректный TSP URL | INVALID_TSP_URL |
| S-011 | TSP недоступен/ошибка лицензии | Enhancement завершается ошибкой |
| S-013 | Upgrade BES → T | Исходный CMS не перезаписывается |
| S-014 | Upgrade BES/T → X Long Type 1 | Исходный CMS не перезаписывается |
| V-002 | Проверка attached подписи | valid=true |
| V-004 | Изменён файл подписи | valid=false или контролируемая API ошибка |
| V-005 | Повреждённый/пустой файл подписи | Контролируемая ошибка |
| F-001 | Путь с кириллицей и пробелами | Успешное чтение/запись |
| F-004 | Большой файл >4 GiB | FILE_TOO_LARGE |
| P-001 | JSON с escaped Unicode | Корректный разбор |
| P-002 | Невалидный JSON | JSON error envelope |

## Матрица CAdES профилей

Для запуска автоматизированного smoke/integration набора attached/detached и upgrade:

    .\\scripts\\test-cades-profiles.ps1 -Thumbprint "<SHA1_THUMBPRINT>"

При необходимости явно задать TSA:

    .\\scripts\\test-cades-profiles.ps1 -Thumbprint "<SHA1_THUMBPRINT>" -TspUrl "https://<tsa-endpoint>"

Чтобы завершать процесс ненулевым кодом при любом непрошедшем сценарии, добавить параметр -RequireAll. Без него скрипт собирает результаты всех тестов и сохраняет results.json в отдельном временном каталоге.

Набор проверяет attached/detached BES, T и X Long Type 1, а также upgrade BES → T и BES → X Long Type 1. Успешный запуск пока не зафиксирован. T/X Long Type 1 требуют корректной TSA/OCSP/CRL конфигурации и действующих лицензий CryptoPro. Для независимой проверки артефактов по-прежнему требуется отдельный валидатор.

## Криптографическая проверка

Для каждой операции подписи:

1. Сохранить исходный документ и его контрольный хеш в тестовом отчёте.
2. Подписать detached и attached отдельно.
3. Проверить обе подписи через CAdES API.
4. Проверить артефакты независимым валидатором.
5. Передать артефакт в тестовый контур принимающей системы.
6. Изменить исходный файл и убедиться, что detached verify не проходит.
7. Проверить недействующий, отозванный и недоверенный сертификаты на специально подготовленных тестовых данных.

## Проверки trust и timestamp

Отдельно протестировать доверенную и недоверенную цепочки, истёкший и отозванный сертификат, недоступный OCSP/CRL, валидную и невалидную TSA timestamp, проверку на момент подписания и на текущий момент.

## Windows Server / RDP

Проверить вход пользователя, блокировку, disconnect/reconnect RDP, logoff, reboot, недоступность токена, удалённый токен и смену пользователя. Зафиксировать операции, требующие интерактивного UI PIN.

## Критерии допуска

Production rollout запрещён до прохождения интеграционных тестов на целевой Windows-конфигурации, подтверждения форматов подписи принимающей системой, согласования trust/OCSP/CRL/TSP и завершения security review.
