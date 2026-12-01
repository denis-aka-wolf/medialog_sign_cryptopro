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
  * \version $Revision: 169392 $
  * \date $Date:: 2018-01-24 09:57:28 +0300#$
  * \author $Author: markova $
  * \brief Функция получения параметров ФКН
  */

#include "fkchdimgprj.h"

DWORD fkchdimg_get_param(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    TReaderInfoGetParam * inf = (TReaderInfoGetParam*)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return get_param_rutoken(ctx, inf);
	case TCardType_SP:
	    return get_param_sp(ctx, inf);
	case TCardType_gemalto:
	    return get_param_gemalto(ctx, inf);
	case TCardType_fkchdimg:
	    return get_param_fkchdimg(ctx, inf);
    }
    return (DWORD)NTE_FAIL;
}

DWORD fkchdimg_get_pubkey_params(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    TReaderFkcPublicKeyGet * inf = (TReaderFkcPublicKeyGet*)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    switch (ctx->card_type) {
	case TCardType_fkchdimg:
	    return get_pubkey_params_fkchdimg(ctx, inf);
	default:
	    return (DWORD)NTE_NOT_SUPPORTED;
    }
}
