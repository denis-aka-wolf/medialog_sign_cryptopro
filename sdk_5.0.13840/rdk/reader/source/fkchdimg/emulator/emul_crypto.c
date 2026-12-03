#include "fkc_emul.h"
#include "emul_crypto.h"
#include "fkc_elliptic.h" 
#include "emul_dbg.h"

DWORD ComputeMac_FKC_2015(HCRYPTPROV hProv, HCRYPTHASH hHash, BYTE* counter, size_t counter_size, BYTE * input, size_t input_length, BYTE * output, size_t * output_length) {
    BYTE mac[8] = {0};
    DWORD len = sizeof(mac);
    DWORD err = 0;
    DWORD dwOpen = 0;
    DWORD dwHashSize = 8;
    if (!hProv || !input || !output || !output_length || *output_length < sizeof(mac))
	return (DWORD)ERROR_INVALID_PARAMETER;

    // переоткрываем объект хэша
    if (!CryptSetHashParam(hHash, HP_OPEN, (BYTE*)&dwOpen, 0)) {
	err = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetHashParam error: 0x%x"), err));
	return err;
    }
    if (!CryptHashData(hHash, counter, (DWORD)counter_size, 0)) {
	err = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptHashData error: 0x%x"), err));
	return err;
    }
    if (!CryptHashData(hHash, input, (DWORD)input_length, 0)) {
	err = (DWORD)GetLastError();
  	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptHashData error: 0x%x"), err));
	return err;
    }
    
    if (!CryptSetHashParam(hHash, HP_HASHSIZE, (BYTE*)&dwHashSize, 0)) {
	err = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetHashParam error: 0x%x "), err));
	return err;
    }
    
    if (!CryptGetHashParam(hHash, HP_HASHVAL, mac, &len, 0)) {
	err = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptGetHashParam error: 0x%x "), err));
	return err;
    }

    
    memcpy(output, mac, len); //-V512
    *output_length = len;
    return (DWORD)ERROR_SUCCESS;
}

DWORD ComputeMac(HCRYPTPROV hProv, HCRYPTHASH hHash, BYTE* input, size_t input_length, BYTE* output, size_t* output_length) {
    BYTE mac[EXPORT_IMIT_SIZE] = { 0 };
    DWORD len = sizeof(mac); 
    DWORD err = 0;
    DWORD dwOpen = 1;

    if (!hProv || !input || !output || !output_length || *output_length < EXPORT_IMIT_SIZE)
	return (DWORD)ERROR_INVALID_PARAMETER;

    // переоткрываем объект хэша, чтобы считать непрерывную имиту
    if (!CryptSetHashParam(hHash, HP_OPEN, (BYTE*)&dwOpen, 0)) {
	err = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptSetHashParam error: 0x%x"), err));
	return err;
    }

    if (!CryptHashData(hHash, input, (DWORD)input_length, 0)) {
	err = (DWORD)GetLastError();
  	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptHashData error: 0x%x"), err));
	return err;
    }
    if (!CryptGetHashParam(hHash, HP_HASHVAL, mac, &len, 0)) {
	err = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptGetHashParam error: 0x%x "), err));
	return err;
    }
    if (len != EXPORT_IMIT_SIZE) {
	err = (DWORD)NTE_FAIL;
	return err;
    }

    //берем четыре байта
    memcpy(output, mac, EXPORT_IMIT_SIZE); //-V512
    *output_length = EXPORT_IMIT_SIZE;
    return (DWORD)ERROR_SUCCESS;
}

DWORD ComputeStep2HMAC(TEmulContext * ctx, BYTE Tx, BYTE ind, TRdrFkcRndm12 salt, uint32_t coord_len, BYTE * output) {
    HCRYPTHASH hHash = 0;
    BYTE hmac[RDR_FKC_ORDER_SIZE_256];
    DWORD len = RDR_FKC_ORDER_SIZE_256;
    DWORD err = 0;
    HCRYPTKEY hKey;
    BYTE msg[sizeof(Tx) + sizeof(uint32_t) + sizeof(ind) + sizeof(TRdrFkcRndm12) + 2 * sizeof(TRdrFkcPoint)]; //-V119
    size_t pos = 0;

    if (!ctx || !output)
	return (DWORD)ERROR_INVALID_PARAMETER;

    hKey = ctx->sm_ctx.hMasterKey;

    if (!CryptCreateHash(ctx->sm_ctx.hProv, CALG_GR3411_2012_256_HMAC, hKey, 0, &hHash)) {
	err = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptCreateHash error: 0x%x "), err));
    }

    // составим сообщение для вычисления 
    msg[pos++] = Tx;
    *(uint32_t*)(msg + pos) = 0;
    pos += sizeof(uint32_t);
    msg[pos++] = ind;
    be2le(msg + pos, salt, RDR_FKC_RNDM_SIZE_512);
    pos += RDR_FKC_RNDM_SIZE_512;
    be2le(msg + pos, ctx->sespake_ctx.u1.x, coord_len);
    pos += coord_len;
    be2le(msg + pos, ctx->sespake_ctx.u1.y, coord_len);
    pos += coord_len;
    be2le(msg + pos, ctx->sespake_ctx.u2.x, coord_len);
    pos += coord_len;
    be2le(msg + pos, ctx->sespake_ctx.u2.y, coord_len);
    pos += coord_len;

#ifdef PRINT_SECRET_VALUES
    printRdrArray(_T("HMAC src"), msg, (unsigned)pos);
#endif //PRINT_SECRET_VALUES

    if (!CryptHashData(hHash, msg, (DWORD)pos, 0)) {
	err = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptHashData error: 0x%x "), err));
	CryptDestroyHash(hHash);
	return err;
    }
    if (!CryptGetHashParam(hHash, HP_HASHVAL, hmac, &len, 0)) {
	err = (DWORD)GetLastError();
	DbTrace(DB_ERROR, (FTEXT(db_ctx, "CryptGetHashParam error: 0x%x"), err));
	CryptDestroyHash(hHash);
	return err;
    }
    if (len != RDR_FKC_ORDER_SIZE_256) {
	err = (DWORD)NTE_FAIL;
	CryptDestroyHash(hHash);
	return err;
    }

    memcpy(output, hmac, RDR_FKC_ORDER_SIZE_256);
    CryptDestroyHash(hHash);
    return (DWORD)ERROR_SUCCESS;
}

