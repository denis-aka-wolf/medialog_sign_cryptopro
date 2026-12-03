// Аналогичное определение есть в файлe reader/include/reader/support_base_defs.h
// их надо держать в соответствии!
#if defined UNIX
#define NO_SUP_NOTIFICATOR
#define NO_SUP_WIZARD
#define NO_SUP_PROPERTIES
#endif // UNIX
SUPPORT_ITEM( support_resource_string, (TSupResourceInstance instance, size_t ids, TCHAR *dest, size_t *length ), ( instance, ids, dest, length ))
SUPPORT_ITEM( support_resource_string_local, (TSupResourceInstance instance, WORD language, size_t ids, TCHAR *dest, size_t *length), (instance, language, ids, dest, length))
#ifndef UNIX
SUPPORT_ITEM( support_resource_version_string, (const TCHAR *target, TSupResourceInstance instance, TCHAR *dest, size_t *length ), ( target, instance, dest, length ))
#endif
SUPPORT_ITEM(support_get_from_config_dialog_timeout, (BOOL is_global, int * start_timeout), (is_global, start_timeout))
SUPPORT_ITEM(support_set_to_config_dialog_timeout, (BOOL is_global, int * start_timeout), (is_global, start_timeout))
SUPPORT_ITEMV( support_get_dialog_timeouts, (int * start_timeout, int * show_timeout, int * resume_timeout), (start_timeout, show_timeout, resume_timeout))
SUPPORT_ITEM( support_registry_get_string, (const TCHAR *path, size_t *length, TCHAR *dest ), ( path, length, dest ))
SUPPORT_ITEM( support_registry_get_multi_string, (const TCHAR *path, size_t *length, TCHAR *dest ), ( path, length, dest ))
SUPPORT_ITEM( support_registry_put_string, (const TCHAR *path, const TCHAR *src ), ( path, src ))
SUPPORT_ITEM( support_registry_put_multi_string, (const TCHAR *path, const TCHAR *src ), ( path, src ))
SUPPORT_ITEM( support_registry_get_long, (const TCHAR *path, long *dest ), ( path, dest ))
SUPPORT_ITEM( support_registry_put_long, (const TCHAR *path, long src ), ( path, src ))
SUPPORT_ITEM( support_registry_get_long_long, (const TCHAR *path, long long *dest ), ( path, dest ))
SUPPORT_ITEM( support_registry_put_long_long, (const TCHAR *path, long long src ), ( path, src ))
SUPPORT_ITEM( support_registry_get_bool, (const TCHAR *path, int *dest ), ( path, dest ))
SUPPORT_ITEM( support_registry_put_bool, (const TCHAR *path, int src ), ( path, src ))
SUPPORT_ITEM( support_registry_get_hex, (const TCHAR *path, size_t *size, void *dest ), ( path, size, dest ))
SUPPORT_ITEM( support_registry_put_hex, (const TCHAR *path, size_t size, const void *src ), ( path, size, src ))
SUPPORT_ITEM( support_registry_check_access, ( const TCHAR *path, TSupAccess *access ), ( path, access ))
#if defined _WIN32
SUPPORT_ITEM( support_registry_put_acl, (const TCHAR *path, const void *src ), ( path, src ))
SUPPORT_ITEM( support_registry_put_sacl, (const TCHAR *path, const void *src ), ( path, src ))
SUPPORT_ITEM( support_registry_get_sdecr, ( const TCHAR *path, const DWORD secInfo, void * pSec, DWORD * pSecLen, long * pError ), (path, secInfo, pSec, pSecLen, pError ) )
SUPPORT_ITEM( support_registry_put_sdecr, ( const TCHAR *path, const DWORD secInfo, void * pSec, long * pError ), (path, secInfo, pSec, pError ) )
SUPPORT_ITEM( support_folder_get_sdecr, (const TCHAR *path, const DWORD secInfo, void * pSec, DWORD * pSecLen), (path, secInfo, pSec, pSecLen) )
SUPPORT_ITEM( support_folder_put_sdecr, (const TCHAR *path, const DWORD secInfo, void * pSec), (path, secInfo, pSec) )
#if !defined CSP_LITE
SUPPORT_ITEM( support_get_PP_KEYSET_SEC_DESCR, ( BYTE *pbData, DWORD *pdwDataLen), ( pbData, pdwDataLen ))
#endif	/* !CSP_LITE */
#endif	/* _WIN32 */
SUPPORT_ITEM( support_registry_put_section, (const TCHAR *path), (path))
SUPPORT_ITEM( support_registry_test_section, (const TCHAR *path ), ( path ))
SUPPORT_ITEM( support_registry_delete_param, (const TCHAR *path, const TCHAR *src ), ( path, src ))
SUPPORT_ITEM( support_registry_delete_section, (const TCHAR *path, const TCHAR *src ), ( path, src ))
SUPPORT_ITEM( support_registry_search_open, (const TCHAR *path, TSupportRegistrySearchContext **context, size_t *max_name, int subkey ), ( path, context, max_name, subkey ))
SUPPORT_ITEMR( support_registry_search_cmp, (TSupportRegistrySearchContext *dest, TSupportRegistrySearchContext *src ), ( dest, src ), int, -1)
SUPPORT_ITEM( support_registry_search_close, (TSupportRegistrySearchContext *context ), ( context ))
SUPPORT_ITEM( support_registry_value_cpy, (TSupportRegistrySearchValue **dest, const TSupportRegistrySearchValue *src ), ( dest, src ))
SUPPORT_ITEM( support_registry_get_param, (TSupportRegistrySearchContext *context, size_t length, TCHAR *dest ), ( context, length, dest ))
SUPPORT_ITEM( support_registry_type, ( const TCHAR *path, TSupType *type, size_t *size ), ( path, type, size ))
SUPPORT_ITEM( support_registry_search_next, ( TSupportRegistrySearchContext *context,TSupportRegistrySearchValue **right ), (context,right))
SUPPORT_ITEM( support_registry_find, ( const TCHAR *path, TSupportRegistrySearchValue **value ), ( path, value ) )
SUPPORT_ITEM( support_registry_value_free, ( TSupportRegistrySearchValue *src ), ( src ) )
SUPPORT_ITEM( support_registry_value_string, ( const TSupportRegistrySearchValue *src, size_t *length, TCHAR *dest ), ( src, length, dest ) )
SUPPORT_ITEM( support_registry_value_multi_string, ( const TSupportRegistrySearchValue *src, size_t *length, TCHAR *dest ), ( src, length, dest ) )
SUPPORT_ITEM( support_registry_value_long, ( const TSupportRegistrySearchValue *src, long *dest ), ( src, dest ) )
SUPPORT_ITEM( support_registry_value_long_long, ( const TSupportRegistrySearchValue *src, long long *dest ), ( src, dest ) )
SUPPORT_ITEM( support_registry_value_bool, ( const TSupportRegistrySearchValue *src, int *dest ), ( src, dest ) )
SUPPORT_ITEM( support_registry_value_hex, ( const TSupportRegistrySearchValue *src, size_t *size, void *dest ), ( src, size, dest ) )
SUPPORT_ITEM( support_registry_value_type, ( const TSupportRegistrySearchValue *src, TSupType *type, size_t *size ), ( src, type, size ) )
SUPPORT_ITEM( support_registry_value_name, ( const TSupportRegistrySearchValue *src, size_t *length, TCHAR *dest ), ( src, length, dest ) )
SUPPORT_ITEM( support_path2dir, ( const TCHAR *src, size_t *length, TCHAR *dest ), ( src, length, dest ))
SUPPORT_ITEM( support_default_internal_register_name, ( const TSupSysEContext *context, size_t *length, TCHAR *name, const TCHAR *connect ), (context, length, name, connect))
SUPPORT_ITEM( supsys_nickname, ( const TSupSysEContext *context, TSupSysNickname nickname ), ( context, nickname ))
SUPPORT_ITEM( supsys_name, ( const TSupSysEContext *context, size_t *length, TCHAR *name ), ( context, length, name ))
SUPPORT_ITEM( supsys_fun, ( const TSupSysEContext *context, unsigned fun ), ( context, fun ))
SUPPORT_ITEM( supsys_call, ( const TSupSysEContext *context, unsigned fun, TSupSysInfo *info ), ( context, fun, info ))
SUPPORT_ITEM( supsys_find_open_ext, ( const TSupSysEList *list, TSupSysEFind **context, TSupSysFindInfo *add_info, TSupSysFindValidFun valid_fun), ( list, context, add_info, valid_fun))
SUPPORT_ITEM( supsys_find_open_ext_cc, (const TSupSysEList *list, TSupSysEFind **context, TSupSysFindInfo *add_info, TSupSysFindValidFunCC valid_fun_cc), (list, context, add_info, valid_fun_cc))
SUPPORT_ITEM( supsys_find_open, (const TSupSysEList *list, TSupSysEFind **context), (list, context))
SUPPORT_ITEM( supsys_register, ( TSupSysEList *list, const TSupSysEHandle *handle, const TSupModuleInstance instance, unsigned flags, BOOL disabled_flag, BOOL no_register_flag, void *add_info, const TCHAR *name, const TCHAR *connect, const TCHAR *in_group_name, const TCHAR * path_to_item, TSupSysEContext **out ), ( list, handle, instance, flags, disabled_flag, no_register_flag, add_info, name, connect, in_group_name, path_to_item, out ))
SUPPORT_ITEMV( supsys_unregister, ( TSupSysEContext *context, int unload ), ( context, unload ))
SUPPORT_ITEM( supsys_get_string, (const TSupSysEContext* context, size_t block, size_t num, size_t* length, TCHAR* string), (context, block, num, length, string))
SUPPORT_ITEM( supsys_get_string_local, ( const TSupSysEContext *context, size_t block, size_t num, size_t *length, TCHAR *string ), ( context, block, num, length, string ))
SUPPORT_ITEM( supsys_unregister_all, ( TSupSysEList *list, int unload ), ( list, unload ))
SUPPORT_ITEM( supsys_find_next, ( TSupSysEFind *context, TSupSysEContext **ctx ), ( context, ctx ))
SUPPORT_ITEM( supsys_find_next_cc, (void * call_ctx, TSupSysEFind *context, TSupSysEContext **ctx), (call_ctx, context, ctx))
SUPPORT_ITEM( supsys_find_close, ( TSupSysEFind *context ), ( context ))
SUPPORT_ITEM( supsys_register_one, ( TSupSysEList *list, const TCHAR *reader ), ( list, reader ))
SUPPORT_ITEM( supsys_register_one_ext, ( TSupSysEList *list, const TCHAR *reader, unsigned flags ), ( list, reader, flags ))
SUPPORT_ITEM( supsys_register_module, ( TSupSysEList *list, const TCHAR *reader ), ( list, reader ))
SUPPORT_ITEM( supsys_register_all, ( TSupSysEList *list ), ( list ))
SUPPORT_ITEM( supsys_register_all_ext, ( TSupSysEList *list, unsigned flags ), ( list, flags ))
SUPPORT_ITEM( supsys_add_ctx_to_list, ( TSupSysEList *list, TSupSysEContext *context ), ( list, context ))
SUPPORT_ITEM( supsys_context_dup, ( const TSupSysEContext *src, TSupSysEContext **dest ), ( src, dest ))
SUPPORT_ITEM( supsys_context_free, ( TSupSysEContext *ctx ), ( ctx ))
SUPPORT_ITEM( supsys_flags, ( const TSupSysEContext *context, size_t type, size_t *quant, unsigned char *flags ), ( context, type, quant, flags ))
SUPPORT_ITEM( supsys_flag, ( const TSupSysEContext *context, size_t type, size_t num, int *flag ), ( context, type, num, flag ))
SUPPORT_ITEM( supsys_find_nickname, (const TSupSysEList *list, TSupSysNickname nickname, TSupSysEContext **ctx ), ( list, nickname, ctx ))
SUPPORT_ITEM( supsys_find_connect, (const TSupSysEList *list, TSupSysNickname nickname, const TCHAR *connect, TSupSysEContext **ctx ), ( list, nickname, connect, ctx ))
SUPPORT_ITEM( supsys_register_name, ( const TSupSysEContext *context, size_t *length, TCHAR *name ), ( context, length, name ))
SUPPORT_ITEM( supsys_applet_term, (const TSupSysEContext * context, TSupSysNickname applet_term), (context,  applet_term))
SUPPORT_ITEM( supsys_connect_current, ( const TSupSysEContext *context, size_t *length, TCHAR *name ), ( context, length, name ))
SUPPORT_ITEM( supsys_atr_current, ( const TSupSysEContext *context, BYTE* atr, size_t *length ), ( context, atr, length))
SUPPORT_ITEM( supsys_mask_current, ( const TSupSysEContext *context, BYTE* mask, size_t *length  ), ( context, mask, length))
SUPPORT_ITEM( supsys_filter_current, (const TSupSysEContext *context, BYTE *filter, size_t *length), ( context, filter, length))
SUPPORT_ITEM( supsys_clear_check_list, (const TSupSysEList* list), (list))
SUPPORT_ITEM( supsys_add_ctx_to_check_list, (const TSupSysEList* list, TSupSysEContext *context), (list, context))
SUPPORT_ITEM( supsys_get_item_marks, (const TSupSysEList* list, unsigned short * mark_out), (list, mark_out))
SUPPORT_ITEM( supsys_company, (const TSupSysEContext * context, size_t * company_len, TCHAR* company), (context, company_len, company))
SUPPORT_ITEM( supsys_load_connect, (TSupSysEList *list, unsigned registration_flags, BOOL disabled_flag, BOOL no_register_flag, const TCHAR *dll_name, const TCHAR *nickname, const TCHAR *path2connect, const TCHAR *connect, const TCHAR *in_group_name),(list, registration_flags, disabled_flag, no_register_flag, dll_name, nickname, path2connect, connect, in_group_name))

