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

DWORD trust_logout( 
    TSupSysContext *context, 
    TSupSysInfo *info )
{
    SUPSYS_PRE_CONTEXT( context, TRICContext );
    UNUSED(info);

    return (DWORD)SCARD_E_UNSUPPORTED_FEATURE;
}
/* end of file: $Id: mag_lout.c 166883 2017-11-28 10:20:59Z borodin $ */
