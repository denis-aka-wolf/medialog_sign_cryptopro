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
 * $Id: r0_exp.c 153041 2017-02-17 06:18:28Z borodin $
 ****/
/*
 * \brief Полная реализация ДСЧ: 0 последовательность(RNDM0).
 * Проект: Датчик случайных чисел: 0 последовательность(RNDM0).
 * Константа: RNDM0_HANDLE
 * Функция: rndm0_rndm_get_table, rndm0_rndm
 */

#include "r0_prj.h"
#include "Win32/rndm0_rc.h"
#include "reader.kit/rdr_ver.h"

#if defined( SUPPORT_RESOURCE_STD )
extern TSupResourceInstance RNDM0_RESOURCE;
#else
#define RNDM0_RESOURCE RNDM0_DLL_INSTANCE
#endif

#ifndef strcpy_s
#define strcpy_s(x,y,z) strcpy(x,z)
#endif //strcpy_s

/*! \ingroup rndm0_sys
 * \brief Функция получения случайного числа.
 *
 * Функция заполнения буфера, переданного для случайного числа, константной
 * последовательностью.
 * \param context [in] контекст ДСЧ (не используется)
 * \param info [out] 
 * \return всегда ERROR_SUCCESS
 */
static DWORD rndm0_rndm(TSupSysContext *context, TSupSysInfo *info)
{
    TSupSysInfoUntyped *inf = (TSupSysInfoUntyped*)info;
    UNUSED( context );
    SUPSYS_PRE_INFO(info, TSupSysInfoUntyped);
    memset(inf->info, 0xaa, inf->length);
    return ERROR_SUCCESS;
}

/*!
 * \brief Функция получения типа ДСЧ.
 *
 * Функция возвращает в качестве типа ДСЧ, поддержку всевозможных типов.
 * \param context [in] не используется
 * \param type [out] тип ДСЧ.
 * \return всегда ERROR_SUCCESS
 */
static DWORD rndm0_type(TSupSysContext *context, TSupSysInfo *info)
{
    TRndmType *inf = (TRndmType*)info;
    UNUSED( context );
    SUPSYS_PRE_INFO(info, TRndmType);
    *inf = RNDM_TYPE_WINDOWLESS | RNDM_TYPE_CERTIFIED | RNDM_TYPE_HARD;
    return ERROR_SUCCESS;
}

/*!
 * \brief Функция получения типа ДСЧ.
 *
 * Функция возвращает в качестве типа ДСЧ, поддержку всевозможных типов.
 * \param context [in] не используется
 * \param type [out] тип ДСЧ.
 * \return всегда ERROR_SUCCESS
 */
static DWORD fapsi0_type(TSupSysContext *context, TSupSysInfo *info)
{
    TRndmType *inf = (TRndmType*)info;
    UNUSED( context );
    SUPSYS_PRE_INFO(info, TRndmType);
    *inf = RNDM_TYPE_WINDOWLESS | RNDM_TYPE_CERTIFIED | RNDM_TYPE_FAPSI_GAMMA;
    return ERROR_SUCCESS;
}

/* Функция получения instance. */
static DWORD rndm0_instance(TSupSysContext *context, TSupSysInfo *info )
{
    TSupResourceInstance *inf = (TSupResourceInstance*)info;

    UNUSED(context);
    SUPSYS_PRE_INFO(info, TSupResourceInstance);
    *inf = RNDM0_RESOURCE;
    return ERROR_SUCCESS;
}
/*функция получения прозвища*/
static DWORD rndm0_info_nickname(
    TSupSysContext *context, TSupSysInfo *info)
{
    TSupSysInfoNickname *inf = (TSupSysInfoNickname*)info;
    UNUSED(context);
    _tcscpy(inf->nickname, _TEXT("RNDM0"));
    return ERROR_SUCCESS;
}
/*функция получения прозвища*/
static DWORD fapsi0_info_nickname(
    TSupSysContext *context, TSupSysInfo *info)
{
    TSupSysInfoNickname *inf = (TSupSysInfoNickname*)info;
    UNUSED(context);
    _tcscpy(inf->nickname, _TEXT("FAPSI0"));
    return ERROR_SUCCESS;
}

