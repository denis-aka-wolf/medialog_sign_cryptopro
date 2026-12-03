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

#include "fkchdimgprj.h"
#include "fkccommon.h"
#include "reader.kit/rdr_ver.h"
#include "reader.kit/scard_reg.h"
#include "reader/simple_flags.h"
#include "cpcsp/visibility.h"


static const TCHAR fkchdimg_nickname[] = _TEXT("fkchdimg");
static const TCHAR FKCHDIMG_REG_PATH[] = _TEXT("\\config\\KeyCarriers\\fkchdimg\\Default\\%02X");
static const size_t FKCHDIMG_REG_PATH_LEN = 39;

static DWORD APDU_fkchdimg(TFKCHDImgContext * ctx, BYTE * apdu, size_t apdu_length, BYTE * response, size_t * response_length)
{
    DWORD tries = 0;
    DWORD code = ctx->simple_apdu(
	ctx->reader, ctx->isSM, get_fkc_error,
	apdu,
	(apdu_length > 5) ? (apdu + 5) : NULL,
	(apdu_length > 5) ? apdu[PCSC_LC_NUM] : 0,
	response, response_length,
	&tries
    );
    if (code == (DWORD)SCARD_W_WRONG_CHV)
	ctx->retries = tries;
    return code;
}

static DWORD get_current_sespake_counters_fkchdimg(TFKCHDImgContext * ctx, TReaderInfoGetParam * inf)
{
    DWORD code;
    BYTE apdu_in[256] = {0x00, GET_DATA_INS, GET_DATA_P1, TCEP_sespake_counters};
    BYTE apdu_out[256] = {0};
    size_t in_len = PCSC_DATA_NUM;
    size_t out_len = 256;       
    if ((inf->info.sespake_counters.auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	apdu_in[PCSC_P2_NUM] |= 0x80;
    else if ((inf->info.sespake_counters.auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	apdu_in[PCSC_P2_NUM] |= 0x40;
    code = APDU_fkchdimg(ctx, apdu_in, in_len, apdu_out, &out_len);
    if (code)
	return code;
    memcpy(inf->info.sespake_counters.counters, apdu_out, sizeof(inf->info.sespake_counters.counters));
    inf->info.sespake_counters.has_counters = TRUE;
    return 0;
}

static DWORD get_param_fkchdimg(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    TReaderInfoGetParam * inf = (TReaderInfoGetParam*)info;
    TReaderFkcFolderEnumParam paramID;
    DWORD code;
    BYTE apdu_in[256] = {0x00, GET_DATA_INS, GET_DATA_P1};
    BYTE apdu_out[256] = {0};
    size_t in_len = PCSC_DATA_NUM;
    size_t out_len = 256;

    paramID = inf->paramID;
    apdu_in[PCSC_P2_NUM] = (BYTE)paramID;

    switch (paramID) {
    case TCEP_auth_types:
	code = APDU_fkchdimg(ctx, apdu_in, in_len, apdu_out, &out_len);
	if (code)
	    return code;
	if (out_len != sizeof(inf->info.auth_types))
	    return (DWORD)ERROR_NOT_SUPPORTED;
	memcpy((BYTE*)&inf->info.auth_types, apdu_out, out_len);
	break;
    case TCEP_sm_params:
	code = APDU_fkchdimg(ctx, apdu_in, in_len, apdu_out, &out_len);
	if (code)
	    return code;
	if (out_len == 2) {
	    inf->info.sm_params.padding = apdu_out[0];
	    inf->info.sm_params.sm_type = (TRdrFkcSecureMessagingType)apdu_out[1];
	    // глушим неподдерживаемые сочения параметров
	    if (((inf->info.sm_params.sm_type == TRdrFkcSecureMessagingType_FKC_2015) || 
		 (inf->info.sm_params.sm_type == TRdrFkcSecureMessagingType_FKC_AES)) && 
		 (inf->info.sm_params.padding != FALSE))
		return (DWORD)ERROR_INVALID_PARAMETER;
	}
	else return (DWORD)ERROR_INVALID_PARAMETER;
	break;
    case TCEP_fkc_flags:
	code = APDU_fkchdimg(ctx, apdu_in, in_len, apdu_out, &out_len);
	if (code)
	    return code;
	if (out_len != 9)
	    return (DWORD)ERROR_NOT_SUPPORTED;
	inf->info.fkc_flags.genKey = (unsigned int)apdu_out[0];
	inf->info.fkc_flags.presentHash = (unsigned int)apdu_out[1];
	inf->info.fkc_flags.SM = (unsigned int)apdu_out[2];
	inf->info.fkc_flags.setKey = (unsigned int)apdu_out[3];
	inf->info.fkc_flags.ableDH = (unsigned int)apdu_out[4];
	inf->info.fkc_flags.csp_interface = (unsigned int)apdu_out[5];
	inf->info.fkc_flags.dh_supported_algid = (unsigned int)apdu_out[6];
	inf->info.fkc_flags.weak_airithmetic = (unsigned int)apdu_out[7];
	inf->info.fkc_flags.support_ECDH = (unsigned int)apdu_out[8];
	break;
    case TCEP_default_password_auth_type_ascii:
	if ((inf->info.any_password_ascii.auth_type & AUTH_TYPE_TYPE_MASK) != AUTH_TYPE_TYPE_ROOT) {
	    return (DWORD)ERROR_INVALID_PARAMETER;
	}
	if (inf->info.any_password_ascii.password == NULL) {
	    return (DWORD)ERROR_INVALID_PARAMETER;
	}
	apdu_in[PCSC_P2_NUM] = (BYTE)TCEP_default_password;
	out_len = 0xFF;
	code = APDU_fkchdimg(ctx, apdu_in, in_len, apdu_out, &out_len);
	if (code)
	    return code;
	if (inf->info.any_password_ascii.max_length < out_len) {
	    return (DWORD)ERROR_MORE_DATA;
	}
	memcpy(inf->info.any_password_ascii.password, apdu_out, out_len);
	inf->info.any_password_ascii.password[out_len] = '\0';
	break;
    case TCEP_sespake_counters:
	return get_current_sespake_counters_fkchdimg(ctx, inf);
    case TCEP_uni_flags:
	code = APDU_fkchdimg(ctx, apdu_in, in_len, apdu_out, &out_len);
	if (code)
	    return code;
	if (out_len != 4)
	    return (DWORD)ERROR_NOT_SUPPORTED;
	inf->info.uni_flags.can_create_folder = (unsigned int)apdu_out[0];
	inf->info.uni_flags.folders = (unsigned int)apdu_out[1];
	inf->info.uni_flags.long_names = (unsigned int)apdu_out[2];
	inf->info.uni_flags.functional_container = (unsigned int)apdu_out[3];
	inf->info.uni_flags.premapped_files = 0;
	ctx->uni_flags = inf->info.uni_flags;
	break;
    default:
	code = (DWORD)NTE_NOT_SUPPORTED;
	return code;
    }
    return 0;
}

static DWORD get_auth_info_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAuthInfo * teke = (TReaderInfoAuthInfo *)info;
    TAuthParams12 * auth_params;
    if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	auth_params = &ctx->root_params;
    else if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_CONT)
	auth_params = &ctx->cont_params;
    else if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	auth_params = &ctx->puk_params;
    else
	return (DWORD)ERROR_INVALID_PARAMETER;
    if ((auth_params->auth_type & AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SESPAKE) {
	if (teke->info.info_sespake.flags & 1) {
	    if (auth_params->params.sespake_params.AuthAlgNum == RDR_FKC_IDG_CP_UNKNOWN)
		return (DWORD)CPR_ERR_UNCERTAINTY;
	    teke->info.info_sespake.group_id = (TRdrFkcEllipticPointParam)auth_params->params.sespake_params.AuthAlgNum;
	}
	if (teke->info.info_sespake.flags & 2) {
	    memcpy(teke->info.info_sespake.salt, auth_params->params.sespake_params.salt, RDR_FKC_RNDM_SIZE_512);
	    teke->info.info_sespake.ind = auth_params->params.sespake_params.ind;
	}
    }
    else if ((auth_params->auth_type & AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SIMPLE) {
	teke->info.info_pwd.max_pwd_length = auth_params->params.simple_params.max_pwd_length;
	teke->info.info_pwd.min_pwd_length = auth_params->params.simple_params.min_pwd_length;
    }
    else
	return (DWORD)NTE_NOT_SUPPORTED;
    return 0;
}

static DWORD reg_get_string_fkchdimg(BYTE applet_id,
    const TCHAR *property_name, BYTE *buf, size_t max_size, size_t *offset)
{
    TCHAR path[MAX_PATH] = { 0 };
    size_t buf_length = max_size / sizeof(TCHAR);
    DWORD err = 0;

    _sntprintf(path, FKCHDIMG_REG_PATH_LEN + 1, FKCHDIMG_REG_PATH, applet_id);
    _tcscat(path + FKCHDIMG_REG_PATH_LEN, property_name);

    err = support_registry_get_string(path, &buf_length, (TCHAR *)buf);
    if (err && err != ERROR_FILE_NOT_FOUND)
	return err;

    ((TCHAR *)buf)[buf_length++] = _TEXT('\0');
    *offset += (buf_length * sizeof(TCHAR));
    return (DWORD)ERROR_SUCCESS;
}

static DWORD reg_get_byte_fkchdimg(BYTE applet_id, const TCHAR *property_name,
    BYTE *auth_type_out, size_t *offset)
{
    long byte_value = 0;
    TCHAR path[MAX_PATH] = { 0 };
    DWORD err = 0;

    _sntprintf(path, FKCHDIMG_REG_PATH_LEN + 1, FKCHDIMG_REG_PATH, applet_id);
    _tcscat(path + FKCHDIMG_REG_PATH_LEN, property_name);

    err = support_registry_get_long(path, &byte_value);
    if (err)
	return err;

    *auth_type_out = (BYTE)byte_value;
    *offset += sizeof(BYTE);
    return (DWORD)ERROR_SUCCESS;
}

static DWORD get_registry_params_fkchdimg(DWORD applet_num, BYTE *reg_info, size_t *length)
{
    BYTE applet_id = (BYTE)(applet_num + 1);
    size_t max_len = *length;
    size_t offset = 0;
    DWORD err = 0;

    err = reg_get_byte_fkchdimg(applet_id, _TEXT("\\Auth_type"),
	reg_info + offset, &offset);
    if (err) return err;

    err = reg_get_byte_fkchdimg(applet_id, _TEXT("\\Is_functional"),
	reg_info + offset, &offset);
    if (err) return err;

    max_len -= (offset + 1);
    err = reg_get_string_fkchdimg(applet_id, _TEXT("\\Unique"),
	reg_info + offset, max_len, &offset);
    if (err) return err;

    *length = offset;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD select_applet_fkchdimg(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    unsigned applet_num = *(unsigned*)info;

    BYTE apdu[256] = {0x00, SELECT_INS, SELECT_APPLET_P1};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;
    DWORD code;
    BYTE offset = 0;
    size_t applet_size = sizeof(apdu) - PCSC_DATA_NUM - 1;

    ctx->applet_num = applet_num;
    apdu_len = PCSC_LC_NUM;

    code = get_registry_params_fkchdimg(applet_num, apdu + PCSC_DATA_NUM, &applet_size);
    if (code)
	return code;

    apdu[apdu_len++] = (BYTE)applet_size;
    apdu_len += applet_size;
    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;
    if (response[offset] == 0x86) {
	offset += 2;

	// обязательный тег
	if ((response[offset] == 0x17) && (response[offset + 1] == 0x01)) {
	    ctx->root_params.auth_type = response[offset + 2];
	    ctx->puk_params.auth_type = response[offset + 2];
	    ctx->cont_params.auth_type = response[offset + 2];
	    offset += 3;
	}
	else
	    return (DWORD)SCARD_E_UNKNOWN_CARD;

	// если в руте нужна аутентификация по ЕКЕ, то читаем дополнительную информацию
	if ((ctx->root_params.auth_type & AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SESPAKE) {
	    // обязательный тег для ЕКЕ
	    if ((response[offset] == 0x20) && (response[offset + 1] == 0x01)) {
		ctx->root_params.params.sespake_params.AuthAlgNum = response[offset + 2];
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;

	    // если жестко заданы параметры аутентификации, то нужно их и зачитать
	    if (ctx->root_params.params.sespake_params.AuthAlgNum != RDR_FKC_IDG_CP_UNKNOWN) {
		if ((response[offset] == 0x21) && (response[offset + 1] == 0x01)) {
		    ctx->root_params.params.sespake_params.ind = response[offset + 2];
		    offset += 3;
		}
		if ((response[offset] == 0x23) && (response[offset + 1] == RDR_FKC_RNDM_SIZE_512)) {
		    memcpy(ctx->root_params.params.sespake_params.salt, response + offset + 2, RDR_FKC_RNDM_SIZE_512);
		    offset += (2 + RDR_FKC_RNDM_SIZE_512);
		}
		ctx->root_params.params.sespake_params.auth_order_length = GetLengthByAlgid(ctx->root_params.params.sespake_params.AuthAlgNum);
	    }
	}
	else if ((ctx->root_params.auth_type& AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SIMPLE) {
	    if ((response[offset] == 0x22) && (response[offset + 1] == 0x01)) {
		ctx->root_params.params.simple_params.max_pwd_length = response[offset + 2];
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;
	    if ((response[offset] == 0x24) && (response[offset + 1] == 0x01)) {
		ctx->root_params.params.simple_params.min_pwd_length = response[offset + 2];
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;
	}

	// если в puk нужна аутентификация по ЕКЕ, то читаем дополнительную информацию
	if ((ctx->puk_params.auth_type & AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SESPAKE) {
	    // обязательный тег для ЕКЕ
	    if ((response[offset] == 0x30) && (response[offset + 1] == 0x01)) {
		ctx->puk_params.params.sespake_params.AuthAlgNum = response[offset + 2];
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;

	    // если жестко заданы параметры аутентификации, то нужно их и зачитать
	    if (ctx->puk_params.params.sespake_params.AuthAlgNum != RDR_FKC_IDG_CP_UNKNOWN) {
		if ((response[offset] == 0x31) && (response[offset + 1] == 0x01)) {
		    ctx->puk_params.params.sespake_params.ind = response[offset + 2];
		    offset += 3;
		}
		if ((response[offset] == 0x33) && (response[offset + 1] == RDR_FKC_RNDM_SIZE_512)) {
		    memcpy(ctx->puk_params.params.sespake_params.salt, response + offset + 2, RDR_FKC_RNDM_SIZE_512);
		    offset += (2 + RDR_FKC_RNDM_SIZE_512);
		}
		ctx->puk_params.params.sespake_params.auth_order_length = GetLengthByAlgid(ctx->puk_params.params.sespake_params.AuthAlgNum);
	    }
	}
	else if ((ctx->puk_params.auth_type& AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SIMPLE) {
	    if ((response[offset] == 0x32) && (response[offset + 1] == 0x01)) {
		ctx->puk_params.params.simple_params.max_pwd_length = response[offset + 2];
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;
	    if ((response[offset] == 0x34) && (response[offset + 1] == 0x01)) {
		ctx->puk_params.params.simple_params.min_pwd_length = response[offset + 2];
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;
	}
	if ((ctx->cont_params.auth_type & AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SIMPLE) {
	    if ((response[offset] == 0x42) && (response[offset + 1] == 0x01)) {
		ctx->cont_params.params.simple_params.max_pwd_length = response[offset + 2];
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;
	    if ((response[offset] == 0x44) && (response[offset + 1] == 0x01)) {
		ctx->cont_params.params.simple_params.min_pwd_length = response[offset + 2];
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;
	}
    }
    else
	return (DWORD)ERROR_FILE_NOT_FOUND;
    return 0;
}

static DWORD get_password_type_fkchdimg(TSupSysContext * context, TSupSysInfo* info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TRdrLoginInfoType * type = (TRdrLoginInfoType*)info;
    DWORD code;
    BYTE apdu_in[256] = {0x00, GET_DATA_INS, GET_DATA_P1, GET_DATA_PASSWORD_TYPE_P2};
    BYTE apdu_out[256] = {0};
    size_t in_len = PCSC_DATA_NUM + sizeof(*type);
    size_t out_len = 256;
    apdu_in[PCSC_LC_NUM] = sizeof(*type);
    memcpy(&apdu_in[PCSC_DATA_NUM], type, sizeof(*type));
    code = APDU_fkchdimg(ctx, apdu_in, in_len, apdu_out, &out_len);
    if (code)
	return code;
    memcpy(type, apdu_out, sizeof(*type));
    return 0;
 
}

//Максимальная длина имени, которая гарантированно поместится в апду в шифрованном канале.
static const size_t FKCHDIMG_MAX_PLAIN_APDU_LEN = 230;

static DWORD open_folder(TFKCHDImgContext *ctx, TCHAR * folder, size_t folder_size)
{
    BYTE apdu[256] = {0x00, SELECT_INS, SELECT_FOLDER_P1};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;
    size_t offset = 0;
    DWORD code;

    if (!folder || (folder_size == 0))
	return 0;
    if (folder_size > FKCHDIMG_MAX_PLAIN_APDU_LEN - 1)
	return (DWORD)SCARD_E_CARD_UNSUPPORTED;

    apdu[PCSC_LC_NUM] = (BYTE)folder_size;
    _2asciicpy((char*)apdu + PCSC_DATA_NUM, folder);
    apdu_len += (folder_size + 1);

    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;
    // достанем параметры аутентификации 
    if (response[offset] == 0x86) {
	offset += 2;	
	if ((response[offset] == 0x20) && (response[offset + 1] == 0x01)) {
	    ctx->cont_params.params.sespake_params.AuthAlgNum = response[offset + 2];
	    offset += 3;
	}
	else
	    return (DWORD)SCARD_E_UNKNOWN_CARD;

	if (ctx->cont_params.params.sespake_params.AuthAlgNum != RDR_FKC_IDG_CP_UNKNOWN) {
	    ctx->cont_params.params.sespake_params.auth_order_length = GetLengthByAlgid(ctx->cont_params.params.sespake_params.AuthAlgNum);
	    if ((response[offset] == 0x21) && (response[offset + 1] == 0x01)) {
		ctx->cont_params.params.sespake_params.ind = response[offset + 2];
		offset += 3;
	    }

	    if ((response[offset] == 0x23) && (response[offset + 1] == RDR_FKC_RNDM_SIZE_512)) {
		memcpy(ctx->cont_params.params.sespake_params.salt, response + offset + 2, RDR_FKC_RNDM_SIZE_512);
		offset += (2 + RDR_FKC_RNDM_SIZE_512);
	    }
	}
    }
    return (DWORD)ERROR_SUCCESS;
}

static DWORD get_algid_info_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAlgIds * algids = (TReaderInfoAlgIds *)info;
    DWORD code = ERROR_SUCCESS;
    BYTE apdu_in[256] = {0x00, GET_DATA_INS, GET_DATA_P1, GET_DATA_ALGID_INFO_P2};
    BYTE apdu_out[256] = {0};
    size_t in_len = PCSC_LC_NUM;
    size_t out_len = 256;
    size_t algs_len = 0;
    code = APDU_fkchdimg(ctx, apdu_in, in_len, apdu_out, &out_len);
    if (code)
	return code;
    algs_len = (size_t)apdu_out[0];
    if (algids->algs == NULL) {
	algids->size = algs_len;
	return code;
    }
    else if (algids->size < algs_len) {
	algids->size = algs_len;
	code = (DWORD)ERROR_MORE_DATA;
	return code;
    }
    else {
	algids->size = algs_len;
	for (int i = 0; i < (int)algs_len; i++) {
	    algids->algs[i] = (TRdrFkcEllipticPointParam)apdu_out[i+1];
	}
	return 0;
    }
}

static DWORD get_available_length_rsa_fkchdimg(TSupSysContext* context, TSupSysInfo* info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    TReaderAvailableRsaLength* inf = (TReaderAvailableRsaLength*)info;
    DWORD code = ERROR_SUCCESS;
    BYTE apdu_in[256] = { 0x00, GET_DATA_INS, GET_DATA_P1, GET_DATA_AVAILABLE_LENGTH_P2 };
    BYTE apdu_out[256] = { 0 };
    size_t in_len = PCSC_LC_NUM;
    size_t out_len = 256;
    size_t size = 0;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderAvailableRsaLength);
    code = APDU_fkchdimg(ctx, apdu_in, in_len, apdu_out, &out_len);
    if (code)
	return code;

    size = (size_t)apdu_out[0];

    inf->increment_bits = 0;
    inf->min_key_bits = apdu_out[1]; //в apdu нам передают байты
    inf->max_key_bits = apdu_out[1]; //переведем после нахождения ограничений
    for (int i = 1; i < (int)size; i++) {
	if (apdu_out[i + 1] < inf->min_key_bits) {
	    inf->min_key_bits = apdu_out[i + 1];
	}
	if (apdu_out[i + 1] > inf->max_key_bits) {
	    inf->max_key_bits = apdu_out[i + 1];
	}
    }
    inf->min_key_bits <<= 3; //перевели в биты
    inf->max_key_bits <<= 3;
    return code;
}

static DWORD create_folder(TFKCHDImgContext *ctx, TCHAR * folder, size_t folder_len)
{
    DWORD code;
    BYTE apdu[256] = {0x00, CREATE_INS};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_DATA_NUM;

    // создадим FCP
    // сначала положим имя папки
    apdu[apdu_len++] = 0x85;
    apdu[apdu_len++] = 1 + (BYTE)folder_len;
    apdu[apdu_len++] = 1; // признак того, что мы создаем папку, а не файл
    _2asciicpy((char*)apdu + apdu_len, folder);
    apdu_len += (BYTE)folder_len;

    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;

    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;

    return open_folder(ctx, folder, folder_len);
}

static DWORD folder_open_fkchdimg(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    TReaderInfoFolderOpen *inf = (TReaderInfoFolderOpen*)info;
    if (inf->mode.o_create)
	return create_folder(ctx, inf->name.text, inf->name.length);
    return open_folder(ctx, inf->name.text, inf->name.length);
}

static DWORD set_auth_info_fkchdimg(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAuthInfo * teke = (TReaderInfoAuthInfo *)info;
    DWORD code = ERROR_SUCCESS;
    BYTE apdu[256] = {0x00,  CHANGE_REF_DATA_INS, CHANGE_REF_DATA_P1, CHANGE_REF_DATA_SESPAKE_INFO_P2};
    BYTE response[256] = {0};
    size_t out_length = 256;
    size_t apdu_len = PCSC_LC_NUM;
    TAuthParams12 * auth_params;
    size_t auth_coord = 0;

    if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT) {
	auth_params = &ctx->root_params;
	apdu[PCSC_P2_NUM] |= CHANGE_REF_DATA_SESPAKE_ROOT_P2;
    }
    else if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_CONT) {
	auth_params = &ctx->cont_params;
	apdu[PCSC_P2_NUM] |= CHANGE_REF_DATA_SESPAKE_CONT_P2;
    }
    else if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK) {
	auth_params = &ctx->puk_params;
	apdu[PCSC_P2_NUM] |= CHANGE_REF_DATA_SESPAKE_PUK_P2;
    }
    else
	return (DWORD)ERROR_INVALID_PARAMETER;

    apdu_len++;
    apdu[apdu_len] = (BYTE)teke->info.info_sespake.flags;
    apdu_len++;

    if (teke->info.info_sespake.flags & 1) {
	auth_coord = GetLengthByAlgid(teke->info.info_sespake.group_id);
	apdu[apdu_len] = (BYTE)teke->info.info_sespake.group_id;
	apdu_len++;
    }
    if (teke->info.info_sespake.flags & 2) {
	apdu[apdu_len] = teke->info.info_sespake.ind;
	apdu_len++;
	memcpy(apdu + apdu_len, teke->info.info_sespake.salt, RDR_FKC_RNDM_SIZE_512);
	apdu_len += RDR_FKC_RNDM_SIZE_512;
    }
    if (teke->info.info_sespake.flags & 4) {
	memcpy(apdu + apdu_len, teke->info.info_sespake.Qpw->x, auth_coord);
	apdu_len += auth_coord;
	memcpy(apdu + apdu_len, teke->info.info_sespake.Qpw->y, auth_coord);
	apdu_len += auth_coord;
    }

    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;
    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_length);
    if (code)
	return code;
    if (teke->info.info_sespake.flags & 1) {
	auth_params->params.sespake_params.AuthAlgNum = teke->info.info_sespake.group_id;
	auth_params->params.sespake_params.auth_order_length = auth_coord;
    }
    if (teke->info.info_sespake.flags & 2) {
	memcpy(auth_params->params.sespake_params.salt, teke->info.info_sespake.salt, RDR_FKC_RNDM_SIZE_512);
	auth_params->params.sespake_params.ind = teke->info.info_sespake.ind;
    }
    return 0;
}

static DWORD get_unique_fkchdimg(TSupSysContext *context, TSupSysInfo* info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    TSupSysInfoText * inf = (TSupSysInfoText*)info;
    DWORD code;
    BYTE apdu[256] = { 0x00, GET_DATA_INS, GET_DATA_P1, GET_DATA_UNIQUE_P2 };
    BYTE response[256] = { 0 };
    size_t out_len = 256;
    code = APDU_fkchdimg(ctx, apdu, PCSC_LC_NUM, response, &out_len);
    if (code)
	return code;
    if (!inf->length) {
	inf->length = out_len;
	return 0;
    }
    if (inf->length < out_len) {
	inf->length = out_len;
	return (DWORD)ERROR_MORE_DATA;
    }
    if (inf->text) {
	_ascii2ncpy(inf->text, (char*)response, out_len);
	inf->text[out_len] = _TEXT('\0');
    }
    inf->length = out_len;
    return 0;
}
#define FKCHDIMG_MAX_CONTAINERS 32

static DWORD fkchdimg_create_new_short_name(TFKCHDImgContext *ctx, TCHAR* name_prototype)
{
    int count;
    unsigned prlen;

    name_prototype[FKCHDIMG_SHORT_NAME_PREFIX] = TEXT('\0');
    prlen = (unsigned) _tcslen(name_prototype);
    for (count = 0; count < FKCHDIMG_MAX_CONTAINERS; count++) {
	DWORD code;
	TReaderInfoFolderOpen info;
	const int polen =
	    _sntprintf(&name_prototype[prlen], FKCHDIMG_SHORT_NAME_MAX_LEN+1 - prlen, TEXT("%d"), count);
	if(polen+prlen >= FKCHDIMG_SHORT_NAME_MAX_LEN+1)
	    return (DWORD) NTE_NO_MEMORY;

	info.name.text = name_prototype;
	info.name.length = polen + prlen;
	info.mode.o_create = 0;
	code = folder_open_fkchdimg(ctx, &info);
	if (code == (DWORD) ERROR_FILE_NOT_FOUND) {
	    // если папка не открылась, значит ее можно будет создать
	    return ERROR_SUCCESS;
	}
	if (code)
	    return code;
    }
    return (DWORD)ERROR_FILE_NOT_FOUND;
}

static DWORD get_next_cont(TFKCHDImgContext *ctx, BOOL isFirst, TCHAR* name, size_t max_name_length)
{
    // перечисляем существующие папки
    BYTE apdu[256] = { 0x00, SELECT_INS, SELECT_ENUM_P1 };
    size_t apdu_len = PCSC_DATA_NUM;
    BYTE response[256] = { 0x00 };
    size_t response_length = 256;
    DWORD code;
    apdu[PCSC_P2_NUM] = isFirst ? SELECT_ENUM_OPEN_P2 : SELECT_ENUM_NEXT_P2;

    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &response_length);
    if (code)
	return code;
    if (response_length < max_name_length)
	_ascii2cpy(name, (char*)response);

    return ERROR_SUCCESS;
}

static DWORD get_default_fkchdimg(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TSupSysInfoText * name = (TSupSysInfoText*)info;

    if (!name->text) {
	name->length = MAX_CONTAINER_NAME_LEN;
	return ERROR_SUCCESS;
    }
    BYTE apdu[256] = { 0x00, GET_DATA_INS, GET_DATA_P1, GET_DATA_DEFAULT_FOLDER_P2 };
    BYTE response[256] = { 0 };
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;
    const DWORD err = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (err)
	return err;
    if (out_len == 0 || out_len > name->length)
	return (DWORD)ERROR_NOT_SUPPORTED;
    _ascii2ncpy(name->text, (char*)response, out_len);
    name->text[out_len] = 0;
    name->length = _tcslen(name->text);
    return ERROR_SUCCESS;
}

static DWORD set_default_fkchdimg(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    TSupSysInfoText* name = (TSupSysInfoText*)info;
    BYTE apdu[256] = { 0x00, PUT_DATA_INS, PUT_DATA_P1, PUT_DATA_DEFAULT_P2 };
    BYTE response[256] = { 0 };
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;
    _2asciicpy((char*)(apdu + PCSC_DATA_NUM), name->text);
    apdu[PCSC_LC_NUM] = (BYTE)name->length;
    apdu_len += (1 + name->length);
    return APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
}
 
static DWORD restore_default_root_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    BYTE resp[256];
    size_t resp_len = 256;
    BYTE apdu[256] = {0x00, CHANGE_REF_DATA_INS, CHANGE_REF_DATA_P1, CHANGE_REF_DATA_RESET_P2};
    DWORD err;
    size_t apdu_len = PCSC_LC_NUM;
    UNUSED(info);
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    if ((ctx->root_params.auth_type&AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SESPAKE)
	apdu[PCSC_P2_NUM] = (apdu[PCSC_P2_NUM] | CHANGE_REF_DATA_SESPAKE_INFO_P2 | CHANGE_REF_DATA_SESPAKE_ROOT_P2);
    else  if ((ctx->root_params.auth_type&AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SIMPLE) {
	apdu[PCSC_P2_NUM] = (apdu[PCSC_P2_NUM] | CHANGE_REF_DATA_PIN_P2);
	apdu[PCSC_DATA_NUM] = AUTH_TYPE_TYPE_ROOT;
	apdu[PCSC_LC_NUM] = 1;
	apdu_len += 2;
    }
    else return (DWORD)NTE_NOT_SUPPORTED;
    err = APDU_fkchdimg(ctx, apdu, apdu_len, resp, &resp_len);
    if (err)
	return err;
    // переспросим свойства рута после его сброса
    return select_applet_fkchdimg(context, (TSupSysInfo*) &ctx->applet_num);
}

static DWORD first_step_2012_fkchdimg(TFKCHDImgContext * ctx, TReaderInfoAuthChallenge * chal)
{
    BYTE apdu[256] = {0x00, SESPAKE_INS};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;
    DWORD code;
    TAuthParams12 * auth_params;

    apdu[PCSC_P1_NUM] |= SESPAKE_P1_2012;
    apdu[PCSC_P1_NUM] |= SESPAKE_P1_STEP_ID_1;

    if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT) {
	auth_params = &ctx->root_params;
	apdu[PCSC_P1_NUM] |= SESPAKE_P1_ROOT;
    }
    else if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK) {
	auth_params = &ctx->puk_params;
	apdu[PCSC_P1_NUM] |= SESPAKE_P1_PUK;
    }
    else if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_CONT) {
	auth_params = &ctx->cont_params;
	apdu[PCSC_P1_NUM] |= SESPAKE_P1_CONT;
    }
    else
	return (DWORD)ERROR_INVALID_PARAMETER;

    apdu[PCSC_P2_NUM] = SESPAKE_P2_NEW_TRID;

    apdu_len++;
    memcpy(apdu + apdu_len, (BYTE*)&chal->transaction_id, sizeof(TRdrFkcTrID));
    apdu_len += sizeof(TRdrFkcTrID);
    memcpy(apdu + apdu_len, chal->to_FKC.first.u1->x, auth_params->params.sespake_params.auth_order_length);
    apdu_len += auth_params->params.sespake_params.auth_order_length;
    memcpy(apdu + apdu_len, chal->to_FKC.first.u1->y, auth_params->params.sespake_params.auth_order_length);
    apdu_len += auth_params->params.sespake_params.auth_order_length;

    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;

    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;

    memcpy(chal->to_CSP.first.u2->x, response, auth_params->params.sespake_params.auth_order_length);
    memcpy(chal->to_CSP.first.u2->y, response + auth_params->params.sespake_params.auth_order_length, auth_params->params.sespake_params.auth_order_length);

    return 0;
}

static DWORD second_step_2012_fkchdimg(TFKCHDImgContext * ctx, TReaderInfoAuthChallenge * chal)
{
    BYTE apdu[256] = {0x00,  SESPAKE_INS};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;
    DWORD code;

    apdu[PCSC_P1_NUM] |= SESPAKE_P1_2012;
    if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	apdu[PCSC_P1_NUM] |= SESPAKE_P1_ROOT;
    else if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK) 
	apdu[PCSC_P1_NUM] |= SESPAKE_P1_PUK;
    else if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_CONT)
	apdu[PCSC_P1_NUM] |= SESPAKE_P1_CONT;
    else
	return (DWORD)ERROR_INVALID_PARAMETER;

    apdu[PCSC_P1_NUM] |= SESPAKE_P1_STEP_ID_2;

    apdu_len++;
    memcpy(apdu + PCSC_DATA_NUM, &chal->transaction_id, sizeof(TRdrFkcTrID));
    apdu_len += sizeof(TRdrFkcTrID);

    memcpy(apdu + apdu_len, chal->to_FKC.second_12.hmacA, RDR_FKC_COORD_SIZE_256);
    apdu_len += RDR_FKC_COORD_SIZE_256;

    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;

    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;

    memcpy(chal->to_CSP.second_12.hmacB, response, RDR_FKC_COORD_SIZE_256);
    return 0;
}

static DWORD folder_clear_fkchdimg(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    UNUSED(info);
    BYTE apdu[256] = {0x00, DELETE_INS, DELETE_FOLDER_P1};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;
    DWORD code;
    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    return code;
}

static DWORD create_file(TFKCHDImgContext *ctx, TCHAR * file_name)
{
    BYTE apdu[256] = {0x00, CREATE_INS};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;

    // создадим FCP
    // положим имя файла и признак того, что это файл
    apdu_len++;
    apdu[apdu_len] = 0x85;
    apdu_len++;
    apdu[apdu_len] = 1 + (BYTE)_tcslen(file_name);
    apdu_len++;
    apdu[apdu_len] = 0; // признак того, что мы создаем файл, а не папку
    apdu_len++;
    _2asciicpy((char*)apdu + apdu_len, file_name);
    apdu_len += (BYTE)_tcslen(file_name);

    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;
    return APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
}

static DWORD open_file(TFKCHDImgContext *ctx, TReaderInfoOpenFlags * mode, TCHAR * file_name)
{
    DWORD code;
    BYTE apdu[256] = {0x00, SELECT_INS, SELECT_FILE_P1};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;

    if (!ctx || !file_name)
	return (DWORD)ERROR_INVALID_PARAMETER;

    size_t file_name_size = _tcslen(file_name) + 1;
    if (file_name_size >= sizeof(apdu) - PCSC_DATA_NUM) {
	return (DWORD)ERROR_INVALID_PARAMETER;
    }

    apdu[PCSC_P2_NUM] = (mode->o_create ? 1 : 0) | ((mode->o_write ? 1 : 0) << 1) | ((mode->o_read ? 1 : 0) << 2); /////TODO!!!
    apdu[PCSC_LC_NUM] = (BYTE)_tcslen(file_name);
#if !defined(UNICODE)
    memcpy(apdu + PCSC_DATA_NUM, file_name, file_name_size);
#else
    _2asciincpy((char *)apdu + PCSC_DATA_NUM, file_name, file_name_size);
#endif
    apdu_len += (DWORD)(apdu[PCSC_LC_NUM] + 1);

    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;

    if (out_len == 0)
	return (DWORD)SCARD_E_UNKNOWN_CARD;

    if ((response[0] == 0x81) && (response[1] == 0x02)) {
	ctx->file_length = ((size_t)response[2] << 8) | (size_t)response[3];
	if (ctx->file_length == 0xFFFF)
	    ctx->file_length = (size_t)-1;
    }
    return (DWORD)ERROR_SUCCESS;
}

static DWORD open_fkchdimg(TSupSysContext* context, TSupSysInfo* info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    TReaderInfoOpen* inf = (TReaderInfoOpen*)info;
    SUPSYS_PRE(inf->mode_bits >= READER_MODEFLAG_BITS);
    SUPSYS_PRE(inf->name.length);
    SUPSYS_PRE_STRING_PTRS(inf->name.text, inf->name.length);


    DWORD code;
    if (inf->mode.o_create) {
	code = create_file(ctx, inf->name.text);
	if (code)
	    return code;
    }
    code = open_file(ctx, &inf->mode, inf->name.text);
    if (code)
	return code;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD unlink_fkchdimg(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoUnlink *inf = (TReaderInfoUnlink*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    BYTE apdu[256] = {0x00,  DELETE_INS, DELETE_FILE_P1};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;
    DWORD code;
    TReaderInfoOpenFlags mode;
    mode.o_write = 1;
    mode.o_read = 1;
    mode.o_create = 0; // не нужно создавать файл, если мы хотим его же удалить

    SUPSYS_PRE_STRING_PTRS(inf->name.text, inf->name.length);
    code = open_file(ctx, &mode, inf->name.text);

    // нет файла - возвращаем ОК
    if (code == ERROR_FILE_NOT_FOUND)
	return (DWORD)ERROR_SUCCESS;
    else if (code)
	return code;

    // открыли файл - можно и удалить
    return APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
}

static DWORD clear_tries_fkchdimg(TSupSysContext* context, TSupSysInfo * info)
{
    TRdrLoginInfoType auth_type = *(TRdrLoginInfoType*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    BYTE apdu[256] = {0x00, CLEAR_TRIES_INS, 0x00, 0x00, 0x01};
    size_t apdu_len = PCSC_DATA_NUM;
    BYTE resp[256];
    size_t resp_len = 0;
    apdu[apdu_len++] = (BYTE)auth_type;
    return APDU_fkchdimg(ctx, apdu, apdu_len, resp, &resp_len);
}

static DWORD read_fkchdimg(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoRead *inf = (TReaderInfoRead*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_WRITE_PTRS(inf->info.info, inf->info.length);
    SUPSYS_PRE(inf->from <= 0x7fff);

    BYTE apdu[261] = {0x00,  READ_INS};
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code;
    size_t length = 200;

    apdu[PCSC_P1_NUM] = (inf->from >> 8) & 0xFF;
    apdu[PCSC_P2_NUM] = inf->from & 0xFF;

    if (inf->info.length < length)
	length = (BYTE)inf->info.length;

    code = APDU_fkchdimg(ctx, apdu, apdu_len, inf->info.info, &length);
    if (code)
	return code;

    inf->info.length -= length;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD write_fkchdimg(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoWrite *inf = (TReaderInfoWrite*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE(inf->from <= LONG_MAX);
    SUPSYS_PRE(inf->info.length <= LONG_MAX);
    SUPSYS_PRE_READ_PTRS(inf->info.info, inf->info.length);

    BYTE apdu[256] = {0x00,  WRITE_INS};
    size_t out_len = 2;
    size_t apdu_len = PCSC_LC_NUM;
    BYTE response[256] = {0};
    DWORD code;
    size_t written;
    BYTE length = 200;

    apdu[PCSC_P1_NUM] = (inf->from >> 8) & 0xFF;
    apdu[PCSC_P2_NUM] = inf->from & 0xFF;

    if (inf->info.length < length)
	length = (BYTE)inf->info.length;

    apdu[PCSC_LC_NUM] = (BYTE)length;
    apdu_len++;
    memcpy(apdu + PCSC_DATA_NUM, inf->info.info, length);
    apdu_len += length;
    // Проверим длину файла, фактически, наличие файла

    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;
    written = (size_t)((response[0] << 8) | response[1]);
    inf->info.length -= written;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD chsize_fkchdimg(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoChSize *inf = (TReaderInfoChSize*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    DWORD code;
    BYTE apdu[256] = {0x00, SET_LENGTH_INS};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;

    apdu_len++;
    apdu[PCSC_DATA_NUM] = ((*inf) >> 8) & 0xFF;
    apdu[PCSC_DATA_NUM + 1] = *inf & 0xFF;
    apdu_len += 2;
    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;
    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;

    return ERROR_SUCCESS;
}

static BYTE set_oid_dh(char *oid, TRdrFkcEllipticPointParam group_id)
{
    BYTE is_oid_dh = 0;
    if (group_id == RDR_FKC_IDG_CP_A_PARAMSET || group_id == RDR_FKC_IDG_CP_C_PARAMSET) {
	if (!strcmp(oid, szOID_GostR3410_2001_CryptoPro_XchA_ParamSet) ||
	    !strcmp(oid, szOID_GostR3410_2001_CryptoPro_XchB_ParamSet))
	    is_oid_dh = 1;
    }
    return is_oid_dh;
}

static DWORD get_oid_dh(char *oid, BYTE is_oid_dh, TRdrFkcEllipticPointParam group_id)
{
    switch (group_id) {
    case RDR_FKC_IDG_CP_B_PARAMSET:
	strcpy(oid, szOID_GostR3410_2001_CryptoPro_B_ParamSet);
	break;
    case RDR_FKC_IDG_CP_A_PARAMSET:
	if (is_oid_dh)
	    strcpy(oid, szOID_GostR3410_2001_CryptoPro_XchA_ParamSet);
	else
	    strcpy(oid, szOID_GostR3410_2001_CryptoPro_A_ParamSet);
	break;
    case RDR_FKC_IDG_CP_C_PARAMSET:
	if (is_oid_dh)
	    strcpy(oid, szOID_GostR3410_2001_CryptoPro_XchB_ParamSet);
	else
	    strcpy(oid, szOID_GostR3410_2001_CryptoPro_C_ParamSet);
	break;
    case RDR_FKC_IDG_CP_A_256_PARAMSET:
	strcpy(oid, szOID_tc26_gost_3410_12_256_paramSetA);
	break;
    case RDR_FKC_IDG_CP_A_512_PARAMSET:
	strcpy(oid, szOID_tc26_gost_3410_12_512_paramSetA);
	break;
    case RDR_FKC_IDG_CP_B_512_PARAMSET:
	strcpy(oid, szOID_tc26_gost_3410_12_512_paramSetB);
	break;
    case RDR_FKC_IDG_CP_C_512_PARAMSET:
	strcpy(oid, szOID_tc26_gost_3410_12_512_paramSetC);
	break;
    case RDR_FKC_IDG_NIST_PRIME_192_V1:
	strcpy(oid, szOID_ECC_CURVE_P192);
	break;
    case RDR_FKC_IDG_NIST_SECP_224_R1:
	strcpy(oid, szOID_ECC_CURVE_P224);
	break;
    case RDR_FKC_IDG_NIST_PRIME_256_V1:
	strcpy(oid, szOID_ECC_CURVE_P256);
	break;
    case RDR_FKC_IDG_NIST_SECP_384_R1:
	strcpy(oid, szOID_ECC_CURVE_P384);
	break;
    case RDR_FKC_IDG_NIST_SECP_521_R1:
	strcpy(oid, szOID_ECC_CURVE_P521);
	break;
    case RDR_FKC_IDG_SECP_256_K1:
	strcpy(oid, szOID_ECC_CURVE_SECP256K1);
	break;
    default:
	return (DWORD)NTE_BAD_KEYSET;
    }
    return (DWORD)ERROR_SUCCESS;
}

static DWORD new_key_rsa_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderFkcRsaKeyGen *inf = (TReaderFkcRsaKeyGen*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    BYTE apdu[256 + 5] = { 0x00,  GENERATE_KEY_INS, GENERATE_KEY_P1_RSA };
    BYTE response[256 + 2] = { 0 };
    size_t out_len = 256;
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code = ERROR_SUCCESS;
    unsigned long blob_len = 0;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcRsaKeyGen);
    //// теперь положим alg_id, is_able_dh, ...
    apdu[apdu_len++] = 0x86;
    apdu[apdu_len++] = 0x6; // в подтегах два однобайтовых значения
    apdu[apdu_len++] = 0x30;
    apdu[apdu_len++] = 1; //длина key_type
    apdu[apdu_len++] = (BYTE)inf->key_type;
    apdu[apdu_len++] = 0x21;
    apdu[apdu_len++] = 1; //длина key_len
    apdu[apdu_len++] = (BYTE)inf->rsa_len;
    apdu[apdu_len++] = 0x22;
    apdu[apdu_len++] = sizeof(inf->public_exp); //длина открытой экспоненты
    memcpy(apdu + apdu_len, &inf->public_exp, sizeof(inf->public_exp));
    apdu_len += sizeof(inf->public_exp);
    apdu[apdu_len++] = 0x23;
    apdu[apdu_len++] = sizeof(inf->alg_id); //длина номера алгоритма
    memcpy(apdu + apdu_len, &inf->alg_id, sizeof(inf->alg_id));
    apdu_len += sizeof(inf->alg_id);
    apdu[apdu_len++] = 0x25;
    apdu[apdu_len++] = 1; //длина is_able_dh
    apdu[apdu_len++] = inf->is_able_dh ? 1 : 0;
    apdu[apdu_len++] = 0x28;
    apdu[apdu_len++] = 1; //длина permissions
    apdu[apdu_len++] = (inf->permissions & CRYPT_FORCE_KEY_PROTECTION_HIGH) ? 1 : 0;

    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;
    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;

    memcpy(&blob_len, response, sizeof(blob_len)); //-V512
    if (out_len > (size_t)(blob_len + sizeof(blob_len))) {
	inf->index = response[(size_t)blob_len + sizeof(blob_len)];
    }
    DWORD rsa_struct_size = sizeof(*(inf->public_key));
    //для TRdrAsn1BlobType_RSA_pubkey выходная структура равна TRdrFkcRsaKey
    return ctx->decode_asn1_fun(
	ctx->prov_callctx,
	TRdrAsn1BlobType_RSA_pubkey, 
	response + sizeof(blob_len),
	(DWORD) blob_len, 
	inf->public_key, 
	&rsa_struct_size);

}

static DWORD new_key_fkchdimg(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderFkcKeyGen *inf = (TReaderFkcKeyGen*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcKeyGen);
    BYTE apdu[256 + 5] = {0x00,  GENERATE_KEY_INS};
    BYTE response[256 + 2] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code;
    size_t coord_len;
    
    //// теперь положим alg_id, is_able_dh, ...
    apdu[apdu_len++] = 0x86;
    apdu[apdu_len++] = 0x6; // в подтегах два однобайтовых значения
    apdu[apdu_len++] = 0x20;
    apdu[apdu_len++] = 1; //длина key_type
    apdu[apdu_len++] = (BYTE)inf->key_type;
    apdu[apdu_len++] = 0x21;
    apdu[apdu_len++] = 1; //длина ID
    apdu[apdu_len++] = (BYTE)inf->group_id;
    apdu[apdu_len++] = 0x22;
    apdu[apdu_len++] = 1; //длина признака 2001 ГОСТ
    apdu[apdu_len++] = (BYTE)((inf->alg_type == TKeyAlgType_2001) ? 1 : 0);
    apdu[apdu_len++] = 0x23;
    apdu[apdu_len++] = sizeof(inf->alg_id); //длина номера алгоритма
    memcpy(apdu + apdu_len, &inf->alg_id, sizeof(inf->alg_id));
    apdu_len += sizeof(inf->alg_id);
    apdu[apdu_len++] = 0x24;
    apdu[apdu_len++] = 1; //длина oid_dh
    apdu[apdu_len++] = set_oid_dh(inf->oid, inf->group_id);
    apdu[apdu_len++] = 0x25;
    apdu[apdu_len++] = 1; //длина is_able_dh
    apdu[apdu_len++] = inf->is_able_dh ? 1 : 0;

    apdu[apdu_len++] = 0x28;
    apdu[apdu_len++] = 1; //длина permissions
    apdu[apdu_len++] = (inf->permissions & CRYPT_FORCE_KEY_PROTECTION_HIGH) ? 1 : 0;

    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;
    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;

    coord_len = get_coord_length_by_algid(inf->group_id);
    memcpy(inf->public_key->x, response, coord_len);
    memcpy(inf->public_key->y, response + coord_len, coord_len);
    if (out_len > (size_t)(2 * coord_len))
	inf->index = response[2 * coord_len];
    return (DWORD)ERROR_SUCCESS;
}

static DWORD key_set_fkchdimg(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderFkcKeySet *inf = (TReaderFkcKeySet*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    BYTE apdu[256] = {0x00,  CHANGE_REF_DATA_INS, CHANGE_REF_DATA_P1, CHANGE_REF_DATA_PRIV_KEY_P2};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code;
    apdu[PCSC_P2_NUM] |= CHANGE_REF_DATA_PRIV_KEY_P2_2012;
    if (inf->step == TSetKeyStep_second)
	apdu[PCSC_P2_NUM] |= CHANGE_REF_DATA_PRIV_KEY_P2_2012_SECOND;

    // подобие TLV без внешнего тега
    apdu[apdu_len++] = 0x31;
    apdu[apdu_len++] = (BYTE)inf->key_length;
    memcpy_rev(apdu + apdu_len, inf->dfkc, (size_t)inf->key_length);
    apdu_len += (size_t)inf->key_length;

    if (inf->step == TSetKeyStep_first) {
	//// теперь положим alg_id, is_able_dh, ...
	apdu[apdu_len++] = 0x86;
	apdu[apdu_len++] = 0x3; // в подтегах два однобайтовых значения
	apdu[apdu_len++] = 0x20;
	apdu[apdu_len++] = 1; //длина key_type
	apdu[apdu_len++] = (BYTE)inf->key_type;
	apdu[apdu_len++] = 0x21;
	apdu[apdu_len++] = 1; //длина ID
	apdu[apdu_len++] = (BYTE)inf->group_id;
	apdu[apdu_len++] = 0x22;
	apdu[apdu_len++] = 1; //длина признака 2001 ГОСТ
	apdu[apdu_len++] = (BYTE)((inf->alg_type == TKeyAlgType_2001) ? 1 : 0);
	apdu[apdu_len++] = 0x23;
	apdu[apdu_len++] = sizeof(inf->alg_id); //длина номера алгоритма
	memcpy(apdu + apdu_len, &inf->alg_id, sizeof(inf->alg_id));
	apdu_len += sizeof(inf->alg_id);
	apdu[apdu_len++] = 0x24;
	apdu[apdu_len++] = 1; //длина oid_dh
	apdu[apdu_len++] = set_oid_dh(inf->oid, inf->group_id);
	apdu[apdu_len++] = 0x25;
	apdu[apdu_len++] = 1; //длина is_able_dh
	apdu[apdu_len++] = inf->is_able_dh ? 1 : 0;
	apdu[apdu_len++] = 0x28;
	apdu[apdu_len++] = 1; //длина is_able_dh
	apdu[apdu_len++] = (inf->permissions & CRYPT_FORCE_KEY_PROTECTION_HIGH) ? 1 : 0;
    }
    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;
    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;
    if (inf->step == TSetKeyStep_second) {
	if (out_len > 0) {
	    inf->index = response[0];
	}
    }
    return (DWORD)ERROR_SUCCESS;
}

static DWORD signature_fkchdimg(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcSignInfo * inf = (TReaderFkcSignInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcSignInfo);
    BYTE apdu[256 + 2] = {0x00,  PERF_SEC_OPER_INS, PERF_SEC_OPER_GENERATE_SIGNATURE_P1, PERF_SEC_OPER_GENERATE_SIGNATURE_P2_SIMPLE};
    BYTE response[256 + 2] = {0};
    size_t out_len = 256;
    size_t real_mod_len = 0;
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code;

    apdu[apdu_len++] = (BYTE)inf->key_type;
    apdu[apdu_len++] = (BYTE)inf->index;
    memcpy(apdu + apdu_len, inf->Simple_Sign.e, inf->Simple_Sign.e_length);
    apdu_len += inf->Simple_Sign.e_length;
    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;

    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;
    real_mod_len = out_len / 2;
    memcpy(inf->Simple_Sign.r, response, real_mod_len);
    inf->Simple_Sign.r_length = real_mod_len;
    memcpy(inf->Simple_Sign.s, response + real_mod_len, real_mod_len);
    inf->Simple_Sign.s_length = real_mod_len;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD exptmod_rsa_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcRsaExptmodInfo *inf = (TReaderFkcRsaExptmodInfo *)info;
    BYTE apdu[256 + 2] = { 0x00,  PERF_SEC_OPER_INS, PERF_SEC_OPER_GENERATE_EXPTMOD_RSA_P1,
	PERF_SEC_OPER_GENERATE_SIGNATURE_P2_SIMPLE };
    BYTE response[256 + 2] = { 0 };
    size_t out_len = 256;
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code = ERROR_SUCCESS;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcRsaExptmodInfo);
    apdu[apdu_len++] = (BYTE)inf->key_type;
    apdu[apdu_len++] = (BYTE)inf->index;
    apdu[apdu_len++] = (BYTE)(inf->hash_alg == 0);
    memcpy(apdu + apdu_len, inf->Simple_Sign.e, inf->Simple_Sign.e_length);
    apdu_len += inf->Simple_Sign.e_length;

    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;
    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;

    memcpy(inf->Simple_Sign.s, response, inf->Simple_Sign.e_length);
    inf->Simple_Sign.s_length = inf->Simple_Sign.e_length;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD weak_signature_first_fkchdimg(TFKCHDImgContext *ctx, TReaderFkcWeakSignFirstInfo * inf)
{
    BYTE apdu[256 + 2] = { 0x00,  PERF_SEC_OPER_INS, PERF_SEC_OPER_GENERATE_SIGNATURE_P1, PERF_SEC_OPER_GENERATE_SIGNATURE_P2_WEAK_SIMPLE_1 };
    BYTE response[256 + 2] = { 0 };
    size_t out_len = 256;
    size_t real_mod_len = 0;
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code;

    memcpy(apdu + apdu_len, (BYTE*)&inf->transaction_id, sizeof(TRdrFkcTrID));
    apdu_len += sizeof(TRdrFkcTrID);
    apdu[apdu_len++] = (BYTE)inf->params.key_type;
    apdu[apdu_len++] = (BYTE)inf->params.index;
    memcpy(apdu + apdu_len, inf->params.Simple_Sign.e, inf->params.Simple_Sign.e_length);
    apdu_len += inf->params.Simple_Sign.e_length;
    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;

    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;
    real_mod_len = out_len / 3;
    memcpy(inf->params.Simple_Sign.r, response, real_mod_len);
    inf->params.Simple_Sign.r_length = real_mod_len;
    memcpy(inf->params.Simple_Sign.s, response + real_mod_len, real_mod_len);
    inf->params.Simple_Sign.s_length = real_mod_len;
    memcpy(inf->w, response + 2 * real_mod_len, real_mod_len);
    inf->w_length = real_mod_len;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD weak_signature_second_fkchdimg(TFKCHDImgContext *ctx, TReaderFkcWeakSignSecondInfo * inf)
{
    BYTE apdu[256 + 2] = { 0x00,  PERF_SEC_OPER_INS, PERF_SEC_OPER_GENERATE_SIGNATURE_P1, PERF_SEC_OPER_GENERATE_SIGNATURE_P2_WEAK_SIMPLE_2 };
    BYTE response[256 + 2] = { 0 };
    size_t out_len = 256;
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code;

    memcpy(apdu + apdu_len, (BYTE*)&inf->transaction_id, sizeof(TRdrFkcTrID));
    apdu_len += sizeof(TRdrFkcTrID);
    memcpy(apdu + apdu_len, inf->l, inf->l_length);
    apdu_len += inf->l_length;
    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;

    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;
    memcpy(inf->v, response, out_len);
    inf->v_length = out_len;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD dh_2012_fkchdimg(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderAgreeInfo * inf = (TReaderAgreeInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    BYTE apdu[256 + 5] = {0x00,  PERF_SEC_OPER_INS, PERF_SEC_OPER_DH_P1};
    BYTE response[256 + 2] = {0};
    size_t out_len = 256 + 2;
    size_t apdu_len = PCSC_DATA_NUM;
    DWORD code;

    if (inf->to_CSP.key_length == EXCHANGE_KEY_512_LENGTH)
	apdu[3] = PERF_SEC_OPER_DH_512_P2;

    apdu[apdu_len++] = (BYTE)inf->key_type;
    apdu[apdu_len++] = (BYTE)inf->to_FKC.index;
    if (inf->to_FKC.ukm_length > 0) {
	apdu[apdu_len++] = (BYTE)inf->to_FKC.ukm_length;
	memcpy(apdu + apdu_len, inf->to_FKC.ukm, inf->to_FKC.ukm_length);
	apdu_len += inf->to_FKC.ukm_length;
    }
    memcpy(apdu + apdu_len, inf->to_FKC.Qb->x, inf->to_FKC.Qb_coord_size);
    apdu_len += inf->to_FKC.Qb_coord_size;
    memcpy(apdu + apdu_len, inf->to_FKC.Qb->y, inf->to_FKC.Qb_coord_size);
    apdu_len += inf->to_FKC.Qb_coord_size;
    memcpy(apdu + apdu_len, inf->to_FKC.mask, inf->to_FKC.mask_length);
    apdu_len += inf->to_FKC.mask_length;
    apdu[PCSC_LC_NUM] = (BYTE)apdu_len - PCSC_DATA_NUM;

    // получим маскированное значение ключа
    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;
    if (out_len != EXCHANGE_KEY_192_LENGTH && out_len != EXCHANGE_KEY_224_LENGTH &&
	out_len != EXCHANGE_KEY_256_LENGTH && out_len != EXCHANGE_KEY_384_LENGTH &&
	out_len != EXCHANGE_KEY_512_LENGTH && out_len != EXCHANGE_KEY_521_LENGTH)
	return (DWORD)NTE_FAIL;
    memcpy(inf->to_CSP.key, response, out_len);
    inf->to_CSP.key_length = out_len;

    return (DWORD)ERROR_SUCCESS;
}

static DWORD get_pubkey_params_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcPublicKeyGet * inf = (TReaderFkcPublicKeyGet *)info;
    DWORD code;
    BYTE apdu[256] = { 0x00, GET_DATA_INS, GET_DATA_P1, GET_DATA_PUBKEY_PARAM_P2 };
    BYTE apdu_out[256] = { 0 };
    size_t apdu_len = PCSC_DATA_NUM;
    size_t out_len = 256, offset = 0;

    if (inf->key_type != AT_KEYEXCHANGE && inf->key_type != AT_SIGNATURE)
	return (DWORD)ERROR_INVALID_PARAMETER;
    apdu[apdu_len++] = (BYTE)inf->key_type;
    apdu[apdu_len++] = (BYTE)inf->flags.alg_id;
    apdu[apdu_len++] = (BYTE)inf->flags.id_g;
    apdu[apdu_len++] = (BYTE)inf->flags.oid;
    apdu[apdu_len++] = (BYTE)inf->flags.is_able_dh;
    apdu[apdu_len++] = (BYTE)inf->flags.value;
    apdu[apdu_len++] = (BYTE)inf->flags.permissions;
    apdu[PCSC_LC_NUM] = (BYTE)(apdu_len - PCSC_DATA_NUM);
    code = APDU_fkchdimg(ctx, apdu, apdu_len, apdu_out, &out_len);
    if (code)
	return code;

    if (apdu_out[offset] == 0x86) {
	offset += 2;
	if (inf->flags.alg_id) {
	    if ((apdu_out[offset] == 0x20) && (apdu_out[offset + 1] == sizeof(inf->alg_id))) {
		memcpy(&inf->alg_id, &apdu_out[offset + 2], sizeof(inf->alg_id));
		offset += (2 + sizeof(inf->alg_id));
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;
	}
	if (inf->flags.id_g) {
	    if ((apdu_out[offset] == 0x21) && (apdu_out[offset + 1] == 0x01)) {
		inf->id_g = (TRdrFkcEllipticPointParam)apdu_out[offset + 2];
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;
	}
	if (inf->flags.oid) {
	    TRdrFkcEllipticPointParam id_g;
	    if ((apdu_out[offset] == 0x25) && (apdu_out[offset + 1] == 0x01)) {
		id_g = (TRdrFkcEllipticPointParam)apdu_out[offset + 2];
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;
	    if ((apdu_out[offset] == 0x26) && (apdu_out[offset + 1] == 0x01)) {
		code = get_oid_dh(inf->oid, apdu_out[offset + 2], id_g);
		if (code)
		    return code;
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;
	}
	if (inf->flags.is_able_dh) {
	    if ((apdu_out[offset] == 0x27) && (apdu_out[offset + 1] == 0x01)) {
		inf->is_able_dh = apdu_out[offset + 2] ? TRUE : FALSE;
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;
	}
	if (inf->flags.value) {
	    BYTE keyLength = 0;
	    if ((apdu_out[offset] == 0x22) && (apdu_out[offset + 1] == 0x01)) {
		keyLength = apdu_out[offset + 2];
		offset += 3;
		if ((apdu_out[offset] == 0x23) && (apdu_out[offset + 1] == keyLength)) {
		    memcpy(inf->value->x, apdu_out + offset + 2, keyLength);
		    offset += (keyLength + 2);
		}
		else
		    return (DWORD)SCARD_E_UNKNOWN_CARD;
		if ((apdu_out[offset] == 0x24) && (apdu_out[offset + 1] == keyLength)) {
		    memcpy(inf->value->y, apdu_out + offset + 2, keyLength);
		    offset += (keyLength + 2);
		}
		else
		    return (DWORD)SCARD_E_UNKNOWN_CARD;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD; 
	}
	if (inf->flags.permissions) {
	    if ((apdu_out[offset] == 0x28) && (apdu_out[offset + 1] == 0x01)) {
		inf->permissions = apdu_out[offset + 2] ? CRYPT_FORCE_KEY_PROTECTION_HIGH : 0;
		offset += 3;
	    }
	    else
		return (DWORD)SCARD_E_UNKNOWN_CARD;
	}
    }
    else
	return (DWORD)ERROR_FILE_NOT_FOUND;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD get_pubkey_params_rsa_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcRsaPublicKeyGet *inf = (TReaderFkcRsaPublicKeyGet *)info;
    DWORD code = ERROR_SUCCESS;
    BYTE apdu[256] = { 0x00, GET_DATA_INS, GET_DATA_P1, GET_DATA_PUBKEY_PARAM_RSA_P2 };
    BYTE apdu_out[256] = { 0 };
    size_t apdu_len = PCSC_DATA_NUM;
    size_t out_len = 256, offset = 0;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcRsaPublicKeyGet);
    if (inf->key_type != AT_KEYEXCHANGE && inf->key_type != AT_SIGNATURE)
	return (DWORD)ERROR_INVALID_PARAMETER;
    apdu[apdu_len++] = (BYTE)inf->key_type;

    apdu[PCSC_LC_NUM] = (BYTE)(apdu_len - PCSC_DATA_NUM);
    code = APDU_fkchdimg(ctx, apdu, apdu_len, apdu_out, &out_len);
    if (code)
	return code;

    BYTE RsaKeyBlob[RDR_FKC_RSA_MAX_MODULUS_BYTES + 0x40]; //добавляем 0x40, чтобы точно хватило для блоба
    DWORD RsaKeyBlobLen;

    if (apdu_out[offset] == 0x86) {
	offset += 2;
	if ((apdu_out[offset] == 0x22) && (apdu_out[offset + 1] == sizeof(RsaKeyBlobLen))) {
	    memcpy((BYTE *)&RsaKeyBlobLen, apdu_out + offset + 2,
		sizeof(RsaKeyBlobLen));
	    offset += (sizeof(RsaKeyBlobLen) + 2);
	}
	else
	    return (DWORD)SCARD_E_UNKNOWN_CARD;
	if ((apdu_out[offset] == 0x23) && (apdu_out[offset + 1] == RsaKeyBlobLen)) {
	    memcpy(RsaKeyBlob, apdu_out + offset + 2, RsaKeyBlobLen);
	    offset += (RsaKeyBlobLen + 2);
	}
	else
	    return (DWORD)SCARD_E_UNKNOWN_CARD;
	if ((apdu_out[offset] == 0x24) && (apdu_out[offset + 1] == 0x01)) {
	    UNUSED((DWORD)apdu_out[offset + 2]); //раньше нужно было отдельно передавать длину модуля рядом с asn.1-блобом. Теперь это не нужно
	    offset += 3;
	}
	else
	    return (DWORD)SCARD_E_UNKNOWN_CARD;
    }
    else
	return (DWORD)ERROR_FILE_NOT_FOUND;
    
    DWORD rsa_struct_size = sizeof(*(inf->value));
    //для TRdrAsn1BlobType_RSA_pubkey выходная структура равна TRdrFkcRsaKey
    return ctx->decode_asn1_fun(ctx->prov_callctx, TRdrAsn1BlobType_RSA_pubkey, RsaKeyBlob, RsaKeyBlobLen,  inf->value, &rsa_struct_size);
}

static DWORD hash_init_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderFkcHashInit *inf = (TReaderFkcHashInit*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    BYTE apdu[256] = { 0x00, HASH_OPTIONS_INS, HASH_INIT_CTX_P1 };
    BYTE apdu_out[256] = { 0 };
    size_t apdu_len = PCSC_DATA_NUM;
    size_t out_len = 256;
    DWORD code = 0;

    SUPSYS_PRE_INFO(info, TReaderFkcHashInit);
    SUPSYS_PRE_CCONTEXT(context, TFKCHDImgContext);
    memcpy(apdu + apdu_len, &inf->hash_algid, sizeof(inf->hash_algid));
    apdu_len += sizeof(inf->hash_algid);
    apdu[PCSC_LC_NUM] = (BYTE)(apdu_len - PCSC_DATA_NUM);
    code = APDU_fkchdimg(ctx, apdu, apdu_len, apdu_out, &out_len);
    if (code)
	return code;

    return (DWORD)ERROR_SUCCESS;
}

static DWORD hash_data_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderFkcHashData *inf = (TReaderFkcHashData*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    BYTE apdu[256] = { 0x00, HASH_OPTIONS_INS, HASH_DATA_P1 };
    BYTE apdu_out[256] = { 0 };
    size_t apdu_len = PCSC_DATA_NUM;
    size_t out_len = 256;
    BYTE length = 200;
    DWORD code = 0;

    SUPSYS_PRE_INFO(info, TReaderFkcHashData);
    SUPSYS_PRE_CCONTEXT(context, TFKCHDImgContext);

    if (inf->info.length < length)
	length = (BYTE)(inf->info.length);

    apdu[apdu_len++] = length;
    apdu[apdu_len++] = (inf->hashed_len >> 8) & 0xFF;
    apdu[apdu_len++] = inf->hashed_len & 0xFF;
    memcpy(apdu + apdu_len, inf->info.info, length);
    apdu_len += length;
    apdu[PCSC_LC_NUM] = (BYTE)(apdu_len - PCSC_DATA_NUM);
    code = APDU_fkchdimg(ctx, apdu, apdu_len, apdu_out, &out_len);
    if (code)
	return code;

    inf->hashed_len = (size_t)((apdu_out[0] << 8) | apdu_out[1]);
    return (DWORD)ERROR_SUCCESS;
}

static DWORD hash_getval_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderFkcHashGetVal *inf = (TReaderFkcHashGetVal*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    size_t hlength;
    BYTE apdu[256] = { 0x00, HASH_OPTIONS_INS, HASH_GET_VAL_P1 };
    BYTE apdu_out[256] = { 0 };
    size_t apdu_len = PCSC_LC_NUM;
    size_t out_len = 256;
    DWORD code = 0;

    SUPSYS_PRE_INFO(info, TReaderFkcHashGetVal);
    SUPSYS_PRE_CCONTEXT(context, TFKCHDImgContext);

    code = APDU_fkchdimg(ctx, apdu, apdu_len, apdu_out, &out_len);
    if (code)
	return code;

    hlength = apdu_out[0];
    memcpy(inf->hashval, apdu_out + 1, (size_t)hlength);
    inf->hash_len = hlength;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD hash_destroy_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    UNUSED(info);
    UNUSED(context);

    return (DWORD)ERROR_SUCCESS;
}

static DWORD info_folder_enum_open_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    DWORD code = 1; //notnull
    int count = 0;
    TReaderInfoFolderEnum *inf = (TReaderInfoFolderEnum*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;

    SUPSYS_PRE_INFO(info, TReaderInfoFolderEnum);
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    ctx->enum_conts = new (std::nothrow) std::vector<tstring>;
    if (NULL == ctx->enum_conts) {
	return (DWORD)ERROR_NOT_ENOUGH_MEMORY;
    }
    TCHAR tmp_name[RDR_FOLDER_NAME_MAX_SIZE];
    if(!ctx->uni_flags.long_names && (inf->flags & RDR_FOLDER_ENUM_FLAG_NEW)) {
	// в inf->prototype.text может находиться настоящее имя контейнера
	if (inf->prototype.text != NULL)
	    _tcscpy(tmp_name, inf->prototype.text);
	else
	    tmp_name[0] = _TEXT('\0');
	code = fkchdimg_create_new_short_name(ctx, tmp_name);
	if (ERROR_SUCCESS == code) {
	    count = 1;
	    (*ctx->enum_conts).push_back(tmp_name);
	}
    }
    else {
	do {
	    code = get_next_cont(ctx, count == 0, tmp_name, RDR_FOLDER_NAME_MAX_SIZE);
	    if (ERROR_SUCCESS == code){
		count++;
		(*ctx->enum_conts).push_back(tmp_name);
	    }
	} while (ERROR_SUCCESS == code);
    }

    ctx->enum_num = 0;

    inf->name.length = RDR_FOLDER_NAME_MAX_SIZE;
    return ERROR_SUCCESS;
}

static DWORD sespake_auth_challenge_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderInfoAuthChallenge * chal = (TReaderInfoAuthChallenge *)info;
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    DWORD code = (DWORD)ERROR_BAD_ARGUMENTS;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    switch (chal->challenge_class) {
	case TRECc_first:
	    code = first_step_2012_fkchdimg(ctx, chal);
	    break;
	case TRECc_second:
	    code = second_step_2012_fkchdimg(ctx, chal);
	    ctx->secure_auth_type = (chal->auth_type & AUTH_TYPE_TYPE_MASK);
	    break;
	default:
	    code = (DWORD)ERROR_BAD_ARGUMENTS;
	    break;
    }
    return code;
}

static DWORD close_fkchdimg(TSupSysContext* context, TSupSysInfo* info)
{
    UNUSED(context);
    UNUSED(info);
    return (DWORD) ERROR_SUCCESS;
}


static DWORD weak_signature_1_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcWeakSignFirstInfo * inf = (TReaderFkcWeakSignFirstInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcWeakSignFirstInfo);
    return weak_signature_first_fkchdimg(ctx, inf);
}

static DWORD weak_signature_2_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcWeakSignSecondInfo * inf = (TReaderFkcWeakSignSecondInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcWeakSignSecondInfo);
    return weak_signature_second_fkchdimg(ctx, inf);
}

static DWORD fkchdimgis_info_nickname(TSupSysContext *context, TSupSysInfo *info)
{
    TSupSysInfoNickname *inf = (TSupSysInfoNickname*)info;
    UNUSED(context);

    _tcscpy(inf->nickname, fkchdimg_nickname);
    return ERROR_SUCCESS;
}

static DWORD fkchdimgis_info_name(TSupSysContext *context, TSupSysInfo *info)
{
    TSupSysInfoText *inf = (TSupSysInfoText*)info;
    const TCHAR* name = _TEXT("FKC emulator");

    size_t name_len = _tcslen(name) + 1;
    UNUSED(context);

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
#ifdef _WIN32
#include "fkchdimg_rc.h"

static const TSupSysInfoIDSBaseItem EMUL_IDS_ITEMS[] =
{
    { SUPSYS_IDS_BLOCK_ICON, IDI_EMUL, SUPSYS_IDS_ICON_QUANT_V1 },
};

static const TSupSysInfoIDSBase EMUL_IDS =
{
    sizeof(EMUL_IDS_ITEMS) / sizeof(TSupSysInfoIDSBaseItem),
    EMUL_IDS_ITEMS
};

DWORD fkchdimg_info_ids(
    TSupSysContext *context,
    TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    SUPSYS_PRE_INFO(info, TSupSysInfoIDSBase);
    UNUSED(ctx);
    memcpy(info, &EMUL_IDS, sizeof(TSupSysInfoIDSBase));

    return ERROR_SUCCESS;
}

static const TCHAR* fkchdimg_ATR = TEXT("3b6f00ff006370656d756c666b632000009000");
static const TCHAR* fkchdimg_MASK = TEXT("ffffffffffffffffffffffffffffffffffffff");
DWORD fkchdimg_prop_init(
    TSupSysContext * context,
    TSupSysInfo* info
) {
    TSupSysWndPropertyInit *inf = (TSupSysWndPropertyInit*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    SUPSYS_PRE_INFO(info, TSupSysWndPropertyInit);
    SUPSYS_PRE_CCONTEXT(ctx, TRsContext);
    return register_carrier(fkchdimg_nickname, inf->connect, fkchdimg_ATR, fkchdimg_MASK, NULL, NULL);
}

#endif ///WIN32
static DWORD fkc_login_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    DWORD code;
    TReaderInfoLoginAscii *inf = (TReaderInfoLoginAscii*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    BYTE apdu[256] = {0x00, VERIFY_INS};
    BYTE response[256] = {0};
    size_t out_len = 256;
    size_t apdu_len = PCSC_DATA_NUM;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    apdu[apdu_len++] = (BYTE)inf->auth_type; 
    strcpy((char*)apdu + apdu_len, inf->passwd.text);
    apdu[PCSC_LC_NUM] = (1 + (BYTE)inf->passwd.length);
    apdu_len += strlen(inf->passwd.text);
    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code == (DWORD)SCARD_W_WRONG_CHV) {
	/*Для тестов окна не возвращаем число попыток кроме случая, когда число равно 0 (заблокировано)*/
	 if (ctx->retries == 0)
		inf->retries = (int)ctx->retries;

    }
    if ((code == (DWORD)ERROR_SUCCESS) && out_len) {
	inf->retries = response[0];
    }
    return code;
}

static DWORD fkc_change_login_fkchdimg(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderInfoPasswdChangeAscii *inf = (TReaderInfoPasswdChangeAscii*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    BYTE apdu[256] = { 0x00, CHANGE_REF_DATA_INS, CHANGE_REF_DATA_P1, CHANGE_REF_DATA_PIN_P2 };
    BYTE response[256] = { 0 };
    size_t out_len = 256;
    size_t apdu_len = PCSC_LC_NUM;
    DWORD code;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    apdu[apdu_len++] = (BYTE)inf->passwd.length + 1;
    apdu[apdu_len++] = (BYTE)(inf->auth_type&AUTH_TYPE_TYPE_MASK);

    strcpy((char*)apdu + apdu_len, inf->passwd.text);
    apdu_len += (BYTE)strlen(inf->passwd.text);
    code = APDU_fkchdimg(ctx, apdu, apdu_len, response, &out_len);
    if (code)
	return code;

    return ERROR_SUCCESS;
}

#define MAX_APPLET_NUMBER 10
static DWORD connect_carrier_fkchdimg(TSupSysContext* context, TSupSysInfo * info)
{
    return common_fkc_connect_carrier(context, info, MAX_APPLET_NUMBER);
}

/*нужна для колбэка разбора asn1-блобов*/
static DWORD provider_info_fkchdimg(TSupSysContext* context, TSupSysInfo* info) {
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;    
    TReaderProviderInfo *inf = (TReaderProviderInfo*)info;
    ctx->prov_callctx = inf->context;
    ctx->decode_asn1_fun = inf->callbacks.decode_asn1_blob;
    return ERROR_SUCCESS;
}

//нужна, чтобы получать свежий p_call_ctx
static DWORD lock_fkchdimg(TSupSysContext* context, TSupSysInfo* info) {
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    const TProvCallCtx *p_call_ctx = (const TProvCallCtx *)info;
    ctx->prov_callctx = *p_call_ctx;
    return ERROR_SUCCESS;
}

// существует для комплектности
static DWORD unlock_fkchdimg(TSupSysContext* context, TSupSysInfo* info) {
    UNUSED(context);
    UNUSED(info);
    return ERROR_SUCCESS;
}

static DWORD fkc_logout_fkchdimg(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    UNUSED(info);
    BYTE apdu[256] = {0x00, LOGOUT_INS, 0x00, 0x00, 0x00};
    return APDU_fkchdimg(ctx, apdu, 4, NULL, NULL);
}

/*!
* \ingroup hdimage_internal
* \brief Массив интерфейсных функций считывателя с номерами.
* \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #hdimage_funs
*/
static const TSupSysFunctionTableItem fkchdimg_funs[] =
{
    { SUPSYS_FUN_NICKNAME, fkchdimgis_info_nickname },
    { SUPSYS_FUN_NAME, fkchdimgis_info_name },
#ifdef _WIN32
    { SUPSYS_FUN_INSTANCE, common_fkc_info_instance },
#endif //_WIN32
    { SUPSYS_FUN_CONTEXT_DUP, common_fkc_context_dup },
    { SUPSYS_FUN_CONTEXT_FREE, common_fkc_context_free },
#ifdef _WIN32
    { SUPSYS_FUN_IDS_BLOCK, fkchdimg_info_ids },
#endif //_WIN32
    { SUPSYS_FUN_FLAGS, info_flags },
    { SUPSYS_FUN_CALL, common_fkc_call },
    { SUPSYS_FUN_VERSIONSUPPORT, info_versionsupport },
#ifdef _WIN32
    { SUPSYSW_FUN_WIZARD_INIT, fkchdimg_prop_init },
#endif //_WIN32
    { SUPSYS_FUN_REGISTER, common_fkc_register },
    { SUPSYS_FUN_UNREGISTER, common_fkc_unregister },

    { READER_FUN_LOCK, lock_fkchdimg },
    { READER_FUN_UNLOCK, unlock_fkchdimg },
    { READER_FUN_GET_PARAM, get_param_fkchdimg },
    { READER_FUN_AUTH_INFO, get_auth_info_fkchdimg },
    { READER_FUN_SET_APP,  select_applet_fkchdimg },
    { READER_FUN_PASSWORD_TYPE, get_password_type_fkchdimg },
    { READER_FUN_PROVIDER_INFO, provider_info_fkchdimg },
    { READER_FUN_ALGID_INFO, get_algid_info_fkchdimg },
    { READER_FUN_SET_AUTH_INFO, set_auth_info_fkchdimg },
    { READER_FUN_SET_SM_STATE, common_fkc_set_sm_state },   //common function

    { RSCARD_FUN_CONNECT_CARRIER, connect_carrier_fkchdimg },
    { READER_FUN_UNIQUE_GET, get_unique_fkchdimg },
    { READER_FUN_FOLDER_ENUM_OPEN, info_folder_enum_open_fkchdimg },
    { READER_FUN_FOLDER_ENUM_NEXT, common_fkc_info_folder_enum_next },
    { READER_FUN_FOLDER_ENUM_CLOSE, common_fkc_info_folder_enum_close },
    { READER_FUN_FOLDER_OPEN, folder_open_fkchdimg },
    { READER_FUN_FOLDER_CLOSE, common_fkc_folder_close },
    { READER_FUN_GET_DEFAULT_FOLDER, get_default_fkchdimg },
    { READER_FUN_SET_DEFAULT_FOLDER, set_default_fkchdimg },

    { READER_FUN_LOGOUT, fkc_logout_fkchdimg},
    { READER_FUN_AUTH_CHALLENGE, sespake_auth_challenge_fkchdimg },
    { READER_FUN_RESTORE_DEFAULT_ROOT, restore_default_root_fkchdimg },
    { READER_FUN_HASH_INIT, hash_init_fkchdimg },
    { READER_FUN_HASH_DATA, hash_data_fkchdimg },
    { READER_FUN_HASH_GETVAL, hash_getval_fkchdimg},
    { READER_FUN_HASH_DESTROY, hash_destroy_fkchdimg },
    { READER_FUN_SIMPLE_LOGIN_ASCII, fkc_login_fkchdimg },

    { READER_FUN_FOLDER_CLEAR, folder_clear_fkchdimg },
    { READER_FUN_OPEN, open_fkchdimg },
    { READER_FUN_CLOSE, close_fkchdimg },
    { READER_FUN_UNLINK, unlink_fkchdimg },
    { READER_FUN_CLEAR_TRIES, clear_tries_fkchdimg },
    { READER_FUN_PASSWD_CHANGE_ASCII, fkc_change_login_fkchdimg },

    { READER_FUN_READ, read_fkchdimg },
    { READER_FUN_WRITE, write_fkchdimg },
    { READER_FUN_CHSIZE, chsize_fkchdimg },
    { READER_FUN_LENGTH, common_fkc_length },
    { READER_FUN_KEY_GEN, new_key_fkchdimg },
    { READER_FUN_KEY_SET, key_set_fkchdimg },
    { READER_FUN_SIGNATURE, signature_fkchdimg },
    { READER_FUN_AGREEMENT_FULL, dh_2012_fkchdimg },
    { READER_FUN_PUBLIC_KEY, get_pubkey_params_fkchdimg },
    { READER_FUN_WEAK_SIGNATURE1, weak_signature_1_fkchdimg },
    { READER_FUN_WEAK_SIGNATURE2, weak_signature_2_fkchdimg },

    { READER_FUN_KEY_GEN_RSA, new_key_rsa_fkchdimg },
    { READER_FUN_EXPTMOD_RSA, exptmod_rsa_fkchdimg },
    { READER_FUN_PUBLIC_KEY_RSA, get_pubkey_params_rsa_fkchdimg },
    { READER_FUN_AVAILABLE_LENGTH_RSA, get_available_length_rsa_fkchdimg },
};

/*!
* \ingroup hdimage_internal
* \brief Точка входа в считыватель.
* \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #hdimage_funs
*/
static const TSupSysFunctionTable fkchdimg_table =
{
    sizeof(fkchdimg_funs) / sizeof(TSupSysFunctionTableItem),
    fkchdimg_funs
};

/*!
* \ingroup hdimage_external
* \brief Функция возвращающая точку входа в считыватель.
* \sa #rdr_register_all, #TSupSysExportFunction
* \return Указатель на точку входа в считыватель.
* \internal возвращается указатель на #hdimage_table
*/
CPRO_PUBLIC_API const TSupSysEHandle *fkchdimg_media_get_table(void)
{
    return (const TSupSysEHandle*)&fkchdimg_table;
}
