#include "fkc_emul.h"
#include "fkc_elliptic.h"
#include "emul_dbg.h"
#include <time.h>

#define GEN_TRY_LIMIT 10
#define RDR_FKC_RNDM_SIZE_256 8

DWORD perform_vko(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, BOOL is_old, uint32_t * mult, uint32_t * ukm, LPELLIPTIC_POINT Qb, BYTE * DH_key)
{
    HCRYPTHASH hHash;
    HCRYPTPROV hProv;
    LPELLIPTIC_POINT K;
    DWORD code;
    DWORD key_length = EXCHANGE_KEY_LENGTH;
    // посчитаем Kdh = ukm * d * Qb
    LPELLIPTIC_POINT dQb = ECPointMult(pCallCtx, curve, Qb, mult, curve->dwModLen);
    if (!dQb) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "ECPointMult error. dQb")));
	return (DWORD)NTE_FAIL;
    }
    K = ECPointMult(pCallCtx, curve, dQb, ukm, curve->dwModLen);
    DestroyEllipticPoint(pCallCtx, dQb);
    if (!K) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "ECPointMult error. K")));
	return (DWORD)NTE_FAIL;
    }

#ifdef PRINT_SECRET_VALUES
    printEC(pCallCtx, _TEXT("VKO res (point)"), NULL, curve->dwModLen, K, curve);
#endif /*PRINT_SECRET_VALUES*/

    // а теперь возьмем хэш от произведения
    if (!CryptAcquireContext(&hProv, NULL, NULL, 80, CRYPT_VERIFYCONTEXT)) {
	DestroyEllipticPoint(pCallCtx, K);
	code = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptAcquireContext error: 0x%x"), code));
	return code;
    }
    if (!CryptCreateHash(hProv, is_old ? CALG_GR3411 : CALG_GR3411_2012_256, 0, 0, &hHash)) {
	DestroyEllipticPoint(pCallCtx, K);
	code = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash error: 0x%x"), code));
	return code;
    }
    if (!CryptHashData(hHash, (BYTE*)K->x, curve->dwModLen, 0)) { //-V206
	DestroyEllipticPoint(pCallCtx, K);
	CryptDestroyHash(hHash);
	code = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptHashData error: 0x%x"), code));
	return code;
    }
    if (!CryptHashData(hHash, (BYTE*)K->y, curve->dwModLen, 0)) { //-V206
	DestroyEllipticPoint(pCallCtx, K);
	CryptDestroyHash(hHash);
	code = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptHashData error: 0x%x"), code));
	return code;
    }
    DestroyEllipticPoint(pCallCtx, K);
    if (!CryptGetHashParam(hHash, HP_HASHVAL, DH_key, &key_length, 0)) {
	CryptDestroyHash(hHash);
	code = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptGetHashParam error: 0x%x"), code));
	return code;
    }
    CryptDestroyHash(hHash);
    CryptReleaseContext(hProv, 0);
    return 0;
}

DWORD GetKeyLengthByParamsetNum(BYTE curve_num)
{
    switch (curve_num) {
    case RDR_FKC_IDG_CP_B_PARAMSET:
    case RDR_FKC_IDG_CP_A_PARAMSET:
    case RDR_FKC_IDG_CP_C_PARAMSET:
    case RDR_FKC_IDG_CP_A_256_PARAMSET:
	return RDR_FKC_COORD_SIZE_256;
    case RDR_FKC_IDG_CP_A_512_PARAMSET:
    case RDR_FKC_IDG_CP_B_512_PARAMSET:
    case RDR_FKC_IDG_CP_C_512_PARAMSET:
	return RDR_FKC_COORD_SIZE_512;
    case RDR_FKC_IDG_NIST_PRIME_192_V1:
	return RDR_FKC_COORD_SIZE_192;
    case RDR_FKC_IDG_NIST_SECP_224_R1:
	return RDR_FKC_COORD_SIZE_224;
    case RDR_FKC_IDG_NIST_PRIME_256_V1:
	return RDR_FKC_COORD_SIZE_256;
    case RDR_FKC_IDG_NIST_SECP_384_R1:
	return RDR_FKC_COORD_SIZE_384;
    default:
	return 0;
    }
}

