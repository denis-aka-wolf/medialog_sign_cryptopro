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

/*!
 * \file $RCSfile$
 * \version $Revision: 191415 $
 * \date $Date:: 2019-04-01 16:46:17 +0300#$
 * \author $Author: maxdm $
 * \brief Функция настроек (Property page)
 */

#include "ric_prj.h"
#include "ric_rc.h"
#include "reader.kit/supwsys.h"
#include "reader/sup_wnd.h"
#include <windowsx.h>
#pragma warning( push )
#pragma warning( disable: 4201 )
#include <CommCtrl.h>
#include <WinScard.h>
#pragma warning( pop )
#include <WinCrypt.h>
#include "WinCryptEx.h"

#define INVALID_ATR ((size_t)-1)
#define INVALID_CHAR ((unsigned char)-1)

static DECLARE_DLGPROC(size);
static DECLARE_DLGPROC(size_wizard);
static DECLARE_ON_INIT_DIALOG(size);
static DECLARE_ON_INIT_DIALOG(size_wizard);

static DECLARE_ON_NOTIFY(size_wizard);

typedef struct TBaseWizardContext_ {
    const TCHAR *connect;
    unsigned pf;
    const TCHAR *DEF_ATR;
    const TCHAR *DEF_MASK;
    const TCHAR *DEF_FOLDERS;
    const TCHAR *BASE_PATH_CFG;
    LPCTSTR first;
    LPCTSTR last;
    size_t size1;
    size_t size2;
    size_t size6;
    BOOL reserve;
    TCHAR ATR[33*2];
    TCHAR mask[33*2];
    TCHAR application[5];
    const TCHAR *NAME;
} TBaseWizardContext;

typedef struct TBasePropertyContext_
{
    const TCHAR *connect;
    const TCHAR *BASE_PATH_CFG;
    const TCHAR *NAME;
    unsigned pf;
} TBasePropertyContext;

static size_t str2atr( const TCHAR *str, unsigned char *atr );
static void atr2str( const unsigned char *atr, size_t length, 
    TCHAR *str );

/*! 
 * \ingroup ric_fun
 * \brief Функция создания страницы настроек (Property page)
 */
DWORD base_property_init(
    TSupSysContext *context, 
    TSupSysInfo *info, unsigned pf, const TCHAR *BASE_PATH_CFG, const TCHAR *NAME )
{
    TSupSysWndPropertyInit *inf = (TSupSysWndPropertyInit*)info;
    TRICContext *ctx = (TRICContext*)context;

    SUPSYS_PRE_INFO( info, TSupSysWndPropertyInit );
    SUPSYS_PRE_CCONTEXT( ctx, TRICContext );

    inf->quant = 1;
    if( inf->pages )
    {
	TBasePropertyContext *prop_ctx = malloc(
	    sizeof( TBasePropertyContext ) );
	if( !prop_ctx) return (DWORD)NTE_NO_MEMORY;
	prop_ctx->connect = inf->connect;
	prop_ctx->pf = pf;
	prop_ctx->BASE_PATH_CFG = BASE_PATH_CFG;
	prop_ctx->NAME = NAME;
	inf->pages->context = prop_ctx;
	inf->pages->hDlg = MAKEINTRESOURCE( IDD_SIZE );
	inf->pages->dlg_proc = size_dlg_proc;
    }
    return ERROR_SUCCESS;
}

/*! 
 * \ingroup ric_fun
 * \brief Функция удаления страницы настроек (Property page)
 */
DWORD base_property_done(
    TSupSysContext *context, 
    TSupSysInfo *info )
{
    TSupSysWndPropertyDone *inf = (TSupSysWndPropertyDone*)info;
    UNUSED( context );
    free( inf->init_info->pages->context );
    return ERROR_SUCCESS;
}

/*! 
 * \ingroup ric_fun
 * \brief Функция создания страницы wizard
 */
