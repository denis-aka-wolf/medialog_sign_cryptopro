/*
 * Copyright(C) 2000-2001 Проект ИОК
 *
 * Этот файл содержит информацию, являющуюся
 * собственностью компании Крипто Про.
 *
 * Любая часть этого файла не может быть скопирована,
 * исправлена, переведена на другие языки,
 * локализована или модифицирована любым способом,
 * откомпилирована, передана по сети с или на
 * любую компьютерную систему без предварительного
 * заключения соглашения с компанией Крипто Про.
 *
 * Программный код, содержащийся в этом файле, предназначен
 * исключительно для целей обучения и не может быть использован
 * для защиты информации.
 *
 * Компания Крипто-Про не несет никакой
 * ответственности за функционирование этого кода.
 */

  /*!
   * \defgroup cloud_lib_c Файл cloud_lib.c
   * @{
   */

#include "reader/cloud.h"
#include "cpcsp/visibility.h"

typedef DWORD(*SetCloudCertificateToStore_Ptr)(
    const TDssServerInfo* serverInfo, const TDssCertificateInfo* containerInfo,
    const char* szContainerName,
    BOOL isLM, const WCHAR *wszProvName, DWORD dwProvType);

typedef DWORD(*ExtendedSetCloudCertificateToStore_Ptr)(
    const TDssServerInfo* serverInfo, unsigned serverInfoVersion, const TDssCertificateInfo* containerInfo,
    const char* szContainerName,
    BOOL isLM, const WCHAR* wszProvName, DWORD dwProvType);

typedef DWORD(*DssCertificatesEnumOpen_Ptr)(const TDssServerInfo* serverInfo,
    TDssCertificatesEnumContext *enumContextPtr);

typedef DWORD(*ExtendedDssCertificatesEnumOpen_Ptr)(const TDssServerInfo* serverInfo,
    unsigned serverInfoVersion, TDssCertificatesEnumContext* enumContextPtr);

typedef DWORD(*DssCertificateEnumNext_Ptr)(TDssCertificatesEnumContext enumContext,
    TDssCertificateInfo* containerInfo);

typedef void(*DssCertificatesEnumClose_Ptr)(
    TDssCertificatesEnumContext enumContext);

typedef DWORD(*FormContainerName_Ptr)(const TDssServerInfo* serverInfo,
    unsigned certificateId, char *szContName, size_t *contNameSize);

typedef DWORD(*DssDropAuthCookies_Ptr)(const TDssServerInfo*);

typedef DWORD(*DssSetConnectionTimeout_Ptr)(unsigned short timeout);

typedef DWORD(*DssGetConnectionTimeout_Ptr)(unsigned short *timeout);

typedef DWORD(*CloudServerSettingsEnumOpen_Ptr)(TCloudServerEnumCtx* enum_ctx);

typedef DWORD(*CloudServerSettingsEnumOpenFromDiscovery_Ptr)(const char* szDiscoveryURL, TCloudServerEnumCtx* enum_ctx);

typedef DWORD(*CloudServerSettingsEnumNext_Ptr)(TCloudServerEnumCtx, TDssServerInfo*);

typedef DWORD(*ExtendedCloudServerSettingsEnumNext_Ptr)(TCloudServerEnumCtx, unsigned, TDssServerInfo*);

typedef void(*CloudServerSettingsEnumClose_Ptr)(TCloudServerEnumCtx);

typedef DWORD(*SaveCloudServerSettings_Ptr)(const TDssServerInfo*, BOOL);

typedef DWORD(*SaveExtendedCloudServerSettings_Ptr)(const TDssServerInfo*, unsigned, BOOL);

typedef DWORD(*DeleteCloudServerSettings_Ptr)(const char *szUnique);

typedef void(*UpdateCloudServerSettings_Ptr)();

typedef void(*UpdateCloudServerSettingsUsingDiscovery_Ptr)(const char* szDiscoveryURL);

typedef DWORD(*UpdateCloudCertificates_Ptr)(const char *szUnique);