LPELLIPTIC_CURVE CreateEllipticCurveByParamsetNum(pCP_CALL_CTX pCallCtx, int curve_num) {
    PCERT_GR3410_PARAMETERS param;
    LPELLIPTIC_CURVE curve;
    int real_curve_num;

    switch (curve_num)
    {
    case 1:
	real_curve_num = 1;
	break;
    case 2:
	real_curve_num = 0;
	break;
    case 3:
	real_curve_num = 2;
	break;
    case 4:
	real_curve_num = 5;
	break;
    case 6:
    case 9:
	real_curve_num = 3;
	break;
    case 7:
    case 10:
	real_curve_num = 4; //-V112
	break;
    case 11:
	real_curve_num = 6;
	break;
    case 12:
	real_curve_num = 7;
	break;
    case 13:
	real_curve_num = 8;
	break;
    case 14:
	real_curve_num = 9;
	break;
    case 15:
	real_curve_num = 10;
	break;
    default:
	return NULL;
    }

    param = (PCERT_GR3410_PARAMETERS)malloc(sizeof(CERT_GR3410_PARAMETERS));
    if (!param)
	return NULL;

    if (!InitCertParams(param))
    {
	free(param);
	return NULL;
    }

    curve = CreateEC(pCallCtx, param, real_curve_num);

    DestroyCertParams(param);

    free(param);
    return curve;
}

LPELLIPTIC_POINT DuplicateEllipticPoint(pCP_CALL_CTX pCallCtx, const LPELLIPTIC_POINT SrcElPoint, DWORD length)
{
    LPELLIPTIC_POINT tmp_point;
    if (!SrcElPoint)
	return NULL;

    if(length % sizeof(uint64_t))
	length += (sizeof(uint64_t) - length%sizeof(uint64_t));
    tmp_point = CreateEllipticPoint(pCallCtx, SrcElPoint->x, SrcElPoint->y, SrcElPoint->z, length);
    if (tmp_point)
	tmp_point->PointType = SrcElPoint->PointType;
    return tmp_point;
}

LPELLIPTIC_POINT ECPointMult(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, LPELLIPTIC_POINT point, uint32_t * mult, DWORD length) {
    LPELLIPTIC_POINT res_point;
    BOOL res;
    if (!point || !mult)
	return NULL;
    
    if (!IsEllipticPoint_Common(pCallCtx, point, curve)) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "IsEllipticPoint_Common error")));
	return NULL;
    }

    res_point = DuplicateEllipticPoint(pCallCtx, point, length);
    if (!res_point) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "DuplicateEllipticPoint error")));
	return NULL;
    }

    res = EllipticTabMultiple(pCallCtx, curve, res_point, NULL, mult, 3);
    if (!res) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "EllipticTabMultiple error")));
	DestroyEllipticPoint (pCallCtx,res_point);
	return NULL;
    }
    if (!NormalizeElPoint(pCallCtx, curve, res_point)) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "NormalizeElPoint error")));
        DestroyEllipticPoint(pCallCtx, res_point);
        return NULL;
    }
    
    return res_point;
}

LPELLIPTIC_POINT ECPointAdd(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, LPELLIPTIC_POINT pointA, LPELLIPTIC_POINT pointB, DWORD length) {
    LPELLIPTIC_POINT temp = NULL;
    pD_PARMS pd_prms = NULL;
    
    if (!pointA || !pointB)
	return NULL;

    pd_prms = (pD_PARMS)malloc(sizeof(D_PARMS));
    if (!pd_prms)
	return NULL;
    memset(pd_prms, 0, sizeof(D_PARMS));

    if (!IsEllipticPoint_Common(pCallCtx, pointA, curve) || !IsEllipticPoint_Common(pCallCtx, pointB, curve))
	goto DONE;

    if (!ReduceElPointsToCommonZ(pCallCtx, pointA, pointB, curve))
	goto DONE;

    temp = CreateEllipticPoint (pCallCtx, NULL, NULL, NULL, length);
    if (!temp)
	goto DONE;

    if (!AddElPoints_Common(pCallCtx, temp, pointA, pointB, curve, pd_prms)) {
	DestroyEllipticPoint(pCallCtx, temp);
	goto DONE;
    }


    if (!NormalizeElPoint(pCallCtx, curve, temp)) {
	DestroyEllipticPoint(pCallCtx, temp);
	goto DONE;
    }

    return temp;
DONE:
    free(pd_prms);
    DbTrace(DB_ERROR, (FTEXT(db_ctx, "ECPointAdd failed. ")));
    return NULL;
}

static __inline unsigned long
ntohd (unsigned long hostlong)
{
    return (hostlong >> 24)
	| ((hostlong >> 8) & 0xff00)
	| ((hostlong << 8) & 0xff0000)
	| (hostlong << 24);
}

