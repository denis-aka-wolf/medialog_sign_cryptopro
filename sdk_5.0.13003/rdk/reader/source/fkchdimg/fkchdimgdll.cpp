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
 * $Id: fkchdimgdll.cpp 238500 2022-02-14 14:04:00Z frolov $
 *
 * Работа со считывателями и ключевой информацией (READER).
 *
 * Библиотека чтения / записи ключевой информации на дискеты (FAT12).
 *
 * Точка входа для Win32 DLL.
 *
 * Функция: DllMain
 *
 * Константа: FAT12_DLL_INSTANCE
 ****/

#include "fkchdimgprj.h" /*+ Project (READER/FAT12) include.
    Мастер include файл для проекта (READER/FAT12). +*/

HINSTANCE FKCHDIMG_RESOURCE;

///*++++
// * Win32 точка входа в DLL. 
// +++++*/
//BOOL WINAPI DllMain(
//    HINSTANCE, /*+ (i) DLL INSTANCE. +*/
//    DWORD, /*+ (i) Тип входа. +*/
//    LPVOID ); /*+ (i) Статическая или динамическая загрузка. +*/

/*++++
 * Win32 точка входа в DLL. 
 +++++*/
BOOL WINAPI DllMain(
    HINSTANCE instance, /*+ (i) DLL INSTANCE. +*/
    DWORD reason, /*+ (i) Тип входа. +*/
    LPVOID reserved ) /*+ (i) Статическая или динамическая загрузка. +*/
/*+
 * Возвращает: 
 *
 * TRUE, всегда
 +*/
{
    UNUSED( reserved );
    if( reason == DLL_PROCESS_ATTACH )
    {
	FKCHDIMG_RESOURCE = instance;
#ifdef _CRTDBG_MAP_ALLOC
	_CrtSetDbgFlag( _CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF );
#endif /*_CRTDBG_MAP_ALLOC*/
	DisableThreadLibraryCalls( instance ); 
    }
    return TRUE;
}
/*+ end of file:$Id: fkchdimgdll.cpp 238500 2022-02-14 14:04:00Z frolov $ +*/