SUPPORT_ITEM( supsys_list_notificator, ( const TSupSysEList *list, TSupRegNotificator **notificator ), (list, notificator))
#ifndef NO_SUP_PROPERTIES
SUPPORT_ITEM( supsys_properties, ( HWND hwnd, const TCHAR* prov_name, TSupSysEContext *ctx ), ( hwnd, prov_name, ctx ))
SUPPORT_ITEM( supsys_wnd_configure, ( HWND hwnd, const TCHAR* prov_name, TSupSysEList *list, TSupSysWndEnable enabler, TSupSysWndLevel leveler ), ( hwnd, prov_name, list, enabler, leveler ))
#endif // !NO_SUP_PROPERTIES
#ifndef NO_SUP_WIZARD
SUPPORT_ITEM( supsys_add2_item, ( HWND hwnd, TSupSysEList *list, TSupSysEList *installed_list, TSupSysEContext **enabling ), ( hwnd, list, installed_list, enabling ))
#endif // !NO_SUP_WIZARD
#ifdef _WIN32
SUPPORT_ITEM( supsys_icon, ( const TSupSysEContext *context, TSupIconHandle *icon_handle ), ( context, icon_handle ))
SUPPORT_ITEM( supsys_icons, ( const TSupSysEContext *context, TSupIcon *icons, int iconnum ), ( context, icons, iconnum ))
SUPPORT_ITEM( support_net_2_icon, (void* hwnd, LPBYTE pb_data, DWORD dw_size, TSupIconHandle* result), (hwnd, pb_data, dw_size, result))
SUPPORT_ITEM( support_icon_2_net, (void* hwnd, TSupIconHandle icon, LPBYTE pb_data, DWORD * dw_size), (hwnd, icon, pb_data, dw_size))
SUPPORT_ITEM( support_resource_bitmap, (TSupResourceInstance instance, size_t idb, TSupBitMap *dest ), ( instance, idb, dest ))
SUPPORT_ITEM( support_icon_free, ( TSupIcon icon ), ( icon ))
SUPPORT_ITEM( support_bitmap_free, ( TSupBitMap bitmap ), ( bitmap ))
SUPPORT_ITEM( support_mutex_open_fun, (TSupportMutex *mutex, const TCHAR *name), (mutex,name))
#endif /* _WIN32 */
#ifndef NO_SUP_NOTIFICATOR
SUPPORT_ITEM( support_registry_notify_set, (const TCHAR *path, unsigned flags, TSupRegNotificator **notificator ), (path, flags, notificator ))
SUPPORT_ITEM( support_registry_notify_done, (TSupRegNotificator *notificator), (notificator))
SUPPORT_ITEM( support_registry_notify_is, (TSupRegNotificator *notificator), (notificator))
#endif // NO_SUP_NOTIFICATOR
SUPPORT_ITEM( supsys_enable, ( TSupSysEContext *ctx, const TCHAR *connect, const TCHAR *name, int enabling ), ( ctx, connect, name, enabling ))
SUPPORT_ITEM( supsys_parse_internal_name, ( const TSupSysEList *list, const TCHAR *name, TSupSysEContext **context ), ( list, name, context ))
SUPPORT_ITEM( supsys_connect, ( TSupSysEContext *context ), ( context ))
SUPPORT_ITEM( supsys_disconnect, ( TSupSysEContext *context ), ( context ))
SUPPORT_ITEM( supsys_register_start, ( TSupSysEList **list, const TSupSysFunctionTable *handle ), ( list, handle ))
#ifdef _WIN32
SUPPORT_ITEM( hex_line_class_create, (TSupModuleInstance hInstance), (hInstance))
SUPPORT_ITEM( hex_line_class_done, (TSupModuleInstance hInstance), (hInstance))
SUPPORT_ITEM( word_line_class_create, (TSupModuleInstance hInstance), (hInstance))
SUPPORT_ITEM( word_line_class_done, (TSupModuleInstance hInstance), (hInstance))
SUPPORT_ITEM( create_thread_same_rights, ( TSupFun fun, void* info, HANDLE *thread ), ( fun, info, thread ))
SUPPORT_ITEM( support_wnd_store_window_placement, ( HWND hwnd, const TCHAR *place ), ( hwnd, place ))
SUPPORT_ITEM( support_wnd_store_window_size, ( HWND hwnd, const TCHAR *place ), ( hwnd, place ))
SUPPORT_ITEM( support_wnd_set_window_placement, ( HWND hwnd, const TCHAR *place ), ( hwnd, place ))
SUPPORT_ITEM( support_wnd_set_window_size, ( HWND hwnd, const TCHAR *place ), ( hwnd, place ))
SUPPORT_ITEMV(support_wnd_set_seconds_remind_on_item, (HWND hwnd, int item, int sec_remind), (hwnd, item, sec_remind))
SUPPORT_ITEM( support_wnd_set_time, ( HWND hwnd, int item, time_t time ), ( hwnd, item, time ))
SUPPORT_ITEM( support_wnd_make_hook, (HWND dialog, UINT message, HANDLE * hook_handle), (dialog, message, hook_handle))
SUPPORT_ITEMV( support_wnd_free_hook, (HANDLE hook_handle), (hook_handle))
SUPPORT_ITEM( support_renew_dialog_timer, (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, TSupResumeTimeStruct * resume_info, int max_show_time, int * time), (hwnd, message, wParam, lParam, resume_info, max_show_time, time))
SUPPORT_ITEMR(support_wnd_dialog_box_param, (HINSTANCE hInstance, LPCTSTR lpTemplateName, HWND hWndParent, DLGPROC lpDialogFunc, LPARAM dwInitParam), (hInstance, lpTemplateName, hWndParent, lpDialogFunc, dwInitParam), INT_PTR, -1)
SUPPORT_ITEMR( support_wnd_dialog_box_param_local, ( HINSTANCE hInstance, WORD wLanguage, LPCTSTR lpTemplateName, HWND hWndParent, DLGPROC lpDialogFunc, LPARAM dwInitParam ), ( hInstance, wLanguage, lpTemplateName, hWndParent, lpDialogFunc, dwInitParam ), INT_PTR, -1)
SUPPORT_ITEMR( support_wnd_language_get, (), (), WORD, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT))
#else
SUPPORT_ITEMR( support_wnd_language_get, (), (), WORD, 0x0000)
#endif /* _WIN32 */
SUPPORT_ITEM( support_wnd_language_update, (), ())
SUPPORT_ITEM( support_wnd_language_done, (), ())
SUPPORT_ITEM( support_opendir, ( const TCHAR *src, size_t *max_path, TSupFileEnum **ctx ), ( src, max_path, ctx ))
SUPPORT_ITEM( support_nextent, ( TSupFileEnum *ctx, TCHAR *name, TSupFileType *type ), ( ctx, name, type ))
SUPPORT_ITEM( support_closedir, ( TSupFileEnum *ctx ), ( ctx ))
SUPPORT_ITEM( support_user_id, ( size_t *length, TCHAR *dest ), ( length, dest ))
SUPPORT_ITEM( support_is_system_user_id, (TCHAR *src), (src))
#if defined UNIX && !defined CSP_LITE
SUPPORT_ITEM( support_user_id_ex, ( size_t *length, TCHAR *dest, uid_t *euid, uid_t *egid ), ( length, dest, euid, egid ))
SUPPORT_ITEM( support_impersonate_user_by_uids, ( uid_t euid, uid_t egid ), ( euid, egid ))
#endif /* UNIX && !CSP_LITE */
SUPPORT_ITEM( support_impersonate_user, ( const TCHAR *id ), ( id ))
SUPPORT_ITEM( support_revert_to_self, (void), ())
SUPPORT_ITEM( support_user_name, (TCHAR *name,size_t *length), (name,length))
SUPPORT_ITEM( support_thread_actualize_uids, (void), ())
SUPPORT_ITEM( support_thread_deactualize_uids, (void), ())
SUPPORT_ITEM( support_gettimeofday, (struct timeval * stv), (stv))
SUPPORT_ITEM( support_time_set, (struct timeval * tv_res, long secs), (tv_res, secs))
SUPPORT_ITEM( support_time_sub, (const struct timeval * tv1, const struct timeval * tv2, struct timeval * tv_res, int* cmp), (tv1, tv2, tv_res, cmp))
SUPPORT_ITEM( support_time_add, (const struct timeval * tv1, const struct timeval * tv2, struct timeval * tv_res), (tv1, tv2, tv_res))
#ifdef UNIX
SUPPORT_ITEMR( support_mutex_init_recursive, (pthread_mutex_t *m), (m), int, -1)
SUPPORT_ITEMR( ubi_mutex_open, (ubi_named_mutex_t **ubi_mutex, const char *name, int f), (ubi_mutex, name, f), int, -1)
SUPPORT_ITEMR( ubi_mutex_close, (ubi_named_mutex_t *ubi_mutex), (ubi_mutex), int, -1)
SUPPORT_ITEMR( ubi_mutex_lock, (ubi_named_mutex_t *ubi_mutex), (ubi_mutex), int, -1)
SUPPORT_ITEMR( ubi_mutex_unlock, (ubi_named_mutex_t *ubi_mutex), (ubi_mutex), int, -1)
#else
SUPPORT_ITEMR( CRWLock_Initialize, (CRWLock * lock, void *arg), (lock, arg), int, 0 )
SUPPORT_ITEM( CRWLock_Cleanup, (CRWLock * lock), (lock) )
SUPPORT_ITEM( CRWLock_Claim, (CRWLock * lock, CRWLockMode mode), (lock,mode) )
SUPPORT_ITEM( CRWLock_Release, (CRWLock * lock, CRWLockMode mode), (lock,mode) )
#endif /* UNIX */