DWORD base_wizard_init( TSupSysContext *context, 
    TSupSysInfo *info, unsigned pf,
    const TCHAR *DEF_ATR, const TCHAR *DEF_MASK,
    const TCHAR *DEF_FOLDERS, const TCHAR *BASE_PATH_CFG, const TCHAR *NAME )
{
    TSupSysWndWizardInit *inf = (TSupSysWndWizardInit*)info;
    TRICContext *ctx = (TRICContext*)context;

    SUPSYS_PRE_INFO( info, TSupSysWndWizardInit );
    SUPSYS_PRE_CCONTEXT( ctx, TRICContext );

    inf->quant = 1;
    if( inf->pages )
    {
	TBaseWizardContext *local = malloc( sizeof( TBaseWizardContext ) );
	if( !local )
	    return (DWORD)NTE_NO_MEMORY;
	local->pf = pf;
	local->DEF_ATR = DEF_ATR;
	local->DEF_MASK = DEF_MASK;
	local->DEF_FOLDERS = DEF_FOLDERS;
	local->BASE_PATH_CFG = BASE_PATH_CFG;
	local->NAME = NAME;
	local->connect = inf->connect;
	inf->pages->context = local;
	inf->pages->hDlg = MAKEINTRESOURCE( IDD_SIZE_WIZARD );
	inf->pages->dlg_proc = size_wizard_dlg_proc;
	inf->pages->HeaderTitle = MAKEINTRESOURCE( IDS_BASE_FSIZE_TITLE);
	inf->pages->HeaderSubTitle = MAKEINTRESOURCE( IDS_BASE_FSIZE_SUBTITLE);
	hex_line_class_create( RIC_DLL_INSTANCE );
    }
    return ERROR_SUCCESS;
}

/*! 
 * \ingroup ric_fun
 * \brief Функция создания страницы wizard
 */
DWORD base_wizard_attach(
    TSupSysContext *context, 
    TSupSysInfo *info )
{
    TSupSysWndWizardAttach *inf = (TSupSysWndWizardAttach*)info;
    TBaseWizardContext *ctx;

    UNUSED( context );
    SUPSYS_PRE_INFO( info, TSupSysWndWizardAttach );
    ctx = (TBaseWizardContext*)inf->init_info->pages->context;

    ctx->first = inf->start;
    ctx->last = inf->end;
    return ERROR_SUCCESS;
}

/*! 
 * \ingroup ric_fun
 * \brief Функция удаления страницы wizard
 */
DWORD base_wizard_done(
    TSupSysContext *context, 
    TSupSysInfo *info )
{
    TSupSysWndWizardDone *inf = (TSupSysWndWizardDone*)info;
    TBaseWizardContext *ctx = (TBaseWizardContext*)inf->init_info->pages->context;

    UNUSED( context );
    if( inf->action == TSupSysWndPropertyCmdApply )
    {
	unsigned char atr[32];
	unsigned char mask[32];
	size_t length = 0;
	TCHAR *cfg = inf->init_info->connect ? inf->init_info->connect : DEFAULT_CONNECT;
	size_t path_length = _tcslen( ctx->BASE_PATH_CFG ) 
	    + _tcslen( cfg )
	    + _tcslen( BASE_FILE_CFG ) + 1
	    + _tcslen( RIC_ATR ) 
	    + _tcslen( RIC_MASK ) 
	    + _tcslen( RIC_FOLDERS ) + 1;	
	TCHAR *path = malloc( path_length * sizeof( TCHAR ) );
	if( !path )
	    return (DWORD)NTE_NO_MEMORY;
	if( ctx->pf & PF_FILES )
	{
	    _sntprintf( path, path_length, _TEXT( "%s%s%s%d" ), ctx->BASE_PATH_CFG, cfg,
		BASE_FILE_CFG, 1 );
	    support_registry_put_long( path, (long)ctx->size1 );
	    _sntprintf( path, path_length, _TEXT( "%s%s%s%d" ), ctx->BASE_PATH_CFG, cfg,
		BASE_FILE_CFG, 2 );
	    support_registry_put_long( path, (long)ctx->size2 );
	    _sntprintf( path, path_length, _TEXT( "%s%s%s%d" ), ctx->BASE_PATH_CFG, cfg,
		BASE_FILE_CFG, 6 );
	    support_registry_put_long( path, (long)ctx->size6 );
	    if( ctx->reserve )
	    {
		_sntprintf( path, path_length, _TEXT( "%s%s%s%d" ), ctx->BASE_PATH_CFG, cfg,
		    BASE_FILE_CFG, 4 );
		support_registry_put_long( path, (long)ctx->size1 );
		_sntprintf( path, path_length, _TEXT( "%s%s%s%d" ), ctx->BASE_PATH_CFG, cfg,
		    BASE_FILE_CFG, 5 );
		support_registry_put_long( path, (long)ctx->size2 );
	    }
	}
	_sntprintf( path, path_length, _TEXT( "%s%s%s" ), ctx->BASE_PATH_CFG, cfg,
	    RIC_ATR );
	length = str2atr( ctx->ATR, atr );
	support_registry_put_hex( path, length, atr );
	_sntprintf( path, path_length, _TEXT( "%s%s%s" ), ctx->BASE_PATH_CFG, cfg,
	    RIC_MASK );
	length = str2atr( ctx->mask, mask );
	support_registry_put_hex( path, length, mask );
	if ( ctx->pf & PF_APPLICATION )
	{
	    _sntprintf( path, path_length, _TEXT( "%s%s%s" ), ctx->BASE_PATH_CFG, cfg,
		RIC_FOLDERS );
	    support_registry_put_string( path, ctx->application );	    
	}
	free( path );
    }
    if( inf->action == TSupSysWndPropertyCmdClose )
    {
	hex_line_class_done( RIC_DLL_INSTANCE );
	free( inf->init_info->pages->context );
    }
    return ERROR_SUCCESS;
}

