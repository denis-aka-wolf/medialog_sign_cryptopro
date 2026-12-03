/*
 * Copyright(C) 2000 Проект ИОК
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

 /*!
  * \file $RCSfile$
  * \version $Revision: 261019 $
  * \date $Date:: 2023-08-30 11:13:39 +0300#$
  * \author $Author: anna $
  * \brief Функции обработки файла-информации
  */

#include <cstdio>
#include "json/json.h"
#include "fkc_emul.h"
#include "file_system_opers.h"
#include "fkc_elliptic.h"


#define DWORDLENGTH 4


static const TCHAR* FKC_COMMON_INFO_FILE_NAME = _TEXT("fkcinfo_common.json");
static const TCHAR* FKC_INFO_FILE_NAME = _TEXT("fkcinfo.json");

typedef struct {
#if defined _WIN32
    HANDLE handle;
    DWORD access; /*!< Способ доступа к файлу. */
#else
    FILE *handle;
#endif /* _WIN32 */
} InfoFile;

static DWORD infofile_open(const TCommonConstContext * common_context, InfoFile *handle, BOOL forRead, const TCHAR * folder, const TCHAR* infofile_name)
{
    const TCHAR *fname = infofile_name;
    DWORD code = 0;
    TCHAR * file_name = NULL;
#ifdef UNIX
    char str_mode[3];
    handle->handle = NULL;
#else
    DWORD dwCreationDisposition = 0;
    handle->handle = INVALID_HANDLE_VALUE;
#endif

    code = make_full_path(common_context, folder, fname, &file_name);
    if (code) {
	goto done;
    }

#ifdef UNIX
    str_mode[2] = str_mode[1] = '\0';

    if (forRead) {
	str_mode[0] = 'r';
    }
    else {
	str_mode[0] = 'w';
    }
    if (support_thread_actualize_uids() != ERROR_SUCCESS) {
	code = (DWORD)NTE_PERM;
	goto done;
    }

    handle->handle = fopen(file_name, str_mode);
    /* free( file_name ); */
    /* Проверить на Write Protect */
    /* Проверить на наличие свободного места. */
    if (handle->handle == NULL) {
	code = fkchdimg_os_error();
	support_thread_deactualize_uids();
	if (errno == ENOENT) {
	    code = (DWORD)ERROR_FILE_NOT_FOUND;
	    goto done;
	}
	goto done;
    }
    if (fchmod(fileno(handle->handle), S_IRUSR | S_IWUSR)) {
	code = fkchdimg_os_error();
	support_thread_deactualize_uids();
	fclose(handle->handle);
	handle->handle = NULL;
	goto done;
    }
    support_thread_deactualize_uids();

#else /* UNIX */
    if (forRead) {
	dwCreationDisposition = OPEN_EXISTING;
	handle->access = GENERIC_READ;
    }
    else {
	dwCreationDisposition = CREATE_ALWAYS;
	handle->access = GENERIC_READ | GENERIC_WRITE;
    }

    handle->handle = CreateFile(file_name, handle->access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, dwCreationDisposition, FILE_ATTRIBUTE_ARCHIVE, NULL);
    if (handle->handle == INVALID_HANDLE_VALUE) {
	code = fkchdimg_os_error();
	goto done;
    }
    if (!forRead) {
	if (!FlushFileBuffers(handle->handle)) {
	    code = fkchdimg_os_error();
	    CloseHandle(handle->handle);
	    handle->handle = INVALID_HANDLE_VALUE;
	    goto done;
	}
    }
#endif /* UNIX */
done:
    free(file_name);
    return code;
}

static void infofile_close(InfoFile *handle)
{

#ifdef UNIX
    fclose(handle->handle);
    handle->handle = NULL;
#else /* UNIX */
    if (handle->handle != INVALID_HANDLE_VALUE) {
	FILETIME time1;
	FILETIME time2;
	SYSTEMTIME cur_time;
	unsigned int last_error_mode;
	last_error_mode = 0;

	GetSystemTime(&cur_time);
	// TODO проверять код возврата
	SystemTimeToFileTime(&cur_time, &time2);
	GetFileTime(handle->handle, &time1, NULL, NULL);
	if ((handle->access & GENERIC_WRITE) && !SetFileTime(handle->handle, &time1, &time2, &time2)) {
	    if (fkchdimg_os_error() != (DWORD)SCARD_E_NOT_READY) goto done;
	}
	last_error_mode = SetErrorMode(0);
	CloseHandle(handle->handle);
	SetErrorMode(last_error_mode);
    }
done:
    handle->handle = INVALID_HANDLE_VALUE;
#endif /* UNIX */
    return;
}

static DWORD infofile_length(InfoFile *handle, size_t * length)
{
#ifndef UNIX
    BY_HANDLE_FILE_INFORMATION finfo;
#endif /* UNIX */

#ifdef UNIX
    if (fseek(handle->handle, 0, SEEK_END))
	return fkchdimg_os_error();
    *length = (size_t)ftell(handle->handle);
    if (*length == (size_t)-1)
	return fkchdimg_os_error();
#else /* UNIX */
    if (!GetFileInformationByHandle(handle->handle, &finfo))
	return fkchdimg_os_error();
    *length = (size_t)finfo.nFileSizeLow;
    if (finfo.nFileSizeHigh)
	*length = (size_t)-1;
#endif /* UNIX */
    return ERROR_SUCCESS;
}

