#ifndef FKC_ELLIPTIC_H
#define FKC_ELLIPTIC_H

#ifdef __cplusplus
extern "C" {
#endif
void DestroyConstContext(pCP_CALL_CTX pCallCtx, TContainerConstContext * const_ctx);
void DestroyChangeContext(pCP_CALL_CTX pCallCtx, TCommonChangeableContext * chgctx);
void DestroyAuthParams(pCP_CALL_CTX pCallCtx, TAuthParams * params);
DWORD GetKeyLengthByParamsetNum(BYTE curve_num);
LPELLIPTIC_CURVE CreateEllipticCurveByParamsetNum(pCP_CALL_CTX pCallCtx, int curve_num);
LPELLIPTIC_POINT DuplicateEllipticPoint(pCP_CALL_CTX pCallCtx, const LPELLIPTIC_POINT SrcElPoint, DWORD length);
LPELLIPTIC_POINT ECPointAdd(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, LPELLIPTIC_POINT pointA, LPELLIPTIC_POINT pointB, DWORD length);
LPELLIPTIC_POINT ECPointMult(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, LPELLIPTIC_POINT point, uint32_t * mult, DWORD length);
LPELLIPTIC_POINT MakePointFromRdrPoint(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, const TRdrFkcPoint  * rdrpoint, uint32_t length);
DWORD MakeRdrPointFromElliptic(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, LPELLIPTIC_POINT elpoint, uint32_t length, TRdrFkcPoint * rdrpoint);
DWORD GenRandomNumberLessThenMod(uint32_t length, uint32_t * buffer, uint32_t * mod);
LPELLIPTIC_POINT CreateRandomEllipticPoint(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, DWORD length);
BOOL isEqualPoints(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, LPELLIPTIC_POINT A, LPELLIPTIC_POINT B, DWORD length);
BOOL ModRed(pCP_CALL_CTX pCallCtx, uint32_t * num, uint32_t * mod, uint32_t length);
void be2dwle(uint32_t * dst, const BYTE * src, uint32_t length);
void dwle2be(BYTE * dst, const uint32_t * src, uint32_t length);
void be2le(BYTE * dst, const BYTE * src, uint32_t length);
BOOL letohsbh(CRYPT_SIMPLEBLOB_HEADER * pBlobHeaderHost, CRYPT_SIMPLEBLOB_HEADER * pBlobHeaderNet);
DWORD perform_vko(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE curve, uint32_t * mult, uint32_t * ukm, LPELLIPTIC_POINT Qb, ALG_ID hash_algid, BYTE * DH_key);
#ifdef __cplusplus
}
#endif

#endif //FKC_ELLIPTIC_H
