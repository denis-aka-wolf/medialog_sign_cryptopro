/*
* Copyright(C) 2004 Проект ИОК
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

#ifndef EASY_ELLIPTIC_H
#define EASY_ELLIPTIC_H

//Новые определения
#define QW_MODLEN_256	    4
#define QW_MODLEN_512	    8
#define QW_MODLEN_521	    9
#define QW_MODLEN_MAX	    QW_MODLEN_521

#define QW_MODLENM_256	    5
#define QW_MODLENM_512	    9
#define QW_MODLENM_521	    10
#define QW_MODLENM_MAX	    QW_MODLENM_521

#define BYTE_MODLEN_256	    32
#define BYTE_MODLEN_512	    64
#define BYTE_MODLEN_521	    72
#define BYTE_MODLEN_MAX	    BYTE_MODLEN_521

#define EC_ONEMULT_ALG	    1

typedef void* pCP_CALL_CTX;

typedef struct _CRYPT_DATA_BLOB_EX_{
    uint32_t *		pbData;
    uint32_t		dwDataLen;
    uint32_t		Flags;
} CRYPT_DATA_BLOB_EX, *LPCRYPT_DATA_BLOB_EX;

typedef struct _ELLIPTIC_POINT_ {
    uint64_t    *x;
    uint64_t    *y;
    uint64_t    *z;
    uint32_t    NullPoint;
    uint32_t    PointType;
} ELLIPTIC_POINT, *LPELLIPTIC_POINT;

typedef struct _ELLIPTIC_CURVE_ {/*y**2 = x**3 + a*x + b (mod p)*/
    uint32_t *	    pa;	/*указатель на а*/
    uint64_t *	    b;
    uint64_t *	    p;
    uint64_t *	    q;	/* порядок группы точек кривой*/
    uint32_t    a;	/*a всегда DWORD*/
    uint32_t    sign_a;	/*0->+  1->- - A for Weierstrass *//**/
    uint32_t    dwModLen; /* длина модуля в байтах*/
    LPELLIPTIC_POINT	    pPoint;
    uint32_t * p_32;
    uint32_t * q_32;
    uint32_t dwPointType;
    uint32_t dwIsNotDwA;
} ELLIPTIC_CURVE, *LPELLIPTIC_CURVE;

typedef struct _CERT_GR3410_PARAMETERS_ {
    CRYPT_DATA_BLOB_EX *P;
    CRYPT_DATA_BLOB_EX *Q;
    CRYPT_DATA_BLOB_EX *P32;
    CRYPT_DATA_BLOB_EX *Q32;
    CRYPT_DATA_BLOB_EX *A;
    CRYPT_DATA_BLOB_EX *B;
    CRYPT_DATA_BLOB_EX *X;
    CRYPT_DATA_BLOB_EX *Y;
    uint32_t Sign;
    uint32_t OPT_ModP;
    uint32_t dwPointType;
} CERT_GR3410_PARAMETERS, *PCERT_GR3410_PARAMETERS,
CERT_DHEX_PARAMETERS, *PCERT_DHEX_PARAMETERS;

typedef struct _D_PARMS_ {
    uint64_t dW[QW_MODLENM_MAX];
    uint64_t dA[QW_MODLENM_MAX];
    uint64_t dB[QW_MODLENM_MAX];
    uint64_t dX[QW_MODLENM_MAX];
    uint64_t dY[QW_MODLENM_MAX];
    uint64_t dZ[QW_MODLENM_MAX];
} D_PARMS, *pD_PARMS;


    /*-------------------------------------------------------------------
    Функции работы с объектом "эллиптическая кривая"
    ---------------------------------------------------------------------*/
#ifdef __cplusplus
extern "C" {
#endif

    LPELLIPTIC_POINT CreateEllipticPoint(pCP_CALL_CTX pCallCtx, const uint64_t *X,
	const uint64_t *Y, const uint64_t *Z, uint32_t dwModLen);

    void CopyEllipticPoint(LPELLIPTIC_POINT TagElPoint, const LPELLIPTIC_POINT SrcElPoint,
	const LPELLIPTIC_CURVE pEllipticCv);

    void DestroyEllipticPoint(pCP_CALL_CTX pCallCtx, LPELLIPTIC_POINT ElPoint);

    LPELLIPTIC_CURVE CreateEllipticCurve(pCP_CALL_CTX pCallCtx, const PCERT_GR3410_PARAMETERS ELParams);

    void DestroyEllipticCurve(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE pEllipticCv);

    BOOL ReduceElPointsToCommonZ(pCP_CALL_CTX pCallCtx,
	LPELLIPTIC_POINT ElP_1, LPELLIPTIC_POINT ElP_2, const LPELLIPTIC_CURVE pEllipticCv);

    BOOL NormalizeElPoint(pCP_CALL_CTX pCallCtx, const LPELLIPTIC_CURVE pEllipticCv,
	const LPELLIPTIC_POINT CurrentElPoint);

    BOOL RandomizeZ(pCP_CALL_CTX pCallCtx, const LPELLIPTIC_CURVE pEllipticCv,
	LPELLIPTIC_POINT ElPoint, LPBYTE pMask);

    /*-------------------------------------------------------------------
    Функции вычисления кратной точки 
    ---------------------------------------------------------------------*/
    BOOL
	EllipticTabMultiple(pCP_CALL_CTX pCallCtx,
	const LPELLIPTIC_CURVE pEllipticCv, LPELLIPTIC_POINT ResElPoint,
	uint64_t *Tab, uint32_t *Multuplaer, DWORD dwTabType); 

    /*-------------------------------------------------------------------
    Вспомогательные Функции
    ---------------------------------------------------------------------*/

    BOOL DoubleElPoint_Common(pCP_CALL_CTX pCallCtx, LPELLIPTIC_POINT Res,
	const LPELLIPTIC_POINT ElP_1,
	const LPELLIPTIC_CURVE pEllipticCv, pD_PARMS pd_prms);

    BOOL IsEllipticPoint_Common(pCP_CALL_CTX pCallCtx, const LPELLIPTIC_POINT ElPoint,
	const LPELLIPTIC_CURVE pEllipticCv);

    BOOL AddElPoints_Common(pCP_CALL_CTX pCallCtx, LPELLIPTIC_POINT Res,
	const LPELLIPTIC_POINT ElP_1, const LPELLIPTIC_POINT ElP_2,
	const LPELLIPTIC_CURVE pEllipticCv, pD_PARMS pd_prms);


#if defined __cplusplus
}
#endif

#endif /*EASY_ELLIPTIC_H*/
