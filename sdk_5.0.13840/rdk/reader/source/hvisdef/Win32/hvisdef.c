#include "hvisdef_prj.h"
#include "reader/sup_wnd.h"
#include "hvisdefrc.h"
#include "hvisdef_rc.h"

#include <Msi.h>

#ifndef NO_TIMER_REMAIN
#define TIME_TICK (WM_USER + 101)

#define WM_MY_HOOK_MESSAGE ((WM_USER)+0x204)

typedef struct CPUIMessageParam_
{
    HANDLE hook;
    TSupResumeTimeStruct resume_info;
    int time; /*!< Время, оставшееся до закрытия окна. */
    int max_show_time;
    THVDefContext * info;
    DWORD hresult;
} CPUIMessageParam;

#else // NO_TIMER_REMAIN

typedef struct CPUIMessageParam_
{
    THVDefContext * info;
    HRESULT hresult;
} CPUIMessageParam;

#endif // NO_TIMER_REMAIN

//#include "csprc.h" // Для IDD_DIALOG_WARNING и IDC_STATIC_WARNING
//#include "rdr_rc.h"

static DECLARE_ON_INIT_DIALOG(hvisdef);
static DECLARE_ON_COMMAND(hvisdef);
#ifndef NO_TIMER_REMAIN
static DECLARE_ON_TIMER(hvisdef);
#endif // NO_TIMER_REMAIN
static DECLARE_DLGPROC(hvisdef);

static const TCHAR cpui_msg_path_place[] = _TEXT("\\local\\KeyDevices\\HVisDlg");

DWORD hvisdef_display_question(THVDefContext * info)
{
    INT_PTR ret;
    CPUIMessageParam param;
    DWORD idd;

    param.hook = NULL;
#ifndef NO_TIMER_REMAIN
    support_get_dialog_timeouts(&param.time, &param.max_show_time, &param.resume_info.max_resume_time);
#endif // NO_TIMER_REMAIN
    param.resume_info.timer_id = IDCANCEL;
    param.info = info;
    param.hresult = S_OK;
    idd = info->window_str == NULL ? IDD_DIALOG_ASK_SMALL : IDD_DIALOG_ASK;

    ret = support_wnd_dialog_box_param_local(HVDEF_DLL_INSTANCE, info->language, MAKEINTRESOURCE(idd), info->parent, hvisdef_dlg_proc, (LPARAM)&param);

    if (param.hook) support_wnd_free_hook(param.hook);

    if (ret == -1)
	return (DWORD)SEC_E_INTERNAL_ERROR;
    return param.hresult;
}

INT_PTR CALLBACK hvisdef_dlg_proc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
#ifndef NO_TIMER_REMAIN
    CPUIMessageParam * context = (CPUIMessageParam*)GetUserWindowLong(hwnd);
    if (context) {
	DWORD code = support_renew_dialog_timer(hwnd, message, wParam, lParam, &context->resume_info, context->max_show_time, &context->time);
	if (code && code != ERROR_NOT_SUPPORTED)
	    return TRUE;
    }
#endif // NO_TIMER_REMAIN

    switch (message) {
	HANDLE_MSG(hwnd, WM_INITDIALOG, hvisdef_on_init_dialog);
	HANDLE_MSG(hwnd, WM_COMMAND, hvisdef_on_command);
#ifndef NO_TIMER_REMAIN
	HANDLE_MSG(hwnd, WM_TIMER, hvisdef_on_timer);
#endif // NO_TIMER_REMAIN
    }
    return FALSE;
}

/*! \internal
* \ingroup grp_carrier_wind_real
* \brief CALLBACK функция инициализации окна предупреждения.
* \param hwnd [in] HWND инициализируемого окна.
* \param hwndFocus [in] HWND, окна на котором в данный момент находиться фокус ввода.
* \param lParam [in] Параметры, реально #WarningParam_
* \return TRUE всегда.
*/
BOOL hvisdef_on_init_dialog(HWND hwnd, HWND hwndFocus, LPARAM lParam)
{
    CPUIMessageParam *param = (CPUIMessageParam *)lParam;
    DWORD err;

    UNREFERENCED_PARAMETER(hwndFocus);
#ifndef NO_TIMER_REMAIN
    if (param->time > param->max_show_time)
	support_wnd_hide_seconds_remind(hwnd);
    else if (param->time > 0)
	support_wnd_set_seconds_remind(hwnd, param->time);
#endif // NO_TIMER_REMAIN
    if (lParam == 0) {
	param->hresult = (DWORD)NTE_FAIL;
	EndDialog(hwnd, IDABORT);
	return FALSE;
    }
    if (param->info->frame_header) {
	SetDlgItemText(hwnd, IDC_STATIC_FRAME_HEADER, param->info->frame_header);
    }
    if (param->info->window_str != NULL) {
	SetDlgItemText(hwnd, IDC_ASK_FIELD, param->info->window_str);
    }
    if (param->info->header) {
	SetWindowText(hwnd, param->info->header);
    }
    SendMessage(hwnd, WM_SETICON, ICON_BIG, (WPARAM)IDI_HVDEF);
    SendMessage(hwnd, WM_SETICON, ICON_SMALL, (WPARAM)IDI_HVDEF);

#ifndef NO_TIMER_REMAIN
    err = support_wnd_make_hook(hwnd, WM_MY_HOOK_MESSAGE, &param->hook);
    if (err) {
	param->hresult = (DWORD)NTE_FAIL;
	EndDialog(hwnd, IDABORT);
	return FALSE;
    }

    SetTimer(hwnd, TIME_TICK, 1000, NULL);
#endif // NO_TIMER_REMAIN

    SetUserWindowLong(hwnd, (LONG_PTR)param);
    SetFocus(GetDlgItem(hwnd, IDOK));

    support_wnd_set_window_placement(hwnd, cpui_msg_path_place);

    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    return TRUE;
}


/*! \internal
* \ingroup grp_carrier_wind_real
* \brief CALLBACK функция обработки команды окна пароля.
* \param hwnd [in] HWND диалогового окна получившего событие.
* \param id [in] ID элемента окна.
* \param hwndCtl [in] HWND элемента окна, пославшего сообщение.
* \param codeNotify [in] Код сообщения.
*/
void hvisdef_on_command(HWND hwnd, int id, HWND hwndCtl, UINT codeNotify)
{
    CPUIMessageParam *context = (CPUIMessageParam *)GetUserWindowLong(hwnd);
    if (id == IDCANCEL || id == IDOK)
    {
	KillTimer(hwnd, TIME_TICK);
	support_wnd_store_window_placement(hwnd, cpui_msg_path_place);
	context->hresult = (DWORD)SCARD_W_CANCELLED_BY_USER;
	if (id == IDOK)
	    context->hresult = (DWORD)S_OK;
	EndDialog(hwnd, id);
	return;
    }
    UNREFERENCED_PARAMETER(hwndCtl);
    UNREFERENCED_PARAMETER(codeNotify);
}

#ifndef NO_TIMER_REMAIN

static void hvisdef_on_timer(HWND hwnd, UINT id)
{
    CPUIMessageParam *param = (CPUIMessageParam*)GetUserWindowLong(hwnd);
    UNUSED(id);
    if (id == TIME_TICK) {
	if (param->time <= 0)
	{
	    KillTimer(hwnd, TIME_TICK);
	    PostMessage(hwnd, WM_COMMAND, IDOK, 0);
	    return;
	}
	param->time--;
	if (param->time >= 0 && param->time <= param->max_show_time)
	    support_wnd_set_seconds_remind(hwnd, param->time);
    }
}
#endif // NO_TIMER_REMAIN
