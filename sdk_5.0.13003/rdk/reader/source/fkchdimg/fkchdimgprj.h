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

/****
 * $Id: fkchdimgprj.h 238500 2022-02-14 14:04:00Z frolov $
 *
 * Работа со считывателями и ключевой информацией (READER).
 *
 * Библиотека чтения / записи ключевой информации на дискеты (FAT12).
 *
 * Мастер include файл для проекта (READER/FAT12).
 *
 * Прямая зависимость от define: 
 *
 * Стандартных: _MSC_VER, _WIN32
 *
 * Определенных пользователем: _USRDLL
 *
 ****/

#if !defined( _READER_FKC_FKCHDIMG_H )
#define _READER_FKC_FKCHDIMG_H /*+ Запрещение двойного включения. +*/

#if defined( _MSC_VER )
#pragma once
#define WIN32_LEAN_AND_MEAN 
#endif /* defined( _MSC_VER ) */
#include <string>
#include <vector>
#include "reader.kit/gen_prj.h"

/*+ Standart. +*/
#if !defined _WIN32
#include <sys/stat.h> /*+ Std include. +*/
#include <errno.h> /*+ DOS include. +*/
#endif /* _WIN32 */

/*+ Project (READER/SUPPORT) +*/
#include "reader/dprint2.h"
#include "reader/sup_syse.h"
#include "reader.kit/sup_sys.h"

/*+ Project (READER/RDR) +*/
#include "reader.kit/reader.h" /*+ Project (READER/RDR) include.
    Определения необходимые для создания библиотеки считывателя. +*/

#include "reader.kit/scard.h"
/*+ Project (READER/FAT12) +*/
#if defined( _USRDLL )
#define _FAT12_DECL _STDEXP_DECL
#define _HDIMAGE_DECL _STDEXP_DECL
#endif /* defined( _USRDLL ) */

/*+ Project (READER/FAT12) внутренние include файлы. +*/
#include "fkchdimgint.h" /*+ Project (READER/FAT12) include.
    Совместно используемые функции для реализации проекта FAT12. +*/

/*+ Project (READER/FAT12) внутренние include файлы. +*/

#ifdef _WIN32
#include "reader.kit/supwsys.h"
#endif //_WIN32

#if defined( _USRDLL ) 
#ifdef __cplusplus
extern "C"{
#endif //__cplusplus
	_HDIMAGE_DECL const TSupSysEHandle* rutokenfkc_media_get_table(  );
	_HDIMAGE_DECL const TSupSysEHandle* rutokenfkc_nfc_media_get_table();
	_HDIMAGE_DECL const TSupSysEHandle* smartparkfkc_media_get_table(  );
	_HDIMAGE_DECL const TSupSysEHandle* fkchdimg_media_get_table(  );
	_HDIMAGE_DECL const TSupSysEHandle* gemfkc_media_get_table(  );
	_HDIMAGE_DECL const TSupSysEHandle* nxpfkc_media_get_table(  );
#ifdef __cplusplus
}
#endif //__cplusplus
#endif /* defined( _USRDLL ) */

#endif /* !defined( _READER_FKC_FKCHDIMG_H ) */
/*+ end of file: $Id: fkchdimgprj.h 238500 2022-02-14 14:04:00Z frolov $ +*/
