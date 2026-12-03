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
  * \version $Revision: 165841 $
  * \date $Date:: 2017-11-09 11:16:51 +0300#$
  * \author $Author: sagafyin $
  * \brief Функции обработки файла-информации
  */

#include "fkchdimgprj.h"

DWORD fkchdimg_clear_tries(TSupSysContext *context, TSupSysInfo *info)
{
    TRdrLoginInfoType auth_type = *(TRdrLoginInfoType*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    switch (ctx->card_type) {
	case TCardType_SP:
	    return clear_tries_sp(ctx, auth_type);
	case TCardType_fkchdimg:
	    return clear_tries_fkchdimg(ctx, auth_type);
	default:
	    return (DWORD)NTE_NOT_SUPPORTED;
    }
}
DWORD fkchdimg_restore_default_root(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    switch (ctx->card_type) {
	case TCardType_gemalto:
	    return restore_default_root_gemalto(context, info);
	case TCardType_fkchdimg:
	    return restore_default_root_fkchdimg(context, info);
	default:
	    return (DWORD)NTE_NOT_SUPPORTED;
    }
}

DWORD fkchdimg_logout(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    UNUSED(info);
    switch (ctx->card_type) {
	case TCardType_fkchdimg:
	    return logout_fkchdimg(ctx);
	case TCardType_rutoken:
	    return rutoken_logout(ctx);
	case TCardType_SP:
	    return sp_logout(ctx);
	default:
	    return (DWORD)NTE_FAIL;
    }
}