SUPPORT_ITEM( support_time2tm, ( support_timeval * tv_src, struct tm * tm_dest ), ( tv_src, tm_dest ) )
SUPPORT_ITEM( support_tm2time, ( struct tm * tm_src, support_timeval * tv_dest ), ( tm_src, tv_dest ) )

#if defined _WIN32
SUPPORT_ITEM( support_shared_memory_create, ( TSupportSharedMemory **shared, const TCHAR *shared_name, const TCHAR *lock_name, size_t sizeof_shared ), ( shared, shared_name, lock_name, sizeof_shared ))
SUPPORT_ITEM( support_shared_memory_remove, ( TSupportSharedMemory *shared ), (shared))
SUPPORT_ITEMR( support_shared_memory_lock, ( TSupportSharedMemory *shared ), (shared), void*, NULL )
SUPPORT_ITEM( support_shared_memory_unlock, ( TSupportSharedMemory *shared ), (shared))
#endif	/* _WIN32 */

SUPPORT_ITEMR( support_print_is, ( TSupportDbContext* ctx, unsigned when ), (ctx, when ), int, 0)
SUPPORT_ITEM( support_print_init_ex, ( TSupportDbContext* ctx, size_t * sz, void *info, const DCHAR *module, unsigned level, unsigned format, support_print_str_callback *dprint_str, support_print_str_callback *eprint_str, support_print_str_callback *cprint_str, support_print_str_callback *elprint_str, support_print_str_ex_callback *dprint_str_ex, support_print_str_ex_callback *eprint_str_ex, support_print_str_ex_callback *cprint_str_ex, support_print_str_ex_callback *elprint_str_ex, support_get_thread_id_callback *get_thread_id, void * callback_arg ), (ctx, sz, info, module, level, format, dprint_str, eprint_str, cprint_str, elprint_str, dprint_str_ex, eprint_str_ex, cprint_str_ex, elprint_str_ex, get_thread_id, callback_arg))
SUPPORT_ITEMR( support_print_init, ( void *info, const DCHAR *module, unsigned level, unsigned format ), (info, module, level, format), TSupportDbContext*, 0)

