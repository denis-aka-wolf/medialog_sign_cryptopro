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
 * \brief Внешний интерфейс карты РИК.
 */

#if !defined READER_RIC_RIC_H
#define READER_RIC_RIC_H

#include "reader/std_decl.h"
#include "reader/sup_syse.h"
#include "reader/rdr_indie.h"

#if !defined _RIC_DECL
#define _RIC_DECL
#endif /* !_RIC_DECL */

#if defined( __cplusplus )
extern "C" {
#endif

_RIC_DECL const TSupSysEHandle* ric_media_get_table(void);

#if defined( __cplusplus )
}
#endif

#endif /* !READER_RIC_RIC_H */
