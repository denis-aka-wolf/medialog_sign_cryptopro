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

#ifndef SUPPORT_ERRORS_H_INCLUDED
#define SUPPORT_ERRORS_H_INCLUDED

#ifdef __cplusplus
extern "C" {
#endif //__cplusplus

/* Общие ошибки, которые рекомендуется повторять в верхнем интерфейсе. */

/* Общий код ошибки: отсутствие ошибок или функция завершилась успешно. +*/
//#define (DWORD)ERROR_SUCCESS -> ERROR_SUCCESS

/*+ Общий код ошибки: нехватка памяти. +*/
//#define (DWORD)NTE_NO_MEMORY -> NTE_NO_MEMORY

/*+ Общий код ошибки: ПО неправильно установлено или искажено. +*/
//#define (DWORD)NTE_PROVIDER_DLL_FAIL -> NTE_PROVIDER_DLL_FAIL

/*+ Общий код ошибки: неправильно пареданы параметры. +*/
//#define (DWORD)ERROR_INVALID_PARAMETER -> ERROR_INVALID_PARAMETER

/*+ Общий код ошибки: Функция не поддерживается. +*/
//#define SUP_ERR_UNSUPPORTED -> ERROR_NOT_SUPPORTED

/*+ Тип ситуаций, не являющихся ошибками. +*/
#define CPR_ERR_RETCODE ((0<<31)|(1<<29)|(0x052D0000))

/*+ Тип ситуаций, являющихся ошибками. +*/
#define CPR_ERR_FAIL (((DWORD)1<<31)|((DWORD)1<<29)|(0x052D0000))

/*+ Код возврата: возможно несколько корретных ответов для данной функции. +*/
#define CPR_ERR_UNCERTAINTY (CPR_ERR_RETCODE|0x0001)
/*+ Код возврата: требуется продолжение выполнения операции. +*/
#define CPR_ERR_BLOCK (CPR_ERR_RETCODE|0x0002)

/*+ Ошибка: выполняются команды из разных транзакций. +*/
#define CPR_ERR_TRANSACTION (CPR_ERR_FAIL|0x0001)

/*+ Ошибка: Достиг нуля один из счетчиков. +*/
#define CPR_ERR_OPLIMIT (CPR_ERR_FAIL|0x0002)

/*+ Общий код ошибки: Неизвестная ошибка. +*/
//#define SUP_ERR_UNKNOWN -> CPR_ERR_UNCERTAINTY, ERROR_INVALID_PARAMETER

/*+ Общий код ошибки: Отказ от выполнения операции. +*/
//#define SUP_ERR_CANCEL -> (DWORD)SCARD_W_CANCELLED_BY_USER

/*+ Общий код ошибки: Недостаточно прав. +*/
//#define SUP_ERR_RIGHTS -> NTE_PERM

//#define SUP_ERR_CONNECT -> (DWORD)SCARD_E_READER_UNAVAILABLE

/*+ Общий код ошибки: функция отключена. +*/
//#define SUP_ERR_FEATURE_DISABLED -> NTE_PERM

/*+ Код ошибки функции поддержки: Секция, ключ или параметр не найден. +*/
//#define SUP_ERR_KEY_NOT_FOUND -> ERROR_FILE_NOT_FOUND

/*+ Код ошибки функции поддержки: Секция, ключ или параметр искажены. +*/
//#define SUP_ERR_KEY_INVALID -> ERROR_FILE_INVALID

/*+ Код ошибки функции поддержки: Неправильный язык или ресурс. +*/
//#define SUP_ERR_RESOURCE -> ERROR_RESOURCE_NOT_PRESENT

/*+ Код ошибки, примерно означавший "не подключилась сторонняя библиотека, необходимая для работы модуля поддержки".
Обрабатывалась странно. +*/
//#define SUP_ERR_INSTALL_ADD1 -> ERROR_INVALID_DLL

unsigned long support_get_last_error(void) CPRO_CHECK_RESULT;
void support_set_last_error(unsigned long);

#ifdef __cplusplus
}
#endif //__cplusplus

#endif //SUPPORT_ERRORS_H_INCLUDED
