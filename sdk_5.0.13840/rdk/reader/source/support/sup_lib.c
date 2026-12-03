/*
 * Copyright(C) 2010 Проект ИОК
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
 */

#ifdef HAVE_DLFCN_H
    #include <dlfcn.h>
#endif /* HAVE_DLFCN_H */
#ifdef HAVE_LINK_H
    #include <link.h>
#endif /* HAVE_LINK_H */
#if defined FREEBSD // CSPNEW-225 Обход ошибки FreeBSD 6-7
    #include <sys/types.h>
    #include <sys/sysctl.h>
#endif

#ifdef UNIX
    #define USE_SIMPLE_LOG 1
#else
    #define USE_WITHOUT_LOG 1
#endif

#include "cpcsp/visibility.h"
#include "reader/support.h"
#include "reader/sup_dlfcn.h"

#ifdef UNIX
#if !defined(ANDROID)
static TSupModuleInstance support_load_dll(const TCHAR *path, int mode);
#endif
static void support_unload_dll(TSupModuleInstance handle);
#endif //UNIX

#ifdef _WIN32_LOAD_LIBRARY_REDIRECTION
#pragma comment (lib, "ntdll")

typedef struct _RTL_QUERY_REGISTRY_TABLE {
    PVOID QueryRoutine;
    ULONG Flags;
    PWSTR Name;
    PVOID EntryContext;
    ULONG DefaultType;
    PVOID DefaultData;
    ULONG DefaultLength;

} RTL_QUERY_REGISTRY_TABLE, *PRTL_QUERY_REGISTRY_TABLE;

#define RTL_QUERY_REGISTRY_DIRECT	0x00000020
#define RTL_QUERY_REGISTRY_TYPECHECK	0x00000100
#define RTL_QUERY_REGISTRY_REQUIRED	0x00000004 

#define RTL_REGISTRY_ABSOLUTE     0   // Path is a full path

#define RTL_QUERY_REGISTRY_TYPECHECK_SHIFT      24

NTSYSAPI
NTSTATUS
NTAPI
RtlQueryRegistryValues(
    ULONG RelativeTo,
    PCWSTR Path,
    __inout __drv_at(*(*QueryTable).EntryContext, __out)
    PRTL_QUERY_REGISTRY_TABLE QueryTable,
    __in_opt PVOID Context,
    __in_opt PVOID Environment
);

#endif /*_WIN32*/

#define LOCAL_PATH_LENGTH 255

CPRO_PUBLIC_API TSupModuleInstance support_load_library_registry(
    const TCHAR* dll_name,
    int def)
{
    TSupModuleInstance module = 0;
    //На Андроид ничего не делаем - там единая библиотека
#ifdef ANDROID
    UNUSED(dll_name);
    UNUSED(def);
#else /*ANDROID*/
    TCHAR sLocalPath[LOCAL_PATH_LENGTH + 1];
    TCHAR* path = sLocalPath;

#ifdef _WIN32 
    if (def != SUP_LOAD_LIBRARY_SYSTEM_PATH) {
#endif /*_WIN32*/
	int found_apppath = 0;
	size_t length = LOCAL_PATH_LENGTH;

	// Найдем регистрацию библиотеки в AppPath
	if (ERROR_SUCCESS == support_registry_get_app_path_ex(dll_name, &length, sLocalPath, FALSE)) {
	    found_apppath = 1;
	}
	else if (length > LOCAL_PATH_LENGTH) {
	    path = malloc((length + 1) * sizeof(TCHAR));
	    if (path == NULL) {
		return NULL;
	    }
	    if (ERROR_SUCCESS != support_registry_get_app_path_ex(dll_name, &length, path, FALSE)) {
		// Очень странная ситуация, но будем делать вид, что сломался первый вызов
		free(path); path = NULL;
	    }
	    else { //всё ок
		found_apppath = 1;
	    }
	}

	// Если не нашли в AppPath, то попробуем загрузить так, как передали сверху
	if (!found_apppath) {
	    // Без флага SUP_LOAD_LIBRARY_DEFAULT грузим только то, что нашлось в AppPath
	    if (!(def & SUP_LOAD_LIBRARY_DEFAULT)) {
		return NULL;
	    }
	    path = (TCHAR*)dll_name;
	}

	// Если просили, поищем библиотеку в Library Redirection. Функциональность отключена.
#ifdef _WIN32_LOAD_LIBRARY_REDIRECTION
	if (def & SUP_LOAD_LIBRARY_REDIRECTION)
	{
	    RTL_QUERY_REGISTRY_TABLE QueryTables[2] = { 0 };
	    UNICODE_STRING sPath = { 0 };

	    QueryTables[0].Flags = RTL_QUERY_REGISTRY_DIRECT | RTL_QUERY_REGISTRY_REQUIRED | RTL_QUERY_REGISTRY_TYPECHECK;
	    QueryTables[0].Name = path;
	    QueryTables[0].EntryContext = &sPath;
	    QueryTables[0].DefaultType = (REG_EXPAND_SZ << RTL_QUERY_REGISTRY_TYPECHECK_SHIFT) | REG_NONE;
	    QueryTables[0].DefaultData = NULL;
	    QueryTables[0].DefaultLength = 0;
	    if (0 == RtlQueryRegistryValues(RTL_REGISTRY_ABSOLUTE, L"\\REGISTRY\\MACHINE\\SOFTWARE\\Crypto Pro\\Library Redirection", QueryTables, NULL, NULL))
	    {
		if (path != dll_name) free(path);
		path = malloc(sPath.Length + sizeof(TCHAR));
		if (!path) return NULL;
		path[sPath.Length / sizeof(TCHAR)] = 0;
		RtlCopyMemory(path, sPath.Buffer, sPath.Length);
		RtlFreeUnicodeString(&sPath);
	    }
	}
#endif

	// Пробуем загрузить.
	module = support_load_dll(path, def);
#ifdef _WIN32
    }
    // Попробуем загрузить прямо по имени
    if (!module && (path != dll_name)) {
	module = support_load_dll(dll_name, def);
    }
#endif // _WIN32

    if (path != dll_name && path != sLocalPath) {
	free(path);
    }
#endif /*ANDROID*/

#if defined(STATIC) && !defined(PIC)
#ifdef ANDROID
    return (module) ? module : (void *) -1; //RTLD_DEFAULT on ANDROID 32 бита. В 64 бита это 0, но его возвращать нельзя ибо дальше это будет как ошибка.
#else
    return (module) ? module : RTLD_DEFAULT;
#endif //ANDROID
#endif
    return module;
}