static __inline uint64_t
ntohq(uint64_t hostqword)
{
    return
	(hostqword >> 56)
	| ((hostqword >> 40) & 0xff00LL)
	| ((hostqword >> 24) & 0xff0000LL)
	| ((hostqword >> 8) &  0xff000000LL)
	| ((hostqword << 8) &  0xff00000000LL)
	| ((hostqword << 24) & 0xff0000000000LL)
	| ((hostqword << 40) & 0xff000000000000LL)
	| ((hostqword << 56) & 0xff00000000000000LL);
}
void be2dwle(uint32_t * dst, const BYTE * src, uint32_t length) {
    const uint32_t * pdsrc = (uint32_t*) src; //-V206
    uint32_t i = 0;
    for (i = 0; i < length; i++)
	dst[i] = ntohd(pdsrc[length - 1 - i]);
}

void dwle2be(BYTE * dst, const uint32_t * src, uint32_t length) {
    const BYTE * pbsrc = (BYTE*)src; //-V206
    uint32_t i = 0;
    for (i = 0; i < length * sizeof(uint32_t); i++)
	dst[i] = (pbsrc[length * sizeof(uint32_t) - 1 - i]);
}

//длина в qword-ах (8 байт)
static void be2qwle(uint64_t * dst, const BYTE * src, uint32_t length) {
    const uint64_t * pdsrc = (uint64_t*)src; //-V206
    uint32_t i = 0;
    for (i = 0; i < length; i++)
	dst[i] = ntohq(pdsrc[length - 1 - i]);
}

//длина в qword-ах (8 байт)
/*static void qwle2be(BYTE * dst, const uint64_t * src, uint32_t length) {
    const BYTE * pbsrc = (BYTE*)src; //-V206
    uint32_t i = 0;
    for (i = 0; i < length * sizeof(uint64_t); i++)
	dst[i] = (pbsrc[length * sizeof(uint64_t) - 1 - i]);
}*/

// длина в байтах
void be2le(BYTE * dst, const BYTE * src, uint32_t length) {
    uint32_t i = 0;
    for (i = 0; i < length; i++)
	dst[i] = src[length - 1 - i];
}

LPELLIPTIC_POINT MakePointFromRdrPoint(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, const TRdrFkcPoint  * rdrpoint, uint32_t length) {
    uint64_t x[RDR_FKC_COORD_SIZE_512 / sizeof(uint64_t)] = { 0 };
    uint64_t y[RDR_FKC_COORD_SIZE_512 / sizeof(uint64_t)] = { 0 };
    uint64_t z[RDR_FKC_COORD_SIZE_512 / sizeof(uint64_t)] = { 0 };
    uint32_t qw_length = length / sizeof(uint64_t); //-V103
    LPELLIPTIC_POINT norm_point = NULL;

    if (!rdrpoint || !length)
	return NULL;

    nintassign64(z, 1, qw_length);

    be2qwle(x, rdrpoint->x, qw_length);
    be2qwle(y, rdrpoint->y, qw_length);

    norm_point = CreateEllipticPoint(pCallCtx, x, y, z, length);
    if (!norm_point)
	return NULL;

    if (!IsEllipticPoint_Common(pCallCtx, norm_point, curve)) {
	DestroyEllipticPoint(pCallCtx, norm_point);
	return NULL;
    }

    return norm_point;
}

DWORD MakeRdrPointFromElliptic(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, LPELLIPTIC_POINT elpoint, uint32_t length, TRdrFkcPoint * rdrpoint) {
    LPELLIPTIC_POINT tmppoint;
    if (!elpoint || !rdrpoint)
	return (DWORD)NTE_FAIL;

    if (!IsEllipticPoint_Common(pCallCtx, elpoint, curve))
	return (DWORD)ERROR_BAD_ARGUMENTS;

    tmppoint = DuplicateEllipticPoint(pCallCtx , elpoint, length);
    if (!tmppoint)
	return (DWORD)NTE_FAIL;

    if (!NormalizeElPoint(pCallCtx, curve, tmppoint)) {
	DestroyEllipticPoint(pCallCtx, tmppoint);
	return (DWORD)NTE_FAIL;
    }

    be2le(rdrpoint->x, (const BYTE *)tmppoint->x, length);
    be2le(rdrpoint->y, (const BYTE *)tmppoint->y, length);

    DestroyEllipticPoint(pCallCtx, tmppoint);

    return 0;
}

// A = A mod P
BOOL ModRed(pCP_CALL_CTX pCallCtx, uint32_t * num, uint32_t * mod, uint32_t length) {
    uint32_t q[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)] = { 0 };
    uint32_t r[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)] = { 0 };
    if (!num || !mod)
	return FALSE;
    if (!nt_div32(pCallCtx, q, r, num, mod, length * 2, length * 2, length * 2))
	return FALSE;
    memcpy(num, r, length * sizeof(uint32_t));
    return TRUE;
}

