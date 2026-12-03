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

#if !defined( _READER_FAT12_FAT12EXP_H )
#define _READER_FAT12_FAT12EXP_H

#include "reader/std_decl.h"
#include "reader/rdr_indie.h"

#if !defined( _FAT12_DECL )
#define _FAT12_DECL
#endif /* !defined( _FAT12_DECL ) */

#if defined( __cplusplus )
extern "C" {
#endif /* defined( __cplusplus ) */

_FAT12_DECL const TSupSysEHandle *fat12_reader_get_table( void );
_FAT12_DECL const TSupSysEHandle *default_reader_get_table( void );
_FAT12_DECL const TSupSysEHandle *default_reader_get_group_table( void );
_FAT12_DECL const TSupSysEHandle *fat12_reader_get_group_table( void );
_FAT12_DECL const TSupSysEHandle *dir_reader_get_table(void);
_FAT12_DECL const TSupSysEHandle *dir_reader_get_group_table(void);

#if defined( __cplusplus )
}
#endif /* defined( __cplusplus ) */

#endif /* defined( _READER_FAT12_FAT12EXP_H ) */