INT_PTR CALLBACK
size_dlg_proc (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNUSED( wParam );
    UNUSED( lParam );
    switch (message) {
	HANDLE_MSG (hwnd, WM_INITDIALOG, size_on_init_dialog);
    }
    return FALSE;
}

INT_PTR CALLBACK
size_wizard_dlg_proc (HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNUSED( wParam );
    UNUSED( lParam );
    switch (message) {
	HANDLE_MSG (hwnd, WM_INITDIALOG, size_wizard_on_init_dialog);
	HANDLE_MSG (hwnd, WM_NOTIFY, size_wizard_on_notify);
    }
    return FALSE;
}

BOOL
size_on_init_dialog (HWND hwnd, HWND hwndFocus, LPARAM lParam)
{
    PROPSHEETPAGE *psp = (PROPSHEETPAGE *)lParam;
    TBasePropertyContext *ctx = 
	psp ? (TBasePropertyContext*) psp->lParam : NULL;
    long length = 0;
    size_t l;
    TCHAR text[20];
    const TCHAR *cfg = ctx && ctx->connect ? ctx->connect : DEFAULT_CONNECT;
    size_t path_length = _tcslen( ctx->BASE_PATH_CFG ) 
	+ _tcslen( cfg )
	+ _tcslen( BASE_FILE_CFG ) + 1
	+ _tcslen( RIC_ATR ) 
	+ _tcslen( RIC_MASK ) 
	+ _tcslen( RIC_FOLDERS ) + 1;
    TCHAR *path = malloc( path_length * sizeof( TCHAR ) );
    unsigned char hex[32];
    TCHAR str_hex[33*2];
    DWORD code;

    UNUSED( hwndFocus ); 
    if( !ctx ) 
    {
	if( path ) free( path );
	return FALSE;
    }
    if( !path ) return FALSE;

    if( ctx->pf & PF_FILES )
    {
	HWND file1 = GetDlgItem( hwnd, IDC_EDIT_FILE1 );
	HWND st_file1 = GetDlgItem( hwnd, IDC_STATIC_FILE1 );
	HWND file2 = GetDlgItem( hwnd, IDC_EDIT_FILE2 );
	HWND st_file2 = GetDlgItem( hwnd, IDC_STATIC_FILE2 );
	HWND file6 = GetDlgItem( hwnd, IDC_EDIT_FILE6 );
	HWND st_file6 = GetDlgItem( hwnd, IDC_STATIC_FILE6 );
	HWND reserve = GetDlgItem( hwnd, IDC_RESERVE );
	
	_sntprintf( path, path_length, _TEXT( "%s%s%s%d" ), ctx->BASE_PATH_CFG, cfg,
	    BASE_FILE_CFG, 1 );
	support_registry_get_long( path, &length );
	_sntprintf( text, 20, _TEXT( "%ld" ), length );
	SetWindowText( file1, text );
	ShowWindow( file1, SW_SHOW );
	ShowWindow( st_file1, SW_SHOW );

	_sntprintf( path, path_length, _TEXT( "%s%s%s%d" ), ctx->BASE_PATH_CFG, cfg,
	    BASE_FILE_CFG, 2 );
	support_registry_get_long( path, &length );
	_sntprintf( text, 20, _TEXT( "%ld" ), length );
	SetWindowText( file2, text );
	ShowWindow( file2, SW_SHOW );
	ShowWindow( st_file2, SW_SHOW );

	_sntprintf( path, path_length, _TEXT( "%s%s%s%d" ), ctx->BASE_PATH_CFG, cfg,
	    BASE_FILE_CFG, 6 );
	support_registry_get_long( path, &length );
	_sntprintf( text, 20, _TEXT( "%ld" ), length );
	SetWindowText( file6, text );
	ShowWindow( file6, SW_SHOW );
	ShowWindow( st_file6, SW_SHOW );

	length = 0;
	_sntprintf( path, path_length, _TEXT( "%s%s%s%d" ), ctx->BASE_PATH_CFG, cfg,
	    BASE_FILE_CFG, 4 );
	support_registry_get_long( path, &length );
	if( length )
	    CheckDlgButton( hwnd, IDC_RESERVE, TRUE );
	ShowWindow( reserve, SW_SHOW );
    }
    if( ctx->pf & PF_APPLICATION )
    {
	HWND app = GetDlgItem( hwnd, IDC_APPLICATION );
	HWND st_app = GetDlgItem( hwnd, IDC_STATIC_APPLICATION );
	ShowWindow( app, SW_SHOW );
	ShowWindow( st_app, SW_SHOW );
	_sntprintf( path, path_length, _TEXT( "%s%s%s" ), ctx->BASE_PATH_CFG, cfg,
	    RIC_FOLDERS );
	code = support_registry_get_string( path, &l, NULL );
	if( !code )
	{
	    TCHAR *folders = NULL;
	    folders = malloc( ( l + 1 ) * sizeof( TCHAR ) );
	    if( !folders )
	    {
		free( path );
		return FALSE;
	    }
	    support_registry_get_string( path, &l, folders );
	    SetDlgItemText( hwnd, IDC_APPLICATION, folders );
	}
    }

    _sntprintf( path, path_length, _TEXT( "%s%s%s" ), ctx->BASE_PATH_CFG, cfg,
	RIC_ATR );
    l = sizeof( hex );
    if( support_registry_get_hex( path, &l, hex ) )
	l = 0;
    if( l > sizeof( hex ) )
	l = 0;
    atr2str( hex, l, str_hex );
    SetDlgItemText( hwnd, IDC_ATR, str_hex );

    _sntprintf( path, path_length, _TEXT( "%s%s%s" ), ctx->BASE_PATH_CFG, cfg,
	RIC_MASK );
    l = sizeof( hex );
    if( support_registry_get_hex( path, &l, hex ) )
	l = 0;
    if( l > sizeof( hex ) )
	l = 0;
    atr2str( hex, l, str_hex );
    SetDlgItemText( hwnd, IDC_MASK, str_hex );
    free( path );

    return TRUE;
}

