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
  * \version $Revision: 155701 $
  * \date $Date:: 2017-04-19 12:54:19 +0300#$
  * \author $Author: markova $
  * \brief Функция установки ключа
  */

#include "fkchdimgprj.h"

DWORD fkchdimg_key_set(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TReaderFkcKeySet *inf = (TReaderFkcKeySet*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return (DWORD)NTE_NOT_SUPPORTED;
	case TCardType_SP:
	    return key_set_sp(ctx, inf);
	case TCardType_gemalto:
	    return key_set_gemalto(ctx, inf);
	case TCardType_fkchdimg:
	    return key_set_fkchdimg(ctx, inf);
    }
    return (DWORD)NTE_FAIL;
}
