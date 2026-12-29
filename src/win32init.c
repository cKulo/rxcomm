/*
win32init.c

Contains startup code for a Win32 REXX Function Library
*/

#include <windows.h>
#include "rexxsaa.h"
#include "RxComm.h"
#include "extern.h"



/* Where we store the addresses of functions we call within the REXX Interpreter DLL. We
 * dynamically link to the interpreter's functions (by fetching the addresses of its
 * callable functions via WIN32's GetProcAddress()), rather than statically linking to
 * it by telling the linker to include some .LIB file for a specific interpreter. In
 * this way, we support several different WIN32 REXX interpreters in this one version of RXCOMM
 */
APIRET (APIENTRY *RexxVariablePoolA)(PSHVBLOCK);
APIRET (APIENTRY *RexxRegisterFunctionDllA)(PSZ, PSZ, PSZ);
APIRET (APIENTRY *RexxDeregisterFunctionA)(PSZ);
PVOID  (APIENTRY *RexxAllocateMemoryA)(ULONG);
APIRET (APIENTRY *RexxFreeMemoryA)(PVOID);
APIRET (APIENTRY *RexxRaiseConditionA)(ULONG, ULONG, CONST CHAR *, CONST CHAR *);

/* The names of the functions in the REXX Interpreter DLL we call */
static const char	RxVariablePool[]		= "RexxVariablePool";
static const char	RxRegisterFunctionDll[]	= "RexxRegisterFunctionDll";
static const char	RxDeregisterFunction[]	= "RexxDeregisterFunction";
static const char	RxAllocateMemory[]		= "RexxAllocateMemory";
static const char	RxFreeMemory[]			= "RexxFreeMemory";
static const char	RxRaiseCondition[]		= "RexxRaiseCondition";

/* The names of some REXX Interpreter's we know about. (They must be in DLL form).
 * The ones we support (in this order) are Reginald, Regina, Object Rexx, WinRexx.
 */
const char Interpreters[] = {"REGINALD\0\
REGINA\0\
REXXAPI\0\
RXREXX\0\
WREXX32\0\
\0"};	/* Must end with an extra 0 */

/* Clear if using Reginald interpreter (and we therefore can tap into some new features) */
CHAR			Interpreter;

#define REGINALD_REXX	0
#define REGINA_REXX		1
#define OBJECT_REXX		2
#define ENTERPRISE_REXX	3
#define PERSONAL_REXX	4



/* Stubs to replace the RexxAllocateMemory() and RexxFreeMemory()
 * APIs for interpreters that don't have those
 */
PVOID APIENTRY get_mem(ULONG size)
{
	return(GlobalAlloc(GMEM_FIXED, size));
}

APIRET APIENTRY free_mem(PVOID ptr)
{
	GlobalFree(ptr);
	return(0);
}





/* *********************** to_upper() ************************
 * Converts a single alpha character to upper case.
 *
 * chr =	Character to upper case.
 *
 * RETURNS: Upper-cased character if it was an alpha character.
 */

char to_upper(unsigned char chr)
{
	return((char)CharUpper((LPTSTR)chr));
}





/* =========================================================================
 * =========================================================================
 * The following functions are RXCOMM initialization routines, called once
 * before any RXCOMM functions may be used by a REXX script. What they do is
 * register (with the REXX interpreter) the REXX-callable RXCOMM functions.
 *
 * There are complementary cleanup routines, called after RXCOMM is no longer
 * needed.
 *
 * Unless otherwise noted, these do not post any error message. So the caller
 * must take care of that.
 * =========================================================================
 * =========================================================================
 */

/************************ deregister_funcs() *************************
 * Deregisters all of the functions in this DLL on behalf of the REXX
 * script. A companion to register_funcs().
 *
 * stop =	The function name within RxFncTable[] at which to stop
 *			deregistering functions. Used in case of an error in
 *			register_funcs().
 */

void deregister_funcs(const char *stop)
{
    const char	*ptr;
#if !defined(REGINALD_ONLY)
	char		*dest;
	char		buf[80];
#endif

	/* Get first function name */
	ptr = &FncTable[0];

	/* Deregister each one of the REXX functions in this DLL */

	/* Another function? */
	while (*ptr && ptr < stop)
	{
#if defined(REGINALD_ONLY)
		(*RexxDeregisterFunctionA)((char *)ptr);
		while (*(ptr)++);
#else
		/* Make the name upper-case */
		dest = &buf[0];
		do
		{
		} while ((*(dest)++ = to_upper(*(ptr)++)));

		(*RexxDeregisterFunctionA)(&buf[0]);
#endif	/* REGINALD_ONLY */
	}
}





/************************* register_funcs() **************************
 * Registers all of the functions in this DLL on behalf of the REXX
 * script.
 *
 * RETURNS: 0 if success, or one of the REXXSAA API error numbers for
 * RexxRegisterFunctionDll().
 */

