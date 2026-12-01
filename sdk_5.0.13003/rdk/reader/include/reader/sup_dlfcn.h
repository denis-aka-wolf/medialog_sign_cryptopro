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
 * \version $Revision: 228568 $
 * \date $Date:: 2021-06-07 11:53:47 +0300#$
 * \author $Author: frolov $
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
/*
    Note: логирование внутри support_n_dlopen никогда не происходит:
    макрос SUPPORT_NOSIG логирует, смотря на errno, а dlopen не устанавливает его при ошибке (у него dlerror() для этого)
    Это не плохо, т.к. ошибки загрузки библиотеки обрабатываются уровнем выше в support_load_dll
*/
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
