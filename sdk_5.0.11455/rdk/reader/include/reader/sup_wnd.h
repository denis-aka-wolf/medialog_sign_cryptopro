#ifndef _READER_SUPPORT_SUP_WND_H
#define _READER_SUPPORT_SUP_WND_H

#ifdef UNIX
#error ”ма не приложу, зачем этот файл на UNIX-е
#endif // UNIX

#include "reader/support.h"
#include <windows.h>
#include <windowsx.h>

#if defined( __cplusplus )
extern "C" {
#endif

#define DECLARE_DLGPROC(name) INT_PTR CALLBACK name##_dlg_proc (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
#define DECLARE_ON_INIT_DIALOG(name) BOOL name##_on_init_dialog (HWND hwnd, HWND hwndFocus, LPARAM lParam)
#define DECLARE_ON_NOTIFY(name) LRESULT name##_on_notify (HWND hwnd, int idFrom, LPNMHDR pnmhdr)
#define DECLARE_ON_COMMAND(name) void name##_on_command (HWND hwnd, int id, HWND hwndCtl, UINT codeNotify)
#define DECLARE_ON_SET_CURSOR(name) BOOL name##_on_set_cursor(HWND hwnd, HWND hwndCursor, UINT codeHitTest, UINT msg)
#define DECLARE_ON_TIMER(name) void name##_on_timer(HWND hwnd, UINT id)
#define DECLARE_ON_SYSCOLORCHANGE(name) void name##_on_syscolorchange(HWND hwnd)
#define DECLARE_ON_SIZE(name) void name##_on_size(HWND hwnd, UINT state, int cx, int cy)
#define DECLARE_ON_GETMINMAXINFO(name) void name##_on_get_min_max_info(HWND hwnd, LPMINMAXINFO lpMinMaxInfo)
#define DECLARE_ON_LBUTTONUP(name) void name##_on_lbuttonup(HWND hwnd, int x, int y, UINT keyFlags)
#define DECLARE_ON_RBUTTONUP(name) void name##_on_rbuttonup(HWND hwnd, int x, int y, UINT keyFlags)
#define DECLARE_ON_MOUSEMOVE(name) void name##_on_mousemove(HWND hwnd, int x, int y, UINT keyFlags)
#define DECLARE_ON_HOTKEY(name) void name##_on_hotkey(HWND hwnd, int idHotKey, UINT fuModifiers, UINT vk)
#define DECLARE_ON_DESTROY(name) void name##_on_destroy(HWND hwnd)
#define DECLARE_ON_CTL_COLOR(name) HBRUSH name##_on_ctl_color(HWND hwnd, HDC hdc, HWND hwndChild, int type)
#define DECLARE_ON_SETTING_CHANGE(name) void name##_on_setting_change(HWND hwnd, UINT uiAction, LPCTSTR lpszSectionName)
#define DECLARE_ON_DELETEITEM(name) void name##_on_deleteitem(HWND hwnd, const DELETEITEMSTRUCT * lpDeleteItem)

#if defined(_WIN32) && !defined(_WIN64)
// »з-за ошибок в системных заголовках (которые заключаютс€ в следующем:
// дл€ _WIN32 ‘ункции SetWindowLongPtrX переопределены на SetWindowLongX,
// а у последних последний параметр имеет тип LONG, а не LONG_PTR)
// везде при 32-битной компил€ции выдаютс€ 64-битные предупреждени€.
// Ёти предупреждени€ не имеют здесь никакого смысла, но нужно,
// чтобы все было чисто. “.к. € не хочу отключать совсем 64-битные
// предупреждени€, то исправл€ю ошибку здесь.
#undef SetWindowLongPtrA
#undef SetWindowLongPtrW
#undef SetWindowLongPtr

#define SetWindowLongPtrA(hWnd,nIndex,dwNewLong) SetWindowLongA(hWnd,nIndex,(LONG)(dwNewLong))
#define SetWindowLongPtrW(hWnd,nIndex,dwNewLong) SetWindowLongW(hWnd,nIndex,(LONG)(dwNewLong))
#ifdef UNICODE
#define SetWindowLongPtr  SetWindowLongPtrW
#else
#define SetWindowLongPtr  SetWindowLongPtrA
#endif // !UNICODE

#undef GetWindowLongPtrA
#undef GetWindowLongPtrW
#undef GetWindowLongPtr

#define GetWindowLongPtrA (LONG_PTR)GetWindowLongA
#define GetWindowLongPtrW (LONG_PTR)GetWindowLongW
#ifdef UNICODE
#define GetWindowLongPtr  GetWindowLongPtrW
#else
#define GetWindowLongPtr  GetWindowLongPtrA
#endif // !UNICODE

#undef SetClassLongPtrA
#undef SetClassLongPtrW
#undef SetClassLongPtr

#define SetClassLongPtrA(hWnd,nIndex,dwNewLong) SetClassLongA(hWnd,nIndex,(LONG)(dwNewLong))
#define SetClassLongPtrW(hWnd,nIndex,dwNewLong) SetClassLongW(hWnd,nIndex,(LONG)(dwNewLong))
#ifdef UNICODE
#define SetClassLongPtr  SetClassLongPtrW
#else
#define SetClassLongPtr  SetClassLongPtrA
#endif // !UNICODE

#undef GetClassLongPtrA
#undef GetClassLongPtrW
#undef GetClassLongPtr

#define GetClassLongPtrA (LONG_PTR)GetClassLongA
#define GetClassLongPtrW (LONG_PTR)GetClassLongW
#ifdef UNICODE
#define GetClassLongPtr  GetClassLongPtrW
#else
#define GetClassLongPtr  GetClassLongPtrA
#endif // !UNICODE

#endif // _WIN32

#define ENABLE_BUTTON(hDlg,idCtrl,bVal) EnableDlgItem(hDlg,idCtrl,bVal)
#define IS_BUTTON_ENABLED(hDlg,idCtrl) IsDlgItemEnabled(hDlg,idCtrl)
#define SHOW_BUTTON(hDlg,idCtrl,bVal) ShowDlgItem(hDlg,idCtrl,bVal)

#define GetUserWindowLong(hWnd)    GetWindowLongPtr(hWnd, DWLP_USER)
#define GetUserWindowLongWnd(hWnd) GetWindowLongPtr(hWnd, GWLP_WNDPROC)

#define SetResultWindowLong(hWnd,dwNewLong) SetWindowLongPtr(hWnd,DWLP_MSGRESULT,dwNewLong)
#define SetUserWindowLong(hWnd,dwNewLong)   SetWindowLongPtr(hWnd,DWLP_USER,dwNewLong)
#define SetWindowProcLong(hWnd,dwNewLong)   SetWindowLongPtr(hWnd,GWLP_WNDPROC,dwNewLong)

#define SetCursorClassLong(hWnd,dwNewLong)  SetClassLongPtr(hWnd,GCLP_HCURSOR,dwNewLong)

#define GetDlgItemTextLength(hDlg,nIDDlgItem) \
    SendDlgItemMessage(hDlg,nIDDlgItem,WM_GETTEXTLENGTH,0,0)

DWORD support_wnd_store_window_placement(
    HWND hwnd, const TCHAR *place );
DWORD support_wnd_store_window_size(
    HWND hwnd, const TCHAR *place );
DWORD support_wnd_set_window_placement( 
    HWND hwnd, const TCHAR *place );
DWORD support_wnd_set_window_size( 
    HWND hwnd, const TCHAR *place );

DWORD support_wnd_set_time( HWND hwnd, int item, 
    time_t t );
#define SET_TIMER_REMAIN(hwnd,context_time,nIdStatic,idTimer,uTimeOut) \
    support_wnd_set_time(hwnd,nIdStatic,context_time); \
    if( (context_time) > 0 ) { \
	SetTimer( hwnd, idTimer, uTimeOut, NULL ); \
    }
#define KILL_TIMER_REMAIN(hwnd,nIdStatic) KillTimer(hwnd,nIdStatic)

#define support_wnd_get_message_time(hDlg) GetMessageTime()

INT_PTR support_wnd_dialog_box_param(HINSTANCE hInstance, LPCTSTR lpTemplateName, HWND hWndParent, DLGPROC lpDialogFunc, LPARAM dwInitParam);
INT_PTR support_wnd_dialog_box_param_local(HINSTANCE hInstance, WORD wLanguage, LPCTSTR lpTemplateName, HWND hWndParent, DLGPROC lpDialogFunc, LPARAM dwInitParam);
DWORD support_resource_string_local(TSupResourceInstance instance, WORD language, size_t ids, TCHAR *dest, size_t *length);

DWORD support_wnd_make_hook(HWND dialog, UINT message, HANDLE * hook_handle);
void support_wnd_free_hook(HANDLE hook_handle);
DWORD support_renew_timer(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, TSupResumeTimeStruct * resume_info, int max_show_time, int * time);

LPCDLGTEMPLATE support_wnd_load_dialog_template( 
    HINSTANCE hInstance, LPCTSTR lpTemplateName, HWND hWndParent);

BOOL __inline EnableDlgItem( HWND hDlg, int idCtrl, BOOL bVal )
{
    return EnableWindow( GetDlgItem( hDlg, idCtrl ), bVal );
}
BOOL __inline IsDlgItemEnabled(HWND hDlg, int idCtrl )
{
    return IsWindowEnabled( GetDlgItem( hDlg, idCtrl ) );
}
BOOL __inline ShowDlgItem( HWND hDlg, int idCtrl, BOOL bShow )
{
    return ShowWindow( GetDlgItem(hDlg, idCtrl ),
	bShow ? SW_SHOW : SW_HIDE );
}

#define HANDLE_MSG(hwnd, message, fn)    \
    case (message): return HANDLE_##message((hwnd), (wParam), (lParam), (fn))

#if defined( __cplusplus )
}
#endif

#endif /* _READER_SUPPORT_SUP_WND_H */