static SetCloudCertificateToStore_Ptr SetCloudCertificateToStore_ptr = NULL;
static ExtendedSetCloudCertificateToStore_Ptr ExtendedSetCloudCertificateToStore_ptr = NULL;
static DssCertificatesEnumOpen_Ptr DssCertificatesEnumOpen_ptr = NULL;
static ExtendedDssCertificatesEnumOpen_Ptr ExtendedDssCertificatesEnumOpen_ptr = NULL;
static DssCertificateEnumNext_Ptr DssCertificateEnumNext_ptr = NULL;
static DssCertificatesEnumClose_Ptr DssCertificatesEnumClose_ptr = NULL;
static FormContainerName_Ptr FormContainerName_ptr = NULL;
static DssDropAuthCookies_Ptr DssDropAuthCookies_ptr = NULL;
static DssSetConnectionTimeout_Ptr DssSetConnectionTimeout_ptr = NULL;
static DssGetConnectionTimeout_Ptr DssGetConnectionTimeout_ptr = NULL;
static CloudServerSettingsEnumOpen_Ptr CloudServerSettingsEnumOpen_ptr = NULL;
static CloudServerSettingsEnumOpenFromDiscovery_Ptr CloudServerSettingsEnumOpenFromDiscovery_ptr = NULL;
static CloudServerSettingsEnumNext_Ptr CloudServerSettingsEnumNext_ptr = NULL;
static ExtendedCloudServerSettingsEnumNext_Ptr ExtendedCloudServerSettingsEnumNext_ptr = NULL;
static CloudServerSettingsEnumClose_Ptr CloudServerSettingsEnumClose_ptr = NULL;
static SaveCloudServerSettings_Ptr SaveCloudServerSettings_ptr = NULL;
static SaveExtendedCloudServerSettings_Ptr SaveExtendedCloudServerSettings_ptr = NULL;
static DeleteCloudServerSettings_Ptr DeleteCloudServerSettings_ptr = NULL;
static UpdateCloudServerSettings_Ptr UpdateCloudServerSettings_ptr = NULL;
static UpdateCloudServerSettingsUsingDiscovery_Ptr UpdateCloudServerSettingsUsingDiscovery_ptr = NULL;
static UpdateCloudCertificates_Ptr UpdateCloudCertificates_ptr = NULL;
#ifdef _WIN32
#include <Msi.h>
#ifdef _WIN64
#define CLOUD_COMPONENT_ID _TEXT("{965D877B-C425-454D-A739-DDA3BF2E8B2A}")
#else //_WIN64
#define CLOUD_COMPONENT_ID _TEXT("{2F20ACAF-C99B-48DF-B418-DD94C89627A5}")
#endif //_WIN64
static TSupModuleInstance GetCloudLibrary()
{
    const TCHAR * tszComponentBuf = CLOUD_COMPONENT_ID;
    TCHAR szProductBuf[MAX_GUID_CHARS + 1] = { 0 };
    DWORD dwProductIndex = 0;

    while (ERROR_SUCCESS == MsiEnumClients(tszComponentBuf, dwProductIndex++,
	szProductBuf)) {
	TCHAR szPath[MAX_PATH];
	DWORD dwPath = MAX_PATH;
	if (INSTALLSTATE_LOCAL == MsiGetComponentPath(szProductBuf,
	    tszComponentBuf, szPath, &dwPath)) {
	    return support_load_dll(szPath, SUP_LOAD_LIBRARY_STD);
	}
    }
    return NULL;
}
#else //_WIN32
static TSupModuleInstance GetCloudLibrary()
{
    return support_load_library_registry(_TEXT("librdrcloud.so"), 
	SUP_LOAD_LIBRARY_DEFAULT | SUP_LOAD_LIBRARY_SEPARATE |
	SUP_LOAD_LIBRARY_LAZY);
}
#endif //_WIN32

