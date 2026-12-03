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

#if !defined( _READER_RDR_WND_H )
#define _READER_RDR_WND_H

#include "reader/rdr_indie.h"
#include "reader/sup_syse.h"

#if defined( __cplusplus )
extern "C" {
#endif

#ifndef NO_SUP_PROPERTIES
DWORD rdr_wnd_configure(HWND parent);
DWORD rdr_media_wnd_configure(HWND parent, const TCHAR* prov_name);
#endif /* !NO_SUP_PROPERTIES */

#if defined( __cplusplus )
}
#endif

#endif /* !_READER_RDR_WND_H */
