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
 * \brief Внешний интерфейс карты Оскар.
 */

#if !defined READER_OSCAR_OSCAR_H
#define READER_OSCAR_OSCAR_H

#include "reader/std_decl.h"
#include "reader/sup_syse.h"
#include "reader/rdr_indie.h"

#if !defined _OSCAR_DECL
#define _OSCAR_DECL
#endif /* !_OSCAR_DECL */

#if defined( __cplusplus )
extern "C" {
#endif

_OSCAR_DECL const TSupSysEHandle* oscar_media_get_table(void);
_OSCAR_DECL const TSupSysEHandle* oscar2_media_get_table(void);

#if defined( __cplusplus )
}
#endif

#endif /* !READER_OSCAR_OSCAR_H */
