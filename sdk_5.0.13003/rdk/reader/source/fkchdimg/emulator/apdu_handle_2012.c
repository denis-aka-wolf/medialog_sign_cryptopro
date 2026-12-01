#include "fkc_emul.h"
#include "emul_crypto.h"
#include "fkc_elliptic.h"
#include "file_system_opers.h"
#include "emul_dbg.h"
#include "apdu_handle_2012.h"
#include "apdu_handle_common.h"

#define KDF_KEY_TYPE_BUFFER	1
#define KDF_KEY_TYPE_HANDLE	2

static DWORD HMAC_2012_256(HCRYPTPROV hProv, HCRYPTKEY masterKey, BYTE* data, size_t dataLen, BYTE* hashData,
    size_t* hashDataLen)
{
    DWORD dwDataLen;
    DWORD err = 0;
    HCRYPTHASH hash = 0;
    DWORD alGid = CALG_GR3411_2012_256_HMAC;
    if (!hProv || !masterKey || !data || !hashData || !hashDataLen) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "HMAC_2012_256 error: NTE_BAD_DATA")));
	return (DWORD)NTE_BAD_DATA;
    }

    dwDataLen = (DWORD)*hashDataLen;

    if (*hashDataLen < RDR_FKC_HASH_VALUE_SIZE_256)
	return (DWORD)NTE_BAD_DATA;

    if (!CryptCreateHash(hProv, alGid, masterKey, 0, &hash)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash error: 0x%x"), err));
	return err;
    }
    if (!CryptHashData(hash, data, (DWORD)dataLen, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptHashData error: 0x%x"), err));
	CryptDestroyHash(hash);
	return err;
    }

    if (!CryptGetHashParam(hash, HP_HASHVAL, hashData, &dwDataLen, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptGetHashParam error: 0x%x"), err));
	CryptDestroyHash(hash);
	return err;
    }

    if (!CryptDestroyHash(hash)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptDestroyHash error: 0x%x"), err));
	return err;
    }

    *hashDataLen = (size_t)dwDataLen;
    return ERROR_SUCCESS;
}


static DWORD PRF_GR_2012_256(
    HCRYPTPROV hProv,
    HCRYPTKEY masterKey,
    BYTE* inData,
    size_t inDataLen,
    BYTE* outData,
    size_t outDataLen
)
{
    BYTE A1[RDR_FKC_HASH_VALUE_SIZE_256];
    BYTE tempA1[RDR_FKC_HASH_VALUE_SIZE_256];
    BYTE tempMac[RDR_FKC_HASH_VALUE_SIZE_256];
    size_t macLen = RDR_FKC_HASH_VALUE_SIZE_256;
    size_t dataWithHmacLen = macLen + inDataLen;
    BYTE* dataWithHmac = NULL;
    size_t resultLen = outDataLen;
    BYTE* result_buffer = outData;
    DWORD err = 0;

    if (!hProv || !inData || !outData)
	return (DWORD)NTE_BAD_DATA;
    //инициализировали первый МАС
    err = HMAC_2012_256(hProv, masterKey, inData, inDataLen, A1, &macLen);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "PRF_GR_2012_256 error: 0x%x"), err));
	return err;
    }

    //заполнили буфер, от которого будем считать MAC
    dataWithHmac = (BYTE*)malloc(sizeof(BYTE)* (macLen + inDataLen));
    if (!dataWithHmac) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "malloc error: 0x%x"), (DWORD)NTE_NO_MEMORY));
	return (DWORD)NTE_NO_MEMORY;
    }

    memcpy(dataWithHmac + macLen, inData, inDataLen);

    while (resultLen) {
	size_t curLen = 0;
	memcpy(dataWithHmac, A1, macLen);//положили в начало текущий A1
	curLen = (macLen > resultLen) ? resultLen : macLen;//определили длину, которую будем копировать в выходной буфер, и которую будем вычитать от оставшейся длины: пока осталось больше чем ддлина МАС, будем использовать его длину

	err = HMAC_2012_256(hProv, masterKey, dataWithHmac, dataWithHmacLen, tempMac, &macLen);
	if (err) {
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "PRF_GR_2012_256 error: 0x%x"), err));
	    free(dataWithHmac);
	    return err;
	}
	memcpy(result_buffer, tempMac, curLen);
	result_buffer += curLen;
	resultLen -= curLen;

	err = HMAC_2012_256(hProv, masterKey, A1, macLen, tempA1, &macLen);
	if (err) {
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "PRF_GR_2012_256 error: 0x%x"), err));
	    free(dataWithHmac);
	    return err;
	}
	memcpy(A1, tempA1, macLen);
    }
    free(dataWithHmac);
    return (DWORD)ERROR_SUCCESS;
}

static
DWORD KDF_GR3411_2012_256(
    HCRYPTPROV hProv,
    HCRYPTKEY hKeyIn,
    LPCBYTE label,
    size_t label_size,
    LPCBYTE seed,
    size_t seed_size,
    ALG_ID algIdForKeyOut,
    DWORD dwKeyOutType,
    BYTE* phKeyOutBuf,
    HCRYPTKEY* phKeyOutHandle)
{
    HCRYPTHASH hHash = 0;
    ALG_ID algIdHash = CALG_GR3411_2012_256_HMAC;
    size_t i = 0;
    DWORD err = 0;

    if ((dwKeyOutType == KDF_KEY_TYPE_HANDLE) && (!phKeyOutHandle))
	return ERROR_BAD_ARGUMENTS;
    if ((dwKeyOutType == KDF_KEY_TYPE_BUFFER) && (!phKeyOutBuf))
	return ERROR_BAD_ARGUMENTS;

    LPBYTE data = (LPBYTE)malloc(4 + label_size + seed_size);
    if (data == NULL) {
	err = (DWORD)NTE_NO_MEMORY;
	goto done;
    }

    if (!CryptCreateHash(hProv, algIdHash, hKeyIn, 0, &hHash)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash in KDF_GR3411_2012_256 error: 0x%x"), err));
	goto done;
    }

    i = 0;
    data[i++] = 0x01;
    memcpy(data + i, label, label_size);
    i += label_size;
    data[i++] = 0x00;
    memcpy(data + i, seed, seed_size);
    i += seed_size;
    data[i++] = 0x01;
    data[i++] = 0x00;

    if (!CryptHashData(hHash, data, (DWORD)i, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptHashData in KDF_GR3411_2012_256 error: 0x%x"), err));
	goto done;
    }
    if (dwKeyOutType == KDF_KEY_TYPE_HANDLE) {
	if (!CryptDeriveKey(hProv, algIdForKeyOut, hHash, 0, phKeyOutHandle)) {
	    err = GetLastError();
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptDeriveKey in KDF_GR3411_2012_256 error: 0x%x"), err));
	    goto done;
	}
    }
    else if (dwKeyOutType == KDF_KEY_TYPE_BUFFER) {
	DWORD dwKeySize = 32;
	if (!CryptGetHashParam(hHash, HP_HASHVAL, phKeyOutBuf, &dwKeySize, 0)) {
	    err = GetLastError();
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptDeriveKey in KDF_GR3411_2012_256 error: 0x%x"), err));
	    goto done;
	}
    } else 
	err = ERROR_BAD_ARGUMENTS;

done:
    if (data) free(data);
    if (hHash) CryptDestroyHash(hHash);
    return err;
}

static DWORD set_encrypt_key_params(HCRYPTKEY hKey)
{
    DWORD err = 0;
    DWORD mode = CRYPT_MODE_CNT;
    DWORD mixmode = CRYPT_PROMIX_MODE;
    uint64_t iv = 0;

    if (!CryptSetKeyParam(hKey, KP_MODE, (LPBYTE)&mode, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam error: 0x%x"), err));
	return err;
    }
    if (!CryptSetKeyParam(hKey, KP_MIXMODE, (LPBYTE)&mixmode, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam error: 0x%x"), err));
	return err;
    }
    if (!CryptSetKeyParam(hKey, KP_CIPHEROID, (BYTE*)szOID_Gost28147_89_TC26_Z_ParamSet, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam error: 0x%x"), err));
	return err;
    }
    if (!CryptSetKeyParam(hKey, KP_IV, (BYTE*)&iv, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam error: 0x%x"), err));
    }
    return 0;
}

static DWORD set_imit_key_params(HCRYPTKEY hKey)
{
    DWORD err = 0;
    DWORD mixmode = CRYPT_PROMIX_MODE;
    if (!CryptSetKeyParam(hKey, KP_MIXMODE, (LPBYTE)&mixmode, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam error: 0x%x"), err));
	return err;
    }
    if (!CryptSetKeyParam(hKey, KP_CIPHEROID, (BYTE*)szOID_Gost28147_89_TC26_Z_ParamSet, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam error: 0x%x"), err));
	return err;
    }
    return 0;
}

static DWORD derive_keys_from_master_fkc(HCRYPTPROV hProv, HCRYPTKEY master_key, HCRYPTKEY* enc_key_out, HCRYPTKEY* mac_key_out, HCRYPTHASH* hMacHash)
{
    BYTE serverRandom[] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };

    BYTE clientRandom[] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };

    BYTE magicString[] = "key expansion";
    size_t curDataLen = 0;
    BYTE* keyBlock = NULL;
    DWORD err = 0;
    DWORD alGid = CALG_GR3411_2012_256;
    BYTE encKeyData[SECRET_KEY_LEN];
    BYTE macKeyData[SECRET_KEY_LEN];
    HCRYPTHASH enc_hash = 0;
    HCRYPTHASH mac_hash = 0;
    HCRYPTKEY enc_key = 0;
    HCRYPTKEY mac_key = 0;

    BYTE* data = (BYTE*)malloc(sizeof(serverRandom) + sizeof(clientRandom) + strlen((const char*)magicString)); //-V119
    if (!data) {
	err = (DWORD)NTE_NO_MEMORY;
	goto done;
    }

    keyBlock = (BYTE*)malloc(sizeof(BYTE) * 2 * 32);
    if (!keyBlock) {
	err = (DWORD)NTE_NO_MEMORY;
	goto done;
    }

    memcpy(data + curDataLen, (BYTE*)magicString, strlen((const char*)magicString));
    curDataLen += strlen((const char*)magicString);

    memcpy(data + curDataLen, serverRandom, sizeof(serverRandom));
    curDataLen += sizeof(serverRandom);

    memcpy(data + curDataLen, clientRandom, sizeof(clientRandom));
    curDataLen += sizeof(clientRandom);

    err = PRF_GR_2012_256(hProv, master_key, data, curDataLen, keyBlock, 2 * SECRET_KEY_LEN);
    if (err)
	goto done;
    memcpy(encKeyData, keyBlock, sizeof(encKeyData));
    memcpy(macKeyData, keyBlock + sizeof(encKeyData), sizeof(macKeyData));

    if (!CryptCreateHash(hProv, alGid, 0, 0, &enc_hash)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash error: 0x%x"), err));
	goto done;
    }
    if (!CryptCreateHash(hProv, alGid, 0, 0, &mac_hash)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash error: 0x%x"), err));
	goto done;
    }

    if (!CryptSetHashParam(enc_hash, HP_HASHVAL, encKeyData, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetHashParam error: 0x%x"), err));
	goto done;
    }
    if (!CryptSetHashParam(mac_hash, HP_HASHVAL, macKeyData, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetHashParam error: 0x%x"), err));
	goto done;
    }
    if (!CryptDeriveKey(hProv, CALG_G28147, enc_hash, 0, &enc_key)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptDeriveKey error: 0x%x"), err));
	goto done;
    }
    if (!CryptDeriveKey(hProv, CALG_G28147, mac_hash, 0, &mac_key)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptDeriveKey error: 0x%x"), err));
	goto done;
    }

    err = set_encrypt_key_params(enc_key);
    if (err)
	goto done;
    err = set_imit_key_params(mac_key);
    if (err)
	goto done;

    if (!CryptCreateHash(hProv, CALG_G28147_IMIT, mac_key, 0, hMacHash)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash(CALG_G28147_IMIT) error: 0x%x"), err));
	goto done;
    }

    *mac_key_out = mac_key;
    mac_key = 0;
    *enc_key_out = enc_key;
    enc_key = 0;

done:
    if (enc_hash)
	CryptDestroyHash(enc_hash);
    if (mac_hash)
	CryptDestroyHash(mac_hash);
    if (mac_key)
	CryptDestroyKey(mac_key);
    if (enc_key)
	CryptDestroyKey(enc_key);
    free(keyBlock);
    free(data);
    return err;
}

static DWORD derive_keys_from_master_fkc_aes(HCRYPTPROV hProv, HCRYPTKEY master_key, HCRYPTKEY* derived_key_enc, HCRYPTKEY* derived_key_mac, HCRYPTHASH* hMacHash)
{
    BYTE label_enc[] = { 0x65, 0x6E, 0x63, 0x20, 0x6B, 0x65, 0x79, 0x20, 0x64, 0x65, 0x72, 0x69, 0x76, 0x61, 0x74, 0x69, 0x6F, 0x6E };
    BYTE label_mac[] = { 0x6D, 0x61, 0x63, 0x20, 0x6B, 0x65, 0x79, 0x20, 0x64, 0x65, 0x72, 0x69, 0x76, 0x61, 0x74, 0x69, 0x6F, 0x6E };
    BYTE key_data[32];
    BYTE zeros[SCP_FKC_AES_IV_SIZE] = { 0,0,0,0 };
    DWORD err = 0;
    // encryption session key parameters
    DWORD dwEncCryptMode = CRYPT_MODE_CTR;
    DWORD dwEncGammaBits = 64;
    HCRYPTHASH hTmpHash = 0;

    if ((!derived_key_enc) || (!derived_key_mac))
	return (DWORD)ERROR_BAD_ARGUMENTS;

    // encryption key diversification
    err = KDF_GR3411_2012_256(hProv, master_key, label_enc, sizeof(label_enc), zeros, SCP_FKC_SEED_SIZE, CALG_GR3412_2015_M, KDF_KEY_TYPE_BUFFER, key_data, NULL);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "KDF_GR3411_2012_256 error: 0x%x"), err));
	return err;
    }
    if (!CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hTmpHash)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash(CALG_SHA_256) error: 0x%x"), err));
	goto done;
    }
    if (!CryptSetHashParam(hTmpHash, HP_HASHVAL, key_data, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetHashParam(HP_HASHVAL) error: 0x%x"), err));
	goto done;
    }
    if (!CryptDeriveKey(hProv, CALG_AES_256, hTmpHash, 0, derived_key_enc)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptDeriveKey error: 0x%x"), err));
	goto done;
    }
    if (!CryptDestroyHash(hTmpHash)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptDestroyHash error: 0x%x"), err));
	goto done;
    }
    hTmpHash = 0;
    if (!CryptSetKeyParam(*derived_key_enc, KP_MODE, (BYTE*)&dwEncCryptMode, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam(KP_MODE) error: 0x%x"), err));
	goto done;
    }
    if (!CryptSetKeyParam(*derived_key_enc, KP_MODE_BITS, (BYTE*)&dwEncGammaBits, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam(KP_MODE_BITS) error: 0x%x"), err));
	goto done;
    }
    if (!CryptSetKeyParam(*derived_key_enc, KP_IV, zeros, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam(KP_IV) error: 0x%x"), err));
	goto done;
    }
    // MAC key diversification
    err = KDF_GR3411_2012_256(hProv, master_key, label_mac, sizeof(label_mac), zeros, SCP_FKC_SEED_SIZE, CALG_GR3412_2015_M, KDF_KEY_TYPE_BUFFER, key_data, NULL);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "KDF_GR3411_2012_256 error: 0x%x"), err));
	goto done;
    }
    if (!CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hTmpHash)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash(CALG_SHA_256) error: 0x%x"), err));
	goto done;
    }
    if (!CryptSetHashParam(hTmpHash, HP_HASHVAL, key_data, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetHashParam(HP_HASHVAL) error: 0x%x"), err));
	goto done;
    }
    if (!CryptDeriveKey(hProv, CALG_AES_256, hTmpHash, 0, derived_key_mac)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptDeriveKey error: 0x%x"), err));
	goto done;
    }
    if (!CryptCreateHash(hProv, CALG_CMAC, *derived_key_mac, 0, hMacHash)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash(CALG_CMAC) error: 0x%x"), err));
	goto done;
    }
done:
    support_zero_memory(key_data, sizeof(key_data));
    if (hTmpHash) CryptDestroyHash(hTmpHash);
    return err;
}

static DWORD derive_keys_from_master_fkc_2015(HCRYPTPROV hProv, HCRYPTKEY master_key, HCRYPTKEY* derived_key_enc, HCRYPTKEY* derived_key_mac, HCRYPTHASH* hMacHash)
{
    BYTE label_enc[] = { 0x65, 0x6E, 0x63, 0x20, 0x6B, 0x65, 0x79, 0x20, 0x64, 0x65, 0x72, 0x69, 0x76, 0x61, 0x74, 0x69, 0x6F, 0x6E };
    BYTE label_mac[] = { 0x6D, 0x61, 0x63, 0x20, 0x6B, 0x65, 0x79, 0x20, 0x64, 0x65, 0x72, 0x69, 0x76, 0x61, 0x74, 0x69, 0x6F, 0x6E };
    BYTE zeros[SCP_FKC_2015_IV_SIZE] = { 0,0,0,0 };
    DWORD err = 0;
    // encryption session key parameters
    DWORD dwEncCryptMode = CRYPT_MODE_CTR;
    DWORD dwEncMixMode = CRYPT_ACPKM_MODE;
    DWORD dwEncGammaBits = 64;
    DWORD dwMixBlockSize = 128;

    if ((!derived_key_enc) || (!derived_key_mac))
	return (DWORD)ERROR_BAD_ARGUMENTS;
    // encryption key diversification
    err = KDF_GR3411_2012_256(hProv, master_key, label_enc, sizeof(label_enc), zeros, sizeof(zeros), CALG_GR3412_2015_M, KDF_KEY_TYPE_HANDLE, NULL, derived_key_enc);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "KDF_GR3411_2012_256 error: 0x%x"), err));
	goto done;
    }
    if (!CryptSetKeyParam(*derived_key_enc, KP_MIXMODE, (BYTE*)&dwEncMixMode, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam(KP_MIXMODE) error: 0x%x"), err));
	goto done;
    }
    if (!CryptSetKeyParam(*derived_key_enc, KP_MODE, (BYTE*)&dwEncCryptMode, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam(KP_MODE) error: 0x%x"), err));
	goto done;
    }
    if (!CryptSetKeyParam(*derived_key_enc, KP_MODE_BITS, (BYTE*)&dwEncGammaBits, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam(KP_MODE_BITS) error: 0x%x"), err));
	goto done;
    }
    if (!CryptSetKeyParam(*derived_key_enc, KP_MIX_BLOCK_SIZE, (BYTE*)&dwMixBlockSize, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam(KP_MIX_BLOCK_SIZE) error: 0x%x"), err));
	goto done;
    }
    if (!CryptSetKeyParam(*derived_key_enc, KP_IV, zeros, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam(KP_IV) error: 0x%x"), err));
	goto done;
    }
    // MAC key diversification
    err = KDF_GR3411_2012_256(hProv, master_key, label_mac, sizeof(label_mac), zeros, sizeof(zeros), CALG_GR3412_2015_M, KDF_KEY_TYPE_HANDLE, NULL, derived_key_mac);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "KDF_GR3411_2012_256 error: 0x%x"), err));
	goto done;
    }
    if (!CryptCreateHash(hProv, CALG_GR3413_2015_M_IMIT, *derived_key_mac, 0, hMacHash)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash(CALG_GR3413_2015_M_IMIT) error: 0x%x"), err));
	goto done;
    }

done:
    return err;
}

