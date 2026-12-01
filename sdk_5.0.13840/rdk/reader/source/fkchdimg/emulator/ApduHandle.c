#include "fkc_emul.h"
#include "apdu_handle_2012.h"
#include "apdu_handle_common.h"
#include "file_system_opers.h"
#include "emul_crypto.h"
#include "fkc_elliptic.h"
#include "emul_dbg.h"
#include "cpcsp/sleep.h"
static const size_t DATA_ALIGN_SIZE = 8;
static const BYTE PADDING_SYMBOL = 0x80;
static const BYTE MIN_IMIT_INPUT = 16;

static size_t sizeWithPadding(size_t buffer_size) {    	
    size_t min_buffer_size = buffer_size + 1;
    size_t remainder = min_buffer_size % DATA_ALIGN_SIZE;
    if(min_buffer_size < MIN_IMIT_INPUT)
	return MIN_IMIT_INPUT;
    return remainder == 0
	? min_buffer_size
	: min_buffer_size + (DATA_ALIGN_SIZE - remainder);
}

static size_t lengthWithoutPadding(BYTE* buffer, size_t full_buffer_len) {
    size_t i = 0;
    size_t len_without_padding = 0;
    size_t padding_len = 0;
    const BYTE max_padding[] = { 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    for (i = 0; i < MIN_IMIT_INPUT; ++i) {
	if (buffer[full_buffer_len - 1 - i] == PADDING_SYMBOL) {
	    len_without_padding = full_buffer_len - 1 - i;
	    padding_len = full_buffer_len - len_without_padding;
	    //нашли символ паддинга. Проверим, что если после него что-то есть, то это нули.
	    if (memcmp(buffer + len_without_padding, max_padding, padding_len) != 0)
		return 0;
	    break;
	}
    }
    return len_without_padding;
}

static DWORD addPadding(BYTE* buffer_in, size_t data_in_buffer_size, size_t* full_buffer_size) {
    size_t full_sizeWithPadding = sizeWithPadding(data_in_buffer_size);
    if (!buffer_in) {
	*full_buffer_size = full_sizeWithPadding;
	return (DWORD)ERROR_SUCCESS;
    }
    else if (*full_buffer_size < full_sizeWithPadding) {
	*full_buffer_size = full_sizeWithPadding;
	return (DWORD)ERROR_MORE_DATA;
    }
    buffer_in[data_in_buffer_size] = PADDING_SYMBOL;
    size_t zero_count = *full_buffer_size - 1 - data_in_buffer_size;
    if (zero_count)
	memset(buffer_in + data_in_buffer_size + 1, 0, zero_count);
    return (DWORD)ERROR_SUCCESS;
}

static DWORD decrypt_apdu_fkc(TEmulContext* ctx, BYTE* apdu_in, DWORD apdu_len, BYTE* apdu_naked_in)
{
    //len of apdu_naked_in is 256!
    DWORD encrypted_data_len = 0;
    BYTE* encrypted_data_ptr = NULL;
    BYTE* imit_ptr = NULL;
    BYTE imit[IMIT_SIZE];
    BOOL padding;
    size_t imit_size_out = IMIT_SIZE;
    DWORD err = 0;

    if (!ctx || !apdu_in || !apdu_naked_in)
	return (DWORD)ERROR_BAD_ARGUMENTS;

    if (apdu_len < PCSC_DATA_NUM + IMIT_SIZE + 2)
	return (DWORD)SCARD_W_SECURITY_VIOLATION;

    if (apdu_in[0] != 0x84)
	return (DWORD)SCARD_W_SECURITY_VIOLATION;

    padding = ctx->common_context->fkc_crypt_flags.need_padding;

    encrypted_data_len = (DWORD)(apdu_in[PCSC_LC_NUM]);
    encrypted_data_ptr = (BYTE*)(apdu_in + PCSC_DATA_NUM);

    memcpy(apdu_naked_in, encrypted_data_ptr, encrypted_data_len);

    if (!CryptDecrypt(ctx->sm_ctx.hEncKey, 0, FALSE, 0, apdu_naked_in, &encrypted_data_len)) {
	err = (DWORD)GetLastError();

	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptDecrypt error: 0x%x"), err));
	return err;
    }
    if (padding) {
	encrypted_data_len = (DWORD)lengthWithoutPadding(apdu_naked_in, encrypted_data_len);
	if (encrypted_data_len == 0) {

	    return (DWORD)CPR_ERR_RDR_SM;
	}
    }
    encrypted_data_len -= IMIT_SIZE;
    imit_ptr = (BYTE*)(apdu_naked_in + encrypted_data_len);
    err = ComputeMac(ctx->sm_ctx.hProv, ctx->sm_ctx.hMacHash, apdu_naked_in, encrypted_data_len, imit, &imit_size_out);
    if (err) {

	return (DWORD)CPR_ERR_RDR_SM;
    }
    if (memcmp(imit, imit_ptr, imit_size_out) != 0) {

	return (DWORD)CPR_ERR_RDR_SM;
    }

    return 0;
}

static DWORD decrypt_apdu_fkc_2015(TEmulContext* ctx, int32_t sm_counter, BYTE* apdu_in, DWORD apdu_len, BYTE* apdu_naked_in)
{
    // Все корректные APDU в рамках ЗОС должны иметь такой заголовок
    const BYTE sm_apdu_header[4] = { SCP_APDU_CLA, 0x00, 0x00, 0x00 };
    DWORD encrypted_data_len = 0;
    BYTE* imit_ptr = NULL;
    BYTE imit[8];
    size_t imit_size = sizeof(imit);
    DWORD err = 0;
    BYTE counter[SCP_FKC_IV_MAX_SIZE];
    memset(counter, 0, sizeof(counter));

    if (sm_counter == SCP_APDU_MAX_QTY)
	return (DWORD)CPR_ERR_RDR_SM;

    if (!ctx || !apdu_in || !apdu_naked_in)
	return (DWORD)ERROR_BAD_ARGUMENTS;

    if (apdu_len < PCSC_DATA_NUM + imit_size + 2)
	return (DWORD)SCARD_W_SECURITY_VIOLATION;

    if (0 != memcmp(apdu_in, sm_apdu_header, sizeof(sm_apdu_header)))
	return (DWORD)SCARD_W_SECURITY_VIOLATION;

    memcpy(counter, &sm_counter, SCP_FKC_COUNTER_SIZE); //-V512
    encrypted_data_len = (DWORD)(apdu_in[PCSC_LC_NUM]);
    memcpy(apdu_naked_in, apdu_in + PCSC_DATA_NUM, encrypted_data_len);
    // Каждый алгоритм возмет столько байт IV, сколько ему требуется
    if (!CryptSetKeyParam(ctx->sm_ctx.hEncKey, KP_IV, counter, 0)) {
	err = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam(KP_IV) error: 0x%x"), err));
	return err;
    }

    if (!CryptDecrypt(ctx->sm_ctx.hEncKey, 0, TRUE, 0, apdu_naked_in, &encrypted_data_len)) {
	err = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptDecrypt error: 0x%x"), err));
	return err;
    }

    encrypted_data_len -= (DWORD)imit_size;
    imit_ptr = (BYTE*)(apdu_naked_in + encrypted_data_len);
    err = ComputeMac_FKC_2015(ctx->sm_ctx.hProv, ctx->sm_ctx.hMacHash, counter, 4, apdu_naked_in, encrypted_data_len, imit, &imit_size);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "ComputeMac_FKC_2015 error: 0x%x"), err));
	return (DWORD)CPR_ERR_RDR_SM;
    }

    if (memcmp(imit, imit_ptr, imit_size) != 0) {
	err = (DWORD)CPR_ERR_RDR_SM;
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "MAC value comparison failed, error: 0x%x"), err));
    }
    else err = 0;

    return err;
}

