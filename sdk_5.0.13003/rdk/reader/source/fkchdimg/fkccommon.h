#ifndef FKC_COMMON_H_INDLUDED
#define FKC_COMMON_H_INDLUDED
#include "fkchdimgint.h"

DWORD common_info_name(
    const TCHAR* name,
    TSupSysInfo *info
);
 
static SUP_INLINE size_t GetLengthByAlgid(DWORD group_id)
{
    switch (group_id) {
	case RDR_FKC_IDG_CP_B_PARAMSET:
	case RDR_FKC_IDG_CP_C_PARAMSET:
	case RDR_FKC_IDG_CP_A_PARAMSET:
	case RDR_FKC_IDG_CP_A_256_PARAMSET:
	    return RDR_FKC_COORD_SIZE_256;
	case RDR_FKC_IDG_CP_OPTIONAL_512_PARAMSET:
	case RDR_FKC_IDG_CP_A_512_PARAMSET:
	case RDR_FKC_IDG_CP_B_512_PARAMSET:
	case RDR_FKC_IDG_CP_C_512_PARAMSET:
	    return RDR_FKC_COORD_SIZE_512;
	default:
	    return 0;
    }
}

DWORD common_fkc_info_flags(TSupSysContext* context, TSupSysInfo * info);
DWORD common_fkc_call(TSupSysContext* context, TSupSysInfo* info);
DWORD common_fkc_set_sm_state(TSupSysContext *context,
    TSupSysInfo *info);

DWORD common_fkc_context_dup(
    TSupSysContext *context,
    TSupSysInfo *info);

DWORD common_fkc_context_free(TSupSysContext *context, TSupSysInfo *info);

DWORD common_fkc_unregister(
    TSupSysContext *context,
    TSupSysInfo *info);

DWORD common_fkc_register(
    TSupSysContext *context,
    TSupSysInfo *info);

DWORD common_fkc_info_folder_enum_close(TSupSysContext *context, TSupSysInfo *info);

DWORD common_fkc_info_folder_enum_next(TSupSysContext *context, TSupSysInfo *info);

BYTE* getTLV(BYTE T, BYTE* buf, size_t size, size_t* pL);

DWORD common_fkc_info_instance(
    TSupSysContext *context,
    TSupSysInfo *info);

DWORD common_fkc_connect_carrier(TSupSysContext *context, TSupSysInfo* info, unsigned int applet_count);

DWORD common_fkc_folder_close(TSupSysContext* context, TSupSysInfo * info);

DWORD common_fkc_length(TSupSysContext* context, TSupSysInfo * info);
#endif //FKC_COMMON_H_INDLUDED