static DWORD derive_keys_from_master(BYTE SM_type, HCRYPTPROV hProv, HCRYPTKEY master_key, HCRYPTKEY* enc_key_out, HCRYPTKEY* mac_key_out, HCRYPTHASH * hMacHash)
{

    switch (SM_type)
    {
    case (BYTE)TRdrFkcSecureMessagingType_FKC: return derive_keys_from_master_fkc(hProv, master_key, enc_key_out, mac_key_out, hMacHash);
    case (BYTE)TRdrFkcSecureMessagingType_FKC_2015: return derive_keys_from_master_fkc_2015(hProv, master_key, enc_key_out, mac_key_out, hMacHash);
    case (BYTE)TRdrFkcSecureMessagingType_FKC_AES: return derive_keys_from_master_fkc_aes(hProv, master_key, enc_key_out, mac_key_out, hMacHash);
    }
    return (DWORD)NTE_NOT_SUPPORTED;
}

#define M_PER_Q_EDW 4
static DWORD make_sespake_key(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, TAuthParams * auth_ctx, LPELLIPTIC_POINT Q_B, LPELLIPTIC_POINT * Qbetta_out)
{
    DWORD err = 0;
    HCRYPTPROV hProv = 0;
    HCRYPTHASH hHash = 0;
    HCRYPTKEY hSessionKey = 0;
    HCRYPTKEY hEncKey = 0;
    HCRYPTKEY hMacKey = 0;
    HCRYPTHASH hMacHash = 0;
    DWORD mode = CRYPT_MODE_CNT;
    uint32_t ukm[RDR_FKC_ORDER_SIZE_512 / sizeof(uint32_t)] = { 1 };
    LPELLIPTIC_POINT Qbetta_el = NULL;
    uint32_t betta[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)] = { 0 };
    BYTE vko_key[EXCHANGE_KEY_LENGTH] = { 0 };

    if (!ctx || !Q_B || !Qbetta_out)
	return (DWORD)NTE_FAIL;

    if (auth_ctx->sespake_params.AuthAlgNum == RDR_FKC_IDG_CP_UNKNOWN)
	return (DWORD)NTE_BAD_ALGID;

    err = GenRandomNumberLessThenMod(auth_ctx->sespake_params.auth_order_length / (uint32_t)sizeof(uint32_t), betta, (uint32_t*)auth_ctx->sespake_params.auth_curve->q);
    if (err)
	return err;

    Qbetta_el = ECPointMult(pCallCtx, auth_ctx->sespake_params.auth_curve, auth_ctx->sespake_params.auth_curve->pPoint, betta, auth_ctx->sespake_params.auth_order_length);
    if (!Qbetta_el) {
	err = (DWORD)NTE_FAIL;
	goto done;
    }

    // (m/q) * betta * Q_B
    if (auth_ctx->sespake_params.AuthAlgNum == RDR_FKC_IDG_CP_A_256_PARAMSET || auth_ctx->sespake_params.AuthAlgNum == RDR_FKC_IDG_CP_C_512_PARAMSET)
	ukm[0] = M_PER_Q_EDW;

    // K = Hash(m/q bettaQ_B)
    err = perform_vko(pCallCtx, auth_ctx->sespake_params.auth_curve, betta, ukm, Q_B, CALG_GR3411_2012_256, vko_key);
    if (err)
	goto done;

#ifdef PRINT_SECRET_VALUES
    printRdrArray(_TEXT("betta"), (LPBYTE)betta, auth_ctx->sespake_params.auth_order_length);
    printEC(pCallCtx, _TEXT("Qbetta"), ctx, auth_ctx->sespake_params.auth_order_length, Qbetta_el, auth_ctx->sespake_params.auth_curve);
    printRdrArray(_TEXT("SESPAKE Key"), vko_key, EXCHANGE_KEY_LENGTH);
#endif /*PRINT_SECRET_VALUES*/

    // установим полученный ключ в провайдер
    if (!AcquireProviderContextStable(&hProv)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptAcquireContext error: 0x%x"), err));
	goto done;
    }
    if (!CryptCreateHash(hProv, CALG_GR3411_2012_256, 0, 0, &hHash)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash error: 0x%x"), err));
	goto done;
    }
    if (!CryptSetHashParam(hHash, HP_HASHVAL, vko_key, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetHashParam error: 0x%x"), err));
	goto done;
    }
    if (!CryptDeriveKey(hProv, CALG_G28147, hHash, 0, &hSessionKey)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptDeriveKey error: 0x%x"), err));
	goto done;
    }
    if (!CryptSetKeyParam(hSessionKey, KP_MODE, (BYTE*)&mode, 0)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetKeyParam error: 0x%x"), err));
	goto done;
    }

    // возвращаем Qbetta
    *Qbetta_out = Qbetta_el;
    Qbetta_el = NULL;
    err = derive_keys_from_master(ctx->common_context->fkc_flags.SM_type, hProv, hSessionKey, &hEncKey, &hMacKey, &hMacHash);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "derive_key_from_master error: 0x%x"), err));
	goto done;
    }
    // эти два протокола ЗОС используют счетчик, поэтому его надо сбросить
    if ((ctx->common_context->fkc_flags.SM_type == (BYTE)TRdrFkcSecureMessagingType_FKC_2015) ||
	(ctx->common_context->fkc_flags.SM_type == (BYTE)TRdrFkcSecureMessagingType_FKC_AES))
	ctx->common_context->fkc_crypt_flags.counter = 0;
    ctx->sm_ctx.hProv = hProv;
    hProv = 0;
    ctx->sm_ctx.hMasterKey = hSessionKey;
    hSessionKey = 0;
    ctx->sm_ctx.hEncKey = hEncKey;
    hEncKey = 0;
    ctx->sm_ctx.hMacKey = hMacKey;
    hMacKey = 0;
    ctx->sm_ctx.hMacHash = hMacHash;
    hMacHash = 0;