static DWORD decrypt_apdu(TEmulContext* ctx, int32_t sm_counter, BYTE* apdu_in, DWORD apdu_len, BYTE* apdu_naked_in)
{
    switch (ctx->common_context->fkc_flags.SM_type) {
    case TRdrFkcSecureMessagingType_FKC: return decrypt_apdu_fkc(ctx, apdu_in, apdu_len, apdu_naked_in);
    case TRdrFkcSecureMessagingType_FKC_AES:
    case TRdrFkcSecureMessagingType_FKC_2015: return decrypt_apdu_fkc_2015(ctx, sm_counter, apdu_in, apdu_len, apdu_naked_in);
    }
    return (DWORD)NTE_NOT_SUPPORTED;
}

static DWORD MakeEncryptedData(HCRYPTKEY hEncKey, BYTE * input, DWORD input_length, BYTE ** output, size_t * output_length)
{
    DWORD err = 0;
    BYTE * tmp = NULL;
    DWORD tmp_len = input_length;

    // в CNT длина сообщения не меняется

    tmp = malloc(input_length);
    if (!tmp)
	return (DWORD)NTE_NO_MEMORY;

    memcpy(tmp, input, input_length);

    if (!CryptEncrypt(hEncKey, 0, FALSE, 0, tmp, &tmp_len, input_length)) {
	err = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptEncrypt error: 0x%x"), err));
	return err;
    }

    *output = tmp;
    *output_length = tmp_len;
    return 0;
}

static DWORD encrypt_response_fkc(
    TEmulContext* ctx,
    BYTE* apdu,
    DWORD apdu_len,
    BYTE* encrypted_apdu,
    DWORD* encrypted_apdu_len
)
{
    DWORD err = 0;
    BYTE* encrypted_data = NULL;
    size_t encrypted_data_len = 0;
    BYTE message[MAX_APDU_LEN] = { 0 };
    BYTE imit[IMIT_SIZE];
    size_t imit_size = IMIT_SIZE;
    size_t message_len = 0;
    size_t padded_apdu_len = 0;
    size_t padded_message_len = 0;
    size_t full_length_of_out_buffer = 0;
    size_t out_offset = 0;
    BYTE* out_buffer = NULL;
    BOOL padding = FALSE;

    if (!ctx || !apdu || !encrypted_apdu || !encrypted_apdu_len)
	return (DWORD)ERROR_BAD_ARGUMENTS;
    if (apdu_len < RESPONSE_LENGTH)
	return (DWORD)NTE_BAD_DATA;
    padding = ctx->common_context->fkc_crypt_flags.need_padding;
    if (padding) {
	padded_apdu_len = sizeWithPadding(apdu_len);
	addPadding(apdu, apdu_len, &padded_apdu_len);
    }
    else {
	padded_apdu_len = apdu_len;
    }
    err = ComputeMac(ctx->sm_ctx.hProv, ctx->sm_ctx.hMacHash, apdu, padded_apdu_len, imit, &imit_size);
    if (err)
	return err;
    memcpy(message + message_len, apdu, padded_apdu_len);
    message_len += padded_apdu_len;
    memcpy(message + message_len, imit, imit_size);
    message_len += imit_size;

    if (padding) {
	padded_message_len += sizeWithPadding(message_len);
	addPadding(message, message_len, &padded_message_len);
    }
    else {
	padded_message_len = message_len;
    }

    err = MakeEncryptedData(ctx->sm_ctx.hEncKey, message, (DWORD)padded_message_len, &encrypted_data, &encrypted_data_len);
    if (err)
	return err;

    //2 is for sw1 & sw2 bytes
    full_length_of_out_buffer = encrypted_data_len + 2;
    out_buffer = (BYTE*)malloc(sizeof(BYTE)*full_length_of_out_buffer);
    if (!out_buffer) {
	free(encrypted_data);
	return (DWORD)NTE_NO_MEMORY;
    }
    memcpy(out_buffer + out_offset, encrypted_data, encrypted_data_len);
    out_offset += encrypted_data_len;
    out_buffer[out_offset++] = (BYTE)0x90;
    out_buffer[out_offset++] = (BYTE)0x00;

    *encrypted_apdu_len = (DWORD)full_length_of_out_buffer;
    memcpy(encrypted_apdu, out_buffer, full_length_of_out_buffer);

    free(out_buffer);
    free(encrypted_data);

    return 0;
}

