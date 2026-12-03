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
 * \brief Краткое описание модуля.
 *
 * Проект: Датчик случайных чисел: 0 последовательность(RNDM0).
 *
 * Внешний интерфейс ДСЧ.
 *
 * Функция: rndm0_rndm_get_table
 */

#if !defined _READER_RNDM_RNDM0_R0_EXP_H
#define _READER_RNDM_RNDM0_R0_EXP_H 

#include "reader/std_decl.h"
#include "reader/rndm.h" 

#if !defined _RNDM0_DECL
#define _RNDM0_DECL
#endif /* !_RNDM0_DECL */

#if defined( __cplusplus )
extern "C" {
#endif

/* Получение точки входа в библиотеку считывателя. */
_RNDM0_DECL const TRndmHandle* rndm0_rndm_get_table( void );
_RNDM0_DECL const TRndmHandle* fapsi0_rndm_get_table( void );

#if defined( __cplusplus )
}
#endif

#endif /* !_READER_RNDM_RNDM0_R0_EXP_H */