DWORD LoadCloudLibrary() {
    if (!DssCertificatesEnumClose_ptr) {
	TSupModuleInstance library = GetCloudLibrary();
	if (!library)
	    return (DWORD)NTE_PROVIDER_DLL_FAIL;

	SetCloudCertificateToStore_ptr = (SetCloudCertificateToStore_Ptr)
	    support_load_library_getaddr(library, "SetCloudCertificateToStore");
	ExtendedSetCloudCertificateToStore_ptr = (ExtendedSetCloudCertificateToStore_Ptr)
	    support_load_library_getaddr(library, "ExtendedSetCloudCertificateToStore");
	DssCertificatesEnumOpen_ptr = (DssCertificatesEnumOpen_Ptr)
	    support_load_library_getaddr(library, "DssCertificatesEnumOpen");
	ExtendedDssCertificatesEnumOpen_ptr = (ExtendedDssCertificatesEnumOpen_Ptr)
	    support_load_library_getaddr(library, "ExtendedDssCertificatesEnumOpen");
	DssCertificateEnumNext_ptr = (DssCertificateEnumNext_Ptr)
	    support_load_library_getaddr(library, "DssCertificateEnumNext");
	DssCertificatesEnumClose_ptr = (DssCertificatesEnumClose_Ptr)
	    support_load_library_getaddr(library, "DssCertificatesEnumClose");
	FormContainerName_ptr = (FormContainerName_Ptr)
	    support_load_library_getaddr(library, "FormContainerName");
	DssDropAuthCookies_ptr = (DssDropAuthCookies_Ptr)
	    support_load_library_getaddr(library, "DssDropAuthCookies");
	DssSetConnectionTimeout_ptr = (DssSetConnectionTimeout_Ptr)
	    support_load_library_getaddr(library, "DssSetConnectionTimeout");
	DssGetConnectionTimeout_ptr = (DssGetConnectionTimeout_Ptr)
	    support_load_library_getaddr(library, "DssGetConnectionTimeout");
	CloudServerSettingsEnumOpen_ptr = (CloudServerSettingsEnumOpen_Ptr)
	    support_load_library_getaddr(library, "CloudServerSettingsEnumOpen");
	CloudServerSettingsEnumOpenFromDiscovery_ptr = (CloudServerSettingsEnumOpenFromDiscovery_Ptr)
	    support_load_library_getaddr(library, "CloudServerSettingsEnumOpenFromDiscovery");
	CloudServerSettingsEnumNext_ptr = (CloudServerSettingsEnumNext_Ptr)
	    support_load_library_getaddr(library, "CloudServerSettingsEnumNext");
	ExtendedCloudServerSettingsEnumNext_ptr = (ExtendedCloudServerSettingsEnumNext_Ptr)
	    support_load_library_getaddr(library, "ExtendedCloudServerSettingsEnumNext");
	CloudServerSettingsEnumClose_ptr = (CloudServerSettingsEnumClose_Ptr)
	    support_load_library_getaddr(library, "CloudServerSettingsEnumClose");
	SaveCloudServerSettings_ptr = (SaveCloudServerSettings_Ptr)
	    support_load_library_getaddr(library, "SaveCloudServerSettings");
	SaveExtendedCloudServerSettings_ptr = (SaveExtendedCloudServerSettings_Ptr)
	    support_load_library_getaddr(library, "SaveExtendedCloudServerSettings");
	DeleteCloudServerSettings_ptr = (DeleteCloudServerSettings_Ptr)
	    support_load_library_getaddr(library, "DeleteCloudServerSettings");
	UpdateCloudServerSettings_ptr = (UpdateCloudServerSettings_Ptr)
	    support_load_library_getaddr(library, "UpdateCloudServerSettings");
	UpdateCloudServerSettingsUsingDiscovery_ptr = (UpdateCloudServerSettingsUsingDiscovery_Ptr)
	    support_load_library_getaddr(library, "UpdateCloudServerSettingsUsingDiscovery");
	UpdateCloudCertificates_ptr = (UpdateCloudCertificates_Ptr)
	    support_load_library_getaddr(library, "UpdateCloudCertificates");
	if (!SetCloudCertificateToStore_ptr ||
	    !ExtendedSetCloudCertificateToStore_ptr ||
	    !DssCertificatesEnumOpen_ptr ||
	    !ExtendedDssCertificatesEnumOpen_ptr ||
	    !DssCertificateEnumNext_ptr ||
	    !DssCertificatesEnumClose_ptr ||
	    !FormContainerName_ptr ||
	    !DssDropAuthCookies_ptr ||
	    !DssSetConnectionTimeout_ptr ||
	    !DssGetConnectionTimeout_ptr ||
	    !CloudServerSettingsEnumOpen_ptr ||
	    !CloudServerSettingsEnumOpenFromDiscovery_ptr ||
	    !CloudServerSettingsEnumNext_ptr ||
	    !ExtendedCloudServerSettingsEnumNext_ptr ||
	    !CloudServerSettingsEnumClose_ptr ||
	    !SaveCloudServerSettings_ptr ||
	    !SaveExtendedCloudServerSettings_ptr ||
	    !DeleteCloudServerSettings_ptr ||
	    !UpdateCloudServerSettings_ptr ||
	    !UpdateCloudServerSettingsUsingDiscovery_ptr ||
	    !UpdateCloudCertificates_ptr
	    )
	{
	    SetCloudCertificateToStore_ptr = NULL;
	    ExtendedSetCloudCertificateToStore_ptr = NULL;
	    DssCertificatesEnumOpen_ptr = NULL;
	    ExtendedCloudServerSettingsEnumNext_ptr = NULL;
	    DssCertificateEnumNext_ptr = NULL;
	    DssCertificatesEnumClose_ptr = NULL;
	    FormContainerName_ptr = NULL;
	    DssDropAuthCookies_ptr = NULL;
	    DssSetConnectionTimeout_ptr = NULL;
	    DssGetConnectionTimeout_ptr = NULL;
	    CloudServerSettingsEnumOpen_ptr = NULL;
	    CloudServerSettingsEnumOpenFromDiscovery_ptr = NULL;
	    CloudServerSettingsEnumNext_ptr = NULL;
	    ExtendedCloudServerSettingsEnumNext_ptr = NULL;
	    CloudServerSettingsEnumClose_ptr = NULL;
	    SaveCloudServerSettings_ptr = NULL;
	    SaveExtendedCloudServerSettings_ptr = NULL;
	    DeleteCloudServerSettings_ptr = NULL;
	    UpdateCloudServerSettings_ptr = NULL;
	    UpdateCloudServerSettingsUsingDiscovery_ptr = NULL;
	    UpdateCloudCertificates_ptr = NULL;
	    return (DWORD)NTE_PROVIDER_DLL_FAIL;
	}
    }
    return ERROR_SUCCESS;
}