SUPPORT_ITEM(support_print_init_ex2, (TSupportDbContext* ctx, size_t * sz, void *info, const DCHAR *module, unsigned level, unsigned format, support_print_str2_callback *dprint_str2, support_print_str2_callback *eprint_str2, support_print_str2_callback *cprint_str2, support_print_str2_callback *elprint_str2, support_print_str2_callback *tprint_str2, support_get_thread_id_callback *get_thread_id, void * callback_arg), (ctx, sz, info, module, level, format, dprint_str2, eprint_str2, cprint_str2, elprint_str2, tprint_str2, get_thread_id, callback_arg))
SUPPORT_ITEMR(support_print_init2, (void *info, const DCHAR *module, unsigned level, unsigned format), (info, module, level, format), TSupportDbContext*, 0)

SUPPORT_ITEM( support_print_done_ex, ( TSupportDbContext* ctx ), ( ctx ))
SUPPORT_ITEM( support_print_done, ( TSupportDbContext* ctx ), ( ctx ))
SUPPORT_ITEM( support_dprint_print, ( TSupportDbContext* ctx, const DCHAR *str, const DCHAR *file, int line, const DCHAR *func, va_list args), (ctx, str, file, line, func, args))
SUPPORT_ITEM( support_dprint_hex, ( TSupportDbContext *ctx, const DCHAR *file, int line, const DCHAR *func, const DCHAR *msg, void *info, size_t size ), ( ctx, file, line, func, msg, info, size ))
SUPPORT_ITEMVL( support_dprint_print_, ( TSupportDbContext* ctx, const DCHAR *str, const DCHAR *file, int line, const DCHAR *func, ... ), support_dprint_print, func, ( ctx, str, file, line, func, valist ))

