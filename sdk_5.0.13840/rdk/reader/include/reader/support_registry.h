/*
 * Copyright (c) 2000, компания Крипто-Про
 *
 * Разрешается повторное распространение и использование как в виде исходного
 * кода, так и в двоичной форме, с изменениями или без, при соблюдении
 * следующих условий:
 *
 * 1) При повторном распространении исходного кода должно оставаться
 *    указанное выше уведомление об авторском праве, этот список условий
 *    и последующий отказ от гарантий.
 *
 * 2) При повторном распространении двоичного кода должно сохраняться
 *    указанная выше информация об авторском праве, этот список условий
 *    и последующий отказ от гарантий в документации и/или в других материалах,
 *    поставляемых при распространении.
 *
 * ЭТА ПРОГРАММА ПРЕДОСТАВЛЕНА БЕСПЛАТНО ВЛАДЕЛЬЦАМИ АВТОРСКИХ ПРАВ И/ИЛИ
 * ДРУГИМИ СТОРОНАМИ "КАК ОНА ЕСТЬ" БЕЗ КАКОГО-ЛИБО ВИДА ГАРАНТИЙ, ВЫРАЖЕННЫХ
 * ЯВНО ИЛИ ПОДРАЗУМЕВАЕМЫХ, ВКЛЮЧАЯ, НО НЕ ОГРАНИЧИВАЯСЬ ИМИ, ПОДРАЗУМЕВАЕМЫЕ
 * ГАРАНТИИ КОММЕРЧЕСКОЙ ЦЕННОСТИ И ПРИГОДНОСТИ ДЛЯ КОНКРЕТНОЙ ЦЕЛИ. НИ В КОЕМ
 * СЛУЧАЕ, ЕСЛИ НЕ ТРЕБУЕТСЯ СООТВЕТСТВУЮЩИМ ЗАКОНОМ, ИЛИ НЕ УСТАНОВЛЕНО В
 * УСТНОЙ ФОРМЕ, НИ ОДИН ВЛАДЕЛЕЦ АВТОРСКИХ ПРАВ И НИ ОДНО ДРУГОЕ ЛИЦО, КОТОРОЕ
 * МОЖЕТ ИЗМЕНЯТЬ И/ИЛИ ПОВТОРНО РАСПРОСТРАНЯТЬ ПРОГРАММУ, КАК БЫЛО СКАЗАНО
 * ВЫШЕ, НЕ НЕСЁТ ОТВЕТСТВЕННОСТИ, ВКЛЮЧАЯ ЛЮБЫЕ ОБЩИЕ, СЛУЧАЙНЫЕ, СПЕЦИАЛЬНЫЕ
 * ИЛИ ПОСЛЕДОВАВШИЕ УБЫТКИ, В СЛЕДСТВИИ ИСПОЛЬЗОВАНИЯ ИЛИ НЕВОЗМОЖНОСТИ
 * ИСПОЛЬЗОВАНИЯ ПРОГРАММЫ (ВКЛЮЧАЯ, НО НЕ ОГРАНИЧИВАЯСЬ ПОТЕРЕЙ ДАННЫХ,
 * ИЛИ ДАННЫМИ, СТАВШИМИ НЕПРАВИЛЬНЫМИ, ИЛИ ПОТЕРЯМИ ПРИНЕСЕННЫМИ ИЗ-ЗА ВАС ИЛИ
 * ТРЕТЬИХ ЛИЦ, ИЛИ ОТКАЗОМ ПРОГРАММЫ РАБОТАТЬ СОВМЕСТНО С ДРУГИМИ ПРОГРАММАМИ),
 * ДАЖЕ ЕСЛИ ТАКОЙ ВЛАДЕЛЕЦ ИЛИ ДРУГОЕ ЛИЦО БЫЛИ ИЗВЕЩЕНЫ О ВОЗМОЖНОСТИ
 * ТАКИХ УБЫТКОВ.
 *
 * Copyright (c) 2000, Crypto-Pro Company All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1) Redistributions of source code must retain the above copyright notice,
 *    this list of conditions and the following disclaimer.
 *
 * 2) Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF
 * THE POSSIBILITY OF SUCH DAMAGE.
 */

