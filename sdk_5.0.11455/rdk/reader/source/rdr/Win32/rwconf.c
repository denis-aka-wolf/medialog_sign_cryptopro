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

#include "rdr_prj.h" /* Project (READER/RDR) include.
    Мастер include файл для проекта READER/RDR. */

#ifdef NO_SUP_PROPERTIES
#error Exclude file slconf.c from build because NO_SUP_PROPERTIES defined
#endif //NO_SUP_PROPERTIES

DWORD rdr_wnd_configure(HWND parent)
{
    TSupSysEList *list;
    DWORD code;

    DbTrace( DB_CALL, (FTEXT(db_ctx,  "(...)" )));
    code = rdr_register_start( &list );
    if( code )
	return ERROR_SUCCESS;
    supsys_wnd_configure(parent, NULL, list, NULL, NULL);
    supsys_unregister_all( list, TRUE );
    return ERROR_SUCCESS;
}

DWORD rdr_media_wnd_configure(HWND parent, const TCHAR* prov_name)
{
    TSupSysEList *list = NULL;
    DWORD code;

    DbTrace( DB_CALL, (FTEXT(db_ctx,  "(...)" )));
    code = rdr_media_register_start( &list );
    if( code )
	return ERROR_SUCCESS;
    supsys_wnd_configure(parent, prov_name, list, NULL, NULL);
    supsys_unregister_all( list, TRUE );
    return ERROR_SUCCESS;
}