CPRO_PUBLIC_API void support_unload_library_registry(TSupModuleInstance handle)
{
    // код загрузки revocation provider из Chain.cpp опирается на то, что здесь ничего не делается
    support_unload_dll( handle );
}

DWORD support_registry_get_app_path(
    const TCHAR *path, size_t *length, TCHAR *dest )
{
    return support_registry_get_app_path_ex( path, length, dest, 0 );
}

#ifdef UNIX

#include "reader/ubi_mutex.h"

#if !defined(ANDROID)
static pthread_mutex_t  sdlopen_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t *pdlopen_mutex = &sdlopen_mutex;
static TSupportOnce init_flag = SUPPORT_ONCE_INIT;

#if !defined(KOS)
static void
dlopen_as_new_process()
{
    pthread_mutex_t *pd = NULL;
    int serrno = -1;

    if(NULL == (pd = malloc(sizeof(*pdlopen_mutex)))) {
	serrno = SUP_ERRNO;
	DbTrace(DB_ERROR, (EET_FTEXT(db_ctx, "malloc() fail %s(%d)"),
				SUP_STRERROR(serrno), serrno));
	return;
    }
    if(pthread_mutex_init(pd, NULL)) {
	serrno = SUP_ERRNO;
	DbTrace(DB_ERROR, (EET_FTEXT(db_ctx,
				"pthread_mutex_init() fail %s(%d)"),
				SUP_STRERROR(serrno), serrno));
	free(pd);
	return;
    }
    pdlopen_mutex = pd;
}
#endif

static void
dlopen_mutex_init(void)
{
    support_openlog("sup_lib", 0, 0);
#if !defined(KOS)
    pthread_atfork(NULL, NULL, dlopen_as_new_process);
#endif
}

