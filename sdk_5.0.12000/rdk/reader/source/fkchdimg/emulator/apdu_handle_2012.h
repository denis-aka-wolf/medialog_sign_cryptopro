#ifndef APDU_HANDLE_2012_H
#define APDU_HANDLE_2012_H

DWORD emul_sespake_auth_challenge_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_new_key_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_new_key_rsa(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_key_set_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_signature_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_signature_rsa(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_set_auth_info(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu);
DWORD emul_dh_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);

#endif //APDU_HANDLE_2012_H
