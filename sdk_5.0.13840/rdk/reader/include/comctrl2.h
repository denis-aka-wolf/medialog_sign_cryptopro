#ifndef _COMCTRL2_H_INCLUDED
#define _COMCTRL2_H_INCLUDED

#ifdef _WIN32
// Уберем совсем предупреждение C4201
// (nonstandard extension used : nameless struct/union)
// т.к. оно активно используется в системных заголовках,
// а предназначенное для борьбы с ним лекарство - макрос NONAMELESSUNION
// не работает в полном объеме.
#pragma warning(disable:4201)
#include <windows.h>
#include <commctrl.h>

#define SHInitExtraControls() InitCommonControls()

#else // !_WIN32
#define SHInitExtraControls()
#endif // _WIN32

#endif // _COMCTRL2_H_INCLUDED
