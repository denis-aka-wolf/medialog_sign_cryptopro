/*
 * Copyright(C) 2000 Проект ИОК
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
 * \version $Revision: 66626 $
 * \date $Date: 2011-02-28 17:46:16 +0300 (РџРЅ, 28 С„РµРІ 2011) $
 * \author $Author: borodin $
 * \brief работа с SECURITY_DESCRIPTOR
 */

#include "rdr_prj.h" 


DWORD rdr_set_sec_descr ( 
			   TSupSysEContext *context, 
			   SECURITY_INFORMATION s_info,
			   PSECURITY_DESCRIPTOR p_sec_descr )
{
    DWORD code;
    TReaderInfoSecDescrRW info_sdw;
    DbTrace(DB_CALL, (FTEXT(db_ctx, "(...)")));
    info_sdw.sec_info = *((unsigned long*)(&s_info));

    /* это неправда, конечно. но тут мы и не знаем размера дескриптора */
    info_sdw.sec_descr.length = sizeof (PSECURITY_DESCRIPTOR);
    info_sdw.sec_descr.info = p_sec_descr;

    code = supsys_call(context, READER_FUN_SEC_DESCR_WRITE, &info_sdw);
    return code;
}

DWORD rdr_get_sec_descr ( 
			   TSupSysEContext *context,
			   SECURITY_INFORMATION request_info,
			   PSECURITY_DESCRIPTOR p_sec_descr,
			   DWORD * sec_descr_len )
{
    DWORD code;
    TReaderInfoSecDescrRW info_sdr;
    DbTrace(DB_CALL, (FTEXT(db_ctx, "(...)")));
    info_sdr.sec_info = *((unsigned long*)(&request_info));

    info_sdr.sec_descr.length = (size_t)*sec_descr_len;
    info_sdr.sec_descr.info = p_sec_descr;

    code = supsys_call(context, READER_FUN_SEC_DESCR_READ, &info_sdr);
    
    *sec_descr_len = (DWORD)info_sdr.sec_descr.length;
    return code;
}
