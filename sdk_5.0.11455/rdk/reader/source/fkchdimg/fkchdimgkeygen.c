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
  * \version $Revision: 171305 $
  * \date $Date:: 2018-03-05 16:15:51 +0300#$
  * \author $Author: markova $
  * \brief Функция проведения аутентификации
  */

#include "fkchdimgprj.h"

size_t get_coord_length_by_algid(DWORD AlgNum)
{
    switch (AlgNum) {
	case RDR_FKC_IDG_CP_OPTIONAL_512_PARAMSET:
	case RDR_FKC_IDG_CP_A_512_PARAMSET:
	case RDR_FKC_IDG_CP_B_512_PARAMSET:
	case RDR_FKC_IDG_CP_C_512_PARAMSET:
	case RDR_FKC_IDG_NIST_SECP_384_R1:
	    return RDR_FKC_COORD_SIZE_512;
	default:
	    return RDR_FKC_COORD_SIZE_256;
    }
}

DWORD fkchdimg_new_key(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderFkcKeyGen *inf = (TReaderFkcKeyGen*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return new_key_rutoken(ctx, inf);
	case TCardType_SP:
	    return new_key_sp(ctx, inf);
	case TCardType_gemalto:
	    return new_key_gemalto(ctx, inf);
	case TCardType_fkchdimg:
	    return new_key_fkchdimg(ctx, inf);
    }
    return (DWORD)NTE_FAIL;
}