static DWORD encrypt_response_fkc_2015(
    TEmulContext* ctx,
    int32_t sm_counter,
    BYTE* plain_response,
    DWORD plain_response_len,
    BYTE* encrypted_response,
    DWORD* encrypted_response_len
)
{
    DWORD err = 0;
    size_t imit_size = 8;
    BYTE counter[SCP_FKC_IV_MAX_SIZE];
    memset(counter, 0, sizeof(counter));
    memcpy(counter, &sm_counter, SCP_FKC_COUNTER_SIZE);
    counter[3] |= 0x01; // = 0x1000000 | k (см. спецификацию ЗОС)

    if (!ctx || !plain_response || !encrypted_response || !encrypted_response_len)
	return (DWORD)ERROR_BAD_ARGUMENTS;
    if (plain_response_len < RESPONSE_LENGTH)
	return (DWORD)NTE_BAD_DATA;

    memcpy(encrypted_response, plain_response, plain_response_len);
    // Вычислить MAC и положить сразу в выходной буфер на свое место
    err = ComputeMac_FKC_2015(ctx->sm_ctx.hProv, ctx->sm_ctx.hMacHash,
	counter, SCP_FKC_COUNTER_SIZE,
	plain_response, plain_response_len,
	encrypted_response + plain_response_len, &imit_size);
    if (err)
	return err;
    *encrypted_response_len = plain_response_len + (DWORD)imit_size;
    // Каждый алгоритм возмет столько байт IV, сколько ему требуется
    if (!CryptSetKeyParam(ctx->sm_ctx.hEncKey, KP_IV, counter, 0))
	return (DWORD)GetLastError();
    if (!CryptEncrypt(ctx->sm_ctx.hEncKey, 0, TRUE, 0, encrypted_response, encrypted_response_len, *encrypted_response_len))
	return GetLastError();

    encrypted_response[(*encrypted_response_len)++] = (BYTE)0x90;
    encrypted_response[(*encrypted_response_len)++] = (BYTE)0x00;

    return 0;
}

static DWORD encrypt_response(
    TEmulContext* ctx,
    int32_t sm_counter,
    BYTE* plain_response,
    DWORD plain_response_len,
    BYTE* encrypted_response,
    DWORD* encrypted_response_len
)
{
    switch (ctx->common_context->fkc_flags.SM_type) {
    case TRdrFkcSecureMessagingType_FKC: return encrypt_response_fkc(ctx, plain_response, plain_response_len, encrypted_response, encrypted_response_len);
    case TRdrFkcSecureMessagingType_FKC_AES:
    case TRdrFkcSecureMessagingType_FKC_2015: return encrypt_response_fkc_2015(ctx, sm_counter, plain_response, plain_response_len, encrypted_response, encrypted_response_len);
    }
    return (DWORD)NTE_NOT_SUPPORTED;
}

const BYTE const_salt[] = { 0x29, 0x23, 0xBE, 0x84, 0xE1, 0x6C, 0xD6, 0xAE, 0x52, 0x90, 0x49, 0xF1, 0xF1, 0xBB, 0xE9, 0xEB };

const BYTE const_Qpw_x[] = { 0x68, 0xEB, 0xAA, 0xF2, 0x2E, 0x02, 0x79, 0x65, 0x07, 0xD4, 0xF0, 0x53, 0x4C, 0xFA, 0x95, 0xD4,
				 0x8D, 0x3A, 0xAB, 0x79, 0x4C, 0xA1, 0x88, 0x63, 0x81, 0x4A, 0xAE, 0x96, 0x33, 0x9B, 0x33, 0x9D };

const BYTE const_Qpw_y[] = { 0xA8, 0xDD, 0xCD, 0x52, 0xB4, 0x49, 0x06, 0x03, 0x63, 0x8F, 0xFC, 0xC8, 0x3E, 0x46, 0x17, 0x2C,
				 0xEC, 0xF5, 0x80, 0x94, 0x95, 0xBF, 0x16, 0xD3, 0x0F, 0x59, 0x08, 0xE2, 0x82, 0x14, 0xD9, 0xDA };

DWORD CreateDefaultAuthCtx(pCP_CALL_CTX pCallCtx, TAuthParams * auth_ctx, BYTE auth_type)
{
    uint64_t const_Qpw_z[RDR_FKC_COORD_SIZE_256 / sizeof(uint64_t)] = { 0 };
    memset(&auth_ctx->sespake_params, 0, sizeof(auth_ctx->sespake_params));
    memset(&auth_ctx->simple_params, 0, sizeof(auth_ctx->simple_params));
    if (auth_type == AUTH_TYPE_AUTH_SESPAKE) {
	auth_ctx->sespake_params.auth_order_length = RDR_FKC_COORD_SIZE_256;
	auth_ctx->sespake_params.ind = 1;
	auth_ctx->sespake_params.AuthAlgNum = RDR_FKC_IDG_CP_A_PARAMSET;

	nintassign64(const_Qpw_z, 1, auth_ctx->sespake_params.auth_order_length / sizeof(uint64_t));

	be2le(auth_ctx->sespake_params.salt, const_salt, sizeof(const_salt));
	auth_ctx->sespake_params.Qpw = CreateEllipticPoint(pCallCtx, (uint64_t*)const_Qpw_x, (uint64_t*)const_Qpw_y, const_Qpw_z, auth_ctx->sespake_params.auth_order_length);
	if (!auth_ctx->sespake_params.Qpw)
	    return (DWORD)NTE_FAIL;
	auth_ctx->sespake_params.auth_curve = CreateEllipticCurveByParamsetNum(pCallCtx, auth_ctx->sespake_params.AuthAlgNum);
	if (!auth_ctx->sespake_params.auth_curve) {
	    DestroyEllipticPoint(pCallCtx, auth_ctx->sespake_params.Qpw);
	    auth_ctx->sespake_params.Qpw = NULL;
	    return (DWORD)NTE_FAIL;
	}
	auth_ctx->sespake_params.counters.c_fls = C_FALSE;
	auth_ctx->sespake_params.counters.c_seqfls = C_SEQ_FALSE;
	auth_ctx->sespake_params.counters.c_sespake = C_SESPAKE;
    }
    else if (auth_type == AUTH_TYPE_AUTH_SIMPLE) {
	auth_ctx->simple_params.min_pass_len = MIN_PASSWD_LENGTH;
	auth_ctx->simple_params.max_pass_len = MAX_PASSWD_LENGTH;
	auth_ctx->simple_params.retries = C_SIMPLE;
    }
    else return (DWORD)NTE_NOT_SUPPORTED;
    return 0;
}