static const TSupSysInfoIDSBaseItem FAPSI0_IDS_ITEMS[] = 
{
    { SUPSYS_IDS_BLOCK_BASE, IDS_FAPSI0_NAME, SUPSYS_IDS_BASE_QUANT_V2 },
};

/*!
 * \ingroup dallas_internal
 * \brief Описание смещений ресурса для DS1410E
 */
static const TSupSysInfoIDSBase FAPSI0_IDS = 
{
    sizeof( FAPSI0_IDS_ITEMS ) / sizeof( TSupSysInfoIDSBaseItem ),
    FAPSI0_IDS_ITEMS
};

/*!
 * \ingroup dallas_fun_general
 * \brief Функция возвращающая смещение ресурса для DS1410E
 * \param context [in] контекст считывателя. Не используется.
 * \param info [out] структура #TSupSysInfoIDSBase
 * \return код ошибки.
 * \retval #ERROR_SUCCESS смещение ресурса возвращено.
 * \retval #(DWORD)ERROR_INVALID_PARAMETER при неправильных параметрах
 */
static DWORD fapsi0_info_ids(
    TSupSysContext *context, 
    TSupSysInfo *info )
{
    UNUSED( context );

    SUPSYS_PRE_INFO( info, TSupSysInfoIDSBase );
    memcpy( info, &FAPSI0_IDS, sizeof( TSupSysInfoIDSBase ) );
    return ERROR_SUCCESS;
}

/*!
 * \ingroup rndm0_internal
 * \brief Массив интерфейсных функций считывателя с номерами.
 * \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #rndm0_funs
 */
static const TSupSysFunctionTableItem RNDM0_FUNS[] = 
{
    { SUPSYS_FUN_NICKNAME, rndm0_info_nickname},
    { SUPSYS_FUN_INSTANCE, rndm0_instance },
    { SUPSYS_FUN_VERSIONSUPPORT, info_versionsupport},

    { RANDOM_FUN_TYPE, rndm0_type },
    { RANDOM_FUN_RNDM, rndm0_rndm }
};

/*!
 * \ingroup rndm0_internal
 * \brief Массив интерфейсных функций считывателя с номерами.
 * \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #rndm0_funs
 */
static const TSupSysFunctionTableItem FAPSI0_FUNS[] = 
{   { SUPSYS_FUN_NICKNAME, fapsi0_info_nickname},
    { SUPSYS_FUN_INSTANCE, rndm0_instance },
    { SUPSYS_FUN_IDS_BLOCK, fapsi0_info_ids },
    { SUPSYS_FUN_VERSIONSUPPORT, info_versionsupport},
    { RANDOM_FUN_TYPE, fapsi0_type },
    { RANDOM_FUN_RNDM, rndm0_rndm }
};

/*!
 * \ingroup acr_internal
 * \brief Точка входа в ДСЧ.
 * \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #rndm0_funs
 */
static const TSupSysFunctionTable RNDM0_TABLE =
{
    sizeof( RNDM0_FUNS ) / sizeof( TSupSysFunctionTableItem ),
    RNDM0_FUNS
};

/*!
 * \ingroup acr_internal
 * \brief Точка входа в ДСЧ.
 * \sa #TSupSysFunctionTable, #TSupSysFunctionTableItem, #rndm0_funs
 */
static const TSupSysFunctionTable FAPSI0_TABLE =
{
    sizeof( FAPSI0_FUNS ) / sizeof( TSupSysFunctionTableItem ),
    FAPSI0_FUNS
};


/*! \ingroup rndm0_exp
 * \brief Получение точки входа в библиотеку.
 *
 * Функция возвращающая точку входа в библиотеку.
 * \return Точку входа в библиотеку.
 */
const TSupSysEHandle* rndm0_rndm_get_table(void)
{
    return (const TSupSysEHandle*)&RNDM0_TABLE;
}

/*! \ingroup rndm0_exp
 * \brief Получение точки входа в библиотеку.
 *
 * Функция возвращающая точку входа в библиотеку.
 * \return Точку входа в библиотеку.
 */
const TSupSysEHandle* fapsi0_rndm_get_table(void)
{
    return (const TSupSysEHandle*)&FAPSI0_TABLE;
}
