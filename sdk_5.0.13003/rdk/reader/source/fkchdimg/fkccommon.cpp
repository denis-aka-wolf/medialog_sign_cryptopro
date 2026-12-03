#include "fkchdimgprj.h"
#include "fkccommon.h"

#ifdef _WIN32

 extern HINSTANCE FKCHDIMG_RESOURCE;
DWORD common_fkc_info_instance(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TSupResourceInstance *inf = (TSupResourceInstance*)info;

    UNUSED(context);
    *inf = FKCHDIMG_RESOURCE;
    return ERROR_SUCCESS;
}
 
#endif //_WIN32

static const unsigned char COMMON_FKC_FLAG_CONNECT[] =
{
    0 << 7 /* SUPSYS_FLAG_CONNECT_MANY */
    | 0 << 6 /* SUPSYS_FLAG_CONNECT_COM */
    | 0 << 5 /* SUPSYS_FLAG_CONNECT_LPT */
    | 0 << 4 /* SUPSYS_FLAG_CONNECT_AUTO */
    | 0 << 3 /* SUPSYS_FLAG_CONNECT_MULTY */
    | 0 << 2 /* SUPSYS_FLAG_CONNECT_PNPGROUP */
};

DWORD common_fkc_info_flags(TSupSysContext *context, TSupSysInfo *info)
{
    TSupSysInfoFlags *flags = (TSupSysInfoFlags*)info;
    size_t length = SUPSYS_FLAG_CONNECT_VERSION_3;
    UNUSED(context);
    if (flags->type == SUPSYS_FLAG_BLOCK_CONNECT) {
	length = SUPSYS_FLAG_CONNECT_VERSION_3;
    }
    else {
	return (DWORD)ERROR_NOT_SUPPORTED;
    }

    if (flags->string.string == NULL) {
	flags->string.bits = length;
	return (DWORD)ERROR_SUCCESS;
    }

    if (flags->string.bits > length)
	flags->string.bits = length;
    memcpy(flags->string.string, (void*)COMMON_FKC_FLAG_CONNECT,
	flags->string.bits / 8 + ((flags->string.bits % 8) ? 1 : 0)); //-V1064
    flags->string.bits = length;
    return (DWORD)ERROR_SUCCESS;
}

DWORD common_info_name(const TCHAR* name, TSupSysInfo *info)
{
    TSupSysInfoText *inf = (TSupSysInfoText*)info;

    size_t name_len;

    name_len = _tcslen(name);

    if (!inf->text) {
	inf->length = name_len;
	return ERROR_SUCCESS;
    }
    if (inf->length < name_len) {
	inf->length = name_len;
	return (DWORD)ERROR_MORE_DATA;
    }
    _tcscpy(inf->text, name);
    inf->length = name_len;
    return ERROR_SUCCESS;
}

