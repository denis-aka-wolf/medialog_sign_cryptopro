#ifndef EMUL_DBG_H
#define EMUL_DBG_H

void printEC(pCP_CALL_CTX pCallCtx, TCHAR * name, TEmulContext * ctx, DWORD size, LPELLIPTIC_POINT point, LPELLIPTIC_CURVE curve);
void printRdrArray(const TCHAR * name, BYTE * arr, unsigned arrlen);

#endif //EMUL_DBG_H
