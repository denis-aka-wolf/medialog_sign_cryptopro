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

#include "ric_prj.h"

DWORD trust_login( 
    TSupSysContext *context, 
    TSupSysInfo *info )
{
    TReaderInfoLogin *inf = (TReaderInfoLogin*)info;
    TRICContext *ctx = (TRICContext*)context;
    DWORD code;
    TCHAR *passwd;

    SUPSYS_PRE_CONTEXT( context, TRICContext );
    SUPSYS_PRE_INFO( info, TReaderInfoLogin );

    passwd = inf->passwd.text;
    memset( ctx->pin, 0x31, 8 );
    SUPSYS_PRE( inf->passwd.length <= 8 );
    if( passwd )
	_2asciincpy( (char*)ctx->pin, passwd, (int)_tcslen( passwd ) );
    code = trust_verify_pin( ctx, ctx->pin, &( inf->retries ) );
    if( code ) 
    {
	memset( ctx->pin, 0x31, 8 );
	return code;
    }
    ctx->status = RIC_STATUS_PIN_VERIFIED;
    return ERROR_SUCCESS;
}