done:
    if (Qbetta_el) DestroyEllipticPoint(pCallCtx, Qbetta_el);
    if (hSessionKey) CryptDestroyKey(hSessionKey);
    if (hProv) CryptReleaseContext(hProv, 0);
    if (hEncKey) CryptDestroyKey(hEncKey);
    if (hMacKey) CryptDestroyKey(hMacKey);
    if (hMacHash) CryptDestroyHash(hMacHash);
    if (hHash) CryptDestroyHash(hHash);
    return err;
}

static void dbprint_fkc_point(TRdrFkcPoint* point) {
    DbTrace(DB_ERROR, (FTEXT(db_ctx, "ElPoint, x:\n")));
    DbTraceHex(DB_TRACE, db_ctx, _TEXT(" "), point->x, RDR_FKC_COORD_SIZE_512); // -V575
    DbTrace(DB_ERROR, (FTEXT(db_ctx, "ElPoint, y:\n")));
    DbTraceHex(DB_TRACE, db_ctx, _TEXT(" "), point->y, RDR_FKC_COORD_SIZE_512); // -V575
}

static DWORD sespake_first_step(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, TAuthParams * auth_ctx, BOOL is_new_transaction, TRdrFkcTrID transaction_id, TRdrFkcPoint * u1, TRdrFkcPoint * u2)
{
    LPELLIPTIC_POINT temp_point1 = NULL;
    LPELLIPTIC_POINT temp_point2 = NULL;
    LPELLIPTIC_POINT Q_B = NULL;
    DWORD err = 0;
    LPELLIPTIC_POINT Qbetta = NULL;

    // если новая транзакция, то установим trid
    if (is_new_transaction) {
	ctx->sespake_ctx.trid = transaction_id;
    }

    // если trid не совпали, возвращаем ошибку
    if (ctx->sespake_ctx.trid != transaction_id)
	return (DWORD)CPR_ERR_TRANSACTION;

    temp_point1 = MakePointFromRdrPoint(pCallCtx, auth_ctx->sespake_params.auth_curve, u1, auth_ctx->sespake_params.auth_order_length);
    if (!temp_point1) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "MakePointFromRdrPoint error")));
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }

    // проверяем точку на принадлежность G \ {0}
    if (temp_point1->NullPoint) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "temp_point->NullPoint in sespake_first_step error")));
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }

    // TODO: проверить точку на принадлежность G \ {P, -P}

    // Q_B = u1 + Qpw
    Q_B = ECPointAdd(pCallCtx, auth_ctx->sespake_params.auth_curve, temp_point1, auth_ctx->sespake_params.Qpw, auth_ctx->sespake_params.auth_order_length);
    if (!Q_B) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "Q_B is NULL after ECPointAdd")));
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }

#ifdef PRINT_SECRET_VALUES    
    printEC(pCallCtx, _T("u1"), ctx, auth_ctx->sespake_params.auth_order_length, temp_point, auth_ctx->sespake_params.auth_curve);
    printEC(pCallCtx, _T("Qpw (FKC)"), ctx, auth_ctx->sespake_params.auth_order_length, auth_ctx->sespake_params.Qpw, auth_ctx->sespake_params.auth_curve);
    printEC(pCallCtx, _T("Q_B = u1 + Qpw"), ctx, auth_ctx->sespake_params.auth_order_length, Q_B, auth_ctx->sespake_params.auth_curve);
#endif


    // если Q_B несобственная, то выбираем случайную точку кривой
    if (Q_B->NullPoint) {
	DestroyEllipticPoint(pCallCtx, Q_B);
	Q_B = CreateRandomEllipticPoint(pCallCtx, auth_ctx->sespake_params.auth_curve, auth_ctx->sespake_params.auth_order_length);
	if (!Q_B) {
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "Q_B is NULL after CreateRandomEllipticPoint")));
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
    }

    // создаем kEKE и получаем Qbetta
    err = make_sespake_key(pCallCtx, ctx, auth_ctx, Q_B, &Qbetta);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "make_sespake_key error: 0x%x"), err));
	goto done;
    }

    // u2 = Qbetta + Qpw
    temp_point2 = ECPointAdd(pCallCtx, auth_ctx->sespake_params.auth_curve, Qbetta, auth_ctx->sespake_params.Qpw, auth_ctx->sespake_params.auth_order_length);
    if (!temp_point2) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "temp_point (u2) is NULL after ECPpointAdd")));
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }

#ifdef PRINT_SECRET_VALUES
    printEC(pCallCtx, _TEXT("u2 = Qbetta + Qpw"), ctx, auth_ctx->sespake_params.auth_order_length, temp_point, auth_ctx->sespake_params.auth_curve);
#endif /*PRINT_SECRET_VALUES*/

    // вернем u2 и ukm
    err = MakeRdrPointFromElliptic(pCallCtx, auth_ctx->sespake_params.auth_curve, temp_point2, auth_ctx->sespake_params.auth_order_length, u2);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "MakeRdrPointFromElliptic error: 0x%x"), err));
	goto done;
    }

    memcpy(ctx->sespake_ctx.u1.x, u1->x, (size_t)auth_ctx->sespake_params.auth_order_length);
    memcpy(ctx->sespake_ctx.u1.y, u1->y, (size_t)auth_ctx->sespake_params.auth_order_length);
    memcpy(ctx->sespake_ctx.u2.x, u2->x, (size_t)auth_ctx->sespake_params.auth_order_length);
    memcpy(ctx->sespake_ctx.u2.y, u2->y, (size_t)auth_ctx->sespake_params.auth_order_length);
done:
    DestroyEllipticPoint(pCallCtx, Qbetta);
    DestroyEllipticPoint(pCallCtx, Q_B);
    DestroyEllipticPoint(pCallCtx, temp_point1);
    DestroyEllipticPoint(pCallCtx, temp_point2);
    return err;
}

static DWORD sespake_second_step(TEmulContext * ctx, TRdrFkcTrID transaction_id, TAuthParams * auth_ctx, BYTE * hmac_in, BYTE * hmac_out)
{
    DWORD err;
    BYTE tmp_hmac[RDR_FKC_ORDER_SIZE_256];

    if (!ctx || !hmac_in || !hmac_out)
	return (DWORD)NTE_FAIL;

    // если не совпадают trid, возвращаем ошибку
    if (ctx->sespake_ctx.trid != transaction_id)
	return (DWORD)CPR_ERR_TRANSACTION;

    err = ComputeStep2HMAC(ctx, 0x01, auth_ctx->sespake_params.ind, auth_ctx->sespake_params.salt, auth_ctx->sespake_params.auth_order_length, tmp_hmac);
    if (err)
	return err;

#ifdef PRINT_SECRET_VALUES
    printRdrArray(_T("HMACa in"), hmac_in, RDR_FKC_ORDER_SIZE_256);
    printRdrArray(_T("HMACa card"), tmp_hmac, RDR_FKC_ORDER_SIZE_256);
#endif //PRINT_SECRET_VALUES

    if (memcmp(tmp_hmac, hmac_in, RDR_FKC_ORDER_SIZE_256) != 0)
	return (DWORD)SCARD_W_WRONG_CHV;

    err = ComputeStep2HMAC(ctx, 0x02, auth_ctx->sespake_params.ind, auth_ctx->sespake_params.salt, auth_ctx->sespake_params.auth_order_length, tmp_hmac);
    if (err)
	return err;

#ifdef PRINT_SECRET_VALUES
    printRdrArray(_T("HMACb card"), tmp_hmac, RDR_FKC_ORDER_SIZE_256);
#endif //PRINT_SECRET_VALUES

    if (ctx->sm_ctx.hMasterKey) {
	CryptDestroyKey(ctx->sm_ctx.hMasterKey);
	ctx->sm_ctx.hMasterKey = 0;
    }
    //возвращаем HMACb
    memcpy(hmac_out, tmp_hmac, RDR_FKC_ORDER_SIZE_256);
    return 0;
}

DWORD emul_sespake_auth_challenge_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD err = (DWORD)0;
    TContainerConstContext const_ctx;
    TCommonChangeableContext chngctx;
    TReaderSespakeChallengeClass challenge_class;
    TRdrFkcTrID transaction_id;
    DWORD in_start = PCSC_DATA_NUM;
    BOOL isRoot = ((apdu[PCSC_P1_NUM] & SESPAKE_P1_PLACE_MASK) == SESPAKE_P1_ROOT);
    BOOL isPuk = ((apdu[PCSC_P1_NUM] & SESPAKE_P1_PLACE_MASK) == SESPAKE_P1_PUK);
    BOOL isCont = ((apdu[PCSC_P1_NUM] & SESPAKE_P1_PLACE_MASK) == SESPAKE_P1_CONT);
    TAuthParams * auth_ctx = NULL;

    memset(&const_ctx, 0, sizeof(TContainerConstContext));

    if ((apdu[PCSC_P1_NUM] & SESPAKE_P1_STEP_ID_MASK) == SESPAKE_P1_STEP_ID_1)
	challenge_class = TRECc_first;
    else if ((apdu[PCSC_P1_NUM] & SESPAKE_P1_STEP_ID_MASK) == SESPAKE_P1_STEP_ID_2)
	challenge_class = TRECc_second;
    else {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "apdu[PCSC_P1_NUM] is wrong in emul_sespake_auth_challenge_2012")));
	return (DWORD)ERROR_INVALID_PARAMETER;
    }

    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    memcpy(&transaction_id, apdu + in_start, sizeof(TRdrFkcTrID));
    in_start += sizeof(TRdrFkcTrID);

    if (isRoot) {
	err = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
	if (err)
	    goto done;
	auth_ctx = &(chngctx.root_params);
    }
    else if (isPuk) {
	err = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
	if (err)
	    goto done;
	auth_ctx = &(chngctx.puk_params);
    }
    else if (isCont) {
	err = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
	if (err)
	    goto done;
	auth_ctx = &(const_ctx.auth_params);
    }
    else {
	err = (DWORD)NTE_NOT_SUPPORTED;
	goto done;
    }

    if (challenge_class == TRECc_first) {
	TRdrFkcPoint u1;
	TRdrFkcPoint u2;

	BOOL is_new_transaction = (apdu[PCSC_P2_NUM] & 0x01) ? TRUE : FALSE;

	memcpy(u1.x, apdu + (size_t)in_start, (size_t)auth_ctx->sespake_params.auth_order_length);
	in_start += auth_ctx->sespake_params.auth_order_length;
	memcpy(u1.y, apdu + (size_t)in_start, (size_t)auth_ctx->sespake_params.auth_order_length);

	// уменьшим счетчики ошибок
	if (!auth_ctx->sespake_params.counters.c_sespake) {
	    err = (DWORD)CPR_ERR_OPLIMIT;
	    goto done;
	}
	if (scard_blocked(auth_ctx, ctx->common_context->auth_type)) {
	    err = (DWORD)SCARD_W_CHV_BLOCKED;
	    goto done;
	}
	auth_ctx->sespake_params.counters.c_fls--;
	auth_ctx->sespake_params.counters.c_seqfls--;
	auth_ctx->sespake_params.counters.c_sespake--;

	err = sespake_first_step(pCallCtx, ctx, auth_ctx, is_new_transaction, transaction_id, &u1, &u2);
	if (err) {
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "sespake_first_step error: 0x%x"), err));
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "AuthAlg: 0x%x"), auth_ctx->sespake_params.AuthAlgNum ));
	    dbprint_fkc_point(&u1);
	    dbprint_fkc_point(&u2);
	    DestroySM(&(ctx->sm_ctx));
	    ctx->current_auth_type = 0;
	    goto done;
	}

	memcpy(apdu_out, u2.x, (size_t)auth_ctx->sespake_params.auth_order_length);
	memcpy(apdu_out + (size_t)auth_ctx->sespake_params.auth_order_length, u2.y, (size_t)auth_ctx->sespake_params.auth_order_length);
	*apdu_out_len = 2 * auth_ctx->sespake_params.auth_order_length;
    }
    else {
	BYTE hmac_in[RDR_FKC_ORDER_SIZE_256];
	BYTE hmac_out[RDR_FKC_ORDER_SIZE_256];

	memcpy(hmac_in, apdu + in_start, RDR_FKC_ORDER_SIZE_256);
	in_start += RDR_FKC_RNDM_SIZE_512;

	err = sespake_second_step(ctx, transaction_id, auth_ctx, hmac_in, hmac_out);
	if (err) {
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "sespake_second_step error: 0x%x"), err));
	    apdu_out[0] = 0x03; // заглушка
	    DestroySM(&(ctx->sm_ctx));
	    ctx->current_auth_type = 0;
	    goto done;
	}

	// все проверки прошли успешно
	// вернем счетчику c5 стартовое значение, а c4 увеличим на 1
	auth_ctx->sespake_params.counters.c_fls++;
	auth_ctx->sespake_params.counters.c_seqfls = C_SEQ_FALSE;
	if (isRoot) ctx->current_auth_type = AUTH_TYPE_TYPE_ROOT | AUTH_TYPE_AUTH_SESPAKE;
	else if (isPuk) ctx->current_auth_type = AUTH_TYPE_TYPE_PUK | AUTH_TYPE_AUTH_SESPAKE;
	else if (isCont) ctx->current_auth_type = AUTH_TYPE_TYPE_CONT | AUTH_TYPE_AUTH_SESPAKE;
	// вернем провайдеру HMACb
	memcpy(apdu_out, hmac_out, RDR_FKC_ORDER_SIZE_256);
	*apdu_out_len = RDR_FKC_ORDER_SIZE_256 + 1;
    }
