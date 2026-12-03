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

#if !defined( _READER_FAT12_FAT12INF_H )
#define _READER_FAT12_FAT12INF_H /*+ Запрещение двойного включения. +*/

#include "reader.kit/reader.h" /*+ Project (READER/RDR) include.
    Определения необходимые для создания библиотеки считывателя. +*/

#if defined( __cplusplus )
extern "C" {
#endif /* defined( __cplusplus ) */

DWORD fkchdimg_connect_carrier(
    TSupSysContext *context, TSupSysInfo*);

DWORD fkchdimg_get_unique(
    TSupSysContext *context, TSupSysInfo*);

DWORD fkchdimg_register( 
    TSupSysContext *context, TSupSysInfo* );

DWORD fkchdimg_unregister( 
    TSupSysContext *context, TSupSysInfo* );

DWORD fkchdimg_select_applet(TSupSysContext *context, TSupSysInfo* info);

DWORD fkchdimg_context_dup( 
    TSupSysContext *context, TSupSysInfo* );

DWORD fkchdimg_context_free( 
    TSupSysContext *context, TSupSysInfo* );

/* Функция открытия файла. */
DWORD fkchdimg_open( 
    TSupSysContext *context, TSupSysInfo *info );

/* Функция записи в файл. */
DWORD fkchdimg_write( 
    TSupSysContext *context, TSupSysInfo *info );

/* Функция чтения из файла. */
DWORD fkchdimg_read( 
    TSupSysContext *context, TSupSysInfo *info );

/* Функция закрытия файла. */
DWORD fkchdimg_close( 
    TSupSysContext *context, TSupSysInfo *info );

/* Функция получения длины файла. */
DWORD fkchdimg_length(
    TSupSysContext *context, TSupSysInfo *info );

/* Функция удаления файла. */
DWORD fkchdimg_unlink( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_info_folder_enum_open( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_info_folder_enum_next( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_info_folder_enum_close( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_folder_open( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_folder_close( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_get_default(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_set_default(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_folder_clear( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_change_login(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_chsize( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_get_param( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_get_auth_info( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_get_algid_info(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_set_auth_info(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_get_password_type(TSupSysContext *context,
    TSupSysInfo *info);

DWORD fkchdimg_sespake_auth_challenge( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_restore_default_root(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_clear_tries(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_new_key( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_login ( 
    TSupSysContext *context, 
    TSupSysInfo *info );

DWORD fkchdimg_logout(
    TSupSysContext *context,
    TSupSysInfo *info);

DWORD fkchdimg_key_set( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_signature( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_weak_signature_1(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_weak_signature_2(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_dh_2012( 
    TSupSysContext *context, TSupSysInfo *info );

DWORD fkchdimg_set_sm_state(TSupSysContext *context,
			    TSupSysInfo *info);

DWORD fkchdimgis_info_nickname(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimgis_info_name(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_get_pubkey_params(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_hash_init(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_hash_data(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_hash_getval(
    TSupSysContext *context, TSupSysInfo *info);

DWORD fkchdimg_hash_destroy(
    TSupSysContext *context, TSupSysInfo *info);

#ifdef _WIN32
DWORD fkchdimg_info_instance(
    TSupSysContext *context, TSupSysInfo *info);
DWORD fkchdimg_info_ids(
    TSupSysContext *context,
    TSupSysInfo *info);
#endif //_WIN32

#if defined( __cplusplus )
}
#endif /* defined( __cplusplus ) */

#endif /* !defined( _READER_FAT12_FAT12INF_H ) */
/*+ end of file:$Id: fkchdimginf.h 173399 2018-04-16 08:58:06Z borodin $.h +*/
