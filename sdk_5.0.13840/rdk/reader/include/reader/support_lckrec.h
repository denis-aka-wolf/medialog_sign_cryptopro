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

#ifndef SUPPORT_LCKREC_H
#define SUPPORT_LCKREC_H

#include "cpcsp/csp_common.h"
#include "reader/support_base_defs.h"

#if defined( __cplusplus )
extern "C" {
#endif //__cplusplus

//
// Контроль захвата/освобождения блокировок. А так же их освобождения при
// возникновении необработанных C++ исключений и сигналов.
//

#define SLR_DNTABR	(1)	// Даже в случае DEBUG всё равно не делать abort(),
				// только протокольное сообщение.
#define SLR_NORMAL	(0)	// Для DEBUG - сообщение в протокол и abort(), в
				// противном случае, только сообщение.

typedef void(*slr_pfDestruct_t)(void *);
// Указатель на функцию освобождения блокировки.

#if !defined(CSP_LITE) && defined UNIX && (SECURITY_LEVEL > KC1)
#define ENABLE_SLR_STACK
#endif

// Регистрируем захват блокировки.
void  support_lckrec_push_slr_impl(void *pvLock, slr_pfDestruct_t pfUnlock);
// Регистрируем освобождение блокировки.
void  support_lckrec_pop_slr_impl(void *pvLock);
// Проверяем, что в стеке зарегистрированых блокировок
// не больше uBottom записей.
DWORD support_lckrec_check_slr_impl(unsigned uDntAbr, unsigned uBottom) CPRO_CHECK_RESULT;
// Освобождаем записанные блокировки до уровня uBottom записей.
DWORD support_lckrec_flush_slr_impl(unsigned uDntAbr, unsigned uBottom) CPRO_CHECK_RESULT;
// Возвращает количество записанных блокировок в стеке.
unsigned support_lckrec_top_slr_impl(void) CPRO_CHECK_RESULT;

#if defined (ENABLE_SLR_STACK)
#define support_lckrec_push(pvLock, pfUnlock) \
	support_lckrec_push_slr_impl((pvLock), (pfUnlock))
#define support_lckrec_pop(pvLock) \
	support_lckrec_pop_slr_impl((pvLock))
#define support_lckrec_check(uDntAbr, uBottom) \
	support_lckrec_check_slr_impl((uDntAbr), (uBottom))
#define support_lckrec_flush(uDntAbr, uBottom) \
	support_lckrec_flush_slr_impl((uDntAbr), (uBottom))
#define support_lckrec_top() \
	support_lckrec_top_slr_impl()
#else
static SUP_INLINE void support_lckrec_push(void *pvLock, slr_pfDestruct_t pfUnlock)
{
    UNUSED(pvLock);
    UNUSED(pfUnlock);
}

static SUP_INLINE void support_lckrec_pop(void *pvLock)
{
    UNUSED(pvLock);
}

static SUP_INLINE DWORD support_lckrec_check(unsigned uDntAbr, unsigned uBottom)
{
    UNUSED(uDntAbr);
    UNUSED(uBottom);
    return (DWORD)ERROR_SUCCESS;
}

static SUP_INLINE DWORD support_lckrec_flush(unsigned uDntAbr, unsigned uBottom)
{
    UNUSED(uDntAbr);
    UNUSED(uBottom);
    return (DWORD)ERROR_SUCCESS;
}

static SUP_INLINE unsigned  support_lckrec_top(void)
{
    return 0;
}
#endif // ENABLE_SLR_STACK

// Функции отладочного динамического контроля блокировок
#if defined(DEBUG) || defined(_DEBUG)
#define SLR_DEBUG_CHECK_TOP(uT) unsigned (uT) = support_lckrec_top()
#define SLR_DEBUG_CHECK(uT)     (support_lckrec_check(SLR_NORMAL, (uT)))
#else
#define SLR_DEBUG_CHECK_TOP(uT) unsigned (uT)
#define SLR_DEBUG_CHECK(uT)     ((void)(uT))
#endif

#if defined( __cplusplus )
}
#endif //__cplusplus

#endif // SUPPORT_LCKREC_H