SUPPORT_ITEM( support_cprint_print, ( TSupportDbContext* ctx, const DCHAR *str, const DCHAR *file, int line, const DCHAR *func, va_list args), (ctx, str, file, line, func, args))
SUPPORT_ITEM( support_cprint_hex, ( TSupportDbContext *ctx, const DCHAR *file, int line, const DCHAR *func, const DCHAR *msg, void *info, size_t size ), ( ctx, file, line, func, msg, info, size ))
SUPPORT_ITEMVL( support_cprint_print_, ( TSupportDbContext* ctx, const DCHAR *str, const DCHAR *file, int line, const DCHAR *func, ... ), support_cprint_print, func, ( ctx, str, file, line, func, valist ))

SUPPORT_ITEM( support_eprint_print, ( TSupportDbContext* ctx, const DCHAR *str, const DCHAR *file, int line, const DCHAR *func, va_list args), (ctx, str, file, line, func, args))
SUPPORT_ITEM( support_eprint_hex, ( TSupportDbContext *ctx, const DCHAR *file, int line, const DCHAR *func, const DCHAR *msg, void *info, size_t size ), ( ctx, file, line, func, msg, info, size ))
SUPPORT_ITEMVL( support_eprint_print_, ( TSupportDbContext* ctx, const DCHAR *str, const DCHAR *file, int line, const DCHAR *func, ... ), support_eprint_print, func, ( ctx, str, file, line, func, valist ))

