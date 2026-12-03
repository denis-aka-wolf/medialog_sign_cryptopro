/*
* Copyright(C) 2000-2010 Проект ИОК
*
* Этот файл содержит информацию, являющуюся
* собственностью компании КриптоПро.
*
* Программный код, содержащийся в этом файле, предназначен
* исключительно для целей обучения и не может быть использован
* для защиты информации.
*
* Компания КриптоПро не несет никакой
* ответственности за функционирование этого кода.
*/

#include <stdio.h>
#include <stdlib.h>
#include "cpcsp/WinCryptEx.h"

// Начало примера (не следует удалять данный комментарий, он используется
// для автоматической сборки документации)
//--------------------------------------------------------------------
// Пример создает контейнер и ключ подписи, формирует запрос на сертификат
// PKCS#10 и сохраняет его в файл в формате Base64.
//--------------------------------------------------------------------

static HCRYPTPROV hCryptProv = 0;         // Дескриптор криптопровайдера.
static HCRYPTKEY hKey = 0;                // Дескриптор ключа подписи.
static BYTE *pbSubject = NULL;            // Закодированное имя субъекта.
static BYTE *pbPublicKeyInfo = NULL;      // Информация об открытом ключе.
static BYTE *pbRequest = NULL;            // Запрос в формате DER.
static char *pszRequest = NULL;           // Запрос в формате Base64.
static FILE *pRequestFile = NULL;         // Выходной файл.

static void CleanUp(void);
static void HandleError(const char *s);