done:
    if (isRoot || isPuk) {
	fkchdimg_common_infofile_write(ctx->common_context, &chngctx);
	DestroyChangeContext(pCallCtx, &chngctx);
	if ((challenge_class == TRECc_second) && chngctx.auth_type_flags.resetsCounters) {
	    if ((GET_AUTH_POSITION(ctx->current_auth_type) == AUTH_TYPE_TYPE_PUK) && chngctx.auth_type_flags.root) {
		err = clear_tries_root(ctx, (DWORD)AUTH_TYPE_TYPE_ROOT | AUTH_TYPE_AUTH_SESPAKE);
		if (err) {
		    DbTrace(DB_ERROR, (FTEXT(db_ctx, "clear_tries_root error: 0x%x"), err));
		    return err;
		}
	    }
	    if (((GET_AUTH_POSITION(ctx->current_auth_type) == AUTH_TYPE_TYPE_PUK) ||
		((GET_AUTH_POSITION(ctx->current_auth_type) == AUTH_TYPE_TYPE_ROOT) && chngctx.auth_type_flags.pukRoot))
		&& chngctx.auth_type_flags.cont) {
		TCHAR name[256];
		DWORD directory_end;
		TSupFileType type;
		err = folder_enum_open(ctx);
		if (err) return err;
		directory_end = support_nextent(ctx->enum_info, name, &type);
		while (!directory_end) {
		    if (valid_name(type)) {
			err = clear_tries_cont(ctx, name, (DWORD)AUTH_TYPE_TYPE_CONT | AUTH_TYPE_AUTH_SESPAKE);
			if (err) {
			    DbTrace(DB_ERROR, (FTEXT(db_ctx, "clear_tries_cont error: 0x%x"), err));
			    return err;
			}
		    }
		    directory_end = support_nextent(ctx->enum_info, name, &type);
		}
	    }
	}
    }
    else if (isCont) {
	fkchdimg_infofile_write(ctx->common_context, ctx->folder, &const_ctx);
	DestroyConstContext(pCallCtx, &const_ctx);
    }
    return err;
}

static BOOL check_dfkc(uint32_t * dfkc, uint32_t * q, DWORD length)
{
    uint32_t key_low_bound[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)] = { 0 };
    uint32_t q_minus_1[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)] = { 0 };
    if (length > RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t))
	return FALSE;
    nintassign(key_low_bound, 1, length * sizeof(uint16_t));
    nsub(q_minus_1, q, key_low_bound, length * sizeof(uint16_t));
    if ((ncmp(dfkc, key_low_bound, length * sizeof(uint16_t)) != 1) || (ncmp(dfkc, q_minus_1, length * sizeof(uint16_t)) != -1)) {
	return FALSE;
    }
    return TRUE;
}

DWORD emul_new_key_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD err = ERROR_SUCCESS;
    HCRYPTPROV hProv = 0;
    TContainerConstContext const_ctx;
    TCommonChangeableContext chngctx;
    TRdrFkcPoint Qfkc;
    LPELLIPTIC_POINT Qfkc_el;
    uint32_t naked_key[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)];
    size_t off = PCSC_DATA_NUM;
    BYTE group_id;
    DWORD alg_id;
    TSignParams * sign_params;
    size_t offset = 0;
    BYTE key_num;
    BYTE key_type;
    BOOL oid_dh = FALSE;
    BOOL is_old = FALSE;
    BOOL is_able_dh = FALSE;
    size_t outLen = 0;
    BOOL is_force_protection = FALSE;

    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    memset(&const_ctx, 0, sizeof(TContainerConstContext));
    err = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "fkchdimg_common_infofile_read error: 0x%x"), err));
	goto done;
    }
    // данная команда не может выполняться без аутентификации в контейнере
    if (chngctx.auth_type_flags.cont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_CONT)) {
	err = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
	goto done;
    }
    else if (chngctx.auth_type_flags.rootCont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT)) {
	err = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	goto done;
    }
    // разберем структуру с признаком ДХ и номером параметров кривой
    if (apdu[off] != 0x86) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    off++;
    off++;
    if (apdu[off++] != 0x20 || apdu[off++] != 0x01) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    key_type = apdu[off++];
    if (apdu[off++] != 0x21 || apdu[off++] != 0x01) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    group_id = apdu[off++];
    if (apdu[off++] != 0x22 || apdu[off++] != 0x01) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    is_old = (apdu[off++] ? TRUE : FALSE);
    if (apdu[off++] != 0x23 || apdu[off++] != sizeof(alg_id)) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    memcpy(&alg_id, &apdu[off], sizeof(alg_id));
    off += sizeof(alg_id);
    if (apdu[off++] != 0x24 || apdu[off++] != 0x01) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    oid_dh = (apdu[off++] ? TRUE : FALSE);
    if (apdu[off++] != 0x25 || apdu[off++] != 0x01) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    is_able_dh = (apdu[off++] ? TRUE : FALSE);
    if (apdu[off++] != 0x28 || apdu[off++] != 0x01) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    is_force_protection = ((apdu[off++] == 1) ? TRUE : FALSE);

    err = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "get_const_params error: 0x%x"), err));
	goto done;
    }

    if (!ctx->common_context->abilityInitKeys) {
	err = (DWORD)SCARD_W_CANCELLED_BY_USER;
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "ctx->common_context->abilityInitKeys == 0 ")));
	goto done;
    }

    if (!const_ctx.sign_params[0].sparams.AlgNum)
	key_num = 0;
    else if (!const_ctx.sign_params[1].sparams.AlgNum)
	key_num = 1;
    else {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "dirty fkcinfo.json error!")));
	err = (DWORD)NTE_FAIL;
	goto done;
    }
    sign_params = &(const_ctx.sign_params[key_num].sparams);
    const_ctx.sign_params[key_num].KeyType = key_type;
    const_ctx.sign_params[key_num].isRsaProvider = IS_RSA_FALSE;
    const_ctx.sign_params[key_num].isAbleDH = is_able_dh;
    const_ctx.sign_params[key_num].isForceProtection = is_force_protection;
    const_ctx.sign_params[key_num].AlgId = alg_id;
    sign_params->isOldGost = is_old;
    sign_params->AlgNum = group_id;
    sign_params->isOidDH = oid_dh;
    sign_params->secret_key_length = GetKeyLengthByParamsetNum(group_id);
    if (!sign_params->secret_key_length) {
	err = (DWORD)NTE_FAIL;
	goto done;
    }
    sign_params->curve = CreateEllipticCurveByParamsetNum(pCallCtx, group_id);
    if (!sign_params->curve) {
	err = (DWORD)NTE_FAIL;
	goto done;
    }

    if (!AcquireProviderContextStable(&hProv)) {
	err = GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptAcquireContext error: 0x%x"), err));
	goto done;
    }
    do {
	// создаем случайный ключ (mod q)
	if (!CryptGenRandom(hProv, sign_params->secret_key_length, (BYTE*)naked_key)) {
	    err = GetLastError();
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptGenRandom error: 0x%x"), err));
	    goto done;
	}
	if (!ModRed(pCallCtx, naked_key, (uint32_t*)sign_params->curve->q, sign_params->secret_key_length / (uint32_t)sizeof(uint32_t))) {
	    err = (DWORD)NTE_FAIL;
	    goto done;
	}
    }
    // проверяем 1<duser<q-1
    while (!check_dfkc(naked_key, (uint32_t*)sign_params->curve->q, sign_params->secret_key_length / (DWORD)sizeof(uint32_t)));

    memcpy(sign_params->dfkc, naked_key, (size_t)sign_params->secret_key_length);

    // Quser = duser * P
    Qfkc_el = ECPointMult(pCallCtx, sign_params->curve, sign_params->curve->pPoint, sign_params->dfkc, sign_params->secret_key_length);
    if (!Qfkc_el) {
	err = (DWORD)NTE_FAIL;
	goto done;
    }
    sign_params->Qfkc = Qfkc_el;
    err = MakeRdrPointFromElliptic(pCallCtx, sign_params->curve, Qfkc_el, sign_params->secret_key_length, &Qfkc);
    if (err) {
	DestroyEllipticPoint(pCallCtx, Qfkc_el);
	goto done;
    }

    err = fkchdimg_infofile_write(ctx->common_context, ctx->folder, &const_ctx);
    if (err != ERROR_SUCCESS)
	goto done;

    
    // возвращаем Quser
    outLen = (size_t)sign_params->secret_key_length;
    outLen += ((outLen % sizeof(uint64_t)) ? sizeof(uint64_t) - (outLen % sizeof(uint64_t)) : 0);
    memcpy(apdu_out + offset + (size_t)(outLen - sign_params->secret_key_length), Qfkc.x, (size_t)sign_params->secret_key_length);
    offset += outLen;
    memcpy(apdu_out + offset + (size_t)(outLen - sign_params->secret_key_length), Qfkc.y, (size_t)sign_params->secret_key_length);
    offset += outLen;
    apdu_out[offset++] = key_num;
    *apdu_out_len = (DWORD)offset;

done:
    DestroyConstContext(pCallCtx, &const_ctx);
    DestroyChangeContext(pCallCtx, &chngctx);
    if (hProv) CryptReleaseContext(hProv, 0);
    return err;
}