static DWORD infofile_read(InfoFile *handle, TSupSysInfo *info)
{
    TReaderInfoRead *inf = (TReaderInfoRead*)info;

#ifdef UNIX
    size_t loc_read = 0;
    DWORD code;
#else /* UNIX */
    DWORD loc_read = 0;
    void *buffer = (void*)inf->info.info;
#endif /* UNIX */

    SUPSYS_PRE_WRITE_PTRS(inf->info.info, inf->info.length);

#ifdef UNIX
    if (fseek(handle->handle, inf->from, SEEK_SET))
	return fkchdimg_os_error();
    errno = 0;
    loc_read = fread(inf->info.info, 1, inf->info.length, handle->handle);
    if ((code = fkchdimg_os_error()))
	return code;
#else /* UNIX */
    if (handle->handle == INVALID_HANDLE_VALUE)
	return (DWORD)SCARD_E_NOT_READY;
    SUPSYS_PRE(inf->from <= MAXLONG);
    LARGE_INTEGER from;
    from.QuadPart = inf->from;
    if (SetFilePointerEx(handle->handle, from, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER)
	return fkchdimg_os_error();
    SUPSYS_PRE(inf->info.length <= MAXLONG);
    if (!ReadFile(handle->handle, buffer, (long)inf->info.length, &loc_read, NULL))
	return fkchdimg_os_error();
#endif /* UNIX */
    inf->info.length -= (size_t)loc_read;
    return ERROR_SUCCESS;
}

static DWORD infofile_write(InfoFile *handle, TSupSysInfo *info)
{
    TReaderInfoWrite *inf = (TReaderInfoWrite*)info;

#ifdef UNIX
    size_t loc_writen;
#else /* UNIX */
    DWORD loc_writen = 0;
    void *buffer = (void*)inf->info.info;
#endif /* UNIX */

    SUPSYS_PRE(inf->from <= LONG_MAX);
    SUPSYS_PRE(inf->info.length <= LONG_MAX);

    SUPSYS_PRE_READ_PTRS(inf->info.info, inf->info.length);

#ifdef UNIX
    if (handle->handle == NULL)
#else
    if (handle->handle == INVALID_HANDLE_VALUE)
#endif
	return (DWORD)SCARD_E_NOT_READY;
#ifdef UNIX
    if (fseek(handle->handle, inf->from, SEEK_SET))
	return fkchdimg_os_error();
    loc_writen = fwrite(inf->info.info, 1, inf->info.length, handle->handle);
    if (loc_writen != inf->info.length)
	return fkchdimg_os_error();
#else /* UNIX */
    LARGE_INTEGER from;
    from.QuadPart = inf->from;
    if (SetFilePointerEx(handle->handle, from, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER)
	return fkchdimg_os_error();
    if (!WriteFile(handle->handle, buffer, (LONG)inf->info.length, &loc_writen, NULL))
	return fkchdimg_os_error();
#endif /* UNIX */
    inf->info.length -= (size_t)loc_writen;
    return ERROR_SUCCESS;
}

static void my_copy_to_string(Json::Value* dest, const BYTE * source, size_t length)
{
    std::string str;
    for (size_t i = 0; i < length; ++i) {
	BYTE hi = ((source[i] >> 4) & 0xf);
	if (hi <= 9)
	    str += (char)(hi + '0');
	else
	    str += (char)((hi - 0xA) + 'A');

	BYTE lo = source[i] & 0xf;
	if (lo <= 9)
	    str += (char)(lo + '0');
	else
	    str += (char)((lo - 0xA) + 'A');
    }
    *dest = str;
}
static void  my_copy_to_byte(BYTE *dest, const std::string & source, size_t length)
{
    for (size_t i = 0; i < length; i += 2) {
	char hi = source[i];
	if ('0' <= hi && hi <= '9')
	    hi = hi - '0';
	else
	    hi = hi - 'A' + 0xA;
	char lo = source[i + 1];
	if ('0' <= lo && lo <= '9')
	    lo = lo - '0';
	else
	    lo = lo - 'A' + 0xA;
	dest[i / 2] = (BYTE)(((hi & 0xf) << 4) + lo);
    }
}

/*запись в файл массива*/
static DWORD save_data_to_file(InfoFile *handle, const std::string & safe, size_t safelength)
{
    //size_t aslength;
    TReaderInfoWrite wrt;
    DWORD code;
    TReaderInfoLength len = 0;
    BYTE arrsafe[4096];
    memcpy(arrsafe, safe.c_str(), safelength);

    code = infofile_length(handle, (size_t*)&len);
    if (code) return code;
    wrt.from = len;
    wrt.info.info = arrsafe;
    wrt.info.length = safelength;
    code = infofile_write(handle, (TSupSysInfo*)&wrt);
    return code;
}

static DWORD loadEllipticPoint(pCP_CALL_CTX pCallCtx, LPELLIPTIC_POINT * elpoint, DWORD key_length, const Json::Value & Q)
{
    LPELLIPTIC_POINT tmp_point = NULL;
    uint64_t x[RDR_FKC_COORD_SIZE_512 / sizeof(uint64_t)] = {0};
    uint64_t y[RDR_FKC_COORD_SIZE_512 / sizeof(uint64_t)] = {0};
    uint64_t z[RDR_FKC_COORD_SIZE_512 / sizeof(uint64_t)] = {0};
    DWORD type = 0;
    *elpoint = NULL;

    if (Q.isMember("x") && Q["x"].isString() && strlen(Q["x"].asCString()) <= sizeof(x) * 2)
	my_copy_to_byte((BYTE*)x, Q["x"].asCString(), strlen(Q["x"].asCString()));
    else return (DWORD)ERROR_INVALID_PARAMETER;

    if (Q.isMember("y") && Q["y"].isString() && strlen(Q["y"].asCString()) <= sizeof(y) * 2)
	my_copy_to_byte((BYTE*)y, Q["y"].asCString(), strlen(Q["y"].asCString()));
    else return (DWORD)ERROR_INVALID_PARAMETER;

    if (Q.isMember("z") && Q["z"].isString() && strlen(Q["z"].asCString()) <= sizeof(z) * 2)
	my_copy_to_byte((BYTE*)z, Q["z"].asCString(), strlen(Q["z"].asCString()));
    else return (DWORD)ERROR_INVALID_PARAMETER;

    if (Q.isMember("type") && Q["type"].isIntegral())
	type = (DWORD)Q["type"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;

    tmp_point = CreateEllipticPoint(pCallCtx, x, y, z, key_length);
    if (!tmp_point)
	return (DWORD)NTE_FAIL;
    tmp_point->PointType = type;

    *elpoint = tmp_point;
    return 0;
}


static void saveEllipticPoint(const LPELLIPTIC_POINT point, const DWORD key_length, Json::Value & Q)
{
    if (point) {
	my_copy_to_string(&Q["x"], (BYTE*)point->x, (size_t)key_length);
	my_copy_to_string(&Q["y"], (BYTE*)point->y, (size_t)key_length);
	my_copy_to_string(&Q["z"], (BYTE*)point->z, (size_t)key_length);
	Q["type"] = (unsigned int)point->PointType;
    }
    else {
	Q["x"] = (const std::string &)"";
	Q["y"] = (const std::string &)"";
	Q["z"] = (const std::string &)"";
	Q["type"] = (unsigned int)0;
    }
}

DWORD get_const_params(pCP_CALL_CTX pCallCtx, TEmulContext *ctx, const TCHAR * folder, TContainerConstContext * const_ctx)
{
    memset(const_ctx, 0, sizeof(TContainerConstContext));
    DWORD code = fkchdimg_infofile_read(pCallCtx, ctx->common_context, folder, const_ctx);
    if (code == ERROR_FILE_NOT_FOUND) {
	emul_prepare_folder(ctx);
	code = fkchdimg_infofile_read(pCallCtx, ctx->common_context, folder, const_ctx);
    }
    return code;
}

static DWORD loadAuthCtx(pCP_CALL_CTX pCallCtx, TAuthParams *auth_ctx, const Json::Value & json_auth_ctx)
{
    DWORD code = ERROR_SUCCESS;
    Json::Value counters, simple_params, sespake_params;
    if (json_auth_ctx.isMember("simple_params")) {
	simple_params = json_auth_ctx["simple_params"];
	if (simple_params.isMember("retries") && simple_params["retries"].isIntegral())
	    auth_ctx->simple_params.retries = (unsigned int)simple_params["retries"].asInt();
	else return (DWORD)ERROR_INVALID_PARAMETER;
	if (simple_params.isMember("max_pass_len") && simple_params["max_pass_len"].isIntegral())
	    auth_ctx->simple_params.max_pass_len = (size_t)simple_params["max_pass_len"].asInt(); //-V103
	else return (DWORD)ERROR_INVALID_PARAMETER;
	if (simple_params.isMember("min_pass_len") && simple_params["min_pass_len"].isIntegral())
	    auth_ctx->simple_params.min_pass_len = (size_t)simple_params["min_pass_len"].asInt(); //-V103
	else return (DWORD)ERROR_INVALID_PARAMETER;
	if (simple_params.isMember("password") && simple_params["password"].isString() &&
	    strlen(simple_params["password"].asCString()) * 2 <= sizeof(auth_ctx->simple_params.password))
	    _ascii2cpy(auth_ctx->simple_params.password, simple_params["password"].asCString());
	else return (DWORD)ERROR_INVALID_PARAMETER;
    }
    if (json_auth_ctx.isMember("sespake_params")) {
	sespake_params = json_auth_ctx["sespake_params"];
	if (sespake_params.isMember("initial_password") && sespake_params["initial_password"].isString() &&
	    strlen(sespake_params["initial_password"].asCString()) * 2 <= sizeof(auth_ctx->sespake_params.initial_password))
	    _ascii2cpy(auth_ctx->sespake_params.initial_password, sespake_params["initial_password"].asCString());
	if (sespake_params.isMember("auth_order_length") && sespake_params["auth_order_length"].isIntegral())
	    auth_ctx->sespake_params.auth_order_length = (DWORD)sespake_params["auth_order_length"].asUInt();
	else return (DWORD)ERROR_INVALID_PARAMETER;
	if (sespake_params.isMember("AuthAlgNum") && sespake_params["AuthAlgNum"].isIntegral())
	    auth_ctx->sespake_params.AuthAlgNum = (DWORD)sespake_params["AuthAlgNum"].asUInt();
	else return (DWORD)ERROR_INVALID_PARAMETER;
	if (sespake_params.isMember("salt") && sespake_params["salt"].isString() && strlen(sespake_params["salt"].asCString()) <= sizeof(auth_ctx->sespake_params.salt) * 2)
	    my_copy_to_byte(auth_ctx->sespake_params.salt, sespake_params["salt"].asCString(), strlen(sespake_params["salt"].asCString()));
	else return (DWORD)ERROR_INVALID_PARAMETER;
	if (sespake_params.isMember("ind") && sespake_params["ind"].isIntegral())
	    auth_ctx->sespake_params.ind = (BYTE)sespake_params["ind"].asUInt();
	else return (DWORD)ERROR_INVALID_PARAMETER;

	if (sespake_params.isMember("Qpw"))
	    code = loadEllipticPoint(pCallCtx, &auth_ctx->sespake_params.Qpw, auth_ctx->sespake_params.auth_order_length, sespake_params["Qpw"]);
	if (code != ERROR_SUCCESS) return code;

	if (sespake_params.isMember("counters"))
	    counters = sespake_params["counters"];
	else {
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	if (counters.isMember("c_sespake") && counters["c_sespake"].isIntegral())
	    auth_ctx->sespake_params.counters.c_sespake = (DWORD)counters["c_sespake"].asUInt();
	else {
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	if (counters.isMember("c_fls") && counters["c_fls"].isIntegral())
	    auth_ctx->sespake_params.counters.c_fls = (DWORD)counters["c_fls"].asUInt();
	else {
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	if (counters.isMember("c_seqfls") && counters["c_seqfls"].isIntegral())
	    auth_ctx->sespake_params.counters.c_seqfls = (DWORD)counters["c_seqfls"].asUInt();
	else {
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	if (auth_ctx->sespake_params.AuthAlgNum > 0 && auth_ctx->sespake_params.AuthAlgNum != RDR_FKC_IDG_CP_UNKNOWN) {
	    auth_ctx->sespake_params.auth_curve = CreateEllipticCurveByParamsetNum(pCallCtx, auth_ctx->sespake_params.AuthAlgNum);
	    if (!auth_ctx->sespake_params.auth_curve) {
		code = (DWORD)ERROR_BAD_ARGUMENTS;
		goto done;
	    }
	}
    }
done:
    if (code) {
	DestroyEllipticPoint(pCallCtx, auth_ctx->sespake_params.Qpw);
	auth_ctx->sespake_params.Qpw = NULL;
    }
    return code;
}

static DWORD loadSignParams(pCP_CALL_CTX pCallCtx, TSignParams *sign_params,
    const Json::Value &json_sign_params)
{
    if (json_sign_params.isMember("secret_key_length") && json_sign_params["secret_key_length"].isIntegral())
	sign_params->secret_key_length = (DWORD)json_sign_params["secret_key_length"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_sign_params.isMember("AlgNum") && json_sign_params["AlgNum"].isIntegral())
	sign_params->AlgNum = (DWORD)json_sign_params["AlgNum"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_sign_params.isMember("isOldGost") && json_sign_params["isOldGost"].isIntegral())
	sign_params->isOldGost = json_sign_params["isOldGost"].asInt();
    else return(DWORD)ERROR_INVALID_PARAMETER;
    if (json_sign_params.isMember("isOidDH") && json_sign_params["isOidDH"].isIntegral())
	sign_params->isOidDH = json_sign_params["isOidDH"].asInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (sign_params->AlgNum > 0) {
	sign_params->curve = CreateEllipticCurveByParamsetNum(pCallCtx, sign_params->AlgNum);
	if (!sign_params->curve)
	    return (DWORD)ERROR_BAD_ARGUMENTS;
    }
    if (json_sign_params.isMember("dfkc") && json_sign_params["dfkc"].isString() &&
	strlen(json_sign_params["dfkc"].asCString()) <= (size_t)sign_params->secret_key_length * 2)
	my_copy_to_byte((BYTE*)(uint32_t *)sign_params->dfkc, json_sign_params["dfkc"].asCString(),
	    strlen(json_sign_params["dfkc"].asCString()));
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_sign_params.isMember("Qfkc"))
	return loadEllipticPoint(pCallCtx, &sign_params->Qfkc, sign_params->secret_key_length,
	    json_sign_params["Qfkc"]);
    else return (DWORD)ERROR_INVALID_PARAMETER;
}

static DWORD loadSignParamsRSA(TSignParamsRSA *sign_params, const Json::Value & json_sign_params)
{
    if (json_sign_params.isMember("KeyLength") && json_sign_params["KeyLength"].isIntegral()) {
	sign_params->KeyLength = (BYTE)json_sign_params["KeyLength"].asUInt();
    }
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_sign_params.isMember("BlobLength") && json_sign_params["BlobLength"].isIntegral()) {
	sign_params->RsaKeyBlob.length = (unsigned long)json_sign_params["BlobLength"].asUInt();
    }
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_sign_params.isMember("RsaKeyBlob") && json_sign_params["RsaKeyBlob"].isString() &&
	strlen(json_sign_params["RsaKeyBlob"].asCString()) <= (size_t)sign_params->RsaKeyBlob.length * 2)
	my_copy_to_byte((BYTE*)sign_params->RsaKeyBlob.data, json_sign_params["RsaKeyBlob"].asCString(),
	    strlen(json_sign_params["RsaKeyBlob"].asCString()));
    else return (DWORD)ERROR_INVALID_PARAMETER;
    return 0;
}

static DWORD loadSignParamsCommon(pCP_CALL_CTX pCallCtx, TSignParamsCommon *sign_params,
    const Json::Value &json_sign_params)
{
    if (json_sign_params.isMember("isRSAProvider") && json_sign_params["isRSAProvider"].isIntegral())
	sign_params->isRsaProvider = (BYTE)json_sign_params["isRSAProvider"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_sign_params.isMember("KeyType") && json_sign_params["KeyType"].isIntegral())
	sign_params->KeyType = (BYTE)json_sign_params["KeyType"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_sign_params.isMember("AlgId") && json_sign_params["AlgId"].isIntegral())
	sign_params->AlgId = (DWORD)json_sign_params["AlgId"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_sign_params.isMember("isForceProtection") && json_sign_params["isForceProtection"].isIntegral())
	sign_params->isForceProtection = json_sign_params["isForceProtection"].asInt();
    else sign_params->isForceProtection = FALSE;
    if (sign_params->isRsaProvider == IS_RSA_TRUE)
	return loadSignParamsRSA(&(sign_params->sparamsRSA), json_sign_params["RsaKey"]);
    else if (sign_params->isRsaProvider == IS_RSA_FALSE)
	return loadSignParams(pCallCtx, &(sign_params->sparams), json_sign_params);
    return (DWORD)ERROR_SUCCESS;
}

/*чтение файла конфигурации*/
DWORD fkchdimg_infofile_read(pCP_CALL_CTX pCallCtx, const TCommonConstContext * common_context, const TCHAR * folder, TContainerConstContext * const_ctx)
{
    DWORD code;
    size_t length = 0;
    TReaderInfoRead readinfo;
    BYTE * filearr = NULL;
    size_t fposit;
    InfoFile handle;
    size_t i = 0;
    Json::Reader reader;
    Json::Value infofile, json_const_ctx;

    code = infofile_open(common_context, &handle, TRUE, folder, FKC_INFO_FILE_NAME);
    if (code != ERROR_SUCCESS) goto done;
    code = infofile_length(&handle, &length);
    if (code != ERROR_SUCCESS) {
	infofile_close(&handle);
	goto done;
    }
    filearr = (BYTE*)malloc(length + 1);
    if (filearr == NULL) {
	code = (DWORD)NTE_NO_MEMORY;
	infofile_close(&handle);
	goto done;
    }
    readinfo.from = 0;
    readinfo.info.info = filearr;
    readinfo.info.length = length;
    code = infofile_read(&handle, (TSupSysInfo*)&readinfo);
    if (code != ERROR_SUCCESS) {
	infofile_close(&handle);
	goto done;
    }
    fposit = length - readinfo.info.length;

    while (readinfo.info.length > 0) {
	readinfo.info.info = filearr + fposit;
	readinfo.from = fposit;
	code = infofile_read(&handle, (TSupSysInfo*)&readinfo);
	if (code != ERROR_SUCCESS) {
	    infofile_close(&handle);
	    goto done;
	}
	fposit = length - readinfo.info.length;
    }
    infofile_close(&handle);
    filearr[length] = '\0';

    if (!reader.parse((const char*)filearr, infofile, false))
	return (DWORD)NTE_FAIL;
    if (infofile.isMember("auth_ctx"))
	code = loadAuthCtx(pCallCtx, &const_ctx->auth_params, infofile["auth_ctx"]);
    else code = (DWORD)ERROR_INVALID_PARAMETER;
    if (code != ERROR_SUCCESS) goto done;

    if (infofile.isMember("const_ctx"))
	json_const_ctx = infofile["const_ctx"];
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_const_ctx.isMember("sign_params") && json_const_ctx["sign_params"].isArray()) {
	for (Json::Value::iterator it = json_const_ctx["sign_params"].begin(); it != json_const_ctx["sign_params"].end(); ++it) {
	    Json::Value &sparams = *it;
	    code = loadSignParamsCommon(pCallCtx, &(const_ctx->sign_params[i]), sparams);
	    if (code != ERROR_SUCCESS) goto done;
	    ++i;
	}
    }
    else {
	code = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }

    if (json_const_ctx.isMember("container_name") && json_const_ctx["container_name"].isString() && strlen(json_const_ctx["container_name"].asCString()) <= NAME_LENGTH * 2)
	_ascii2cpy(const_ctx->container_name, json_const_ctx["container_name"].asCString());
    else {
	code = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
done:
    free(filearr);
    return code;
}
static DWORD loadFkcFlags(TFkcFlags *fkc_flags, const Json::Value & json_fkc_flags)
{
    if (json_fkc_flags.isMember("genKey") && json_fkc_flags["genKey"].isIntegral())
	fkc_flags->genKey = (BYTE)json_fkc_flags["genKey"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_fkc_flags.isMember("presentHash") && json_fkc_flags["presentHash"].isIntegral())
	fkc_flags->presentHash = (BYTE)json_fkc_flags["presentHash"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_fkc_flags.isMember("SM") && json_fkc_flags["SM"].isIntegral())
	fkc_flags->SM = (BYTE)json_fkc_flags["SM"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_fkc_flags.isMember("SM_type") && json_fkc_flags["SM_type"].isIntegral())
	fkc_flags->SM_type = (BYTE)json_fkc_flags["SM_type"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_fkc_flags.isMember("setKey") && json_fkc_flags["setKey"].isIntegral())
	fkc_flags->setKey = (BYTE)json_fkc_flags["setKey"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_fkc_flags.isMember("ableDH") && json_fkc_flags["ableDH"].isIntegral())
	fkc_flags->ableDH = (BYTE)json_fkc_flags["ableDH"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_fkc_flags.isMember("cspInterface") && json_fkc_flags["cspInterface"].isIntegral())
	fkc_flags->cspInterface = (BYTE)json_fkc_flags["cspInterface"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_fkc_flags.isMember("dhSupportedAlgid") && json_fkc_flags["dhSupportedAlgid"].isIntegral())
	fkc_flags->dhSupportedAlgid = (BYTE)json_fkc_flags["dhSupportedAlgid"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_fkc_flags.isMember("weakArithmetic") && json_fkc_flags["weakArithmetic"].isIntegral())
	fkc_flags->weakArithmetic = (BYTE)json_fkc_flags["weakArithmetic"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_fkc_flags.isMember("supportECDH") && json_fkc_flags["supportECDH"].isIntegral())
	fkc_flags->supportECDH = (BYTE)json_fkc_flags["supportECDH"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    return 0;
}
static DWORD loadUniFlags(TUniFlags *uni_flags, const Json::Value & json_uni_flags)
{
    if (json_uni_flags.isMember("can_create_folder") && json_uni_flags["can_create_folder"].isIntegral())
	uni_flags->can_create_folder = (BYTE)json_uni_flags["can_create_folder"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_uni_flags.isMember("folders") && json_uni_flags["folders"].isIntegral())
	uni_flags->folders = (BYTE)json_uni_flags["folders"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_uni_flags.isMember("long_names") && json_uni_flags["long_names"].isIntegral())
	uni_flags->long_names = (BYTE)json_uni_flags["long_names"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_uni_flags.isMember("functional_container") && json_uni_flags["functional_container"].isIntegral())
	uni_flags->functional_container = (BYTE)json_uni_flags["functional_container"].asUInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    return 0;
}
static DWORD loadFkcCryptFlags(TFkcCryptFlags * fkc_crypt_flags, const Json::Value & json_fkc_crypt_flags) {
    if (json_fkc_crypt_flags.isMember("need_padding") && json_fkc_crypt_flags["need_padding"].isIntegral())
	fkc_crypt_flags->need_padding = (BYTE)json_fkc_crypt_flags["need_padding"].asUInt();
    else
	return (DWORD)ERROR_INVALID_PARAMETER;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD loadAuthTypeFlags(TAuthTypeFlags *auth_type_flags, const Json::Value & json_auth_type_flags)
{
    if (json_auth_type_flags.isMember("puk") && json_auth_type_flags["puk"].isIntegral())
	auth_type_flags->puk = (BOOL)json_auth_type_flags["puk"].asInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_auth_type_flags.isMember("cont") && json_auth_type_flags["cont"].isIntegral())
	auth_type_flags->cont = (BOOL)json_auth_type_flags["cont"].asInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_auth_type_flags.isMember("root") && json_auth_type_flags["root"].isIntegral())
	auth_type_flags->root = (BOOL)json_auth_type_flags["root"].asInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_auth_type_flags.isMember("rootCont") && json_auth_type_flags["rootCont"].isIntegral())
	auth_type_flags->rootCont = (BOOL)json_auth_type_flags["rootCont"].asInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_auth_type_flags.isMember("pukRoot") && json_auth_type_flags["pukRoot"].isIntegral())
	auth_type_flags->pukRoot = (BOOL)json_auth_type_flags["pukRoot"].asInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_auth_type_flags.isMember("canChangeAuth") && json_auth_type_flags["canChangeAuth"].isIntegral())
	auth_type_flags->canChangeAuth = (BOOL)json_auth_type_flags["canChangeAuth"].asInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_auth_type_flags.isMember("canResetCounters") && json_auth_type_flags["canResetCounters"].isIntegral())
	auth_type_flags->canResetCounters = (BOOL)json_auth_type_flags["canResetCounters"].asInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_auth_type_flags.isMember("canResetRootDef") && json_auth_type_flags["canResetRootDef"].isIntegral())
	auth_type_flags->canResetRootDef = (BOOL)json_auth_type_flags["canResetRootDef"].asInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_auth_type_flags.isMember("isDefRoot") && json_auth_type_flags["isDefRoot"].isIntegral())
	auth_type_flags->isDefRoot = (BOOL)json_auth_type_flags["isDefRoot"].asInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    if (json_auth_type_flags.isMember("resetsCounters") && json_auth_type_flags["resetsCounters"].isIntegral())
	auth_type_flags->resetsCounters = (BOOL)json_auth_type_flags["resetsCounters"].asInt();
    else return (DWORD)ERROR_INVALID_PARAMETER;
    return 0;
}
DWORD fkchdimg_common_infofile_read(pCP_CALL_CTX pCallCtx, TCommonConstContext * common_context, TCommonChangeableContext *changectx)
{
    DWORD code;
    size_t length = 0;
    TReaderInfoRead readinfo;
    BYTE * filearr = NULL;
    size_t fposit;
    InfoFile handle;
    TCommonConstContext tmpctx;
    Json::Reader reader;
    Json::Value infofile, json_changectx, json_constctx, fkc_flags, uni_flags;

    if (common_context == NULL)
	common_context = &tmpctx;

    code = infofile_open(common_context, &handle, TRUE, NULL, FKC_COMMON_INFO_FILE_NAME);
    if (code != ERROR_SUCCESS) goto done;
    code = infofile_length(&handle, &length);
    if (code != ERROR_SUCCESS) {
	infofile_close(&handle);
	goto done;
    }
    filearr = (BYTE*)malloc(length + 1);
    if (filearr == NULL) {
	code = (DWORD)NTE_NO_MEMORY;
	infofile_close(&handle);
	goto done;
    }
    readinfo.from = 0;
    readinfo.info.info = filearr;
    readinfo.info.length = length;
    code = infofile_read(&handle, (TSupSysInfo*)&readinfo);
    if (code != ERROR_SUCCESS) {
	infofile_close(&handle);
	goto done;
    }
    filearr[length] = '\0';
    fposit = length - readinfo.info.length;

    while (readinfo.info.length > 0) {
	readinfo.info.info = filearr + fposit;
	readinfo.from = fposit;
	code = infofile_read(&handle, (TSupSysInfo*)&readinfo);
	if (code != ERROR_SUCCESS) {
	    infofile_close(&handle);
	    goto done;
	}
	fposit = length - readinfo.info.length;
    }
    infofile_close(&handle);

    if (!reader.parse((const char*)filearr, infofile, false))
	return (DWORD)NTE_FAIL;
    if (infofile.isMember("constctx")) {
	json_constctx = infofile["constctx"];
	if (json_constctx.isMember("uni_flags"))
	    code = loadUniFlags(&common_context->uni_flags, json_constctx["uni_flags"]);
	else 
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	if (json_constctx.isMember("fkc_crypt_flags"))
	    code = loadFkcCryptFlags(&common_context->fkc_crypt_flags, json_constctx["fkc_crypt_flags"]);
	else
	    code = (DWORD)ERROR_INVALID_PARAMETER;

	if (code != ERROR_SUCCESS) goto done;
	if (json_constctx.isMember("abilityInitKeys") && json_constctx["abilityInitKeys"].isIntegral())
	    common_context->abilityInitKeys = (BOOL)json_constctx["abilityInitKeys"].asInt();
	else {
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	if (json_constctx.isMember("abilityWriteKeys") && json_constctx["abilityWriteKeys"].isIntegral())
	    common_context->abilityWriteKeys = (BOOL)json_constctx["abilityWriteKeys"].asInt();
	else {
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	if (json_constctx.isMember("fkc_flags"))
	    code = loadFkcFlags(&common_context->fkc_flags, json_constctx["fkc_flags"]);
	else code = (DWORD)ERROR_INVALID_PARAMETER;
	if (code != ERROR_SUCCESS) goto done;
	if (json_constctx.isMember("auth_type") && json_constctx["auth_type"].isIntegral())
	    common_context->auth_type = (BYTE)json_constctx["auth_type"].asInt();
	else {
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	if (json_constctx.isMember("algid_info") && json_constctx["algid_info"].isString()
	    && strlen(json_constctx["algid_info"].asCString()) <= sizeof(common_context->algid_info.data) * 2) {
	    common_context->algid_info.size = (BYTE)strlen(json_constctx["algid_info"].asCString()) / 2;
	    my_copy_to_byte(common_context->algid_info.data, json_constctx["algid_info"].asCString(),
		strlen(json_constctx["algid_info"].asCString()));
	}
	else {
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	if (json_constctx.isMember("available_length") && json_constctx["available_length"].isString()
	    && strlen(json_constctx["available_length"].asCString()) <= sizeof(common_context->available_length.data) * 2) {
	    common_context->available_length.size = (BYTE)strlen(json_constctx["available_length"].asCString()) / 2;
	    my_copy_to_byte((BYTE *)common_context->available_length.data, json_constctx["available_length"].asCString(),
		strlen(json_constctx["available_length"].asCString()));
	}
	else {
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	if (json_constctx.isMember("unique") && json_constctx["unique"].isString()) {
	    const char * unique = json_constctx["unique"].asCString();
	    size_t unique_len = strlen(unique);
	    free(common_context->unique);
	    common_context->unique = (TCHAR*)malloc((unique_len + 1) * sizeof(TCHAR));
	    if (!common_context->unique) {
		code = (DWORD)NTE_NO_MEMORY;
		goto done;
	    }
	    _ascii2ncpy(common_context->unique, unique, unique_len + 1);
	}
	else {
	    free(common_context->unique);
	    common_context->unique = support_tcsdup(common_context->card_folder_name);
	    if (!common_context->unique) {
		code = (DWORD)NTE_NO_MEMORY;
		goto done;
	    }
	}
    }
    else {
	code = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    if (infofile.isMember("changectx") && changectx) {
	json_changectx = infofile["changectx"];
	if (json_changectx.isMember("auth_type_flags"))
	    code = loadAuthTypeFlags(&changectx->auth_type_flags, json_changectx["auth_type_flags"]);
	else code = (DWORD)ERROR_INVALID_PARAMETER;
	if (code != ERROR_SUCCESS) goto done;
	if (json_constctx.isMember("auth_type") && json_constctx["auth_type"].isIntegral())
	    changectx->auth_type = (BYTE)json_constctx["auth_type"].asInt();
	else code = (DWORD)ERROR_INVALID_PARAMETER;
	if (code != ERROR_SUCCESS) goto done;
	if (json_changectx.isMember("root_ctx"))
	    code = loadAuthCtx(pCallCtx, &changectx->root_params, json_changectx["root_ctx"]);
	else code = (DWORD)ERROR_INVALID_PARAMETER;
	if (code != ERROR_SUCCESS) goto done;
	if (json_changectx.isMember("puk_ctx"))
	    code = loadAuthCtx(pCallCtx, &changectx->puk_params, json_changectx["puk_ctx"]);
	else code = (DWORD)ERROR_INVALID_PARAMETER;
	if (code != ERROR_SUCCESS) goto done;
	if (json_changectx.isMember("default_cont") && json_changectx["default_cont"].isString() && strlen(json_changectx["default_cont"].asCString()) * 2 <= sizeof(changectx->default_cont))
	    _ascii2cpy(changectx->default_cont, json_changectx["default_cont"].asCString());
	else {
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	if (json_changectx["default_cont"].asCString()[0] == '\0')
	    changectx->default_cont[0] = 0;
    }
done:
    free(filearr);
    return code;
}

static void SaveAuthCtx(const TAuthParams & auth_ctx, Json::Value & json_auth_ctx)
{
    char tmp[256];
    Json::Value counters, Qpw, sespake_params, simple_params;
    sespake_params["auth_order_length"] = (unsigned int)auth_ctx.sespake_params.auth_order_length;
    sespake_params["AuthAlgNum"] = (unsigned int)auth_ctx.sespake_params.AuthAlgNum;
    my_copy_to_string(&sespake_params["salt"], auth_ctx.sespake_params.salt, sizeof(auth_ctx.sespake_params.salt));
    sespake_params["ind"] = (BYTE)auth_ctx.sespake_params.ind;
    saveEllipticPoint(auth_ctx.sespake_params.Qpw, auth_ctx.sespake_params.auth_order_length, Qpw);
    sespake_params["Qpw"] = Qpw;
    counters["c_sespake"] = (unsigned int)auth_ctx.sespake_params.counters.c_sespake;
    counters["c_fls"] = (unsigned int)auth_ctx.sespake_params.counters.c_fls;
    counters["c_seqfls"] = (unsigned int)auth_ctx.sespake_params.counters.c_seqfls;
    _2asciicpy(tmp, auth_ctx.sespake_params.initial_password); //-V810
    sespake_params["initial_password"] = (const std::string &)tmp;
    sespake_params["counters"] = counters;
    json_auth_ctx["sespake_params"] = sespake_params;
    simple_params["max_pass_len"] = auth_ctx.simple_params.max_pass_len;
    simple_params["min_pass_len"] = auth_ctx.simple_params.min_pass_len;
    simple_params["retries"] = auth_ctx.simple_params.retries;
    _2asciicpy(tmp, auth_ctx.simple_params.password); //-V810
    simple_params["password"] = (const std::string &)tmp;
    json_auth_ctx["simple_params"] = simple_params;
}

static void SaveSignParams(const TSignParams &sign_params, Json::Value & json_sign_params)
{
    Json::Value Qfkc;
    json_sign_params["AlgNum"] = (unsigned int)sign_params.AlgNum;
    json_sign_params["isOldGost"] = (int)sign_params.isOldGost;
    json_sign_params["isOidDH"] = (int)sign_params.isOidDH;
    my_copy_to_string(&(json_sign_params["dfkc"]), (BYTE*)sign_params.dfkc,
	(size_t)sign_params.secret_key_length);
    json_sign_params["secret_key_length"] = (unsigned int)sign_params.secret_key_length;
    saveEllipticPoint(sign_params.Qfkc, sign_params.secret_key_length, Qfkc);
    json_sign_params["Qfkc"] = Qfkc;
}

static void SaveSignParamsRSA(const TSignParamsRSA &sign_params, Json::Value & json_sign_params)
{
    Json::Value RsaKey;
    RsaKey["KeyLength"] = (unsigned int)sign_params.KeyLength;
    RsaKey["BlobLength"] = (unsigned int)sign_params.RsaKeyBlob.length;
    my_copy_to_string(&(RsaKey["RsaKeyBlob"]), sign_params.RsaKeyBlob.data,
	(size_t)sign_params.RsaKeyBlob.length);
    json_sign_params["RsaKey"] = RsaKey;
}

static void SaveSignParamsCommon(const TSignParamsCommon &sign_params, Json::Value & json_sign_params)
{
    json_sign_params["isRSAProvider"] = (int)sign_params.isRsaProvider;
    json_sign_params["KeyType"] = (unsigned int)sign_params.KeyType;
    json_sign_params["isAbleDH"] = (int)sign_params.isAbleDH;
    json_sign_params["AlgId"] = (unsigned int)sign_params.AlgId;
    json_sign_params["isForceProtection"] = (int)sign_params.isForceProtection;

    if (sign_params.isRsaProvider == IS_RSA_TRUE)
	SaveSignParamsRSA(sign_params.sparamsRSA, json_sign_params);
    else if (sign_params.isRsaProvider == IS_RSA_FALSE)
	SaveSignParams(sign_params.sparams, json_sign_params);
}

/*запись файла конфигурации*/
DWORD fkchdimg_infofile_write(const TCommonConstContext * common_context, const TCHAR * folder, const TContainerConstContext * const_ctx)
{
    DWORD code;
    InfoFile handle;
    size_t i = 0;
    Json::Value::ArrayIndex ai = 0;
    Json::StyledWriter writer;
    char tmp[256];
    std::string write_res;
    Json::Value infofile, json_const_ctx, sparams, Qfkc;
    code = infofile_open(common_context, &handle, FALSE, folder, FKC_INFO_FILE_NAME);
    if (code == (DWORD)ERROR_FILE_NOT_FOUND) {
	code = open_folder(common_context, folder, TRUE);
	if (code)
	    goto done;
	code = infofile_open(common_context, &handle, FALSE, folder, FKC_INFO_FILE_NAME);
	if (code)
	    goto done;
    }
    if (code) goto done;
    SaveAuthCtx(const_ctx->auth_params, infofile["auth_ctx"]);
    for (i = 0; i < 2; i++)
	SaveSignParamsCommon(const_ctx->sign_params[i], sparams[ai++]);

    json_const_ctx["sign_params"] = sparams;
    _2asciicpy(tmp, const_ctx->container_name); //-V810
    json_const_ctx["container_name"] = (const std::string &)tmp;
    infofile["const_ctx"] = json_const_ctx;
    write_res = writer.write(infofile);
    save_data_to_file(&handle, write_res, write_res.length());
done:
    infofile_close(&handle);
    return code;
}

static void SaveFkcFlags(const TCommonConstContext &constctx, Json::Value & json_constctx)
{
    Json::Value fkc_flags;
    fkc_flags["genKey"] = constctx.fkc_flags.genKey;
    fkc_flags["presentHash"] = constctx.fkc_flags.presentHash;
    fkc_flags["SM"] = constctx.fkc_flags.SM;
    fkc_flags["SM_type"] = constctx.fkc_flags.SM_type;
    fkc_flags["setKey"] = constctx.fkc_flags.setKey;
    fkc_flags["ableDH"] = constctx.fkc_flags.ableDH;
    fkc_flags["cspInterface"] = constctx.fkc_flags.cspInterface;
    fkc_flags["dhSupportedAlgid"] = constctx.fkc_flags.dhSupportedAlgid;
    fkc_flags["weakArithmetic"] = constctx.fkc_flags.weakArithmetic;
    fkc_flags["supportECDH"] = constctx.fkc_flags.supportECDH;
    json_constctx["fkc_flags"] = fkc_flags;
}
static void SaveFkcCryptFlags(const TCommonConstContext & constctx, Json::Value & json_constctx) {
    Json::Value fkc_crypt_flags;
    fkc_crypt_flags["need_padding"] = constctx.fkc_crypt_flags.need_padding;
    json_constctx["fkc_crypt_flags"] = fkc_crypt_flags;
}
static void SaveUniFlags(const TCommonConstContext &constctx, Json::Value & json_constctx)
{
    Json::Value uni_flags;
    uni_flags["can_create_folder"] = constctx.uni_flags.can_create_folder;
    uni_flags["folders"] = constctx.uni_flags.folders;
    uni_flags["long_names"] = constctx.uni_flags.long_names;
    uni_flags["functional_container"] = constctx.uni_flags.functional_container;
    json_constctx["uni_flags"] = uni_flags;
}
static void SaveAuthTypeFlags(const TCommonChangeableContext &changectx, Json::Value & json_changectx)
{
    Json::Value auth_type_flags;
    auth_type_flags["puk"] = changectx.auth_type_flags.puk;
    auth_type_flags["cont"] = changectx.auth_type_flags.cont;
    auth_type_flags["root"] = changectx.auth_type_flags.root;
    auth_type_flags["rootCont"] = changectx.auth_type_flags.rootCont;
    auth_type_flags["pukRoot"] = changectx.auth_type_flags.pukRoot;
    auth_type_flags["canChangeAuth"] = changectx.auth_type_flags.canChangeAuth;
    auth_type_flags["canResetCounters"] = changectx.auth_type_flags.canResetCounters;
    auth_type_flags["canResetRootDef"] = changectx.auth_type_flags.canResetRootDef;
    auth_type_flags["isDefRoot"] = changectx.auth_type_flags.isDefRoot;
    auth_type_flags["resetsCounters"] = changectx.auth_type_flags.resetsCounters;
    json_changectx["auth_type_flags"] = auth_type_flags;
}
/*запись файла конфигурации*/
DWORD fkchdimg_common_infofile_write(TCommonConstContext *constctx, TCommonChangeableContext *changectx)
{
    DWORD code;
    InfoFile handle;
    Json::StyledWriter writer;
    Json::Value infofile, json_constctx, json_changectx;
    char tmp[256];
    std::string write_res;
    code = infofile_open(constctx, &handle, FALSE, NULL, FKC_COMMON_INFO_FILE_NAME);
    if (code == (DWORD)ERROR_FILE_NOT_FOUND) {
	code = open_folder(constctx, NULL, TRUE);
	if (code)
	    return code;
	code = infofile_open(constctx, &handle, FALSE, NULL, FKC_COMMON_INFO_FILE_NAME);
	if (code)
	    return code;
    }
    SaveUniFlags(*constctx, json_constctx);
    json_constctx["abilityInitKeys"] = (BOOL)constctx->abilityInitKeys;
    json_constctx["abilityWriteKeys"] = (BOOL)constctx->abilityWriteKeys;
    
    _2asciicpy(tmp, constctx->unique); //-V810
    json_constctx["unique"] = std::string(tmp);

    SaveFkcFlags(*constctx, json_constctx);
    SaveFkcCryptFlags(*constctx, json_constctx);
    json_constctx["auth_type"] = constctx->auth_type;
    my_copy_to_string(&(json_constctx["algid_info"]), constctx->algid_info.data, constctx->algid_info.size);
    my_copy_to_string(&(json_constctx["available_length"]), constctx->available_length.data,
	constctx->available_length.size);
    infofile["constctx"] = json_constctx;

    SaveAuthTypeFlags(*changectx, json_changectx);
    json_changectx["auth_type"] = changectx->auth_type;
    SaveAuthCtx(changectx->root_params, json_changectx["root_ctx"]);
    SaveAuthCtx(changectx->puk_params, json_changectx["puk_ctx"]);
    _2asciicpy(tmp, changectx->default_cont); //-V810
    json_changectx["default_cont"] = std::string(tmp);
    infofile["changectx"] = json_changectx;
    write_res = writer.write(infofile);
    save_data_to_file(&handle, write_res, write_res.length());

    infofile_close(&handle);
    return code;
}

