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
* \version $Revision: 192194 $
* \date $Date:: 2019-04-16 13:04:37 +0300#$
* \author $Author: frolov $
* \brief Функция открытия контекста поиска следующей папки.
*/

#include "fkchdimgprj.h"
#include "fkccommon.h"
#include "reader.kit/rdr_ver.h"
#include "reader.kit/scard_reg.h"

#define GEMALTO_UNIQUE_NUM_LEN 8
#define GEMALTO_FULL_UNIQUE_LENGTH 23

#define NXP 0
#define GEMALTO 1

static const TCHAR* gemfkc_nickname = _TEXT("gemfkc");
static const TCHAR* nxpfkc_nickname = _TEXT("nxpfkc");

// apdu - полностью сформированная APDU-команда (CLA|INS|P1|P2|[Lc]|[Data]|[Le])
// apdu_length - длина сформированной APDU-команды
// response - буфер под возвращаемые данные (без статус-слова). Может быть NULL, если данные не нужны. 
// response_length[in/out] - длина буфера response / длина полученных данных 
// Команда занимается пересылкой "сырой" APDU-команды и разбором SW1/SW2. 
// Если команда вернулся 0x6Cxx/0x61xx
static DWORD APDU_gemalto(TFKCHDImgContext * ctx, BOOL isSM, const BYTE * apdu, const BYTE * apdu_in, size_t apdu_in_length, BYTE * response, size_t * response_length)
{
    size_t out_length = response_length ? *response_length : 0;
    if (isSM && !ctx->isSM) {
	if (!ctx->auth_inited.puk && !ctx->auth_inited.root)
	    return (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS;
	else if (!ctx->auth_inited.puk)
	    return (DWORD)CPR_ERR_RDR_CHANGE_PUK;
	else if (!ctx->auth_inited.root)
	    return (DWORD)CPR_ERR_RDR_CHANGE_ROOT;
	return (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
    }

    DWORD code = ctx->simple_apdu(
	ctx->reader, isSM, get_fkc_error,
	apdu,
	apdu_in, apdu_in_length,
	response, response_length,
	NULL);
    if (code)
	return code;
    if (response_length && (*response_length != out_length) && (out_length != MAX_APDU_LEN))
	return (DWORD)SCARD_E_UNKNOWN_CARD;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD get_current_sespake_counters_gemalto(TFKCHDImgContext * ctx, TReaderInfoGetParam * inf)
{
    DWORD code;
    BYTE apdu_header[] = { 0x00, GET_DATA_INS, GET_DATA_P1, TCEP_sespake_counters };
    size_t out_len = sizeof(inf->info.sespake_counters.counters);
    if ((inf->info.sespake_counters.auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	apdu_header[PCSC_P2_NUM] |= GET_PARAM_AUTH_ROOT;
    else if ((inf->info.sespake_counters.auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	apdu_header[PCSC_P2_NUM] |= GET_PARAM_AUTH_PUK;
    //TODO: host to be for counters
    code = APDU_gemalto(ctx, FALSE, apdu_header, NULL, 0, (BYTE*)inf->info.sespake_counters.counters, &out_len);
    if (code)
	return code;
    return 0;
}

#define DEF_ROOT_FLAG 0x01
#define DEF_PUK_FLAG 0x02

static DWORD get_gemalto_auth_types(TFKCHDImgContext * ctx, unsigned int * auth_types) {
    BYTE apdu_header[] = { 0x00, GET_DATA_INS, GET_DATA_P1, (BYTE)TCEP_auth_types };
    BYTE apdu_out[0x02];
    size_t out_len = sizeof(apdu_out);
    DWORD code;
    short res;

    code = APDU_gemalto(ctx, FALSE, apdu_header, NULL, 0, apdu_out, &out_len);
    if (code)
	return code;
    
    *auth_types =
	AUTH_FLAG_TYPE_ROOT |
	AUTH_FLAG_TYPE_ROOT_CONT |
	AUTH_FLAG_TYPE_PUK |
	AUTH_FLAG_TYPE_CAN_CHANGE_AUTH |
	AUTH_FLAG_TYPE_AUTO_FORMAT;

    res = (((short)apdu_out[0]) << 8) | apdu_out[1];

    if (res & DEF_ROOT_FLAG) {
	ctx->auth_inited.root = 0;
	*auth_types |= AUTH_FLAG_TYPE_IS_DEF_ROOT;
    }
    else {
	ctx->auth_inited.root = 1;
    }
    if (res & DEF_PUK_FLAG) {
	ctx->auth_inited.puk = 0;
	*auth_types |= AUTH_FLAG_TYPE_IS_DEF_PUK;
    }
    else {
	ctx->auth_inited.puk = 1;
    }
    return ERROR_SUCCESS;
}

static const char * gemalto_default_password = "123456";

static DWORD get_param_gemalto(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    TReaderInfoGetParam * inf = (TReaderInfoGetParam*)info;
    DWORD code = ERROR_SUCCESS;

    switch (inf->paramID) {
	case TCEP_auth_types:
	    code = get_gemalto_auth_types(ctx, &inf->info.auth_types);
	    break;
	case TCEP_default_password_auth_type_ascii:
	{
	    DWORD auth_type = (inf->info.any_password_ascii.auth_type & AUTH_TYPE_TYPE_MASK);
	    if ((auth_type == AUTH_TYPE_TYPE_ROOT) || (auth_type == AUTH_TYPE_TYPE_PUK)) {
		const size_t gemalto_default_password_length = strlen(gemalto_default_password);
		if (inf->info.any_password_ascii.password) {
		    if (inf->info.any_password_ascii.max_length < gemalto_default_password_length)
			code = (DWORD)ERROR_MORE_DATA;
		    else
			strcpy(inf->info.any_password_ascii.password, gemalto_default_password);
		}
		inf->info.any_password_ascii.max_length = gemalto_default_password_length;
	    }
	    else {
		code = (DWORD)ERROR_INVALID_PARAMETER;
	    }
	    break;
	}
	case TCEP_fkc_crypt_flags:
	    inf->info.fkc_crypt_flags.mode = RDR_FKC_CIPHER_MODE_CNT;
	    inf->info.fkc_crypt_flags.padding = 1;
	    break;
	case TCEP_fkc_flags:
	    inf->info.fkc_flags.genKey = 1;
	    inf->info.fkc_flags.presentHash = 0;
	    inf->info.fkc_flags.SM = 1;
	    inf->info.fkc_flags.setKey = 0;
	    inf->info.fkc_flags.ableDH = 1; // TODO. 1 для тестирования
	    inf->info.fkc_flags.dh_supported_algid = 2;
	    inf->info.fkc_flags.weak_airithmetic = 1;
	    inf->info.fkc_flags.bad_rng = 1;
	    break;
	case TCEP_sespake_counters:
	    code = get_current_sespake_counters_gemalto(ctx, inf);
	    break;
	case TCEP_uni_flags:
	    inf->info.uni_flags.can_create_folder = 1;
	    inf->info.uni_flags.folders = 1;
	    inf->info.uni_flags.long_names = 1;
	    inf->info.uni_flags.functional_container = 1;
	    inf->info.uni_flags.premapped_files = 0;
	    break;
	default:
	    code = (DWORD)NTE_NOT_SUPPORTED;
    }
    return code;
}

static DWORD get_auth_info_gemalto(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAuthInfo * teke = (TReaderInfoAuthInfo *)info;
    TAuthParams12 * auth_params;
    if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	auth_params = &ctx->root_params;
    else if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	auth_params = &ctx->puk_params;
    else
	return (DWORD)ERROR_INVALID_PARAMETER;

    if (teke->info.info_sespake.flags & 1) {
	if (auth_params->params.sespake_params.AuthAlgNum == RDR_FKC_IDG_CP_UNKNOWN)
	    return (DWORD)CPR_ERR_UNCERTAINTY;
	teke->info.info_sespake.group_id = auth_params->params.sespake_params.AuthAlgNum;
    }
    if (teke->info.info_sespake.flags & 2) {
	memcpy(teke->info.info_sespake.salt, auth_params->params.sespake_params.salt, RDR_FKC_RNDM_SIZE_512);
	teke->info.info_sespake.ind = auth_params->params.sespake_params.ind;
    }
    return 0;
}

static void parse_auth_params(const BYTE * response, TAuthParams12 * auth_params) {
    size_t offset = 0;

    auth_params->params.sespake_params.AuthAlgNum = response[offset++];
    auth_params->params.sespake_params.ind = response[offset++];
    memcpy(auth_params->params.sespake_params.salt, response + offset, RDR_FKC_RNDM_SIZE_512);
    offset += RDR_FKC_RNDM_SIZE_512;

    auth_params->params.sespake_params.auth_order_length = GetLengthByAlgid(auth_params->params.sespake_params.AuthAlgNum);
}

static DWORD select_applet_common(TSupSysContext * context, TSupSysInfo * info, const BYTE* applet_name, size_t applet_name_length)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    unsigned inf = *(unsigned*)info;
    BYTE apdu_header[] = { 0x00, SELECT_INS, SELECT_APPLET_P1, 0x00 };
    BYTE response[(2 * (2 + RDR_FKC_RNDM_SIZE_512)) + 2] = { 0 };
    size_t out_len = sizeof(response);
    DWORD code;

    code = APDU_gemalto(ctx, FALSE, apdu_header, applet_name, applet_name_length, response, &out_len);
    if (code)
	return code;

    parse_auth_params(response, &ctx->root_params);
    parse_auth_params(response + 2 + RDR_FKC_RNDM_SIZE_512, &ctx->puk_params);

    ctx->applet_num = inf;

    return ERROR_SUCCESS;
}

static const BYTE gemalto_name_2012[] = { 0x43, 0x72, 0x50, 0x72, 0x6f, 0x46, 0x4b, 0x43, 0x01 };
static DWORD select_applet_gemalto(TSupSysContext * context, TSupSysInfo * info)
{
    return select_applet_common(context, info, gemalto_name_2012, sizeof(gemalto_name_2012));
}

static const BYTE nxp_name_2012[] = { 0xA0, 0x00, 0x00, 0x00, 0x03, 0x01 };
static DWORD select_applet_nxp(TSupSysContext * context, TSupSysInfo * info)
{
    return select_applet_common(context, info, nxp_name_2012, sizeof(nxp_name_2012));
}

static DWORD get_password_type_gemalto(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TRdrLoginInfoType * type = (TRdrLoginInfoType*)info;
    UNUSED(ctx);

    if ((*type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	*type = AUTH_TYPE_TYPE_ROOT | AUTH_TYPE_AUTH_SESPAKE;
    else if ((*type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	*type = AUTH_TYPE_TYPE_PUK | AUTH_TYPE_AUTH_SESPAKE;
    else
	return ERROR_INVALID_PARAMETER;
    return ERROR_SUCCESS;
}

#define CURVE_SESPAKE_COUNT 1
#define CURVE_SIGN_COUNT 5

static DWORD get_algid_info_common(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAlgIds * algids = (TReaderInfoAlgIds *)info;
    size_t curve_count = algids->forUserKey ? CURVE_SIGN_COUNT : CURVE_SESPAKE_COUNT;
    UNUSED(ctx);
    if (algids->algs == NULL) {
	algids->size = curve_count;
	return ERROR_SUCCESS;
    }
    if (algids->size < curve_count) {
	algids->size = curve_count;
	return (DWORD)ERROR_MORE_DATA;
    }
    algids->size = curve_count;
    algids->algs[0] = RDR_FKC_IDG_CP_A_PARAMSET;
    if (algids->forUserKey) {
	algids->algs[1] = RDR_FKC_IDG_CP_B_PARAMSET;
	algids->algs[2] = RDR_FKC_IDG_CP_C_PARAMSET;
	algids->algs[3] = RDR_FKC_IDG_CP_A_512_PARAMSET;
	algids->algs[4] = RDR_FKC_IDG_CP_B_512_PARAMSET;
    }
    return ERROR_SUCCESS;
}

static DWORD set_auth_info_gemalto(TSupSysContext * context, TSupSysInfo* info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAuthInfo * teke = (TReaderInfoAuthInfo*)info;
    DWORD code = ERROR_SUCCESS;
    BYTE apdu_header[] = { 0x00,  CHANGE_REF_DATA_INS, CHANGE_REF_DATA_P1, CHANGE_REF_DATA_SESPAKE_INFO_P2 };
    BYTE apdu_in[MAX_APDU_LEN];
    size_t apdu_len = 0;
    TAuthParams12 * auth_params;
    size_t auth_order_length;

    if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT) {
	auth_params = &ctx->root_params;
	apdu_header[PCSC_P2_NUM] |= CHANGE_REF_DATA_SESPAKE_ROOT_P2;
	if (!ctx->isSM)
	    return (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
    }
    else if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK) {
	auth_params = &ctx->puk_params;
	apdu_header[PCSC_P2_NUM] |= CHANGE_REF_DATA_SESPAKE_PUK_P2;
	if (!ctx->isSM)
	    return (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
    }
    else
	return (DWORD)ERROR_INVALID_PARAMETER;

    apdu_in[apdu_len++] = (BYTE)teke->info.info_sespake.group_id;
    apdu_in[apdu_len++] = teke->info.info_sespake.ind;
    memcpy(apdu_in + apdu_len, teke->info.info_sespake.salt, RDR_FKC_RNDM_SIZE_512);
    apdu_len += RDR_FKC_RNDM_SIZE_512;
    auth_order_length = GetLengthByAlgid(teke->info.info_sespake.group_id);

    memcpy(apdu_in + apdu_len, teke->info.info_sespake.Qpw->x, auth_order_length);
    apdu_len += auth_order_length;
    memcpy(apdu_in + apdu_len, teke->info.info_sespake.Qpw->y, auth_order_length);
    apdu_len += auth_order_length;

    code = APDU_gemalto(ctx, TRUE, apdu_header, apdu_in, apdu_len, NULL, NULL);
    if (code)
	return code;

    auth_params->params.sespake_params.AuthAlgNum = teke->info.info_sespake.group_id;
    memcpy(auth_params->params.sespake_params.salt, teke->info.info_sespake.salt, RDR_FKC_RNDM_SIZE_512);
    auth_params->params.sespake_params.ind = teke->info.info_sespake.ind;
    auth_params->params.sespake_params.auth_order_length = auth_order_length;
    if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	ctx->auth_inited.root = 1;
    else if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	ctx->auth_inited.puk = 1;
    return ERROR_SUCCESS;
}

static DWORD gemalto_unique_num(TFKCHDImgContext * ctx, unsigned char *unique_num)
{
    BYTE get_uni_apdu[] = { 0x00, 0xCA, 0x9F, 0x00 };
    size_t out_len = GEMALTO_UNIQUE_NUM_LEN;

    return APDU_gemalto(ctx, FALSE, get_uni_apdu, NULL, 0, unique_num, &out_len);
}

static void gemalto_unique_form(unsigned char unique_num[GEMALTO_UNIQUE_NUM_LEN], const TCHAR * unique_prefix, TCHAR * unique)
{
    _sntprintf(unique, GEMALTO_FULL_UNIQUE_LENGTH + 1, unique_prefix, unique_num[0], unique_num[1],
	unique_num[2], unique_num[3], unique_num[4], unique_num[5],
	unique_num[6], unique_num[7]);
}

static DWORD get_unique_common(TSupSysContext *context, TSupSysInfo* info, const TCHAR * unique_prefix)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    TSupSysInfoText * inf = (TSupSysInfoText*)info;
    if (!inf->text) {
	inf->length = GEMALTO_FULL_UNIQUE_LENGTH;
	return ERROR_SUCCESS;
    }
    if (inf->length < GEMALTO_FULL_UNIQUE_LENGTH) {
	inf->length = GEMALTO_FULL_UNIQUE_LENGTH;
	return (DWORD)ERROR_MORE_DATA;
    }
    else {
	TCHAR * unique = inf->text;
	unsigned char unique_num[GEMALTO_UNIQUE_NUM_LEN] = { 0 };
	DWORD err = gemalto_unique_num(ctx, unique_num);
	if (err)
	    return err;
	gemalto_unique_form(unique_num, unique_prefix, unique);
	return (DWORD)ERROR_SUCCESS;
    }
}

static const TCHAR GEMALTO_UNIQUE_PREFIX[] = _TEXT("GEMFKC_%02X%02X%02X%02X%02X%02X%02X%02X");
static DWORD get_unique_gemalto(TSupSysContext *context, TSupSysInfo* info)
{
    return get_unique_common(context, info, GEMALTO_UNIQUE_PREFIX);
}

static const TCHAR NXP_UNIQUE_PREFIX[] = _TEXT("NXPFKC_%02X%02X%02X%02X%02X%02X%02X%02X");
static DWORD get_unique_nxp(TSupSysContext *context, TSupSysInfo* info)
{
    return get_unique_common(context, info, NXP_UNIQUE_PREFIX);
}

static DWORD gemalto_get_next_cont(TFKCHDImgContext *ctx, BOOL isFirst, TCHAR* name, size_t max_name_length)
{
    DWORD code;
    BYTE apdu_header[] = { 0x00, SELECT_INS, SELECT_ENUM_P1, 0x00 };

    BYTE response[MAX_APDU_LEN];
    size_t response_length = MAX_APDU_LEN;

    apdu_header[PCSC_P2_NUM] = isFirst ? SELECT_ENUM_OPEN_P2 : SELECT_ENUM_NEXT_P2;

    code = APDU_gemalto(ctx, FALSE, apdu_header, NULL, 0, response, &response_length);
    if (code)
	return code;
    if ((response_length >= MAX_APDU_LEN) || (response_length > max_name_length))
	return (DWORD)SCARD_E_UNKNOWN_CARD;
    response[response_length] = 0x00;
    _ascii2cpy(name, (const char*)response);
    return ERROR_SUCCESS;
}

static DWORD open_folder(TFKCHDImgContext *ctx, TCHAR * folder, size_t folder_size)
{
    BYTE apdu_header[] = { 0x00, SELECT_INS, SELECT_FOLDER_P1, 0x00 };
    BYTE apdu_in[MAX_APDU_LEN];
    size_t apdu_len;
    DWORD code;

    if (!folder || (folder_size == 0))
	return ERROR_SUCCESS;
    if (folder_size > MAX_APDU_LEN - 1)
	return (DWORD)SCARD_E_CARD_UNSUPPORTED;

    _2asciicpy((char*)apdu_in, folder);
    apdu_len = (folder_size + 1);

    code = APDU_gemalto(ctx, FALSE, apdu_header, apdu_in, apdu_len, NULL, NULL);
    if ((DWORD)NTE_BAD_DATA == code)
	code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    if (code)
	return code;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD create_folder(TFKCHDImgContext *ctx, TCHAR * folder, size_t folder_size)
{
    DWORD code;
    BYTE apdu_header[] = { 0x00, CREATE_INS, 0x00, 0x00 };
    BYTE apdu_in[MAX_APDU_LEN];
    size_t apdu_len;

    if (folder_size > MAX_APDU_LEN - 1)
	return (DWORD)SCARD_E_CARD_UNSUPPORTED;

    _2asciicpy((char*)apdu_in, folder);
    apdu_len = (folder_size + 1);

    code = APDU_gemalto(ctx, TRUE, apdu_header, apdu_in, apdu_len, NULL, NULL);
    if ((DWORD)NTE_BAD_DATA == code || (DWORD)NTE_FAIL == code)//NTE_FAIL возвращает карта, NTE_BAD_DATA возвращает pcsc_secure
	code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    if (code)
	return code;

    return (DWORD)ERROR_SUCCESS;
}

static DWORD folder_open_gemalto(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoFolderOpen *inf = (TReaderInfoFolderOpen*)info;
    if (inf->mode.o_create) {
	DWORD code = create_folder(ctx, inf->name.text, inf->name.length);
	if (code)
	    return code;
    }
    return open_folder(ctx, inf->name.text, inf->name.length);
}

static DWORD get_default_gemalto(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TSupSysInfoText * name = (TSupSysInfoText*)info;
    const BYTE apdu_header[] = { 0x00, GET_DATA_INS, GET_DATA_P1, GET_DATA_DEFAULT_FOLDER_P2 };
    BYTE response[MAX_APDU_LEN] = { 0 };
    size_t out_len = sizeof(response);
    DWORD err;

    if (!name->text) {
	name->length = MAX_CONTAINER_NAME_LEN;
	return ERROR_SUCCESS;
    }

    err = APDU_gemalto(ctx, FALSE, apdu_header, NULL, 0, response, &out_len);
    if (err)
	return err;
    if (out_len == 0)
	return (DWORD)ERROR_NOT_SUPPORTED;
    if (out_len > name->length || out_len >= MAX_APDU_LEN)
	return (DWORD)SCARD_E_UNKNOWN_CARD;

    response[out_len] = 0x00;
    _ascii2cpy(name->text, (char*)response);
    name->length = out_len;
    return ERROR_SUCCESS;
}

static DWORD set_default_gemalto(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    TSupSysInfoText* name = (TSupSysInfoText*)info;

    BYTE apdu_header[] = { 0x00, PUT_DATA_INS, PUT_DATA_P1, PUT_DATA_DEFAULT_P2 };
    BYTE apdu_in[MAX_APDU_LEN];

    _2asciicpy((char*)apdu_in, name->text);
    return APDU_gemalto(ctx, TRUE, apdu_header, apdu_in, name->length + 1, NULL, NULL);
}

#define ADDITIONAL_POINT_LEN_NXP 0
#define ADDITIONAL_POINT_LEN_GEMALTO 1
#define GET_ADD_LEN(x) ((x) ? ADDITIONAL_POINT_LEN_GEMALTO : ADDITIONAL_POINT_LEN_NXP)
static DWORD first_step_2012_common(TFKCHDImgContext * ctx, TReaderInfoAuthChallenge * chal, BOOL isGemalto)
{
    BYTE apdu_header[] = { 0x00, SESPAKE_INS, SESPAKE_P1_2012 | SESPAKE_P1_STEP_ID_1, SESPAKE_P2_NEW_TRID };
    BYTE response[256] = { 0 };
    size_t out_len;
    DWORD code;
    TAuthParams12 * auth_params;
    BYTE apdu_in[MAX_APDU_LEN];
    size_t apdu_len = 0;
    size_t add_len = GET_ADD_LEN(isGemalto);

    if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT) {
	auth_params = &ctx->root_params;
	apdu_header[PCSC_P1_NUM] |= SESPAKE_P1_ROOT;
    }
    else if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK) {
	auth_params = &ctx->puk_params;
	apdu_header[PCSC_P1_NUM] |= SESPAKE_P1_PUK;
    }
    else
	return (DWORD)ERROR_INVALID_PARAMETER;

    memcpy(apdu_in + apdu_len, (BYTE*)&chal->transaction_id, sizeof(TRdrFkcTrID));
    apdu_len += sizeof(TRdrFkcTrID);
    memcpy(apdu_in + apdu_len, chal->to_FKC.first.u1->x, auth_params->params.sespake_params.auth_order_length);
    apdu_len += auth_params->params.sespake_params.auth_order_length;
    memcpy(apdu_in + apdu_len, chal->to_FKC.first.u1->y, auth_params->params.sespake_params.auth_order_length);
    apdu_len += auth_params->params.sespake_params.auth_order_length;

    out_len = 2 * auth_params->params.sespake_params.auth_order_length + add_len;
    code = APDU_gemalto(ctx, FALSE, apdu_header, apdu_in, apdu_len, response, &out_len);
    if (code)
	return code;

    memcpy(chal->to_CSP.first.u2->x, response + add_len, auth_params->params.sespake_params.auth_order_length);
    memcpy(chal->to_CSP.first.u2->y, response + add_len + auth_params->params.sespake_params.auth_order_length, auth_params->params.sespake_params.auth_order_length);

    return ERROR_SUCCESS;
}

static DWORD second_step_2012_gemalto(TFKCHDImgContext * ctx, TReaderInfoAuthChallenge * chal)
{
    BYTE apdu_header[] = { 0x00, SESPAKE_INS, SESPAKE_P1_2012 | SESPAKE_P1_STEP_ID_2, 0x00 };
    size_t out_len;
    BYTE apdu_in[MAX_APDU_LEN];
    size_t apdu_len = 0;

    if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	apdu_header[PCSC_P1_NUM] |= SESPAKE_P1_ROOT;
    else if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	apdu_header[PCSC_P1_NUM] |= SESPAKE_P1_PUK;
    else
	return (DWORD)ERROR_INVALID_PARAMETER;

    memcpy(apdu_in + apdu_len, &chal->transaction_id, sizeof(TRdrFkcTrID));
    apdu_len += sizeof(TRdrFkcTrID);

    memcpy(apdu_in + apdu_len, chal->to_FKC.second_12.hmacA, RDR_FKC_COORD_SIZE_256);
    apdu_len += RDR_FKC_COORD_SIZE_256;

    out_len = RDR_FKC_COORD_SIZE_256;
    return APDU_gemalto(ctx, FALSE, apdu_header, apdu_in, apdu_len, chal->to_CSP.second_12.hmacB, &out_len);
}

static DWORD folder_clear_gemalto(TSupSysContext* context, TSupSysInfo* info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    UNUSED(info);
    BYTE apdu_header[] = { 0x00, DELETE_INS, DELETE_FOLDER_P1, 0x00 };
    return APDU_gemalto(ctx, TRUE, apdu_header, NULL, 0, NULL, NULL);
}

static DWORD open_file(TFKCHDImgContext *ctx, const TCHAR * file_name)
{
    DWORD code;
    BYTE apdu_header[] = { 0x00, SELECT_INS, SELECT_FILE_P1, 0x00 };
    BYTE response[2] = { 0 };
    size_t out_len = sizeof(response);

    if (!ctx || !file_name || (_tcscmp(file_name, _TEXT("header.key")) != 0))
	return (DWORD)ERROR_INVALID_PARAMETER;

    code = APDU_gemalto(ctx, FALSE, apdu_header, NULL, 0, response, &out_len);
    if (code)
	return code;
    ctx->file_length = ((size_t)response[0] << 8) | (size_t)response[1];
    if (ctx->file_length == 0xFFFF)
	ctx->file_length = (size_t)-1;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD open_gemalto(TSupSysContext* context, TSupSysInfo* info)
{   TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderInfoOpen *inf = (TReaderInfoOpen*)info;
    SUPSYS_PRE(inf->mode_bits >= READER_MODEFLAG_BITS);
    SUPSYS_PRE(inf->name.length);
    SUPSYS_PRE_STRING_PTRS(inf->name.text, inf->name.length);

    return open_file(ctx, inf->name.text);
}

static DWORD read_gemalto(TSupSysContext* context, TSupSysInfo * info)
{   TReaderInfoRead *inf = (TReaderInfoRead*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    BYTE apdu_header[] = { 0x00, READ_INS, 0x00, 0x00 };
    DWORD code;
    size_t out_len;
    BYTE length = 200;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_WRITE_PTRS(inf->info.info, inf->info.length);
    SUPSYS_PRE(inf->from <= 0x7fff);

    apdu_header[PCSC_P1_NUM] = (inf->from >> 8) & 0xFF;
    apdu_header[PCSC_P2_NUM] = inf->from & 0xFF;

    if (inf->info.length < length)
	length = (BYTE)inf->info.length;

    out_len = length;
    code = APDU_gemalto(ctx, FALSE, apdu_header, NULL, 0, inf->info.info, &out_len);
    if (code)
	return code;

    inf->info.length -= out_len;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD write_gemalto(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoWrite *inf = (TReaderInfoWrite*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    BYTE apdu_header[] = { 0x00,  WRITE_INS, 0x00, 0x00 };
    BYTE response[2];
    size_t out_len = sizeof(response);
    DWORD code;
    size_t written;
    BYTE length = 200;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE(inf->from <= LONG_MAX);
    SUPSYS_PRE(inf->info.length <= LONG_MAX);
    SUPSYS_PRE_READ_PTRS(inf->info.info, inf->info.length);

    apdu_header[PCSC_P1_NUM] = (inf->from >> 8) & 0xFF;
    apdu_header[PCSC_P2_NUM] = inf->from & 0xFF;

    if (inf->info.length < length)
	length = (BYTE)inf->info.length;

    // Проверим длину файла, фактически, наличие файла    
    code = APDU_gemalto(ctx, TRUE, apdu_header, inf->info.info, length, response, &out_len);
    if (code)
	return code;
    written = (size_t)((response[0] << 8) | response[1]);
    inf->info.length -= written;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD chsize_gemalto(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoChSize *inf = (TReaderInfoChSize*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    BYTE apdu_header[] = { 0x00, SET_LENGTH_INS, 0x00, 0x00 };
    BYTE apdu_in[2];

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    apdu_in[0] = ((*inf) >> 8) & 0xFF;
    apdu_in[1] = *inf & 0xFF;

    return APDU_gemalto(ctx, TRUE, apdu_header, apdu_in, 2, NULL, NULL);
}

static DWORD new_key_common(TSupSysContext* context, TSupSysInfo * info, BOOL isGemalto)
{
    TReaderFkcKeyGen *inf = (TReaderFkcKeyGen*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    BYTE apdu_header[] = { 0x00,  GENERATE_KEY_INS, 0x00, 0x00 };
    BYTE response[MAX_APDU_LEN];

    DWORD code;
    size_t coord_len;
    size_t out_len;
    size_t add_len = GET_ADD_LEN(isGemalto);

    apdu_header[PCSC_P1_NUM] = (BYTE)inf->group_id;
    apdu_header[PCSC_P2_NUM] = (BYTE)inf->index;

    coord_len = get_coord_length_by_algid(inf->group_id);
    out_len = 1 + 2 * coord_len + add_len;
    code = APDU_gemalto(ctx, TRUE, apdu_header, inf->add_random_data, inf->random_data_length, response, &out_len);
    if (code)
	return code;

    memcpy(inf->public_key->x, response + add_len, coord_len);
    memcpy(inf->public_key->y, response + coord_len + add_len, coord_len);
    inf->index = response[2 * coord_len + add_len];
    return (DWORD)ERROR_SUCCESS;
}

static DWORD new_key_gemalto(TSupSysContext* context, TSupSysInfo * info)
{
    return new_key_common(context, info, GEMALTO);
}

static DWORD new_key_nxp(TSupSysContext* context, TSupSysInfo * info)
{
    return new_key_common(context, info, NXP);
}

/*static DWORD signature_gemalto(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcSignInfo * inf = (TReaderFkcSignInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcSignInfo);
    BYTE apdu_header[] = {0x00,  PERF_SEC_OPER_INS, PERF_SEC_OPER_GENERATE_SIGNATURE_P1, PERF_SEC_OPER_GENERATE_SIGNATURE_P2_SIMPLE};
    BYTE response[MAX_APDU_LEN];
    size_t out_len;
    DWORD code;


    out_len = 2 * inf->Simple_Sign.e_length;
    code = APDU_gemalto(ctx, TRUE, apdu_header, inf->Simple_Sign.e, inf->Simple_Sign.e_length, response, &out_len);
    if (code)
	return code;

    memcpy(inf->Simple_Sign.r, response, inf->Simple_Sign.e_length);
    inf->Simple_Sign.r_length = inf->Simple_Sign.e_length;
    memcpy(inf->Simple_Sign.s, response + inf->Simple_Sign.e_length, inf->Simple_Sign.e_length);
    inf->Simple_Sign.s_length = inf->Simple_Sign.e_length;
    return (DWORD)ERROR_SUCCESS;
}*/

static DWORD weak_signature_first_gemalto(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcWeakSignFirstInfo * inf = (TReaderFkcWeakSignFirstInfo*)info;
    BYTE apdu_header[] = { 0x00,  PERF_SEC_OPER_INS, PERF_SEC_OPER_GENERATE_SIGNATURE_P1, PERF_SEC_OPER_GENERATE_SIGNATURE_P2_WEAK_SIMPLE_1 };
    BYTE apdu_in[MAX_APDU_LEN];
    BYTE response[MAX_APDU_LEN] = { 0 };
    size_t out_len;
    size_t apdu_len = 0;
    DWORD code;
    apdu_in[apdu_len++] = (BYTE)inf->params.index;
    memcpy(apdu_in + apdu_len, (BYTE*)&inf->transaction_id, sizeof(TRdrFkcTrID));
    apdu_len += sizeof(TRdrFkcTrID);
    memcpy(apdu_in + apdu_len, inf->params.Simple_Sign.e, inf->params.Simple_Sign.e_length);
    apdu_len += inf->params.Simple_Sign.e_length;

    out_len = 3 * inf->params.Simple_Sign.e_length;
    code = APDU_gemalto(ctx, TRUE, apdu_header, apdu_in, apdu_len, response, &out_len);
    if (code)
	return code;
    memcpy(inf->params.Simple_Sign.r, response, inf->params.Simple_Sign.e_length);
    inf->params.Simple_Sign.r_length = inf->params.Simple_Sign.e_length;
    memcpy(inf->params.Simple_Sign.s, response + inf->params.Simple_Sign.e_length, inf->params.Simple_Sign.e_length);
    inf->params.Simple_Sign.s_length = inf->params.Simple_Sign.e_length;
    memcpy(inf->w, response + 2 * inf->params.Simple_Sign.e_length, inf->params.Simple_Sign.e_length);
    inf->w_length = inf->params.Simple_Sign.e_length;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD weak_signature_second_gemalto(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcWeakSignSecondInfo * inf = (TReaderFkcWeakSignSecondInfo*)info;
    BYTE apdu_header[] = { 0x00,  PERF_SEC_OPER_INS, PERF_SEC_OPER_GENERATE_SIGNATURE_P1, PERF_SEC_OPER_GENERATE_SIGNATURE_P2_WEAK_SIMPLE_2 };
    BYTE apdu_in[MAX_APDU_LEN];
    BYTE response[MAX_APDU_LEN] = { 0 };
    size_t out_len;
    size_t apdu_len = 0;
    DWORD code;

    apdu_in[apdu_len++] = (BYTE)inf->index;
    memcpy(apdu_in + apdu_len, (BYTE*)&inf->transaction_id, sizeof(TRdrFkcTrID));
    apdu_len += sizeof(TRdrFkcTrID);
    memcpy(apdu_in + apdu_len, inf->l, inf->l_length);
    apdu_len += inf->l_length;

    out_len = inf->l_length;
    code = APDU_gemalto(ctx, TRUE, apdu_header, apdu_in, apdu_len, response, &out_len);
    if (code)
	return code;
    memcpy(inf->v, response, inf->l_length);
    inf->v_length = inf->l_length;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD dh_2012_gemalto(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderAgreeInfo * inf = (TReaderAgreeInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    BYTE apdu_header[] = { 0x00,  PERF_SEC_OPER_INS, PERF_SEC_OPER_DH_P1, 0x00, 0x00 };
    BYTE apdu_in[MAX_APDU_LEN];
    size_t apdu_len = 0;
    size_t out_len;
    DWORD code;

    apdu_header[PCSC_P2_NUM] = (BYTE)inf->to_FKC.index;

    apdu_in[apdu_len++] = (BYTE)inf->to_FKC.ukm_length;
    memcpy(apdu_in + apdu_len, inf->to_FKC.ukm, inf->to_FKC.ukm_length);
    apdu_len += inf->to_FKC.ukm_length;

    memcpy(apdu_in + apdu_len, inf->to_FKC.Qb->x, inf->to_FKC.Qb_coord_size);
    apdu_len += inf->to_FKC.Qb_coord_size;
    memcpy(apdu_in + apdu_len, inf->to_FKC.Qb->y, inf->to_FKC.Qb_coord_size);
    apdu_len += inf->to_FKC.Qb_coord_size;
    memcpy(apdu_in + apdu_len, inf->to_FKC.mask, inf->to_FKC.mask_length);
    apdu_len += inf->to_FKC.mask_length;

    // получим маскированное значение ключа
    out_len = EXCHANGE_KEY_LENGTH;
    code = APDU_gemalto(ctx, TRUE, apdu_header, apdu_in, apdu_len, inf->to_CSP.key, &out_len);
    if (code)
	return code;
    return (DWORD)ERROR_SUCCESS;
}

#ifdef _WIN32
#include "fkchdimg_rc.h"

static const TCHAR *gem_ATR = TEXT("3BFF9600008131FE4380318065B0845C59FB12FFFE829000FB");
static const TCHAR *gem_MASK =  TEXT("FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF");
static DWORD fkcgemalto_prop_init(
    TSupSysContext * context,
    TSupSysInfo* info
) {
    TSupSysWndPropertyInit *inf = (TSupSysWndPropertyInit*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    SUPSYS_PRE_INFO(info, TSupSysWndPropertyInit);
    SUPSYS_PRE_CCONTEXT(ctx, TRsContext);
    TCHAR* connect = inf->connect;
    return register_carrier(gemfkc_nickname, connect, gem_ATR, gem_MASK, NULL, NULL);
}

static const TCHAR* nxp_ATR =  TEXT("3BDC18FF8191FE1FC38073C821136605036351000250");
static const TCHAR* nxp_MASK = TEXT("FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF");
static DWORD fkcnxp_prop_init(
    TSupSysContext * context,
    TSupSysInfo* info
)
{
    TSupSysWndPropertyInit *inf = (TSupSysWndPropertyInit*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    SUPSYS_PRE_INFO(info, TSupSysWndPropertyInit);
    SUPSYS_PRE_CCONTEXT(ctx, TRsContext);
    TCHAR* connect = inf->connect;
    return register_carrier(nxpfkc_nickname, connect, nxp_ATR, nxp_MASK, NULL, NULL);
}

static const TSupSysInfoIDSBaseItem GEM_IDS_ITEMS[] =
{
    { SUPSYS_IDS_BLOCK_ICON, IDI_GEM, SUPSYS_IDS_ICON_QUANT_V1 },
};

static const TSupSysInfoIDSBase GEM_IDS =
{
    sizeof(GEM_IDS_ITEMS) / sizeof(TSupSysInfoIDSBaseItem),
    GEM_IDS_ITEMS
};

static DWORD fkcgemalto_info_ids(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    UNUSED(ctx);
    SUPSYS_PRE_INFO(info, TSupSysInfoIDSBase);

    memcpy(info, &GEM_IDS, sizeof(TSupSysInfoIDSBase));
    return (DWORD)ERROR_SUCCESS;
}

static const TSupSysInfoIDSBaseItem NXP_IDS_ITEMS[] =
{
    { SUPSYS_IDS_BLOCK_ICON, IDI_NXP, SUPSYS_IDS_ICON_QUANT_V1 },
};

static const TSupSysInfoIDSBase NXP_IDS =
{
    sizeof(NXP_IDS_ITEMS) / sizeof(TSupSysInfoIDSBaseItem),
    NXP_IDS_ITEMS
};

static DWORD fkcnxp_info_ids(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    UNUSED(ctx);
    SUPSYS_PRE_INFO(info, TSupSysInfoIDSBase);

    memcpy(info, &NXP_IDS, sizeof(TSupSysInfoIDSBase));
    return (DWORD)ERROR_SUCCESS;
}
#endif //_WIN32

static DWORD fkcgemalto_info_name(TSupSysContext * context, TSupSysInfo* info) {
    const TCHAR * name = _TEXT("Gemalto IDCore GOST");
    UNUSED(context);
    return common_info_name(name, info);
}

static DWORD fkcnxp_info_name(TSupSysContext * context, TSupSysInfo* info)
{
    const TCHAR * name = _TEXT("CryptoPro NXP");
    UNUSED(context);
    return common_info_name(name, info);
}

static DWORD fkcgemalto_info_nickname(TSupSysContext *context, TSupSysInfo *info)
{
    TSupSysInfoNickname *inf = (TSupSysInfoNickname*)info;
    UNUSED(context);

    _tcscpy(inf->nickname, gemfkc_nickname);
    return ERROR_SUCCESS;
}

static DWORD fkcnxp_info_nickname(TSupSysContext *context, TSupSysInfo *info)
{
    TSupSysInfoNickname *inf = (TSupSysInfoNickname*)info;
    UNUSED(context);

    _tcscpy(inf->nickname, nxpfkc_nickname);
    return ERROR_SUCCESS;
}

static DWORD info_folder_enum_open_gemalto(TSupSysContext *context, TSupSysInfo *info)
{
    DWORD code = 1; //notnull
    int count = 0;
    TReaderInfoFolderEnum *inf = (TReaderInfoFolderEnum*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TCHAR tmp[RDR_FOLDER_NAME_MAX_SIZE] = { 0 };

    SUPSYS_PRE_INFO(info, TReaderInfoFolderEnum);
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    do {
	code = gemalto_get_next_cont(ctx, count == 0, tmp, RDR_FOLDER_NAME_MAX_SIZE);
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

static DWORD sespake_auth_challenge_common(TSupSysContext *context, TSupSysInfo *info, BOOL isGemalto)
{
    TReaderInfoAuthChallenge * chal = (TReaderInfoAuthChallenge *)info;
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    DWORD code = (DWORD)ERROR_BAD_ARGUMENTS;

    if (ctx->isSM)
	return (DWORD)CPR_ERR_RDR_SM;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    switch (chal->challenge_class) {
	case TRECc_first:
	    code = first_step_2012_common(ctx, chal, isGemalto);
	    break;
	case TRECc_second:
	    code = second_step_2012_gemalto(ctx, chal);
	    ctx->secure_auth_type = (chal->auth_type & AUTH_TYPE_TYPE_MASK);
	    break;
	default:
	    code = (DWORD)ERROR_BAD_ARGUMENTS;
	    break;
    }
    return code;
}

static DWORD sespake_auth_challenge_gemalto(TSupSysContext *context, TSupSysInfo *info)
{
    return sespake_auth_challenge_common(context, info, GEMALTO);
}

static DWORD sespake_auth_challenge_nxp(TSupSysContext *context, TSupSysInfo *info)
{
    return sespake_auth_challenge_common(context, info, NXP);
}

static DWORD close_gemalto(TSupSysContext* context, TSupSysInfo* info)
{
    UNUSED(context);
    UNUSED(info);
    return (DWORD)ERROR_SUCCESS;
}

static DWORD unlink_gemalto(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    BYTE apdu[] = { 0x00,  DELETE_INS, DELETE_FILE_P1, 0x00 };
    TReaderInfoUnlink *inf = (TReaderInfoUnlink*)info;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    if (!ctx || !inf->name.text || (_tcscmp(inf->name.text, _TEXT("header.key")) != 0))
	return (DWORD)ERROR_INVALID_PARAMETER;

    return APDU_gemalto(ctx, TRUE, apdu, NULL, 0, NULL, NULL);

}

static DWORD gemalto_logout(TSupSysContext* context, TSupSysInfo* info) {
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    BYTE apdu[] = { 0x00, LOGOUT_INS, 0x00, 0x00 };
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    UNUSED(info);
    return APDU_gemalto(ctx, FALSE, apdu, NULL, 0, NULL, NULL);
}

static DWORD connect_carrier_gemalto(TSupSysContext* context, TSupSysInfo * info)
{
    return common_fkc_connect_carrier(context, info, 1);
}
/*!
* \ingroup hdimage_internal
* \brief Массив интерфейсных функций считывателя с номерами.
* \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #hdimage_funs
*/
static const TSupSysFunctionTableItem gemfkc_funcs[] =
{
    { SUPSYS_FUN_NICKNAME, fkcgemalto_info_nickname },
    { SUPSYS_FUN_NAME, fkcgemalto_info_name },
#ifdef _WIN32
    { SUPSYS_FUN_INSTANCE, common_fkc_info_instance },
#endif //_WIN32
    { SUPSYS_FUN_CONTEXT_DUP, common_fkc_context_dup },
    { SUPSYS_FUN_CONTEXT_FREE, common_fkc_context_free },
#ifdef _WIN32
    { SUPSYS_FUN_IDS_BLOCK, fkcgemalto_info_ids },
#endif //_WIN32
    { SUPSYS_FUN_FLAGS, common_fkc_info_flags },
    { SUPSYS_FUN_VERSIONSUPPORT, info_versionsupport },
#ifdef _WIN32
    { SUPSYSW_FUN_WIZARD_INIT, fkcgemalto_prop_init },
#endif// _WIN32
    { SUPSYS_FUN_REGISTER, common_fkc_register },
    { SUPSYS_FUN_UNREGISTER, common_fkc_unregister },

    { READER_FUN_GET_PARAM, get_param_gemalto },
    { READER_FUN_AUTH_INFO, get_auth_info_gemalto },
    { READER_FUN_SET_APP, select_applet_gemalto },
    { READER_FUN_PASSWORD_TYPE, get_password_type_gemalto },
    { READER_FUN_ALGID_INFO, get_algid_info_common },
    { READER_FUN_SET_AUTH_INFO, set_auth_info_gemalto },
    { READER_FUN_SET_SM_STATE, common_fkc_set_sm_state },

    { RSCARD_FUN_CONNECT_CARRIER, connect_carrier_gemalto },
    { READER_FUN_UNIQUE_GET, get_unique_gemalto },
    { READER_FUN_FOLDER_ENUM_OPEN, info_folder_enum_open_gemalto },
    { READER_FUN_FOLDER_ENUM_NEXT, common_fkc_info_folder_enum_next },
    { READER_FUN_FOLDER_ENUM_CLOSE, common_fkc_info_folder_enum_close },
    { READER_FUN_FOLDER_OPEN, folder_open_gemalto },
    { READER_FUN_FOLDER_CLOSE, common_fkc_folder_close },
    { READER_FUN_GET_DEFAULT_FOLDER, get_default_gemalto },
    { READER_FUN_SET_DEFAULT_FOLDER, set_default_gemalto },

    { READER_FUN_LOGOUT, gemalto_logout },
    { READER_FUN_AUTH_CHALLENGE, sespake_auth_challenge_gemalto },

    { READER_FUN_FOLDER_CLEAR, folder_clear_gemalto },
    { READER_FUN_OPEN, open_gemalto },
    { READER_FUN_CLOSE, close_gemalto },
    { READER_FUN_UNLINK, unlink_gemalto },
    { READER_FUN_READ, read_gemalto },
    { READER_FUN_WRITE, write_gemalto },
    { READER_FUN_CHSIZE, chsize_gemalto },
    { READER_FUN_LENGTH, common_fkc_length },
    { READER_FUN_KEY_GEN, new_key_gemalto },
    //{ READER_FUN_SIGNATURE, signature_gemalto },
    { READER_FUN_AGREEMENT_FULL, dh_2012_gemalto },
    { READER_FUN_WEAK_SIGNATURE1, weak_signature_first_gemalto },
    { READER_FUN_WEAK_SIGNATURE2, weak_signature_second_gemalto },
};

/*!
* \ingroup hdimage_internal
* \brief Точка входа в считыватель.
* \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #hdimage_funs
*/
static const TSupSysFunctionTable gemfkc_table =
{
    sizeof(gemfkc_funcs) / sizeof(TSupSysFunctionTableItem),
    gemfkc_funcs
};

/*!
* \ingroup hdimage_external
* \brief Функция возвращающая точку входа в считыватель.
* \sa #rdr_register_all, #TSupSysExportFunction
* \return Указатель на точку входа в считыватель.
* \internal возвращается указатель на #hdimage_table
*/
const TSupSysEHandle *
gemfkc_media_get_table(
    void)
{
    return (const TSupSysEHandle*)&gemfkc_table;
}

/*!
* \ingroup hdimage_internal
* \brief Массив интерфейсных функций считывателя с номерами.
* \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #hdimage_funs
*/
static const TSupSysFunctionTableItem nxpfkc_funcs[] =
{
    { SUPSYS_FUN_NICKNAME, fkcnxp_info_nickname },
    { SUPSYS_FUN_NAME, fkcnxp_info_name },
#ifdef _WIN32
    { SUPSYS_FUN_INSTANCE, common_fkc_info_instance },
#endif //_WIN32
    { SUPSYS_FUN_CONTEXT_DUP, common_fkc_context_dup },
    { SUPSYS_FUN_CONTEXT_FREE, common_fkc_context_free },
#ifdef _WIN32
    { SUPSYS_FUN_IDS_BLOCK, fkcnxp_info_ids },
#endif //_WIN32
    { SUPSYS_FUN_FLAGS, common_fkc_info_flags },
    { SUPSYS_FUN_VERSIONSUPPORT, info_versionsupport },
#ifdef _WIN32
    { SUPSYSW_FUN_WIZARD_INIT, fkcnxp_prop_init },
#endif// _WIN32
    { SUPSYS_FUN_REGISTER, common_fkc_register },
    { SUPSYS_FUN_UNREGISTER, common_fkc_unregister },

    { READER_FUN_GET_PARAM, get_param_gemalto },
    { READER_FUN_AUTH_INFO, get_auth_info_gemalto },
    { READER_FUN_SET_APP, select_applet_nxp },
    { READER_FUN_PASSWORD_TYPE, get_password_type_gemalto },
    { READER_FUN_ALGID_INFO, get_algid_info_common },
    { READER_FUN_SET_AUTH_INFO, set_auth_info_gemalto },
    { READER_FUN_SET_SM_STATE, common_fkc_set_sm_state },

    { RSCARD_FUN_CONNECT_CARRIER, connect_carrier_gemalto },
    { READER_FUN_UNIQUE_GET, get_unique_nxp },
    { READER_FUN_FOLDER_ENUM_OPEN, info_folder_enum_open_gemalto },
    { READER_FUN_FOLDER_ENUM_NEXT, common_fkc_info_folder_enum_next },
    { READER_FUN_FOLDER_ENUM_CLOSE, common_fkc_info_folder_enum_close },
    { READER_FUN_FOLDER_OPEN, folder_open_gemalto },
    { READER_FUN_FOLDER_CLOSE, common_fkc_folder_close },
    { READER_FUN_GET_DEFAULT_FOLDER, get_default_gemalto },
    { READER_FUN_SET_DEFAULT_FOLDER, set_default_gemalto },

    { READER_FUN_LOGOUT, gemalto_logout },
    { READER_FUN_AUTH_CHALLENGE, sespake_auth_challenge_nxp },

    { READER_FUN_FOLDER_CLEAR, folder_clear_gemalto },
    { READER_FUN_OPEN, open_gemalto },
    { READER_FUN_CLOSE, close_gemalto },
    { READER_FUN_UNLINK, unlink_gemalto },
    { READER_FUN_READ, read_gemalto },
    { READER_FUN_WRITE, write_gemalto },
    { READER_FUN_CHSIZE, chsize_gemalto },
    { READER_FUN_LENGTH, common_fkc_length },
    { READER_FUN_KEY_GEN, new_key_nxp },
    //{ READER_FUN_SIGNATURE, signature_gemalto },
    { READER_FUN_AGREEMENT_FULL, dh_2012_gemalto },
    { READER_FUN_WEAK_SIGNATURE1, weak_signature_first_gemalto },
    { READER_FUN_WEAK_SIGNATURE2, weak_signature_second_gemalto },
};

/*!
* \ingroup hdimage_internal
* \brief Точка входа в считыватель.
* \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #hdimage_funs
*/
static const TSupSysFunctionTable nxpfkc_table =
{
    sizeof(nxpfkc_funcs) / sizeof(TSupSysFunctionTableItem),
    nxpfkc_funcs
};

/*!
* \ingroup hdimage_external
* \brief Функция возвращающая точку входа в считыватель.
* \sa #rdr_register_all, #TSupSysExportFunction
* \return Указатель на точку входа в считыватель.
* \internal возвращается указатель на #hdimage_table
*/
const TSupSysEHandle *
nxpfkc_media_get_table(
    void)
{
    return (const TSupSysEHandle*)&nxpfkc_table;
}