SUPPORT_ITEM( support_elprint_print, ( TSupportDbContext* ctx, const DCHAR *str, const DCHAR *file, int line, const DCHAR *func, va_list args), (ctx, str, file, line, func, args))
SUPPORT_ITEM( support_elprint_hex, ( TSupportDbContext *ctx, const DCHAR *file, int line, const DCHAR *func, const DCHAR *msg, void *info, size_t size ), ( ctx, file, line, func, msg, info, size ))
SUPPORT_ITEMVL( support_elprint_print_, ( TSupportDbContext* ctx, const DCHAR *str, const DCHAR *file, int line, const DCHAR *func, ... ), support_elprint_print, func, ( ctx, str, file, line, func, valist ))

SUPPORT_ITEM(support_print, (TSupportDbContext* ctx, int level, const DCHAR *str, void *info, size_t size, const DCHAR *file, int line, const DCHAR *func, va_list args), (ctx, level, str, info, size, file, line, func, args))

SUPPORT_ITEM( support_set_thread_specific, (unsigned int key, const void * ptr, void **old_ptr), (key, ptr, old_ptr))
SUPPORT_ITEMR( support_get_thread_specific, (unsigned int key), (key), void*, 0 )
SUPPORT_ITEM( support_tskey_create, (unsigned int* key), (key))
SUPPORT_ITEM( support_tskey_delete, (unsigned int key), (key))

