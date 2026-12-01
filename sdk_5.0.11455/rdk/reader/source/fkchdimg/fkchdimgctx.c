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
* \version $Revision: 171013 $
* \date $Date:: 2018-02-27 15:27:36 +0300#$
* \author $Author: sagafyin $
* \brief Функция регистрации считывателя.
*/

#include "fkchdimgprj.h"
#define RT_FULL_UNIQUE_LENGTH 20

DWORD get_fkc_error(unsigned short error, DWORD * retries_out)
{
    if ((error & 0x63C0) == 0x63C0) {
	if ((error & 0x0F) == 0x00)
	    return (DWORD)SCARD_W_CHV_BLOCKED;
	if (retries_out)
	    *retries_out = (error & 0x0F);
	return (DWORD)SCARD_W_WRONG_CHV;
    }
    switch (error) {
	case 0x9000:
	    return (DWORD)ERROR_SUCCESS;
	case 0x6a81:
	case 0x6a82:
	    return (DWORD)ERROR_FILE_NOT_FOUND;
	case 0x6CFF:
	    return (DWORD)ERROR_MORE_DATA;
	case 0x6A89:
	    return (DWORD)NTE_EXISTS;
	case 0x6A70:
	    return (DWORD)ERROR_NOT_SUPPORTED;
	case 0x6A83:
	    return (DWORD)NTE_NO_KEY;
	case 0x6700:
	    return (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
	case 0x6702:
	    return (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	case 0x6703:
	    return (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
	case 0x6708:
	    return (DWORD)CPR_ERR_RDR_NEED_OPEN_FOLDER;
	case 0x6701:
	    return (DWORD)CPR_ERR_UNCERTAINTY;
	case 0x6704:
	case 0x6D00:
	case 0x6a86:
	case 0x6a88:
	    return (DWORD)CPR_ERR_RDR_NEED_APPLET;
	case 0x6981:
	    return (DWORD)SCARD_W_CANCELLED_BY_USER;
	case 0x6982:
	    return (DWORD)SCARD_W_SECURITY_VIOLATION;
	case 0x6705:
	    return (DWORD)CPR_ERR_RDR_SM;
	case 0x63C0:
	    return (DWORD)SCARD_W_CHV_BLOCKED;
	case 0x6706:
	    return (DWORD)CPR_ERR_TRANSACTION;
	case 0x6707:
	case 0x6a84:
	    return (DWORD)NTE_TOKEN_KEYSET_STORAGE_FULL;
	case 0x6f8B:
	    return (DWORD)CPR_ERR_RDR_CHANGE_PASSWORD;
	default:
	    return (DWORD)NTE_FAIL;
    }
}

static TCardType get_card_type_by_atr(BYTE * atr, size_t length)
{
    const char * rutoken_template = "Rutoken";
    const char * sp_template = "SMARTPARK";
    const char * gem_template = "warm_reset";
    size_t rt_template_len = strlen(rutoken_template);
    size_t sp_template_len = strlen(sp_template);
    size_t gem_template_len = strlen(gem_template);
    size_t i;
    size_t k = 0, a = 0, g = 0;
    BOOL found_rt = FALSE;
    BOOL found_sp = FALSE;
    BOOL found_gem = FALSE;
    for (i = 0; i < length; i++) {
	if (atr[i] == rutoken_template[k])
	    k++;
	else
	    k = 0;

	if (atr[i] == sp_template[a])
	    a++;
	else
	    a = 0;

	if (atr[i] == gem_template[g])
	    g++;
	else
	    g = 0;

	if (a == sp_template_len) {
	    found_sp = TRUE;
	    break;
	}

	if (k == rt_template_len) {
	    found_rt = TRUE;
	    break;
	}

	if (g == gem_template_len) {
	    found_gem = TRUE;
	    break;
	}
    }
    if (found_rt)
	return TCardType_rutoken;
    else if (found_sp)
	return TCardType_SP;
    else if (found_gem)
	return TCardType_gemalto;
    return TCardType_fkchdimg;
}

DWORD fkchdimg_connect_carrier(TSupSysContext *context, TSupSysInfo* info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    TSCardInfoConnectCarrier * inf = (TSCardInfoConnectCarrier*)info;
    ctx->apdu = inf->apdu_cmd;
    ctx->secure_apdu = inf->secure_apdu_cmd;
    ctx->simple_apdu = inf->simple_apdu_cmd;
    ctx->reader = inf->reader;
    ctx->card_type = get_card_type_by_atr(inf->atr.info, inf->atr.length);
    inf->app_count = (ctx->card_type == TCardType_fkchdimg) ? 2 : 1;
    return 0;
}

// Получение конкретной TLV-структуры из буфера
BYTE* getTLV(BYTE T, BYTE* buf, size_t size, size_t* pL)
{
    BYTE* tlv = buf;
    BYTE* tlvend = buf + size;
    size_t L = 0;
    for (; tlv < tlvend; tlv += L + 1 + 1) {
	L = *(tlv + 1);
	if (*tlv == T) {
	    if (pL)
		*pL = L;
	    return tlv + 2;
	}
    }
    return 0;
} // getTLV

// FIXME
// 1-я функция вызываемая для поиска считывателя
DWORD fkchdimg_select_applet(TSupSysContext *context, TSupSysInfo* info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    unsigned inf = *(unsigned*)info;
    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return select_applet_rutoken(ctx, inf);
	case TCardType_SP:
	    return select_applet_sp(ctx, inf);
	case TCardType_gemalto:
	    return select_applet_gemalto(ctx, inf);
	case TCardType_fkchdimg:
	    return select_applet_fkchdimg(ctx, inf);
    }
    return (DWORD)NTE_FAIL;
}

DWORD fkchdimg_get_unique(TSupSysContext *context, TSupSysInfo* info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    
    switch (ctx->card_type) {
	case TCardType_gemalto:
	    return get_unique_gemalto(context, info);
	case TCardType_rutoken:
	    return get_unique_rutoken(context, info);
	case TCardType_SP:
	    return get_unique_sp(context, info);
	case TCardType_fkchdimg:
	    return get_unique_fkchdimg(context, info);
    }
    return (DWORD)NTE_FAIL;    
}
/*!
* \ingroup hdimage_fun_reader
* \brief Функция регистрации считывателя.
* \param context [in] контекст считывателя.
* \param info [in/out] структура #TSupSysInfoRegister
* \sa #TSupSysInfoRegister, #SUPSYS_FUN_REGISTER,
*  #TSupSysFunction, #hdimage_info_unregister,
*  #rdr_unregister
* \return Код ошибки
* \retval #ERROR_SUCCESS считыватель зарегистрирован
* \retval #(DWORD)ERROR_INVALID_PARAMETER при неправильно переданных параметрах
* \retval #(DWORD)NTE_NO_MEMORY при нехватке оперативной памяти
* \retval #(DWORD)NTE_PROVIDER_DLL_FAIL при сбоях или неправильной установке
*/
DWORD fkchdimg_register(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TSupSysInfoRegister *inf = (TSupSysInfoRegister*)info;
    TFKCHDImgContext *ctx;

    SUPSYS_PRE(context == NULL);

    ctx = malloc(sizeof(TFKCHDImgContext));
    if (ctx == NULL) {
	return (DWORD)NTE_NO_MEMORY;
    }
    memset(ctx, 0, sizeof(TFKCHDImgContext));

    inf->context = ctx;
    return ERROR_SUCCESS;
}

DWORD fkchdimg_unregister(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    UNUSED(info);
    /* Провека входных параметров. */
    if (ctx == NULL)
	return ERROR_SUCCESS;

    free(ctx);
    return ERROR_SUCCESS;
}

DWORD fkchdimg_context_free(TSupSysContext *context, TSupSysInfo *info)
{
    UNUSED(info);
    free(context);
    return ERROR_SUCCESS;
}

/*!
* \ingroup fkchdimg_info_general
* \brief Функция дублирования контекста считывателя.
* \return Код ошибки
*/
DWORD fkchdimg_context_dup(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TSupSysInfoContextDup *inf = (TSupSysInfoContextDup*)info;
    TFKCHDImgContext *dest;
    //TFKCHDImgContext *src = (TFKCHDImgContext*)context;

    /* Провека входных параметров. */
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    dest = malloc(sizeof(*dest));
    if (dest == NULL)
	return (DWORD)NTE_NO_MEMORY;
    memset(dest, 0, sizeof(TFKCHDImgContext));

    inf->dest_context = dest;
    return ERROR_SUCCESS;
}

DWORD fkchdimg_set_sm_state(TSupSysContext *context,
    TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    DWORD code = (DWORD)NTE_FAIL;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    ctx->isSM = *(BOOL*)info;
    if (!ctx->isSM)
	ctx->secure_auth_type = 0;
    return code;
}
