#ifndef APDU_HANDLE_COMMON_H
#define APDU_HANDLE_COMMON_H

DWORD emul_get_unique(TEmulContext * ctx, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_get_param(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_get_pubkey_param(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_get_pubkey_param_rsa(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_get_algid_info(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_get_available_len(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_get_password_type(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu_in, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_get_default_folder(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu_out, DWORD * apdu_out_len);

DWORD emul_hash_init_context(TEmulContext * ctx, BYTE * apdu_in);
DWORD emul_hash_data(TEmulContext * ctx, BYTE * apdu_in, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_hash_get_value(TEmulContext * ctx, BYTE * apdu_out, DWORD * apdu_out_len);

DWORD emul_folder_enum(TEmulContext * ctx, BOOL isFirst, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_folder_open(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_folder_remove(pCP_CALL_CTX pCallCtx, TEmulContext * ctx);
DWORD emul_create_folder(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu);
DWORD emul_change_login(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu); //??????????
DWORD emul_default_set(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu);

DWORD emul_file_open(TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_create_file(TEmulContext * ctx, BYTE * apdu);
DWORD emul_file_read(TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_file_write(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_file_chsize(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu);
DWORD emul_file_unlink(TEmulContext * ctx);
DWORD emul_simple_login(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE * apdu_in, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_clear_tries(TEmulContext * ctx, BYTE * apdu_in);

DWORD get_auth_info(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, BYTE auth_type, TAuthParams * auth_info);
BOOL auth_params_not_empty(TAuthParams *params, BYTE auth_type);
BOOL scard_blocked(TAuthParams *params, BYTE auth_type);
void set_password_default(TAuthParams *params, BYTE auth_type);
DWORD folder_close(pCP_CALL_CTX pCallCtx, TEmulContext * ctx);
DWORD folder_enum_open(TEmulContext * ctx);
int valid_name(TSupFileType type);
void destroy_hash_queue_ctx(THashQueueContext ctx);
DWORD clear_tries_cont(TEmulContext * ctx, const TCHAR * name, DWORD auth_type);
DWORD clear_tries_root(TEmulContext * ctx, DWORD auth_type);
#endif //APDU_HANDLE_COMMON_H
