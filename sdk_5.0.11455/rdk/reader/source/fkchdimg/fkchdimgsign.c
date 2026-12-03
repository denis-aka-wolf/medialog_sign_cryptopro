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
  * \version $Revision: 173399 $
  * \date $Date:: 2018-04-16 11:58:06 +0300#$
  * \author $Author: borodin $
  * \brief Функция установки ключа
  */

#include "fkchdimgprj.h"



DWORD fkchdimg_signature(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcSignInfo * inf = (TReaderFkcSignInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcSignInfo);
    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return signature_rutoken(ctx, inf);
	case TCardType_SP:
	    return signature_sp(ctx, inf);
	case TCardType_gemalto:
	    return signature_gemalto(ctx, inf);
	case TCardType_fkchdimg:
	    return signature_fkchdimg(ctx, inf);
    }
    return (DWORD)NTE_FAIL;    
}

DWORD fkchdimg_weak_signature_1(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcWeakSignFirstInfo * inf = (TReaderFkcWeakSignFirstInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcWeakSignFirstInfo);

    switch (ctx->card_type) {
 //   case TCardType_gemalto:
	//return weak_signature_first_gemalto(ctx, inf);
    case TCardType_fkchdimg:
	return weak_signature_first_fkchdimg(ctx, inf);
    default:
	return (DWORD)NTE_FAIL;
    }
}

DWORD fkchdimg_weak_signature_2(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcWeakSignSecondInfo * inf = (TReaderFkcWeakSignSecondInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcWeakSignSecondInfo);

    switch (ctx->card_type) {
 //   case TCardType_gemalto:
	//return weak_signature_second_gemalto(ctx, inf);
    case TCardType_fkchdimg:
	return weak_signature_second_fkchdimg(ctx, inf);
    default:
	return (DWORD)NTE_FAIL;
    }
}