static DWORD reset_root_ctx(pCP_CALL_CTX pCallCtx, TCommonConstContext *common_context, TInputContext *input_ctx)
{
    DWORD err;
    TCommonChangeableContext chng;
    memset(&chng, 0, sizeof(TCommonChangeableContext));
    chng.auth_type_flags.puk = 1;
    chng.auth_type_flags.cont = 0;
    chng.auth_type_flags.root = 1;
    chng.auth_type_flags.pukRoot = 0;
    chng.auth_type_flags.rootCont = 1;
    chng.auth_type_flags.canChangeAuth = 1;
    chng.auth_type_flags.canResetCounters = 1;
    chng.auth_type_flags.canResetRootDef = 1;
    chng.auth_type_flags.resetsCounters = 0;
    chng.auth_type_flags.isDefRoot = 0;
    chng.auth_type = input_ctx->auth_type;
    common_context->auth_type = input_ctx->auth_type;
    common_context->abilityInitKeys = TRUE;
    common_context->abilityWriteKeys = TRUE;
    common_context->uni_flags.functional_container = input_ctx->is_functional;
    common_context->uni_flags.can_create_folder = 1;
    common_context->uni_flags.folders = 1;
    common_context->uni_flags.long_names = 1;
    common_context->fkc_crypt_flags.need_padding = 1;
    chng.default_cont[0] = 0;
    common_context->algid_info.size = ALGID_INFO_ELLIPTIC_SIZE;
    common_context->algid_info.data[0] = RDR_FKC_IDG_CP_A_PARAMSET;
    common_context->algid_info.data[1] = RDR_FKC_IDG_CP_B_PARAMSET;
    common_context->algid_info.data[2] = RDR_FKC_IDG_CP_C_PARAMSET;
    common_context->algid_info.data[3] = RDR_FKC_IDG_CP_A_256_PARAMSET;
    common_context->algid_info.data[4] = RDR_FKC_IDG_CP_A_512_PARAMSET;
    common_context->algid_info.data[5] = RDR_FKC_IDG_CP_B_512_PARAMSET;
    common_context->algid_info.data[6] = RDR_FKC_IDG_CP_C_512_PARAMSET;
    common_context->algid_info.data[7] = RDR_FKC_IDG_NIST_PRIME_192_V1;
    common_context->algid_info.data[8] = RDR_FKC_IDG_NIST_SECP_224_R1;
    common_context->algid_info.data[9] = RDR_FKC_IDG_NIST_PRIME_256_V1;
    common_context->algid_info.data[10] = RDR_FKC_IDG_NIST_SECP_384_R1;
    common_context->algid_info.data[11] = RDR_FKC_IDG_NIST_SECP_521_R1;
    common_context->algid_info.data[12] = RDR_FKC_IDG_SECP_256_K1;
    common_context->available_length.size = RSA_AVAILABLE_LENGTH_SIZE;
    common_context->available_length.data[0] = (384 >> 3);
    common_context->available_length.data[1] = (392 >> 3);
    common_context->available_length.data[2] = (496 >> 3);
    common_context->available_length.data[3] = (752 >> 3);
    common_context->available_length.data[4] = (760 >> 3);
    common_context->available_length.data[5] = (1024 >> 3);
    common_context->available_length.data[6] = (1152 >> 3);
    common_context->fkc_flags.genKey = 1;
    common_context->fkc_flags.presentHash = 0;
    common_context->fkc_flags.setKey = 1;
    common_context->fkc_flags.ableDH = 2;
    common_context->fkc_flags.cspInterface = 0;
    common_context->fkc_flags.dhSupportedAlgid = 3;
    common_context->fkc_flags.weakArithmetic = 1;
    common_context->fkc_flags.supportECDH = 1;
    common_context->unique = support_tcsdup(common_context->card_folder_name);
    if (!common_context->unique) {
	err = (DWORD)NTE_NO_MEMORY;
	goto done;
    }
    common_context->fkc_flags.SM = (chng.auth_type == AUTH_TYPE_AUTH_SESPAKE);
    common_context->fkc_flags.SM_type = 0;
    if (chng.auth_type_flags.root) { //-V547
	err = CreateDefaultAuthCtx(pCallCtx, &chng.root_params, chng.auth_type);
	if (err)
	    goto done;
	set_password_default(&chng.root_params, chng.auth_type);
    }
    if (chng.auth_type_flags.puk) { //-V547
	err = CreateDefaultAuthCtx(pCallCtx, &chng.puk_params, chng.auth_type);
	if (err)
	    goto done;
	set_password_default(&chng.puk_params, chng.auth_type);
    }

    err = fkchdimg_common_infofile_write(common_context, &chng);
done:
    DestroyChangeContext(pCallCtx, &chng);
    return err;
}

static DWORD root_read(pCP_CALL_CTX pCallCtx, TCommonConstContext *common_context, TInputContext *input_ctx)
{
    DWORD err;
    err = fkchdimg_common_infofile_read(pCallCtx, common_context, NULL);
    if (err) {
	err = reset_root_ctx(pCallCtx, common_context, input_ctx);
	if (err)
	    return err;
	err = fkchdimg_common_infofile_read(pCallCtx, common_context, NULL);
	if (err)
	    return err;
    }
    return (DWORD)ERROR_SUCCESS;
}

void DestroySM(TSecureMessagingContext * sm_ctx)
{
    if (!sm_ctx)
	return;
    if (sm_ctx->hEncKey)
	CryptDestroyKey(sm_ctx->hEncKey);
    if (sm_ctx->hMacKey)
	CryptDestroyKey(sm_ctx->hMacKey);
    if (sm_ctx->hMacHash)
	CryptDestroyHash(sm_ctx->hMacHash);
    if (sm_ctx->hMasterKey)
	CryptDestroyKey(sm_ctx->hMasterKey);
    if (sm_ctx->hProv)
	CryptReleaseContext(sm_ctx->hProv, 0);
    sm_ctx->hEncKey = 0;
    sm_ctx->hMacKey = 0;
    sm_ctx->hMacHash = 0;
    sm_ctx->hProv = 0;
}

