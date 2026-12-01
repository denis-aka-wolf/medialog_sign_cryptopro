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
  * \brief Функция проведения операции Диффи-Хеллмана
  */

#include "fkchdimgprj.h"

DWORD fkchdimg_dh_2012(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderAgreeInfo * inf = (TReaderAgreeInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return dh_2012_rutoken(ctx, inf);
	case TCardType_SP:
	    return dh_2012_sp(ctx, inf);
	case TCardType_gemalto:
	    return dh_2012_gemalto(ctx, inf);
	case TCardType_fkchdimg:
	    return dh_2012_fkchdimg(ctx, inf);
    }
    return (DWORD)NTE_FAIL;
}

