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
 * \brief Функция закрытия контекста поиска следующей папки.
 */

#include "fat12prj.h"

/*! 
 * \ingroup fat12_fun_reader
 * \brief Функция закрытия контекста поиска следующей папки.
 *
 * Уничтожение контекста перечисления папок выделенного 
 *  функцией #fat12_info_locked_folder_enum_open
 * \param context [in] контекст считывателя. Не используется.
 * \param info [in] структура #TReaderInfoFolderEnum
 * \sa #TReaderInfoFolderEnum, #READER_FUN_FOLDER_ENUM_CLOSE, 
 *  #TSupSysFunction, #fat12_info_folder_enum_open, #fat12_info_folder_enum_next,
 * \return Код ошибки
 */
DWORD fat12_info_locked_folder_enum_close(
    TSupSysContext *context, 
    TSupSysInfo *info )
{
    TReaderInfoFolderEnum *inf = (TReaderInfoFolderEnum*)info;
    SUPSYS_PRE_INFO( info, TReaderInfoFolderEnum );
    UNUSED(context);

    if( ( inf->flags != RDR_FOLDER_ENUM_FLAG_OPEN ) )
	return fat12_info_folder_enum_close (context, info);
    if( inf->add_info.length == 0 || inf->add_info.info == NULL )
	return ERROR_SUCCESS;
    free (inf->add_info.info);
    inf->add_info.length = 0;
    inf->add_info.info = NULL;
    return ERROR_SUCCESS;
}