DWORD get_fkc_error(unsigned short error, DWORD * retries_out)
{
    if ((error & 0x63C0) == 0x63C0) {
	if ((error & 0x0F) == 0x00)
	    return (DWORD)SCARD_W_CHV_BLOCKED;
	if (retries_out)
	    *retries_out = (error & 0x0F);
	return (DWORD)SCARD_W_WRONG_CHV;
    }
    switch (error) {
    case 0x9000:
	return (DWORD)ERROR_SUCCESS;
    case 0x6a81:
    case 0x6a82:
	return (DWORD)ERROR_FILE_NOT_FOUND;
    case 0x6CFF:
	return (DWORD)ERROR_MORE_DATA;
    case 0x6A89:
	return (DWORD)NTE_EXISTS;
    case 0x6A70:
	return (DWORD)ERROR_NOT_SUPPORTED;
    case 0x6A83:
	return (DWORD)NTE_NO_KEY;
    case 0x6700:
	return (DWORD)NTE_BAD_DATA;
    case 0x6701:
	return (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
    case 0x6702:
	return (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
    case 0x6703:
	return (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
    case 0x6708:
	return (DWORD)CPR_ERR_RDR_NEED_OPEN_FOLDER;
    case 0x6704:
    case 0x6D00:
    case 0x6a86:
    case 0x6a88:
	return (DWORD)CPR_ERR_RDR_NEED_APPLET;
    case 0x6981:
	return (DWORD)SCARD_W_CANCELLED_BY_USER;
    case 0x6982:
	return (DWORD)SCARD_W_SECURITY_VIOLATION;
    case 0x6983:
	return (DWORD)SCARD_E_CARD_UNSUPPORTED;
    case 0x6705:
	return (DWORD)CPR_ERR_RDR_SM;
    case 0x63C0:
	return (DWORD)SCARD_W_CHV_BLOCKED;
    case 0x6706:
	return (DWORD)CPR_ERR_TRANSACTION;
    case 0x6707:
    case 0x6a84:
	return (DWORD)NTE_TOKEN_KEYSET_STORAGE_FULL;
    case 0x670A:
	return (DWORD)CPR_ERR_RDR_CHANGE_ROOT;
    case 0x670B:
	return (DWORD)CPR_ERR_RDR_CHANGE_PUK; 
    case 0x6f8B:
    case 0x670C:
	return (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS;
    default:
	return (DWORD)NTE_FAIL;
    }
}

DWORD common_fkc_connect_carrier(TSupSysContext *context, TSupSysInfo* info, unsigned int applet_count)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    TSCardInfoConnectCarrier * inf = (TSCardInfoConnectCarrier*)info;
    ctx->apdu = inf->apdu_cmd;
    ctx->secure_apdu = inf->secure_apdu_cmd;
    ctx->simple_apdu = inf->simple_apdu_cmd;
    ctx->reader = inf->reader;
    inf->app_count = applet_count;
    return 0;
}

// Получение конкретной TLV-структуры из буфера
BYTE* getTLV(BYTE T, BYTE* buf, size_t size, size_t* pL)
{
    BYTE* tlv = buf;
    BYTE* tlvend = buf + size;
    size_t L = 0;
    for (; tlv < tlvend; tlv += L + 1 + 1) {
	L = *(tlv + 1);
	if (*tlv == T) {
	    if (pL)
		*pL = L;
	    return tlv + 2;
	}
    }
    return 0;
} // getTLV

void memcpy_rev(BYTE* dst, const BYTE * src, size_t size)
{
    size_t i;
    for (i = 0; i < size; ++i)
	dst[i] = src[size - i - 1];
}

size_t get_coord_length_by_algid(DWORD AlgNum)
{
    switch (AlgNum) {
    case RDR_FKC_IDG_CP_OPTIONAL_512_PARAMSET:
    case RDR_FKC_IDG_CP_A_512_PARAMSET:
    case RDR_FKC_IDG_CP_B_512_PARAMSET:
    case RDR_FKC_IDG_CP_C_512_PARAMSET:
	return RDR_FKC_COORD_SIZE_512;
    case RDR_FKC_IDG_NIST_SECP_384_R1:
	return RDR_FKC_COORD_SIZE_384;
    case RDR_FKC_IDG_NIST_PRIME_192_V1:
	return RDR_FKC_COORD_SIZE_192;
    default:
	return RDR_FKC_COORD_SIZE_256;
    }
}

  /*!
  * \ingroup hdimage_fun_reader
  * \brief Функция регистрации считывателя.
  * \param context [in] контекст считывателя.
  * \param info [in/out] структура #TSupSysInfoRegister
  * \sa #TSupSysInfoRegister, #SUPSYS_FUN_REGISTER,
  *  #TSupSysFunction, #hdimage_info_unregister,
  *  #rdr_unregister
  * \return Код ошибки
  * \retval #ERROR_SUCCESS считыватель зарегистрирован
  * \retval #(DWORD)ERROR_INVALID_PARAMETER при неправильно переданных параметрах
  * \retval #(DWORD)NTE_NO_MEMORY при нехватке оперативной памяти
  * \retval #(DWORD)NTE_PROVIDER_DLL_FAIL при сбоях или неправильной установке
  */
DWORD common_fkc_register(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TSupSysInfoRegister *inf = (TSupSysInfoRegister*)info;
    TFKCHDImgContext *ctx;

    SUPSYS_PRE(context == NULL);

    support_set_library(inf->support_module);

    ctx = (TFKCHDImgContext*) malloc(sizeof(TFKCHDImgContext));
    if (ctx == NULL) {
	return (DWORD)NTE_NO_MEMORY;
    }
    memset(ctx, 0, sizeof(TFKCHDImgContext));

    inf->context = ctx;
    return ERROR_SUCCESS;
}

DWORD common_fkc_unregister(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    return common_fkc_context_free(context, info);
}

DWORD common_fkc_context_free(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    UNUSED(info);
    /* Провека входных параметров. */
    if (ctx == NULL)
	return ERROR_SUCCESS;
    delete ctx->enum_conts;
    free(ctx);
    return ERROR_SUCCESS;
}

/*!
* \ingroup fkchdimg_info_general
* \brief Функция дублирования контекста считывателя.
* \return Код ошибки
*/
DWORD common_fkc_context_dup(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TSupSysInfoContextDup *inf = (TSupSysInfoContextDup*)info;
    TFKCHDImgContext *dest;
    //TFKCHDImgContext *src = (TFKCHDImgContext*)context;

    /* Провека входных параметров. */
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    dest = (TFKCHDImgContext*) malloc(sizeof(TFKCHDImgContext));
    if (dest == NULL)
	return (DWORD)NTE_NO_MEMORY;
    memset(dest, 0, sizeof(TFKCHDImgContext));

    inf->dest_context = dest;
    return ERROR_SUCCESS;
}

//Гарантирует, что наверх не вылетит исключение
DWORD common_fkc_call(TSupSysContext* context, TSupSysInfo* info) {
    //context тут проверять не будем, его пусть проверяют вызываемые функции
    SUPSYS_PRE_INFO(info, TSupSysInfoCall);
    TSupSysInfoCall* inf = (TSupSysInfoCall*)info;
    if (NULL == inf->fun) { // Штатный сценарий - вызвали функцию, которой нет в нашей таблице
	return (DWORD)ERROR_NOT_SUPPORTED;
    }

    DWORD code;
    try {
	code = inf->fun(context, inf->info); //сами вызываем исходную функцию нашего модуля
    }
    catch (...) {
	code = (DWORD)NTE_FAIL;
    }
    return code;
}

DWORD common_fkc_set_sm_state(TSupSysContext *context,
    TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    DWORD code = (DWORD)ERROR_SUCCESS;
    TReaderInfoSmState * inf = (TReaderInfoSmState*)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderInfoSmState);

    ctx->isSM = inf->isSM;
    ctx->secure_auth_type = ctx->isSM ? (inf->auth_type & AUTH_TYPE_TYPE_MASK) : 0;
    return code;
}

DWORD common_fkc_info_folder_enum_next(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderInfoFolderEnum *inf = (TReaderInfoFolderEnum*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;

    SUPSYS_PRE_INFO(info, TReaderInfoFolderEnum);
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    if (inf->name.length < RDR_FOLDER_NAME_MAX_SIZE)
	return ERROR_INVALID_PARAMETER;
    if (NULL == ctx->enum_conts) {
	return ERROR_INVALID_PARAMETER; //такого быть не должно, но защищаемся.
    }
    if (ctx->enum_num >= (*ctx->enum_conts).size())
	return ERROR_FILE_NOT_FOUND;

    _tcscpy(inf->name.text, (*ctx->enum_conts)[ctx->enum_num].c_str());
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
DWORD common_fkc_info_folder_enum_close(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    UNUSED(info);

    delete ctx->enum_conts;
    ctx->enum_conts = NULL;
    ctx->enum_num = 0;

    return 0;
}


DWORD common_fkc_folder_close(TSupSysContext* context, TSupSysInfo * info)
{
    UNUSED(context);
    UNUSED(info);
    return(DWORD)ERROR_SUCCESS;

}

DWORD common_fkc_length(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoLength *inf = (TReaderInfoLength*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    *inf = ctx->file_length;
    UNUSED(context);
    UNUSED(info);
    return(DWORD)ERROR_SUCCESS;
}
