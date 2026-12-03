#ifndef _EKE_EXAMPLE_STDAFX_H_INCLUDED
#define _EKE_EXAMPLE_STDAFX_H_INCLUDED

#ifndef _WIN32_WINNT		// Allow use of features specific to Windows XP or later.
#define _WIN32_WINNT 0x0501	// Change this to the appropriate value to target other versions of Windows.
#endif

#include "cpcsp/csp_common.h"
#include <string.h>
#include <stdio.h>

#ifndef UNIX
#include <windows.h>
#include <wincrypt.h>
#else // UNIX
#include "CSP_WinCrypt.h"
#include <dlfcn.h>
#endif // UNIX

#include "cpcsp/WinCryptEx.h"

#include "platformstream.h"
#include "EasyElliptic.h"
#include "ECParams.h"
#include "EllipticFunctions.h"
#include "EasyArithm.h"

#ifndef DebugErrorFL
#define DebugErrorFL printf
#endif

#endif //_EKE_EXAMPLE_STDAFX_H_INCLUDED
