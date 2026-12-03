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
 * \version $Revision: 127051 $
 * \date $Date:: 2015-09-09 15:08:20 +0300#$
 * \author $Author: pav $
 * \brief Функция проверки pin-кода.
 */

#include "ric_prj.h"

/*!
 * \brief Функция проверки pin-кода.
 */
DWORD trust_verify_pin(
    const TRICContext *ctx, 
    unsigned char pin[8],
    int *retries )
{
    DWORD code;
    TSCardInfoAPDU apdu_verify = { 0, 0x20, 0x00, 0x00, {0,0}, {0,0}, 0, 0 };

    /* verify pin */
    apdu_verify.input.length = 8;
    apdu_verify.input.info = pin;
    apdu_verify.output.length = 0;
    apdu_verify.output.info = NULL;
    code = ctx->apdu( ctx->reader, &apdu_verify );
    if( code )
	return code;
    if( apdu_verify.sw1 == 0x63 && ( apdu_verify.sw2 & 0xf0 ) == 0xc0 )
    {
	if( apdu_verify.sw2 & 0xf )
	{
	    if( retries ) *retries = apdu_verify.sw2 & 0xf;
	    return (DWORD)SCARD_W_WRONG_CHV;
	}
	else
	{
	    if( retries ) *retries = 0;
	    return (DWORD)SCARD_W_CHV_BLOCKED;
	}
    }
    if( apdu_verify.sw1 == 0x69 && apdu_verify.sw2 == 0x83 )
	return (DWORD)SCARD_W_CHV_BLOCKED;
    if( apdu_verify.sw1 != 0x90 || apdu_verify.sw2 != 0 )
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    return ERROR_SUCCESS;
}
/* end of file:$Id: mag_vpin.c 127051 2015-09-09 12:08:20Z pav $ */
