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
 * Функция уничтожения контекста считывателя.
 * Функция должна корректно отрабатывать закрытие не открытого считывателя.
 ++++*/
DWORD fat12_disconnect_carrier(
    TSupSysContext *context, 
    TSupSysInfo *info )
{
    TFat12Context *ctx = (TFat12Context*)context;
    UNUSED(info);

    if( context == NULL )
	return ERROR_SUCCESS;
    free(ctx->volume_label);
    ctx->volume_label = NULL;
    ctx->volume_serial = (unsigned long)-1;

    return ERROR_SUCCESS;
}
