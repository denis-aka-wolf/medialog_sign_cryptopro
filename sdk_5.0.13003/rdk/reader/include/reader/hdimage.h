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

#if !defined _READER_HDIMAGE_HDIMGEXP_H
#define _READER_HDIMAGE_HDIMGEXP_H

#include "reader/std_decl.h"
#include "reader/rdr_indie.h"

#if !defined _HDIMAGE_DECL
#define _HDIMAGE_DECL
#endif /* !_HDIMAGE_DECL */

#if defined( __cplusplus )
extern "C" {
#endif

_HDIMAGE_DECL const TSupSysEHandle* hdimage_reader_get_table(void);
_HDIMAGE_DECL const TSupSysEHandle* hsm_reader_get_table(void);

#if defined( __cplusplus )
}
#endif

#endif /* !_READER_HDIMAGE_HDIMGEXP_H */