#ifndef SUPPORT_REGISTRY_H_INCLUDED
#define SUPPORT_REGISTRY_H_INCLUDED

#include "cpcsp/csp_common.h"
#include "reader/support_base_defs.h"
#include "reader/support_locks.h"

#if defined( __cplusplus )
extern "C" {
#endif /* defined( __cplusplus ) */

#define SUP_TYPE_UNKNOWN 0

/* Тип параметра строка. */
#define SUP_TYPE_STRING 0x1

/* Тип параметра long. */
#define SUP_TYPE_LONG 0x2

/* Тип параметра Boolean. */
#define SUP_TYPE_BOOL 0x4

/* Тип параметра Hex. */
#define SUP_TYPE_HEX 0x8

/* Тип параметра Section. */
#define SUP_TYPE_SECTION 0x10

/* Тип параметра Section. */
#define SUP_TYPE_MULTI_SZ 0x20

/* Тип параметра long long */
#define SUP_TYPE_LONG_LONG 0x40

/* Права выдаются с учетом необходимости создания подключей. */

/* Доступ к ключу на открытие, получение значения параметров. */
#define SUP_ACCESS_READ 0x1
/* Доступ к ключу на создание, изменение и удаление параметров */
#define SUP_ACCESS_MODIFY 0x2
/* Доступ на создание подключей. */
#define SUP_ACCESS_CREATE_SUBKEY 0x4
/* Доступ на удаление подключей. */
#define SUP_ACCESS_DELETE_SUBKEY 0x8
/* Доступ на получение прав. */
#define SUP_ACCESS_GET_ACCESS 0x10
/* Доступ на установку прав. */
#define SUP_ACCESS_SET_ACCESS 0x20
/* Доступ на перечисление ключей. */
#define SUP_ACCESS_ENUM_SUBKEY 0x40
/* Доступ на уведомление об изменениях. */
#define SUP_ACCESS_NOTIFY 0x80
/*Доступ к 64-битному ключу*/
#define SUP_64KEY_DIRECT_ACCESS 0x100
/* Доступ к SACL. */
#define SUP_ACCESS_SYSTEM_SECURITY           (0x01000000L)

/* If we have bit from this mask, we need to open file for read/write */
#define SUP_ACCESS_WRITE_MASK (SUP_ACCESS_MODIFY|SUP_ACCESS_CREATE_SUBKEY|SUP_ACCESS_DELETE_SUBKEY|SUP_ACCESS_SET_ACCESS)

#define SUPPORT_NOTIFY_SUBTREE 0x1
#define SUPPORT_NOTIFY_CHANGE 0x2
#define SUPPORT_NOTIFY_RENAME 0x4
#define SUPPORT_NOTIFY_SECURITY 0x8
#define SUPPORT_NOTIFY_PASSTHROUGH 0x10000000

/*+ Путь к локальному registry. +*/
#define SUPPORT_REG_LOCAL _TEXT( "\\LOCAL" )
/*+ Путь к глобальному registry. +*/
#define SUPPORT_REG_GLOBAL _TEXT( "\\GLOBAL" )
/*+ Путь к изменяемому конфигурационному registry. +*/
#define SUPPORT_REG_DYNAMIC _TEXT( "\\DYNAMIC" )
/*+ Путь к локальному защищённому registry. +*/
#define SUPPORT_FKC_PROTECTED_LOCAL _TEXT( "\\PROTECTED_FKC_LOCAL" )
/*+ Путь к глобальному защищённому registry. +*/
#define SUPPORT_FKC_PROTECTED_GLOBAL _TEXT( "\\PROTECTED_FKC_GLOBAL" )
/*+ Путь к локальному защищённому registry. +*/
#define SUPPORT_REG_PROTECTED_LOCAL _TEXT( "\\PROTECTED_LOCAL" )
/*+ Путь к глобальному защищённому registry. +*/
#define SUPPORT_REG_PROTECTED_GLOBAL _TEXT( "\\PROTECTED_GLOBAL" )
/*+ Путь к конфигурационному registry. +*/
#define SUPPORT_REG_CONFIG _TEXT( "\\CONFIG" )
/*+ Путь к конфигурационному registry. +*/
#define SUPPORT_REG_LICENSE _TEXT( "\\LICENSE\\InprocServer32" )
#define SUPPORT_REG_APPPATH _TEXT( "\\APPPATH" )
#define SUPPORT_REG_CRYPTOGRAPHY _TEXT( "\\CRYPTOGRAPHY" )

#define SUPPORT_REG_POLICIES _TEXT( "\\POLICIES" )
#define SUPPORT_REG_SYSCONTROL _TEXT( "\\SYSCONTROL" )
#ifdef _WIN64
#define SUPPORT_REG_APPPATH32 _TEXT( "\\APPPATH32" )
#define SUPPORT_REG_CONFIG64 _TEXT( "\\CONFIG64" )
#endif
#define SUPPORT_REG_CRYPTOGRAPHY64 _TEXT( "\\CRYPTOGRAPHY64" )

/* Типы параметров. */
typedef unsigned int TSupType;

/* Типы параметров. */
typedef unsigned int TSupAccess;

/* Контекст в registry. */
struct TSupportRegistrySearchContext_;

typedef struct TSupportRegistrySearchContext_ TSupportRegistrySearchContext;

struct TSupportRegistrySearchValue_;

typedef struct TSupportRegistrySearchValue_ TSupportRegistrySearchValue;

#ifdef NO_SUP_NOTIFICATOR
typedef int TSupRegNotificator;
#else /* !NO_SUP_NOTIFICATOR */
struct TSupRegNotificator_;
typedef struct TSupRegNotificator_ TSupRegNotificator;
#endif /* !NO_SUP_NOTIFICATOR */

/* Значение таймаута по умолчанию */
#define DEF_DIALOG_TIMEOUT_VALUE 600

DWORD usenewreg(void) CPRO_CHECK_RESULT; /* переключение на новый имитатор. 0 -- удачно, не-0 -- ошибка */
DWORD rlsnewreg(void); /* завершаем работу с новым, переключаемся на старый. Всегда успешно */
DWORD isnewreg(void) CPRO_CHECK_RESULT;  /* 0 -- старый, не-0 -- новый */

/* Функция установки в конфиг значения таймаута диалоговых окон провайдера.
   Если start_timeout == NULL, стирает параметр.
   Иначе пишет в параметр * start_timeout.*/
DWORD support_set_to_config_dialog_timeout(BOOL is_global, int *start_timeout) CPRO_CHECK_RESULT;

/* Функция чтения значения таймаута диалоговых окон провайдера.
   Возвращает ERROR_FILE_NOT_FOUND в случае ошибки или отсутствия параметра в конфиге.
   Иначе возвращает ERROR_SUCCESS, и, если указан start_timeout, то в нем значение таймаута. */
DWORD support_get_from_config_dialog_timeout(BOOL is_global, int *start_timeout) CPRO_CHECK_RESULT;

/* Функция чтения значений таймаутов диалоговых окон провайдера */
void support_get_dialog_timeouts(int *start_timeout, int *show_timeout, int *resume_timeout);

/* Функция получения строкового параметра.
 *
 *  length [in,out]
 *  in - размер информации, которую можно заполнить без учёта нуль-терминатора
 *  out - необходимый размер для получения всей информации в символах без учёта нуль-терминатора
 */
DWORD support_registry_get_string(const TCHAR *path, size_t *length, TCHAR *dest) CPRO_CHECK_RESULT;

/*
 *  dest заканчивается двойным нуль-терминатором
 *
 *  length [in,out]
 *  in - размер информации, которую можно заполнить без учёта последнего нуль-терминатора
 *  out - необходимый размер для получения всей информации в символах без учёта последнего нуль-терминатора
 */
DWORD support_registry_get_multi_string(const TCHAR *path, size_t *length, TCHAR *dest) CPRO_CHECK_RESULT;

/* Функция получения long параметра. */
DWORD support_registry_get_long(const TCHAR *path, long *dest) CPRO_CHECK_RESULT;

/* Функция получения long long параметра. */
DWORD support_registry_get_long_long(const TCHAR *path, long long *dest) CPRO_CHECK_RESULT;

/* Функция получения Boolean параметра. */
DWORD support_registry_get_bool(const TCHAR *path, int *dest) CPRO_CHECK_RESULT;

/* Функция получения нетипизированного параметра. */
DWORD support_registry_get_hex(const TCHAR *path, size_t *size, void *dest) CPRO_CHECK_RESULT;

/* Функция записи строкового параметра. */
DWORD support_registry_put_string(const TCHAR *path, const TCHAR *src) CPRO_CHECK_RESULT;

/* Функция записи строкового параметра. */
DWORD support_registry_put_multi_string(const TCHAR *path, const TCHAR *src) CPRO_CHECK_RESULT;

/* Функция записи long параметра. */
DWORD support_registry_put_long(const TCHAR *path, long src) CPRO_CHECK_RESULT;

/* Функция записи long long параметра. */
DWORD support_registry_put_long_long(const TCHAR *path, long long src) CPRO_CHECK_RESULT;

/* Функция записи Boolean параметра. */
DWORD support_registry_put_bool(const TCHAR *path, int src) CPRO_CHECK_RESULT;

/* Функция записи нетипизированного параметра. */
DWORD support_registry_put_hex(const TCHAR *path, size_t size, const void *src) CPRO_CHECK_RESULT;

#if defined _WIN32
/* Функция записи access control list на параметр или секцию. */
DWORD support_registry_put_acl(const TCHAR *path, const void *src) CPRO_CHECK_RESULT;

/* Функция записи system access control list на параметр или секцию. */
DWORD support_registry_put_sacl(const TCHAR *path, const void *src) CPRO_CHECK_RESULT;

#if !defined EXCLUDE_READER

DWORD support_registry_get_sdecr(
    const TCHAR *path,
    const DWORD secInfo,
    void *pSec, DWORD *pSecLen,
    long *pError
    ) CPRO_CHECK_RESULT;

DWORD support_registry_put_sdecr(const TCHAR *path,
    const DWORD secInfo,
    void *pSec,
    long *pError
    ) CPRO_CHECK_RESULT;

DWORD support_folder_get_sdecr(
    const TCHAR *path,
    const DWORD secInfo,
    void *pSec,
    DWORD *pSecLen
    ) CPRO_CHECK_RESULT;


DWORD support_folder_put_sdecr(
    const TCHAR *path,
    const DWORD secInfo,
    const void *pSec
    ) CPRO_CHECK_RESULT;

#   endif  /* !EXCLUDE_READER */

#endif /* _WIN32 */

#if defined (_WIN32) && !defined (CSP_LITE)
/* Функция получения параметра PP_KEYSET_SEC_DESCR ветки реестра где лежит ключ. */
DWORD support_get_PP_KEYSET_SEC_DESCR(BYTE *pbData, DWORD *pdwDataLen) CPRO_CHECK_RESULT;
#endif

/* Функция записи секции. */
DWORD support_registry_put_section(const TCHAR *path) CPRO_CHECK_RESULT;

/* Функция проверки существования секции. */
DWORD support_registry_test_section(const TCHAR *path) CPRO_CHECK_RESULT;

/* Функция удаления параметра из реестра. */
DWORD support_registry_delete_param(const TCHAR *path, const TCHAR *src) CPRO_CHECK_RESULT;

/* Функция удаления секции из реестра. */
DWORD support_registry_delete_section(const TCHAR *path, const TCHAR *src) CPRO_CHECK_RESULT;

/* Функция открытия контекста. */
DWORD support_registry_search_open(const TCHAR *path, TSupportRegistrySearchContext **context, size_t *max_name, int subkey) CPRO_CHECK_RESULT;

/* Функция сравнения контекста поиска. */
int support_registry_search_cmp(TSupportRegistrySearchContext *left, TSupportRegistrySearchContext *right) CPRO_CHECK_RESULT;

/* Функция закрытия контекста. */
DWORD support_registry_search_close(
    TSupportRegistrySearchContext *context);

/* Функция сдвига указателя контекста поиска. */
DWORD support_registry_search_next(TSupportRegistrySearchContext *context, TSupportRegistrySearchValue **right) CPRO_CHECK_RESULT;

/* Функция поиска значения. */
DWORD support_registry_find(const TCHAR *path, TSupportRegistrySearchValue **value) CPRO_CHECK_RESULT;

DWORD support_registry_value_cpy(TSupportRegistrySearchValue **left, const TSupportRegistrySearchValue *right) CPRO_CHECK_RESULT;

/* Функция освобождения значения.
 * Всегда возвращает ERROR_SUCCESS. */
DWORD support_registry_value_free(
    TSupportRegistrySearchValue *src);

/*
 *  length [in,out]
 *  in - размер информации, которую можно заполнить без учёта нуль-терминатора
 *  out - необходимый размер для получения всей информации в символах без учёта нуль-терминатора
 */
DWORD support_registry_value_string(const TSupportRegistrySearchValue *src, size_t *length, TCHAR *dest) CPRO_CHECK_RESULT;

/*
 *  dest заканчивается двойным нуль-терминатором
 *
 *  length [in,out]
 *  in - размер информации, которую можно заполнить без учёта последнего нуль-терминатора
 *  out - необходимый размер для получения всей информации в символах без учёта последнего нуль-терминатора
 */
DWORD support_registry_value_multi_string(const TSupportRegistrySearchValue *src, size_t *length, TCHAR *dest) CPRO_CHECK_RESULT;

/* Функция получения long параметра. */
DWORD support_registry_value_long(const TSupportRegistrySearchValue *src, long *dest) CPRO_CHECK_RESULT;

DWORD support_registry_value_long_long(const TSupportRegistrySearchValue *src, long long *dest) CPRO_CHECK_RESULT;

DWORD support_registry_value_bool(const TSupportRegistrySearchValue *src, int *dest) CPRO_CHECK_RESULT;

DWORD support_registry_value_hex(const TSupportRegistrySearchValue *src, size_t *size, void *dest) CPRO_CHECK_RESULT;

DWORD support_registry_value_type(const TSupportRegistrySearchValue *src, TSupType *type, size_t *size) CPRO_CHECK_RESULT;

/*
 *  length [in,out]
 *  in - размер информации, которую можно заполнить без учёта нуль-терминатора
 *  out - необходимый размер для получения всей информации в символах без учёта нуль-терминатора
 */
DWORD support_registry_value_name(const TSupportRegistrySearchValue *src, size_t *length, TCHAR *dest) CPRO_CHECK_RESULT;

/*  Функция получения имени параметра.
 *
 *  length [in,out]
 *  in - размер информации, которую можно заполнить без учёта нуль-терминатора
 *  out - необходимый размер для получения всей информации в символах без учёта нуль-терминатора
 */
DWORD support_registry_get_param(TSupportRegistrySearchContext *context, size_t length, TCHAR *dest) CPRO_CHECK_RESULT;

/* Функция получения типа пути. */
DWORD support_registry_type(const TCHAR *path, TSupType *type, size_t *size) CPRO_CHECK_RESULT;

/* Функция получения типа пути. */
DWORD support_registry_check_access(const TCHAR *path, TSupAccess *acc) CPRO_CHECK_RESULT;

#ifdef NO_SUP_NOTIFICATOR
#ifdef _MSC_VER
#pragma warning (disable:4127)
#endif
#define support_registry_notify_set(a,b,n) 0
#define support_registry_notify_is(n) (DWORD)SCARD_W_CANCELLED_BY_USER
#define support_registry_notify_done(n)
#else /* !NO_SUP_NOTIFICATOR */
DWORD support_registry_notify_set(const TCHAR *path, unsigned flags, TSupRegNotificator **notificator) CPRO_CHECK_RESULT;

DWORD support_registry_notify_is(TSupRegNotificator *notificator) CPRO_CHECK_RESULT;

DWORD support_registry_notify_done(TSupRegNotificator *notificator) CPRO_CHECK_RESULT;
#endif /* !NO_SUP_NOTIFICATOR */

//
// Поддержка кэша чтения/записи из/в реестр.
//
#ifdef UNIX // Время кэширования в секундах.
#   define SRC_TIMEOUT (10)
#else // UNIX
#   define SRC_TIMEOUT (1)
#endif // UNIX

#if !defined(CSP_LITE)	// CPCSP-4228 - аномалии в драйвере
	    // Начало блока кэша реестра.
	    // Начало описания static структур данных для кэширования.
	    // t == CP - не использовать pCP_CALL_CTX, в этом случае pCC
	    //           должен быть равным 0 (функции уровня CP);
	    // t == CPC - использовать pCP_CALL_CTX (функции уровня CPС).
    #define SUPPORT_REGISTRY_CACHE_DECL(t, pCC) { \
	    SRC_##t##_pCP_CALL_CTX pCC_ = (pCC); \
	    static BOOL src_cached_ok_ = FALSE; \
	    SRC_##t##_CACHE_LOCK_DECL \
	    static SRC_##t##_timeval src_prev_ = { 0 };
		// Определения кэшируемых данных

	    // Начало раздела стирания кэш, блокировка текущего состояние на чтение
	    // после нее можно проверить закэшированные данные
    #define SUPPORT_REGISTRY_CACHE_INVALIDATE_1(t)  \
	    SRC_##t##_timeval src_cur_ = { SRC_TIMEOUT, SRC_TIMEOUT }; \
	    BOOL src_##t##_use_ = FALSE; \
	    BOOL src_cache_ = FALSE; \
	    BOOL src_try_check_ = FALSE; \
	    int src_try_cnt_ = 3; \
	    \
	    do { \
		src_try_check_ = FALSE; \
		src_cache_ = FALSE; \
		src_##t##_use_ = (0 == pCC_ || pCC_->hCSP->fSerialize) \
				 && 0 < src_try_cnt_--; \
			/* Если !fSerialize, то CPC_RWLOCK_*LOCK */ \
			/* могут возвращать ошибки, поэтому не */ \
			/* кэшируем */ \
			/* Для 0 == pCC_, rwlock_*lock имеют тип */ \
			/* void и никогда не возвращают ошибок */ \
		if(src_##t##_use_) { \
		    SRC_##t##_CACHE_INIT \
		    if(SRC_##t##_GET_TIME(pCC_, &src_cur_)) { \
			SRC_##t##_RWLOCK_RDLOCK(pCC_, src_lock_);

	    // проверка времени или условия (cond).
	    // cond == FALSE - инвалидировать кэш только по времени.
    #define SUPPORT_REGISTRY_CACHE_INVALIDATE_2(t, cond)  \
			    src_cache_ = src_cached_ok_ && \
			       src_cur_.tv_sec < src_prev_.tv_sec + SRC_TIMEOUT && \
			       src_cur_.tv_sec > src_prev_.tv_sec - SRC_TIMEOUT; \
			SRC_##t##_RWLOCK_UNLOCK(pCC_, src_lock_); \
		    }; \
		    if(!src_cache_ || (cond)) { \
			src_cache_ = FALSE; \
			SRC_##t##_RWLOCK_WRLOCK(pCC_, src_lock_); \
			support_try \
			    if (src_cached_ok_) { \
				    /* Если никто ещё не */ \
				    /* инвалидировал в параллель */ \
				src_cached_ok_ = FALSE; \
				src_prev_.tv_sec = 0;
				// Инвалидирование кэш. Недопустимы: return,
				// исключения и др.
				/*...*/

	    // Начало раздела стирания кэш, по времени или по условию (cond).
	    // cond == FALSE - инвалидировать кэш только по времени.
    #define SUPPORT_REGISTRY_CACHE_INVALIDATE(t, cond)  \
	    SUPPORT_REGISTRY_CACHE_INVALIDATE_1(t) \
	    SUPPORT_REGISTRY_CACHE_INVALIDATE_2(t, cond) \

	    // Начало раздела реального кода (реального обращения в реестр)
	    // в случае, если данные кэширования были инвалидированны.
    #define SUPPORT_REGISTRY_CACHE_NOCACHE(t)  \
				/*...*/ \
			    } \
			support_finally \
			SRC_##t##_RWLOCK_UNLOCK(pCC_, src_lock_); \
			support_finally_end; \
		    } \
		    /* Если !src_cache_, то кэш инвалидирован в */ \
		    /* этом потоке */ \
		}; \
		if(!src_##t##_use_ || !src_cache_) {
		    // Реальный доступ к реестру для записи или
		    // получения данных. Допустимы: return,
		    // исключения и т.п.
		    /*...*/

	    // Начало раздела заполнения данных кэширования по результатам
	    // реального кода (реального обращения в реестр).
	    // ok == TRUE - всегда заполнять данные кэширования.
    #define SUPPORT_REGISTRY_CACHE_FILL(t, ok) \
		    /*...*/ \
		    if(src_##t##_use_ & (ok)) { \
			SRC_##t##_RWLOCK_WRLOCK(pCC_, src_lock_); \
			support_try \
			    if (!src_cached_ok_) { \
				    /* Если никто ещё не */ \
				    /* заполнил в параллель */ \
				src_cached_ok_ = FALSE; \
				src_prev_.tv_sec = 0;
				// Заполнение кэш. Недопустимы: return,
				// исключения и др.
				/*...*/

	    // Начало раздела использования данных кэширования в случае
	    // если реальный код (реальное обращение в реестр) не вызывалось.
    #define SUPPORT_REGISTRY_CACHE_CACHE(t) \
				/*...*/ \
				if(SRC_##t##_GET_TIME(pCC_, &src_prev_)) { \
				    src_cached_ok_ = TRUE; \
				} \
			    } \
			support_finally \
			SRC_##t##_RWLOCK_UNLOCK(pCC_, src_lock_); \
			support_finally_end; \
		    } \
		} else if(src_##t##_use_) { \
			/* TODO: if(src_##t##_use_) преобразовать в */ \
			/* assert(src_##t##_use_); */ \
		    SRC_##t##_RWLOCK_RDLOCK(pCC_, src_lock_); \
		    support_try \
			if (!src_cached_ok_) { \
			        /* Если кто-то впараллель */ \
				/* инвалидировал кэш, то повтор */ \
			    src_try_check_ = TRUE; \
			} else {
			    // Чтение кэш. Недопустимы: return,
			    // исключения и др.
			    /*...*/

	    // Окончание блока кэша реестра.
    #define SUPPORT_REGISTRY_CACHE_END(t) \
			    /*...*/ \
			} \
		    support_finally \
		    SRC_##t##_RWLOCK_UNLOCK(pCC_, src_lock_); \
		    support_finally_end; \
		} \
	    } while(src_##t##_use_ && src_try_check_); \
	}
#else
    #define SUPPORT_REGISTRY_CACHE_DECL(t, pCC)         { int src_##t##_false_ = 0;
    #define SUPPORT_REGISTRY_CACHE_INVALIDATE(t, cond)  if(src_##t##_false_) {
    #define SUPPORT_REGISTRY_CACHE_NOCACHE(t)           } \
                                                        {
    #define SUPPORT_REGISTRY_CACHE_FILL(t, ok)          } \
                                                        if(src_##t##_false_) {
    #define SUPPORT_REGISTRY_CACHE_CACHE(t)
    #define SUPPORT_REGISTRY_CACHE_END(t)               }}
#endif

#if defined( __cplusplus )
}
#endif

#endif //SUPPORT_REGISTRY_H_INCLUDED
