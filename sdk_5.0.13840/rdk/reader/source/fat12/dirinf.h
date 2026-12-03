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

#if !defined( _READER_DIR_DIRINF_H )
#define _READER_DIR_DIRINF_H 

#include "reader.kit/reader.h"

#if defined( __cplusplus )
extern "C" {
#endif /* __cplusplus */
    DWORD dir_info_group_nickname(TSupSysContext *context, TSupSysInfo *info);
    DWORD dir_info_group_name(TSupSysContext *context, TSupSysInfo *info);
    DWORD dir_info_group_group_nickname(TSupSysContext *context, TSupSysInfo *info);

    DWORD dir_info_name(TSupSysContext *context, TSupSysInfo *info);
    DWORD dir_info_system_flag(TSupSysContext *context, TSupSysInfo *info);
    DWORD dir_group_info_system_flag(TSupSysContext *context, TSupSysInfo *info);

    DWORD dir_group_enum_open(TSupSysContext *context, TSupSysInfo *info);
    DWORD dir_group_enum_next(TSupSysContext *context, TSupSysInfo *info);
    DWORD dir_group_enum_close(TSupSysContext *context, TSupSysInfo *info);

    DWORD dir_register(TSupSysContext *context, TSupSysInfo *info);
    DWORD dir_unregister(TSupSysContext *context, TSupSysInfo *info);

    DWORD dir_unique_get(TSupSysContext *context, TSupSysInfo *info);

#if defined( __cplusplus )
}
#endif /* __cplusplus */

#endif /* !_READER_DIR_DIRINF_H  */