DWORD get_auth_info(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE auth_type, TAuthParams * auth_info)
{
    DWORD code = (DWORD)ERROR_SUCCESS;

    if (!ctx || !auth_info)
	return (DWORD)ERROR_INVALID_PARAMETER;

    if (auth_type == AUTH_TYPE_TYPE_ROOT) {
	TCommonChangeableContext chngctx;
	memset(&chngctx, 0, sizeof(TCommonChangeableContext));
	code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
	if (code) {
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "fkchdimg_common_infofile_read error: 0x%x"), code));
	    return code;
	}
	*auth_info = chngctx.root_params;
	DestroyChangeContext(pCallCtx, &chngctx);
    }
    else if (auth_type == AUTH_TYPE_TYPE_PUK) {
	TCommonChangeableContext chngctx;
	memset(&chngctx, 0, sizeof(TCommonChangeableContext));
	code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
	if (code) {
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "fkchdimg_common_infofile_read error: 0x%x"), code));
	    return code;
	}
	*auth_info = chngctx.puk_params;
	DestroyChangeContext(pCallCtx, &chngctx);
    }
    else if (auth_type == AUTH_TYPE_TYPE_CONT) {
	TContainerConstContext const_ctx;
	code = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
	if (code) {
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "get_const_params error: 0x%x"), code));
	    return code;
	}
	*auth_info = const_ctx.auth_params;
	DestroyConstContext(pCallCtx, &const_ctx);
    }
    else {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "get_auth_info error: wrong auth_type")));
	return (DWORD)SCARD_E_FILE_NOT_FOUND;
    }
    return 0;
}

static DWORD createPredefinedFolders(TEmulContext * ctx) {
    DWORD code = 0;
    const TCHAR* folder_names[] = { TEXT("01"), TEXT("02") };
    size_t folder_names_amount = sizeof(folder_names) / sizeof(*folder_names);
    for (size_t i = 0; i < folder_names_amount; ++i) {
	const TCHAR* folder = folder_names[i];
	code = open_folder(ctx->common_context, folder, TRUE);
	if (code != (DWORD)ERROR_SUCCESS && code != (DWORD)NTE_EXISTS)
	    return code;

	//
    }
    ctx->folder = NULL;
    return code;
}

static DWORD CreateCommonContext(pCP_CALL_CTX pCallCtx, TCommonConstContext ** ctx,
    TCHAR * folder_name, TInputContext * input_ctx)
{
    TCommonConstContext * tmp_ctx;
    DWORD code;
    tmp_ctx = calloc(1, sizeof(TCommonConstContext));
    if (!tmp_ctx)
	return (DWORD)NTE_NO_MEMORY;
    code = hdimage_path_default(&(tmp_ctx->path), 1);
    if (code) {
	free(tmp_ctx);
	return code;
    }
    tmp_ctx->card_folder_name = folder_name;
    code = root_read(pCallCtx, tmp_ctx, input_ctx);
    if (code) {
	DestroyCommonContext(tmp_ctx);
	return code;
    }
    *ctx = tmp_ctx;
    return (DWORD)ERROR_SUCCESS;
}

void DestroyCommonContext(TCommonConstContext * ctx)
{
    if (!ctx)
	return;
    free(ctx->path);
    free(ctx->card_folder_name);
    free(ctx->unique);
    free(ctx);
}

void AddTag(BYTE * dest, BYTE * buffer, BYTE tag_value, BYTE length)
{
    dest[0] = tag_value;
    dest[1] = length;
    if (buffer)
	memcpy(dest + 2, buffer, length);
}

static BOOL needPredefinedFolders(TEmulContext * ctx) {
    return ctx->common_context->uni_flags.folders && !ctx->common_context->uni_flags.can_create_folder;
}

static DWORD emul_select_applet(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD out_len = 0;
    TAuthParams root_auth_params;
    TAuthParams puk_auth_params;
    TInputContext input_ctx;
    TCHAR *folder_name;
    BYTE auth_type = 0;
    DWORD code;

    if (ctx->common_context&&GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_CONT) {
	close_file(ctx);
	folder_close(pCallCtx, ctx);
	DestroyCommonContext(ctx->common_context);
	ctx->common_context = NULL;
	ctx->selected = FALSE;
    }

    input_ctx.auth_type = apdu[PCSC_DATA_NUM];
    input_ctx.is_functional = apdu[PCSC_DATA_NUM + 1];
    folder_name = support_tcsdup((TCHAR*)(apdu + PCSC_DATA_NUM + 2));

    code = CreateCommonContext(pCallCtx, &ctx->common_context, folder_name, &input_ctx);
    if (code) {
	return code;
    }
    if (needPredefinedFolders(ctx)) {
	createPredefinedFolders(ctx);
    }
    ctx->selected = TRUE;

    code = get_auth_info(pCallCtx, ctx, AUTH_TYPE_TYPE_ROOT, &root_auth_params);
    if (code) {
	return code;
    }
    code = get_auth_info(pCallCtx, ctx, AUTH_TYPE_TYPE_PUK, &puk_auth_params);
    if (code) {
	return code;
    }

    //сделаем заглушку для тега верхнего уровня
    AddTag(apdu_out + out_len, NULL, 0x86, 0);
    out_len += 2;

    // соберем структуру
    auth_type = ctx->common_context->auth_type;
    AddTag(apdu_out + out_len, &auth_type, 0x17, sizeof(auth_type));
    out_len += (sizeof(ctx->common_context->auth_type) + 2);

    if (auth_type == AUTH_TYPE_AUTH_SESPAKE) {
	AddTag(apdu_out + out_len, (BYTE*)&root_auth_params.sespake_params.AuthAlgNum, 0x20, 1); //-V112
	out_len += (1 + 2);
	if (auth_params_not_empty(&root_auth_params, auth_type)) {
	    AddTag(apdu_out + out_len, &root_auth_params.sespake_params.ind, 0x21, 1);
	    out_len += (1 + 2);
	    AddTag(apdu_out + out_len, root_auth_params.sespake_params.salt, 0x23, sizeof(root_auth_params.sespake_params.salt));
	    out_len += (sizeof(root_auth_params.sespake_params.salt) + 2);
	}
	AddTag(apdu_out + out_len, (BYTE*)&puk_auth_params.sespake_params.AuthAlgNum, 0x30, 1);
	out_len += (1 + 2);
	if (auth_params_not_empty(&puk_auth_params, auth_type)) {
	    AddTag(apdu_out + out_len, &puk_auth_params.sespake_params.ind, 0x31, 1);
	    out_len += (1 + 2);
	    AddTag(apdu_out + out_len, puk_auth_params.sespake_params.salt, 0x33, sizeof(puk_auth_params.sespake_params.salt));
	    out_len += (sizeof(puk_auth_params.sespake_params.salt) + 2);
	}
    }
    else if (auth_type == AUTH_TYPE_AUTH_SIMPLE) {
	TAuthParams cont_auth_params;

	AddTag(apdu_out + out_len, (BYTE*)&root_auth_params.simple_params.max_pass_len, 0x22, 1);
	out_len += (1 + 2);
	AddTag(apdu_out + out_len, (BYTE*)&root_auth_params.simple_params.min_pass_len, 0x24, 1);
	out_len += (1 + 2);
	AddTag(apdu_out + out_len, (BYTE*)&puk_auth_params.simple_params.max_pass_len, 0x32, 1);
	out_len += (1 + 2);
	AddTag(apdu_out + out_len, (BYTE*)&puk_auth_params.simple_params.min_pass_len, 0x34, 1);
	out_len += (1 + 2);

	cont_auth_params.simple_params.max_pass_len = MAX_PASSWD_LENGTH;
	cont_auth_params.simple_params.min_pass_len = MIN_PASSWD_LENGTH;
	AddTag(apdu_out + out_len, (BYTE*)&cont_auth_params.simple_params.max_pass_len, 0x42, 1);
	out_len += (1 + 2);
	AddTag(apdu_out + out_len, (BYTE*)&cont_auth_params.simple_params.min_pass_len, 0x44, 1);
	out_len += (1 + 2);
    }
    else
	return (DWORD)ERROR_INVALID_PARAMETER;

    // заполним длину у верхнего уровня
    apdu_out[1] = (BYTE)out_len - 2;
    *apdu_out_len = out_len;

    return (DWORD)ERROR_SUCCESS;
}