SUPPORT_ITEM( support_register_checksum_block, (const char *module_name, const char *block_name, const void *block_ptr, size_t block_length, const void *checksum), (module_name, block_name, block_ptr, block_length, checksum))
SUPPORT_ITEM( support_unregister_checksum_block, (const char * module_name, const void * block_ptr, size_t block_length), (module_name, block_ptr, block_length))
SUPPORT_ITEM( support_is_checksum_block_registered, (const char * module_name, const void * block_ptr, size_t block_length), (module_name, block_ptr, block_length))
SUPPORT_ITEM( support_free_all_checksum_blocks, (), ())
SUPPORT_ITEM( support_register_csm_module, (const char *module_name), (module_name))
SUPPORT_ITEM( support_is_csm_module_registered, (const char *module_name), (module_name))
SUPPORT_ITEM( support_unregister_csm_module, (const char *module_name), (module_name))
SUPPORT_ITEM( support_verify_blocks, ( support_checksum_callback_t *callback, void * arg), (callback, arg))
SUPPORT_ITEM( support_regex_match, (const TCHAR* str, const TCHAR* regex, BOOL* regex_match), (str, regex, regex_match))

SUPPORT_ITEMR( supsys_owner_context, ( const TSupSysEContext *context ), (context), TSupSysEContext*, NULL)

SUPPORT_ITEMV(support_lckrec_push_slr_impl, 
		(void *pvLock, slr_pfDestruct_t pfUnlock), 
		(pvLock, pfUnlock))

		SUPPORT_ITEMV(support_lckrec_pop_slr_impl,
		(void *pvLock), 
		(pvLock))

		SUPPORT_ITEM(support_lckrec_check_slr_impl,
		(unsigned uDntAbr, unsigned uBottom), 
		(uDntAbr, uBottom))

		SUPPORT_ITEM(support_lckrec_flush_slr_impl,
		(unsigned uDntAbr, unsigned uBottom), 
		(uDntAbr, uBottom))

		SUPPORT_ITEMR(support_lckrec_top_slr_impl,
		(void), 
		(),
	    unsigned, 0)
	    
/* ещё один имитатор реестра */
SUPPORT_ITEM( usenewreg, (void), ())
SUPPORT_ITEM( rlsnewreg, (void), ())
SUPPORT_ITEM( isnewreg, (void), ())
