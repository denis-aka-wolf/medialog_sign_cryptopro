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
  * \version $Revision: 173846 $
  * \date $Date:: 2018-04-23 17:02:47 +0300#$
  * \author $Author: sagafyin $
  * \brief Функция проведения аутентификации
  */

#include "fkchdimgprj.h"

void memcpy_rev(BYTE* dst, const BYTE * src, size_t size)
{
    size_t i;
    for (i = 0; i < size; ++i)
	dst[i] = src[size - i - 1];
}

DWORD fkchdimg_sespake_auth_challenge(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderInfoAuthChallenge * chal = (TReaderInfoAuthChallenge *)info;
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    DWORD code = (DWORD)ERROR_BAD_ARGUMENTS;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    switch (chal->challenge_class) {
	case TRECc_first:
	    switch (ctx->card_type) {
		case TCardType_rutoken:
		    code = first_step_2012_rutoken(ctx, chal);
		    break;
		case TCardType_SP:
		    code = first_step_2012_sp(ctx, chal);
		    break;
		case TCardType_gemalto:
		    code = first_step_2012_gemalto(ctx, chal);
		    break;
		case TCardType_fkchdimg:
		    code = first_step_2012_fkchdimg(ctx, chal);
		    break;
	    }
	    break;
	case TRECc_second:
	    switch (ctx->card_type) {
		case TCardType_rutoken:
		    code = second_step_2012_rutoken(ctx, chal);
		    break;
		case TCardType_SP:
		    code = second_step_2012_sp(ctx, chal);
		    break;
		case TCardType_gemalto:
		    code = second_step_2012_gemalto(ctx, chal);
		    break;
		case TCardType_fkchdimg:
		    code = second_step_2012_fkchdimg(ctx, chal);
		    break;
	    }
	    ctx->secure_auth_type = (chal->auth_type & AUTH_TYPE_TYPE_MASK);
	    break;
	default:
	    code = (DWORD)ERROR_BAD_ARGUMENTS;
	    break;
    }
    return code;
}
