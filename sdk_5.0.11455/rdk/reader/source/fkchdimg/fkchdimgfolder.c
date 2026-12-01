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
  * \brief Функция открытия папки.
  */

#include "fkchdimgprj.h"


  //DWORD rutoken_create_folder(TSupSysContext* context, TCHAR* folder, size_t folder_size);

/*!
 * \ingroup fkchdimg_fun_reader
 * \brief Функция открытия папки.
 * \param context [in] контекст считывателя.
 * \param info [in/out] структура #TReaderInfoFolderOpen
 * \sa TReaderInfoFolderOpen, READER_FUN_FOLDER_OPEN,
 *  TSupSysFunction, fkchdimg_folder_close, #rdr_folder_open, #rdr_folder_close
 */
DWORD fkchdimg_folder_open(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    switch (ctx->card_type) {
	case TCardType_gemalto:
	    return folder_open_gemalto(ctx, info);
	case TCardType_rutoken:
	    return folder_open_rutoken(ctx, info);
	case TCardType_SP:
	    return folder_open_sp(ctx, info);
	case TCardType_fkchdimg:
	    return folder_open_fkchdimg(ctx, info);
    }
    return (DWORD)NTE_FAIL;
}


/*!
* \ingroup fkchdimg_fun_reader
* \brief Функция закрытия папки.
* \param context [in] контекст считывателя.
* \param info [in/out] структура #TReaderInfoFolderClose
* \sa TReaderInfoFolderClose, READER_FUN_FOLDER_CLOSE,
*  TSupSysFunction, fkchdimg_folder_open, #rdr_folder_open, #rdr_folder_close
*/
DWORD fkchdimg_folder_close(TSupSysContext *context, TSupSysInfo *info)
{
    UNUSED(info);
    UNUSED(context);

    return (DWORD)ERROR_SUCCESS;
}

DWORD fkchdimg_set_default(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TSupSysInfoText * name = (TSupSysInfoText*)info;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    switch (ctx->card_type) {
	case TCardType_gemalto:
	    return set_default_gemalto(ctx, name);
	case TCardType_fkchdimg:
	    return set_default_fkchdimg(ctx, name);
	default:
	    return (DWORD)ERROR_NOT_SUPPORTED;
    }
}

DWORD fkchdimg_get_default(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TSupSysInfoText * name = (TSupSysInfoText*)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    if (!name->text) {
	name->length = MAX_CONTAINER_NAME_LEN;
	return 0;
    }
    switch (ctx->card_type) {
	case TCardType_gemalto:
	    return get_default_gemalto(ctx, name);
	case TCardType_fkchdimg:
	    return get_default_fkchdimg(ctx, name);
	default:
	    return (DWORD)ERROR_NOT_SUPPORTED;
    }
}

DWORD fkchdimg_folder_clear(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    UNUSED(info);
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return folder_clear_rutoken(ctx);
	case TCardType_SP:
	    return folder_clear_sp(ctx);
	case TCardType_gemalto:
	    return folder_clear_gemalto(ctx);
	case TCardType_fkchdimg:
	    return folder_clear_fkchdimg(ctx);
    }
    return (DWORD)NTE_FAIL;
}

/*!
* \ingroup fkchdimg_fun_reader
* \brief Функция открытия папки.
* \param context [in] контекст считывателя.
* \param info [in/out] структура #TReaderInfoFolderOpen
* \sa TReaderInfoFolderOpen, READER_FUN_FOLDER_OPEN,
*  TSupSysFunction, fkchdimg_folder_close, #rdr_folder_open, #rdr_folder_close
*/