int main(int argc, char *argv[])
{
    LPCSTR containerName;
    LPCSTR subjectName;
    LPCSTR requestFileName;
    DWORD cbSubject = 0;
    DWORD cbPublicKeyInfo = 0;
    DWORD cbRequest = 0;
    DWORD cchRequest = 0;
    CERT_REQUEST_INFO requestInfo = { 0 };
    CRYPT_ALGORITHM_IDENTIFIER signatureAlgorithm = { 0 };

    if (argc != 4)
    {
        printf("Usage: CreatingCertificateRequest "
            "<container_name> \"<subject_name>\" <request_file>\n");
        printf("Example: CreatingCertificateRequest MyContainer "
            "\"CN=Ivan Ivanov,O=Example,C=RU\" request.req\n");
        return 1;
    }

    containerName = argv[1];
    subjectName = argv[2];
    requestFileName = argv[3];

    // Открытие существующего контейнера или создание нового.
    if (CryptAcquireContextA(
        &hCryptProv,
        containerName,
        NULL,
        PROV_GOST_2012_256,
        0))
    {
        printf("The %s key container has been acquired.\n", containerName);
    }
    else
    {
        if (GetLastError() != (DWORD)NTE_BAD_KEYSET)
        {
            HandleError("Could not open the key container.");
        }

        if (!CryptAcquireContextA(
            &hCryptProv,
            containerName,
            NULL,
            PROV_GOST_2012_256,
            CRYPT_NEWKEYSET))
        {
            HandleError("Could not create a new key container.");
        }
        printf("A new key container has been created.\n");
    }

    // Получение существующего ключа подписи или создание новой ключевой пары.
    if (CryptGetUserKey(hCryptProv, AT_SIGNATURE, &hKey))
    {
        printf("An existing signature key will be used.\n");
    }
    else
    {
        if (GetLastError() != (DWORD)NTE_NO_KEY)
        {
            HandleError("Could not get the signature key.");
        }

        if (!CryptGenKey(hCryptProv, AT_SIGNATURE, 0, &hKey))
        {
            HandleError("Could not create the signature key.");
        }
        printf("A signature key pair has been created.\n");
    }

    requestInfo.dwVersion = CERT_REQUEST_V1;

    // Кодирование переданного X.500-имени субъекта.
    if (!CertStrToNameA(
        X509_ASN_ENCODING,
        subjectName,
        CERT_X500_NAME_STR |
            CERT_NAME_STR_ENABLE_UTF8_UNICODE_FLAG |
            CERT_NAME_STR_FORCE_UTF8_DIR_STR_FLAG,
        NULL,
        NULL,
        &cbSubject,
        NULL))
    {
        HandleError("Could not determine the encoded subject size.");
    }

    pbSubject = (BYTE *)malloc(cbSubject);
    if (!pbSubject)
    {
        HandleError("Could not allocate memory for the subject.");
    }

    if (!CertStrToNameA(
        X509_ASN_ENCODING,
        subjectName,
        CERT_X500_NAME_STR |
            CERT_NAME_STR_ENABLE_UTF8_UNICODE_FLAG |
            CERT_NAME_STR_FORCE_UTF8_DIR_STR_FLAG,
        NULL,
        pbSubject,
        &cbSubject,
        NULL))
    {
        HandleError("Could not encode the subject.");
    }
    requestInfo.Subject.pbData = pbSubject;
    requestInfo.Subject.cbData = cbSubject;

    // Экспорт открытого ключа для включения в запрос.
    if (!CryptExportPublicKeyInfo(
        hCryptProv,
        AT_SIGNATURE,
        X509_ASN_ENCODING,
        NULL,
        &cbPublicKeyInfo))
    {
        HandleError("Could not determine the public key info size.");
    }

    pbPublicKeyInfo = (BYTE *)malloc(cbPublicKeyInfo);
    if (!pbPublicKeyInfo)
    {
        HandleError("Could not allocate memory for the public key info.");
    }

    if (!CryptExportPublicKeyInfo(
        hCryptProv,
        AT_SIGNATURE,
        X509_ASN_ENCODING,
        (PCERT_PUBLIC_KEY_INFO)pbPublicKeyInfo,
        &cbPublicKeyInfo))
    {
        HandleError("Could not export the public key info.");
    }
    requestInfo.SubjectPublicKeyInfo =
        *(PCERT_PUBLIC_KEY_INFO)pbPublicKeyInfo;

    // Для ключа ГОСТ Р 34.10-2012 256 задается соответствующий алгоритм
    // подписи. CryptSignAndEncodeCertificate кодирует и подписывает PKCS#10.
    signatureAlgorithm.pszObjId =
        (LPSTR)szOID_CP_GOST_R3411_12_256_R3410;

    if (!CryptSignAndEncodeCertificate(
        hCryptProv,
        AT_SIGNATURE,
        X509_ASN_ENCODING,
        X509_CERT_REQUEST_TO_BE_SIGNED,
        &requestInfo,
        &signatureAlgorithm,
        NULL,
        NULL,
        &cbRequest))
    {
        HandleError("Could not determine the certificate request size.");
    }

    pbRequest = (BYTE *)malloc(cbRequest);
    if (!pbRequest)
    {
        HandleError("Could not allocate memory for the certificate request.");
    }

    if (!CryptSignAndEncodeCertificate(
        hCryptProv,
        AT_SIGNATURE,
        X509_ASN_ENCODING,
        X509_CERT_REQUEST_TO_BE_SIGNED,
        &requestInfo,
        &signatureAlgorithm,
        NULL,
        pbRequest,
        &cbRequest))
    {
        HandleError("Could not create the certificate request.");
    }

    // Представление Base64 удобно для передачи запроса в удостоверяющий центр.
    if (!CryptBinaryToStringA(
        pbRequest,
        cbRequest,
        CRYPT_STRING_BASE64REQUESTHEADER,
        NULL,
        &cchRequest))
    {
        HandleError("Could not determine the Base64 request size.");
    }

    pszRequest = (char *)malloc(cchRequest);
    if (!pszRequest)
    {
        HandleError("Could not allocate memory for the Base64 request.");
    }

    if (!CryptBinaryToStringA(
        pbRequest,
        cbRequest,
        CRYPT_STRING_BASE64REQUESTHEADER,
        pszRequest,
        &cchRequest))
    {
        HandleError("Could not encode the request to Base64.");
    }

    pRequestFile = fopen(requestFileName, "wb");
    if (!pRequestFile)
    {
        HandleError("Could not open the request file.");
    }

    if (fwrite(pszRequest, 1, cchRequest, pRequestFile) != cchRequest)
    {
        HandleError("Could not write the certificate request.");
    }
    if (fclose(pRequestFile) != 0)
    {
        pRequestFile = NULL;
        HandleError("Could not close the request file.");
    }
    pRequestFile = NULL;

    printf("The PKCS#10 certificate request has been written to %s.\n",
        requestFileName);

    CleanUp();
    return 0;
}

// Конец примера
// (не следует удалять данный комментарий, он используется
// для автоматической сборки документации)

void CleanUp(void)
{
    if (pRequestFile)
        fclose(pRequestFile);
    free(pszRequest);
    free(pbRequest);
    free(pbPublicKeyInfo);
    free(pbSubject);
    if (hKey)
        CryptDestroyKey(hKey);
    if (hCryptProv)
        CryptReleaseContext(hCryptProv, 0);
}

//--------------------------------------------------------------------
// В этом примере используется функция HandleError для простой обработки
// ошибок. В приложении ее следует заменить более полной диагностикой.
void HandleError(const char *s)
{
    DWORD err = GetLastError();
    printf("Error number     : 0x%x\n", err);
    printf("Error description: %s\n", s);
    CleanUp();
    if (!err)
        err = 1;
    exit(err);
}