DWORD GenerateRandomArray(uint32_t length, uint32_t * buffer, uint32_t * mod) 
{
    BYTE res[RDR_FKC_COORD_SIZE_512] = { 0 };
    BOOL good_res;
    BYTE try_num = 0;
    BYTE hi_mod;
    BYTE excl_mask = 0;
    BYTE test_bit;
    size_t byte_len = (size_t)length * sizeof(uint32_t);

    if (!buffer || !mod)
	return (DWORD)NTE_FAIL;
   
    srand((unsigned)time(NULL));

    // сделаем случайное число 1<=rand<=q-1
    // берем старший дворд модуля и находим число его старших нулевых битов
    hi_mod = ((BYTE*)mod)[byte_len - 1];
    for (test_bit = 0x80; test_bit != 0; test_bit >>= 1) {
	if (hi_mod & test_bit)
	    break;
	else
	    excl_mask |= test_bit;
    }

    do {
	size_t i;
	for (i = 0; i < byte_len; ++i)
	    res[i] = (BYTE)(rand() & 0xFF);

	try_num++;
	// плохой ДСЧ, если не смогли с десяти попыток сгенерировать нормальное альфа
	if (try_num > GEN_TRY_LIMIT) {
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "try_num > GEN_TRY_LIMIT error")));
	    return (DWORD)NTE_FAIL;
	}

	// выкинем из сгенерированного значения старшие биты, которых нет у модуля
	res[byte_len - 1] &= (~excl_mask);

	// res признается хорошим, если он строго меньше модуля и больше 0
	good_res = (ncmp((uint32_t *)res, mod, length * 2) == -1) && (!n_is_zero((uint32_t *)res, length * 2));
    } while (!good_res);

    memcpy(buffer, res, byte_len);

    return 0;
}

LPELLIPTIC_POINT CreateRandomEllipticPoint(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, DWORD length) {
    uint32_t random[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)] = { 0 };
    DWORD err = 0;

    err = GenerateRandomArray(length / sizeof(uint32_t), random, curve->q_32);
    if (err)
	return NULL;
    return ECPointMult(pCallCtx, curve, curve->pPoint, random, length);
}

BOOL isEqualPoints(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, LPELLIPTIC_POINT A, LPELLIPTIC_POINT B, DWORD length) {
    if (A->NullPoint && B->NullPoint)
	return TRUE;
    if (A->NullPoint || B->NullPoint)
	return FALSE;
    if (!ReduceElPointsToCommonZ(pCallCtx, A, B, curve))
	return FALSE;    
    if (memcmp(A->x, B->x, length) != 0)
	return FALSE;
    if (memcmp(A->y, B->y, length) != 0)
	return FALSE;
    if (memcmp(A->z, B->z, length) != 0)
	return FALSE;
    return TRUE;
}


void DestroyConstContext(pCP_CALL_CTX pCallCtx, TContainerConstContext * const_ctx)
{
    size_t i;
    for (i = 0; i < 2; i++) {
	if (const_ctx->sign_params[i].Qfkc) DestroyEllipticPoint(pCallCtx, const_ctx->sign_params[i].Qfkc);
	const_ctx->sign_params[i].Qfkc = NULL;
	if (const_ctx->sign_params[i].curve) DestroyEC(pCallCtx, const_ctx->sign_params[i].curve);
	const_ctx->sign_params[i].curve = NULL;
    }
    if (const_ctx->auth_params.sespake_params.Qpw) DestroyEllipticPoint(pCallCtx, const_ctx->auth_params.sespake_params.Qpw);
    const_ctx->auth_params.sespake_params.Qpw = NULL;
    if (const_ctx->auth_params.sespake_params.auth_curve) DestroyEC(pCallCtx, const_ctx->auth_params.sespake_params.auth_curve);
    const_ctx->auth_params.sespake_params.auth_curve = NULL;
}

void DestroyChangeContext(pCP_CALL_CTX pCallCtx, TCommonChangeableContext * chgctx) {
    if (chgctx->root_params.sespake_params.Qpw) DestroyEllipticPoint(pCallCtx, chgctx->root_params.sespake_params.Qpw);
    chgctx->root_params.sespake_params.Qpw = NULL;
    if (chgctx->root_params.sespake_params.auth_curve) DestroyEC(pCallCtx, chgctx->root_params.sespake_params.auth_curve);
    chgctx->root_params.sespake_params.auth_curve = NULL;
    if (chgctx->puk_params.sespake_params.Qpw) DestroyEllipticPoint(pCallCtx, chgctx->puk_params.sespake_params.Qpw);
    chgctx->puk_params.sespake_params.Qpw = NULL;
    if (chgctx->puk_params.sespake_params.auth_curve) DestroyEC(pCallCtx, chgctx->puk_params.sespake_params.auth_curve);
    chgctx->puk_params.sespake_params.auth_curve = NULL;
}


