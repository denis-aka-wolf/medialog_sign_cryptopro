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

#include "fat12prj.h" /*+ Project (READER/FAT12) include.
    Мастер include файл для проекта (READER/FAT12). +*/

/*++++
 * Функция получения уникального номера.
 ++++*/
DWORD fat12_unique_get(
    TSupSysContext *context, 
    TSupSysInfo *info )
{
    TSupSysInfoText *inf = (TSupSysInfoText*)info;
    TFat12Context *ctx = (TFat12Context*)context;

    SUPSYS_PRE_CONTEXT( context, TFat12Context );
    SUPSYS_PRE_INFO( info, TSupSysInfoText );

    if( inf->text == NULL || inf->length == 0 )
	return fat12_unique_form( ctx->volume_serial, ctx->volume_label,
	    &inf->length, NULL );
    return fat12_unique_form( ctx->volume_serial, ctx->volume_label,
	&inf->length, inf->text );
}
/* end of file: $Id: f12uget.c 125218 2015-08-05 09:34:11Z dim $ */
