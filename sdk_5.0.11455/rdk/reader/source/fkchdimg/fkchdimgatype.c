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
  * \version $Revision: 173977 $
  * \date $Date:: 2018-04-25 15:43:04 +0300#$
  * \author $Author: sagafyin $
  * \brief Функция получения типа аутентификации
  */

#include "fkchdimgprj.h"

DWORD fkchdimg_get_password_type(TSupSysContext *context,TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TRdrLoginInfoType * type = (TRdrLoginInfoType*)info;
    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return get_password_type_rutoken(ctx, type);
	case TCardType_SP:
	    return get_password_type_sp(type);
	case TCardType_gemalto:
	    return get_password_type_gemalto(ctx, type);
	case TCardType_fkchdimg:
	    return get_password_type_fkchdimg(ctx, type);
    }
    return (DWORD)NTE_FAIL;
}

void GetLengthByAlgid(DWORD group_id, size_t * auth_order_length, size_t * auth_ukm_length)
{
    switch (group_id) {
	case RDR_FKC_IDG_CP_B_PARAMSET:
	case RDR_FKC_IDG_CP_C_PARAMSET:
	case RDR_FKC_IDG_CP_A_PARAMSET:
	case RDR_FKC_IDG_CP_A_256_PARAMSET:
	    if (auth_order_length)
		*auth_order_length = RDR_FKC_COORD_SIZE_256;
	    if (auth_ukm_length)
		*auth_ukm_length = RDR_FKC_UKM_SIZE_256;
	    break;
	case RDR_FKC_IDG_CP_OPTIONAL_512_PARAMSET:
	case RDR_FKC_IDG_CP_A_512_PARAMSET:
	case RDR_FKC_IDG_CP_B_512_PARAMSET:
	case RDR_FKC_IDG_CP_C_512_PARAMSET:
	    if (auth_order_length)
		*auth_order_length = RDR_FKC_COORD_SIZE_512;
	    if (auth_ukm_length)
		*auth_ukm_length = RDR_FKC_UKM_SIZE_512;
	    break;
	default:
	    break;
    }
}

DWORD fkchdimg_get_algid_info(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAlgIds * algids = (TReaderInfoAlgIds *)info;
    UNUSED(context);

    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return get_algid_info_rutoken(algids);
	case TCardType_SP:
	    return get_algid_info_sp(ctx, algids);
	case TCardType_gemalto:
	    return get_algid_info_gemalto(algids);
	case TCardType_fkchdimg:
	    return get_algid_info_fkchdimg(ctx, algids);
    }
    return (DWORD)NTE_FAIL;
}

DWORD fkchdimg_get_auth_info(TSupSysContext *context,TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAuthInfo * teke = (TReaderInfoAuthInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return get_auth_info_rutoken(ctx, teke);
	case TCardType_SP:
	    return get_auth_info_sp(ctx, teke);
	case TCardType_gemalto:
	    return get_auth_info_gemalto(ctx, teke);
	case TCardType_fkchdimg:
	    return get_auth_info_fkchdimg(ctx, teke);
    }
    return (DWORD)NTE_FAIL;
}
DWORD fkchdimg_set_auth_info(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAuthInfo * teke = (TReaderInfoAuthInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return set_auth_info_rutoken(ctx, teke);
	case TCardType_SP:
	    return set_auth_info_sp(ctx, teke);
	case TCardType_gemalto:
	    return set_auth_info_gemalto(ctx, teke);
	case TCardType_fkchdimg:
	    return set_auth_info_fkchdimg(ctx, teke);
    }
    return (DWORD)NTE_FAIL;
}