static TSupModuleInstance support_load_dll(const TCHAR *path, int mode)
{
    TSupModuleInstance module;
    int open_mode = RTLD_LOCAL;
    int errlock = -1;

    support_once(&init_flag,dlopen_mutex_init);
    if(0 != (errlock = pthread_mutex_lock(pdlopen_mutex))) {
	DbTrace(DB_ERROR, (EET_FTEXT(db_ctx,
				"pthread_mutex_lock() fail %s(%d)"),
				SUP_STRERROR(errlock), errlock));
    }

    if( ( mode & SUP_LOAD_LIBRARY_LAZY ) ) 
	open_mode |= RTLD_LAZY;
    else
	open_mode |= RTLD_NOW;
#ifdef SOLARIS
    if( ( mode & SUP_LOAD_LIBRARY_SEPARATE ) ) 
	open_mode |= RTLD_GROUP;
    /*    ( mode & SUP_LOAD_LIBRARY_SEPARATE ) ? LM_ID_NEWLM :  */
#endif    
    // TODO: TODOX: Вопрос на который нет теста, а с какими правами 
    // должны работать конструкторы и деструкторы загружаемых библиотек?
    //
#ifdef IOS
    if (0 == _tcscmp(path, _TEXT("dummy.so")))
	module = NULL;
    else
#endif /*IOS*/
        module=support_n_dlopen(path, open_mode);
    
    if(!errlock) {
	if(0 != (errlock = pthread_mutex_unlock(pdlopen_mutex))) {
	    DbTrace(DB_ERROR, (EET_FTEXT(db_ctx,
				"pthread_mutex_unlock() fail %s(%d)"),
				SUP_STRERROR(errlock), errlock));
	}
    }
#ifndef STATIC
    if (NULL == module
	&& !(mode & SUP_LOAD_LIBRARY_NO_ERROR_LOG)) {
	DbTrace(DB_ERROR, (EET_FTEXT(db_ctx,
			    "%s(): dlerror() = %s"),
			    SFUNC, dlerror()));
    }
#endif
    return module;
}
#endif

static void support_unload_dll( TSupModuleInstance handle )
{
    // код загрузки revocation provider из Chain.cpp опирается на то, что здесь ничего не делается
    // TODO: Вопрос на который нет теста, а с какими правами
    // должны работать конструкторы и деструкторы загружаемых библиотек?
    if (handle)
	/* dlclose(handle); */ {};//cross: remove dlclose() for FreeBSD and curl
}

#if defined (ANDROID) || defined (IOS)
const void *JniDisplayMessage(void);
const void *JniDisplayMessageEx(void);
const void *JniSelectContainer(void);
const void *JniSelectReader(void);
const void *JniShowDialog(void);
const void *JniQueryPin(void);
const void *SCardEstablishContext(void);
const void *SCardEndTransaction(void);
const void *SCardStatus(void);
const void *SCardBeginTransaction(void);
const void *SCardReconnect(void);
const void *SCardReleaseContext(void);
const void *SCardDisconnect(void);
const void *SCardConnect(void);
const void *SCardTransmit(void);
const void *SCardGetStatusChange(void);
const void *SCardListReaders(void);
//const void *SCardControl(void);
const void *SCardGetAttrib(void);
const void *pcsc_reader_get_table(void);
const void *pcsc_reader_get_group_table(void);
const void *cryptoki_reader_get_table(void);
const void *cryptoki_reader_get_group_table(void);
const void *etoken_java_10_media_get_table(void);
const void *etoken_java_10b_media_get_table(void);
const void *etoken_pro16_media_get_table(void);
const void *etoken_pro32_media_get_table(void);
const void *etoken_pro_m420_media_get_table(void);
const void *etoken_pro_m420b_media_get_table(void);
const void *jacarta_emv_media_get_table(void);
const void *jacarta_lt_media_get_table(void);
const void *jacarta_media_get_table(void);
const void *rutokenecp_media_get_table(void);
const void *rutokenecpm_media_get_table(void);
const void *rutokenecpmsc_media_get_table(void);
const void *rutokenecpsc_media_get_table(void);
const void *rutokenlite_media_get_table(void);
const void *rutokenlitesc2_media_get_table(void);
const void *rutokennfc_media_get_table(void);
const void *rutokenfkc_media_get_table(void);
const void *rutokenfkc_nfc_media_get_table(void);
const void *rutokenfkcold_media_get_table(void);
const void *mskey_media_get_table(void);
//const void *aksim_media_get_table(void);
const void *bio_aui_rndm_get_table(void);
const void *bio_aui2_rndm_get_table(void);
const void *hdimage_reader_get_table(void);
const void *bio_gui_rndm_get_table(void);
const void *bio_gui2_rndm_get_table(void);
const void *cpsd_rndm_get_table(void);
const void *InitSecurityInterfaceA(void);
const void *InitSecurityInterfaceW(void);
const void *CPQueryPin(void);
const void *CPQueryPinEx(void);
const void *CPDisplayMessage(void);
const void *CPDisplayMessageEx(void);
const void *CPDisplayMessageAuto(void);
const void *CPSelectContainer(void);
const void *CPSelectReader(void);
const void *CPAskForSign(void);


typedef struct SYM_INFO_ {
    void	*sym;
    const char	*name;
} SYM_INFO;

