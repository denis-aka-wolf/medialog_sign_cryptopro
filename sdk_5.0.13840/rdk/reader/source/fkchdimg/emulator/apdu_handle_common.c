#include "fkc_emul.h"
#include "file_system_opers.h"
#include "fkc_elliptic.h"
#include "apdu_handle_2012.h"
#include "apdu_handle_common.h"
#include "emul_crypto.h"

#define FKC_HEADER_FILE_NAME _TEXT("header.key")
#define FKC_INFO_FILE_NAME _TEXT("fkcinfo.json")
#define FKC_EXTENSIONS_FILE_NAME _TEXT("extensions.key")
#define FKC_CERT_EXCHANGE_FILE_NAME _TEXT("certificate_kx.key")
#define FKC_CERT_SIGNATURE_FILE_NAME _TEXT("certificate_sig.key")

static BOOL isContAuth(TEmulContext * ctx)
{
    return (GET_AUTH_POSITION(ctx->current_auth_type) == AUTH_TYPE_TYPE_CONT);
}

DWORD emul_get_unique(TEmulContext * ctx, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD unique_len = (DWORD)_tcslen(ctx->common_context->unique);
    if (unique_len >= MAX_APDU_LEN) {
	return (DWORD)NTE_FAIL;
    }
    _2asciicpy((char*)apdu_out, ctx->common_context->unique); //-V810
    *apdu_out_len = unique_len;

    return (DWORD)ERROR_SUCCESS;
}
DWORD clear_tries_cont(TEmulContext * ctx, const TCHAR * name, DWORD auth_type)
{
    DWORD code = ERROR_SUCCESS;
    DWORD file_code = ERROR_SUCCESS;
    TContainerConstContext const_ctx;
    TCommonChangeableContext chngctx;
    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    memset(&const_ctx, 0, sizeof(TContainerConstContext));
    file_code = fkchdimg_common_infofile_read(NULL, ctx->common_context, &chngctx);
    if (file_code) goto done;
    file_code = get_const_params(NULL, ctx, ctx->folder, &const_ctx);
    if (file_code) goto done;

    if ((chngctx.auth_type_flags.pukRoot && ((ctx->current_auth_type&AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)) ||
	(chngctx.auth_type_flags.puk && ((ctx->current_auth_type&AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK))) {

	if ((auth_type & AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SESPAKE)
	    const_ctx.auth_params.sespake_params.counters.c_seqfls = C_SEQ_FALSE;
	else if ((auth_type&AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SIMPLE)
	    const_ctx.auth_params.simple_params.retries = C_SIMPLE;
	else {
	    code = (DWORD)ERROR_NOT_SUPPORTED;
	    goto done;
	}
	file_code = fkchdimg_infofile_write(ctx->common_context, name, &const_ctx);
    }
    else {
	if (chngctx.auth_type_flags.pukRoot)
	    code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	else if (chngctx.auth_type_flags.puk)
	    code = (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
	else
	    code = (DWORD)ERROR_NOT_SUPPORTED;
	goto done;
    }
done:
    DestroyChangeContext(NULL, &chngctx);
    DestroyConstContext(NULL, &const_ctx);
    return code;
}
DWORD clear_tries_root(TEmulContext * ctx, DWORD auth_type)
{
    DWORD code = ERROR_SUCCESS;
    DWORD file_code = ERROR_SUCCESS;
    TCommonChangeableContext chngctx;
    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    file_code = fkchdimg_common_infofile_read(NULL, ctx->common_context, &chngctx);
    if (file_code) goto done;

    if ((ctx->current_auth_type&AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK) {

	if ((auth_type & AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SESPAKE)
	    chngctx.root_params.sespake_params.counters.c_seqfls = C_SEQ_FALSE;
	else if ((auth_type & AUTH_TYPE_AUTH_MASK) == AUTH_TYPE_AUTH_SIMPLE)
	    chngctx.root_params.simple_params.retries = C_SIMPLE;
	else {
	    code = (DWORD)NTE_NOT_SUPPORTED;
	    goto done;
	}
	file_code = fkchdimg_common_infofile_write(ctx->common_context, &chngctx);
    }
    else {
	if (chngctx.auth_type_flags.puk)
	    code = (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
	else
	    code = (DWORD)ERROR_NOT_SUPPORTED;
	goto done;
    }
done:
    DestroyChangeContext(NULL, &chngctx);
    return code ? code : file_code;
}
DWORD emul_clear_tries(TEmulContext * ctx, BYTE * apdu_in)
{
    DWORD auth_type;
    BOOL canResetCounters;
    DWORD code = ERROR_SUCCESS;
    TCommonChangeableContext chngctx;
    auth_type = apdu_in[PCSC_DATA_NUM];
    if ((ctx->current_auth_type & AUTH_TYPE_TYPE_MASK) == (auth_type & AUTH_TYPE_TYPE_MASK))
	return 0;
    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    code = fkchdimg_common_infofile_read(NULL, ctx->common_context, &chngctx);
    if (code) return code;
    canResetCounters = chngctx.auth_type_flags.canResetCounters;
    DestroyChangeContext(NULL, &chngctx);

    //cont+puk_root/puk
    if ((auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_CONT) {
	if (!ctx->folder)
	    return (DWORD)CPR_ERR_RDR_NEED_OPEN_FOLDER;
	if (canResetCounters)
	    return clear_tries_cont(ctx, ctx->folder, auth_type);
	else  return (DWORD)ERROR_NOT_SUPPORTED;
    }
    //root+puk
    else if ((auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT) {
	if (canResetCounters)
	    return clear_tries_root(ctx, auth_type);
	else return (DWORD)ERROR_NOT_SUPPORTED;
    }
    else return (DWORD)ERROR_NOT_SUPPORTED;
}

DWORD emul_simple_login(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu_in, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD pass_len_in = apdu_in[PCSC_LC_NUM] - 1;
    TCommonChangeableContext chngctx;
    TContainerConstContext const_ctx;
    TAuthParams *auth_params;
    DWORD code = (DWORD)ERROR_SUCCESS;
    DWORD file_code = (DWORD)ERROR_SUCCESS;
    char saved_pass[256] = { 0 };
    DWORD auth_type;
    memset(&const_ctx, 0, sizeof(TContainerConstContext));
    memset(&chngctx, 0, sizeof(TCommonChangeableContext));

    file_code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (file_code)
	goto done;
    auth_type = apdu_in[PCSC_DATA_NUM] & AUTH_TYPE_TYPE_MASK;
    if (auth_type == AUTH_TYPE_TYPE_ROOT)
	auth_params = &(chngctx.root_params);
    else if (auth_type == AUTH_TYPE_TYPE_PUK)
	auth_params = &(chngctx.puk_params);
    else if (auth_type == AUTH_TYPE_TYPE_CONT) {
	file_code = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
	if (file_code)
	    goto done;
	auth_params = &(const_ctx.auth_params);
    }
    else {
	code = (DWORD)ERROR_NOT_SUPPORTED;
	goto done;
    }
    if (scard_blocked(auth_params, ctx->common_context->auth_type)) {
	code = (DWORD)SCARD_W_CHV_BLOCKED;
	goto done;
    }
    auth_params->simple_params.retries--;
    code = (DWORD)SCARD_W_WRONG_CHV;
    _2asciicpy(saved_pass, auth_params->simple_params.password); //-V810
    if ((pass_len_in == strlen(saved_pass)) && (memcmp(apdu_in + PCSC_DATA_NUM + 1, saved_pass, pass_len_in) == 0)) {
	code = (DWORD)ERROR_SUCCESS;
	auth_params->simple_params.retries = C_SIMPLE;
	ctx->current_auth_type = auth_type | AUTH_TYPE_AUTH_SIMPLE;
    }
    apdu_out[(size_t)((*apdu_out_len)++)] = (BYTE)auth_params->simple_params.retries;
    file_code = fkchdimg_common_infofile_write(ctx->common_context, &chngctx);
    if (file_code)
	goto done;
    if (auth_type == AUTH_TYPE_TYPE_CONT) {
	file_code = fkchdimg_infofile_write(ctx->common_context, ctx->folder, &const_ctx);
	if (file_code)
	    goto done;
    }
    if ((code == ERROR_SUCCESS) && chngctx.auth_type_flags.resetsCounters) {
	if ((auth_type == AUTH_TYPE_TYPE_PUK) && chngctx.auth_type_flags.root) {
	    code = clear_tries_root(ctx, (DWORD)AUTH_TYPE_TYPE_ROOT | AUTH_TYPE_AUTH_SIMPLE);
	    if (code)
		goto done;
	}
	if (((auth_type == AUTH_TYPE_TYPE_PUK) || ((auth_type == AUTH_TYPE_TYPE_ROOT) && chngctx.auth_type_flags.pukRoot)) && chngctx.auth_type_flags.cont) {
	    TCHAR name[256];
	    DWORD directory_end = 0;
	    TSupFileType type;
	    code = folder_enum_open(ctx);
	    if (code)
		goto done;
	    directory_end = support_nextent(ctx->enum_info, name, &type);
	    while (!directory_end) {
		if (valid_name(type)) {
		    code = clear_tries_cont(ctx, name, (DWORD)AUTH_TYPE_TYPE_CONT | AUTH_TYPE_AUTH_SIMPLE);
		    if (code)
			goto done;
		}
		directory_end = support_nextent(ctx->enum_info, name, &type);
	    }
	}
    }
done:
    DestroyConstContext(pCallCtx, &const_ctx);
    DestroyChangeContext(pCallCtx, &chngctx);
    if (file_code)
	return file_code;
    return code;
}

static SUP_INLINE DWORD makeDWORD2BE(DWORD be)
{
    return ((be & 0xFF000000) >> 24) | ((be & 0xFF0000) >> 8) | ((be & 0xFF00) << 8) | ((be & 0xFF) << 24);
}

BOOL scard_blocked(TAuthParams *params, BYTE auth_type)
{
    if (auth_type == AUTH_TYPE_AUTH_SESPAKE) {
	if ((makeDWORD2BE(params->sespake_params.counters.c_seqfls) == 0) ||
	    (makeDWORD2BE(params->sespake_params.counters.c_fls) == 0))
	    return TRUE;
    }
    else if (auth_type == AUTH_TYPE_AUTH_SIMPLE) {
	if (makeDWORD2BE(params->simple_params.retries) == 0)
	    return TRUE;
    }
    return FALSE;
}

BOOL auth_params_not_empty(TAuthParams *params, BYTE auth_type)
{
    if (auth_type == AUTH_TYPE_AUTH_SESPAKE) {
	if (params->sespake_params.AuthAlgNum != RDR_FKC_IDG_CP_UNKNOWN)
	    return TRUE;
    }
    else if (auth_type == AUTH_TYPE_AUTH_SIMPLE) {
	if (params->simple_params.password[0] != _TEXT('\0'))
	    return TRUE;
    }
    return FALSE;
}

void set_password_default(TAuthParams *params, BYTE auth_type)
{
    if (auth_type == AUTH_TYPE_AUTH_SESPAKE)
	_tcscpy(params->sespake_params.initial_password, _TEXT("123456"));
    else if (auth_type == AUTH_TYPE_AUTH_SIMPLE)
	_tcscpy(params->simple_params.password, _TEXT("123456"));
}

static void sespake_counters_to_rdr(SESPAKE_COUNTERS *counters, TRdrFkcSespakeCounters rdr_counters)
{
    rdr_counters[TSespakeCounterType_SESPAKE] = makeDWORD2BE(counters->c_sespake);
    rdr_counters[TSespakeCounterType_fail] = makeDWORD2BE(counters->c_fls);
    rdr_counters[TSespakeCounterType_cfail] = makeDWORD2BE(counters->c_seqfls);
}

DWORD emul_get_param(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    BYTE paramID = apdu[PCSC_P2_NUM] & 0x3f;
    TContainerConstContext const_ctx;
    TCommonChangeableContext chngctx;
    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    memset(&const_ctx, 0, sizeof(TContainerConstContext));
    switch (paramID) {
    case TCEP_auth_types:
    {
	DWORD code;
	unsigned flags = 0;
	code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
	if (code) return code;
	if (chngctx.auth_type_flags.puk)
	    flags |= AUTH_FLAG_TYPE_PUK;
	if (chngctx.auth_type_flags.cont)
	    flags |= AUTH_FLAG_TYPE_CONT;
	if (chngctx.auth_type_flags.root)
	    flags |= AUTH_FLAG_TYPE_ROOT;
	if (chngctx.auth_type_flags.rootCont)
	    flags |= AUTH_FLAG_TYPE_ROOT_CONT;
	if (chngctx.auth_type_flags.pukRoot)
	    flags |= AUTH_FLAG_TYPE_PUK_ROOT;
	if (chngctx.auth_type_flags.canChangeAuth)
	    flags |= AUTH_FLAG_TYPE_CAN_CHANGE_AUTH;
	if (chngctx.auth_type_flags.canResetCounters)
	    flags |= AUTH_FLAG_TYPE_CAN_RESET_COUNTERS;
	if (chngctx.auth_type_flags.canResetRootDef)
	    flags |= AUTH_FLAG_TYPE_CAN_RESET_ROOT_DEF;
	if (chngctx.auth_type_flags.isDefRoot)
	    flags |= AUTH_FLAG_TYPE_IS_DEF_ROOT;
	if (chngctx.auth_type_flags.resetsCounters)
	    flags |= AUTH_FLAG_TYPE_RESETS_COUNTERS;
	memcpy(apdu_out, (void*)&flags, sizeof(flags));
	*apdu_out_len = sizeof(flags);
	DestroyChangeContext(pCallCtx, &chngctx);
	return (DWORD)ERROR_SUCCESS;
    }
    case TCEP_fkc_flags:
    {
	DWORD code;
	code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
	if (code) return code;
	*apdu_out_len = 0;
	apdu_out[(*apdu_out_len)++] = ctx->common_context->fkc_flags.genKey;
	apdu_out[(*apdu_out_len)++] = ctx->common_context->fkc_flags.presentHash;
	apdu_out[(*apdu_out_len)++] = ctx->common_context->fkc_flags.SM;
	apdu_out[(*apdu_out_len)++] = ctx->common_context->fkc_flags.setKey;
	apdu_out[(*apdu_out_len)++] = ctx->common_context->fkc_flags.ableDH;
	apdu_out[(*apdu_out_len)++] = ctx->common_context->fkc_flags.cspInterface;
	apdu_out[(*apdu_out_len)++] = ctx->common_context->fkc_flags.dhSupportedAlgid;
	apdu_out[(*apdu_out_len)++] = ctx->common_context->fkc_flags.weakArithmetic;
	apdu_out[(*apdu_out_len)++] = ctx->common_context->fkc_flags.supportECDH;
	DestroyChangeContext(pCallCtx, &chngctx);
	return (DWORD)ERROR_SUCCESS;
    }
    case TCEP_default_password:
    {
	DWORD code = (DWORD)ERROR_SUCCESS;
	size_t max_length = apdu[PCSC_LC_NUM];
	code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
	if (code) {
	    return code;
	}
	if (chngctx.auth_type_flags.isDefRoot == 0) {
	    code = (DWORD)ERROR_NOT_SUPPORTED;
	    DestroyChangeContext(pCallCtx, &chngctx);
	    return code;
	}

	if (chngctx.auth_type == AUTH_TYPE_AUTH_SIMPLE) {
	    if (_tcslen(chngctx.root_params.simple_params.password) <= max_length) {
		_2asciicpy((char*)apdu_out, chngctx.root_params.simple_params.password); //-V810
		*apdu_out_len = (DWORD)_tcslen(chngctx.root_params.simple_params.password);
	    }
	    else code = (DWORD)ERROR_MORE_DATA;
	}
	else if (chngctx.auth_type == AUTH_TYPE_AUTH_SESPAKE) {
	    if (_tcslen(chngctx.root_params.sespake_params.initial_password) <= max_length) {
		_2asciicpy((char*)apdu_out, chngctx.root_params.sespake_params.initial_password); //-V810
		*apdu_out_len = (DWORD)_tcslen(chngctx.root_params.sespake_params.initial_password);
	    }
	    else code = (DWORD)ERROR_MORE_DATA;
	}
	else code = (DWORD)ERROR_NOT_SUPPORTED;
	DestroyChangeContext(pCallCtx, &chngctx);
	return code;
    }
    case TCEP_auth_state:
    {

	DWORD code;
	BYTE auth_type = 0;
	BOOL isRoot = (apdu[PCSC_P2_NUM] & GET_PARAM_AUTH_MASK) == GET_PARAM_AUTH_ROOT;
	BOOL isPuk = (apdu[PCSC_P2_NUM] & GET_PARAM_AUTH_MASK) == GET_PARAM_AUTH_PUK;
	BOOL isCont = (apdu[PCSC_P2_NUM] & GET_PARAM_AUTH_MASK) == GET_PARAM_AUTH_CONT;
	code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
	if (code)
	    return code;

	auth_type = chngctx.auth_type;
	if ((auth_type != AUTH_TYPE_AUTH_SESPAKE) && (auth_type != AUTH_TYPE_AUTH_SIMPLE)) {
	    DestroyChangeContext(pCallCtx, &chngctx);
	    return (DWORD)NTE_NOT_SUPPORTED;
	}

	if (isRoot) {
	    if (scard_blocked(&chngctx.root_params, auth_type)) {
		if (chngctx.auth_type_flags.puk && 
		    (chngctx.auth_type_flags.canResetCounters || chngctx.auth_type_flags.resetsCounters)) {
		    if (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_PUK)
			code = (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
		}
		else
		    code = (DWORD)SCARD_W_CHV_BLOCKED;
	    }
	    else if (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT)
		code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;

	    DestroyChangeContext(pCallCtx, &chngctx);
	    return code;
	}
	else if (isPuk) {
	    if (scard_blocked(&chngctx.puk_params, auth_type))
		code = (DWORD)SCARD_W_CHV_BLOCKED;
	    else if (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_PUK)
		code = (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
	    DestroyChangeContext(pCallCtx, &chngctx);
	    return code;
	}
	else if (isCont) {
	    code = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
	    if (code) {
		DestroyChangeContext(pCallCtx, &chngctx);
		return code;
	    }
	    if (scard_blocked(&const_ctx.auth_params, auth_type) &&
		GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT) {
		if (chngctx.auth_type_flags.canResetCounters || chngctx.auth_type_flags.resetsCounters) {
		    if (chngctx.auth_type_flags.puk) {
			if (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_PUK)
			    code = (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
		    }
		    else if (chngctx.auth_type_flags.root&&chngctx.auth_type_flags.pukRoot) {
			if (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT)
			    code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
		    }
		    else
			code = (DWORD)SCARD_W_CHV_BLOCKED;
		}
		else
		    code = (DWORD)SCARD_W_CHV_BLOCKED;
	    }
	    else if ((GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_CONT) &&
		auth_params_not_empty(&const_ctx.auth_params, auth_type))
		code = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;

	    DestroyChangeContext(pCallCtx, &chngctx);
	    DestroyConstContext(pCallCtx, &const_ctx);
	    return code;
	}
	else {
	    DestroyChangeContext(pCallCtx, &chngctx);
	    return (DWORD)ERROR_NOT_SUPPORTED;
	}
    }
    case TCEP_sespake_counters:
    {
	DWORD code;
	BOOL isRoot = (apdu[PCSC_P2_NUM] & GET_PARAM_AUTH_MASK) == GET_PARAM_AUTH_ROOT;
	BOOL isPuk = (apdu[PCSC_P2_NUM] & GET_PARAM_AUTH_MASK) == GET_PARAM_AUTH_PUK;
	BOOL isCont = (apdu[PCSC_P2_NUM] & GET_PARAM_AUTH_MASK) == GET_PARAM_AUTH_CONT;
	TRdrFkcSespakeCounters counters = { 0 };
	if (isRoot) {
	    code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
	    if (code)
		return code;
	    sespake_counters_to_rdr(&chngctx.root_params.sespake_params.counters, counters);
	    DestroyChangeContext(pCallCtx, &chngctx);
	}
	else if (isPuk) {
	    code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
	    if (code)
		return code;
	    sespake_counters_to_rdr(&chngctx.puk_params.sespake_params.counters, counters);
	    DestroyChangeContext(pCallCtx, &chngctx);
	}
	else if (isCont) {
	    if (!ctx->folder)
		return (DWORD)CPR_ERR_RDR_NEED_OPEN_FOLDER;
	    code = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
	    if (code)
		return code;
	    sespake_counters_to_rdr(&chngctx.root_params.sespake_params.counters, counters);
	    DestroyConstContext(pCallCtx, &const_ctx);
	}
	else return (DWORD)ERROR_NOT_SUPPORTED;
	memcpy(apdu_out, (BYTE*)counters, sizeof(counters));
	*apdu_out_len = sizeof(counters);
	return 0;
    }
    case TCEP_uni_flags:
    {
	DWORD code;
	code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
	if (code) return code;
	apdu_out[0] = ctx->common_context->uni_flags.can_create_folder;
	apdu_out[1] = ctx->common_context->uni_flags.folders;
	apdu_out[2] = ctx->common_context->uni_flags.long_names;
	apdu_out[3] = ctx->common_context->uni_flags.functional_container;
	*apdu_out_len = sizeof(ctx->common_context->uni_flags);
	DestroyChangeContext(pCallCtx, &chngctx);
	return (DWORD)ERROR_SUCCESS;
    }
    case TCEP_sm_params:
    {
	DWORD code;
	code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
	if (code) return code;
	*apdu_out_len = 0;
	apdu_out[(*apdu_out_len)++] = ctx->common_context->fkc_crypt_flags.need_padding;
	apdu_out[(*apdu_out_len)++] = ctx->common_context->fkc_flags.SM_type;
	DestroyChangeContext(pCallCtx, &chngctx);
	return (DWORD)ERROR_SUCCESS;
    }
    default:
	return (DWORD)ERROR_NOT_SUPPORTED;
    }
}

DWORD emul_get_pubkey_param(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD code = 0, out_len = 0;
    TSignParamsCommon *sign_params = NULL;
    TContainerConstContext const_ctx;
    BYTE key_type = apdu[PCSC_DATA_NUM];
    BYTE need_alg_id = apdu[PCSC_DATA_NUM + 1];
    BYTE need_id_g = apdu[PCSC_DATA_NUM + 2];
    BYTE need_oid = apdu[PCSC_DATA_NUM + 3];
    BYTE need_able_dh = apdu[PCSC_DATA_NUM + 4];
    BYTE need_value = apdu[PCSC_DATA_NUM + 5];
    BYTE need_permissions = apdu[PCSC_DATA_NUM + 6];
    BYTE key_be[RDR_FKC_MAX_COORD_SIZE] = { 0 };

    memset(&const_ctx, 0, sizeof(TContainerConstContext));
    if (!ctx->folder)
	return (DWORD)CPR_ERR_RDR_NEED_OPEN_FOLDER;
    code = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
    if (code)
	return code;

    if (const_ctx.sign_params[0].KeyType == key_type)
	sign_params = &(const_ctx.sign_params[0]);
    else if (const_ctx.sign_params[1].KeyType == key_type)
	sign_params = &(const_ctx.sign_params[1]);
    else {
	code = (DWORD)NTE_NO_KEY;
	goto done;
    }

    //сделаем заглушку для тега верхнего уровня
    AddTag(apdu_out + out_len, NULL, 0x86, 0);
    out_len += 2;

    // соберем структуру
    if (need_alg_id) {
	AddTag(apdu_out + out_len, (BYTE *)&sign_params->AlgId, 0x20, sizeof(sign_params->AlgId));
	out_len += (sizeof(sign_params->AlgId) + 2);
    }
    if (need_id_g) {
	BYTE id_g = (BYTE)sign_params->sparams.AlgNum;
	AddTag(apdu_out + out_len, &id_g, 0x21, 1);
	out_len += (1 + 2);
    }
    if (need_oid) {
	BYTE id_g = (BYTE)sign_params->sparams.AlgNum;
	AddTag(apdu_out + out_len, &id_g, 0x25, 1);
	out_len += (1 + 2);
	BYTE oid_dh = (BYTE)sign_params->sparams.isOidDH;
	AddTag(apdu_out + out_len, &oid_dh, 0x26, 1);
	out_len += (1 + 2);
    }
    if (need_able_dh) {
	BYTE able_dh = (BYTE)sign_params->isAbleDH;
	AddTag(apdu_out + out_len, &able_dh, 0x27, 1);
	out_len += (1 + 2);
    }
    if (need_value) {
	BYTE key_len = (BYTE)sign_params->sparams.secret_key_length;
	AddTag(apdu_out + out_len, &key_len, 0x22, 1);
	out_len += (1 + 2);
	be2le(key_be, (const BYTE *)sign_params->sparams.Qfkc->x, (uint32_t)key_len);
	AddTag(apdu_out + out_len, (BYTE *)key_be, 0x23, key_len);
	out_len += (key_len + 2);
	be2le(key_be, (const BYTE *)sign_params->sparams.Qfkc->y, (uint32_t)key_len);
	AddTag(apdu_out + out_len, (BYTE *)key_be, 0x24, key_len);
	out_len += (key_len + 2);
    }
    if (need_permissions) {
	BYTE permissions = sign_params->isForceProtection ? 1 : 0;
	AddTag(apdu_out + out_len, &permissions, 0x28, 1);
	out_len += (1 + 2);
    }
    // заполним длину у верхнего уровня
    apdu_out[1] = (BYTE)out_len - 2;
    *apdu_out_len = out_len;
done:
    DestroyConstContext(pCallCtx, &const_ctx);
    return code;
}

DWORD emul_get_pubkey_param_rsa(pCP_CALL_CTX pCallCtx, TEmulContext *ctx, BYTE *apdu, BYTE *apdu_out,
    DWORD *apdu_out_len)
{
    DWORD code = ERROR_SUCCESS, out_len = 0;
    TSignParamsRSA *sign_params = NULL;
    TContainerConstContext const_ctx;
    BYTE key_type = apdu[PCSC_DATA_NUM];
    TRSAKeyBlob RsaPubKeyBlob = { MAX_RSA_KEY_BLOB_LENGTH, { 0 } };
    TRsaKey key = { FALSE };

    memset(&const_ctx, 0, sizeof(TContainerConstContext));
    if (!ctx->folder)
	return (DWORD)CPR_ERR_RDR_NEED_OPEN_FOLDER;
    code = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
    if (code)
	return code;

    if (const_ctx.sign_params[0].KeyType == key_type)
	sign_params = &(const_ctx.sign_params[0].sparamsRSA);
    else if (const_ctx.sign_params[1].KeyType == key_type)
	sign_params = &(const_ctx.sign_params[1].sparamsRSA);
    else {
	code = (DWORD)NTE_NO_KEY;
	goto done;
    }
    //сделаем заглушку для тега верхнего уровня
    AddTag(apdu_out + out_len, NULL, 0x86, 0);
    out_len += 2;

    // соберем структуру
    if (rsa_import(sign_params->RsaKeyBlob.data, sign_params->RsaKeyBlob.length, &key) != CRYPT_OK) {
	code = (DWORD)NTE_FAIL;
	goto done;
    }
    // возвращаем открытый ключ Rsa в виде blob'а
    if (rsa_export(RsaPubKeyBlob.data, &RsaPubKeyBlob.length, PK_PUBLIC, &key) != CRYPT_OK) {
	code = (DWORD)NTE_FAIL;
	goto done;
    }
    AddTag(apdu_out + out_len, (BYTE*)&RsaPubKeyBlob.length, 0x22, sizeof(RsaPubKeyBlob.length));
    out_len += (sizeof(RsaPubKeyBlob.length) + 2);
    AddTag(apdu_out + out_len, RsaPubKeyBlob.data, 0x23, (BYTE)RsaPubKeyBlob.length);
    out_len += (RsaPubKeyBlob.length + 2);
    AddTag(apdu_out + out_len, (BYTE*)&sign_params->KeyLength, 0x24, 1);
    out_len += (1 + 2);
    // заполним длину у верхнего уровня
    apdu_out[1] = (BYTE)out_len - 2;
    *apdu_out_len = out_len;
done:
    rsa_free(&key);
    DestroyConstContext(pCallCtx, &const_ctx);
    return code;
}

DWORD emul_get_algid_info(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD code = (DWORD)ERROR_SUCCESS;
    TCommonChangeableContext chngctx;
    int i, len = 0;
    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (code) return code;
    len = (int)ctx->common_context->algid_info.size;
    apdu_out[0] = (BYTE)len;
    for (i = 0; i < len; i++)
	apdu_out[i + 1] = ctx->common_context->algid_info.data[i];
    *apdu_out_len = sizeof(BYTE) *(ctx->common_context->algid_info.size + 1);
    DestroyChangeContext(pCallCtx, &chngctx);
    return code;
}

DWORD emul_get_available_len(pCP_CALL_CTX pCallCtx, TEmulContext *ctx, BYTE *apdu_out, DWORD *apdu_out_len)
{
    DWORD code = (DWORD)ERROR_SUCCESS;
    TCommonChangeableContext chngctx;
    int i, len = 0;

    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (code) return code;
    len = (int)ctx->common_context->available_length.size;
    apdu_out[0] = (BYTE)len;
    for (i = 0; i < len; i++)
	apdu_out[i + 1] = ctx->common_context->available_length.data[i];
    *apdu_out_len = sizeof(BYTE) *(ctx->common_context->available_length.size + 1);
    DestroyChangeContext(pCallCtx, &chngctx);
    return code;
}

DWORD emul_get_password_type(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD code = (DWORD)ERROR_SUCCESS;
    TRdrLoginInfoType type;
    code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, NULL);
    if (code) {
	return code;
    }
    memcpy(&type, apdu + PCSC_DATA_NUM, sizeof(type));
    type |= ctx->common_context->auth_type;

    memcpy(apdu_out, (void*)&type, sizeof(type));
    *apdu_out_len = sizeof(type);

    return code;
}

static void hash_destroy_ctx(THashContext hash_ctx)
{
    if (hash_ctx.hHash) {
	CryptDestroyHash(hash_ctx.hHash);
	hash_ctx.hHash = 0;
    }
    if (hash_ctx.hProv) {
	CryptReleaseContext(hash_ctx.hProv, 0);
	hash_ctx.hProv = 0;
    }
    memset(hash_ctx.data, 0, (size_t)hash_ctx.data_len * sizeof(TCHAR));
    hash_ctx.data_len = 0;
    hash_ctx.status = HASH_CTX_STATUS_CLEAR;
}

void destroy_hash_queue_ctx(THashQueueContext ctx)
{
    size_t i;
    for (i = 0; i < ctx.len; i++)
	hash_destroy_ctx(ctx.hash[(ctx.begin + i) % MAX_HASH_NUM]);
    ctx.len = 0;
    ctx.begin = 0;
    ctx.end = 0;
}

DWORD emul_hash_init_context(TEmulContext * ctx, BYTE * apdu_in)
{
    DWORD algid;
    HCRYPTPROV hProv;
    THashContext * hash;
    DWORD code;

    memcpy(&algid, apdu_in + PCSC_DATA_NUM, sizeof(algid));
    if ((algid != CALG_GR3411) && (algid != CALG_GR3411_2012_256) && (algid != CALG_GR3411_2012_512))
	return (DWORD)ERROR_INVALID_PARAMETER;

    if (ctx->hash_ctx.len == MAX_HASH_NUM) {
	hash_destroy_ctx(ctx->hash_ctx.hash[ctx->hash_ctx.begin]);
	ctx->hash_ctx.begin = (ctx->hash_ctx.begin + 1) % MAX_HASH_NUM;
	ctx->hash_ctx.len--;
    }

    hash = &(ctx->hash_ctx.hash[ctx->hash_ctx.end]);
    ctx->hash_ctx.end = (ctx->hash_ctx.end + 1) % MAX_HASH_NUM;
    ctx->hash_ctx.len++; 
    hash->hash_algid = algid;
    hash->status = HASH_CTX_STATUS_INIT;

    if (!AcquireProviderContextStable(&hProv)) {
	code = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptAcquireContext error: 0x%x"), code));
	return code;
    }
    if (!CryptCreateHash(hProv, algid, 0, 0, &(hash->hHash))) {
	code = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash error: 0x%x"), code));
	CryptReleaseContext(hProv, 0);
	return code;
    }
    CryptReleaseContext(hProv, 0);
    return (DWORD)ERROR_SUCCESS;
}

DWORD emul_hash_data(TEmulContext * ctx, BYTE * apdu_in, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD code;
    size_t current_hash;
    THashContext *hash;
    size_t hashed_data = 0;
    size_t offset = PCSC_DATA_NUM;
    size_t length;
    size_t from;
    BYTE *data;

    length = apdu_in[offset++];
    from = ((short)apdu_in[offset] << 8) | apdu_in[offset + 1];
    offset += 2;
    data = (BYTE*)(apdu_in + (offset++));

    if(!ctx->hash_ctx.len)
	return (DWORD)ERROR_INVALID_PARAMETER;
    current_hash = ctx->hash_ctx.end ? (ctx->hash_ctx.end - 1) : (MAX_HASH_NUM - 1);
    hash = &(ctx->hash_ctx.hash[current_hash]);
    if (hash->status != HASH_CTX_STATUS_INIT)
	return (DWORD)ERROR_INVALID_PARAMETER;

    _ascii2cpy(hash->data, (const char*)(data + from));
    hash->data_len += (DWORD)length;

    if (!CryptHashData(hash->hHash, (BYTE*)(data + from), (DWORD)length, 0)) {
	CryptDestroyHash(hash->hHash);
	code = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptHashData error: 0x%x"), code));
	return code;
    }

    hashed_data = length;
    apdu_out[0] = ((hashed_data >> 8) & 0xFF);
    apdu_out[1] = hashed_data & 0xFF;
    *apdu_out_len = 2;
    return (DWORD)ERROR_SUCCESS;
}

DWORD emul_hash_get_value(TEmulContext * ctx, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD code;
    DWORD hlength;
    size_t current_hash;
    THashContext *hash;

    if (!ctx->hash_ctx.len)
	return (DWORD)ERROR_INVALID_PARAMETER;
    current_hash = ctx->hash_ctx.end ? (ctx->hash_ctx.end - 1) : (MAX_HASH_NUM - 1);
    hash = &(ctx->hash_ctx.hash[current_hash]);
    if (hash->status != HASH_CTX_STATUS_INIT)
	return (DWORD)ERROR_INVALID_PARAMETER;

    switch (hash->hash_algid) {
    case CALG_GR3411:
	hlength = RDR_FKC_HASH_VALUE_SIZE_256;
	break;
    case CALG_GR3411_2012_256:
	hlength = RDR_FKC_HASH_VALUE_SIZE_256;
	break;
    case CALG_GR3411_2012_512:
	hlength = RDR_FKC_HASH_VALUE_SIZE_512;
	break;
    default:
	return (DWORD)ERROR_NOT_SUPPORTED;
    }

    if (!CryptGetHashParam(hash->hHash, HP_HASHVAL, hash->value, &hlength, 0)) {
	CryptDestroyHash(hash->hHash);
	code = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptGetHashParam error: 0x%x"), code));
	return code;
    }
    hash->status = HASH_CTX_STATUS_VALUE;

    apdu_out[0] = (BYTE)hlength;
    memcpy(apdu_out + 1, hash->value, (size_t)hlength);
    *apdu_out_len = hlength + 1;
    return (DWORD)ERROR_SUCCESS;
}

DWORD emul_get_default_folder(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD code;
    TCommonChangeableContext chngctx;
    size_t default_length;
    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (code) {
	return code;
    }

    default_length = _tcslen(chngctx.default_cont);
    if (default_length == 0) {
	*apdu_out_len = 0;
	DestroyChangeContext(pCallCtx, &chngctx);

	return (DWORD)ERROR_FILE_NOT_FOUND;
    }

    _2asciicpy((char*)apdu_out, chngctx.default_cont); //-V810
    *apdu_out_len = (DWORD)default_length;
    DestroyChangeContext(pCallCtx, &chngctx);

    return 0;
}


static void folder_enum_close(TEmulContext * ctx)
{
    if (ctx->enum_info) {
	support_closedir(ctx->enum_info);
	ctx->enum_info = NULL;
    }
}

DWORD folder_enum_open(TEmulContext * ctx)
{
    size_t length = 0;
    TCHAR * full_path;
    DWORD err;
    folder_enum_close(ctx);

    err = make_full_path(ctx->common_context, NULL, NULL, &full_path);
    if (err)
	return err;

    err = support_opendir(full_path, &length, &ctx->enum_info);
    free(full_path);
    return err;
}

int valid_name(TSupFileType type)
{
    return type == SUP_FTYPE_DIR;
}

DWORD emul_folder_enum(TEmulContext * ctx, BOOL isFirst, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD code;
    TCHAR name[256];
    TSupFileType type;
    DWORD out_len = 0;

    if (isFirst) {
	code = folder_enum_open(ctx);
	if (code)
	    return code;
    }

    if (!ctx->enum_info)
	return (DWORD)ERROR_INVALID_PARAMETER;

    code = support_nextent(ctx->enum_info, name, &type);
    while (!code && !valid_name(type))
	code = support_nextent(ctx->enum_info, name, &type);
    if (code)
	return (DWORD)ERROR_FILE_NOT_FOUND;

    _2asciicpy((char*)apdu_out + out_len, name); //-V810
    out_len += (DWORD)_tcslen(name);

    *apdu_out_len = out_len;
    return (DWORD)ERROR_SUCCESS;
}


DWORD folder_close(pCP_CALL_CTX pCallCtx, TEmulContext * ctx)
{
    UNUSED(pCallCtx);
    if (ctx->folder) {
	free(ctx->folder);
	ctx->folder = NULL;
    }
    if (isContAuth(ctx)) {
	DestroySM(&(ctx->sm_ctx));
	ctx->current_auth_type = 0;
    }

    return 0;
}

static void make_right_name(TCHAR * name, size_t name_length)
{
    size_t i;
    for (i = 0; i < name_length; i++) {
	if (name[i] == _TEXT('\\') ||
	    name[i] == _TEXT(':') ||
	    name[i] == _TEXT('/') ||
	    name[i] == _TEXT('*') ||
	    name[i] == _TEXT('?') ||
	    name[i] == _TEXT('\"') ||
	    name[i] == _TEXT('<') ||
	    name[i] == _TEXT('>') ||
	    name[i] == _TEXT('|')) {
	    name[i] = _TEXT('_');
	}
    }
}

// используется только для открытия (не для создания)
DWORD emul_folder_open(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD folder_size;
    TCHAR folder[256] = { 0 };
    DWORD err;
    TContainerConstContext const_ctx;
    DWORD out_len = 0;
    BOOL same_folder = FALSE;

    memset(&const_ctx, 0, sizeof(TContainerConstContext));

    folder_size = apdu[PCSC_LC_NUM];

    if (!folder_size)
	return (DWORD)ERROR_SUCCESS;

    _ascii2ncpy(folder, (char*)apdu + PCSC_DATA_NUM, folder_size);
    folder[folder_size] = _TEXT('\0');
    make_right_name(folder, folder_size);

    if (ctx->folder) {
	if (_tcscmp(ctx->folder, folder) == 0)
	    same_folder = TRUE;
	else {
	    if (GET_AUTH_POSITION(ctx->current_auth_type) == AUTH_TYPE_TYPE_CONT) {
		folder_close(pCallCtx, ctx);
		return CPR_ERR_RDR_SM;
	    }
	    folder_close(pCallCtx, ctx);
	}
    }

    if (!same_folder) {
	err = open_folder(ctx->common_context, folder, FALSE);
	if (err)
	    return err;

	ctx->folder = (TCHAR*)malloc((folder_size + 1) * sizeof(TCHAR));
	if (ctx->folder == NULL) {
	    folder_close(pCallCtx, ctx);
	    return (DWORD)NTE_NO_MEMORY;
	}
	_tcscpy(ctx->folder, folder);
    }

    err = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
    if (err) {
	return err;
    }

    // для нового апплета положим еще параметры аутентификации и ключа
    {
	BYTE * tag_place = apdu_out + out_len;
	DWORD tag_off = 0;
	TAuthParams *auth_params = &const_ctx.auth_params;
	TSignParamsCommon *sign_params = &const_ctx.sign_params[0];

	//сделаем заглушку для тега верхнего уровня
	AddTag(tag_place + tag_off, NULL, 0x86, 0);
	tag_off += 2;

	// соберем структуру
	AddTag(tag_place + tag_off, (BYTE*)&auth_params->sespake_params.AuthAlgNum, 0x20, 1); //-V112
	tag_off += (1 + 2);
	if (auth_params_not_empty(auth_params, ctx->common_context->auth_type)) {
	    AddTag(tag_place + tag_off, &auth_params->sespake_params.ind, 0x21, 1);
	    tag_off += (1 + 2);
	    AddTag(tag_place + tag_off, auth_params->sespake_params.salt, 0x23, sizeof(auth_params->sespake_params.salt));
	    tag_off += (sizeof(auth_params->sespake_params.salt) + 2);
	}

	// если есть какой-нибудь ключ, вернем его AlgNum (или KeyLength для RSA)
	if ((sign_params->isRsaProvider == IS_RSA_TRUE) && (sign_params->sparamsRSA.KeyLength)) {
	    AddTag(tag_place + tag_off, (BYTE*)(int*)&sign_params->sparamsRSA.KeyLength, 0x24, 1);
	    tag_off += sizeof(sign_params->sparamsRSA.KeyLength);
	}
	else if ((sign_params->isRsaProvider == IS_RSA_FALSE) && (sign_params->sparams.AlgNum)) {
	    AddTag(tag_place + tag_off, (BYTE*)(DWORD *)&sign_params->sparams.AlgNum, 0x24, 1);
	    tag_off += sizeof(sign_params->sparams.AlgNum);
	}

	// заполним длину у верхнего уровня
	tag_place[1] = (BYTE)tag_off - 2;
	out_len += tag_off;
    }
    *apdu_out_len = out_len;

    DestroyConstContext(pCallCtx, &const_ctx);
    return err;
}

static void InitCounters(SESPAKE_COUNTERS * counters)
{
    counters->c_sespake = C_SESPAKE;
    counters->c_fls = C_FALSE;
    counters->c_seqfls = C_SEQ_FALSE;
}

static void file_unlink(TEmulContext *ctx, const TCHAR * file_name)
{
    TCHAR * file_path;
    DWORD code;

    code = make_full_path(ctx->common_context, ctx->folder, file_name, &file_path);
    if (code)
	return;

    file_delete_by_name(ctx, file_path);
    free(file_path);
    return;
}

static void emul_clear_cur_folder(TEmulContext *ctx)
{
    //удаляет header.key и fkcinfo.json из папки ctx->folder.
    //в случае, если ctx->folder == NULL, удаляет из корневой папки эмулятора. 
    //в случае, если cspInterface == 1, удаляет extensions и сертификаты
    file_unlink(ctx, FKC_HEADER_FILE_NAME);
    file_unlink(ctx, FKC_INFO_FILE_NAME);
    if (ctx->common_context->fkc_flags.cspInterface) {
	file_unlink(ctx, FKC_EXTENSIONS_FILE_NAME);
	file_unlink(ctx, FKC_CERT_EXCHANGE_FILE_NAME);
	file_unlink(ctx, FKC_CERT_SIGNATURE_FILE_NAME);
    }
}

DWORD emul_folder_remove(pCP_CALL_CTX pCallCtx, TEmulContext * ctx)
{
    DWORD code;
    TCommonChangeableContext chgctx;
    memset(&chgctx, 0, sizeof(TCommonChangeableContext));

    if (ctx->folder == NULL) {
	if (!ctx->common_context->uni_flags.folders) {
	    //здесь мы можем оказаться, если эмулятор не поддерживает папки
	    emul_clear_cur_folder(ctx);
	}
	return (DWORD)ERROR_SUCCESS;
    }

    code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chgctx);
    if (!code) {
	if (chgctx.auth_type_flags.root && GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT) {
	    DestroyChangeContext(pCallCtx, &chgctx);
	    return (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	}
	if (_tcscmp(chgctx.default_cont, ctx->folder) == 0)
	    chgctx.default_cont[0] = 0;
	fkchdimg_common_infofile_write(ctx->common_context, &chgctx);
	DestroyChangeContext(pCallCtx, &chgctx);
    }
    if (ctx->file_name)
	emul_file_unlink(ctx);
    emul_clear_cur_folder(ctx);
    code = RemoveFolder(ctx);
    if (code)
	return code;

    return (DWORD)ERROR_SUCCESS;
}

static DWORD FirstInitContCtx(TCHAR *name, TContainerConstContext * const_ctx, BYTE auth_type)
{
    size_t i;
    memset(const_ctx, 0, sizeof(TContainerConstContext));
    if (auth_type == AUTH_TYPE_AUTH_SESPAKE) {
	InitCounters(&(const_ctx->auth_params.sespake_params.counters));
	for (i = 0; i < 2; i++) {
	    const_ctx->sign_params[i].isAbleDH = TRUE;
	    const_ctx->sign_params[i].isRsaProvider = IS_RSA_UNKNOWN;
	    const_ctx->sign_params[i].isForceProtection = FALSE;
	}
	const_ctx->auth_params.sespake_params.AuthAlgNum = RDR_FKC_IDG_CP_UNKNOWN;
    }
    else if (auth_type == AUTH_TYPE_AUTH_SIMPLE) {
	for (i = 0; i < 2; i++) {
	    const_ctx->sign_params[i].isRsaProvider = IS_RSA_UNKNOWN;
	}
	const_ctx->auth_params.simple_params.retries = C_SIMPLE;
	const_ctx->auth_params.simple_params.min_pass_len = MIN_PASSWD_LENGTH;
	const_ctx->auth_params.simple_params.max_pass_len = MAX_PASSWD_LENGTH;
    }
    else return (DWORD)ERROR_NOT_SUPPORTED;

    if (name)
	_tcscpy(const_ctx->container_name, name);

    return ERROR_SUCCESS;
}

//creates default fkcinfo.json in container folder
DWORD emul_prepare_folder(TEmulContext * ctx)
{
    TContainerConstContext const_ctx;
    DWORD code = FirstInitContCtx(ctx->folder, &const_ctx, ctx->common_context->auth_type);
    if (code != ERROR_SUCCESS)
	return code;
    code = fkchdimg_infofile_write(ctx->common_context, ctx->folder, &const_ctx);
    return code;
}

DWORD emul_create_folder(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu)
{
    DWORD code;
    size_t folder_size;
    TCHAR folder[256] = { 0 };
    BYTE off = PCSC_DATA_NUM;
    TCommonChangeableContext chngctx;
    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    // разберем структуру с признаком папки и ее именем
    if ((apdu[off] != 0x85) || (apdu[off + 1] == 0) || (apdu[off + 2] != 1))
	return (DWORD)ERROR_INVALID_PARAMETER;
    folder_size = apdu[off + 1] - 1;
    if (!folder_size)
	return (DWORD)ERROR_INVALID_PARAMETER;
    off += 3;

    _ascii2ncpy(folder, (char*)apdu + off, folder_size);
    folder[folder_size] = 0;
    make_right_name(folder, folder_size);

    off += (BYTE)folder_size;

    //   off += 3;
    //   if (apdu[off] != 0x25 || apdu[off + 1] != 0x01)
	   //return (DWORD)ERROR_INVALID_PARAMETER;
    //   enable_DH = apdu[off + 2] ? TRUE : FALSE;
    code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (code)
	return code;
    if (chngctx.auth_type_flags.root&&GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT) {
	code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	goto done;
    }

    if (ctx->folder)
	folder_close(pCallCtx, ctx);

    code = open_folder(ctx->common_context, folder, TRUE);
    if (code != ERROR_SUCCESS)
	goto done;

    ctx->folder = (TCHAR*)malloc((folder_size + 1) * sizeof(TCHAR));
    if (ctx->folder == NULL) {
	folder_close(pCallCtx, ctx);
	return (DWORD)NTE_NO_MEMORY;
    }
    _tcscpy(ctx->folder, folder);

    code = emul_prepare_folder(ctx); //new
    if (code != ERROR_SUCCESS)
	goto done;

done:
    DestroyChangeContext(pCallCtx, &chngctx);
    if (code)
	emul_folder_remove(pCallCtx, ctx);
    folder_close(pCallCtx, ctx);

    return code;
}

// удаляет текущий файл
DWORD emul_file_unlink(TEmulContext * ctx)
{
    TCHAR * fname;
    DWORD code;

    fname = malloc((_tcslen(ctx->file_name) + 1) * sizeof(TCHAR));
    if (!fname)
	return (DWORD)NTE_NO_MEMORY;
    _tcscpy(fname, ctx->file_name);
    close_file(ctx);
    code = file_delete_by_name(ctx, fname);
    free(fname);
    return code;
}

DWORD emul_change_login(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu)
{
    DWORD filecode = ERROR_SUCCESS;
    DWORD code = ERROR_SUCCESS;
    TCHAR pass[CRYPT_MAX_PIN_LENGTH + 1];
    TCommonChangeableContext chngctx;
    TContainerConstContext const_ctx;
    size_t pass_len = apdu[PCSC_LC_NUM];
    BYTE * password = apdu + PCSC_DATA_NUM + 1;
    BYTE auth_type = apdu[PCSC_DATA_NUM] & AUTH_TYPE_TYPE_MASK;
    BOOL isReset = apdu[PCSC_P2_NUM] & CHANGE_REF_DATA_RESET_P2;
    _ascii2ncpy(pass, (char*)password, pass_len);
    pass[pass_len] = _TEXT('\0');

    memset(&const_ctx, 0, sizeof(TContainerConstContext));
    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    filecode = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (filecode) goto done;

    if (auth_type == AUTH_TYPE_TYPE_CONT) {
	filecode = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
	if (filecode) goto done;

	if (auth_params_not_empty(&const_ctx.auth_params, ctx->common_context->auth_type)) {
	    if (chngctx.auth_type_flags.root&&GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT) {
		code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
		goto done;
	    }
	}
	else {
	    if (!ctx->current_auth_type) {
		if (!scard_blocked(&const_ctx.auth_params, ctx->common_context->auth_type)) {
		    code = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
		    goto done;
		}
		else {
		    if (chngctx.auth_type_flags.canChangeAuth) {
			if (chngctx.auth_type_flags.puk) {
			    code = (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
			    goto done;
			}
			else if (chngctx.auth_type_flags.pukRoot) {
			    code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
			    goto done;
			}
		    }
		    else {
			code = (DWORD)SCARD_W_CHV_BLOCKED;
			goto done;
		    }
		}
	    }
	    else if ((!chngctx.auth_type_flags.canChangeAuth) &&
		(GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_CONT)) {
		code = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
		goto done;
	    }
	}
	_tcscpy(const_ctx.auth_params.simple_params.password, pass);
	const_ctx.auth_params.simple_params.retries = C_SIMPLE;
	filecode = fkchdimg_infofile_write(ctx->common_context, ctx->folder, &const_ctx);
	goto done;
    }
    else if (auth_type == AUTH_TYPE_TYPE_ROOT) {
	if (!ctx->current_auth_type) {
	    if (!scard_blocked(&chngctx.root_params, ctx->common_context->auth_type)) {
		code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
		goto done;
	    }
	    else {
		if (chngctx.auth_type_flags.canChangeAuth && chngctx.auth_type_flags.puk) {
		    code = (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
		    goto done;
		}
		else {
		    code = (DWORD)SCARD_W_CHV_BLOCKED;
		    goto done;
		}
	    }
	}
	else if (!chngctx.auth_type_flags.canChangeAuth) {
	    if (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT) {
		code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
		goto done;
	    }
	}
	else if (GET_AUTH_POSITION(ctx->current_auth_type) == AUTH_TYPE_TYPE_CONT) {
	    code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	    goto done;
	}
	_tcscpy(chngctx.root_params.simple_params.password, pass);
	chngctx.root_params.simple_params.retries = C_SIMPLE;
	chngctx.auth_type_flags.isDefRoot = 0;
	if (isReset) {
	    if (chngctx.auth_type_flags.canResetRootDef) {
		code = reset_admin_auth(pCallCtx, &chngctx);
		if (code)
		    goto done;
	    }
	    else {
		code = (DWORD)ERROR_NOT_SUPPORTED;
		goto done;
	    }
	}
	filecode = fkchdimg_common_infofile_write(ctx->common_context, &chngctx);
    }
    else if (auth_type == AUTH_TYPE_TYPE_PUK) {
	if (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_PUK) {
	    code = (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
	    goto done;
	}
	_tcscpy(chngctx.puk_params.simple_params.password, pass);
	filecode = fkchdimg_common_infofile_write(ctx->common_context, &chngctx);
    }

done:
    if (auth_type == AUTH_TYPE_TYPE_CONT)
	DestroyConstContext(pCallCtx, &const_ctx);
    DestroyChangeContext(pCallCtx, &chngctx);
    return code ? code : filecode;
}

DWORD emul_file_open(TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    TReaderInfoOpenFlags mode;
    TCHAR fname[256] = { 0 };
    size_t name_length = 0;
    size_t length = 0;
    DWORD code;
    size_t offset = 0;

    if (ctx->file_name) {
	close_file(ctx);
    }

    mode.o_write = (apdu[PCSC_P2_NUM] >> 1) & 1;
    mode.o_read = (apdu[PCSC_P2_NUM] >> 2) & 1;
    mode.o_create = 0;
    name_length = apdu[PCSC_LC_NUM];

    _ascii2ncpy(fname, (char*)apdu + PCSC_DATA_NUM, name_length);

    code = open_file(ctx, mode, fname);
    if (code)
	return code;

    code = get_file_len(ctx, &length);
    if (code) {
	close_file(ctx);
	return code;
    }

    apdu_out[offset++] = 0x81;
    apdu_out[offset++] = 0x02;

    if (length == (size_t)-1) {
	apdu_out[offset++] = 0xFF;
	apdu_out[offset++] = 0xFF;
    }
    else {
	apdu_out[offset++] = (length >> 8) & 0xFF;
	apdu_out[offset++] = length & 0xFF;
    }
    *apdu_out_len = (DWORD)offset;

    return (DWORD)ERROR_SUCCESS;
}

DWORD emul_create_file(TEmulContext * ctx, BYTE * apdu)
{
    TReaderInfoOpenFlags mode;
    TCHAR fname[256] = { 0 };
    size_t name_length = 0;
    DWORD code;
    BYTE off = PCSC_DATA_NUM;

    if (ctx->file_name) {
	close_file(ctx);
    }

    // разберем структуру с признаком файла и его именем
    if ((apdu[off] != 0x85) || (apdu[off + 1] == 0) || (apdu[off + 2] != 0))
	return (DWORD)ERROR_INVALID_PARAMETER;

    name_length = apdu[off + 1] - 1;
    if (!name_length)
	return (DWORD)ERROR_INVALID_PARAMETER;
    off += 3;
    _ascii2ncpy(fname, (char*)apdu + off, name_length);
    fname[name_length] = 0;

    mode.o_write = TRUE;
    mode.o_read = TRUE;
    mode.o_create = TRUE;

    code = open_file(ctx, mode, fname);
    if (code)
	return code;

    return close_file(ctx);
}

DWORD emul_file_read(TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD code;
    long from;
    size_t length;
    void * buffer = apdu_out;
    size_t loc_read = 0;

    // проверим старший бит P1
    if (apdu[PCSC_P1_NUM] & 0x80)
	return (DWORD)ERROR_INVALID_PARAMETER;

    from = ((short)apdu[PCSC_P1_NUM] << 8) | apdu[PCSC_P2_NUM];
    length = apdu[PCSC_LC_NUM];
    code = read_file(ctx, buffer, from, length, &loc_read);
    if (code)
	return code;

    *apdu_out_len = (DWORD)loc_read;
    return ERROR_SUCCESS;
}

DWORD emul_file_write(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD code;
    TCommonChangeableContext chngctx;
    size_t loc_writen = 0;
    void *buffer = (void*)(apdu + PCSC_DATA_NUM);
    size_t from;
    size_t length = apdu[PCSC_LC_NUM];

    // проверим старший бит P1
    if (apdu[PCSC_P1_NUM] & 0x80)
	return (DWORD)ERROR_INVALID_PARAMETER;

    from = ((short)apdu[PCSC_P1_NUM] << 8) | apdu[PCSC_P2_NUM];

    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (code)
	goto done;
    if (chngctx.auth_type_flags.cont && (!isContAuth(ctx))) {
	code = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
	goto done;
    }
    else if (chngctx.auth_type_flags.rootCont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT)) {
	code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	goto done;
    }

    code = file_write(ctx, buffer, from, length, &loc_writen);
    if (code)
	goto done;

    apdu_out[0] = ((loc_writen >> 8) & 0xFF);
    apdu_out[1] = loc_writen & 0xFF;

    *apdu_out_len = 2;
    code = ERROR_SUCCESS;
done:
    DestroyChangeContext(pCallCtx, &chngctx);
    return code;
}

DWORD emul_file_chsize(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu)
{
    DWORD code;
    TCommonChangeableContext chngctx;
    DWORD size = (apdu[PCSC_DATA_NUM] << 8) | apdu[PCSC_DATA_NUM + 1];

    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (code)
	goto done;
    if (chngctx.auth_type_flags.cont && (!isContAuth(ctx))) {
	code = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
	goto done;
    }
    else if (chngctx.auth_type_flags.rootCont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT)) {
	code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	goto done;
    }
#ifdef UNIX
    if (ctx->handle == NULL) {
#else
    if (ctx->handle == INVALID_HANDLE_VALUE) {
#endif
	code = (DWORD)SCARD_E_NOT_READY;
	goto done;
    }
    code = set_file_size(ctx->handle, size);
    if (code)
	goto done;
done:
    DestroyChangeContext(pCallCtx, &chngctx);
    return code;
}

DWORD emul_default_set(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu)
{
    DWORD err;
    TCommonChangeableContext chngctx;
    size_t name_len;
    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    err = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (err) {
	return err;
    }
    if (chngctx.auth_type_flags.root&&GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT) {
	err = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	goto done;
    }

    name_len = apdu[PCSC_LC_NUM];
    if (name_len >= NAME_LENGTH) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    _ascii2ncpy(chngctx.default_cont, (char*)apdu + PCSC_DATA_NUM, name_len);
    chngctx.default_cont[name_len] = _TEXT('\0');

    err = fkchdimg_common_infofile_write(ctx->common_context, &chngctx);

done:
    DestroyChangeContext(pCallCtx, &chngctx);
    return err;
}

