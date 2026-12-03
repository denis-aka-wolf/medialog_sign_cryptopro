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
 * $Id: hvisdef_prj.h 135847 2016-03-16 09:11:38Z dim $
 ****/

#if !defined _READER_HVIS_HVDEF_HVISDEF_PRJ_H
#define _READER_HVIS_HVDEF_HVISDEF_PRJ_H 

#include "reader.kit/gen_prj.h"
#ifdef UNIX
#include "CSP_WinDef.h"
#include "CSP_WinBase.h"
#include "CSP_WinCrypt.h"
#else
#include <Windows.h>
#endif
#include "reader/support.h"
#include "reader/tchar.h"
#include "visualizer.h"
#include "reader.kit/hvis_sys.h"

#if defined( _USRDLL )
#define _HVDEF_DECL _STDEXP_DECL
#endif /* _USRDLL */

#include "hvisdef.h"
#if !defined _WIN32
#include "hvisdef_rc.h"
#endif /* _WIN32 */

#if defined( _RESOURCE ) || !defined ( SUPPORT_RESOURCE_STD )
extern HINSTANCE HVDEF_DLL_INSTANCE;
#endif /* _RESOURCE || !SUPPORT_RESOURCE_STD */

#endif /* !_READER_HVIS_HVDEF_HVISDEF_PRJ_H */