static void set_apdu_code(BYTE * apdu, DWORD code, DWORD * out_len)
{
    DWORD in_len = *out_len;
    if (code == (DWORD)ERROR_SUCCESS) {
	apdu[in_len] = 0x90;
	apdu[in_len + 1] = 0x00;
	*out_len = in_len + 2;
	return;
    }
    switch (code) {
    case ERROR_FILE_NOT_FOUND:
	apdu[0] = 0x6a;
	apdu[1] = 0x82;
	break;
    case ERROR_MORE_DATA:
	apdu[0] = 0x6C;
	apdu[1] = 0xFF;
	break;
    case NTE_EXISTS:
	apdu[0] = 0x6a;
	apdu[1] = 0x89;
	break;
    case ERROR_NOT_SUPPORTED:
	apdu[0] = 0x6a;
	apdu[1] = 0x70;
	break;
    case NTE_NO_KEY:
	apdu[0] = 0x6a;
	apdu[1] = 0x83;
	break;
    case SCARD_W_CANCELLED_BY_USER:
	apdu[0] = 0x69;
	apdu[1] = 0x81;
	break;
    case SCARD_W_SECURITY_VIOLATION:
	apdu[0] = 0x69;
	apdu[1] = 0x82;
	break;
    case SCARD_E_CARD_UNSUPPORTED:
	apdu[0] = 0x69;
	apdu[1] = 0x83;
	break;
    case SCARD_W_CHV_BLOCKED:
	apdu[0] = 0x63;
	apdu[1] = 0xC0;
	break;
    case SCARD_W_WRONG_CHV:
    {
	BYTE retries = apdu[0];
	apdu[0] = 0x63;
	apdu[1] = 0xC0;
	if (retries > 0x0F) {
	    code = (DWORD)NTE_FAIL;
	    break;
	}
	apdu[1] |= (retries & 0x0F);
	break;
    }
    case NTE_BAD_DATA:
	apdu[0] = 0x67;
	apdu[1] = 0x00;
	break;
    case CPR_ERR_RDR_NEED_PUK_AUTH:
	apdu[0] = 0x67;
	apdu[1] = 0x01;
	break;
    case CPR_ERR_RDR_NEED_ROOT_AUTH:
	apdu[0] = 0x67;
	apdu[1] = 0x02;
	break;
    case CPR_ERR_RDR_NEED_CONT_AUTH:
	apdu[0] = 0x67;
	apdu[1] = 0x03;
	break;
    case CPR_ERR_RDR_NEED_APPLET:
	apdu[0] = 0x67;
	apdu[1] = 0x04; //-V112
	break;
    case CPR_ERR_RDR_SM:
	apdu[0] = 0x67;
	apdu[1] = 0x05;
	break;
    case CPR_ERR_RDR_NEED_OPEN_FOLDER:
	apdu[0] = 0x67;
	apdu[1] = 0x08;
	break;
    default:
	apdu[0] = 0x6a;
	apdu[1] = 0x00;
    }
    *out_len = RESPONSE_LENGTH;
}

static DWORD on_select(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu_in, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD err = (DWORD)ERROR_INVALID_PARAMETER;
    if (apdu_in[PCSC_P1_NUM] == SELECT_APPLET_P1)
	return emul_select_applet(pCallCtx, ctx, apdu_in, apdu_out, apdu_out_len);
    if (apdu_in[PCSC_P1_NUM] == SELECT_FOLDER_P1)
	err = emul_folder_open(pCallCtx, ctx, apdu_in, apdu_out, apdu_out_len);
    else if (apdu_in[PCSC_P1_NUM] == SELECT_FILE_P1)
	err = emul_file_open(ctx, apdu_in, apdu_out, apdu_out_len);
    else if (apdu_in[PCSC_P1_NUM] == SELECT_ENUM_P1) {
	BOOL isFirst;
	if (apdu_in[PCSC_P2_NUM] == SELECT_ENUM_OPEN_P2)
	    isFirst = TRUE;
	else if (apdu_in[PCSC_P2_NUM] == SELECT_ENUM_NEXT_P2)
	    isFirst = FALSE;
	else
	    return (DWORD)ERROR_INVALID_PARAMETER;
	err = emul_folder_enum(ctx, isFirst, apdu_out, apdu_out_len);
    }
    return err;
}
long g_sleeptime = 0; //e.g. 5 seconds?
long g_sleep_on_Nth_apdu = 0; //don't use less then 200: otherwise windows won't recognize emulator as card
long g_cur_apdu = 0;
BOOL g_evil_mode = FALSE;
TSupportOnce g_env_params_control = { 0 };

