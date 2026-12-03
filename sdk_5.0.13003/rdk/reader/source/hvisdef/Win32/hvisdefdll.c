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

#include "hvisdef_prj.h"

#if defined( _RESOURCE )
/*! \ingroup hvisdef_int 
 * \brief DLL Instance. 
 *
 * Instance библиотеки визуализатора по умолчанию.
 */
HINSTANCE HVDEF_DLL_INSTANCE;
#endif /* defined( _RESOURCE ) */

/*! \ingroup hvisdef_int
 * \brief Win32 точка входа в DLL. 
 *
 * Инициализация / деинициализация критичекой секции, instance, 
 *  common controls.
 * \param instance [in] DLL INSTANCE
 * \param reason [in] тип входа
 * \param reserved [in] статическая или динамическая загрузка
 * \return TRUE всегда.
 */
BOOL WINAPI DllMain(
    HINSTANCE instance,
    DWORD reason,
    LPVOID reserved )
{
    UNUSED( reserved );
    if( reason == DLL_PROCESS_ATTACH )
    {
#ifdef _CRTDBG_MAP_ALLOC
	_CrtSetDbgFlag( _CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF );
#endif /*_CRTDBG_MAP_ALLOC*/
#if defined( _RESOURCE )
	HVDEF_DLL_INSTANCE = instance;
#endif /* defined( _RESOURCE ) */
#if defined _WIN32
	DisableThreadLibraryCalls( instance ); 
#endif /* _WIN32 */
    }
    return TRUE;
}
