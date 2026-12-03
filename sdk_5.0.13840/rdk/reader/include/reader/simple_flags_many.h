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

static const unsigned char FLAGS_CONNECT_MANY[] =
{
    1 << 7 /* SUPSYS_FLAG_CONNECT_MANY */
    | 0 << 6 /* SUPSYS_FLAG_CONNECT_COM */
    | 0 << 5 /* SUPSYS_FLAG_CONNECT_LPT */
    | 0 << 4 /* SUPSYS_FLAG_CONNECT_AUTO */
    | 0 << 3 /* SUPSYS_FLAG_CONNECT_MULTY */
    | 0 << 2 /* SUPSYS_FLAG_CONNECT_PNPGROUP */
};

static DWORD info_flags_many(TSupSysContext *context, TSupSysInfo * info) {

    TSupSysInfoFlags *flags = (TSupSysInfoFlags*)info;
    size_t length = SUPSYS_FLAG_CONNECT_VERSION_3;

    SUPSYS_PRE_INFO(info, TSupSysInfoFlags);
    UNUSED(context);

    if (flags->type == SUPSYS_FLAG_BLOCK_CONNECT) {
	length = SUPSYS_FLAG_CONNECT_VERSION_3;
    }
    else {
	return ERROR_NOT_SUPPORTED;
    }

    if (flags->string.string == NULL) {
	flags->string.bits = length;
	return ERROR_SUCCESS;
    }
   
    if (flags->string.bits > length)
	flags->string.bits = length;
    memcpy(flags->string.string, (void*)FLAGS_CONNECT_MANY,
	flags->string.bits / 8 + ((flags->string.bits % 8) ? 1 : 0)); //-V1064
    flags->string.bits = length;
    return ERROR_SUCCESS;
}