static void *monolith_manual_dlsym(const char *name)
{
    static const SYM_INFO map_symbol_name[] = {
#if defined(ANDROID)
	{ JniDisplayMessage, "JniDisplayMessage" },
	{ JniDisplayMessageEx, "JniDisplayMessageEx" },
	{ JniSelectContainer, "JniSelectContainer" },
	{ JniSelectReader, "JniSelectReader" },
	{ JniShowDialog, "JniShowDialog" },
	{ JniQueryPin, "JniQueryPin" },
	{ bio_aui_rndm_get_table, "bio_aui_rndm_get_table" },
	{ bio_aui2_rndm_get_table, "bio_aui2_rndm_get_table" },

#if PROCESSOR_TYPE != PROC_TYPE_X64
	{ etoken_java_10_media_get_table, "etoken_java_10_media_get_table" },
	{ etoken_java_10b_media_get_table, "etoken_java_10b_media_get_table" },
	{ etoken_pro16_media_get_table, "etoken_pro16_media_get_table" },
	{ etoken_pro32_media_get_table, "etoken_pro32_media_get_table" },
	{ etoken_pro_m420_media_get_table, "etoken_pro_m420_media_get_table" },
	{ etoken_pro_m420b_media_get_table, "etoken_pro_m420b_media_get_table" },
	{ jacarta_emv_media_get_table, "jacarta_emv_media_get_table" },
	{ jacarta_lt_media_get_table, "jacarta_lt_media_get_table" },
	{ jacarta_media_get_table, "jacarta_media_get_table" },
	{ mskey_media_get_table, "mskey_media_get_table" },
#endif
#endif

#if defined(IOS)
	{ bio_gui_rndm_get_table, "bio_gui_rndm_get_table" },
	{ bio_gui2_rndm_get_table, "bio_gui2_rndm_get_table" },
#endif

#if !defined(LEGACY_IOS_BUILD)
	{ cryptoki_reader_get_table, "cryptoki_reader_get_table" },
	{ cryptoki_reader_get_group_table, "cryptoki_reader_get_group_table" },

	{ pcsc_reader_get_table, "pcsc_reader_get_table" },
	{ pcsc_reader_get_group_table, "pcsc_reader_get_group_table" },

#if defined(IOS) || PROCESSOR_TYPE != PROC_TYPE_X64
	{ rutokenecp_media_get_table, "rutokenecp_media_get_table" },
	{ rutokenecpsc_media_get_table, "rutokenecpsc_media_get_table" },
	{ rutokenecpm_media_get_table, "rutokenecpm_media_get_table" },
	{ rutokenecpmsc_media_get_table, "rutokenecpmsc_media_get_table" },
	{ rutokenfkc_media_get_table, "rutokenfkc_media_get_table" },
	{ rutokenfkc_nfc_media_get_table, "rutokenfkc_nfc_media_get_table" },
	{ rutokenfkcold_media_get_table, "rutokenfkcold_media_get_table" },
	{ rutokenlite_media_get_table, "rutokenlite_media_get_table" },
	{ rutokenlitesc2_media_get_table, "rutokenlitesc2_media_get_table" },
	{ rutokennfc_media_get_table, "rutokennfc_media_get_table" },
//        { aksim_media_get_table, "aksim_media_get_table" },
#endif
#endif

	{ CPAskForSign, "CPAskForSign" },
	{ CPDisplayMessageAuto, "CPDisplayMessageAuto" },
	{ CPDisplayMessageEx, "CPDisplayMessageEx" },
	{ CPQueryPinEx, "CPQueryPinEx" },
	{ CPSelectContainer, "CPSelectContainer" },
	{ CPSelectReader, "CPSelectReader" },

	{ cpsd_rndm_get_table, "cpsd_rndm_get_table" },
	{ hdimage_reader_get_table, "hdimage_reader_get_table" },

	{ InitSecurityInterfaceA, "InitSecurityInterfaceA" },
	{ InitSecurityInterfaceW, "InitSecurityInterfaceW" },

	{ SCardBeginTransaction, "SCardBeginTransaction" },
	{ SCardConnect, "SCardConnect" },
	{ SCardDisconnect, "SCardDisconnect" },
	{ SCardEndTransaction, "SCardEndTransaction" },
	{ SCardEstablishContext, "SCardEstablishContext" },
	{ SCardGetAttrib, "SCardGetAttrib" },
	{ SCardGetStatusChange, "SCardGetStatusChange" },
	{ SCardListReaders, "SCardListReaders" },
	{ SCardReconnect, "SCardReconnect" },
	{ SCardReleaseContext, "SCardReleaseContext" },
	{ SCardStatus, "SCardStatus" },
	{ SCardTransmit, "SCardTransmit" }
    };

    size_t map_length = _countof(map_symbol_name);
    void *sym = NULL;
    for (size_t i = 0; i < map_length; ++i) {
	if (strcmp(map_symbol_name[i].name, name) == 0) {
	    sym = map_symbol_name[i].sym;
	    break;
	}
    }
    return sym;
}
#endif /*ANDROID || IOS*/