CPRO_PUBLIC_API DWORD SetCloudCertificateToStore(const TDssServerInfo* serverInfo, const TDssCertificateInfo* containerInfo,
    const char* szContainerName, BOOL isLM, const WCHAR *wszProvName, DWORD dwProvType)
{
    return SetCloudCertificateToStore_ptr(serverInfo, containerInfo, szContainerName, isLM, wszProvName, dwProvType);
}

CPRO_PUBLIC_API DWORD ExtendedSetCloudCertificateToStore(const TDssServerInfo* serverInfo, unsigned serverInfoVersion,
    const TDssCertificateInfo* containerInfo, const char* szContainerName, BOOL isLM, const WCHAR* wszProvName, DWORD dwProvType)
{
    return ExtendedSetCloudCertificateToStore_ptr(serverInfo, serverInfoVersion, containerInfo, szContainerName, isLM,
	wszProvName, dwProvType);
}

CPRO_PUBLIC_API DWORD DssCertificatesEnumOpen(const TDssServerInfo* serverInfo, TDssCertificatesEnumContext * enumContextPtr)
{
    return DssCertificatesEnumOpen_ptr(serverInfo, enumContextPtr);
}

CPRO_PUBLIC_API DWORD ExtendedDssCertificatesEnumOpen(const TDssServerInfo* serverInfo, unsigned serverInfoVersion,
    TDssCertificatesEnumContext* enumContextPtr)
{
    return ExtendedDssCertificatesEnumOpen_ptr(serverInfo, serverInfoVersion, enumContextPtr);
}

