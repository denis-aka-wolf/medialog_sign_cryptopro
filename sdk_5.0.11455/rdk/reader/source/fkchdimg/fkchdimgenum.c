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
  * \version $Revision: 167741 $
  * \date $Date:: 2017-12-13 16:38:01 +0300#$
  * \author $Author: frolov $
  * \brief Функция открытия контекста поиска следующей папки.
  */

#include "fkchdimgprj.h" 

/*!
 * \ingroup hdimage_fun_reader
 * \brief Функция открытия контекста поиска следующей папки.
 *
 * Функция находит первую папку, но не выдает ее.
 * \param context [in] контекст считывателя.
 * \param info [in/out] структура #TReaderInfoFolderEnum
 * \sa #TReaderInfoFolderEnum, #READER_FUN_FOLDER_ENUM_OPEN,
 *  #TSupSysFunction, #fkchdimg_info_folder_enum_close, #fkchdimg_info_folder_enum_next,
 * \return Код ошибки
 */
DWORD fkchdimg_info_folder_enum_open(TSupSysContext *context, TSupSysInfo *info)
{
    DWORD code = 1; //notnull
    int count = 0;
    WORD id = 0;
    TReaderInfoFolderEnum *inf = (TReaderInfoFolderEnum*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TCHAR tmp[RDR_FOLDER_NAME_MAX_SIZE] = {0};

    SUPSYS_PRE_INFO(info, TReaderInfoFolderEnum);
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    do {
	switch (ctx->card_type)
	{
	case TCardType_rutoken:
	    code = rutoken_get_next_cont(ctx, count == 0, tmp, RDR_FOLDER_NAME_MAX_SIZE);
	    break;
	case TCardType_gemalto:
	    code = gemalto_get_next_cont(ctx, count == 0, tmp, RDR_FOLDER_NAME_MAX_SIZE);
	    break;
	case TCardType_SP:
	    code = sp_get_next_cont(ctx, &id, tmp, RDR_FOLDER_NAME_MAX_SIZE);
	    break;
	case TCardType_fkchdimg:
	    //в inf->prototype.text может находиться настоящее имя контейнера
	    if (inf->prototype.text != NULL)
		_tcscpy(tmp, inf->prototype.text);
	    code = get_next_cont(ctx, count == 0, tmp, RDR_FOLDER_NAME_MAX_SIZE, inf->flags & RDR_FOLDER_ENUM_FLAG_NEW );
	      
	    break;
	}
	if (!code) {
	    _tcscpy(ctx->enum_conts[count], tmp);
	    count++;
	}
    } while (!code && count < FKCHDIMG_MAX_CONTAINERS);

    ctx->enum_cont_count = count;
    ctx->enum_num = 0;

    inf->name.length = RDR_FOLDER_NAME_MAX_SIZE;
    return ERROR_SUCCESS;
}

/*!
* \ingroup fkchdimg_fun_reader
* \brief Функция поиска следующей папки.
*
* Функция поиска следующей директории.
* \param context [in] контекст считывателя. Не используется.
* \param info [in/out] структура #TReaderInfoFolderEnum
* \sa #TReaderInfoFolderEnum, #READER_FUN_FOLDER_ENUM_NEXT,
*  #TSupSysFunction, #fkchdimg_info_folder_enum_open,
*  #fkchdimg_info_folder_enum_close,
* \return Код ошибки
*/
DWORD fkchdimg_info_folder_enum_next(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderInfoFolderEnum *inf = (TReaderInfoFolderEnum*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;

    SUPSYS_PRE_INFO(info, TReaderInfoFolderEnum);
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    if (inf->name.length < RDR_FOLDER_NAME_MAX_SIZE)
	return ERROR_INVALID_PARAMETER;

    if (ctx->enum_num >= ctx->enum_cont_count)
	return ERROR_FILE_NOT_FOUND;

    _tcscpy(inf->name.text, ctx->enum_conts[ctx->enum_num]);
    inf->name.length = _tcslen(inf->name.text);
    ctx->enum_num++;

    return 0;
}

/*!
* \ingroup fkchdimg_fun_reader
* \brief Функция закрытия контекста поиска следующей папки.
*
* Уничтожение контекста перечисления папок выделенного
*  функцией #fkchdimg_info_folder_enum_open
* \param context [in] контекст считывателя. Не используется.
* \param info [in] структура #TReaderInfoFolderEnum
* \sa #TReaderInfoFolderEnum, #READER_FUN_FOLDER_ENUM_CLOSE,
*  #TSupSysFunction, #fkchdimg_info_folder_enum_open, #fkchdimg_info_folder_enum_next,
* \return Код ошибки
*/
DWORD fkchdimg_info_folder_enum_close(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    UNUSED(info);
    ctx->enum_num = 0;
    ctx->enum_cont_count = 0;

    return 0;
}
