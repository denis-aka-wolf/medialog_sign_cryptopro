#include "reader.kit/gen_prj.h"
#include "reader/tchar.h"

#ifdef UNIX
#include "sup_prj.h"
#include <pwd.h>
#endif /* UNIX */
#include "reader/dprint2.h"
#include "reader/sup_syse.h"
#include "reader.kit/sup_sys.h"
#include "reader.kit/sup_lst.h"

#define SUPPORT_ITEMR(name,arg_list,call_list,type,err) \
    SUPDLL_ITEMT(support,name,arg_list,type,SUPDLL_NULL)
#define SUPPORT_ITEM(name,arg_list,call_list) \
    SUPDLL_ITEMT(support,name,arg_list,DWORD,SUPDLL_NULL)
#define SUPPORT_ITEMV(name,arg_list,call_list) \
    SUPDLL_ITEMT(support,name,arg_list,DWORD,SUPDLL_NULL)
#define SUPPORT_ITEMVL(name,arg_list,name2,last,call_list)
#define SUPPORT_ITEMRL(name,arg_list,name2,last,call_list,type,err)
#include "sup_def.h"
#undef SUPPORT_ITEMR
#undef SUPPORT_ITEM
#undef SUPPORT_ITEMV
#undef SUPPORT_ITEMVL
#undef SUPPORT_ITEMRL

SUPDLL_ITEMI_B_INSIDE(support)
#define SUPPORT_ITEMR(name,arg_list,call_list,type,err) \
    SUPDLL_ITEMI(support,name)
#define SUPPORT_ITEM(name,arg_list,call_list) \
    SUPDLL_ITEMI(sapr,name)
#define SUPPORT_ITEMV(name,arg_list,call_list) \
    SUPDLL_ITEMI(sapr,name)
#define SUPPORT_ITEMVL(name,arg_list,name2,last,call_list)
#define SUPPORT_ITEMRL(name,arg_list,name2,last,call_list,type,err)
#include "sup_def.h"
#undef SUPPORT_ITEMR
#undef SUPPORT_ITEM
#undef SUPPORT_ITEMV
#undef SUPPORT_ITEMVL
#undef SUPPORT_ITEMRL
SUPDLL_ITEMI_E(support)

static const TCHAR SUPPORT_DEFAULT_PATH[] = 
#ifdef UNIX
_TEXT( CSP_LIB_DIR "/librdrsup.so" );
#else /* UNIX */
#ifdef UNICODE
_TEXT( "cpsuprt.dll" );
#else // UNICODE
_TEXT( "cpsuprt_a.dll" );
#endif // UNICODE
#endif /* UNIX */

#ifdef _WIN32
void support_set_library(TSupModuleInstance support_ext_module)
{
    if (support_ext_module) {
        support_module = support_ext_module;
    }
}
#endif //_WIN32

#if defined UNIX
#define support_load_library_registry(x,y) support_load_dll(x,y)
#endif
SUPDLL_LOAD(support,SUPPORT_DEFAULT_PATH)
#if defined UNIX
#undef support_load_library_registry
#endif
SUPDLL_UNLOAD(support)

#define SUPPORT_ITEMR(name,arg_list,call_list,type,err) \
    SUPDLL_ITEMR2(support,name,arg_list,call_list,type,SUPDLL_NULL,err)
#define SUPPORT_ITEM(name,arg_list,call_list) \
    SUPDLL_ITEMR2(support,name,arg_list,call_list,DWORD,SUPDLL_NULL,(DWORD)ERROR_NOT_SUPPORTED) 
#define SUPPORT_ITEMV(name,arg_list,call_list) \
    SUPDLL_ITEMV(support,name,arg_list,call_list)
#define SUPPORT_ITEMVL(name,arg_list,name2,last,call_list) \
    SUPDLL_ITEMVL(support,name,arg_list,name2,last,call_list)
#define SUPPORT_ITEMRL(name,arg_list,name2,last,call_list,type,err) \
    SUPDLL_ITEMRL(support,name,arg_list,name2,last,call_list,type,err)

#include "sup_def.h"
