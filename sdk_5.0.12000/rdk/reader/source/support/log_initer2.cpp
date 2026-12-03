/*
 * Copyright(C) 2004 Проект ИОК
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
 * \version $Revision: 145373 $
 * \date $Date:: 2016-09-15 12:05:03 +0300#$
 * \author $Author: dim $
 *
 * \brief
 */

#ifdef UNIX
#ifdef DBTRACE_STATIC
#undef DBTRACE_STATIC
#endif //DBTRACE_STATIC
#endif //UNIX

#include "reader/dprint2.h"
#include "reader/dbtrace_initer.h"

DbTraceInitializer::DbTraceInitializer(const TCHAR* name,
				       TSupportDbContext *& ref_db_ctx,
				       unsigned db_level,
				       unsigned db_format)
    : m_ptr_db_ctx (NULL)
{
  UNUSED(name);
  DbTraceDone (ref_db_ctx);
  m_ptr_db_ctx = &ref_db_ctx;
  DbTraceInit(ref_db_ctx, NULL, name, db_level, db_format);
};

DbTraceInitializer::~DbTraceInitializer (void)
{
// dim: на Линукс точно можно, про Win maxdm говорил в svn, что точно нельзя
// dim: про остальные ЮНИКС полагаю, что из деструктора можно вызвать free()
// dim: 16-apr-2015 если где сломается, то #ifdef допишу
#if defined UNIX
  DbTraceDone (*m_ptr_db_ctx);
#endif	// UNIX
  *m_ptr_db_ctx = NULL;
};
