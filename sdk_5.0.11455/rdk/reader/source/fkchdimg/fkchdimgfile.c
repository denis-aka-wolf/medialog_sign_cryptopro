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

#include "fkchdimgprj.h" /*+ Project (READER/FAT12) include.
    Мастер include файл для проекта (READER/FAT12). +*/

#if defined(UNIX)
#include <unistd.h>
#endif /* UNIX */

/*++++
 * Функция открытия файла.
 ++++*/

typedef struct _ContFileWork_t {
    void* ctx; // контекст устройства, с которым работаем с файлом
    DWORD P2;  // тип файла, с которым работаем в этом устройстве
} ContFileWork_t;


DWORD fkchdimg_open(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderInfoOpen *inf = (TReaderInfoOpen*)info;

    SUPSYS_PRE(inf->mode_bits >= READER_MODEFLAG_BITS);
    SUPSYS_PRE(inf->name.length);
    SUPSYS_PRE_STRING_PTRS(inf->name.text, inf->name.length);

    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return open_rutoken(ctx, inf);
	case TCardType_SP:
	    return open_sp(ctx, inf);
	case TCardType_gemalto:
	    return open_gemalto(ctx, inf);
	case TCardType_fkchdimg:
	    return open_fkchdimg(ctx, inf);
    }
    return (DWORD)NTE_FAIL;
}

/*++++
* Функция закрытия файла.
++++*/
DWORD fkchdimg_close(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    UNUSED(info);
    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return close_rutoken(ctx);
	case TCardType_SP:
	    return 0;
	case TCardType_gemalto:
	    return 0;
	case TCardType_fkchdimg:
	    return 0;
    }
    return (DWORD)NTE_FAIL;
}

/*++++
* Функция чтения из файла.
++++*/
DWORD fkchdimg_read(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderInfoRead *inf = (TReaderInfoRead*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_WRITE_PTRS(inf->info.info, inf->info.length);
    SUPSYS_PRE(inf->from <= 0x7fff);

    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return read_rutoken(ctx, inf);
	case TCardType_SP:
	    return read_sp(ctx, inf);
	case TCardType_gemalto:
	    return read_gemalto(ctx, inf);
	case TCardType_fkchdimg:
	    return read_fkchdimg(ctx, inf);
    }
    return (DWORD)NTE_FAIL;
}

DWORD fkchdimg_write(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderInfoWrite *inf = (TReaderInfoWrite*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE(inf->from <= LONG_MAX);
    SUPSYS_PRE(inf->info.length <= LONG_MAX);

    SUPSYS_PRE_READ_PTRS(inf->info.info, inf->info.length);
    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return write_rutoken(ctx, inf);
	case TCardType_SP:
	    return write_sp(ctx, inf);
	case TCardType_gemalto:
	    return write_gemalto(ctx, inf);
	case TCardType_fkchdimg:
	    return write_fkchdimg(ctx, inf);
    }
    return (DWORD)NTE_FAIL;
}

/*++++
* Функция получения длины файла.
++++*/
DWORD fkchdimg_length(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderInfoLength *inf = (TReaderInfoLength*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    *inf = ctx->file_length;
    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return length_rutoken(ctx);
	case TCardType_SP:
	    return (DWORD)ERROR_SUCCESS;
	case TCardType_gemalto:
	    return (DWORD)ERROR_SUCCESS;
	case TCardType_fkchdimg:
	    return (DWORD)ERROR_SUCCESS;
    }
    return (DWORD)NTE_FAIL;
}

/*++++
* Функция изменения размера файла.
++++*/
DWORD fkchdimg_chsize(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TReaderInfoChSize *inf = (TReaderInfoChSize*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return chsize_rutoken(ctx, inf);
	case TCardType_SP:
	    return chsize_sp(ctx, inf);
	case TCardType_gemalto:
	    return chsize_gemalto(ctx, inf);
	case TCardType_fkchdimg:
	    return chsize_fkchdimg(ctx, inf);
    }
    return (DWORD)NTE_FAIL;
}

/*++++
* Функция удаления файла.
++++*/
DWORD fkchdimg_unlink(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderInfoUnlink *inf = (TReaderInfoUnlink*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    switch (ctx->card_type) {
	case TCardType_rutoken:
	    return 0;
	case TCardType_SP:
	    return 0;
	case TCardType_gemalto:
	    return unlink_gemalto(ctx, inf);
	case TCardType_fkchdimg:
	    return unlink_fkchdimg(ctx, inf);
    }
    return (DWORD)NTE_FAIL;
}
