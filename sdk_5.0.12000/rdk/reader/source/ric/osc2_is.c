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
 * \version $Revision: 186620 $
 * \date $Date:: 2018-12-24 16:38:12 +0300#$
 * \author $Author: borodin $
 * \brief Определение принадлежности карты к типу Оскар.
 */

#include "ric_prj.h"
#include "reader.kit/rdr_ver.h"

static const unsigned char OSCAR2_FILE_NUMBER_PRIVATE[4] = {1, 2, 4, 5};
static const unsigned char OSCAR2_FILE_NUMBER_PUBLIC[2] = {6, 3};
const unsigned char OSCAR2_FILE_INDEX[6] = { 0, 0, 1, 0, 0, 1 };
const unsigned char *OSCAR2_FILE_NUMBERS[2] = 
{ OSCAR2_FILE_NUMBER_PRIVATE, OSCAR2_FILE_NUMBER_PUBLIC };


#if defined( _WIN32 )
static DWORD oscar2_property_init( TSupSysContext *context, 
    TSupSysInfo *info );

static DWORD oscar2_wizard_init( TSupSysContext *context, 
    TSupSysInfo *info );
#endif

/*!
 * \ingroup oscar_internal
 * \brief Массив интерфейсных функций считывателя с номерами
 * \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem
 */
static const TSupSysFunctionTableItem OSCAR2_FUNS[] =
{
    {SUPSYS_FUN_NICKNAME, oscar2_info_nickname},
    { SUPSYS_FUN_NAME, oscar2_info_name },
    { SUPSYS_FUN_INSTANCE, ric_info_instance },
    { SUPSYS_FUN_CONTEXT_DUP, ric_context_dup },
    { SUPSYS_FUN_CONTEXT_FREE, ric_context_free },
    { SUPSYS_FUN_IDS_BLOCK, oscar2_info_ids },
    { SUPSYS_FUN_VERSIONSUPPORT, info_versionsupport},
#if defined _WIN32
    { SUPSYSW_FUN_PROPERTY_INIT, oscar2_property_init },
    { SUPSYSW_FUN_PROPERTY_DONE, base_property_done },
    { SUPSYSW_FUN_WIZARD_INIT, oscar2_wizard_init },
    { SUPSYSW_FUN_WIZARD_ATTACH, base_wizard_attach },
    { SUPSYSW_FUN_WIZARD_DONE, base_wizard_done },
#endif

    { SUPSYS_FUN_REGISTER, oscar2_register },
    { SUPSYS_FUN_UNREGISTER, ric_unregister },

    { READER_FUN_GET_PARAM, ric_get_param },
    { READER_FUN_AUTH_INFO, ric_get_auth_info },
    { READER_FUN_PASSWORD_TYPE, ric_get_password_type },

    { RSCARD_FUN_CONNECT_CARRIER, ric_connect_carrier },

    { READER_FUN_UNIQUE_GET, ric_unique_get },

    { READER_FUN_FOLDER_OPEN, ric_folder_open },

    { READER_FUN_LOGOUT, ric_logout },
    { READER_FUN_SIMPLE_LOGIN_ASCII, ric_login },

    { READER_FUN_OPEN, ric_file_open },
    { READER_FUN_CLOSE, ric_file_close },
    { READER_FUN_PASSWD_CHANGE_ASCII, ric_passwd_change },

    { READER_FUN_READ, ric_file_read },
    { READER_FUN_WRITE, ric_file_write },
    { READER_FUN_CHSIZE, ric_file_chsize },
    { READER_FUN_LENGTH, ric_file_size },
};

/*!
 * \ingroup oscar_internal
 * \brief Точка входа в ОСКАР.
 * \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, 
 */
static const TSupSysFunctionTable OSCAR2_TABLE =
{
    sizeof( OSCAR2_FUNS ) / sizeof( TSupSysFunctionTableItem ),
    OSCAR2_FUNS
};

/*!
 * \ingroup ric_external
 * \brief Функция возвращающая точку входа в Оскар.
 * \sa #rdr_register_all, #TSupSysExportFunction
 * \return Указатель на точку входа в Оскар.
 * \internal возвращается указатель на #OSCAR_TABLE
 */
const TSupSysEHandle *
    oscar2_media_get_table( void )
{
    return (const TSupSysEHandle*)&OSCAR2_TABLE;
}

#if defined( _WIN32 )
DWORD oscar2_property_init(
    TSupSysContext *context, 
    TSupSysInfo *info )
{
    return base_property_init( context, info, PF_APPLICATION | PF_FILES, OSCAR2_PATH_CFG, _TEXT( "oscar2" ) );
}

DWORD oscar2_wizard_init(
    TSupSysContext *context, 
    TSupSysInfo *info )
{
    return base_wizard_init( context, info, 
	PF_APPLICATION | PF_FILES,
	_TEXT( "000000000000004350435350010102" ),
	_TEXT( "00000000000000FFFFFFFFFFFFFFFF" ),
	_TEXT( "0B00" ),
	OSCAR2_PATH_CFG,
	_TEXT( "oscar2" )
	);
}
#endif