static void init_fuzzing_params(void) {
    const char* c_sleeptime = getenv("FKCEMUL_SLEEP_IN_SECONDS");
    const char* c_sleep_number = getenv("FKCEMUL_SLEEP_PERIOD_IN_COMMANDS");
    if (NULL != c_sleeptime && NULL != c_sleep_number) {
	g_sleeptime = atol(c_sleeptime);
	g_sleep_on_Nth_apdu = atol(c_sleep_number);
	if (0 != g_sleeptime && 0 != g_sleep_on_Nth_apdu) {
	    g_evil_mode = TRUE;
	    DbTrace(DB_TRACE, (FTEXT(db_ctx, "evil mode is on. will sleep for %ld seconds every %ld APDU commands"), g_sleeptime, g_sleep_on_Nth_apdu));
	}
	else {
	    DbTrace(DB_TRACE, (FTEXT(db_ctx, "evil mode is off")));
	}
    }
}

int32_t sm_counter = 0;
void process_apdu(TEmulContext * ctx, BYTE * apdu_in, DWORD apdu_len, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD err = (DWORD)ERROR_NOT_SUPPORTED;
    BYTE apdu_naked_in[MAX_APDU_LEN] = { 0 };
    BYTE apdu_naked_out[MAX_APDU_LEN] = { 0 };
    DWORD apdu_naked_out_length = 0;
    DWORD command_type;
    BOOL isSecureCommand;
    BOOL isSelectCommand = FALSE;
    support_once(&g_env_params_control, init_fuzzing_params);
    if (g_evil_mode) {
	DbTrace(DB_TRACE, (FTEXT(db_ctx, "Processing Nth apdu: %ld"), g_cur_apdu));
	if ((g_cur_apdu++ == g_sleep_on_Nth_apdu)) {
	    DbTrace(DB_TRACE, (FTEXT(db_ctx, "Sleep for %ld seconds"), g_sleeptime));
	    CPRO_SLEEP_MS(1000 * g_sleeptime);
	    g_cur_apdu = 0;
	}
    }

    if (!ctx || !apdu_in || !apdu_out || !apdu_out_len) {
	return;
    }

    isSecureCommand = (apdu_in[PCSC_CLA_NUM] & 0x04) ? TRUE : FALSE;

    if ((GET_AUTH_ALG(ctx->current_auth_type) == AUTH_TYPE_AUTH_SESPAKE) && isSecureCommand) {
	// у нас зажжен SM и пришедшая команда, вроде, тоже зашифрована
	err = decrypt_apdu(ctx, sm_counter, apdu_in, apdu_len, apdu_naked_in);
	if (err) {
	    DestroySM(&(ctx->sm_ctx));
	    ctx->current_auth_type = 0;
	    set_apdu_code(apdu_out, err, apdu_out_len);
	    return;
	}
    }
    else if ((GET_AUTH_ALG(ctx->current_auth_type) != AUTH_TYPE_AUTH_SESPAKE) && !isSecureCommand) {
	// если не было SM и пришла !SM-команда, пробуем выполнить в открытом виде
	memcpy(apdu_naked_in, apdu_in, apdu_len);
    }
    else if ((GET_AUTH_ALG(ctx->current_auth_type) == AUTH_TYPE_AUTH_SESPAKE) && !isSecureCommand) {
	// если в карте зажжен SM, а пришла !SM-команда => к нам стучается из другого контекст:
	// сбросим свое SM-состояние и выполним команду в открытом виде
	DestroySM(&(ctx->sm_ctx));
	ctx->current_auth_type = 0;
	memcpy(apdu_naked_in, apdu_in, apdu_len);
    }
    else if (!ctx->current_auth_type && isSecureCommand) {
	// в карте не зажжен SM, но пришла SM-команда => просто вернем ошибку, что провайдеру нужно восстановить SM
	set_apdu_code(apdu_out, (DWORD)CPR_ERR_RDR_SM, apdu_out_len);
	return;
    }
    else if ((GET_AUTH_ALG(ctx->current_auth_type) != AUTH_TYPE_AUTH_SESPAKE) && isSecureCommand) {
	// в карте не SESPAKE, но пришла SM-команда => вернем ошибку
	set_apdu_code(apdu_out, (DWORD)NTE_FAIL, apdu_out_len);
	return;
    }
    command_type = apdu_naked_in[PCSC_INS_NUM];

    //если не было выбора приложения и пришел не SELECT APPLET, просим выбрать
    if (command_type == SELECT_INS && apdu_naked_in[PCSC_P1_NUM] == SELECT_APPLET_P1)
	isSelectCommand = TRUE;

    if (!ctx->selected && !isSelectCommand)
	err = (DWORD)CPR_ERR_RDR_NEED_APPLET;
    else {
	switch (command_type) {
	case SELECT_INS:
	    err = on_select(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
	    break;
	case CREATE_INS:
	    if ((apdu_naked_in[PCSC_DATA_NUM] == 0x85) && (apdu_naked_in[PCSC_DATA_NUM + 1] > 0)) {
		if (apdu_naked_in[PCSC_DATA_NUM + 2] == 1)
		    err = emul_create_folder(NULL, ctx, apdu_naked_in);
		else if (apdu_naked_in[PCSC_DATA_NUM + 2] == 0)
		    err = emul_create_file(ctx, apdu_naked_in);
	    }
	    break;
	case DELETE_INS:
	    if (apdu_naked_in[PCSC_P1_NUM] == DELETE_FILE_P1)
		err = emul_file_unlink(ctx);
	    else if (apdu_naked_in[PCSC_P1_NUM] == DELETE_FOLDER_P1)
		err = emul_folder_remove(NULL, ctx);
	    break;
	case SET_LENGTH_INS:
	    err = emul_file_chsize(NULL, ctx, apdu_naked_in);
	    break;
	case READ_INS:
	    err = emul_file_read(ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
	    break;
	case WRITE_INS:
	    err = emul_file_write(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
	    break;
	case GET_DATA_INS:
	    if (apdu_naked_in[PCSC_P1_NUM] == GET_DATA_P1) {
		if (apdu_naked_in[PCSC_P2_NUM] == GET_DATA_UNIQUE_P2)
		    err = emul_get_unique(ctx, apdu_naked_out, &apdu_naked_out_length);
		else if (apdu_naked_in[PCSC_P2_NUM] == GET_DATA_DEFAULT_FOLDER_P2)
		    err = emul_get_default_folder(NULL, ctx, apdu_naked_out, &apdu_naked_out_length);
		else if (apdu_naked_in[PCSC_P2_NUM] == GET_DATA_ALGID_INFO_P2)
		    err = emul_get_algid_info(NULL, ctx, apdu_naked_out, &apdu_naked_out_length);
		else if (apdu_naked_in[PCSC_P2_NUM] == GET_DATA_PASSWORD_TYPE_P2)
		    err = emul_get_password_type(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
		else if (apdu_naked_in[PCSC_P2_NUM] == GET_DATA_PUBKEY_PARAM_P2)
		    err = emul_get_pubkey_param(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
		else if (apdu_naked_in[PCSC_P2_NUM] == GET_DATA_PUBKEY_PARAM_RSA_P2)
		    err = emul_get_pubkey_param_rsa(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
		else if (apdu_naked_in[PCSC_P2_NUM] == GET_DATA_AVAILABLE_LENGTH_P2)
		    err = emul_get_available_len(NULL, ctx, apdu_naked_out, &apdu_naked_out_length);
		else
		    err = emul_get_param(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
	    }
	    else
		err = (DWORD)ERROR_INVALID_PARAMETER;
	    break;
	case CHANGE_REF_DATA_INS:
	    if (apdu_naked_in[PCSC_P1_NUM] == CHANGE_REF_DATA_P1) {
		BYTE ref_data = apdu_naked_in[PCSC_P2_NUM];
		if (ref_data & CHANGE_REF_DATA_PIN_P2)
		    err = emul_change_login(NULL, ctx, apdu_naked_in);
		else if (ref_data & CHANGE_REF_DATA_SESPAKE_INFO_P2)
		    err = emul_set_auth_info(NULL, ctx, apdu_naked_in);
		else if (ref_data & CHANGE_REF_DATA_PRIV_KEY_P2) {
		    if ((ref_data & CHANGE_REF_DATA_PRIV_KEY_P2_2012) == CHANGE_REF_DATA_PRIV_KEY_P2_2012)
			err = emul_key_set_2012(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
		}
		else
		    err = (DWORD)ERROR_INVALID_PARAMETER;
	    }
	    else
		err = (DWORD)ERROR_INVALID_PARAMETER;
	    break;
	case GENERATE_KEY_INS:
	    if (apdu_naked_in[PCSC_P1_NUM] == GENERATE_KEY_P1_RSA)
		err = emul_new_key_rsa(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
	    else
		err = emul_new_key_2012(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
	    break;
	case PERF_SEC_OPER_INS:
	    if (apdu_naked_in[PCSC_P1_NUM] == PERF_SEC_OPER_GENERATE_SIGNATURE_P1)
		err = emul_signature_2012(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
	    if (apdu_naked_in[PCSC_P1_NUM] == PERF_SEC_OPER_GENERATE_EXPTMOD_RSA_P1)
		err = emul_exptmod_rsa(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
	    else if (apdu_naked_in[PCSC_P1_NUM] == PERF_SEC_OPER_DH_P1)
		err = emul_dh_2012(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
	    break;
	case CLEAR_TRIES_INS:
	    err = emul_clear_tries(ctx, apdu_naked_in);
	    break;
	case SESPAKE_INS:
	    if ((apdu_naked_in[PCSC_P1_NUM] & SESPAKE_P1_YEAR_MASK) == SESPAKE_P1_2012) {
		err = emul_sespake_auth_challenge_2012(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
		if (err == (DWORD)ERROR_SUCCESS)
		    sm_counter = 0;
	    }
	    break;
	case PUT_DATA_INS:
	    if ((apdu_naked_in[PCSC_P1_NUM] == PUT_DATA_P1) && apdu_naked_in[PCSC_P2_NUM] == PUT_DATA_DEFAULT_P2)
		err = emul_default_set(NULL, ctx, apdu_naked_in);
	    else
		err = (DWORD)ERROR_NOT_SUPPORTED;
	    break;
	case HASH_OPTIONS_INS:
	    if (apdu_naked_in[PCSC_P1_NUM] == HASH_INIT_CTX_P1)
		err = emul_hash_init_context(ctx, apdu_naked_in);
	    else if (apdu_naked_in[PCSC_P1_NUM] == HASH_DATA_P1)
		err = emul_hash_data(ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
	    else if (apdu_naked_in[PCSC_P1_NUM] == HASH_GET_VAL_P1)
		err = emul_hash_get_value(ctx, apdu_naked_out, &apdu_naked_out_length);
	    else
		err = (DWORD)ERROR_INVALID_PARAMETER;
	    break;
	case VERIFY_INS:
	    if (GET_AUTH_ALG(ctx->current_auth_type) == AUTH_TYPE_AUTH_SESPAKE) {
		DestroySM(&ctx->sm_ctx);
		ctx->current_auth_type = 0;
		err = (DWORD)CPR_ERR_RDR_SM;
	    }
	    else {
		err = emul_simple_login(NULL, ctx, apdu_naked_in, apdu_naked_out, &apdu_naked_out_length);
	    }
	    break;
	case LOGOUT_INS:
	    if (GET_AUTH_ALG(ctx->current_auth_type) == AUTH_TYPE_AUTH_SESPAKE) {
		DestroySM(&ctx->sm_ctx);
	    }
	    ctx->current_auth_type = 0;
	    err = ERROR_SUCCESS;
	    break;
	default:
	    err = (DWORD)ERROR_NOT_SUPPORTED;
	}
    }
    set_apdu_code(apdu_naked_out, err, &apdu_naked_out_length);

    //encrypt
    if (GET_AUTH_ALG(ctx->current_auth_type) == AUTH_TYPE_AUTH_SESPAKE && isSecureCommand) {
	err = encrypt_response(ctx, sm_counter, apdu_naked_out, apdu_naked_out_length, apdu_out, apdu_out_len);
	if (err) {
	    DestroySM(&ctx->sm_ctx);
	    ctx->current_auth_type = 0;
	    set_apdu_code(apdu_out, (DWORD)NTE_FAIL, apdu_out_len);
	}
	else
	    sm_counter++;
    }
    else {
	memcpy(apdu_out, apdu_naked_out, apdu_naked_out_length);
	*apdu_out_len = apdu_naked_out_length;
    }
}