DWORD emul_new_key_rsa(pCP_CALL_CTX pCallCtx, TEmulContext *ctx, const BYTE *apdu, BYTE *apdu_out,
    DWORD *apdu_out_len)
{
    DWORD err = ERROR_SUCCESS;
    TContainerConstContext const_ctx;
    TCommonChangeableContext chngctx;
    size_t off = PCSC_DATA_NUM;
    TSignParamsRSA *sign_params = NULL;
    TRsaKey key = { FALSE };
    size_t offset = 0;
    BOOL is_able_dh = FALSE;
    BOOL is_force_protection = FALSE;
    BYTE key_num = 0;
    BYTE key_type = 0;
    BYTE key_len = 0;
    DWORD alg_id = 0;
    long public_exponent = 0;

    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    memset(&const_ctx, 0, sizeof(TContainerConstContext));
    err = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "fkchdimg_common_infofile_read error: 0x%x"), err));
	goto done;
    }
    // данная команда не может выполняться без аутентификации в контейнере
    if (chngctx.auth_type_flags.cont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_CONT)) {
	err = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
	goto done;
    }
    else if (chngctx.auth_type_flags.rootCont && (GET_AUTH_POSITION(ctx->current_auth_type)
	!= AUTH_TYPE_TYPE_ROOT)) {
	err = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	goto done;
    }
    // разберем структуру с признаком ДХ и номером параметров кривой
    if (apdu[off] != 0x86) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    off++;
    off++;
    if (apdu[off++] != 0x30 || apdu[off++] != 0x01) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    key_type = apdu[off++];
    if (apdu[off++] != 0x21 || apdu[off++] != 0x01) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    key_len = apdu[off++];
    if (apdu[off++] != 0x22 || apdu[off++] != sizeof(public_exponent)) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    memcpy(&public_exponent, &apdu[off], sizeof(public_exponent));
    off += sizeof(public_exponent);
    if (apdu[off++] != 0x23 || apdu[off++] != sizeof(alg_id)) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    memcpy(&alg_id, &apdu[off], sizeof(alg_id));
    off += sizeof(alg_id);
    if (apdu[off++] != 0x25 || apdu[off++] != 0x01) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    is_able_dh = (apdu[off++] ? TRUE : FALSE);
    if (apdu[off++] != 0x28 || apdu[off++] != 0x01) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    is_force_protection = ((apdu[off++] == 1) ? TRUE : FALSE);

    err = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "get_const_params error: 0x%x"), err));
	goto done;
    }

    if (!ctx->common_context->abilityInitKeys) {
	err = (DWORD)SCARD_W_CANCELLED_BY_USER;
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "ctx->common_context->abilityInitKeys == 0 ")));
	goto done;
    }

    if (!const_ctx.sign_params[0].sparamsRSA.KeyLength)
	key_num = 0;
    else if (!const_ctx.sign_params[1].sparamsRSA.KeyLength)
	key_num = 1;
    else {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "dirty fkcinfo.json error!")));
	err = (DWORD)NTE_FAIL;
	goto done;
    }
    sign_params = &(const_ctx.sign_params[key_num].sparamsRSA);
    const_ctx.sign_params[key_num].KeyType = key_type;
    const_ctx.sign_params[key_num].isRsaProvider = IS_RSA_TRUE;
    const_ctx.sign_params[key_num].isAbleDH = is_able_dh;
    const_ctx.sign_params[key_num].isForceProtection = is_force_protection;
    const_ctx.sign_params[key_num].AlgId = alg_id;
    sign_params->KeyLength = key_len;
    sign_params->RsaKeyBlob.length = MAX_RSA_KEY_BLOB_LENGTH;

    if (rsa_make_key(key_len, public_exponent, &key) != CRYPT_OK) {
	err = (DWORD)NTE_FAIL;
	goto done;
    }
    if (rsa_export(sign_params->RsaKeyBlob.data, &sign_params->RsaKeyBlob.length, PK_PRIVATE, &key) != CRYPT_OK) {
	err = (DWORD)NTE_FAIL;
	goto done;
    }
    err = fkchdimg_infofile_write(ctx->common_context, ctx->folder, &const_ctx);
    if (err == ERROR_SUCCESS) {
	// возвращаем открытый ключ Rsa в виде blob'а
	TRSAKeyBlob RsaPubKeyBlob = { MAX_RSA_KEY_BLOB_LENGTH, { 0 } };
	if (rsa_export(RsaPubKeyBlob.data, &RsaPubKeyBlob.length, PK_PUBLIC, &key) != CRYPT_OK) {
	    err = (DWORD)NTE_FAIL;
	    goto done;
	}
	memcpy(apdu_out + offset, (const void *)&RsaPubKeyBlob.length, sizeof(RsaPubKeyBlob.length));
	offset += sizeof(RsaPubKeyBlob.length);
	memcpy(apdu_out + offset, (const void *)RsaPubKeyBlob.data, RsaPubKeyBlob.length);
	offset += (size_t)RsaPubKeyBlob.length;
	apdu_out[offset++] = key_num;
	*apdu_out_len = (DWORD)offset;
    }
done:
    rsa_free(&key);
    DestroyConstContext(pCallCtx, &const_ctx);
    DestroyChangeContext(pCallCtx, &chngctx);
    return err;
}

DWORD emul_key_set_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD err = ERROR_SUCCESS;
    TContainerConstContext const_ctx;
    TCommonChangeableContext chngctx;
    LPELLIPTIC_POINT Qfkc_el;
    TSignParams * sign_params;
    BYTE key_num;

    UNUSED(apdu_out);
    UNUSED(apdu_out_len);

    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    memset(&const_ctx, 0, sizeof(TContainerConstContext));
    err = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (err)
	goto done;
    // операция может быть выполнена только после аутентификации
    if (chngctx.auth_type_flags.cont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_CONT)) {
	err = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
	goto done;
    }
    else if (chngctx.auth_type_flags.rootCont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT)) {
	err = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	goto done;
    }
    if (apdu[PCSC_DATA_NUM] != 0x31) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	goto done;
    }
    err = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
    if (err)
	goto done;

    if (!ctx->common_context->abilityWriteKeys) {
	err = (DWORD)SCARD_W_CANCELLED_BY_USER;
	goto done;
    }

    if ((apdu[PCSC_P2_NUM] & CHANGE_REF_DATA_PRIV_KEY_P2_2012_SECOND) == 0) {
	size_t off = PCSC_DATA_NUM + 1;
	BYTE group_id;
	DWORD alg_id;
	BOOL oid_dh = FALSE;
	BOOL is_old = FALSE;
	BOOL is_able_dh = FALSE;
	BYTE key_type;
	BOOL is_force_protection;

	if (!const_ctx.sign_params[0].sparams.AlgNum)
	    key_num = 0;
	else if (!const_ctx.sign_params[1].sparams.AlgNum)
	    key_num = 1;
	else {
	    err = (DWORD)NTE_FAIL;
	    goto done;
	}
	sign_params = &(const_ctx.sign_params[key_num].sparams);
	const_ctx.sign_params[key_num].isRsaProvider = IS_RSA_FALSE;
	sign_params->secret_key_length = apdu[off++];
	memcpy((BYTE*)sign_params->dfkc, apdu + off, sign_params->secret_key_length);
	off += sign_params->secret_key_length;

	// разберем структуру с признаком ДХ и номером параметров кривой
	if (apdu[off] != 0x86 || apdu[off + 1] != 3) {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	off += 2;
	if (apdu[off++] != 0x20 || apdu[off++] != 0x01) {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	key_type = apdu[off++];
	if (apdu[off++] != 0x21 || apdu[off++] != 0x01) {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	group_id = apdu[off++];
	if (apdu[off++] != 0x22 || apdu[off++] != 0x01) {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	is_old = (apdu[off++] ? TRUE : FALSE);
	if (apdu[off++] != 0x23 || apdu[off++] != sizeof(alg_id)) {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	memcpy(&alg_id, &apdu[off], sizeof(alg_id));
	off += sizeof(alg_id);
	if (apdu[off++] != 0x24 || apdu[off++] != 0x01) {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	oid_dh = (apdu[off++] ? TRUE : FALSE);
	if (apdu[off++] != 0x25 || apdu[off++] != 0x01) {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	is_able_dh = (apdu[off++] ? TRUE : FALSE);
	if (apdu[off++] != 0x28 || apdu[off++] != 0x01) {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	is_force_protection = ((apdu[off++] == 1) ? TRUE : FALSE);

	const_ctx.sign_params[key_num].KeyType = key_type;
	const_ctx.sign_params[key_num].AlgId = alg_id;
	const_ctx.sign_params[key_num].isAbleDH = is_able_dh;
	const_ctx.sign_params[key_num].isForceProtection = is_force_protection;
	sign_params->isOldGost = is_old;
	sign_params->AlgNum = group_id;
	sign_params->isOidDH = oid_dh;
	sign_params->secret_key_length = GetKeyLengthByParamsetNum(group_id);
	if (!sign_params->secret_key_length) {
	    err = (DWORD)NTE_FAIL;
	    goto done;
	}
	sign_params->curve = CreateEllipticCurveByParamsetNum(pCallCtx, group_id);
	if (!sign_params->curve) {
	    err = (DWORD)NTE_FAIL;
	    goto done;
	}
	sign_params->Qfkc = NULL;

	err = fkchdimg_infofile_write(ctx->common_context, ctx->folder, &const_ctx);
	if (err != ERROR_SUCCESS)
	    goto done;
    }
    else {
	uint32_t mask[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)];
	DWORD j;
	size_t offset = 0;

	if (const_ctx.sign_params[0].sparams.AlgNum == 0 && const_ctx.sign_params[1].sparams.AlgNum == 0) {
	    err = (DWORD)NTE_FAIL;
	    goto done;
	}
	else if (const_ctx.sign_params[1].sparams.AlgNum)
	    key_num = 1;
	else
	    key_num = 0;
	sign_params = &(const_ctx.sign_params[key_num].sparams);
	if (sign_params->secret_key_length > apdu[PCSC_DATA_NUM + 1]) {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	memcpy((BYTE*)mask, apdu + PCSC_DATA_NUM + 2, sign_params->secret_key_length);
	for (j = 0; j < sign_params->secret_key_length / sizeof(uint32_t); j++) sign_params->dfkc[j] -= mask[j];

	// проверим 1 < dfkc < q-1
	if (!check_dfkc(sign_params->dfkc, (uint32_t*)sign_params->curve->q, sign_params->secret_key_length / sizeof(uint32_t))) {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}

	//Quser = dfkc * P
	Qfkc_el = ECPointMult(pCallCtx, sign_params->curve, sign_params->curve->pPoint, sign_params->dfkc, sign_params->secret_key_length);
	if (!Qfkc_el) {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
	if (sign_params->Qfkc) DestroyEllipticPoint(pCallCtx, sign_params->Qfkc);
	sign_params->Qfkc = Qfkc_el;
	// TODO: установить признак ДХ (bAbleDH)

	err = fkchdimg_infofile_write(ctx->common_context, ctx->folder, &const_ctx);
	if (err != ERROR_SUCCESS)
	    goto done;

	apdu_out[offset++] = key_num;
	*apdu_out_len = (DWORD)offset;
    }
done:
    DestroyConstContext(pCallCtx, &const_ctx);
    DestroyChangeContext(pCallCtx, &chngctx);
    return err;
}

static BOOL ask_user_to_confirm(TCHAR* data)
{
    BOOL is_confirmed = FALSE;
#ifdef DEBUG
    TCHAR c;
    _tprintf(_TEXT("%s"), data);
ask_user:
    _tprintf(_TEXT("\nprint 'y' to sign following document or 'n' to decline singing\n"));
    switch (c = _gettchar()) {
    case 'y':
	_tprintf(_TEXT("confirmed\n\n"));
	is_confirmed = TRUE;
	break;
    case 'n':
	_tprintf(_TEXT("declined\n\n"));
	is_confirmed = FALSE;
	break;
    default:
	_tprintf(_TEXT("incorrect_input\n\n"));
	if (c != '\n')
	    c = _gettchar();
	goto ask_user;
    }
    _gettchar();
#else // DEBUG
    UNUSED(data);
    is_confirmed = TRUE;
#endif //DEBUG
    return is_confirmed;
}

static DWORD check_hash(const BYTE *hash, DWORD hash_len, THashQueueContext ctx)
{
    DWORD err = 0;
    size_t i;
    THashContext *hash_ctx = 0;
    BOOL hash_exists = FALSE, is_correct_hash;

    if (!ctx.len) {
	err = (DWORD)ERROR_INVALID_PARAMETER;
	return err;
    }
    for (i = 0; i < ctx.len; i++) {
	hash_ctx = &(ctx.hash[(ctx.begin + i) % MAX_HASH_NUM]);
	if (hash_ctx->status != HASH_CTX_STATUS_VALUE) {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    return err;
	}
	if (memcmp(hash_ctx->value, hash, (size_t)hash_len) == 0) {
	    hash_exists = TRUE;
	    break;
	}
    }
    if (!hash_exists) {
	err = (DWORD)SCARD_W_SECURITY_VIOLATION;
	return err;
    }
    is_correct_hash = ask_user_to_confirm(hash_ctx->data);
    if (!is_correct_hash) {
	err = (DWORD)SCARD_W_CANCELLED_BY_USER;
	return err;
    }
    return (DWORD)ERROR_SUCCESS;
}

/*
* Вычисление подписи (s,r) по формулам:
* r = k*P (mod q)
* s = (r*d + k*e) (mod q)
*/
static DWORD signature_simple_gost(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, TContainerConstContext * const_ctx, TSignParams * sign_params, BYTE * hash, BYTE * signature, DWORD * signature_length)
{
    DWORD err = 0;
    LPELLIPTIC_POINT C = NULL;
    uint32_t k[RDR_FKC_HASH_VALUE_SIZE_512 / sizeof(uint32_t)];
    uint32_t r[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)];
    uint32_t rd[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)];
    uint32_t ke[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)];
    uint32_t S[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)];
    uint32_t * e = (uint32_t *)(void *)hash;
    uint32_t n_dw;

    if (!ctx || !sign_params || !hash || !signature || !signature_length || *signature_length < 2 * sign_params->secret_key_length)
	return (DWORD)ERROR_BAD_ARGUMENTS;

    n_dw = sign_params->secret_key_length / (uint32_t)sizeof(uint32_t);

    // e:= hash mod q
    ModRed(pCallCtx, e, (uint32_t*)sign_params->curve->q, n_dw);

    // если e==0, то e:=1
    if (n_is_zero(e, sign_params->secret_key_length / 2)) {
	nintassign(e, 1, sign_params->secret_key_length / 2);
    }
    do {
	do {
	    fkchdimg_infofile_write(ctx->common_context, ctx->folder, const_ctx);

	    // генерируем k
	    err = GenRandomNumberLessThenMod(n_dw, k, (uint32_t*)sign_params->curve->q);
	    if (err)
		return err;
	    /* запомнили для слабого алгоритма */
	    dwle2be(ctx->weak_sign.k, k, n_dw);
	    // вычисляем С = kP
	    C = ECPointMult(pCallCtx, sign_params->curve, sign_params->curve->pPoint, k, sign_params->secret_key_length);
	    if (!C)
		return (DWORD)NTE_FAIL;

	    memcpy(r, C->x, (size_t)sign_params->secret_key_length);
	    ModRed(pCallCtx, r, (uint32_t*)sign_params->curve->q, n_dw);

	    DestroyEllipticPoint(pCallCtx, C);

	    // если r оказалось нулем, генерируем К заново
	} while (n_is_zero(r, sign_params->secret_key_length / 2));

	// считаем S = rd + ke (mod q)
	if (!mmul(pCallCtx, rd, r, sign_params->dfkc, (uint32_t*)sign_params->curve->q, sign_params->secret_key_length / 2)) {
	    return (DWORD)NTE_FAIL;
	}
	if (!mmul(pCallCtx, ke, k, e, (uint32_t*)sign_params->curve->q, sign_params->secret_key_length / 2)) {
	    return (DWORD)NTE_FAIL;
	}
	if (!AddModP_32bit(S, rd, ke, (uint32_t*)sign_params->curve->q, n_dw)) {
	    return (DWORD)NTE_FAIL;
	}
	// если S оказалось нулем, генерируем К заново
    } while (n_is_zero(S, sign_params->secret_key_length / 2));

    // возвращаем r|S
    dwle2be(signature, r, n_dw);
    dwle2be(signature + (size_t)sign_params->secret_key_length, S, n_dw);
    *signature_length = 2 * sign_params->secret_key_length;
    return 0;
}

/*
* Вычисление подписи(s, r_) по формулам :
*r_ = k*P (mod q)
* s = k **(-1) * (e + r*d) (mod q)
*/
static DWORD signature_simple_ecdsa(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, TContainerConstContext * const_ctx,
    TSignParams * sign_params, BYTE * hash, DWORD hash_length, BYTE * signature, DWORD * signature_length)
{
    DWORD err = 0;
    LPELLIPTIC_POINT C = NULL;
    uint32_t k[RDR_FKC_HASH_VALUE_SIZE_512 / sizeof(uint32_t)];
    uint32_t r[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)];
    uint32_t rd[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)];
    uint32_t k_inv[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)];
    uint32_t rd_e[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)];
    uint32_t S[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)];
    uint64_t * pk = (uint64_t *)(void*)k;
    uint64_t * pk_inv = (uint64_t *)(void*)k_inv;
    uint32_t * e = (uint32_t *)(void*)hash;
    uint32_t n_qw, n_dw;
    
    if (!ctx || !sign_params || !hash || !signature || !signature_length || *signature_length < 2 * sign_params->secret_key_length)
	return (DWORD)ERROR_BAD_ARGUMENTS;
    
    n_dw = sign_params->secret_key_length / (uint32_t)sizeof(uint32_t);
    n_qw = sign_params->secret_key_length / (uint32_t)sizeof(uint64_t);
    if ((sign_params->secret_key_length % (uint32_t)sizeof(uint64_t)))
	n_qw++;

    // e:= hash mod q
    ModRed(pCallCtx, e, (uint32_t*)sign_params->curve->q, hash_length / sizeof(uint32_t));

    // если e==0, то e:=1
    if (n_is_zero(e, sign_params->secret_key_length / 2)) {
	nintassign(e, 1, sign_params->secret_key_length / 2);
    }

    do {
	do {
	    fkchdimg_infofile_write(ctx->common_context, ctx->folder, const_ctx);

	    // генерируем k
	    err = GenRandomNumberLessThenMod(n_dw, k, (uint32_t*)sign_params->curve->q);
	    if (err)
		return err;

	    // вычисляем С = kP
	    C = ECPointMult(pCallCtx, sign_params->curve, sign_params->curve->pPoint, k, sign_params->secret_key_length);
	    if (!C)
		return (DWORD)NTE_FAIL;

	    memcpy(r, C->x, (size_t)sign_params->secret_key_length);
	    ModRed(pCallCtx, r, (uint32_t*)sign_params->curve->q, n_dw);

	    DestroyEllipticPoint(pCallCtx, C);

	    // если r оказалось нулем, генерируем К заново
	} while (n_is_zero(r, sign_params->secret_key_length / 2));

	// считаем S = k**(-1) * (rd + e) (mod q)
	if (!EuclidInversModP_64(pCallCtx, pk_inv, (const uint64_t *)pk, sign_params->curve->q, n_qw))
	    return (DWORD)NTE_FAIL;

	if (!mmul(pCallCtx, rd, r, sign_params->dfkc, (uint32_t*)sign_params->curve->q, sign_params->secret_key_length / 2)) {
	    return (DWORD)NTE_FAIL;
	}
	if (!AddModP_32bit(rd_e, rd, e, (uint32_t*)sign_params->curve->q, n_dw)) {
	    return (DWORD)NTE_FAIL;
	}
	if (!mmul(pCallCtx, S, k_inv, rd_e, (uint32_t*)sign_params->curve->q, sign_params->secret_key_length / 2)) {
	    return (DWORD)NTE_FAIL;
	}
	// если S оказалось нулем, генерируем К заново
    } while (n_is_zero(S, sign_params->secret_key_length / 2));

    // возвращаем r|S
    dwle2be(signature, r, n_dw);
    dwle2be(signature + (size_t)sign_params->secret_key_length, S, n_dw);
    *signature_length = 2 * sign_params->secret_key_length;
    return 0;
}