BOOL
size_wizard_on_init_dialog (HWND hwnd, HWND hwndFocus, LPARAM lParam)
{
    PROPSHEETPAGE *psp = (PROPSHEETPAGE *)lParam;
    TBaseWizardContext *ctx = 
	psp ? (TBaseWizardContext*) psp->lParam : NULL;
    HWND atr = GetDlgItem( hwnd, IDC_ATR );
    HWND mask = GetDlgItem( hwnd, IDC_MASK );
    HWND application = GetDlgItem( hwnd, IDC_APPLICATION );
    UNUSED(hwndFocus);

    if( !ctx )
	return FALSE;
    SetUserWindowLong( hwnd, psp->lParam );
    SetWindowText( atr, ctx->DEF_ATR );
    Edit_LimitText( atr, 32*2 );
    SetWindowText( mask, ctx->DEF_MASK );
    Edit_LimitText( mask, 32*2 );    
    if( ctx->pf & PF_FILES )
    {
	HWND file1 = GetDlgItem( hwnd, IDC_EDIT_FILE1 );
	HWND file1_st = GetDlgItem( hwnd, IDC_STATIC_FILE1 );
	HWND file1_rem = GetDlgItem( hwnd, IDC_STATIC_FILE1_REM );
	HWND file2 = GetDlgItem( hwnd, IDC_EDIT_FILE2 );
	HWND file2_st = GetDlgItem( hwnd, IDC_STATIC_FILE2 );
	HWND file2_rem = GetDlgItem( hwnd, IDC_STATIC_FILE2_REM );
	HWND file6 = GetDlgItem( hwnd, IDC_EDIT_FILE6 );
	HWND file6_st = GetDlgItem( hwnd, IDC_STATIC_FILE6 );
	HWND file6_rem = GetDlgItem( hwnd, IDC_STATIC_FILE6_REM );
	HWND reserve = GetDlgItem( hwnd, IDC_RESERVE );

	SetWindowText( file1, _TEXT( "60" ) );
	ShowWindow( file1, SW_SHOW );
	ShowWindow( file1_st, SW_SHOW );
	ShowWindow( file1_rem, SW_SHOW );
	Edit_LimitText( file1, 4 );
	SetWindowText( file2, _TEXT( "70" ) );
	ShowWindow( file2, SW_SHOW );
	ShowWindow( file2_st, SW_SHOW );
	ShowWindow( file2_rem, SW_SHOW );
	Edit_LimitText( file2, 4 );
	SetWindowText( file6, _TEXT( "62" ) );
	ShowWindow( file6, SW_SHOW );
	ShowWindow( file6_st, SW_SHOW );
	ShowWindow( file6_rem, SW_SHOW );
	Edit_LimitText( file6, 4 );
	CheckDlgButton( hwnd, IDC_RESERVE, TRUE );
	ShowWindow( reserve, SW_SHOW );
    }
    if( ctx->pf & PF_APPLICATION )
    {
	HWND app = GetDlgItem( hwnd, IDC_APPLICATION );
	HWND st_app = GetDlgItem( hwnd, IDC_STATIC_APPLICATION );
	ShowWindow( app, SW_SHOW );
	ShowWindow( st_app, SW_SHOW );
	SetWindowText( application, ctx->DEF_FOLDERS );
	Edit_LimitText( application, 4 );
    }
    return TRUE;
}

