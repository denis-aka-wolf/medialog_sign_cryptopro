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
 * \brief Экпорт функций PC/SC в проекты считывателя.
 */

#if !defined _READER_PCSC_PCSC_H
#define _READER_PCSC_PCSC_H

#include "reader/std_decl.h"
#include "reader/rdr_indie.h"

#if !defined _PCSC_DECL
#define _PCSC_DECL
#endif /* !_PCSC_DECL */

#if defined( __cplusplus )
extern "C" {
#endif

/* Функции, возвращающие точки входа в библиотеку считывателя. */
_PCSC_DECL const TSupSysEHandle* pcsc_reader_get_table( void );
_PCSC_DECL const TSupSysEHandle* pcsc_reader_get_group_table( void );

#if defined( __cplusplus )
}
#endif

#endif /* !_READER_PCSC_PCSC_H */