DWORD emul_exptmod_rsa(pCP_CALL_CTX pCallCtx, TEmulContext *ctx, const BYTE *apdu, BYTE *apdu_out,
    DWORD *apdu_out_len)
{
    DWORD err = ERROR_SUCCESS;
    TContainerConstContext const_ctx;
    TCommonChangeableContext chngctx;
    BYTE in_data[MAX_RSA_MOD_LENGTH];
    BYTE out_data[MAX_RSA_MOD_LENGTH];
    unsigned long data_length = MAX_RSA_MOD_LENGTH;
    BYTE key_type = 0, key_num = 0;
    BOOL is_decryption = FALSE;
    TSignParamsRSA *sign_params;
    size_t offset = PCSC_DATA_NUM;
    TRsaKey key = { FALSE };

    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    memset(&const_ctx, 0, sizeof(TContainerConstContext));

    err = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (err)
	goto done;
    // не может выполняться без SM
    if (chngctx.auth_type_flags.cont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_CONT)) {
	err = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
	goto done;
    }
    else if (chngctx.auth_type_flags.rootCont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT)) {
	err = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	goto done;
    }
    if (ctx->folder == NULL && ctx->common_context->uni_flags.folders) {
	err = (DWORD)CPR_ERR_RDR_NEED_OPEN_FOLDER;
	goto done;
    }
    err = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
    if (err)
	goto done;

    key_type = apdu[offset++];
    key_num = apdu[offset++];
    if (ctx->common_context->fkc_flags.cspInterface) {
	if (const_ctx.sign_params[0].KeyType == key_type)
	    ctx->weak_sign.key_num = 0;
	else if (const_ctx.sign_params[1].KeyType == key_type)
	    ctx->weak_sign.key_num = 1;
	else {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
    }
    else
	ctx->weak_sign.key_num = key_num;

    sign_params = &(const_ctx.sign_params[ctx->weak_sign.key_num].sparamsRSA);
    if (data_length < (unsigned long)sign_params->KeyLength) {
	err = (DWORD)ERROR_BAD_ARGUMENTS;
	goto done;
    }
    else if (data_length > (unsigned long)sign_params->KeyLength)
	data_length = (unsigned long)sign_params->KeyLength;

    is_decryption = apdu[offset++];
    be2le(in_data, apdu + offset, data_length);
    if (ctx->common_context->fkc_flags.presentHash && !is_decryption) {
	err = check_hash(in_data, sign_params->KeyLength, ctx->hash_ctx);
	if (err)
	    goto done;
    }

    if (rsa_import(sign_params->RsaKeyBlob.data, sign_params->RsaKeyBlob.length, &key) != CRYPT_OK) {
	err = (DWORD)NTE_FAIL;
	goto done;
    }
    if (rsa_exptmod(in_data, data_length, out_data, &data_length, PK_PRIVATE, &key) != CRYPT_OK) {
	err = (DWORD)NTE_FAIL;
	goto done;
    }
    be2le(apdu_out, out_data, (size_t)data_length);
    *apdu_out_len = (DWORD)data_length;

done:
    rsa_free(&key);
    DestroyConstContext(pCallCtx, &const_ctx);
    DestroyChangeContext(pCallCtx, &chngctx);
    return err;
}

DWORD reset_admin_auth(pCP_CALL_CTX pCallCtx, TCommonChangeableContext * chg_ctx)
{
    DWORD err;

    DestroyAuthParams(pCallCtx, &(chg_ctx->root_params));
    err = CreateDefaultAuthCtx(NULL, &chg_ctx->root_params, chg_ctx->auth_type);
    if (err)
	return err;
    chg_ctx->auth_type_flags.isDefRoot = 1;
    
    set_password_default(&chg_ctx->root_params, chg_ctx->auth_type);
    return err;
}

