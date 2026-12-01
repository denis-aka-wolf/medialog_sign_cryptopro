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

#ifdef _WIN32
#include "fkchdimg_rc.h"

extern HINSTANCE FKCHDIMG_RESOURCE;
DWORD fkchdimg_info_instance(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TSupResourceInstance *inf = (TSupResourceInstance*)info;

    UNUSED(context);
    *inf = FKCHDIMG_RESOURCE;
    return ERROR_SUCCESS;
}

static const TSupSysInfoIDSBaseItem EMUL_IDS_ITEMS[] =
{
    {SUPSYS_IDS_BLOCK_ICON, IDI_EMUL, SUPSYS_IDS_ICON_QUANT_V1},
};

static const TSupSysInfoIDSBase EMUL_IDS =
{
    sizeof(EMUL_IDS_ITEMS) / sizeof(TSupSysInfoIDSBaseItem),
    EMUL_IDS_ITEMS
};

static const TSupSysInfoIDSBaseItem RT_IDS_ITEMS[] =
{
    {SUPSYS_IDS_BLOCK_ICON, IDI_RT, SUPSYS_IDS_ICON_QUANT_V1},
};

static const TSupSysInfoIDSBase RT_IDS =
{
    sizeof(RT_IDS_ITEMS) / sizeof(TSupSysInfoIDSBaseItem),
    RT_IDS_ITEMS
};

static const TSupSysInfoIDSBaseItem GEM_IDS_ITEMS[] =
{
    {SUPSYS_IDS_BLOCK_ICON, IDI_GEM, SUPSYS_IDS_ICON_QUANT_V1},
};

static const TSupSysInfoIDSBase GEM_IDS =
{
    sizeof(GEM_IDS_ITEMS) / sizeof(TSupSysInfoIDSBaseItem),
    GEM_IDS_ITEMS
};

static const TSupSysInfoIDSBaseItem SP_IDS_ITEMS[] =
{
    {SUPSYS_IDS_BLOCK_ICON, IDI_SP, SUPSYS_IDS_ICON_QUANT_V1},
};

static const TSupSysInfoIDSBase SP_IDS =
{
    sizeof(SP_IDS_ITEMS) / sizeof(TSupSysInfoIDSBaseItem),
    SP_IDS_ITEMS
};

DWORD fkchdimg_info_ids(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    SUPSYS_PRE_INFO(info, TSupSysInfoIDSBase);
    if (!ctx) {
	memcpy(info, &EMUL_IDS, sizeof(TSupSysInfoIDSBase));
	return 0;
    }
    switch (ctx->card_type) {
	case TCardType_fkchdimg:
	    memcpy(info, &EMUL_IDS, sizeof(TSupSysInfoIDSBase));
	    break;
	case TCardType_rutoken:
	    memcpy(info, &RT_IDS, sizeof(TSupSysInfoIDSBase));
	    break;
	case TCardType_gemalto:
	    memcpy(info, &GEM_IDS, sizeof(TSupSysInfoIDSBase));
	    break;
	case TCardType_SP:
	    memcpy(info, &SP_IDS, sizeof(TSupSysInfoIDSBase));
	    break;
    }
    return ERROR_SUCCESS;
}

#endif ///WIN32

DWORD fkchdimgis_info_nickname(
    TSupSysContext *context,
    TSupSysInfo *info
)
{
    TSupSysInfoNickname *inf = (TSupSysInfoNickname*)info;
    UNUSED(context);

    _tcscpy(inf->nickname, _TEXT("CPFKC"));
    return ERROR_SUCCESS;
}

DWORD fkchdimgis_info_name(
    TSupSysContext *context,
    TSupSysInfo *info
)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    TSupSysInfoText *inf = (TSupSysInfoText*)info;
    const TCHAR * template_name = _TEXT("CryptoPro FKC card");
    const TCHAR * rutoken_name = _TEXT("Rutoken ECP");
    const TCHAR * gemalto_name = _TEXT("Gemalto IDCore GOST");
    const TCHAR * sp_name = _TEXT("SmartPark FKC");
    const TCHAR * emul_name = _TEXT("FKC emulator");
    const TCHAR * name;
    size_t name_len;

    if (ctx) {
	if (ctx->card_type == TCardType_fkchdimg)
	    name = emul_name;
	else if (ctx->card_type == TCardType_rutoken)
	    name = rutoken_name;
	else if (ctx->card_type == TCardType_gemalto)
	    name = gemalto_name;
	else if (ctx->card_type == TCardType_SP)
	    name = sp_name;
	else
	    name = template_name;
    }
    else
	name = template_name;

    name_len = _tcslen(name) + 1;

    if (!inf->text) {
	inf->length = name_len;
	return ERROR_SUCCESS;
    }
    if (inf->length < name_len) {
	inf->length = name_len;
	return (DWORD)ERROR_MORE_DATA;
    }
    _tcscpy(inf->text, name);
    return ERROR_SUCCESS;
}

