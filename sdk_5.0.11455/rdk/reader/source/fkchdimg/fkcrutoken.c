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
* \version $Revision: 192127 $
* \date $Date:: 2019-04-15 16:55:57 +0300#$
* \author $Author: frolov $
* \brief Функция открытия контекста поиска следующей папки.
*/

#include "fkchdimgprj.h"
#include "fkccommon.h"
#include "reader.kit/rdr_ver.h"
#include "reader.kit/scard_reg.h"
#define RT_FULL_UNIQUE_LENGTH 20 

static unsigned short BigEndian2short(BYTE* buf)
{
    unsigned short res = 0;
    int i = 0;
    for (i = 0; i < 2; i++) {
	unsigned short arg = (unsigned short)buf[i] & 0xff;
	res += arg << (8 * (1 - i));
    }
    return res;
} // BigEndian2short

static DWORD get_rutoken_error(unsigned short error, DWORD * retries_out)
{
    UNUSED(retries_out);
    switch (error) {
	case 0x9000:
	    return (DWORD)ERROR_SUCCESS;
	case 0x6f8B:
	    return (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS;
	case 0x6982:
	case 0x6FA5:
	case 0x6FA6:
	    return (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	case 0x6996:
	    return (DWORD)SCARD_W_WRONG_CHV;
	case 0x6986:
	    return (DWORD)CPR_ERR_RDR_NEED_OPEN_FOLDER;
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
	case 0x6FA9:
	    return (DWORD)NTE_BAD_ALGID;
	case 0x6FAA:
	case 0x6FAB:
	    return (DWORD)CRYPT_E_HASH_VALUE;
	case 0x6985:
	case 0x6fa7:
	case 0x6FA4:
	    return (DWORD)CPR_ERR_RDR_SM;
	case 0x6983:
	    return (DWORD)SCARD_W_CHV_BLOCKED;
	case 0x6a84: 
	    return (DWORD)NTE_TOKEN_KEYSET_STORAGE_FULL;
	default:
	    return (DWORD)NTE_FAIL;
    }
}

static DWORD rutoken_GetAuthBlockInfo(TFKCHDImgContext* ctx, WORD wEKEAuthID)
{
    BYTE  apdu[PCSC_APDU_HEADER] = {0x80,0x24,0x02,0x00};
    BYTE  response[MAX_APDU_LEN];
    size_t out_len = 0x00;
    size_t apdu_len = 0;
    DWORD code = 0;
    BYTE* V;
    size_t L;
    BYTE  AuthEKEAlg;
    BYTE  ind;
    TAuthParams12* authParam;
    BYTE data[MAX_APDU_LEN];

    if (wEKEAuthID == 0xf001)
	authParam = &ctx->puk_params;
    else if (wEKEAuthID == 0xf002)
	authParam = &ctx->root_params;
    else
	return (DWORD)ERROR_INVALID_PARAMETER;

    data[apdu_len++] = 0x70;
    data[apdu_len++] = (BYTE)sizeof(wEKEAuthID);
    data[apdu_len++] = (BYTE)(wEKEAuthID >> 8);
    data[apdu_len++] = (BYTE)(wEKEAuthID & 0xFF);

    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, data, apdu_len, response, &out_len, NULL);
    if (code)
	return code;
    if (out_len == 0)
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (0 == (V = getTLV(0x70, response, out_len - 2, &L)) || L != 2) // Authentication EKE block ID //-V525
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;

    if (0 == (V = getTLV(0x8A, response, out_len - 2, &L)) || L != 1) // LCS
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    // Получим ID алгоритма аутентификации
    if (0 == (V = getTLV(0x53, response, out_len - 2, &L)) || L != 1) // Algorithm ID
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    AuthEKEAlg = *V;
    if (!AuthEKEAlg)
	AuthEKEAlg = RDR_FKC_IDG_CP_UNKNOWN;
    authParam->params.sespake_params.AuthAlgNum = AuthEKEAlg;
    // Получим salt
    if (0 == (V = getTLV(0x65, response, out_len - 2, &L)) || L != 16) // salt
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    memcpy(authParam->params.sespake_params.salt, V, 16);
    // FIXME
    if (0 == (V = getTLV(0x64, response, out_len - 2, &L)) || L != 1) // ind
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    ind = *V;

    if (AuthEKEAlg != RDR_FKC_IDG_CP_UNKNOWN) {
	authParam->params.sespake_params.auth_order_length = GetLengthByAlgid(authParam->params.sespake_params.AuthAlgNum);
	authParam->params.sespake_params.ind = ind;
    }

    // FIXME
    // Задаем алгоритм ключевой пары

    if (wEKEAuthID == 0xf001)
	authParam->auth_type = AUTH_TYPE_TYPE_PUK;
    else 
	authParam->auth_type = AUTH_TYPE_TYPE_ROOT;

    return (DWORD)ERROR_SUCCESS;
}

static DWORD rutoken_GetAuthBlockCounter(TFKCHDImgContext* ctx, WORD wEKEAuthID, TReaderInfoGetParam* inf, BOOL* bIsAuth)
{
    BYTE  apdu[PCSC_APDU_HEADER] = {0x80,0x24,0x02,0x00};
    BYTE  response[MAX_APDU_LEN];
    size_t out_len = 0;
    size_t apdu_len = 0;
    DWORD code = 0;
    BYTE* V;
    size_t L;
    DWORD C5;
    BYTE data[MAX_APDU_LEN];

    data[apdu_len++] = 0x70;
    data[apdu_len++] = (BYTE)sizeof(wEKEAuthID);
    data[apdu_len++] = (BYTE)(wEKEAuthID >> 8);
    data[apdu_len++] = (BYTE)(wEKEAuthID & 0xFF);

    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, data, apdu_len, response, &out_len, NULL);
    if (code)
	return code;

    if (out_len == 0)
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (0 == (V = getTLV(0x70, response, out_len - 2, &L)) || L != 2) // Authentication EKE block ID //-V525
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;

    if (0 == (V = getTLV(0x8A, response, out_len - 2, &L)) || L != 1) // LCS
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    // Получим ID алгоритма аутентификации
    if (0 == (V = getTLV(0x53, response, out_len - 2, &L)) || L != 1) // Algorithm ID
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    // Получим salt
    if (0 == (V = getTLV(0x65, response, out_len - 2, &L)) || L != 16) // salt
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;

    if (0 == (V = getTLV(0x41, response, out_len - 2, 0))) // C1
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    //if (inf)
    //	inf->info.counters.counters[0] = BigEndian2uint(V);
    if (inf)
	inf->info.sespake_counters.counters[TSespakeCounterType_SESPAKE] = *((DWORD*)V);
    if (0 == (V = getTLV(0x44, response, out_len - 2, 0))) // C4
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    //if (inf)
    //	inf->info.counters.counters[3] = BigEndian2uint(V);
    if (inf)
	inf->info.sespake_counters.counters[TSespakeCounterType_fail] = *((DWORD*)V);
    if (0 == (V = getTLV(0x45, response, out_len - 2, 0))) // C5
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    C5 = ((DWORD)*V) << 24;
    //if (inf)
    //	inf->info.counters.counters[4] = *V;
    if (inf)
	inf->info.sespake_counters.counters[TSespakeCounterType_cfail] = C5;
    // Получим состояние защищенного канала
    if (0 == (V = getTLV(0x52, response, out_len - 2, &L)) || L != 1) // Algorithm ID
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (bIsAuth)
	*bIsAuth = *V;

    return (DWORD)ERROR_SUCCESS;
}