static DWORD simple_emul_signature_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD err = ERROR_SUCCESS;
    TContainerConstContext const_ctx;
    TCommonChangeableContext chngctx;
    BYTE hash[RDR_FKC_HASH_VALUE_SIZE_512];
    BYTE signature[2 * RDR_FKC_COORD_SIZE_512];
    DWORD signature_length = 2 * RDR_FKC_COORD_SIZE_512;
    BYTE key_type = 0, key_num = 0;
    TSignParamsCommon *sign_params = NULL;
    size_t offset = PCSC_DATA_NUM;
    BOOL weak_sign = (apdu[PCSC_P2_NUM] == PERF_SEC_OPER_GENERATE_SIGNATURE_P2_WEAK_SIMPLE_1);
    DWORD secret_key_length = 0;
    DWORD hash_length = 0;
    LPELLIPTIC_CURVE curve = NULL;

    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    memset(&const_ctx, 0, sizeof(TContainerConstContext));

    err = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "fkchdimg_common_infofile_read error: 0x%x"), err));
	goto done;
    }
    // не может выполняться без SM
    if (chngctx.auth_type_flags.cont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_CONT)) {
	err = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "bad auth error:")));
	goto done;
    }
    else if (chngctx.auth_type_flags.rootCont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT)) {
	err = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "bad auth error:")));
	goto done;
    }
    if (ctx->folder == NULL && ctx->common_context->uni_flags.folders) {
	err = (DWORD)CPR_ERR_RDR_NEED_OPEN_FOLDER;
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "ctx->folder == NULL error:")));
	goto done;
    }
    err = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "get_const_params error: 0x%x"), err));
	goto done;
    }
    if (weak_sign) {
	memcpy((BYTE*)&ctx->weak_sign.trid, apdu + offset, sizeof(TRdrFkcTrID));
	offset += sizeof(TRdrFkcTrID);
    }

    key_type = apdu[offset++];
    key_num = apdu[offset++];
    if (ctx->common_context->fkc_flags.cspInterface) {
	if (const_ctx.sign_params[0].KeyType == key_type)
	    ctx->weak_sign.key_num = 0;
	else if (const_ctx.sign_params[1].KeyType == key_type)
	    ctx->weak_sign.key_num = 1;
	else {
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "invalid parameter cspInterface error: 0x%x"), err));
	    goto done;
	}
    }
    else
	ctx->weak_sign.key_num = key_num;
    sign_params = &(const_ctx.sign_params[ctx->weak_sign.key_num]);
    secret_key_length = sign_params->sparams.secret_key_length;
    curve = sign_params->sparams.curve;

    hash_length = secret_key_length + secret_key_length % (DWORD)sizeof(uint64_t);
    be2le(hash, apdu + offset, hash_length);
    if (ctx->common_context->fkc_flags.presentHash) {
	err = check_hash(hash, hash_length, ctx->hash_ctx);
	if (err) {
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "check_hash error: 0x%x"), err));
	    goto done;
	}
    }

    if((sign_params->AlgId == CALG_ECDH) || (sign_params->AlgId == CALG_ECDSA))
	err = signature_simple_ecdsa(pCallCtx, ctx, &const_ctx, &(sign_params->sparams), hash, hash_length,
	    signature, &signature_length);
    else
	err = signature_simple_gost(pCallCtx, ctx, &const_ctx, &(sign_params->sparams), hash, signature,
	    &signature_length);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "signature_fun error: 0x%x"), err));
	goto done;
    }
    memcpy(apdu_out, signature, (size_t)signature_length);
    *apdu_out_len = signature_length;
    if (weak_sign) {
	LPELLIPTIC_POINT W = NULL;
	uint32_t u[RDR_FKC_HASH_VALUE_SIZE_512 / sizeof(uint32_t)];
	uint32_t w_red[RDR_FKC_HASH_VALUE_SIZE_512 / sizeof(uint32_t)];

	// генерируем u
	err = GenRandomNumberLessThenMod(secret_key_length / (uint32_t)sizeof(uint32_t), u, (uint32_t*)curve->q);
	if (err) {
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "GenerateRandomArray error: 0x%x"), err));
	    goto done;
	}
	/* запомнили для слабого алгоритма */
	dwle2be(ctx->weak_sign.u, u, secret_key_length / (uint32_t)sizeof(uint32_t));
	// вычисляем W = uP
	W = ECPointMult(pCallCtx, curve, curve->pPoint, u, secret_key_length);
	if (!W) {
	    err = (DWORD)NTE_FAIL;
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "ECPointMult error:")));
	    goto done;
	}

	memcpy(w_red, W->x, (size_t)secret_key_length);
	ModRed(pCallCtx, w_red, (uint32_t*)curve->q, secret_key_length / (uint32_t)sizeof(uint32_t));
	
	DestroyEllipticPoint(pCallCtx, W);
	dwle2be(apdu_out + signature_length, w_red, secret_key_length / (uint32_t)sizeof(uint32_t));
	*apdu_out_len += secret_key_length;
    }

done:
    DestroyConstContext(pCallCtx, &const_ctx);
    DestroyChangeContext(pCallCtx, &chngctx);
    return err;
}


static DWORD weak_simple_2_emul_signature_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD err = ERROR_SUCCESS;
    TContainerConstContext const_ctx;
    TCommonChangeableContext chngctx;
    TSignParams * sign_params;
    size_t offset = PCSC_DATA_NUM;
    uint32_t l[RDR_FKC_HASH_VALUE_SIZE_512 / sizeof(uint32_t)];
    uint32_t v[RDR_FKC_HASH_VALUE_SIZE_512 / sizeof(uint32_t)];
    uint32_t u[RDR_FKC_HASH_VALUE_SIZE_512 / sizeof(uint32_t)];
    uint32_t k[RDR_FKC_HASH_VALUE_SIZE_512 / sizeof(uint32_t)];
    uint32_t lk[RDR_FKC_HASH_VALUE_SIZE_512 / sizeof(uint32_t)];

    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    memset(&const_ctx, 0, sizeof(TContainerConstContext));

    if (memcmp((BYTE*)&ctx->weak_sign.trid, apdu + offset, sizeof(TRdrFkcTrID))) {
	err = (DWORD)CPR_ERR_TRANSACTION;
	goto done;
    }
    offset += sizeof(TRdrFkcTrID);

    err = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (err)
	goto done;
    // не может выполняться без SM
    if (chngctx.auth_type_flags.cont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_CONT)) {
	err = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
	goto done;
    }
    else if (chngctx.auth_type_flags.rootCont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT)) {
	err = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	goto done;
    }
    if (ctx->folder == NULL && ctx->common_context->uni_flags.folders) {
	err = (DWORD)CPR_ERR_RDR_NEED_OPEN_FOLDER;
	goto done;
    }
    err = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
    if (err)
	goto done;
    sign_params = &(const_ctx.sign_params[ctx->weak_sign.key_num].sparams);
    
    be2dwle(l, apdu + offset, (size_t)sign_params->secret_key_length / sizeof(uint32_t));
    be2dwle(u, ctx->weak_sign.u, (size_t)sign_params->secret_key_length / sizeof(uint32_t));
    be2dwle(k, ctx->weak_sign.k, (size_t)sign_params->secret_key_length / sizeof(uint32_t));

    if (!mmul(pCallCtx, lk, k, l, (uint32_t*)sign_params->curve->q, sign_params->secret_key_length / 2)) {
	err = (DWORD)NTE_FAIL;
	goto done;
    }
    if (!AddModP_32bit(v, lk, u, (uint32_t*)sign_params->curve->q, sign_params->secret_key_length / (uint32_t)sizeof(uint32_t))) {
	err = (DWORD)NTE_FAIL;
	goto done;
    }
    dwle2be(apdu_out, v, sign_params->secret_key_length / (uint32_t)sizeof(uint32_t));
    *apdu_out_len = sign_params->secret_key_length;
done:
    DestroyConstContext(pCallCtx, &const_ctx);
    DestroyChangeContext(pCallCtx, &chngctx);
    return err;
}

DWORD emul_signature_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    switch (apdu[PCSC_P2_NUM]) {
    case PERF_SEC_OPER_GENERATE_SIGNATURE_P2_SIMPLE:
    case PERF_SEC_OPER_GENERATE_SIGNATURE_P2_WEAK_SIMPLE_1:
	return simple_emul_signature_2012(pCallCtx, ctx, apdu, apdu_out, apdu_out_len);
    case PERF_SEC_OPER_GENERATE_SIGNATURE_P2_WEAK_SIMPLE_2:
	return weak_simple_2_emul_signature_2012(pCallCtx, ctx, apdu, apdu_out, apdu_out_len);
    default:
	return (DWORD)NTE_NOT_SUPPORTED;
    }
}

DWORD emul_set_auth_info(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu)
{
    DWORD err = ERROR_SUCCESS;
    BYTE flags;
    BYTE ind;
    BYTE off = PCSC_DATA_NUM;
    TContainerConstContext const_ctx;
    TAuthParams * auth_params;
    BOOL isCont;
    BOOL isRoot;
    BOOL isPuk;
    BOOL isReset;
    TCommonChangeableContext chg_ctx;

    flags = apdu[off++];

    isCont = (apdu[PCSC_P2_NUM] & CHANGE_REF_DATA_SESPAKE_CONT_P2);
    isRoot = (apdu[PCSC_P2_NUM] & CHANGE_REF_DATA_SESPAKE_ROOT_P2);
    isPuk = (apdu[PCSC_P2_NUM] & CHANGE_REF_DATA_SESPAKE_PUK_P2);
    isReset = (apdu[PCSC_P2_NUM] & CHANGE_REF_DATA_RESET_P2);

    if (isReset && !isRoot)
	return (DWORD)NTE_NOT_SUPPORTED;

    memset(&chg_ctx, 0, sizeof(TCommonChangeableContext));
    memset(&const_ctx, 0, sizeof(TContainerConstContext));
    err = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chg_ctx);
    if (err) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "fkchdimg_common_infofile_read error: 0x%x"), err));
	goto done;
    }
    if (isCont) {
	get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
	auth_params = &const_ctx.auth_params;
	if (auth_params->sespake_params.AuthAlgNum == RDR_FKC_IDG_CP_UNKNOWN) {
	    if (chg_ctx.auth_type_flags.root&&GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT) {
		err = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
		DbTrace(DB_ERROR, (FTEXT(db_ctx, "wrong current_auth_type error: 0x%x"), err));
		goto done;
	    }
	}
	else {
	    if (!ctx->current_auth_type) {
		if (!scard_blocked(auth_params, ctx->common_context->auth_type)) {
		    err = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
		    DbTrace(DB_ERROR, (FTEXT(db_ctx, "current_auth_type error: 0x%x"), err));
		    goto done;
		}
		else {
		    if (chg_ctx.auth_type_flags.canChangeAuth) {
			if (chg_ctx.auth_type_flags.puk) {
			    err = (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
			    DbTrace(DB_ERROR, (FTEXT(db_ctx, "canChangeAuth error: 0x%x"), err));
			    goto done;
			}
			else if (chg_ctx.auth_type_flags.pukRoot) {
			    err = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
			    DbTrace(DB_ERROR, (FTEXT(db_ctx, "canChangeAuth error: 0x%x"), err));
			    goto done;
			}
		    }
		    else {
			err = (DWORD)SCARD_W_CHV_BLOCKED;
			DbTrace(DB_ERROR, (FTEXT(db_ctx, "fkc_emul blocked error: 0x%x"), (DWORD)SCARD_W_CHV_BLOCKED));
			goto done;
		    }
		}
	    }
	    else if ((!chg_ctx.auth_type_flags.canChangeAuth) && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_CONT)) {
		err = (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
		DbTrace(DB_ERROR, (FTEXT(db_ctx, "canChangeAuth error: 0x%x"), err));
		goto done;
	    }
	}
    }
    else if (isRoot) {
	auth_params = &(chg_ctx.root_params);
	if (!ctx->current_auth_type) {
	    if (!scard_blocked(auth_params, ctx->common_context->auth_type)) {
		err = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
		DbTrace(DB_ERROR, (FTEXT(db_ctx, "isRoot canChangeAuth error: 0x%x"), err));
		goto done;
	    }
	    else {
		if (chg_ctx.auth_type_flags.canChangeAuth && chg_ctx.auth_type_flags.puk) {
		    err = (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
		    DbTrace(DB_ERROR, (FTEXT(db_ctx, "isRoot puk, canChangeAuth error: 0x%x"), err));
		    goto done;
		}
		else {
		    err = (DWORD)SCARD_W_CHV_BLOCKED;
		    DbTrace(DB_ERROR, (FTEXT(db_ctx, "Card blocked error: 0x%x"), err));
		    goto done;
		}
	    }
	}
	else if (!chg_ctx.auth_type_flags.canChangeAuth) {
	    if (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT) {
		err = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
		DbTrace(DB_ERROR, (FTEXT(db_ctx, "canChangeAuth error: 0x%x"), err));
		goto done;
	    }
	}
	else if (GET_AUTH_POSITION(ctx->current_auth_type) == AUTH_TYPE_TYPE_CONT) {
	    err = (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "current_auth_type error: 0x%x"), err));
	    goto done;
	}
	if (isReset) {
	    if (chg_ctx.auth_type_flags.canResetRootDef) {
		err = reset_admin_auth(pCallCtx, &chg_ctx);
		if (err) {
		    DbTrace(DB_ERROR, (FTEXT(db_ctx, "reset_admin_auth error: 0x%x"), err));
		    goto done;
		}
		err = fkchdimg_common_infofile_write(ctx->common_context, &chg_ctx);
		goto done;
	    }
	    else {
		err = (DWORD)NTE_NOT_SUPPORTED;
		DbTrace(DB_ERROR, (FTEXT(db_ctx, "canReserRootDef error: 0x%x"), err));
		goto done;
	    }
	}
    }
    else if (isPuk) {
	auth_params = &(chg_ctx.puk_params);
	if (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_PUK) {
	    err = (DWORD)CPR_ERR_RDR_NEED_PUK_AUTH;
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "current_auth_type error: 0x%x"), err));
	    goto done;
	}
    }
    else {
	err = (DWORD)NTE_NOT_SUPPORTED;
	goto done;
    }

    if (flags & 1) {
	TRdrFkcEllipticPointParam group_id = (TRdrFkcEllipticPointParam)apdu[off];
	off++;
	switch (group_id) {
	case RDR_FKC_IDG_CP_A_PARAMSET:
	case RDR_FKC_IDG_CP_B_PARAMSET:
	case RDR_FKC_IDG_CP_C_PARAMSET:
	case RDR_FKC_IDG_CP_A_256_PARAMSET:
	    auth_params->sespake_params.auth_order_length = RDR_FKC_COORD_SIZE_256;
	    break;
	case RDR_FKC_IDG_CP_OPTIONAL_512_PARAMSET:
	case RDR_FKC_IDG_CP_A_512_PARAMSET:
	case RDR_FKC_IDG_CP_B_512_PARAMSET:
	case RDR_FKC_IDG_CP_C_512_PARAMSET:
	    auth_params->sespake_params.auth_order_length = RDR_FKC_COORD_SIZE_512;
	    break;
	default:
	    err = (DWORD)ERROR_INVALID_PARAMETER;
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "group_id error: 0x%x"), (DWORD)ERROR_INVALID_PARAMETER));
	    goto done;
	}

	auth_params->sespake_params.AuthAlgNum = group_id;
	if (auth_params->sespake_params.auth_curve) DestroyEC(pCallCtx, auth_params->sespake_params.auth_curve);
	auth_params->sespake_params.auth_curve = CreateEllipticCurveByParamsetNum(pCallCtx, auth_params->sespake_params.AuthAlgNum);
	if (!auth_params->sespake_params.auth_curve) {
	    err = (DWORD)NTE_FAIL;
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "sespake_params.auth_curve error: 0x%x"), err));
	    goto done;
	}
    }
    if (flags & 2) {
	ind = apdu[off];
	off++;
	auth_params->sespake_params.ind = ind;
	memcpy(auth_params->sespake_params.salt, apdu + off, RDR_FKC_RNDM_SIZE_512);
	off += RDR_FKC_RNDM_SIZE_512;
    }
    if (flags & 4) {
	TRdrFkcPoint Qpw_rdr;
	memcpy(Qpw_rdr.x, apdu + off, (size_t)auth_params->sespake_params.auth_order_length);
	off += (BYTE)auth_params->sespake_params.auth_order_length;
	memcpy(Qpw_rdr.y, apdu + off, (size_t)auth_params->sespake_params.auth_order_length);
	off += (BYTE)auth_params->sespake_params.auth_order_length;
	if (auth_params->sespake_params.Qpw) DestroyEllipticPoint(pCallCtx, auth_params->sespake_params.Qpw);
	auth_params->sespake_params.Qpw = MakePointFromRdrPoint(pCallCtx, auth_params->sespake_params.auth_curve, &Qpw_rdr, auth_params->sespake_params.auth_order_length);
	if (!auth_params->sespake_params.Qpw) {
	    err = (DWORD)NTE_FAIL;
	    DbTrace(DB_ERROR, (FTEXT(db_ctx, "sespake_params.Qpw error: 0x%x"), err));
	    goto done;
	}
	auth_params->sespake_params.counters.c_sespake = C_SESPAKE;
	auth_params->sespake_params.counters.c_fls = C_FALSE;
	auth_params->sespake_params.counters.c_seqfls = C_SEQ_FALSE;
	if (isRoot) {
	    chg_ctx.auth_type_flags.isDefRoot = 0;
	}
    }

    if (isCont) {
	err = fkchdimg_infofile_write(ctx->common_context, ctx->folder, &const_ctx);
    }
    else {
	err = fkchdimg_common_infofile_write(ctx->common_context, &chg_ctx);
    }
    if (err)
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "fkchdimg_infofile_write/fkchdimg_common_infofile_write error: 0x%x"), err));
done:
    if (isCont)
	DestroyConstContext(pCallCtx, &const_ctx);
    DestroyChangeContext(pCallCtx, &chg_ctx);
    return err;
}