static LRESULT
size_wizard_on_notify(HWND hwnd, int idFrom, LPNMHDR pnmhdr)
{
    LPNMLISTVIEW list_view = (LPNMLISTVIEW)pnmhdr;
    TBaseWizardContext *ctx = (TBaseWizardContext*)GetUserWindowLong( hwnd );

    UNUSED( idFrom );

    switch (list_view->hdr.code) {
    case PSN_SETACTIVE : // Enable the Next and Back button
	{
	    PropSheet_SetWizButtons( GetParent( hwnd ), 
		PSWIZB_NEXT | PSWIZB_BACK);
	    break;
	}
    case PSN_WIZNEXT:
	{
	    ctx->size1 = GetDlgItemInt( hwnd, IDC_EDIT_FILE1, NULL, FALSE );
	    ctx->size2 = GetDlgItemInt( hwnd, IDC_EDIT_FILE2, NULL, FALSE );
	    ctx->size6 = GetDlgItemInt( hwnd, IDC_EDIT_FILE6, NULL, FALSE );
	    ctx->reserve = IsDlgButtonChecked( hwnd, IDC_RESERVE ) == BST_CHECKED;
	    GetDlgItemText( hwnd, IDC_ATR, ctx->ATR, 
		sizeof( ctx->ATR ) / sizeof( TCHAR ) );
	    GetDlgItemText( hwnd, IDC_MASK, ctx->mask, 
		sizeof( ctx->mask ) / sizeof( TCHAR ) );
	    if( ctx->pf & PF_APPLICATION )
	    {
		GetDlgItemText( hwnd, IDC_APPLICATION, ctx->application, 
		    sizeof( ctx->application ) / sizeof( TCHAR ) );
	    }
	    SetResultWindowLong( hwnd, (LPARAM)( ctx->last ) );
	    return -1;
	}
    case PSN_WIZBACK:
	{
	    SetResultWindowLong( hwnd, (LPARAM)( ctx->first ) );
	    return -1;
	}
    }
    return 0;
}

static unsigned char c2d( TCHAR c )
{
    if( c >= '0' && c <= '9' ) return (unsigned char)( c - '0' );
    if( c >= 'A' && c <= 'F' ) return (unsigned char)( c - 'A' + 10 ); 
    if( c >= 'a' && c <= 'f' ) return (unsigned char)( c - 'a' + 10 ); 
    return INVALID_CHAR;
}

static size_t str2atr( const TCHAR *str, unsigned char *atr )
{
    size_t length = 0;
    for( ; *str; str += 2, atr++, length++ )
    {
	unsigned char a, b;
	if( !str[1] ) return INVALID_ATR;
	a = c2d( *str );
	b = c2d( str[1] );
	if( a == INVALID_CHAR || b == INVALID_CHAR )
	    return INVALID_ATR;
	*atr = ( a << 4 ) | b;
    }
    return length;
}

static TCHAR d2c( unsigned char d )
{
    if( d >= 10 ) return d - 10 + 'A';
    return d + '0';
}

static void atr2str( const unsigned char *atr, size_t length, 
    TCHAR *str )
{
    for( ; length; length--, str += 2, atr++ )
    {
	*str = d2c( *atr >> 4 );
	str[1] = d2c( *atr & 0xF );
    }
    *str = 0;
}

/* end of file: $Id: ric_prop.c 191415 2019-04-01 13:46:17Z maxdm $ */