int register_funcs(void)
{
    const char	*ptr;
	APIRET		rc;
#if !defined(REGINALD_ONLY)
    const char	*source;
	char		*dest;
	char		buf[80];
#endif

	/* Get first function name */
	ptr = &FncTable[0];

	/* Register each one of the REXX functions in this DLL */

	/* Another function? */
	while (*ptr)
	{
		/* Reginald uppercases the name, so we don't need to do that */
#if defined(REGINALD_ONLY)
		if ((rc = (*RexxRegisterFunctionDllA)((char *)ptr, (char *)&LibName[0], (char *)ptr)))
		{
			/* An error. Deregister whatever functions we have already registered,
			 * and then get out of here.
			 */
			deregister_funcs(ptr);
			return(rc);
		}

		while (*(ptr)++);

		/* For other interpreters, we can't be sure if they uppercase
		 * the name, so we do it ourselves
		 */
#else
		/* Make the name upper-case */
		source = ptr;
		dest = &buf[0];
		do
		{
		} while ((*(dest)++ = to_upper(*(ptr)++)));

		rc = (*RexxRegisterFunctionDllA)(&buf[0], (char *)&LibName[0], (char *)source);
		switch (rc)
		{
			case RXFUNC_OK:
			case RXFUNC_DEFINED:
				break;
			default: 
			{
				deregister_funcs(source);
				return(rc);
			}
		}

#endif	/* REGINALD_ONLY */
	}

	return(0);
}





/***************************** RexxRegisterFuncs() ******************************
 * This is called by the interpreter to auto-load our REXX-callable functions.
 * It must be called RexxRegisterFuncs().
 */

APIRET APIENTRY RexxRegisterFuncs(void)
{
	/* Register all of the REXX functions in this DLL */
	return(register_funcs());
}





/*************************** DllMain() *******************************
 * Called by Windows operating system whenever a process attaches or
 * detaches from RXCOMMDLL. Used here to provide proper initialization and
 * clean-up of RXCOMM.
 *
 * NOTE: When RXCOMM is being made as a standalone DLL, then we use dynamic
 * linking to the REXX interpreter, so that we can support several
 * different interpreters with one version of RXCOMM.DLL.
 */
#ifndef NDEBUG
BOOL WINAPI DllMain(HANDLE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
#else
BOOL WINAPI _DllMainCRTStartup(HANDLE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
#endif
{
	switch(fdwReason)
	{
		/* ============================================================== */
		case DLL_PROCESS_ATTACH:
		{
			HMODULE			handle;
			const char		*ptr;

			/* Find out which REXX Interpreter loaded me. Assume Reginald
			 * (ie, that's the first one in our list). Make sure that it's
			 * one of our supported REXX interpreters and get a handle to
			 * it
			 */
			Interpreter = 0;
			ptr = &Interpreters[0];
			do
			{
				/* If this is it, stop searching */
				if ((handle = GetModuleHandle(ptr))) break;
				/* Can't be Reginald */
				Interpreter++;

				/* Next interpreter name */
				while (*(ptr)++);

				/* Any more? */
			} while (*ptr);

			/* I don't know about any others, so fail */
			if (!handle) return(0);

			// Get the address of the RexxRegisterFunctionDll() function within the
			// interpreter (ie, use dynamic linking to the interpreter)
			RexxRegisterFunctionDllA = GetProcAddress((HINSTANCE)handle, &RxRegisterFunctionDll[0]);

			// Get the address of the RexxDeregisterFunction() function
			RexxDeregisterFunctionA = GetProcAddress((HINSTANCE)handle, &RxDeregisterFunction[0]);

			// Get the address of the RexxAllocateMemory() function. Some interpreters
			// may not have this since it is non-standard
			RexxFreeMemoryA = GetProcAddress((HINSTANCE)handle, &RxFreeMemory[0]);
			if (!(RexxAllocateMemoryA = GetProcAddress((HINSTANCE)handle, &RxAllocateMemory[0])))
			{
				// Use some default stubs that just call GlobalAlloc() and GlobalFree()
				// and hope that this supported interpreter at least does the sensible
				// thing of using the same
				RexxAllocateMemoryA = get_mem;
				RexxFreeMemoryA = free_mem;
			}

			// Extra support for Reginald
			RexxRaiseConditionA = GetProcAddress((HINSTANCE)handle, &RxRaiseCondition[0]);

			// Object REXX has some of its REXX API in REXXAPI.DLL,
			// and others such as RexxVariablePool in REXX.DLL. Sigh!
			if (Interpreter == OBJECT_REXX) handle = GetModuleHandle("REXX");

			// Get the address of the RexxVariablePool() function
			if (!(RexxVariablePoolA = GetProcAddress((HINSTANCE)handle, &RxVariablePool[0])))
			{
				return(0);
			}

			// Both WinRexx and Personal Rexx load and unload this DLL before and
			// after each call to any function in it. If this DLL does not remain resident
			// a new copy of the DLL is loaded together with its data. What happens
			// then is any data set by one call to an external function is lost
			// and there is no persistence of data. (What a *terrible* way to design
			// WIN32 software! Use WinRexx and Personal Rexx as examples of how *not*
			// to write Windows software!) So we need to ensure that when the DLL
			// starts, it stays resident, and when the DLL finishes it is unloaded
			if ((Interpreter == ENTERPRISE_REXX) || (Interpreter == PERSONAL_REXX)) LoadLibrary(&LibName[0]);

			break;
		}

		/* ============================================================== */
		case DLL_THREAD_ATTACH:
		{
			/* We don't need to do anything for THREAD ATTACH, so we can
			 * disable this support
			 */
			DisableThreadLibraryCalls(hinstDLL);
			break;
		}

		/* ============================================================== */
		case DLL_PROCESS_DETACH:
		{
			RXCOMDEV	*item;

			// Free all devices still open
			while (RxcommHandles)
			{
				item = RxcommHandles;
				RxcommHandles = item->next;
				CloseHandle(item->handle);
				GlobalFree(item);
			}

			// Unload DLL if using the dreadful WinRexx or Personal Rexx
			if ((Interpreter == ENTERPRISE_REXX) || (Interpreter == PERSONAL_REXX)) FreeLibrary(hinstDLL);
		}
	}

	/* Success */
	return(1);
}