static DWORD dh_simple_gost(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, TContainerConstContext * const_ctx, TSignParams * sign_params, BYTE * ukm_in, uint32_t ukm_length, TRdrFkcPoint Qb, BYTE * mask, ALG_ID vko_hash_algid, BYTE * DH_key)
{
    DWORD code = ERROR_SUCCESS;
    LPELLIPTIC_POINT Qb_el;
    uint32_t ukm[RDR_FKC_COORD_SIZE_512 / sizeof(uint32_t)] = { 0 };

    be2dwle(ukm, ukm_in, ukm_length / (uint32_t)sizeof(uint32_t));

    // проверка 0 < ukm, на всех кривых он и так >q-1
    if (n_is_zero(ukm, ukm_length / 2))
	return (DWORD)ERROR_INVALID_PARAMETER;

    Qb_el = MakePointFromRdrPoint(pCallCtx, sign_params->curve, &Qb, sign_params->secret_key_length);
    if (!Qb_el) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "MakePointFromRdrPoint error")));
	return (DWORD)ERROR_INVALID_PARAMETER;
    }

    // проверка Qb на принадлежность G\{0}
    if (Qb_el->NullPoint) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "Qb_el->NullPoint error")));
	DestroyEllipticPoint(pCallCtx, Qb_el);
	return (DWORD)ERROR_INVALID_PARAMETER;
    }

    // TODO: проверка Qb на принадлежность G\{P,-P}

    fkchdimg_infofile_write(ctx->common_context, ctx->folder, const_ctx);

    code = perform_vko(pCallCtx, sign_params->curve, sign_params->dfkc, ukm, Qb_el, sign_params->isOldGost ? CALG_GR3411 : vko_hash_algid, DH_key);
    DestroyEllipticPoint(pCallCtx, Qb_el);
    if (code)
	return code;

    // маскируем
    BigAdd((uint32_t*)DH_key, (uint32_t*)mask, (uint32_t*)DH_key, vko_hash_algid == CALG_GR3411_2012_512 ? EXCHANGE_KEY_512_LENGTH : EXCHANGE_KEY_LENGTH);

    return 0;
}

static DWORD dh_simple_ecdsa(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, TContainerConstContext * const_ctx,
    TSignParams * sign_params, TRdrFkcPoint Qb, BYTE * mask, BYTE * DH_key)
{
    LPELLIPTIC_POINT Qb_el = NULL;
    LPELLIPTIC_POINT dQb_el = NULL;

    Qb_el = MakePointFromRdrPoint(pCallCtx, sign_params->curve, &Qb, sign_params->secret_key_length);
    if (!Qb_el) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "MakePointFromRdrPoint error")));
	return (DWORD)ERROR_INVALID_PARAMETER;
    }

    // проверка Qb на принадлежность G\{0}
    if (Qb_el->NullPoint) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "Qb_el->NullPoint error")));
	DestroyEllipticPoint(pCallCtx, Qb_el);
	return (DWORD)ERROR_INVALID_PARAMETER;
    }

    // TODO: проверка Qb на принадлежность G\{P,-P}

    fkchdimg_infofile_write(ctx->common_context, ctx->folder, const_ctx);

    dQb_el = ECPointMult(pCallCtx, sign_params->curve, Qb_el, sign_params->dfkc, sign_params->secret_key_length);
    if (!dQb_el) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "ECPointMult error. dQb_el")));
	DestroyEllipticPoint(pCallCtx, Qb_el);
	return (DWORD)NTE_FAIL;
    }

    be2le(DH_key, (BYTE*)dQb_el->x, (size_t)sign_params->secret_key_length); //-V206

    // маскируем
    BigAdd((uint32_t*)DH_key, (uint32_t*)mask, (uint32_t*)DH_key, sign_params->secret_key_length); //-V206

    DestroyEllipticPoint(pCallCtx, Qb_el);
    DestroyEllipticPoint(pCallCtx, dQb_el);
    return ERROR_SUCCESS;
}

DWORD emul_dh_2012(pCP_CALL_CTX pCallCtx, TEmulContext * ctx, const BYTE * apdu, BYTE * apdu_out, DWORD * apdu_out_len)
{
    DWORD code = ERROR_SUCCESS;
    TContainerConstContext const_ctx;
    TCommonChangeableContext chngctx;
    BYTE ukm[RDR_FKC_UKM_SIZE_512];
    TRdrFkcPoint Qb;
    BYTE Kdh[RDR_EXCHANGE_KEY_512_LENGTH];
    BYTE mask[RDR_EXCHANGE_KEY_512_LENGTH];
    uint32_t ukm_length = 0;
    BYTE key_type = 0, key_num = 0;
    TSignParamsCommon* sign_params;
    size_t offset = PCSC_DATA_NUM;
    DWORD exchange_key_length = EXCHANGE_KEY_LENGTH;
    DWORD secret_key_length = 0;
    ALG_ID vko_hash_algid = CALG_GR3411_2012_256;
    BOOL isECDSAProvider = FALSE;

    memset(&chngctx, 0, sizeof(TCommonChangeableContext));
    memset(&const_ctx, 0, sizeof(TContainerConstContext));

    code = fkchdimg_common_infofile_read(pCallCtx, ctx->common_context, &chngctx);
    if (code) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "fkchdimg_common_infofile_read error: 0x%x"), code));
	return code;
    }
    if (chngctx.auth_type_flags.cont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_CONT)) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "auth_type_flags.cont error: 0x%x"), (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH));
	DestroyChangeContext(pCallCtx, &chngctx);
	return (DWORD)CPR_ERR_RDR_NEED_CONT_AUTH;
    }
    else if (chngctx.auth_type_flags.rootCont && (GET_AUTH_POSITION(ctx->current_auth_type) != AUTH_TYPE_TYPE_ROOT)) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "auth_type_flags.rootCont error: 0x%x, auth_type: 0x%x"), (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH, ctx->current_auth_type));
	DestroyChangeContext(pCallCtx, &chngctx);
	return (DWORD)CPR_ERR_RDR_NEED_ROOT_AUTH;
    }

    code = get_const_params(pCallCtx, ctx, ctx->folder, &const_ctx);
    if (code) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "get_const_params error: 0x%x"), code));
	goto done;
    }

    key_type = apdu[offset++];
    key_num = apdu[offset++];
    if (ctx->common_context->fkc_flags.cspInterface) {
	if (const_ctx.sign_params[0].KeyType == key_type)
	    sign_params = &(const_ctx.sign_params[0]);
	else if (const_ctx.sign_params[1].KeyType == key_type)
	    sign_params = &(const_ctx.sign_params[1]);
	else {
	    code = (DWORD)ERROR_INVALID_PARAMETER;
	    goto done;
	}
    }
    else
	sign_params = &(const_ctx.sign_params[key_num]);

    secret_key_length = sign_params->sparams.secret_key_length;
    if (sign_params->AlgId == CALG_ECDH || sign_params->AlgId == CALG_ECDSA) {
	isECDSAProvider = TRUE;
	exchange_key_length = secret_key_length;
    }
    else {
	if (apdu[PCSC_P2_NUM] == PERF_SEC_OPER_DH_512_P2) {
	    exchange_key_length = EXCHANGE_KEY_512_LENGTH;
	    vko_hash_algid = CALG_GR3411_2012_512;
	}

	ukm_length = apdu[offset++];
	memcpy(ukm, apdu + offset, ukm_length);
	offset += (size_t)ukm_length;
    }
    memcpy(Qb.x, apdu + offset, secret_key_length);
    offset += (size_t)secret_key_length;
    memcpy(Qb.y, apdu + offset, secret_key_length);
    offset += (size_t)secret_key_length;
    memcpy(mask, apdu + offset, exchange_key_length);
    offset += (size_t)exchange_key_length;

    if (isECDSAProvider)
	code = dh_simple_ecdsa(pCallCtx, ctx, &const_ctx, &sign_params->sparams, Qb, mask, Kdh);
    else
	code = dh_simple_gost(pCallCtx, ctx, &const_ctx, &sign_params->sparams, ukm, ukm_length, Qb, mask, vko_hash_algid, Kdh);
    if (code) {
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "dh_simple error: 0x%x"), code));
	goto done;
    }

    memcpy(apdu_out, Kdh, exchange_key_length);
    *apdu_out_len = exchange_key_length;

done:
    DestroyConstContext(pCallCtx, &const_ctx);
    DestroyChangeContext(pCallCtx, &chngctx);
    return code;
}
