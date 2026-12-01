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
 * \version $Revision: 143486 $
 * \date $Date:: 2016-08-19 13:11:47 +0300#$
 * \author $Author: sagafyin $
 * \brief Внешний интерфейс карты Магистра (ОС Trust).
 */

#if !defined READER_TRUST_H
#define READER_TRUST_H

#include "reader/std_decl.h"
#include "reader/sup_syse.h"
#include "reader/rdr_indie.h"

#if !defined _TRUST_DECL
#define _TRUST_DECL
#endif /* !_TRUST_DECL */

#if defined( __cplusplus )
extern "C" {
#endif

_TRUST_DECL const TSupSysEHandle* trustd_media_get_table(void);
_TRUST_DECL const TSupSysEHandle* trust_media_get_table(void);
_TRUST_DECL const TSupSysEHandle* trusts_media_get_table(void);

#if defined( __cplusplus )
}
#endif

#endif /* !READER_TRUST_H */
