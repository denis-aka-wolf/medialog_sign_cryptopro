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
* \version $Revision: 192544 $
* \date $Date:: 2019-04-22 17:41:51 +0300#$
* \author $Author: frolov $
* \brief Функция открытия контекста поиска следующей папки.
*/

#include "fkchdimgprj.h"
#include "fkccommon.h"
#include "fkchdimg_rc.h"
#include "reader.kit/rdr_ver.h"
#include "reader.kit/scard_reg.h"

#define SP_FULL_UNIQUE_LENGTH 30
#define SP_FKN_APP_NAME "SMARTPARK_FKC"

#define ID_KEY_PAIR 0xF203
#define ID_FILE_DEF_CONTAINER 0xF103
#define ID_FILE_CONT_PROP   0xF20A
#define ID_FILE_CONT_INF    0xF20B
#define TAG_CONTAINER_NAME 0x86
#define SP_CONTAINER_BASE 0xF300

static const TCHAR SP_UNIQUE_PREFIX[] = _TEXT("smartpark_fkc_%02X%02X%02X%02X%02X%02X%02X%02X");

static const TCHAR* spfkc_nickname = _TEXT("smartparkfkc");

static DWORD get_sp_error(unsigned short error, DWORD * retries)
{
    DWORD code = ERROR_SUCCESS;
    UNUSED(retries);
    switch (error) {
	case 0x6982:
	    code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	    break;
	case 0x6703:
	    code = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
	    break;
	case 0x6986:
	case 0x6A82:
	    code = (DWORD)CPR_ERR_RDR_NEED_OPEN_FOLDER;
	    break;
	case 0x6302:
	case 0x6303:
	case 0x6304:
	case 0x6305:
	    code = (DWORD)CPR_ERR_OPLIMIT;
	    break;
	case 0x6301:
	    code = (DWORD)CPR_ERR_TRANSACTION;
	    break;
	case 0x6983:
	    code = (DWORD)SCARD_W_CHV_BLOCKED;
	    break;
	case 0x6700:
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	    break;
	case 0x670A:
	    code = (DWORD)CPR_ERR_RDR_CHANGE_ROOT;
	    break;
	case 0x670B:
	    code = (DWORD)CPR_ERR_RDR_CHANGE_PUK;
	    break;
	case 0x670C:
	    code = (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS;
	    break;
	case 0x6990:
	case 0x6988:
	case 0x6987:
	    code = (DWORD)CPR_ERR_RDR_SM;
	    break;
    }
    if (code)
	return code;
    return get_fkc_error(error, NULL);
}

// apdu - полностью сформированная APDU-команда (CLA|INS|P1|P2|[Lc]|[Data]|[Le])
// apdu_length - длина сформированной APDU-команды
// response - буфер под возвращаемые данные (без статус-слова). Может быть NULL, если данные не нужны. 
// response_length[in/out] - длина буфера response / длина полученных данных 
// Команда занимается пересылкой "сырой" APDU-команды и разбором SW1/SW2. 
// Если команда вернулся 0x6Cxx/0x61xx
static DWORD APDU_sp(TFKCHDImgContext * ctx, BYTE * apdu, BYTE * apdu_in, size_t apdu_length, BYTE * response, size_t * response_length, BYTE is_secret_op)
{
    size_t out_length = response_length ? *response_length : 0;
    if (is_secret_op && !ctx->isSM) {
	if (!ctx->auth_inited.puk && !ctx->auth_inited.root)
	    return (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS;
	else if (!ctx->auth_inited.puk)
	    return (DWORD)CPR_ERR_RDR_CHANGE_PUK;
	else if (!ctx->auth_inited.root)
	    return (DWORD)CPR_ERR_RDR_CHANGE_ROOT;
	return (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
    }

    DWORD code = ctx->simple_apdu(
	ctx->reader, is_secret_op, get_sp_error,
	apdu,
	apdu_in, apdu_length,
	response, response_length,
	NULL
    );
    if (code)
	return code;
    if (response_length && (*response_length != out_length) && (out_length != MAX_APDU_LEN))
	return (DWORD)SCARD_E_UNKNOWN_CARD;
    return (DWORD)ERROR_SUCCESS;
}

#ifdef _WIN32
#include "fkchdimg_rc.h"
static const TCHAR* sp_ATR = TEXT("3b000000534d4152545041524b20464b43");
static const TCHAR* sp_MASK = TEXT("ff000000ffffffffffffffffffffffffff");
static DWORD spfkc_prop_init(TSupSysContext * context, TSupSysInfo* info) {
    TSupSysWndPropertyInit *inf = (TSupSysWndPropertyInit*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    SUPSYS_PRE_INFO(info, TSupSysWndPropertyInit);
    SUPSYS_PRE_CCONTEXT(ctx, TRsContext);
    return register_carrier(spfkc_nickname, inf->connect, sp_ATR, sp_MASK, NULL, NULL);
}

static const TSupSysInfoIDSBaseItem SP_IDS_ITEMS[] =
{
    { SUPSYS_IDS_BLOCK_ICON, IDI_SP, SUPSYS_IDS_ICON_QUANT_V1 },
};

static const TSupSysInfoIDSBase SP_IDS =
{
    sizeof(SP_IDS_ITEMS) / sizeof(TSupSysInfoIDSBaseItem),
    SP_IDS_ITEMS
};

static DWORD spfkc_info_ids(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    UNUSED(ctx);
    SUPSYS_PRE_INFO(info, TSupSysInfoIDSBase);

    memcpy(info, &SP_IDS, sizeof(TSupSysInfoIDSBase));
    return (DWORD)ERROR_SUCCESS;
}
#endif //_WIN32

static DWORD get_current_sespake_counters_sp(TFKCHDImgContext * ctx, TReaderInfoGetParam * inf)
{
    DWORD code;
    BYTE apdu_in[256] = {0x00, GET_DATA_INS, GET_DATA_P1, TCEP_sespake_counters};
    BYTE apdu_out[256] = {0};

    size_t out_len = 256;

    apdu_in[0] = 0x80;
    apdu_in[1] = 0x80;
    apdu_in[2] = 0x02;
    apdu_in[3] = 0x00;

    if (inf->info.sespake_counters.auth_type == AUTH_TYPE_TYPE_ROOT) {
	apdu_in[3] = 0x01;
    }
    else if (inf->info.sespake_counters.auth_type == AUTH_TYPE_TYPE_PUK) {
	apdu_in[3] = 0x02;
    }
    else {
	return (DWORD)ERROR_NOT_SUPPORTED;
    }
    code = APDU_sp(ctx, apdu_in, NULL, 0, apdu_out, &out_len, 0);
    if (code)
	return code;
    inf->info.sespake_counters.counters[TSespakeCounterType_cfail] = (DWORD)apdu_out[0] << 24;
    memcpy(&inf->info.sespake_counters.counters[TSespakeCounterType_fail], apdu_out + 1, sizeof(DWORD));
    memcpy(&inf->info.sespake_counters.counters[TSespakeCounterType_SESPAKE], apdu_out + 5, sizeof(DWORD));
    return 0;
}

static DWORD get_auth_types_sp(TFKCHDImgContext * ctx, unsigned int * auth_types)
{
    DWORD code = ERROR_SUCCESS;
    BYTE tmp;
    BYTE apdu[256];
    BYTE response[256] = {0};
    size_t out_len = 0xD;

    apdu[0] = 0x80;
    apdu[1] = 0xB0;
    apdu[2] = 0x00;
    apdu[3] = 0x15;
    apdu[4] = 0x01;

    code = APDU_sp(ctx, apdu, NULL, 0, response, &out_len, 0);
    if (code)
	return code;

    tmp = response[0];
    if (tmp & 0x01)
	*auth_types = AUTH_FLAG_TYPE_ROOT | AUTH_FLAG_TYPE_ROOT_CONT | AUTH_FLAG_TYPE_PUK | AUTH_FLAG_TYPE_CAN_RESET_COUNTERS | AUTH_FLAG_TYPE_CAN_CHANGE_AUTH;
    else
	*auth_types = AUTH_FLAG_TYPE_CONT | AUTH_FLAG_TYPE_ROOT | AUTH_FLAG_TYPE_PUK | AUTH_FLAG_TYPE_CAN_RESET_COUNTERS | AUTH_FLAG_TYPE_CAN_CHANGE_AUTH;
    if (tmp & 0x02)
	*auth_types |= AUTH_FLAG_TYPE_PUK_ROOT;

    apdu[0] = 0x80;
    apdu[1] = 0xB2;
    apdu[2] = 0x00;
    apdu[3] = 0x01;
    apdu[4] = 0x00;
    out_len = 256;
    code = APDU_sp(ctx, apdu, NULL, 0, response, &out_len, 0);
    if (code)
	return code;

    if (response[2 + 16] == 0x00) {
	ctx->auth_inited.root = 0;
	*auth_types |= AUTH_FLAG_TYPE_IS_DEF_ROOT;
    }
    else {
	ctx->auth_inited.root = 1;
    }

    apdu[0] = 0x80;
    apdu[1] = 0xB2;
    apdu[2] = 0x00;
    apdu[3] = 0x02;
    apdu[4] = 0x00;
    out_len = 256;
    code = APDU_sp(ctx, apdu, NULL, 0, response, &out_len, 0);
    if (code)
	return code;

    if (response[2 + 16] == 0x00) {
	ctx->auth_inited.puk = 0;
	*auth_types |= AUTH_FLAG_TYPE_IS_DEF_PUK;
    }
    else {
	ctx->auth_inited.puk = 1;
    }



    return ERROR_SUCCESS;
}

static DWORD get_param_sp(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    TReaderInfoGetParam * inf = (TReaderInfoGetParam*)info;
    TReaderFkcFolderEnumParam paramID;
    DWORD code;

    paramID = inf->paramID;

    switch (paramID) {
	case TCEP_auth_types:
	    code = get_auth_types_sp(ctx, &inf->info.auth_types);
	    if (code)
		return code;
	    break;
	case TCEP_fkc_crypt_flags:
	    inf->info.fkc_crypt_flags.mode = RDR_FKC_CIPHER_MODE_CNT;
	    break;
	case TCEP_fkc_flags:
	    inf->info.fkc_flags.genKey = 1;
	    inf->info.fkc_flags.presentHash = 0;
	    inf->info.fkc_flags.SM = 1;
	    inf->info.fkc_flags.setKey = 1;
	    inf->info.fkc_flags.ableDH = 2;
	    inf->info.fkc_flags.dh_supported_algid = 2;
	    inf->info.fkc_flags.bad_rng = 1;
	    break;
	case TCEP_default_password:
	    _ascii2ncpy(inf->info.root_password.password, (char*)"123456", 6);
	    inf->info.root_password.password[6] = _TEXT('\0');
	    break;
	case TCEP_default_password_auth_type_ascii:
	    strcpy(inf->info.any_password_ascii.password, (char*)"123456");
	    break;
	case TCEP_sespake_counters:
	    return get_current_sespake_counters_sp(ctx, inf);
	case TCEP_uni_flags:
	    inf->info.uni_flags.can_create_folder = 1;
	    inf->info.uni_flags.folders = 1;
	    inf->info.uni_flags.long_names = 1;
	    inf->info.uni_flags.functional_container = 1;
	    inf->info.uni_flags.premapped_files = 0;
	    break;
	default:
	    code = (DWORD)NTE_NOT_SUPPORTED;
	    return code;
    }
    return 0;
}

static DWORD sp_sel_appl(TFKCHDImgContext * ctx)
{
    DWORD code;
    BYTE apdu[256];

    apdu[0] = 0x00;
    apdu[1] = 0xA4;
    apdu[2] = 0x04;
    apdu[3] = 0x0C;
    code = APDU_sp(ctx, apdu, (BYTE*)SP_FKN_APP_NAME, strlen(SP_FKN_APP_NAME), NULL, NULL, 0);
    return code;
}

static DWORD sp_GetAuthBlockInfo(TFKCHDImgContext* ctx, DWORD auth_type, BYTE * ind, TReaderFkcRndmPtr salt, TRdrFkcEllipticPointParam * group_id)
{
    BYTE  apdu[256];
    BYTE  response[256 + 2];
    size_t out_len;
    DWORD code;
    BYTE auth_ind = 0;

    code = sp_sel_appl(ctx);
    if (code)
	return code;

    if (((auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT))
	auth_ind = 0x01;
    else if (((auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK))
	auth_ind = 0x02;
    else
	return (DWORD)NTE_NOT_SUPPORTED;


    apdu[0] = 0x80;
    apdu[1] = 0xB2;
    apdu[2] = 0x00;
    apdu[3] = auth_ind;
    apdu[4] = 0; // Le

    out_len = 256;
    code = APDU_sp(ctx, apdu, NULL, 0, response, &out_len, 0);
    if (code) {
	if (code == ERROR_FILE_NOT_FOUND)
	    code = CPR_ERR_RDR_NEED_OPEN_FOLDER;
	return code;
    }

    if (ind)
	*ind = response[1];
    if (salt)
	memcpy(salt, response + 2, 16);

    if (group_id) {
	if (response[3 + 16] == 0x21 || response[3 + 16] == 0x31) {
	    switch (response[0]) {
		case 4:
		    *group_id = RDR_FKC_IDG_CP_A_256_PARAMSET;
		    break;
		case 1:
		    *group_id = RDR_FKC_IDG_CP_B_PARAMSET;
		    break;
		case 2:
		    *group_id = RDR_FKC_IDG_CP_A_PARAMSET;
		    break;
		case 3:
		    *group_id = RDR_FKC_IDG_CP_C_PARAMSET;
		    break;

	    }
	}
	else if (response[3 + 16] == 0x32) {
	    switch (response[0]) {
		case 0:
		case 1:
		    *group_id = RDR_FKC_IDG_CP_A_512_PARAMSET;
		    break;
		case 2:
		    *group_id = RDR_FKC_IDG_CP_B_512_PARAMSET;
		    break;
	    }
	}
    }
    return 0;
}

static DWORD get_auth_info_sp(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAuthInfo * teke = (TReaderInfoAuthInfo *)info;
    DWORD code;

    code = sp_GetAuthBlockInfo(ctx, teke->auth_type, &teke->info.info_sespake.ind, teke->info.info_sespake.salt, &teke->info.info_sespake.group_id);
    if (code)
	return code;

    if (((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT))
	ctx->current_root_sespake_algid = teke->info.info_sespake.group_id;
    else if (((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK))
	ctx->current_puk_sespake_algid = teke->info.info_sespake.group_id;
    else
	return (DWORD)NTE_NOT_SUPPORTED;

    return 0;
}

static DWORD select_applet_sp(TSupSysContext * context, TSupSysInfo * info)
{
    UNUSED(info);
    return sp_sel_appl((TFKCHDImgContext *)context);
}

static DWORD get_password_type_sp(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    UNUSED(ctx);
    TRdrLoginInfoType * type = (TRdrLoginInfoType*)info;

    if ((*type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	*type = AUTH_TYPE_TYPE_ROOT | AUTH_TYPE_AUTH_SESPAKE;
    else if ((*type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	*type = AUTH_TYPE_TYPE_PUK | AUTH_TYPE_AUTH_SESPAKE;
    else
	return ERROR_INVALID_PARAMETER;

    return ERROR_SUCCESS;
}

static DWORD get_algid_info_sp(TSupSysContext * context, TSupSysInfo * info)
{
    TReaderInfoAlgIds* algids = (TReaderInfoAlgIds*)info;
    UNUSED(context);

    if (algids->algs == NULL) {
	algids->size = 4;
	return (DWORD)ERROR_SUCCESS;
    }
    if (algids->size < 4) {
	algids->size = 4;
	return(DWORD)ERROR_MORE_DATA;
    }
    algids->size = 4;
    algids->algs[0] = RDR_FKC_IDG_CP_A_PARAMSET;
    algids->algs[1] = RDR_FKC_IDG_CP_B_PARAMSET;
    algids->algs[2] = RDR_FKC_IDG_CP_C_PARAMSET;
    algids->algs[3] = RDR_FKC_IDG_CP_A_256_PARAMSET;
    return (DWORD)ERROR_SUCCESS;

}

static DWORD set_auth_info_sp(TSupSysContext * context, TSupSysInfo* info) {
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAuthInfo * teke = (TReaderInfoAuthInfo*)info;
    DWORD code = ERROR_SUCCESS;
    BYTE apdu[256] = {0x00,  CHANGE_REF_DATA_INS, CHANGE_REF_DATA_P1, CHANGE_REF_DATA_SESPAKE_INFO_P2};
    BYTE response[256] = {0};
    size_t out_length = 256;
    size_t apdu_len = PCSC_LC_NUM;

    size_t auth_order_length = 0;

    auth_order_length = GetLengthByAlgid(teke->info.info_sespake.group_id);

    apdu[0] = 0x80;
    apdu[1] = 0x86;
    apdu[2] = 0x00;
    apdu[3] = 0x00;
    if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	apdu[3] = 0x01;
    if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	apdu[3] = 0x02;

    apdu_len = 5;
    apdu[apdu_len] = (BYTE)teke->info.info_sespake.group_id;
    apdu_len++;
    apdu[apdu_len] = teke->info.info_sespake.ind;
    apdu_len++;
    memcpy(apdu + apdu_len, teke->info.info_sespake.salt, RDR_FKC_RNDM_SIZE_512);
    apdu_len += RDR_FKC_RNDM_SIZE_512;
    memcpy(apdu + apdu_len, teke->info.info_sespake.Qpw->x, auth_order_length);
    apdu_len += auth_order_length;
    memcpy(apdu + apdu_len, teke->info.info_sespake.Qpw->y, auth_order_length);
    apdu_len += auth_order_length;

    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;
    code = APDU_sp(ctx, apdu, apdu + 5, apdu_len - 5, response, &out_length, 1);
    if (code) {
	if (((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK) && (code == CPR_ERR_RDR_NEED_ROOT_AUTH))
	    code = CPR_ERR_RDR_NEED_PUK_AUTH;
	return code;
    }

    if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT) {
	ctx->auth_inited.root = 1;
	ctx->current_root_sespake_algid = teke->info.info_sespake.group_id;
    }
    else {
	ctx->auth_inited.puk = 1;
	ctx->current_puk_sespake_algid = teke->info.info_sespake.group_id;
    }

    return ERROR_SUCCESS;
}

static void sp_unique_form(unsigned char unique_num[SP_FULL_UNIQUE_LENGTH], TCHAR * unique)
{
    _sntprintf(unique, SP_FULL_UNIQUE_LENGTH + 1, SP_UNIQUE_PREFIX, unique_num[0], unique_num[1],
	       unique_num[2], unique_num[3], unique_num[4], unique_num[5], unique_num[6], unique_num[7]);
}

static DWORD get_unique_sp(TSupSysContext *context, TSupSysInfo* info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    TSupSysInfoText * inf = (TSupSysInfoText*)info;

    inf->length = SP_FULL_UNIQUE_LENGTH;
    if (inf->text) {
	TCHAR * unique = inf->text;
	unsigned char unique_num[SP_FULL_UNIQUE_LENGTH];
	BYTE apdu[] = {0x80, 0xFE, 0x06, 0x00};
	BYTE response[256] = {0};
	size_t out_len = sizeof(response);
	DWORD code;

	code = APDU_sp(ctx, apdu, NULL, 0, response, &out_len, 0);
	if (code)
	    return code;

	memcpy(unique_num, response, 8); //-V512
	sp_unique_form(unique_num, unique);
	return 0;
    }
    return (DWORD)ERROR_SUCCESS;
}

static DWORD sp_get_next_cont(TFKCHDImgContext* ctx, WORD *id, TCHAR* name, size_t max_name_length)
{
    DWORD code;
    BYTE apdu[256] = {0x00, SELECT_INS, SELECT_ENUM_P1};
    BYTE response[256] = {0x00};
    size_t response_length = 256;

    if (*id == 0) {

	code = sp_sel_appl(ctx);
	if (code)
	    return code;
	*id = SP_CONTAINER_BASE;
    }
    while (*id != SP_CONTAINER_BASE + FKCHDIMG_MAX_CONTAINERS) {

	response_length = 256;
	apdu[0] = 0x80;
	apdu[1] = 0xa4;
	apdu[2] = 0x00;
	apdu[3] = 0x0C;
	apdu[4] = 2; // Le

	apdu[5] = *id >> 8;
	apdu[6] = *id & 0xFF;
	*id = *id + 1;
	code = APDU_sp(ctx, apdu, apdu + 5, 2, response, &response_length, 0);
	if (code) {
	    if (code == CPR_ERR_RDR_NEED_APPLET) // нет записи в DF
		continue;
	    return code;
	}
	break;
    }
    if (response_length < 256)
	response[response_length] = 0;
    if (response_length < max_name_length)
	_ascii2cpy(name, (char*)response);
    return ERROR_SUCCESS;
}

static DWORD sp_open_folder(TFKCHDImgContext* ctx, TCHAR* folder, size_t folder_size)
{
    BYTE  apdu[256];
    BYTE  response[256 + 2];
    char containername[MAX_APDU_LEN];
    size_t out_len;
    DWORD code = ERROR_FILE_NOT_FOUND;
    WORD id;

    if (!folder)
	return sp_sel_appl(ctx);

    out_len = 256;
    if (folder_size > MAX_APDU_LEN - 1)
	return (DWORD)SCARD_E_CARD_UNSUPPORTED;

    _2asciicpy((char*)containername, folder);
    id = SP_CONTAINER_BASE;
    for (id = SP_CONTAINER_BASE; id < SP_CONTAINER_BASE + FKCHDIMG_MAX_CONTAINERS; ++id) {
	out_len = 256;
	apdu[0] = 0x80;
	apdu[1] = 0xa4;
	apdu[2] = 0x00;
	apdu[3] = 0x0C;


	apdu[5] = id >> 8;
	apdu[6] = id & 0xFF;
	code = APDU_sp(ctx, apdu, apdu + 5, 2, response, &out_len, 0);
	if (code) {
	    if (id == SP_CONTAINER_BASE && code == CPR_ERR_RDR_NEED_OPEN_FOLDER) {
		code = CPR_ERR_RDR_NEED_APPLET;
		return code;
	    }

	    if (code == CPR_ERR_RDR_NEED_OPEN_FOLDER)
		code = (DWORD)ERROR_FILE_NOT_FOUND;

	    if (code == CPR_ERR_RDR_NEED_APPLET) // нет записи в DF
		continue;
	    return code;
	}

	if ((memcmp(response, containername, folder_size) == 0) && (folder_size == out_len)) {
	    code = ERROR_SUCCESS;
	    break;
	}
    }

    return code;
}

static DWORD sp_create_folder(TFKCHDImgContext* ctx, TCHAR* folder, size_t folder_size)
{
    BYTE  apdu[256];
    BYTE  response[256 + 2];
    char containername[256];
    size_t out_len;
    DWORD code;
    WORD id;

    if (folder_size > MAX_APDU_LEN - 1)
	return (DWORD)SCARD_E_CARD_UNSUPPORTED;
    out_len = 256;
    id = SP_CONTAINER_BASE;

    for (id = SP_CONTAINER_BASE; id < SP_CONTAINER_BASE + FKCHDIMG_MAX_CONTAINERS; ++id) {
	out_len = 256;
	apdu[0] = 0x80;
	apdu[1] = 0xa4;
	apdu[2] = 0x00;
	apdu[3] = 0x0C;

	apdu[5] = id >> 8;
	apdu[6] = id & 0xFF;
	code = APDU_sp(ctx, apdu, apdu + 5, 2, response, &out_len, 0);
	if (code) {
	    if (code == CPR_ERR_RDR_NEED_OPEN_FOLDER)
		code = (DWORD)NTE_TOKEN_KEYSET_STORAGE_FULL;

	    if (code == CPR_ERR_RDR_NEED_APPLET)  // нет записи в DF - можем писать сюда
		break;
	    return code;
	}
    }

    apdu[0] = 0x80;
    apdu[1] = 0xda;
    apdu[2] = 0x00;
    apdu[3] = TAG_CONTAINER_NAME;
    _2asciicpy((char*)containername, folder);

    code = APDU_sp(ctx, apdu, (BYTE*)containername, folder_size, response, &out_len, 1);
    if ((DWORD)NTE_BAD_DATA == code)
	code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    if (code)
	return code;

    return code;
}

static const size_t SP_MAX_CONTNAME_LEN = 97;
static DWORD folder_open_sp(TSupSysContext * context, TSupSysInfo * info)
{
    TReaderInfoFolderOpen *inf = (TReaderInfoFolderOpen*)info;
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    if (inf->name.length > SP_MAX_CONTNAME_LEN)
	return (DWORD)SCARD_E_CARD_UNSUPPORTED;
    if (inf->mode.o_create)
	return sp_create_folder(ctx, inf->name.text, inf->name.length);
    return sp_open_folder(ctx, inf->name.text, inf->name.length);
}

static DWORD first_step_2012_sp(TFKCHDImgContext* ctx, TReaderInfoAuthChallenge* chal)
{
    BYTE apdu[256];
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;
    DWORD code;
    size_t auth_order_length = 0;

    apdu[0] = 0x80;
    apdu[1] = 0x84;
    apdu[2] = 0x01;
    apdu[3] = 0x00;

    if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT) {
	apdu[3] = 0x01;
	auth_order_length = GetLengthByAlgid(ctx->current_root_sespake_algid);
    }
    else if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK) {
	apdu[3] = 0x02;
	auth_order_length = GetLengthByAlgid(ctx->current_puk_sespake_algid);
    }
    else
	return (DWORD)ERROR_INVALID_PARAMETER;


    apdu_len = 5;
    memcpy(apdu + apdu_len, (BYTE*)&chal->transaction_id, sizeof(TRdrFkcTrID));
    apdu_len += sizeof(TRdrFkcTrID);
    memcpy(apdu + apdu_len, chal->to_FKC.first.u1->x, auth_order_length);
    apdu_len += auth_order_length;
    memcpy(apdu + apdu_len, chal->to_FKC.first.u1->y, auth_order_length);
    apdu_len += auth_order_length;

    code = APDU_sp(ctx, apdu, apdu + 5, apdu_len - 5, response, &out_len, 0);
    if (code)
	return code;
    memcpy(chal->to_CSP.first.u2->x, response, auth_order_length);
    memcpy(chal->to_CSP.first.u2->y, response + auth_order_length, auth_order_length);
    return 0;
}

static DWORD second_step_2012_sp(TFKCHDImgContext* ctx, TReaderInfoAuthChallenge* chal)
{
    BYTE apdu[256];
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;
    DWORD code;

    apdu[0] = 0x80;
    apdu[1] = 0x84;
    apdu[2] = 0x02;
    apdu[3] = 0x00;

    if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT) {
	apdu[3] = 0x01;
    }
    else if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK) {
	apdu[3] = 0x02;
    }
    apdu_len = 5;
    memcpy(apdu + PCSC_DATA_NUM, &chal->transaction_id, sizeof(TRdrFkcTrID));
    apdu_len += sizeof(TRdrFkcTrID);
    memcpy(apdu + apdu_len, chal->to_FKC.second_12.hmacA, RDR_FKC_COORD_SIZE_256);
    apdu_len += RDR_FKC_COORD_SIZE_256;
    apdu[4] = (BYTE)apdu_len - 5;
    code = APDU_sp(ctx, apdu, apdu + 5, apdu_len - 5, chal->to_CSP.second_12.hmacB, &out_len, 0);
    if (code)
	return code;
    return 0;
}

static DWORD folder_clear_sp(TSupSysContext* context, TSupSysInfo* info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;

    BYTE apdu[256] = {0x00, DELETE_INS, DELETE_FOLDER_P1};
    BYTE response[256] = {0};
    size_t out_len = 256;
    DWORD code;
    UNUSED(info);

    apdu[0] = 0x80;
    apdu[1] = 0x8A;
    apdu[2] = 0x00;
    apdu[3] = 0x00;
    apdu[4] = 0x00;
    code = APDU_sp(ctx, apdu, NULL, 0, response, &out_len, 1);
    return code;
}

static DWORD sp_open_file(TFKCHDImgContext *ctx, SHORT file_id)
{
    DWORD i;
    DWORD code;
    BYTE* V;
    size_t L;
    BYTE apdu[256] = {0x00, SELECT_INS, 0x00, 0x00};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = 5;
    WORD real_length;

    apdu[4] = 2;
    apdu_len += 2;
    apdu[5] = ((file_id & 0xFF00) >> 8);
    apdu[6] = (file_id & 0x00FF);

    code = APDU_sp(ctx, apdu, apdu + 5, 2, response, &out_len, 0);
    if (code)
	return code;

    if (out_len < 3)
	return (DWORD)NTE_FAIL;

    if (0 == (V = getTLV(0x82, response + 2, out_len - 2, &L))) // Тип заданного файла
	return (DWORD)NTE_FAIL;
    if (V[0] == 0x11) {
	ctx->file_length = 0x20;
	return (DWORD)ERROR_SUCCESS;
    }

    if (0 == (V = getTLV(0x80, response + 2, out_len - 2, &L))) // Размер заданного файла
	return  (DWORD)NTE_FAIL;


    real_length = 0;
    for (i = 0; i < L; i++)
	real_length = ((real_length << 8) | V[i]);
    ctx->file_length = real_length;

    return (DWORD)ERROR_SUCCESS;
}

static DWORD open_sp(TSupSysContext* context, TSupSysInfo* info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    TReaderInfoOpen* inf = (TReaderInfoOpen*)info;
    DWORD code;
    SUPSYS_PRE(inf->mode_bits >= READER_MODEFLAG_BITS);
    SUPSYS_PRE(inf->name.length);
    SUPSYS_PRE_STRING_PTRS(inf->name.text, inf->name.length);


    if (!_tcscmp(inf->name.text, _TEXT("header.key")))
	code = sp_open_file(ctx, ID_FILE_CONT_INF);
    else if (!_tcscmp(inf->name.text, _TEXT("def.key")))
	code = sp_open_file(ctx, ID_FILE_DEF_CONTAINER);
    else
	code = (DWORD)ERROR_INVALID_PARAMETER;
    return code;
}

static DWORD clear_tries_sp(TSupSysContext* context, TSupSysInfo * info)
{
    TRdrLoginInfoType auth_type = *(TRdrLoginInfoType*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    BYTE apdu[256] = {0x00, CLEAR_TRIES_INS};

    BYTE apdu_param[1] = {0x30};

    if ((auth_type & AUTH_TYPE_TYPE_MASK) != AUTH_TYPE_TYPE_ROOT)
	return (DWORD)ERROR_INVALID_PARAMETER;

    apdu[0] = 0x80;
    apdu[1] = 0x2C;
    apdu[2] = 0x00;
    apdu[3] = 0x00;

    return APDU_sp(ctx, apdu, apdu_param, 1, NULL, NULL, 1);
}

static DWORD read_sp(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoRead *inf = (TReaderInfoRead*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_WRITE_PTRS(inf->info.info, inf->info.length);
    SUPSYS_PRE(inf->from <= 0x7fff);

    BYTE apdu[261] = {0x00,  READ_INS};
    size_t out_len = 256;
    DWORD code;
    BYTE length = 200;
    size_t from;

    apdu[PCSC_P1_NUM] = (inf->from >> 8) & 0xFF;
    apdu[PCSC_P2_NUM] = inf->from & 0xFF;

    if (inf->info.length < length)
	length = (BYTE)inf->info.length;
    apdu[PCSC_LC_NUM] = (BYTE)length;

    from = inf->from;
    from += 2;
    apdu[PCSC_P1_NUM] = (from >> 8) & 0xFF;
    apdu[PCSC_P2_NUM] = from & 0xFF;
    code = APDU_sp(ctx, apdu, NULL, 0, inf->info.info, &out_len, 0);

    if (code)
	return code;

    inf->info.length -= out_len;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD write_sp(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoWrite *inf = (TReaderInfoWrite*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE(inf->from <= LONG_MAX);
    SUPSYS_PRE(inf->info.length <= LONG_MAX);
    SUPSYS_PRE_READ_PTRS(inf->info.info, inf->info.length);

    BYTE apdu[256] = {0x00,  WRITE_INS};
    size_t out_len = 256;
    BYTE response[256] = {0};
    DWORD code;
    size_t written;
    BYTE length = 200;
    size_t from;

    apdu[PCSC_P1_NUM] = (inf->from >> 8) & 0xFF;
    apdu[PCSC_P2_NUM] = inf->from & 0xFF;

    if (inf->info.length < length)
	length = (BYTE)inf->info.length;

    // Проверим длину файла, фактически, наличие файла
    apdu[1] = 0xD6;
    from = inf->from;
    from += 2;
    apdu[PCSC_P1_NUM] = (from >> 8) & 0xFF;
    apdu[PCSC_P2_NUM] = from & 0xFF;
    code = APDU_sp(ctx, apdu, inf->info.info, length, response, &out_len, 1);

    if (code)
	return code;
    written = length;
    inf->info.length -= written;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD chsize_sp(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoChSize *inf = (TReaderInfoChSize*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    DWORD code;
    size_t out_len = 256;
    BYTE response[256] = {0};
    BYTE apdu[256] = {0x00, 0xD6, 0x00, 0x00};
    size_t apdu_len = 5;

    apdu[4] = 2;
    apdu[5] = ((*inf) >> 8) & 0xFF;
    apdu[6] = *inf & 0xFF;
    apdu_len += 2;
    code = APDU_sp(ctx, apdu, apdu + 5, 2, response, &out_len, 1);
    if (code)
	return code;
    ctx->file_length = *inf;
    return 0;
}

static DWORD new_key_sp(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderFkcKeyGen *inf = (TReaderFkcKeyGen*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    BYTE apdu[256 + 5] = {0x00,  GENERATE_KEY_INS};
    BYTE response[256 + 2] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code;
    size_t coord_len;

    if (!inf->add_random_data || (inf->random_data_length < RDR_FKC_ORDER_SIZE_256))
	return (DWORD)NTE_FAIL;

    // В данных передаётся случайное число длиной 32 байта, которое инициализирует внутреннее состояние ПДСЧ карты  
    apdu[0] = 0x80;
    apdu[1] = 0x46;
    apdu[2] = 0x00;
    apdu[3] = (BYTE)inf->group_id;

    apdu[5] = 0xa6;
    apdu[6] = RDR_FKC_ORDER_SIZE_256 + 2;
    apdu[7] = 0x94;
    apdu[8] = RDR_FKC_ORDER_SIZE_256;
    memcpy(apdu + 9, inf->add_random_data, RDR_FKC_ORDER_SIZE_256);

    out_len = MAX_APDU_LEN;
    apdu_len = 36;
    code = APDU_sp(ctx, apdu, apdu + 5, apdu_len, response, &out_len, 1);
    support_zero_memory(apdu + 5, apdu_len);
    if (code) {
	return code;
    }
    coord_len = get_coord_length_by_algid(inf->group_id);
    memcpy(inf->public_key->x, response, coord_len);
    memcpy(inf->public_key->y, response + coord_len, coord_len);
    inf->index = response[out_len - 1];
    return (DWORD)ERROR_SUCCESS;
}

static DWORD key_set_sp(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderFkcKeySet *inf = (TReaderFkcKeySet*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    BYTE apdu[256] = {0x00,  CHANGE_REF_DATA_INS, CHANGE_REF_DATA_P1, CHANGE_REF_DATA_PRIV_KEY_P2};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code;

    apdu[0] = 0x80;
    apdu[1] = 0x8E;
    apdu[2] = 0x00;
    apdu[3] = (BYTE)inf->group_id;
    apdu[4] = (BYTE)inf->key_length;
    apdu_len = 5;
    memcpy_rev(apdu + apdu_len, inf->dfkc, inf->key_length);
    apdu_len += inf->key_length;

    out_len = 256;

    if (inf->step == TSetKeyStep_first) {
	code = sp_open_file(ctx, ID_KEY_PAIR);
	if (code)
	    return code;

	apdu[2] = 0x01;
    }
    else {
	apdu[2] = 0x02;
    }
    code = APDU_sp(ctx, apdu, apdu + 5, apdu_len - 5, response, &out_len, 1);

    if (code) {
	return code;
    }
    if (inf->step == TSetKeyStep_second) {
	inf->index = response[out_len - 1];
	apdu[0] = 0x00;
	apdu[1] = 0x46;
	apdu[2] = 0x01;
	apdu[3] = 0x00;
	apdu[4] = 0x00;
	out_len = 256;
	apdu_len = 5;
	code = APDU_sp(ctx, apdu, NULL, 0, response, &out_len, 1);
	if (code)
	    return code;
	if (memcmp(inf->public_key->x, response, out_len / 2) != 0)
	    return ERROR_INVALID_PARAMETER;
	if (memcmp(inf->public_key->y, response + out_len / 2, out_len / 2) != 0)
	    return ERROR_INVALID_PARAMETER;
    }
    return (DWORD)ERROR_SUCCESS;
}

static DWORD signature_sp(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcSignInfo * inf = (TReaderFkcSignInfo *)info;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcSignInfo);
    BYTE apdu[256 + 2];
    BYTE response[256 + 2] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code;


    apdu[apdu_len++] = (BYTE)inf->index;
    memcpy(apdu + apdu_len, inf->Simple_Sign.e, inf->Simple_Sign.e_length);
    apdu_len += inf->Simple_Sign.e_length;
    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;

    apdu[0] = 0x80;
    apdu[1] = 0x2A;
    apdu[2] = (BYTE)inf->index;
    apdu[3] = 0x00;
    apdu[4] = (BYTE)inf->Simple_Sign.e_length;
    apdu_len = 5;


    memcpy_rev(apdu + apdu_len, inf->Simple_Sign.e, inf->Simple_Sign.e_length);
    apdu_len += inf->Simple_Sign.e_length;

    code = APDU_sp(ctx, apdu, apdu + 5, apdu_len - 5, response, &out_len, 1);
    if (code)
	return code;
    // Переведем подпись в BigEndian    
    memcpy_rev(inf->Simple_Sign.r, response, inf->Simple_Sign.e_length);
    inf->Simple_Sign.r_length = inf->Simple_Sign.e_length;
    memcpy_rev(inf->Simple_Sign.s, response + inf->Simple_Sign.e_length, inf->Simple_Sign.e_length);
    inf->Simple_Sign.s_length = inf->Simple_Sign.e_length;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD dh_2012_sp(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderAgreeInfo * inf = (TReaderAgreeInfo *)info;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    BYTE apdu[256 + 5] = {0x00,  PERF_SEC_OPER_INS, PERF_SEC_OPER_DH_P1, (PERF_SEC_OPER_DH_P2 | PERF_SEC_OPER_DH_P2_2012)};
    size_t out_len = SECRET_KEY_LEN;
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code;


    apdu[0] = 0x80;
    apdu[1] = 0x82;
    apdu[2] = (BYTE)inf->to_FKC.index;
    apdu[3] = 0x00;

    apdu[4] = 0xff;
    apdu_len = 5;
    memcpy_rev(apdu + apdu_len, inf->to_FKC.ukm, inf->to_FKC.ukm_length);
    apdu_len += inf->to_FKC.ukm_length;

    memcpy(apdu + apdu_len, inf->to_FKC.Qb->x, inf->to_FKC.Qb_coord_size);
    apdu_len += inf->to_FKC.Qb_coord_size;
    memcpy(apdu + apdu_len, inf->to_FKC.Qb->y, inf->to_FKC.Qb_coord_size);
    apdu_len += inf->to_FKC.Qb_coord_size;
    memcpy(apdu + apdu_len, inf->to_FKC.mask, inf->to_FKC.mask_length);
    apdu_len += inf->to_FKC.mask_length;

    apdu[4] = (BYTE)apdu_len - 5;

    // получим маскированное значение ключа
    code = APDU_sp(ctx, apdu, apdu + 5, apdu_len - 5, inf->to_CSP.key, &out_len, 1);
    return code;
}

static DWORD sp_logout(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;

    UNUSED(info);
    BYTE apdu[256] = {0x80, 0x88, 0x00, 0x00, 0x00};

    return APDU_sp(ctx, apdu, NULL, 0, NULL, NULL, 0);
}

static DWORD info_folder_enum_open_smartpark(TSupSysContext *context, TSupSysInfo *info)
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
	code = sp_get_next_cont(ctx, &id, tmp, RDR_FOLDER_NAME_MAX_SIZE);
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

static DWORD close_sp(TSupSysContext* context, TSupSysInfo* info)
{
    UNUSED(context);
    UNUSED(info);
    return (DWORD)ERROR_SUCCESS;
}

static DWORD spfkc_info_name(TSupSysContext * context, TSupSysInfo* info) {
    const TCHAR * name = _TEXT("SmartPark FKC");
    UNUSED(context);
    return common_info_name(name, info);
}

static DWORD spfkc_info_nickname(TSupSysContext *context, TSupSysInfo *info)
{
    TSupSysInfoNickname *inf = (TSupSysInfoNickname*)info;
    UNUSED(context);

    _tcscpy(inf->nickname, spfkc_nickname);
    return ERROR_SUCCESS;
}

static DWORD sespake_auth_challenge_sp(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderInfoAuthChallenge * chal = (TReaderInfoAuthChallenge *)info;
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    DWORD code = (DWORD)ERROR_BAD_ARGUMENTS;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    switch (chal->challenge_class) {
	case TRECc_first:
	    code = first_step_2012_sp(ctx, chal);
	    break;
	case TRECc_second:
	    code = second_step_2012_sp(ctx, chal);
	    break;
	default:
	    code = (DWORD)ERROR_BAD_ARGUMENTS;
	    break;
    }
    return code;
}

static DWORD unlink_sp(TSupSysContext* context, TSupSysInfo * info)
{
    UNUSED(context);
    UNUSED(info);
    return(DWORD)ERROR_SUCCESS;
}

static DWORD connect_carrier_sp(TSupSysContext* context, TSupSysInfo * info)
{
    return common_fkc_connect_carrier(context, info, 1);
}
/*
* \ingroup hdimage_internal
* \brief Массив интерфейсных функций считывателя с номерами.
* \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #hdimage_funs
*/
static const TSupSysFunctionTableItem spfkc_funcs[] =
{
    { SUPSYS_FUN_NICKNAME, spfkc_info_nickname },
    { SUPSYS_FUN_NAME, spfkc_info_name },
#ifdef _WIN32
    { SUPSYS_FUN_INSTANCE, common_fkc_info_instance },
#endif //_WIN32
    { SUPSYS_FUN_CONTEXT_DUP, common_fkc_context_dup },
    { SUPSYS_FUN_CONTEXT_FREE, common_fkc_context_free },
#ifdef _WIN32
    { SUPSYS_FUN_IDS_BLOCK, spfkc_info_ids },
#endif //_WIN32
    { SUPSYS_FUN_FLAGS, common_fkc_info_flags},
    { SUPSYS_FUN_VERSIONSUPPORT, info_versionsupport },
#ifdef _WIN32
    { SUPSYSW_FUN_WIZARD_INIT, spfkc_prop_init },
#endif //_WIN32
    { SUPSYS_FUN_REGISTER, common_fkc_register },
    { SUPSYS_FUN_UNREGISTER, common_fkc_unregister },

    { READER_FUN_GET_PARAM, get_param_sp },
    { READER_FUN_AUTH_INFO, get_auth_info_sp },
    { READER_FUN_SET_APP, select_applet_sp },
    { READER_FUN_PASSWORD_TYPE, get_password_type_sp },
    { READER_FUN_ALGID_INFO, get_algid_info_sp },
    { READER_FUN_SET_AUTH_INFO, set_auth_info_sp },
    { READER_FUN_SET_SM_STATE, common_fkc_set_sm_state },

    { RSCARD_FUN_CONNECT_CARRIER, connect_carrier_sp },
    { READER_FUN_UNIQUE_GET, get_unique_sp },
    { READER_FUN_FOLDER_ENUM_OPEN, info_folder_enum_open_smartpark },
    { READER_FUN_FOLDER_ENUM_NEXT, common_fkc_info_folder_enum_next },
    { READER_FUN_FOLDER_ENUM_CLOSE, common_fkc_info_folder_enum_close },
    { READER_FUN_FOLDER_OPEN, folder_open_sp },
    { READER_FUN_FOLDER_CLOSE, common_fkc_folder_close },

    { READER_FUN_LOGOUT, sp_logout },
    { READER_FUN_AUTH_CHALLENGE, sespake_auth_challenge_sp },

    { READER_FUN_FOLDER_CLEAR, folder_clear_sp },
    { READER_FUN_OPEN, open_sp },
    { READER_FUN_CLOSE, close_sp },
    { READER_FUN_UNLINK, unlink_sp },
    { READER_FUN_CLEAR_TRIES, clear_tries_sp },

    { READER_FUN_READ, read_sp },
    { READER_FUN_WRITE, write_sp },
    { READER_FUN_CHSIZE, chsize_sp },
    { READER_FUN_LENGTH, common_fkc_length },
    { READER_FUN_KEY_GEN, new_key_sp },
    { READER_FUN_KEY_SET, key_set_sp },
    { READER_FUN_SIGNATURE, signature_sp },
    { READER_FUN_AGREEMENT_FULL, dh_2012_sp },
};

/*!
* \ingroup hdimage_internal
* \brief Точка входа в считыватель.
* \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #hdimage_funs
*/
static const TSupSysFunctionTable smartparkfkc_table =
{
    sizeof(spfkc_funcs) / sizeof(TSupSysFunctionTableItem),
    spfkc_funcs
};

/*!
* \ingroup hdimage_external
* \brief Функция возвращающая точку входа в считыватель.
* \sa #rdr_register_all, #TSupSysExportFunction
* \return Указатель на точку входа в считыватель.
* \internal возвращается указатель на #hdimage_table
*/
const TSupSysEHandle *
smartparkfkc_media_get_table(
    void)
{
    return (const TSupSysEHandle*)&smartparkfkc_table;
}
