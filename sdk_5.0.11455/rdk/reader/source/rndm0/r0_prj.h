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
 * $Id: r0_prj.h 135847 2016-03-16 09:11:38Z dim $
 ****/

#if !defined _READER_RNDM_RNDM0_R0_PRJ_H
#define _READER_RNDM_RNDM0_R0_PRJ_H 

#include "reader.kit/gen_prj.h"
#include "reader/rndm.h"
#include "reader.kit/rndm_sys.h"

#if defined( _USRDLL )
#define _RNDM0_DECL _STDEXP_DECL
#endif /* _USRDLL */

#include "reader/r0.h"
#if !defined _WIN32
#include "rndm0_rc.h"
#endif /* _WIN32 */

#if defined( _RESOURCE ) || !defined ( SUPPORT_RESOURCE_STD )
extern HINSTANCE RNDM0_DLL_INSTANCE;
#endif /* _RESOURCE || !SUPPORT_RESOURCE_STD */

#endif /* !_READER_RNDM_RNDM0_R0_PRJ_H */
