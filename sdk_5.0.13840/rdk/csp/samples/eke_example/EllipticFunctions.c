#include "eke_example.h"

BOOL GenRandom(uint32_t len, BYTE * data)
{
    uint32_t i = 0;
    for (; i < len; i++)
	data[i] = rand() % 256;

    return TRUE;
}

// Создание эллиптической кривой (Заполняет структуру CERT_GR3410_PARAMETERS
// и вызывает функцию CreateEllipticCurve)
LPELLIPTIC_CURVE CreateEC(pCP_CALL_CTX pCallCtx, PCERT_GR3410_PARAMETERS GR3410_params, uint32_t dwCurveNumber)
{
    uint32_t modlen = ( find_last_nonzero64(EllipticCurves[dwCurveNumber].ECCp, QW_MODLEN_MAX) + 1) * sizeof(uint64_t);
    uint32_t *P32 = NULL, *Q32 = NULL;
    LPELLIPTIC_CURVE pEllipticCurve = NULL;

    if (!GR3410_params)
	return NULL;

    // P
    GR3410_params->P->pbData = (uint32_t*)EllipticCurves[dwCurveNumber].ECCp;
    GR3410_params->P->dwDataLen = modlen;
    // Q
    GR3410_params->Q->pbData = (uint32_t*)EllipticCurves[dwCurveNumber].ECCq;
    GR3410_params->Q->dwDataLen = modlen;
    // P32
    P32 = (uint32_t*)malloc(modlen);
    if (!P32)
	return NULL;
    dwtoqw_buf(P32, EllipticCurves[dwCurveNumber].ECCp, modlen / sizeof(uint64_t));

    GR3410_params->P32->pbData = P32;
    GR3410_params->P32->dwDataLen = modlen;
    // Q32
    Q32 = (uint32_t*)malloc(modlen);
    if (!Q32)
    {
	free(P32);
	return NULL;
    }
    dwtoqw_buf(Q32, EllipticCurves[dwCurveNumber].ECCq, modlen / sizeof(uint64_t));

    GR3410_params->Q32->pbData = Q32;
    GR3410_params->Q32->dwDataLen = modlen;
    // B
    GR3410_params->B->pbData = (uint32_t*)EllipticCurves[dwCurveNumber].ECCb;
    GR3410_params->B->dwDataLen = modlen;
    // A
    GR3410_params->A->pbData = (uint32_t*)EllipticCurves[dwCurveNumber].ECCa;
    GR3410_params->A->dwDataLen = modlen;

    // X
    GR3410_params->X->pbData = (uint32_t*)EllipticCurves[dwCurveNumber].ECCx;
    GR3410_params->X->dwDataLen = modlen;
    // Y
    GR3410_params->Y->pbData = (uint32_t*)EllipticCurves[dwCurveNumber].ECCy;
    GR3410_params->Y->dwDataLen = modlen;

    GR3410_params->Sign = EllipticCurves[dwCurveNumber].ECCSigna;

    GR3410_params->OPT_ModP = EllipticCurves[dwCurveNumber].ECCOPT;

    pEllipticCurve =  CreateEllipticCurve(pCallCtx, GR3410_params);
    if (!pEllipticCurve)
    {
	free(P32);
	free(Q32);

	return NULL;
    }

    pEllipticCurve->dwPointType = EllipticCurves[dwCurveNumber].dwPointType;

    return pEllipticCurve;
}

void DestroyEC(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE pEllipticCv)
{
    if (pEllipticCv)
    {
	free(pEllipticCv->p_32);
	free(pEllipticCv->q_32);

	DestroyEllipticCurve(pCallCtx, pEllipticCv);
    }
}

BOOL InitCertParams(PCERT_GR3410_PARAMETERS GR3410_params)
{
    if (!GR3410_params)
	return FALSE;

    memset(GR3410_params, 0, sizeof(CERT_GR3410_PARAMETERS));

    GR3410_params->P = (LPCRYPT_DATA_BLOB_EX)malloc(sizeof(CRYPT_DATA_BLOB_EX));
    if (!GR3410_params->P)
	goto done;
    memset(GR3410_params->P, 0, sizeof(CRYPT_DATA_BLOB_EX));

    GR3410_params->Q = (LPCRYPT_DATA_BLOB_EX)malloc(sizeof(CRYPT_DATA_BLOB_EX));
    if (!GR3410_params->Q)
	goto done;
    memset(GR3410_params->Q, 0, sizeof(CRYPT_DATA_BLOB_EX));

    GR3410_params->P32 = (LPCRYPT_DATA_BLOB_EX)malloc(sizeof(CRYPT_DATA_BLOB_EX));
    if (!GR3410_params->P32)
	goto done;
    memset(GR3410_params->P32, 0, sizeof(CRYPT_DATA_BLOB_EX));

    GR3410_params->Q32 = (LPCRYPT_DATA_BLOB_EX)malloc(sizeof(CRYPT_DATA_BLOB_EX));
    if (!GR3410_params->Q32)
	goto done;
    memset(GR3410_params->Q32, 0, sizeof(CRYPT_DATA_BLOB_EX));

    GR3410_params->B = (LPCRYPT_DATA_BLOB_EX)malloc(sizeof(CRYPT_DATA_BLOB_EX));
    if (!GR3410_params->B)
	goto done;
    memset(GR3410_params->B, 0, sizeof(CRYPT_DATA_BLOB_EX));

    GR3410_params->A = (LPCRYPT_DATA_BLOB_EX)malloc(sizeof(CRYPT_DATA_BLOB_EX));
    if (!GR3410_params->A)
	goto done;
    memset(GR3410_params->A, 0, sizeof(CRYPT_DATA_BLOB_EX));

    GR3410_params->X = (LPCRYPT_DATA_BLOB_EX)malloc(sizeof(CRYPT_DATA_BLOB_EX));
    if (!GR3410_params->X)
	goto done;
    memset(GR3410_params->X, 0, sizeof(CRYPT_DATA_BLOB_EX));

    GR3410_params->Y = (LPCRYPT_DATA_BLOB_EX)malloc(sizeof(CRYPT_DATA_BLOB_EX));
    if (!GR3410_params->Y)
	goto done;
    memset(GR3410_params->Y, 0, sizeof(CRYPT_DATA_BLOB_EX));

    return TRUE;

done:
    DestroyCertParams(GR3410_params);
    return FALSE;
}

void DestroyCertParams(PCERT_GR3410_PARAMETERS GR3410_params)
{
    if (GR3410_params)
    {
	free(GR3410_params->P);
	free(GR3410_params->Q);
	free(GR3410_params->P32);
	free(GR3410_params->Q32);
	free(GR3410_params->B);
	free(GR3410_params->A);
	free(GR3410_params->X);
	free(GR3410_params->Y);
    }
}
