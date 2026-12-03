#include "fkc_emul.h"
#include "fkc_elliptic.h"
#include "emul_dbg.h"

#ifdef PRINT_SECRET_VALUES
void printRdrArray(const TCHAR * name, BYTE * arr, unsigned arrlen) {
    unsigned i = 0;
    _tprintf(_T("%s: (length = %u), val = "), name, arrlen);
    for (i = 0; i < arrlen; i++) {
	_tprintf(_T("%.2x "), arr[i]);
    }
    _tprintf(_T("\n"));
}

void printEC(pCP_CALL_CTX pCallCtx, TCHAR * name, TEmulContext * ctx, DWORD size, LPELLIPTIC_POINT point, LPELLIPTIC_CURVE curve) {
    TRdrFkcPoint rdrp;
    DWORD i = 0;
    UNUSED(ctx);

    MakeRdrPointFromElliptic(pCallCtx, curve, point, size, &rdrp);

    _tprintf(_T("%s:\n"), name);
    _tprintf(_T("X = "));
    for (i = 0; i < size; i++) {
	_tprintf(_T("%.2x"), rdrp.x[i]);
    }
    _tprintf(_T("\n"));
    _tprintf(_T("Y = "));
    for (i = 0; i < size; i++) {
	_tprintf(_T("%.2x"), rdrp.y[i]);
    }
    _tprintf(_T("\n"));
}
#endif /*PRINT_SECRET_VALUES*/
