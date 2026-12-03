#ifndef EMUL_CRYPTO_H
#define EMUL_CRYPTO_H

DWORD ComputeMac(HCRYPTPROV hProv, HCRYPTHASH hHash, BYTE * input, size_t input_length, BYTE * output, size_t * output_length);
DWORD ComputeStep2HMAC(TEmulContext * ctx, BYTE Tx, BYTE ind, TRdrFkcRndm12 salt, uint32_t coord_len, BYTE * output);

#endif //EMUL_CRYPTO_H