CPRO_PUBLIC_API DWORD DssCertificateEnumNext(TDssCertificatesEnumContext enumContext, TDssCertificateInfo* containerInfo)
{
    return DssCertificateEnumNext_ptr(enumContext, containerInfo);
}

CPRO_PUBLIC_API void DssCertificatesEnumClose(TDssCertificatesEnumContext enumContext)
{
    DssCertificatesEnumClose_ptr(enumContext);
}

CPRO_PUBLIC_API DWORD FormContainerName(const TDssServerInfo* serverInfo, unsigned certificateId,
    char *szContName, size_t *contNameSize)
{
    return FormContainerName_ptr(serverInfo, certificateId, szContName,
	contNameSize);
}

CPRO_PUBLIC_API DWORD DssDropAuthCookies(const TDssServerInfo* serverInfo)
{
    return DssDropAuthCookies_ptr(serverInfo);
}

CPRO_PUBLIC_API DWORD DssSetConnectionTimeout(unsigned short timeout)
{
    return DssSetConnectionTimeout_ptr(timeout);
}

CPRO_PUBLIC_API DWORD DssGetConnectionTimeout(unsigned short *timeout)
{
    return DssGetConnectionTimeout_ptr(timeout);
}

CPRO_PUBLIC_API DWORD CloudServerSettingsEnumOpen(TCloudServerEnumCtx* enum_ctx)
{
    return CloudServerSettingsEnumOpen_ptr(enum_ctx);
}

CPRO_PUBLIC_API DWORD CloudServerSettingsEnumOpenFromDiscovery(const char* szDiscoveryURL, TCloudServerEnumCtx* enum_ctx)
{
    return CloudServerSettingsEnumOpenFromDiscovery_ptr(szDiscoveryURL, enum_ctx);
}

CPRO_PUBLIC_API DWORD CloudServerSettingsEnumNext(TCloudServerEnumCtx enum_ctx, TDssServerInfo* serverInfo)
{
    return CloudServerSettingsEnumNext_ptr(enum_ctx, serverInfo);
}

CPRO_PUBLIC_API DWORD ExtendedCloudServerSettingsEnumNext(TCloudServerEnumCtx enum_ctx, unsigned serverInfoVersion,
    TDssServerInfo* serverInfo)
{
    return ExtendedCloudServerSettingsEnumNext_ptr(enum_ctx, serverInfoVersion, serverInfo);
}

CPRO_PUBLIC_API void CloudServerSettingsEnumClose(TCloudServerEnumCtx enum_ctx)
{
    CloudServerSettingsEnumClose_ptr(enum_ctx);
}

CPRO_PUBLIC_API DWORD SaveCloudServerSettings(const TDssServerInfo* serverInfo, BOOL isGlobal)
{
    return SaveCloudServerSettings_ptr(serverInfo, isGlobal);
}

CPRO_PUBLIC_API DWORD SaveExtendedCloudServerSettings(const TDssServerInfo* serverInfo, unsigned serverInfoVersion, BOOL isGlobal)
{
    return SaveExtendedCloudServerSettings_ptr(serverInfo, serverInfoVersion, isGlobal);
}

CPRO_PUBLIC_API DWORD DeleteCloudServerSettings(const char *szUnique)
{
    return DeleteCloudServerSettings_ptr(szUnique);
}

CPRO_PUBLIC_API void UpdateCloudServerSettings()
{
    UpdateCloudServerSettings_ptr();
}

CPRO_PUBLIC_API void UpdateCloudServerSettingsUsingDiscovery(const char* szDiscoveryURL)
{
    UpdateCloudServerSettingsUsingDiscovery_ptr(szDiscoveryURL);
}

CPRO_PUBLIC_API DWORD UpdateCloudCertificates(const char *szUnique)
{
    return UpdateCloudCertificates_ptr(szUnique);
}

/*@}*/
