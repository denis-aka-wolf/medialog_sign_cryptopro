/*
 * Copyright(C) 2008 Проект ИОК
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

/*!
 * \file $RCSfile$
 * \version $Revision: 67070 $
 * \date $Date: 2011-03-22 18:46:36 +0300 (Р’С‚, 22 РјР°СЂ 2011) $
 * \author $Author: borodin $
 * \brief Аутентификация по протоколу Challenge/Responce.
 */

#include "rdr_prj.h"

DWORD rdr_get_password_info(const TSupSysEContext *context, DWORD auth_type, size_t * min_password_length, size_t * max_password_length, size_t * retries, BOOL * isUtf8) {
    DWORD code;
    TReaderInfoAuthInfo info;
    DbTrace(DB_CALL, (FTEXT(db_ctx, "(...)")));
    memset(&info, 0, sizeof(TReaderInfoAuthInfo));
    info.auth_type = auth_type;
    info.info.info_pwd.password_encoding = TReaderInfoPwdEncoding_default;

    code = supsys_call(context, READER_FUN_AUTH_INFO, &info);
    if (code)
	return code;

    // для sespake тут будут нули
    *min_password_length = info.info.info_pwd.min_pwd_length;
    *max_password_length = info.info.info_pwd.max_pwd_length;
    *retries = (size_t)info.info.info_pwd.uiRetries;
    *isUtf8 = (info.info.info_pwd.password_encoding == TReaderInfoPwdEncoding_UTF8);
    return 0;
}

/* новый интерфейс */
DWORD rdr_get_sespake_randoms(TSupSysEContext *context, TRdrLoginInfoType auth_type, TRdrFkcRndm12 salt, BYTE * ind)
{
    DWORD code;
    TReaderInfoAuthInfo info = {0};
    DbTrace(DB_CALL, (FTEXT(db_ctx, "(...)")));
    
    info.auth_type = auth_type;
    info.info.info_sespake.flags = 2;
    info.info.info_sespake.salt = salt;
    
    code = supsys_call(context, READER_FUN_AUTH_INFO, &info);
    if (code)
	return code;
    *ind = info.info.info_sespake.ind;
    return code;
}

DWORD rdr_get_sespake_id(TSupSysEContext *context, TRdrLoginInfoType auth_type, TRdrFkcEllipticPointParam * auth_id)
{
    DWORD code;
    TReaderInfoAuthInfo info = { 0 };
    DbTrace(DB_CALL, (FTEXT(db_ctx, "(...)")));

    info.auth_type = auth_type;
    info.info.info_sespake.flags = 1;

    code = supsys_call(context, READER_FUN_AUTH_INFO, &info);
    if (code)
	return code;
    *auth_id = info.info.info_sespake.group_id;
    return code;
}

DWORD rdr_get_sespake_full(TSupSysEContext *context, TRdrLoginInfoType auth_type, TRdrFkcEllipticPointParam * auth_id, TRdrFkcRndm12 salt, BYTE * ind)
{
    DWORD code;
    TReaderInfoAuthInfo info = { 0 };
    DbTrace(DB_CALL, (FTEXT(db_ctx, "(...)")));

    info.auth_type = auth_type;
    info.info.info_sespake.flags = 1 | 2;
    info.info.info_sespake.salt = salt;

    code = supsys_call(context, READER_FUN_AUTH_INFO, &info);
    if (code)
	return code;
    *auth_id = info.info.info_sespake.group_id;
    *ind = info.info.info_sespake.ind;
    return code;
}

DWORD rdr_set_sespake_full(TSupSysEContext *context, TRdrLoginInfoType auth_type, TRdrFkcEllipticPointParam auth_id, TRdrFkcRndm12 salt, BYTE ind, TRdrFkcPoint * Qpw)
{
    TReaderInfoAuthInfo info = { 0 };
    DbTrace(DB_CALL, (FTEXT(db_ctx, "(...)")));

    info.auth_type = auth_type;
    info.info.info_sespake.flags = 1 | 2 | 4;
    info.info.info_sespake.salt = salt;
    info.info.info_sespake.Qpw = Qpw;
    info.info.info_sespake.group_id = auth_id;
    info.info.info_sespake.ind = ind;

    return supsys_call(context, READER_FUN_SET_AUTH_INFO, &info);
}

DWORD rdr_sespake_first_step(TSupSysEContext *context, TRdrLoginInfoType auth_type, TRdrFkcTrID transaction_id, TRdrFkcPoint * u1, TRdrFkcPoint *u2)
{
    TReaderInfoAuthChallenge chal;
    DbTrace(DB_CALL, (FTEXT(db_ctx, "(...)")));
    chal.auth_type = auth_type;
    chal.transaction_id = transaction_id;
    chal.challenge_class = TRECc_first;
    memset(&chal.to_CSP, 0, sizeof(TReaderSespakeChallenge2csp));
    chal.to_FKC.first.u1 = u1;
    chal.to_CSP.first.u2 = u2;
    return supsys_call(context, READER_FUN_AUTH_CHALLENGE, &chal);
}

DWORD rdr_sespake_second_step(TSupSysEContext *context, TRdrLoginInfoType auth_type, TRdrFkcTrID transaction_id, BYTE * hmacA, BYTE * hmacB)
{
    DWORD code;
    TReaderInfoAuthChallenge chal = {0};
    DbTrace(DB_CALL, (FTEXT(db_ctx, "(...)")));
    chal.auth_type = auth_type;
    chal.transaction_id = transaction_id;
    chal.challenge_class = TRECc_second;
    chal.to_FKC.second_12.hmacA = hmacA;
    chal.to_CSP.second_12.hmacB = hmacB;
    code = supsys_call(context, READER_FUN_AUTH_CHALLENGE, &chal);
    return code;
}

/* end of file: $Id: rchl.c 67070 2011-03-22 15:46:36Z borodin $ */
