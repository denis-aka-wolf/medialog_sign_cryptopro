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
    DWORD err;

    SUPSYS_PRE_CONTEXT( context, TFat12Context );
    SUPSYS_PRE_INFO( info, TSupSysInfoText );

    unsigned long volume_serial = 0;
    TCHAR* volume_label = NULL;

    err = fat12_volume_name(ctx->path, &volume_label, &volume_serial);
    if (err) {
	return err;
    }
    err = fat12_unique_form(volume_serial, volume_label,
	&inf->length, (inf->text && inf->length) ? inf->text : NULL);
    free(volume_label);
    return err;
}
/* end of file: $Id: f12uget.c 218710 2020-09-18 09:40:26Z sagafyin $ */
