/*
 * Copyright(C) 2007 Проект ИОК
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
 * \brief Функция получения прозвища считывателя.
 */

#include "fat12prj.h"

DWORD fat12_info_nickname( 
    TSupSysContext *context, TSupSysInfo *info )
{
    TSupSysInfoNickname *inf = (TSupSysInfoNickname*)info;
    TFat12Context *ctx = (TFat12Context*)context;

    SUPSYS_PRE_INFO( info, TSupSysInfoNickname );
    SUPSYS_PRE_CCONTEXT( context, TFat12Context );

    _tcscpy ( inf->nickname, ctx->nickname );
    return ERROR_SUCCESS;
}
