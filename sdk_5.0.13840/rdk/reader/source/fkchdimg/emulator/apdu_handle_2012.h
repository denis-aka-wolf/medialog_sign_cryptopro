#ifndef APDU_HANDLE_2012_H
#define APDU_HANDLE_2012_H

// размер вектора IV для AES
#define SCP_FKC_AES_IV_SIZE	    16
// размер вектора IV для Магмы
#define SCP_FKC_2015_IV_SIZE	    4
// размер seed для диверсификации сеансовых ключей
#define SCP_FKC_SEED_SIZE	    4
// размер счтечика числа пар APDU команд/ответов
#define SCP_FKC_COUNTER_SIZE	    4
// максимальный размер вектора IV для алгоритмов шифрования
#define SCP_FKC_IV_MAX_SIZE	    SCP_FKC_AES_IV_SIZE
// максимально допустимое число пар APDU команд/ответов на одной конкретной паре сеансовых ключей
#define SCP_APDU_MAX_QTY	    512
// Класс всех APDU команд в рамках ЗОС
#define SCP_APDU_CLA		    0x84

DWORD emul_sespake_auth_challenge_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_new_key_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_new_key_rsa(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_key_set_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_signature_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_exptmod_rsa(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);
DWORD emul_set_auth_info(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu);
DWORD emul_dh_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len);

#endif //APDU_HANDLE_2012_H