CPRO_PUBLIC_API TSupProc support_load_library_getaddr(TSupModuleInstance handle, const char *name)
{
#if defined (ANDROID) || defined (IOS)
    UNUSED(handle);
    void *sym = monolith_manual_dlsym(name);
    if (!sym) {
	sym = dlsym(RTLD_DEFAULT, name);
    }
    if (!sym) {
	DbTrace(DB_ERROR, (EET_FTEXT(db_ctx, "symbol not found %s"), name));
    }
    return sym;
#else
    return dlsym(handle,name);
#endif
}

DWORD support_registry_get_app_path_ex(
    const TCHAR *path, size_t *length, TCHAR *dest, int do_not_use_this_file_path )

{
    DWORD code;
    TCHAR *reg_path = NULL;
    static const TCHAR SUPPORT_DEFAULT_PATH[] = _TEXT( "\\config\\apppath\\" );

    UNUSED(do_not_use_this_file_path);
    reg_path = malloc( _tcslen(path) * sizeof(TCHAR) + sizeof(SUPPORT_DEFAULT_PATH) );
    if( reg_path == NULL )
	return (DWORD)NTE_NO_MEMORY;
    _tcscpy( reg_path, SUPPORT_DEFAULT_PATH );
    _tcscpy( reg_path + sizeof(SUPPORT_DEFAULT_PATH)/sizeof(TCHAR)-1, path );
    code = support_registry_get_string( reg_path, length, dest );
    free( reg_path );
    return code;
}
#else /* !UNIX */

TSupModuleInstance support_load_dll(const TCHAR* path, int mode)
{
    TSupModuleInstance module = NULL;
    UINT i = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (mode & SUP_LOAD_LIBRARY_SYSTEM_PATH) {
#if !defined(LOAD_LIBRARY_SEARCH_SYSTEM32)
#define LOAD_LIBRARY_SEARCH_SYSTEM32   0x00000800
#endif
	if (/*IsWindows8OrGreater() || */GetProcAddress(GetModuleHandle(_TEXT("kernel32.dll")), "SetDefaultDllDirectories")) {
	    module = LoadLibraryEx(path, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	}
	else {
	    TCHAR sSystemBuffer[MAX_PATH];
	    UINT result = GetSystemDirectory(sSystemBuffer, MAX_PATH);
	    if (result > 0 && result < MAX_PATH) {
		if (_tcslen(sSystemBuffer) + _tcslen(path) + 1 < MAX_PATH) {
		    _tcscat(sSystemBuffer, _TEXT("\\"));
		    _tcscat(sSystemBuffer, path);
		    module = LoadLibrary(sSystemBuffer);
		}
	    }
	}
    }
    else {
	module = LoadLibrary(path);
    }
    SetErrorMode(i);
    return module;
}

void support_unload_dll( TSupModuleInstance handle )
{
    // код загрузки revocation provider из Chain.cpp опирается на то, что здесь ничего не делается
    /*FreeLibrary*/(handle);
}

TSupProc support_load_library_getaddr(TSupModuleInstance handle, const char *name)
{
    return GetProcAddress(handle,name);
}

/* На Windows реализовать support_registry_get_app_path через 
 support_registry_get_string не получается, появляется проблема куриц и яиц:
 DLL cpsuprt еще не подгружен, и функция support_registry_get_string не
 доступна, все циклится в усмерть. Интересно, как работало на Unix-е?
 */
#include "apppath.h"

BOOL support_init_module_path()
{
    return InitModulePath();
}

DWORD support_registry_get_app_path_ex(
    const TCHAR *path, size_t *length, TCHAR *dest, int do_not_use_this_file_path )
{
    DWORD ll = (DWORD)( *length ? ( *length + 1 ) * sizeof( TCHAR ) : 0) ;
    if( !GetAppPathEx( path, dest, &ll, do_not_use_this_file_path ) ) {
	*length = ll / sizeof( TCHAR ) - 1;
	return (DWORD)ERROR_FILE_NOT_FOUND;
    }
    *length = ll / sizeof( TCHAR ) - 1;
    return ERROR_SUCCESS;
}
#endif /* !UNIX */
