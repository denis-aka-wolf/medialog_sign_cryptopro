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
  * \version $Revision: 173399 $
  * \date $Date:: 2018-04-16 11:58:06 +0300#$
  * \author $Author: borodin $
  * \brief Точка входа в считыватель.
  */

#include "fkchdimgprj.h"
#include "reader.kit/rdr_ver.h"

  /*!
   * \ingroup hdimage_internal
   * \brief Массив интерфейсных функций считывателя с номерами.
   * \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #hdimage_funs
   */
static const TSupSysFunctionTableItem fkchdimg_funs[] =
{
    { SUPSYS_FUN_NICKNAME, fkchdimgis_info_nickname },
    { SUPSYS_FUN_NAME, fkchdimgis_info_name },
#ifdef _WIN32
    { SUPSYS_FUN_INSTANCE, fkchdimg_info_instance },
#endif //_WIN32
    { SUPSYS_FUN_CONTEXT_DUP, fkchdimg_context_dup },
    { SUPSYS_FUN_CONTEXT_FREE, fkchdimg_context_free },
#ifdef _WIN32
    { SUPSYS_FUN_IDS_BLOCK, fkchdimg_info_ids },
#endif //_WIN32
    { SUPSYS_FUN_VERSIONSUPPORT, info_versionsupport},

    { SUPSYS_FUN_REGISTER, fkchdimg_register },
    { SUPSYS_FUN_UNREGISTER, fkchdimg_unregister },

    { READER_FUN_GET_PARAM, fkchdimg_get_param},
    { READER_FUN_AUTH_INFO, fkchdimg_get_auth_info},
    { READER_FUN_SET_APP, fkchdimg_select_applet },
    { READER_FUN_PASSWORD_TYPE, fkchdimg_get_password_type},
    { READER_FUN_ALGID_INFO, fkchdimg_get_algid_info },
    { READER_FUN_SET_AUTH_INFO, fkchdimg_set_auth_info },
    { READER_FUN_SET_SM_STATE, fkchdimg_set_sm_state },

    { RSCARD_FUN_CONNECT_CARRIER, fkchdimg_connect_carrier },
    { READER_FUN_UNIQUE_GET, fkchdimg_get_unique },
    { READER_FUN_FOLDER_ENUM_OPEN, fkchdimg_info_folder_enum_open },
    { READER_FUN_FOLDER_ENUM_NEXT, fkchdimg_info_folder_enum_next },
    { READER_FUN_FOLDER_ENUM_CLOSE, fkchdimg_info_folder_enum_close },
    { READER_FUN_FOLDER_OPEN, fkchdimg_folder_open },
    { READER_FUN_FOLDER_CLOSE, fkchdimg_folder_close },
    { READER_FUN_GET_DEFAULT_FOLDER, fkchdimg_get_default },
    { READER_FUN_SET_DEFAULT_FOLDER, fkchdimg_set_default },

    { READER_FUN_SIMPLE_LOGIN, fkchdimg_login},
    { READER_FUN_LOGOUT, fkchdimg_logout },
    { READER_FUN_AUTH_CHALLENGE, fkchdimg_sespake_auth_challenge},
    { READER_FUN_RESTORE_DEFAULT_ROOT, fkchdimg_restore_default_root},
    { READER_FUN_HASH_INIT, fkchdimg_hash_init },
    { READER_FUN_HASH_DATA, fkchdimg_hash_data },
    { READER_FUN_HASH_GETVAL, fkchdimg_hash_getval },
    { READER_FUN_HASH_DESTROY, fkchdimg_hash_destroy },

    { READER_FUN_FOLDER_CLEAR, fkchdimg_folder_clear },
    { READER_FUN_PASSWD_CHANGE, fkchdimg_change_login },
    { READER_FUN_OPEN, fkchdimg_open },
    { READER_FUN_CLOSE, fkchdimg_close },
    { READER_FUN_UNLINK, fkchdimg_unlink },
    { READER_FUN_CLEAR_TRIES, fkchdimg_clear_tries },

    { READER_FUN_READ, fkchdimg_read },
    { READER_FUN_WRITE, fkchdimg_write },
    { READER_FUN_CHSIZE, fkchdimg_chsize },
    { READER_FUN_LENGTH, fkchdimg_length },
    { READER_FUN_KEY_GEN, fkchdimg_new_key},
    { READER_FUN_KEY_SET, fkchdimg_key_set},
    { READER_FUN_SIGNATURE, fkchdimg_signature},
    { READER_FUN_AGREEMENT_FULL, fkchdimg_dh_2012},
    { READER_FUN_PUBLIC_KEY, fkchdimg_get_pubkey_params },
    { READER_FUN_WEAK_SIGNATURE1, fkchdimg_weak_signature_1 },
    { READER_FUN_WEAK_SIGNATURE2, fkchdimg_weak_signature_2 },
};

/*!
 * \ingroup hdimage_internal
 * \brief Точка входа в считыватель.
 * \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #hdimage_funs
 */
static const TSupSysFunctionTable fkchdimg_table =
{
    sizeof(fkchdimg_funs) / sizeof(TSupSysFunctionTableItem),
    fkchdimg_funs
};

/*!
 * \ingroup hdimage_external
 * \brief Функция возвращающая точку входа в считыватель.
 * \sa #rdr_register_all, #TSupSysExportFunction
 * \return Указатель на точку входа в считыватель.
 * \internal возвращается указатель на #hdimage_table
 */
const TSupSysEHandle *
cpfkc_media_get_table(
    void)
{
    return (const TSupSysEHandle*)&fkchdimg_table;
}
