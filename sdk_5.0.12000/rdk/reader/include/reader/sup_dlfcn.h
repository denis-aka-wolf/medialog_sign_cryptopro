/*
 * Copyright(C) 2010 Крипто-Про, ООО
 *
 * Этот файл содержит информацию, являющуюся
 * собственностью компании Крипто-Про.
 *
 * Любая часть этого файла не может быть скопирована,
 * исправлена, переведена на другие языки,
 * локализована или модифицирована любым способом,
 * откомпилирована, передана по сети с или на
 * любую компьютерную систему без предварительного
 * заключения соглашения с компанией Крипто-Про.
 */

/*!
 * \file $RCSfile$
 * \version $Revision: 127051 $
 * \date $Date:: 2015-09-09 15:08:20 +0300#$
 * \author $Author: pav $
 *
 * \brief Обертки имперсонализации и защиты вокруг POSIX <dlfcn.h>
 *
 */

#ifndef sup_dlfcn_h_
#define sup_dlfcn_h_

#ifdef UNIX
    #include <dlfcn.h>

    #include "reader/support.h"
    #include "reader/sup_errno.h"
    #include "reader/sup_signal_nosig.h"

    #ifdef __cplusplus
    extern "C" {
    #endif
	#define support_dlopen(f,m)	dlopen((f),(m))
	SUPPORT_NOSIG(void *,
		support_, dlopen, (const char *file, int mode),
		(file, mode),
		NULL != ret,
		(EET_FTEXT(db_ctx, "%s(%s, %d) = %p fail %s(%d)"),
		SFUNC, file, mode,
		ret, SUP_STRERROR(serrno), serrno))
    #ifdef __cplusplus
    }
    #endif
#endif /* UNIX */
#endif /* sup_dlfcn_h_ */
