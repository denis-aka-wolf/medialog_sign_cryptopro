
Для сборки примеров под Windows необходимо:
___________________________________________

- установить переменные окружения VisualStudio .Net (vcvars.bat);
- установить переменные окружения PlatformSDK (SetEnv.bat) для соответствующей ОС;
- установить переменные окружения DDK (setenv.bat) для соответствующей ОС;
  (требуется, при сборке драйверов);
- добавить в переменную окружения INCLUDE путь к INCLUDE файлам CSP;
- добавить в переменную INCLUDE путь к msxml5.dll, capicom.dll
  (требуется для примеров подписи xml);

- запусть nmake 
- для очистки сборки nmake clean
- для сборки драйвера - build в папке KernelMode

При сборке из среды VisualStudio:
_________________________________

- Убедиться, что прописаны все необходимые пути в 
  tools->options->Projects and Solutions->VC++ Directories
- Для проектов установить нужные пути к include файлам CSP (sdk\include)

  
Для сборки примеров под UNIX необходимо:
________________________________________

- установить пакет разработчика (cpcsp-devel или CPROcspd, по ситуации)
- в папке с примерами (/opt/cprocsp/src/samples/"CSP и SSPI")
  eval `../setenv.sh --64`; make -f Makefile.unix
- для очистки сборки eval `../setenv.sh --64`; make -f Makefile.unix clean

- Примеры CEnvelop, CSignData, Request, XMLSignForVerify, 
  XMLVerify, XMLVerifyTwoSigs предназначенны только для win платформ.


Рецепт для сборки и запуска тестов (unix вариант):
__________________________________________________

cd /opt/cprocsp/src/samples/CSP
eval `../setenv.sh --64`; make -f Makefile.unix clean
eval `../setenv.sh --64`; make -f Makefile.unix
/opt/cprocsp/src/samples/SSPI
eval `../setenv.sh --64`; make -f Makefile.unix clean
eval `../setenv.sh --64`; make -f Makefile.unix
cd /tmp
echo a > /tmp/test.dat
/opt/cprocsp/src/samples/CSP/CreatingHash/CreatingHash /tmp/test.dat
/opt/cprocsp/bin/amd64/csptestf -keyset -newkeyset -container '\\.\hdimage\test' -keytype signature # ввести пустой пароль
/opt/cprocsp/src/samples/CSP/CryptAcquireContext/CryptAcquireContext # ввести пустой пароль
/opt/cprocsp/src/samples/CSP/CryptMessages/CryptMessages
/opt/cprocsp/src/samples/CSP/CryptMsgSign/CryptMsgSign
/opt/cprocsp/src/samples/CSP/DerivingSessionKey/DerivingSessionKey
/opt/cprocsp/src/samples/CSP/DuplicatingHash/DuplicatingHash
/opt/cprocsp/src/samples/CSP/DuplicatingSessionKey/DuplicatingSessionKey
/opt/cprocsp/src/samples/CSP/EnumeratingProviders/EnumeratingProviders
/opt/cprocsp/src/samples/CSP/SessionKeyParameters/SessionKeyParameters
/opt/cprocsp/src/samples/CSP/SigningHash/SigningHash
/opt/cprocsp/src/samples/CSP/SILENT/SILENT
/opt/cprocsp/bin/amd64/csptestf -keyset -newkeyset -container '\\.\hdimage\Sender' -keytype exchange -exportable # ввести пустой пароль
/opt/cprocsp/bin/amd64/csptestf -keyset -newkeyset -container '\\.\hdimage\Responder' -keytype exchange -exportable # ввести пустой пароль
/opt/cprocsp/src/samples/CSP/ExportInFile/ExportInFile Sender
/opt/cprocsp/src/samples/CSP/ExportInFile/ExportInFile Responder
cp test.dat source.txt
/opt/cprocsp/src/samples/CSP/EncryptFile/EncryptFile
/opt/cprocsp/src/samples/CSP/DecryptFile/DecryptFile
/opt/cprocsp/src/samples/CSP/ExportingSessionKey/ExportingSessionKey
/opt/cprocsp/src/samples/CSP/EncryptKey/EncryptKey
/opt/cprocsp/src/samples/CSP/DecryptKey/DecryptKey
/opt/cprocsp/bin/amd64/csptestf -keys -newk -cont '\\.\hdimage\test_search' -keytype exchange -fmakecert ~/test_search.cer -pass 1234
/opt/cprocsp/src/samples/CSP/FindContainerByCertificate/FindContainerByCertificate ~/test_search.cer
/opt/cprocsp/bin/amd64/csptestf -keyset -silent -deletekeyset -container '\\.\hdimage\test'
/opt/cprocsp/bin/amd64/csptestf -keyset -silent -deletekeyset -container '\\.\hdimage\Sender'
/opt/cprocsp/bin/amd64/csptestf -keyset -silent -deletekeyset -container '\\.\hdimage\Responder'
/opt/cprocsp/src/samples/SSPI/WebClient/WebClient -sимя_сервера

Сборка примеров с фреймворком для Mac OS
__________________________________________________
На Mac OS поддерживается два вариант включения CSP: линковка с библиотеками, как на остальных Unix, и включение
фреймворка.
Для сборки на Mac OS с фреймворком замените файл /opt/cprocsp/src/samples/examples.unix.mk на 
/opt/cprocsp/src/samples/examples.macos.mk и соберите аналогично рецепту для сборки и запуска тестов на Unix.