static DWORD get_current_sespake_counters_rutoken(TFKCHDImgContext * ctx, TReaderInfoGetParam * inf)
{
    WORD  wEKEAuthID = 0xf002;
    if (inf->info.sespake_counters.auth_type == AUTH_TYPE_TYPE_ROOT)
	wEKEAuthID = ctx->wRootID;
    else if (inf->info.sespake_counters.auth_type == AUTH_TYPE_TYPE_PUK)
	wEKEAuthID = 0xf001;
    else
	return (DWORD)NTE_NOT_SUPPORTED;

    return rutoken_GetAuthBlockCounter(ctx, wEKEAuthID, inf, 0);
}

static DWORD get_param_rutoken(TSupSysContext * context, TSupSysInfo* info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    TReaderInfoGetParam * inf = (TReaderInfoGetParam*)info;
    DWORD code;
    BYTE apdu_in[PCSC_APDU_HEADER] = {0x80, 0x21, 0x01};
    BYTE apdu_out[256] = {0};
    size_t out_len = 0;
   
    switch (inf->paramID) {
	case TCEP_auth_types:
	    code = ctx->simple_apdu(ctx->reader, FALSE, get_rutoken_error, apdu_in, NULL, 0, apdu_out, &out_len, NULL);
	    if (code)
		return code;
	   {
		BYTE* V;
		size_t L;
		WORD  flags;
		// FIXME
		//Флаги наличия на носителе соответствующих аутентификаций
		//#define AUTH_FLAG_TYPE_PUK 1
		//#define AUTH_FLAG_TYPE_ROOT (AUTH_FLAG_TYPE_PUK<<1)
		//#define AUTH_FLAG_TYPE_CONT (AUTH_FLAG_TYPE_ROOT<<1)зоват
		//#define AUTH_FLAG_TYPE_USER_PIN1 (AUTH_FLAG_TYPE_CONT<<1)
		//#define AUTH_FLAG_TYPE_USER_PIN2 (AUTH_FLAG_TYPE_USER_PIN1<<1)
		//#define AUTH_FLAG_TYPE_ROOT_CONT (AUTH_FLAG_TYPE_USER_PIN2<<1)

		// Проверим, в какой концепции работает ФКН2
		if (0 == (V = getTLV(0x4a, apdu_out, out_len - 2, &L)) || L != 2) // flags
		    return (DWORD)SCARD_W_UNSUPPORTED_CARD;

		flags = BigEndian2short(V);

		if (flags & 0x08)
		    return (DWORD)SCARD_W_UNSUPPORTED_CARD;
		inf->info.auth_types = AUTH_FLAG_TYPE_PUK | AUTH_FLAG_TYPE_ROOT_CONT | AUTH_FLAG_TYPE_ROOT | AUTH_FLAG_TYPE_CAN_CHANGE_AUTH; 
		ctx->auth_types = inf->info.auth_types;
		ctx->auth_inited.puk = (flags & 0x100) ? 1 : 0;
		ctx->auth_inited.cont = (flags & 0x400) ? 1 : 0; /* чисто посмотреть, что за контроллер такой*/
		ctx->auth_inited.root = (flags & 0x200) ? 1 : 0; /* скорее всего, под "пользователем" актива имеется ввиду наш root*/
		if (!ctx->auth_inited.puk) inf->info.auth_types |= AUTH_FLAG_TYPE_IS_DEF_PUK;
		if (!ctx->auth_inited.root) inf->info.auth_types |= AUTH_FLAG_TYPE_IS_DEF_ROOT;
		if (0 == (V = getTLV(0x76, apdu_out, out_len - 2, &L)) || L != 2)
		    return (DWORD)SCARD_W_UNSUPPORTED_CARD;
		ctx->wRootID = BigEndian2short(V);
	    }
	    break;
	case TCEP_fkc_crypt_flags:
	    inf->info.fkc_crypt_flags.mode = RDR_FKC_CIPHER_MODE_CNT;
	    break;
	case TCEP_fkc_flags:
	     {
		BYTE* V;
		WORD  flags;
		code = ctx->simple_apdu(ctx->reader, FALSE, get_rutoken_error, apdu_in, NULL, 0, apdu_out, &out_len, NULL);
		if (code)
		    return code;
		if (out_len == 0)
		    return (DWORD)SCARD_W_UNSUPPORTED_CARD;
		if (0 == (V = getTLV(0x4a, apdu_out, out_len - 2, 0))) // flags
		    return (DWORD)SCARD_W_UNSUPPORTED_CARD;
		flags = BigEndian2short(V);
		inf->info.fkc_flags.genKey = (flags & 0x02) ? 1 : 0;
		inf->info.fkc_flags.presentHash = 0;
		inf->info.fkc_flags.setKey = (flags & 0x01) ? 1 : 0;
		inf->info.fkc_flags.SM = 1;
		inf->info.fkc_flags.ableDH = 2;
      	        inf->info.fkc_flags.dh_supported_algid = 3;
	    }
	    break;
	case TCEP_default_password_auth_type_ascii:
	    if ((inf->info.any_password_ascii.auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	    {
		if (inf->info.any_password_ascii.max_length < 8) {
		    return (DWORD)ERROR_MORE_DATA;
		}
		strcpy(inf->info.any_password_ascii.password, (char*)"12345678");
		break;
	    } else if ((inf->info.any_password_ascii.auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	    {
		if (inf->info.any_password_ascii.max_length < 8) {
		    return (DWORD)ERROR_MORE_DATA;
		}
		strcpy(inf->info.any_password_ascii.password, (char*)"87654321");
		break;
	    } else
		return (DWORD)ERROR_INVALID_PARAMETER;
	case TCEP_sespake_counters:
	    return get_current_sespake_counters_rutoken(ctx, inf);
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

static DWORD get_auth_info_rutoken(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAuthInfo * teke = (TReaderInfoAuthInfo *)info;
    DWORD code;
    TAuthParams12 * auth_params;
    WORD  wEKEAuthID = 0;    
    if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT) {
	// Получим ID алгоритма аутентификации
	wEKEAuthID = ctx->wRootID;
    }
    else if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK) {
	wEKEAuthID = 0xf001;
    }
    else {
	return (DWORD)NTE_FAIL;
    }

    if (wEKEAuthID) {
	// Читаем параметры Администратора, Контролёра или блока аутентификации по EKE контейнера
	code = rutoken_GetAuthBlockInfo(ctx, wEKEAuthID);
	if (code)
	    return code;
    }
    if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT) {
	auth_params = &ctx->root_params;
    }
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

static DWORD select_applet_rutoken(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    unsigned inf = *(unsigned*)info;
    BYTE response[256] = {0};
    size_t out_len = 256;
    DWORD code;
    BYTE salt[16] = {0xeb, 0xe9, 0xbb, 0xf1, 0xf1, 0x49, 0x90, 0x52, 0xae, 0xd6, 0x6c, 0xe1, 0x84, 0xbe, 0x23, 0x29};
    BYTE* V;
    BYTE  TokenID[8];
    DWORD flags;

    BYTE rt_cmd[PCSC_APDU_HEADER] = {0x00, 0xCA, 0x01, 0x8C};
    BYTE apdu_rut[PCSC_APDU_HEADER] = {0x80, 0x21, 0x01, 0x00};

    out_len = 0x00;
    code = ctx->simple_apdu(ctx->reader, FALSE, get_rutoken_error, rt_cmd, NULL, 0, response, &out_len, NULL);
    if (code)
	return code;
    // точно рутокен, осталось понять, ФКН ли
    if ((response[4] & 0x20) != 0x20)
	return (DWORD)ERROR_FILE_NOT_FOUND;
    
    out_len = 0x00;
    code = ctx->simple_apdu(ctx->reader, FALSE, get_rutoken_error, apdu_rut, NULL, 0, response, &out_len, NULL);
    if (code)
	return code;
    if (0 == (V = getTLV(0x41, response, out_len - 2, 0))) // C1
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (0 == (V = getTLV(0x42, response, out_len - 2, 0))) // C2
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (0 == (V = getTLV(0x43, response, out_len - 2, 0))) // C3
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (0 == (V = getTLV(0x44, response, out_len - 2, 0))) // C4
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (0 == (V = getTLV(0x45, response, out_len - 2, 0))) // C5
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (0 == (V = getTLV(0x73, response, out_len - 2, 0))) // Container Default
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    V = getTLV(0x74, response, out_len - 2, 0); // EKE Контролёра
    if (0 == (V = getTLV(0x74, response, out_len - 2, 0))) // EKE Пользователя
    {
    }
    if (0 == (V = getTLV(0x75, response, out_len - 2, 0))) // ID Administrator or PUK //-V525
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (0 == (V = getTLV(0x4a, response, out_len - 2, 0))) // flags
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (0 == (V = getTLV(0x4a, response, out_len - 2, 0))) // SM Mode
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    flags = BigEndian2short(V);
    if (flags & 0x08)
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    ctx->auth_inited.puk = (flags & 0x100) ? 1 : 0;
    ctx->auth_inited.cont = (flags & 0x400) ? 1 : 0; /* чисто посмотреть, что за контроллер такой*/
    ctx->auth_inited.root = (flags & 0x200) ? 1 : 0; /* скорее всего, под "пользователем" актива имеется ввиду наш root*/

    if (0 == (V = getTLV(0x46, response, out_len - 2, 0))) // PUK try counter
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (0 == (V = getTLV(0x4c, response, out_len - 2, 0))) // ID token
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    memcpy(TokenID, V, 8);
    if (0 == (V = getTLV(0x4d, response, out_len - 2, 0))) // Free memory size
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;

    if (0 == (V = getTLV(0x4e, response, out_len - 2, 0))) // FKN2 identify data version
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;

    ctx->root_params.auth_type = 0x03;  // AUTH_TYPE_AUTH_SESPAKE
    ctx->root_params.params.sespake_params.AuthAlgNum = 0x02; // CryptoPro A 2001
    ctx->root_params.params.sespake_params.ind = 1;           // 
    memcpy(ctx->root_params.params.sespake_params.salt, salt, RDR_FKC_RNDM_SIZE_512);
    ctx->root_params.params.sespake_params.auth_order_length = RDR_FKC_COORD_SIZE_256;

    ctx->cont_params.auth_type = 0x03;  // AUTH_TYPE_AUTH_SESPAKE
    
    ctx->applet_num = inf;
    return 0;
}

static DWORD get_password_type_rutoken(TSupSysContext * context, TSupSysInfo* info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TRdrLoginInfoType * type = (TRdrLoginInfoType*)info;
    if ((*type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	*type = AUTH_TYPE_TYPE_ROOT | ctx->root_params.auth_type;
    else if ((*type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	*type = AUTH_TYPE_TYPE_PUK | AUTH_TYPE_AUTH_SESPAKE;
    else
	return ERROR_INVALID_PARAMETER;

    return ERROR_SUCCESS;
}

static DWORD get_algid_info_rutoken(TSupSysContext * context, TSupSysInfo * info)
{
    UNUSED(context);
    TReaderInfoAlgIds * algids = (TReaderInfoAlgIds*)info;
    DWORD code = ERROR_SUCCESS;   
    if (!algids->forUserKey) {
	if (algids->algs == NULL) {
	    algids->size = 3;
	    return 0;
	}
	if (algids->size < 3) {
	    algids->size = 3;
	    return (DWORD)ERROR_MORE_DATA;
	}
	algids->algs[0] = RDR_FKC_IDG_CP_A_PARAMSET;
	algids->algs[1] = RDR_FKC_IDG_CP_C_PARAMSET;
	algids->algs[2] = RDR_FKC_IDG_CP_A_256_PARAMSET;
	return 0;
    }
    if (algids->algs == NULL) {
	algids->size = 7;
	goto done;
    }
    if (algids->size < 7) {
	algids->size = 7;
	code = (DWORD)ERROR_MORE_DATA;
	goto done;
    }
    algids->size = 7;
    algids->algs[0] = RDR_FKC_IDG_CP_A_PARAMSET;
    algids->algs[1] = RDR_FKC_IDG_CP_B_PARAMSET;
    algids->algs[2] = RDR_FKC_IDG_CP_C_PARAMSET;
    algids->algs[3] = RDR_FKC_IDG_CP_A_256_PARAMSET;
    algids->algs[4] = RDR_FKC_IDG_CP_A_512_PARAMSET;
    algids->algs[5] = RDR_FKC_IDG_CP_B_512_PARAMSET;
    algids->algs[6] = RDR_FKC_IDG_CP_C_512_PARAMSET;
done:
    return code;
}

static DWORD set_auth_info_rutoken(TSupSysContext * context, TSupSysInfo* info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoAuthInfo * teke = (TReaderInfoAuthInfo*)info;
    DWORD code = ERROR_SUCCESS;
    BYTE apdu[PCSC_APDU_HEADER] = {0x80,  0x24, 0x00, 0x00};
    size_t apdu_len = 0;
    TAuthParams12 * auth_params;
    BYTE* buf;
    WORD  wEKEAuthID = 0;
    BYTE data[MAX_APDU_LEN];

    buf = data;

    if ((teke->info.info_sespake.flags & 0x07) != 0x07)
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (teke->info.info_sespake.flags & 1) {
	*buf++ = 0x53; // Algorithm ID
	*buf++ = 1;
	*buf++ = (BYTE)teke->info.info_sespake.group_id; // RDR_FKC_IDG_CP_A_PARAMSET = 2
    }
    if (teke->info.info_sespake.flags & 2) {
	*buf++ = 0x64; // ind = 1..3
	*buf++ = 1;
	*buf++ = teke->info.info_sespake.ind;
	*buf++ = 0x65; // salt
	*buf++ = RDR_FKC_RNDM_SIZE_512; // 16
	memcpy(buf, teke->info.info_sespake.salt, RDR_FKC_RNDM_SIZE_512);
	buf += RDR_FKC_RNDM_SIZE_512;
    }
    if (teke->info.info_sespake.flags & 4) {
	*buf++ = 0x63; // Qpw
	*buf++ = 64;
	memcpy_rev(buf, teke->info.info_sespake.Qpw->x, 32); //-V512
	buf += 32;
	memcpy_rev(buf, teke->info.info_sespake.Qpw->y, 32); //-V512
	buf += 32;
    }

    if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT) {
	auth_params = &ctx->root_params;
	wEKEAuthID = 0xf002;
    }
    else if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK) {
	auth_params = &ctx->puk_params;
	wEKEAuthID = 0xf001;
    }
    else {
	return (DWORD)NTE_FAIL;
    }
    // Если не задано - то по умолчанию считаем, что это блок аутентификации Пользователя
    *buf++ = 0x70; // EKE block ID
    *buf++ = 2;
    *buf++ = (BYTE)(wEKEAuthID >> 8);
    *buf++ = (BYTE)wEKEAuthID;

    apdu_len = (buf - data);

    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, data, apdu_len, NULL, NULL, NULL);
    if (code) {
	if ((code == CPR_ERR_RDR_NEED_ROOT_AUTH) && ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK))
	    code = CPR_ERR_RDR_NEED_PUK_AUTH;
	return code;
    }

    if (teke->info.info_sespake.flags & 1)
	auth_params->params.sespake_params.AuthAlgNum = teke->info.info_sespake.group_id;
    if (teke->info.info_sespake.flags & 2) {
	memcpy(auth_params->params.sespake_params.salt, teke->info.info_sespake.salt, RDR_FKC_RNDM_SIZE_512);
	auth_params->params.sespake_params.ind = teke->info.info_sespake.ind;
    }
    if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	ctx->auth_inited.root = 1;
    else if ((teke->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	ctx->auth_inited.puk = 1;
    return 0;
}

static DWORD logout_rutoken (TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    UNUSED(info);
    BYTE  apdu[PCSC_APDU_HEADER] = {0x80,0x24,0x06,0x00};
    DWORD code;
    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, NULL, 0, NULL, NULL, NULL);
    if (code == CPR_ERR_RDR_NEED_ROOT_AUTH || code == CPR_ERR_RDR_NEED_PUK_AUTH)
	code = ERROR_SUCCESS;
    return code;
}

static DWORD rt_unique_num(TFKCHDImgContext * ctx, unsigned char *unique_num)
{
    BYTE apdu[PCSC_APDU_HEADER] = {0x80, 0x21, 0x01, 0x00};
    BYTE response[256] = {0};
    size_t out_len = 0;
    BYTE* V = NULL;
    size_t L = 0;
    DWORD code;

    code = ctx->simple_apdu(ctx->reader, FALSE, get_rutoken_error, apdu, NULL, 0, response, &out_len, NULL);
    if (code)
	return code;

    if (0 == (V = getTLV(0x4c, response, out_len - 2, &L))) // ID token
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;

    memcpy(unique_num, V, L);
    return 0;
}

static const TCHAR RT_UNIQUE_PREFIX[] = _TEXT("rutoken_fkc_%02x%02x%02x%02x");
static void rt_unique_form(unsigned char unique_num[4], TCHAR * unique)
{
    _sntprintf(unique, RT_FULL_UNIQUE_LENGTH + 1, RT_UNIQUE_PREFIX, unique_num[0], unique_num[1],
	unique_num[2], unique_num[3]);
}

static DWORD get_unique_rutoken(TSupSysContext *context, TSupSysInfo* info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    TSupSysInfoText * inf = (TSupSysInfoText*)info;
    if (!inf->text) {
	inf->length = RT_FULL_UNIQUE_LENGTH;
	return 0;
    }
    if (inf->length < RT_FULL_UNIQUE_LENGTH) {
	inf->length = RT_FULL_UNIQUE_LENGTH;
	return (DWORD)ERROR_MORE_DATA;
    }
    {
	TCHAR * unique = inf->text;
	unsigned char unique_num[RT_FULL_UNIQUE_LENGTH];
	DWORD err = rt_unique_num(ctx, unique_num);
	if (err)
	    return err;
	rt_unique_form(unique_num + 4, unique);
    }
    return (DWORD)ERROR_SUCCESS;
}

static DWORD rutoken_get_next_cont(TFKCHDImgContext* ctx, BOOL isFirst, TCHAR* name, size_t max_name_length)
{
    DWORD code;
    BYTE  apdu[PCSC_APDU_HEADER] = {0x80, 0x22, 0x01};
    BYTE  response[MAX_APDU_LEN];
    size_t response_length;
    BYTE* V;
    size_t L;
    BYTE* tmp[256 * sizeof(TCHAR)] = {0};

    apdu[PCSC_P2_NUM] = isFirst ? 0x00 : 0x01;
    
    response_length = 0;
    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, NULL, 0, response, &response_length, NULL);
    if (code)
	return code;
    if (response_length == 0)
	return 10;
    if (0 == (V = getTLV(0x51, response, response_length, &L))) // Container Name
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;

    if (L < max_name_length - 1) {
	memcpy(tmp, (char*)V, L);
	tmp[L] = 0;
	_ascii2cpy(name, (char*)tmp);
    }
    return ERROR_SUCCESS;
}

// Открываем папку, и если есть защищенный канал еще и селектим её
static DWORD rutoken_select_cur_open_folder(TFKCHDImgContext* ctx)
{
    BYTE  apdu[PCSC_APDU_HEADER] = {0x80,0x22,0x05,0x01};
    return ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, NULL, 0, NULL, NULL, NULL);
}
// Открываем папку, и если есть защищенный канал еще и селектим её
static DWORD rutoken_open_folder(TFKCHDImgContext* ctx, TCHAR* folder, size_t folder_size)
{
    BYTE  apdu[PCSC_APDU_HEADER] = {0x80, 0x22};
    BYTE  response[MAX_APDU_LEN];
    size_t out_len = 0;
    DWORD code;
    BYTE* V;
    size_t L;
    WORD  wEKEAuthID;
    BYTE containername[MAX_APDU_LEN];

    if (!folder || (folder_size == 0))
	return 0;
    if (folder_size > (MAX_APDU_LEN - 2 - 1)) { //2 bytes for format and 1 byte for null-terminator
	return (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }

    apdu[PCSC_P1_NUM] = (ctx->isSM && (ctx->secure_auth_type == AUTH_TYPE_TYPE_ROOT))  ? 0x02 : 0x05;
    apdu[PCSC_P2_NUM] = 0x00;

    containername[0] = 0x51;
    containername[1] = (BYTE)folder_size;

    _2asciicpy((char*)(containername + 2), folder);
    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, containername, folder_size + 2, response, &out_len, NULL);
    if (code == (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS)
	code = (DWORD)ERROR_FILE_NOT_FOUND;
    if (code == (DWORD)NTE_FAIL)
	code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    if (code)
	return code;
    if (out_len == 0)
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    // FIXME
    //***************
    if (0 == (V = getTLV(0x51, response, out_len - 2, 0))) // Container Name
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (0 == (V = getTLV(0x8A, response, out_len - 2, 0))) // LCS
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    if (0 == (V = getTLV(0x70, response, out_len - 2, &L)) || L != 2) // Authentication EKE block ID
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    wEKEAuthID = BigEndian2short(V);
    // Получим ID алгоритма аутентификации
    code = rutoken_GetAuthBlockInfo(ctx, wEKEAuthID);
    if (code)
	return code;
    // FIXME
    // Алгоритм подписи ключа
    // В защищенном канале еще заселектим папку, которая открыта в защищенном канале
    if (ctx->isSM && (ctx->secure_auth_type == AUTH_TYPE_TYPE_ROOT)) {
	if ((code = rutoken_select_cur_open_folder(ctx)) != 0)
	    return code;
    }

    return (DWORD)ERROR_SUCCESS;
}

static DWORD rutoken_create_folder(TSupSysContext* context, TCHAR* folder, size_t folder_size)
{
    DWORD code;
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    BYTE apdu[PCSC_APDU_HEADER] = {0x80, 0x22, 0x00, 0x00};
    BYTE containername[MAX_APDU_LEN];
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    //folder_size *= sizeof(TCHAR);

    containername[0] = 0x51;
    containername[1] = (BYTE)folder_size;

    _2asciicpy((char*)(containername + 2), folder);
    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, containername, folder_size + 2, NULL, NULL, NULL);
    if (code == (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS) {
	if (!ctx->auth_inited.root) code = code + AUTH_TYPE_TYPE_ROOT;
	else if (!ctx->auth_inited.puk) code = code + AUTH_TYPE_TYPE_PUK;
	else 
	    code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }
    if (code)
	return code;
    return rutoken_open_folder(ctx, folder, folder_size);
}

static DWORD folder_open_rutoken(TSupSysContext * context, TSupSysInfo * info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    TReaderInfoFolderOpen *inf = (TReaderInfoFolderOpen*)info;
    if (inf->mode.o_create)
	return rutoken_create_folder(ctx, inf->name.text, inf->name.length);
    return rutoken_open_folder(ctx, inf->name.text, inf->name.length);
}

static DWORD first_step_2012_rutoken(TFKCHDImgContext* ctx, TReaderInfoAuthChallenge* chal)
{
    BYTE apdu[PCSC_APDU_HEADER] = {0x80, 0x24, 0x03, 0x00};
    BYTE response[MAX_APDU_LEN];
    size_t out_len = 0;
    DWORD code;
    BYTE* buf;
    WORD  wEKEAuthID;
    BYTE data[MAX_APDU_LEN];

    if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT) {
	wEKEAuthID = ctx->wRootID;
    }
    else if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	wEKEAuthID = 0xf001;
    else
	return (DWORD)ERROR_INVALID_PARAMETER;

    buf = data;
    *buf++ = 0x67; // Transaction
    *buf++ = 0x04;
    memcpy(buf, (BYTE*)&chal->transaction_id, 4);
    buf += 4;
    *buf++ = 0x66; // u1
    *buf++ = 64;
    memcpy_rev(buf, chal->to_FKC.first.u1->x, 32); //-V512
    buf += 32;
    memcpy_rev(buf, chal->to_FKC.first.u1->y, 32); //-V512
    buf += 32;
    *buf++ = 0x70; // Authentication block ID
    *buf++ = 2;
    *buf++ = (BYTE)(wEKEAuthID >> 8);
    *buf++ = (BYTE)wEKEAuthID;

    code = ctx->simple_apdu(ctx->reader, FALSE, get_rutoken_error, apdu, data, buf - data, response, &out_len, NULL);
    if (code)
	return code;

    if (response[0] != 0x68 || response[1] != 64) // u2
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;

    // Переведем в BigEndian
    memcpy_rev(chal->to_CSP.first.u2->x, response + 2, 32); //-V512
    memcpy_rev(chal->to_CSP.first.u2->y, response + 2 + 32, 32); //-V512
    return 0;
}

static DWORD second_step_2012_rutoken(TFKCHDImgContext* ctx, TReaderInfoAuthChallenge* chal)
{
    BYTE apdu[PCSC_APDU_HEADER] = {0x80, 0x24, 0x03, 0x01};
    BYTE response[MAX_APDU_LEN];
    size_t out_len = 0;
    DWORD code;
    BYTE* buf;
    BYTE data[MAX_APDU_LEN];
    WORD  wEKEAuthID;
 
    buf = data;
     
    if (((chal->auth_type & AUTH_TYPE_TYPE_MASK) != AUTH_TYPE_TYPE_ROOT) &&
	((chal->auth_type & AUTH_TYPE_TYPE_MASK) != AUTH_TYPE_TYPE_CONT) &&
	((chal->auth_type & AUTH_TYPE_TYPE_MASK) != AUTH_TYPE_TYPE_PUK))
	return (DWORD)ERROR_INVALID_PARAMETER; 
    
    if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_ROOT)
	wEKEAuthID = ctx->wRootID;
    else if ((chal->auth_type & AUTH_TYPE_TYPE_MASK) == AUTH_TYPE_TYPE_PUK)
	wEKEAuthID = 0xf001;
    else
        return (DWORD)ERROR_INVALID_PARAMETER;

    *buf++ = 0x69; // HMAC_A
    *buf++ = 32;
    memcpy(buf, chal->to_FKC.second_12.hmacA, 32);
    buf += 32;
    *buf++ = 0x67; // Transaction
    *buf++ = 0x04;
    memcpy(buf, (BYTE*)&chal->transaction_id, 4);
    buf += 4;
    *buf++ = 0x70; // Authentication block ID
    *buf++ = 2;
    *buf++ = (BYTE)(wEKEAuthID >> 8);
    *buf++ = (BYTE)wEKEAuthID;

    code = ctx->simple_apdu(ctx->reader, FALSE, get_rutoken_error, apdu, data, buf - data, response, &out_len, NULL);
    if (code)
	return code;
    if (response[0] != 0x69 || response[1] != 32) // HMAC_B
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;

    memcpy(chal->to_CSP.second_12.hmacB, response + 2, 32);
    return 0;
}

static DWORD folder_clear_rutoken(TSupSysContext * context, TSupSysInfo * info)
{   TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    UNUSED(info);
    BYTE apdu[PCSC_APDU_HEADER] = {0x80, 0x22, 0x03, 0x00};
    DWORD code;

    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, NULL, 0, NULL, NULL, NULL);
    // Если нет текущей папки для удаления, значит она не открыта в защищенном канале
    // Требуем открытия канала в ROOT
    // Преобразуем код возврата в код, понятный провайдеру
    if (code == CPR_ERR_RDR_NEED_OPEN_FOLDER) {
	if (!ctx->isSM) // Если нет защищенного канала, аутентифицируемся по EKE
	    code = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH; // 0x252d1220
	else // Если защищенный канал открыт, попробуем открыть папку
	    code = (DWORD)CPR_ERR_RDR_NEED_OPEN_FOLDER; // 0x252d1303
    }
    if (code == (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS) {
	if (!ctx->auth_inited.root) code = code + AUTH_TYPE_TYPE_ROOT;
	else if (!ctx->auth_inited.puk) code = code + AUTH_TYPE_TYPE_PUK;
	else
	    code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }
    return code;
}

typedef struct _ContFileWork_t {
    void* ctx; // контекст устройства, с которым работаем с файлом
    BYTE P2;  // тип файла, с которым работаем в этом устройстве
} ContFileWork_t;

static ContFileWork_t g_CurFiles[5];
// Установка файла, с которым работаем в текущий момент на устройстве в контейнере
static BOOL rutoken_setCurFile(void* ctx, BYTE P2)
{
    size_t i;
    for (i = 0; i < sizeof(g_CurFiles) / sizeof(g_CurFiles[0]); i++) {
	if (g_CurFiles[i].ctx == ctx)
	    return TRUE;
	if (!g_CurFiles[i].ctx) {
	    g_CurFiles[i].ctx = ctx;
	    g_CurFiles[i].P2 = P2;
	    return TRUE;
	}
    }
    return FALSE;
}

static DWORD open_rutoken(TSupSysContext* context, TSupSysInfo* info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    TReaderInfoOpen* inf = (TReaderInfoOpen*)info;
    SUPSYS_PRE(inf->mode_bits >= READER_MODEFLAG_BITS);
    SUPSYS_PRE(inf->name.length);
    SUPSYS_PRE_STRING_PTRS(inf->name.text, inf->name.length);

    DWORD code;
    BYTE  apdu[PCSC_APDU_HEADER] = {0x80, 0x26, 0x00, 0x00};
    BYTE  response[258];
    size_t out_len = 0;
    WORD  size = (WORD)-1;
    size_t L;
    BYTE* V;

    if (!_tcscmp(inf->name.text, _TEXT("header.key")))
	apdu[PCSC_P2_NUM] = 0x02;
    else if (!_tcscmp(inf->name.text, _TEXT("cert.key")))
	apdu[PCSC_P2_NUM] = 0x00;
    else if (!_tcscmp(inf->name.text, _TEXT("def.key")))
	apdu[PCSC_P2_NUM] = 0x03;
    else
	return (DWORD)ERROR_INVALID_PARAMETER;

    apdu[PCSC_P1_NUM] = ctx->isSM && ctx->secure_auth_type == AUTH_TYPE_TYPE_ROOT ? 0x04 : 0x05;

    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, NULL, 0, response, &out_len, NULL);
    if (inf->mode.o_create == 0 && inf->mode.o_write == 0 && inf->mode.o_read == 1 && code == (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS)
	code = ERROR_FILE_NOT_FOUND;
    if (code)
	return code;
    if (0 == (V = getTLV(0x80, response, out_len - 2, &L)) || L != 2) // Размер заданного файла
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    size = *(WORD*)V; // Вернется уже в BigEndian
			//ctx->file_length = size;
    ctx->file_length = BigEndian2short((BYTE*)&size);
    // Регистрируем текущий файл
    if (!rutoken_setCurFile(ctx, apdu[PCSC_P2_NUM]))
	return (DWORD)ERROR_FILE_NOT_FOUND;
    return (DWORD)ERROR_SUCCESS;
}

// Удаление файла, с которым работаем в текущий момент на устройстве в контейнере
static BOOL rutoken_delCurFile(void* ctx)
{
    size_t i;
    for (i = 0; i < sizeof(g_CurFiles) / sizeof(g_CurFiles[0]); i++) {
	if (g_CurFiles[i].ctx == ctx) {
	    g_CurFiles[i].ctx = 0;
	    g_CurFiles[i].P2 = 0;
	    return TRUE;
	}
    }
    return FALSE;
}
static DWORD close_rutoken(TSupSysContext* context, TSupSysInfo* info)
{
    TFKCHDImgContext* ctx = (TFKCHDImgContext*)context;
    UNUSED(info);

    // Отрегистрируем текущий файл
    if (!rutoken_delCurFile(ctx))
	    return (DWORD)ERROR_FILE_NOT_FOUND;

    return 0;
}

// Получение файла, с которым работаем в текущий момент на устройстве в контейнере
static BOOL rutoken_getCurFile(void* ctx, BYTE* P2)
{
    size_t i;
    for (i = 0; i < sizeof(g_CurFiles) / sizeof(g_CurFiles[0]); i++) {
	if (g_CurFiles[i].ctx == ctx && P2) {
	    *P2 = g_CurFiles[i].P2;
	    return TRUE;
	}
    }
    return FALSE;
}

static DWORD read_rutoken(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoRead *inf = (TReaderInfoRead*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_WRITE_PTRS(inf->info.info, inf->info.length);
    SUPSYS_PRE(inf->from <= 0x7fff);


    BYTE apdu[PCSC_APDU_HEADER] = {0x80,  0x26};
    DWORD code;
    size_t out_len = 200;
    BYTE from[2]; 

    if (inf->info.length < out_len)
	out_len = (BYTE)inf->info.length;

    apdu[PCSC_P1_NUM] = (ctx->isSM && ctx->secure_auth_type == AUTH_TYPE_TYPE_ROOT) ? 0x00 : 0x01;
    
    // Проверим длину файла, фактически, наличие файла
    // Читаем текущий файл
    if (!rutoken_getCurFile(ctx, &apdu[PCSC_P2_NUM]))
	return (DWORD)ERROR_FILE_NOT_FOUND;

    // Формируем команду чтения размера файла ключевой пары
    from[0] = (inf->from >> 8) & 0xFF;
    from[1] = inf->from & 0xFF;
    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, from, sizeof(from), inf->info.info, &out_len, NULL);
    if (code == (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS) {
	if (!ctx->auth_inited.root) code = code + AUTH_TYPE_TYPE_ROOT;
	else if (!ctx->auth_inited.puk) code = code + AUTH_TYPE_TYPE_PUK;
	else
	    code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }
    if (code)
	return code;
    inf->info.length -= out_len;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD write_rutoken(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoWrite *inf = (TReaderInfoWrite*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE(inf->from <= LONG_MAX);
    SUPSYS_PRE(inf->info.length <= LONG_MAX);
    SUPSYS_PRE_READ_PTRS(inf->info.info, inf->info.length);
    BYTE apdu[PCSC_APDU_HEADER] = {0x80,  0x26, 0x02};
    DWORD code;
    size_t length = 200;
    BYTE data[MAX_APDU_LEN];
    size_t data_len = 0;

    if (inf->info.length < length)
	length = (BYTE)inf->info.length;

    // Проверим длину файла, фактически, наличие файла
    // Читаем текущий файл
    if (!rutoken_getCurFile(ctx, &apdu[PCSC_P2_NUM]))
	return (DWORD)ERROR_FILE_NOT_FOUND;

    data[data_len++] = (inf->from >> 8) & 0xFF;
    data[data_len++] = inf->from & 0xFF;;
    memcpy(data + data_len, inf->info.info, length);
    data_len += length;

    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, data, data_len, NULL, NULL, NULL);
    if (code == (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS) {
	if (!ctx->auth_inited.root) code = code + AUTH_TYPE_TYPE_ROOT;
	else if (!ctx->auth_inited.puk) code = code + AUTH_TYPE_TYPE_PUK;
	else
	    code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }
    if (code)
	return code;
    inf->info.length -= length;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD chsize_rutoken(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoChSize *inf = (TReaderInfoChSize*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    BYTE apdu[PCSC_APDU_HEADER] = {0x80, 0x26, 0x03, 0x02};
    BYTE new_size[2];
    DWORD code;

    if (!rutoken_getCurFile(ctx, &apdu[PCSC_P2_NUM]))
	return (DWORD)ERROR_FILE_NOT_FOUND;

    new_size[0] = ((*inf) >> 8) & 0xFF; // Новая длина
    new_size[1] = *inf & 0xFF;          // Новая длина

    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, new_size, sizeof(new_size), NULL, NULL, NULL);
    if (code == (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS) {
	if (!ctx->auth_inited.root) code = code + AUTH_TYPE_TYPE_ROOT;
	else if (!ctx->auth_inited.puk) code = code + AUTH_TYPE_TYPE_PUK;
	else
	    code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }
    return code;
}

static DWORD length_rutoken(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderInfoLength *inf = (TReaderInfoLength*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    *inf = ctx->file_length;
    // Проверим длину файла, фактически, наличие файла
    BYTE apdu[PCSC_APDU_HEADER] = {0x80, 0x26, 0x00, 0x00};
    BYTE  response[258];
    size_t out_len;
    WORD  size = (WORD)-1;
    DWORD code;
    size_t L;
    BYTE* V;

    // Читаем текущий файл
    if (!rutoken_getCurFile(ctx, &apdu[PCSC_P2_NUM]))
	return (DWORD)ERROR_FILE_NOT_FOUND;
    // Формируем команду чтения размера файла ключевой пары
    apdu[PCSC_P1_NUM] = (ctx->isSM && ctx->secure_auth_type == AUTH_TYPE_TYPE_ROOT) ? 0x04 : 0x05;
    out_len = 0;
    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, NULL, 0, response, &out_len, NULL);
    if (code == (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS) {
	if (!ctx->auth_inited.root) code = code + AUTH_TYPE_TYPE_ROOT;
	else if (!ctx->auth_inited.puk) code = code + AUTH_TYPE_TYPE_PUK;
	else
	    code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }
    if (code)
	return code;
    if (0 == (V = getTLV(0x80, response, out_len - 2, &L)) || L != 2) // Размер заданного файла
	return (DWORD)SCARD_W_UNSUPPORTED_CARD;
    size = *(WORD*)V; // Вернется уже в BigEndian
		      // Регистрируем текущий файл
    if (!rutoken_setCurFile(ctx, apdu[3])) {
	printf("ERROR! ERROR! ERROR!\n");
	return (DWORD)ERROR_FILE_NOT_FOUND;
    }
    ctx->file_length = BigEndian2short((BYTE*)&size);
    return (DWORD)ERROR_SUCCESS;
}

static SUP_INLINE DWORD rutoken_real_need_auth_code(TFKCHDImgContext* ctx)
{
    if (ctx->auth_types & AUTH_FLAG_TYPE_ROOT_CONT)
	return (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
    else
	return (DWORD)NTE_FAIL;
}

static DWORD new_key_rutoken(TSupSysContext* context, TSupSysInfo * info)
{
    TReaderFkcKeyGen *inf = (TReaderFkcKeyGen*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    BYTE apdu[PCSC_APDU_HEADER] = {0x80, 0x23, 0x03};
    BYTE response[MAX_APDU_LEN] = {0};
    size_t out_len = 0;
    size_t apdu_len = 0;
    DWORD code;
    BYTE  key_num = (BYTE)(inf->index);
    BYTE  ALG_ID = (BYTE)inf->group_id; // RDR_FKC_IDG_CP_A_PARAMSET == 2
    BYTE  flags = 0x01;
    size_t coord_len;
    BYTE data[MAX_APDU_LEN];

    apdu[PCSC_P2_NUM] = key_num;

    // Преобразуем код возврата в код, понятный провайдеру    
    // Формируем команду создания ключевой пары на контейнере


    data[apdu_len++] = 0x53; // ALG_ID
    data[apdu_len++] = 1;
    data[apdu_len++] = ALG_ID;
    data[apdu_len++] = 0x52; // flags
    data[apdu_len++] = 1;
    data[apdu_len++] = flags;
    data[apdu_len++] = 0x58; // alg
    data[apdu_len++] = 1;
    data[apdu_len++] = inf->alg_type;

    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, data, apdu_len, NULL, NULL, NULL);
    if (code == (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS) {
	if (!ctx->auth_inited.root) code = code + AUTH_TYPE_TYPE_ROOT;
	else if (!ctx->auth_inited.puk) code = code + AUTH_TYPE_TYPE_PUK;
	else
	    code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }
    if (code) {
	// Пока требуем аутентификацию на контейнере, потом возможно будет зависеть от схемы работы устройства
	if (code == CPR_ERR_RDR_NEED_ROOT_AUTH || code == CPR_ERR_RDR_NEED_CONT_AUTH) // 0x252d1220 или 0x252d1230
	    code = rutoken_real_need_auth_code(ctx);
	return code;
    }

    // Формируем команду генерации ключевой пары на контейнере
    apdu[PCSC_P1_NUM] = 0x04;
    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, NULL, 0, response, &out_len, NULL);
    if (code == (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS) {
	if (!ctx->auth_inited.root) code = code + AUTH_TYPE_TYPE_ROOT;
	else if (!ctx->auth_inited.puk) code = code + AUTH_TYPE_TYPE_PUK;
	else
	    code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }
    if (code)
	return code;

    coord_len = get_coord_length_by_algid(inf->group_id);

    // Переведем открытый ключ в BigEndian    
    memcpy_rev(inf->public_key->x, response, coord_len);
    memcpy_rev(inf->public_key->y, response + coord_len, coord_len);
    if (out_len > (size_t)(2 * coord_len))
	inf->index = response[2 * coord_len];
    return (DWORD)ERROR_SUCCESS;
}

static DWORD signature_rutoken(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderFkcSignInfo * inf = (TReaderFkcSignInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    SUPSYS_PRE_INFO(info, TReaderFkcSignInfo);
    BYTE apdu[PCSC_APDU_HEADER] = {0x80, 0x25, 0x00};
    BYTE response[MAX_APDU_LEN] = {0};
    size_t out_len = 256;
    DWORD code;
    BYTE data[MAX_APDU_LEN];
    
    if (!ctx->isSM || ctx->secure_auth_type != AUTH_TYPE_TYPE_ROOT)
	return rutoken_real_need_auth_code(ctx);

    apdu[PCSC_P2_NUM] = (BYTE)inf->index;

    memcpy_rev(data, inf->Simple_Sign.e, inf->Simple_Sign.e_length);

    out_len = 2 * inf->Simple_Sign.e_length;
    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, data, inf->Simple_Sign.e_length, response, &out_len, NULL);
    if (code == (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS) {
	if (!ctx->auth_inited.root) code = code + AUTH_TYPE_TYPE_ROOT;
	else if (!ctx->auth_inited.puk) code = code + AUTH_TYPE_TYPE_PUK;
	else
	    code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }
    if (code)
	return code;

    // Переведем подпись в BigEndian    
    if (inf->Simple_Sign.e_length * 2 < (BYTE)out_len) {
	return (DWORD)NTE_FAIL;
    }
    memcpy_rev(inf->Simple_Sign.r, response, inf->Simple_Sign.e_length);
    inf->Simple_Sign.r_length = inf->Simple_Sign.e_length;
    memcpy_rev(inf->Simple_Sign.s, response + inf->Simple_Sign.e_length, inf->Simple_Sign.e_length);
    inf->Simple_Sign.s_length = inf->Simple_Sign.e_length;
    return (DWORD)ERROR_SUCCESS;
}

static DWORD dh_2012_rutoken(TSupSysContext* context, TSupSysInfo * info)
{
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TReaderAgreeInfo * inf = (TReaderAgreeInfo *)info;
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    BYTE apdu[PCSC_APDU_HEADER] = {0x80, 0x25, 0x05};
    BYTE  keyNum = (BYTE)inf->to_FKC.index;
    BYTE apdu_in[MAX_APDU_LEN];
    BYTE* data;
    DWORD code;

    if (!ctx->isSM || ctx->secure_auth_type != AUTH_TYPE_TYPE_ROOT) 
	return rutoken_real_need_auth_code(ctx);

    apdu[PCSC_P2_NUM] = keyNum;

    data = apdu_in;
    memcpy_rev(data, inf->to_FKC.Qb->x, inf->to_FKC.Qb_coord_size);
    data += inf->to_FKC.Qb_coord_size;
    memcpy_rev(data, inf->to_FKC.Qb->y, inf->to_FKC.Qb_coord_size);
    data += inf->to_FKC.Qb_coord_size;
    memcpy_rev(data, inf->to_FKC.ukm, inf->to_FKC.ukm_length);

    data += inf->to_FKC.ukm_length;
    memcpy(data, inf->to_FKC.mask, EXCHANGE_KEY_LENGTH);
    data += EXCHANGE_KEY_LENGTH;
 
    code = ctx->simple_apdu(ctx->reader, ctx->isSM, get_rutoken_error, apdu, apdu_in, data - apdu_in, inf->to_CSP.key, &inf->to_CSP.key_length, NULL);
    if (code == (DWORD)CPR_ERR_RDR_CHANGE_PASSWORDS) {
	if (!ctx->auth_inited.root) code = code + AUTH_TYPE_TYPE_ROOT;
	else if (!ctx->auth_inited.puk) code = code + AUTH_TYPE_TYPE_PUK;
	else
	    code = (DWORD)SCARD_E_CARD_UNSUPPORTED;
    }
    return code;
}

static const TCHAR* rtfkc_nickname = _TEXT("rutokenfkc");

#ifdef _WIN32
#include "fkchdimg_rc.h"

static const TCHAR* rtfkc_ATR =  TEXT("3b8b015275746f6b656e20445320c1");
static const TCHAR* rtfkc_MASK = TEXT("ffffffffffffffffffffffffffffff");

static DWORD rtfkc_prop_init(
    TSupSysContext * context,
    TSupSysInfo* info
) {
    TSupSysWndPropertyInit *inf = (TSupSysWndPropertyInit*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext *)context;
    SUPSYS_PRE_INFO(info, TSupSysWndPropertyInit);
    SUPSYS_PRE_CCONTEXT(ctx, TRsContext);
    return register_carrier(rtfkc_nickname, inf->connect, rtfkc_ATR, rtfkc_MASK, NULL, NULL);
}

static const TSupSysInfoIDSBaseItem RT_IDS_ITEMS[] =
{
    { SUPSYS_IDS_BLOCK_ICON, IDI_RT, SUPSYS_IDS_ICON_QUANT_V1 },
};

static const TSupSysInfoIDSBase RT_IDS =
{
    sizeof(RT_IDS_ITEMS) / sizeof(TSupSysInfoIDSBaseItem),
    RT_IDS_ITEMS
};

static DWORD rtfkc_info_ids(TSupSysContext *context, TSupSysInfo *info)
{
    TFKCHDImgContext * ctx = (TFKCHDImgContext *)context;
    UNUSED(ctx);
    SUPSYS_PRE_INFO(info, TSupSysInfoIDSBase);
    memcpy(info, &RT_IDS, sizeof(TSupSysInfoIDSBase));
    return (DWORD)ERROR_SUCCESS;
}

#endif //_WIN32

static DWORD rtfkc_info_name(TSupSysContext * context, TSupSysInfo* info ) {
    const TCHAR * name = _TEXT("Rutoken FKC");
    UNUSED(context);
    return common_info_name(name, info);
}

static DWORD rtfkc_info_nickname(TSupSysContext *context, TSupSysInfo *info)
{
    TSupSysInfoNickname *inf = (TSupSysInfoNickname*)info;
    UNUSED(context);

    _tcscpy(inf->nickname, rtfkc_nickname);
    return ERROR_SUCCESS;
}

static DWORD info_folder_enum_open_rutoken(TSupSysContext *context, TSupSysInfo *info)
{
    DWORD code = 1; //notnull
    int count = 0;
    TReaderInfoFolderEnum *inf = (TReaderInfoFolderEnum*)info;
    TFKCHDImgContext *ctx = (TFKCHDImgContext*)context;
    TCHAR tmp[RDR_FOLDER_NAME_MAX_SIZE] = {0};

    SUPSYS_PRE_INFO(info, TReaderInfoFolderEnum);
    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);

    do {
	code = rutoken_get_next_cont(ctx, count == 0, tmp, RDR_FOLDER_NAME_MAX_SIZE);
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

static DWORD sespake_auth_challenge_rutoken(TSupSysContext *context, TSupSysInfo *info)
{
    TReaderInfoAuthChallenge * chal = (TReaderInfoAuthChallenge *)info;
    TFKCHDImgContext * ctx = (TFKCHDImgContext*)context;
    DWORD code = (DWORD)ERROR_BAD_ARGUMENTS;

    SUPSYS_PRE_CONTEXT(context, TFKCHDImgContext);
    switch (chal->challenge_class) {
	case TRECc_first:
	    code = first_step_2012_rutoken(ctx, chal);
	    break;
	case TRECc_second:
	    code = second_step_2012_rutoken(ctx, chal);
	    break;
	default:
	    code = (DWORD)ERROR_BAD_ARGUMENTS;
	    break;
    }
    return code;
}

static DWORD unlink_rutoken(TSupSysContext* context, TSupSysInfo * info)
{
    UNUSED(context);
    UNUSED(info);
    return (DWORD)ERROR_SUCCESS;
}


static DWORD connect_carrier_rutoken(TSupSysContext* context, TSupSysInfo * info)
{
    return common_fkc_connect_carrier(context, info, 1);
}

/*!
* \ingroup hdimage_internal
* \brief Массив интерфейсных функций считывателя с номерами.
* \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #hdimage_funs
*/
static const TSupSysFunctionTableItem rtfkc_funcs[] =
{
    { SUPSYS_FUN_NICKNAME, rtfkc_info_nickname },
    { SUPSYS_FUN_NAME, rtfkc_info_name },
#ifdef _WIN32
    { SUPSYS_FUN_INSTANCE, common_fkc_info_instance },
#endif //_WIN32
    { SUPSYS_FUN_CONTEXT_DUP, common_fkc_context_dup },
    { SUPSYS_FUN_CONTEXT_FREE, common_fkc_context_free },
#ifdef _WIN32
    { SUPSYS_FUN_IDS_BLOCK, rtfkc_info_ids },
#endif //_WIN32
    { SUPSYS_FUN_FLAGS, common_fkc_info_flags},
    { SUPSYS_FUN_VERSIONSUPPORT, info_versionsupport },
#ifdef _WIN32
    { SUPSYSW_FUN_WIZARD_INIT, rtfkc_prop_init },
#endif //_WIN32common_fkc_login
    { SUPSYS_FUN_REGISTER, common_fkc_register },
    { SUPSYS_FUN_UNREGISTER, common_fkc_unregister },

    { READER_FUN_GET_PARAM, get_param_rutoken },
    { READER_FUN_AUTH_INFO, get_auth_info_rutoken },
    { READER_FUN_SET_APP, select_applet_rutoken },
    { READER_FUN_PASSWORD_TYPE, get_password_type_rutoken},
    { READER_FUN_ALGID_INFO, get_algid_info_rutoken  },
    { READER_FUN_SET_AUTH_INFO, set_auth_info_rutoken },
    { READER_FUN_SET_SM_STATE, common_fkc_set_sm_state},

    { RSCARD_FUN_CONNECT_CARRIER, connect_carrier_rutoken },
    { READER_FUN_UNIQUE_GET, get_unique_rutoken },
    { READER_FUN_FOLDER_ENUM_OPEN, info_folder_enum_open_rutoken },
    { READER_FUN_FOLDER_ENUM_NEXT, common_fkc_info_folder_enum_next },
    { READER_FUN_FOLDER_ENUM_CLOSE, common_fkc_info_folder_enum_close },
    { READER_FUN_FOLDER_OPEN, folder_open_rutoken },
    { READER_FUN_FOLDER_CLOSE, common_fkc_folder_close },

    { READER_FUN_LOGOUT, logout_rutoken },
    { READER_FUN_AUTH_CHALLENGE, sespake_auth_challenge_rutoken },

    { READER_FUN_FOLDER_CLEAR, folder_clear_rutoken },
    { READER_FUN_OPEN, open_rutoken },
    { READER_FUN_CLOSE, close_rutoken },
    { READER_FUN_UNLINK, unlink_rutoken },

    { READER_FUN_READ, read_rutoken },
    { READER_FUN_WRITE, write_rutoken },
    { READER_FUN_CHSIZE, chsize_rutoken },
    { READER_FUN_LENGTH, length_rutoken },
    { READER_FUN_KEY_GEN, new_key_rutoken },
    { READER_FUN_SIGNATURE, signature_rutoken },
    { READER_FUN_AGREEMENT_FULL, dh_2012_rutoken },
};

/*!
* \ingroup hdimage_internal
* \brief Точка входа в считыватель.
* \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #hdimage_funs
*/
static const TSupSysFunctionTable rtfkc_table =
{
    sizeof(rtfkc_funcs) / sizeof(TSupSysFunctionTableItem),
    rtfkc_funcs
};

/*!
* \ingroup hdimage_external
* \brief Функция возвращающая точку входа в считыватель.
* \sa #rdr_register_all, #TSupSysExportFunction
* \return Указатель на точку входа в считыватель.
* \internal возвращается указатель на #hdimage_table
*/
const TSupSysEHandle *
rutokenfkc_media_get_table(
    void)
{
    return (const TSupSysEHandle*)&rtfkc_table;
}

