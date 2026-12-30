// RXCOMM.c - Ported to Windows x64 for Open Object Rexx (ooRexx 5.2+)
//
// RxComm -- REXX function package for serial communications
//
// Copyright (C) 2001 Christian Kulovits 
// 
// This program is free software; you can redistribute it and/or modify it under 
// the terms of the GNU General Public License as published by the Free Software 
// Foundation; either version 2 of the License, or (at your option) any later 
// version.
// 
// This program is distributed in the hope that it will be useful, but WITHOUT ANY 
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A 
// PARTICULAR PURPOSE. See the GNU General Public License for more details.
// 
// You should have received a copy of the GNU General Public License along with 
// this program; if not, write to the Free Software Foundation, Inc., 59 Temple 
// Place, Suite 330, Boston, MA 02111-1307 USA
//
//
// AUTHOR
// 
// Christian Kulovits
// Schlossgasse 1/17
// 1050 Wien
// Austria
//
// email to: christian@kulovits.at
//


#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// Official ooRexx SDK Header (located in %OOREXX_HOME%\api)
#define INCL_REXXSAA
#include <rexx.h>

#include "RxComm.h"

// ooRexx error return codes fallback if not defined in older headers
#ifndef RXERR_ARGMISSING
#define RXERR_ARGMISSING        40
#define RXERR_TOOMANYARGS       40
#define RXERR_TOOFEWARGS        40
#define RXERR_ARGWHOLENUM       40
#define RXERR_ARGZEROPOS        40
#define RXERR_INVALID_RESULT    40
#define RXERR_INVALID_VAR       40
#define RXERR_TOO_LONG_STRING   40
#define RXERR_INVOPT            40
#define RXERR_ONECHAR           40
#define RXERR_STORAGE_EXHAUSTED 5
#define MAKEFUNCARG(x)          0
#endif

// Process-specific global list of open COM handles
RXCOMDEV *RxcommHandles = NULL;

// Set to 0 to use "RxCommError", or 6 to use "Error" (offset into "RXCOMMERROR")
UCHAR UseRxCommError = 6;

static const char VersionNumber[] = "1.5-x64";
const char LibName[] = RXCOMM_DLL_NAME;

#define API_RXCOMMREAD              1
#define API_RXCOMMOPEN              2
#define API_RXCOMMWRITE             3
#define API_RXCOMMCLOSE             4
#define API_RXCOMMCLEARBREAK        5
#define API_RXCOMMCLEARERROR        6
#define API_RXCOMMCONFIGDIALOG      7
#define API_RXCOMMESCAPEFUNCTION    8
#define API_RXCOMMFLUSH             9
#define API_RXCOMMGETMASK           10
#define API_RXCOMMGETMODEMSTATUS    11
#define API_RXCOMMGETSTATE          12
#define API_RXCOMMGETTIMEOUTS       13
#define API_RXCOMMPURGE             14
#define API_RXCOMMSETBREAK          15
#define API_RXCOMMSETMASK           16
#define API_RXCOMMSETSTATE          17
#define API_RXCOMMSETTIMEOUTS       18
#define API_RXCOMMSETUP             19
#define API_RXCOMMTRANSMITCHAR      20
#define API_RXCOMMWAITEVENT         21
#define API_RXCOMMINIT              22

const char FncTable[] = {
    "RxCommRead\0"
    "RxCommOpen\0"
    "RxCommWrite\0"
    "RxCommClose\0"
    "RxCommClearBreak\0"
    "RxCommClearError\0"
    "RxCommConfigDialog\0"
    "RxCommEscapeFunction\0"
    "RxCommFlush\0"
    "RxCommGetMask\0"
    "RxCommGetModemStatus\0"
    "RxCommGetState\0"
    "RxCommGetTimeouts\0"
    "RxCommPurge\0"
    "RxCommSetBreak\0"
    "RxCommSetMask\0"
    "RxCommSetState\0"
    "RxCommSetTimeouts\0"
    "RxCommSetup\0"
    "RxCommTransmitChar\0"
    "RxCommWaitEvent\0"
    "RxCommInit\0"
    "RxCommVersion\0"
    "RxCommDropFuncs\0"
    "\0"
};

const char LoadFuncsName[] = "RXCOMMLOADFUNCS";

static const char Copyright[] =
    "  *--------------------------------------------------------------*\r\n"
    "  * RxComm 1.5 (x64) - REXX package for serial communications    *\r\n"
    "  * (c) Copyright 2001 Christian Kulovits                        *\r\n"
    "  *--------------------------------------------------------------*\r\n";

static const char WaitOpts[] = {
    "EV_RXCHAR\0EV_RXFLAG\0EV_TXEMPTY\0EV_CTS\0EV_DSR\0EV_RLSD\0"
    "EV_BREAK\0EV_ERR\0EV_RING\0EV_PERR\0EV_RX80FULL\0EV_EVENT1\0EV_EVENT2\0\0"
};
static const DWORD WaitMasks[] = {
    EV_RXCHAR, EV_RXFLAG, EV_TXEMPTY, EV_CTS, EV_DSR, EV_RLSD,
    EV_BREAK, EV_ERR, EV_RING, EV_PERR, EV_RX80FULL, EV_EVENT1, EV_EVENT2
};

static const char CommMask[] = "MASK";
static const char ModemStatOpts[] = { "MS_CTS_ON\0MS_DSR_ON\0MS_RING_ON\0MS_RLSD_ON\0\0" };

static const char EscOpts[] = {
    "SETXOFF\0SETXON\0SETRTS\0CLRRTS\0SETDTR\0CLRDTR\0RESETDEV\0SETBREAK\0CLRBREAK\0\0"
};
static const DWORD EscMasks[] = {
    SETXOFF, SETXON, SETRTS, CLRRTS, SETDTR, CLRDTR, RESETDEV, SETBREAK, CLRBREAK
};

static const char Short_Constants[] = {
    "NOPARITY\0ODDPARITY\0EVENPARITY\0MARKPARITY\0SPACEPARITY\0"
    "ONESTOPBIT\0ONE5STOPBITS\0TWOSTOPBITS\0\0"
};
static const unsigned short Short_Values[] = {
    NOPARITY, ODDPARITY, EVENPARITY, MARKPARITY, SPACEPARITY,
    ONESTOPBIT, ONE5STOPBITS, TWOSTOPBITS
};

static const char Short_Constants2[] = {
    "DATABITS_5\0DATABITS_6\0DATABITS_7\0DATABITS_8\0DATABITS_16\0DATABITS_16X\0"
    "STOPBITS_10\0STOPBITS_15\0STOPBITS_20\0"
    "PARITY_NONE\0PARITY_ODD\0PARITY_EVEN\0PARITY_MARK\0PARITY_SPACE\0\0"
};
static const unsigned short Short_Values2[] = {
    DATABITS_5, DATABITS_6, DATABITS_7, DATABITS_8, DATABITS_16, DATABITS_16X,
    STOPBITS_10, STOPBITS_15, STOPBITS_20,
    PARITY_NONE, PARITY_ODD, PARITY_EVEN, PARITY_MARK, PARITY_SPACE
};

static const char MaxDword[] = "MAXDWORD";
static const char BaudRate[] = "BAUDRATE";
static const char XonLim[] = "XONLIM";
static const char XoffLim[] = "XOFFLIM";
static const char ByteSize[] = "BYTESIZE";
static const char Parity[] = "PARITY";
static const char StopBits[] = "STOPBITS";
static const char XonChar[] = "XONCHAR";
static const char XoffChar[] = "XOFFCHAR";
static const char ErrorChar[] = "ERRORCHAR";
static const char EofChar[] = "EOFCHAR";
static const char EvtChar[] = "EVTCHAR";

static const char DCB_BitNames[] = {
    "FBINARY\0FPARITY\0FOUTXCTSFLOW\0FOUTXDSRFLOW\0FDTRCONTROL\0"
    "FDSRSENSITIVITY\0FTXCONTINUEONXOFF\0FOUTX\0FINX\0FERRORCHAR\0"
    "FNULL\0FRTSCONTROL\0FABORTONERROR\0\0"
};

static const char ErrorName[] = { 'R','X','C','O','M','M','E','R','R','O','R' };
static const char One[] = { '1' };
static const char Zero[] = { '0' };

static const char CommStat_BitNames[] = {
    "FCTSHOLD\0FDSRHOLD\0FRLSDHOLD\0FXOFFHOLD\0FXOFFSENT\0FEOF\0FTXIM\0\0"
};

static const char CommError_BitNames[] = {
    "CE_DNS\0CE_IOE\0CE_OOP\0CE_PTO\0CE_MODE\0CE_BREAK\0"
    "CE_FRAME\0CE_RXOVER\0CE_TXFULL\0CE_OVERRUN\0CE_RXPARITY\0\0"
};
static const DWORD CommError_BitMasks[] = {
    CE_DNS, CE_IOE, CE_OOP, CE_PTO, CE_MODE, CE_BREAK,
    CE_FRAME, CE_RXOVER, CE_TXFULL, CE_OVERRUN, CE_RXPARITY
};

static const char cbInQue[] = "CBINQUE";
static const char cbOutQue[] = "CBOUTQUE";

static const char ReadIntervalTimeout[] = "ReadIntervalTimeout";
static const char ReadTotalTimeoutMultiplier[] = "ReadTotalTimeoutMultiplier";
static const char ReadTotalTimeoutConstant[] = "ReadTotalTimeoutConstant";
static const char WriteTotalTimeoutMultiplier[] = "WriteTotalTimeoutMultiplier";
static const char WriteTotalTimeoutConstant[] = "WriteTotalTimeoutConstant";

static const char PurgeOpts[] = {
    "PURGE_TXABORT\0PURGE_RXABORT\0PURGE_TXCLEAR\0PURGE_RXCLEAR\0\0"
};
static const unsigned long PurgeMasks[] = {
    PURGE_TXABORT, PURGE_RXABORT, PURGE_TXCLEAR, PURGE_RXCLEAR
};

static const char FormUnsigned[] = "%lu";
static const char FormHexLong[] = "%08lX";
static const char FormHexShort[] = "%04lX";
static const char FormUnknown[] = "Unknown error: %08lX";
static const char RexxVarErr[] = "Error setting or fetching a REXX variable";
static const char FormSigned[] = "%d";

/*********************************************************************
 * DLL Entry Point & REXX Function Registration (ooRexx 5.2+)
 *********************************************************************/

static long register_funcs(void)
{
    const char *ptr = FncTable;
    RexxReturnCode  rc = 0;

    while (*ptr)
    {
        rc = RexxRegisterFunctionDll(ptr, LibName, ptr);
        if (rc != RXFUNC_OK && rc != RXFUNC_DEFINED)
            return (long)rc;
        while (*ptr++);
    }
    return 0;
}

static void deregister_funcs(void)
{
    const char *ptr = FncTable;
    while (*ptr)
    {
        RexxDeregisterFunction(ptr);
        while (*ptr++);
    }
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved)
{
    if (fdwReason == DLL_PROCESS_DETACH)
    {
        // Close any leftover COM handles when unloading
        while (RxcommHandles)
        {
            RXCOMDEV *next = RxcommHandles->next;
            CloseHandle(RxcommHandles->handle);
            GlobalFree(RxcommHandles);
            RxcommHandles = next;
        }
    }
    return TRUE;
}
/*********************************************************************
 * Helper Functions (x64-safe)
 *********************************************************************/

BOOL str2num(RXSTRING *rx, PVOID pNumber, DWORD numTyp)
{
    PSZ         numStr;
    size_t      numLth;
    ULONG_PTR   number = 0;
    ULONG_PTR   max;
    USHORT      radix;
    USHORT      length;
    USHORT      ind  = 0;
    USHORT      pos  = 0;
    SHORT       Sign = 0;

    if ((numLth = rx->strlength))
    {
        numStr = rx->strptr;

        switch (numTyp)
        {
            case BIN2BYTE:   length =  8; radix =  2; max = CHAR_MAX;  break;
            case BIN2SHORT:  length = 16; radix =  2; max = SHRT_MAX;  break;
            case BIN2USHORT: length = 16; radix =  2; max = USHRT_MAX; break;
            case BIN2LONG:   length = 32; radix =  2; max = LONG_MAX;  break;
            case BIN2ULONG:  length = 32; radix =  2; max = ULONG_MAX; break;

            case OCT2BYTE:   length =  3; radix =  8; max = CHAR_MAX;  break;
            case OCT2SHORT:  length =  6; radix =  8; max = SHRT_MAX;  break;
            case OCT2USHORT: length =  6; radix =  8; max = USHRT_MAX; break;
            case OCT2LONG:   length =  9; radix =  8; max = LONG_MAX;  break;
            case OCT2ULONG:  length =  9; radix =  8; max = ULONG_MAX; break;

            case DEC2BYTE:   length =  3; radix = 10; max = CHAR_MAX;  break;
            case DEC2SHORT:  length =  5; radix = 10; max = SHRT_MAX;  break;
            case DEC2USHORT: length =  5; radix = 10; max = USHRT_MAX; break;
            case DEC2LONG:   length = 10; radix = 10; max = LONG_MAX;  break;
            case DEC2ULONG:  length = 10; radix = 10; max = ULONG_MAX; break;
            case DEC2HANDLE: length = 20; radix = 10; max = (ULONG_PTR)-1; break;

            case HEX2BYTE:   length =  2; radix = 16; max = CHAR_MAX;  break;
            case HEX2SHORT:  length =  4; radix = 16; max = SHRT_MAX;  break;
            case HEX2USHORT: length =  4; radix = 16; max = USHRT_MAX; break;
            case HEX2LONG:   length =  8; radix = 16; max = LONG_MAX;  break;
            case HEX2ULONG:  length =  8; radix = 16; max = ULONG_MAX; break;

            default:
                return FALSE;
        }

        while (numLth > 0 && *numStr == ' ') { numStr++; numLth--; }
        if (numLth > 0 && *numStr == '+')    { numStr++; numLth--; }

        if (numLth > 0 && *numStr == '-')
        {
            if (numTyp != DEC2SHORT && numTyp != DEC2LONG)
                return FALSE;
            Sign = -1;
            numStr++;
            numLth--;
        }

        if (!numLth) return FALSE;

        do {
            unsigned char ch = (unsigned char)*numStr;
            if (ch >= '0' && ch <= '9')
                ind = ch - '0';
            else if (ch >= 'a' && ch <= 'f')
                ind = 10 + (ch - 'a');
            else if (ch >= 'A' && ch <= 'F')
                ind = 10 + (ch - 'A');
            else
                ind = 255;

            if (ind < radix)
            {
                number = number * radix + ind;
                if (number > (max - Sign)) return FALSE;
                pos++;
                numStr++;
                numLth--;
            }
        } while ((pos < length) && (ind < radix) && (numLth > 0));

        while (numLth > 0 && *numStr == ' ') { numStr++; numLth--; }
    }

    if (numLth > 0 && *numStr != '\0') return FALSE;

    switch (numTyp)
    {
        case BIN2BYTE: case OCT2BYTE: case DEC2BYTE: case HEX2BYTE:
            *((PBYTE)pNumber) = (BYTE)number;
            break;
        case BIN2USHORT: case OCT2USHORT: case DEC2USHORT: case HEX2USHORT:
            *((PUSHORT)pNumber) = (USHORT)number;
            break;
        case BIN2ULONG: case OCT2ULONG: case DEC2ULONG: case HEX2ULONG:
            *((PULONG)pNumber) = (ULONG)number;
            break;
        case DEC2HANDLE:
            *((ULONG_PTR *)pNumber) = (ULONG_PTR)number;
            break;
        case BIN2SHORT: case OCT2SHORT: case DEC2SHORT: case HEX2SHORT:
            *((PSHORT)pNumber) = (Sign < 0) ? (SHORT)(0 - (SHORT)number) : (SHORT)number;
            break;
        case BIN2LONG: case OCT2LONG: case DEC2LONG: case HEX2LONG:
            *((PLONG)pNumber) = (Sign < 0) ? (LONG)(0 - (LONG)number) : (LONG)number;
            break;
        default:
            return FALSE;
    }

    return TRUE;
}

static void init_stem(PSHVBLOCK block, const RXSTRING *stem, const char *tail, PRXSTRING rx)
{
    if (stem->strlength)
        CopyMemory(rx->strptr, stem->strptr, stem->strlength);

    strcpy(rx->strptr + stem->strlength, tail);
    block->shvnamelen = block->shvname.strlength = stem->strlength + strlen(tail);
    block->shvname.strptr = rx->strptr;
    block->shvnext = NULL;
    block->shvret = 0;
    block->shvcode = RXSHV_SYSET;
}

long rexxSetUnsigned(const RXSTRING *stem, const char *tail, DWORD value, RXSTRING *rx)
{
    SHVBLOCK block;
    char num[32];
    init_stem(&block, stem, tail, rx);
    block.shvvalue.strlength = block.shvvaluelen = snprintf(num, sizeof(num), FormUnsigned, value);
    block.shvvalue.strptr = num;
    return (RexxVariablePool(&block) & ~RXSHV_NEWV);
}

long rexxSetChar(const RXSTRING *stem, const char *tail, char *value, RXSTRING *rx)
{
    SHVBLOCK block;
    init_stem(&block, stem, tail, rx);
    block.shvvalue.strlength = block.shvvaluelen = 1;
    block.shvvalue.strptr = value;
    return (RexxVariablePool(&block) & ~RXSHV_NEWV);
}

long rexxSetBool(const RXSTRING *stem, const char *tail, DWORD value, RXSTRING *rx)
{
    SHVBLOCK block;
    init_stem(&block, stem, tail, rx);
    block.shvvalue.strlength = block.shvvaluelen = 1;
    block.shvvalue.strptr = value ? (char *)One : (char *)Zero;
    return (RexxVariablePool(&block) & ~RXSHV_NEWV);
}

long rexxSetHexLong(const RXSTRING *stem, const char *tail, DWORD value, RXSTRING *rx)
{
    SHVBLOCK block;
    char num[32];
    init_stem(&block, stem, tail, rx);
    block.shvvalue.strlength = block.shvvaluelen = snprintf(num, sizeof(num), FormHexLong, value);
    block.shvvalue.strptr = num;
    return (RexxVariablePool(&block) & ~RXSHV_NEWV);
}

long rexxSetHexShort(const RXSTRING *stem, const char *tail, DWORD value, RXSTRING *rx)
{
    SHVBLOCK block;
    char num[32];
    init_stem(&block, stem, tail, rx);
    block.shvvalue.strlength = block.shvvaluelen = snprintf(num, sizeof(num), FormHexShort, value);
    block.shvvalue.strptr = num;
    return (RexxVariablePool(&block) & ~RXSHV_NEWV);
}

long rexxSetString(const RXSTRING *stem, const char *tail, char *string, size_t len, RXSTRING *rx)
{
    SHVBLOCK block;
    init_stem(&block, stem, tail, rx);
    block.shvvalue.strlength = block.shvvaluelen = len;
    block.shvvalue.strptr = string;
    return (RexxVariablePool(&block) & ~RXSHV_NEWV);
}

long rexxGetValue(const RXSTRING *stem, const char *tail, void *value, RXSTRING *rx, unsigned char flag)
{
    SHVBLOCK block;
    char num[32];
    DWORD tmpVal = 0;

    init_stem(&block, stem, tail, rx);
    block.shvvalue.strptr = num;
    block.shvvalue.strlength = block.shvvaluelen = 31;
    block.shvcode = RXSHV_SYFET;

    if (RexxVariablePool(&block)) return 1;

    if (flag)
    {
        if (!str2num(&block.shvvalue, &tmpVal, DEC2ULONG)) return 1;

        switch (flag)
        {
            case 4: *((DWORD *)value) = tmpVal; break;
            case 2:
                if (tmpVal > 0xFFFF) return 1;
                *((WORD *)value) = (WORD)tmpVal;
                break;
            case 1:
                if (tmpVal > 0xFF) return 1;
                *((BYTE *)value) = (BYTE)tmpVal;
                break;
        }
        return 0;
    }

    if (block.shvvalue.strlength != 1) return 1;
    *((char *)value) = num[0];
    return 0;
}

DWORD rexxSetLastError(int rc, RXSTRING *rx)
{
    SHVBLOCK block;

    if (rc == -1)
    {
        rc = (int)GetLastError();
        if (!FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL, (DWORD)rc, 0, rx->strptr, (DWORD)rx->strlength, NULL))
        {
            snprintf(rx->strptr, rx->strlength, FormUnknown, (DWORD)rc);
        }
    }
    else
    {
        strcpy(rx->strptr, RexxVarErr);
        rc = 0;
    }

    block.shvnamelen = block.shvname.strlength = UseRxCommError ? sizeof(ErrorName) - 6 : sizeof(ErrorName);
    block.shvname.strptr = (char *)&ErrorName[UseRxCommError];
    block.shvnext = NULL;
    block.shvcode = RXSHV_SYSET;
    block.shvvalue.strptr = rx->strptr;
    block.shvvalue.strlength = block.shvvaluelen = strlen(block.shvvalue.strptr);

    RexxVariablePool(&block);
    return (DWORD)rc;
}

RexxReturnCode  finish_up(int rc, RXSTRING *retstr, ULONG funcNum)
{
    if (rc == -1 || (rc == -2 && funcNum > 3))
        rexxSetLastError(rc, retstr);

    retstr->strlength = snprintf(retstr->strptr, RXAUTOBUFLEN, FormSigned, rc);
    return RXFUNC_OK;
}

RexxReturnCode  get_comhandle(size_t argc, RXSTRING *rx, HANDLE *hCommDev, RXCOMDEV **prev)
{
    RXCOMDEV *item;
    RXCOMDEV *previous = (RXCOMDEV *)&RxcommHandles;

    if (!argc || !rx->strlength)
    {
        if (RxcommHandles && (*hCommDev = RxcommHandles->handle))
        {
            if (prev) *prev = previous;
            return 0;
        }
        return (RXERR_ARGMISSING | MAKEFUNCARG(1));
    }

    *hCommDev = NULL;
    if (!str2num(rx, hCommDev, DEC2HANDLE))
        return (RXERR_ARGWHOLENUM | MAKEFUNCARG(1));

    while ((item = previous->next))
    {
        if (item->handle == *hCommDev)
        {
            if (prev) *prev = previous;
            return 0;
        }
        previous = item;
    }

    return (RXERR_INVALID_VAR | MAKEFUNCARG(1));
}

DWORD parseFlags(RXSTRING *rx, const char *strs, const DWORD *values, DWORD *dest, RXSTRING *retstr)
{
    const char *ptr;
    char *arg;
    char *match;
    DWORD mask;
    const DWORD *vals;

    if (rx->strlength + 1 > RXAUTOBUFLEN)
        return RXERR_TOO_LONG_STRING;

    match = retstr->strptr;
    CopyMemory(match, rx->strptr, rx->strlength);
    match[rx->strlength] = '\0';

    while (*match == ' ' || *match == '\t') ++match;

    if (*match >= '0' && *match <= '9')
    {
        if (!str2num(rx, dest, HEX2ULONG))
            return RXERR_ARGWHOLENUM;
        return 0;
    }

    CharUpperA(match);
    *dest |= 0x40000000;

parseme:
    arg = match;
    for (;;)
    {
        unsigned char byte;
        while (*arg == ' ' || *arg == '\t') ++arg;
        match = arg;
        while ((byte = (unsigned char)*match++) && byte != ' ' && byte != '\t');
        *(match - 1) = '\0';

        if (!(*arg))
        {
            *dest &= 0x3FFFFFFF;
            return 0;
        }
        if (!byte) --match;

        ptr = strs;
        vals = values;
        mask = *vals++;

        do
        {
            if (!strcmp(ptr, arg))
            {
                if (*dest & 0x80000000)
                {
                    *dest = mask;
                    return 0;
                }
                if (*dest & 0x40000000) *dest = 0;
                *dest |= mask;
                goto parseme;
            }
            mask = *vals++;
            while (*ptr++);
        } while (*ptr);

        arg = retstr->strptr;
        ptr = strs;
        while (*ptr)
        {
            while ((*arg++ = *ptr++));
            *(arg - 1) = ' ';
        }
        *(--arg) = '\0';
        retstr->strlength = (size_t)(arg - retstr->strptr);
        return RXERR_INVOPT;
    }
}


/*********************************************************************
 * RXCOMM Functions (Part 1)
 *********************************************************************/

RexxReturnCode  APIENTRY RxCommLoadFuncs(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    long rc = register_funcs();
    if (!rc && !argc)
    {
        DWORD written = 0;
        HANDLE fh = GetStdHandle(STD_OUTPUT_HANDLE);
        WriteFile(fh, Copyright, sizeof(Copyright) - 1, &written, NULL);
    }
    retstr->strlength = snprintf(retstr->strptr, RXAUTOBUFLEN, FormSigned, (int)rc);
    return RXFUNC_OK;
}

RexxReturnCode  APIENTRY RxCommDropFuncs(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    if (RexxDeregisterFunction(LoadFuncsName) == RXFUNC_OK)
        deregister_funcs();

    retstr->strlength = 0;
    return RXFUNC_OK;
}

RexxReturnCode  APIENTRY RxCommVersion(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    if (argc) return (RXERR_TOOMANYARGS | MAKEFUNCARG(0));
    strcpy(retstr->strptr, VersionNumber);
    retstr->strlength = strlen(retstr->strptr);
    return RXFUNC_OK;
}

RexxReturnCode APIENTRY RxCommInit(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc = 0;
    RXSTRING stem = { 0, NULL };
    const char *ptr;
    const unsigned long *longs;
    const unsigned short *shorts;
    ULONG bitFlag;

    if (argc > 3) return (RXERR_TOOMANYARGS | MAKEFUNCARG(3));

    if (argc >= 1 && (stem.strlength = argv[0].strlength))
        stem.strptr = argv[0].strptr;

    // Default: use "Error" (offset 6 in "RXCOMMERROR")
    UseRxCommError = 6;

    // 3rd arg = 1 switches to "RxCommError" and human-readable flag strings
    // (2nd arg 'raiseNum' was Reginald-specific and is ignored in v1.5)
    if (argc > 2 && argv[2].strlength == 1)
        UseRxCommError = 0;

    // Populate REXX variables with COM constants
    ptr = WaitOpts;
    bitFlag = 0x00000001;
    while (*ptr && !rc)
    {
        rc = rexxSetHexLong(&stem, ptr, bitFlag, retstr);
        bitFlag <<= 1;
        while (*ptr++);
    }

    ptr = ModemStatOpts;
    bitFlag = MS_CTS_ON;
    while (*ptr && !rc)
    {
        rc = rexxSetHexLong(&stem, ptr, bitFlag, retstr);
        bitFlag <<= 1;
        while (*ptr++);
    }

    ptr = EscOpts;
    longs = EscMasks;
    while (*ptr && !rc)
    {
        rc = rexxSetUnsigned(&stem, ptr, *longs++, retstr);
        while (*ptr++);
    }

    ptr = PurgeOpts;
    longs = PurgeMasks;
    while (*ptr && !rc)
    {
        rc = rexxSetHexShort(&stem, ptr, *longs++, retstr);
        while (*ptr++);
    }

    ptr = Short_Constants;
    shorts = Short_Values;
    while (*ptr && !rc)
    {
        rc = rexxSetUnsigned(&stem, ptr, *shorts++, retstr);
        while (*ptr++);
    }

    ptr = Short_Constants2;
    shorts = Short_Values2;
    while (*ptr && !rc)
    {
        rc = rexxSetHexShort(&stem, ptr, *shorts++, retstr);
        while (*ptr++);
    }

    if (!rc) rc = rexxSetUnsigned(&stem, MaxDword, MAXDWORD, retstr);
    if (rc) rc = -2;

    return finish_up(rc, retstr, API_RXCOMMINIT);
}

RexxReturnCode  APIENTRY RxCommOpen(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    RXCOMDEV *dev;
    HANDLE hCommDev;

    if (!argc || !argv[0].strlength) return (RXERR_ARGMISSING | MAKEFUNCARG(1));
    if (argc > 1) return (RXERR_TOOMANYARGS | MAKEFUNCARG(1));
    if (argv[0].strlength >= RXAUTOBUFLEN) return RXERR_TOO_LONG_STRING;

    CopyMemory(retstr->strptr, argv[0].strptr, argv[0].strlength);
    retstr->strptr[argv[0].strlength] = '\0';

    hCommDev = CreateFileA(
        retstr->strptr,
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        FILE_FLAG_OVERLAPPED,
        NULL);

    if (hCommDev != INVALID_HANDLE_VALUE)
    {
        if ((dev = (RXCOMDEV *)GlobalAlloc(GMEM_FIXED, sizeof(RXCOMDEV))))
        {
            dev->handle = hCommDev;
            dev->next = RxcommHandles;
            RxcommHandles = dev;

            retstr->strlength = snprintf(retstr->strptr, RXAUTOBUFLEN, "%llu", (unsigned long long)(ULONG_PTR)hCommDev);
            return RXFUNC_OK;
        }
        else
        {
            CloseHandle(hCommDev);
            return RXERR_STORAGE_EXHAUSTED;
        }
    }

    return finish_up(-1, retstr, API_RXCOMMOPEN);
}

RexxReturnCode  APIENTRY RxCommClose(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc = 0;
    HANDLE hCommDev;
    RXCOMDEV *parent;

    if (argc > 1) return (RXERR_TOOMANYARGS | MAKEFUNCARG(1));

    if (!get_comhandle(argc, &argv[0], &hCommDev, &parent))
    {
        if (!CloseHandle(hCommDev))
            rc = -1;
        else
        {
            RXCOMDEV *item = parent->next;
            parent->next = item->next;
            GlobalFree(item);
        }
    }

    return finish_up(rc, retstr, API_RXCOMMCLOSE);
}

RexxReturnCode  APIENTRY RxCommGetState(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    DCB dcb;
    HANDLE hCommDev;

    if (argc > 2) return (RXERR_TOOMANYARGS | MAKEFUNCARG(2));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    dcb.DCBlength = sizeof(DCB);
    if (GetCommState(hCommDev, &dcb))
    {
        DWORD *mask = (DWORD *)&dcb;
        DWORD flags = mask[1];
        DWORD cnt = 0;
        const char *bitName = DCB_BitNames;

        while (*bitName && !rc)
        {
            if (cnt == 4 || cnt == 11)
            {
                rc |= rexxSetUnsigned(&argv[1], bitName, flags & 0x00000003, retstr);
                flags >>= 2;
            }
            else
            {
                rc |= rexxSetBool(&argv[1], bitName, flags & 0x00000001, retstr);
                flags >>= 1;
            }
            ++cnt;
            while (*bitName++);
        }

        rc |= rexxSetUnsigned(&argv[1], BaudRate, dcb.BaudRate, retstr);
        rc |= rexxSetUnsigned(&argv[1], XonLim, dcb.XonLim, retstr);
        rc |= rexxSetUnsigned(&argv[1], XoffLim, dcb.XoffLim, retstr);
        rc |= rexxSetUnsigned(&argv[1], ByteSize, dcb.ByteSize, retstr);
        rc |= rexxSetUnsigned(&argv[1], Parity, dcb.Parity, retstr);
        rc |= rexxSetUnsigned(&argv[1], StopBits, dcb.StopBits, retstr);
        rc |= rexxSetChar(&argv[1], XonChar, &dcb.XonChar, retstr);
        rc |= rexxSetChar(&argv[1], XoffChar, &dcb.XoffChar, retstr);
        rc |= rexxSetChar(&argv[1], ErrorChar, &dcb.ErrorChar, retstr);
        rc |= rexxSetChar(&argv[1], EofChar, &dcb.EofChar, retstr);
        rc |= rexxSetChar(&argv[1], EvtChar, &dcb.EvtChar, retstr);

        if (rc) rc = -2;
    }
    else
        rc = -1;

    return finish_up(rc, retstr, API_RXCOMMGETSTATE);
}

RexxReturnCode  APIENTRY RxCommWrite(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc = 0;
    HANDLE hCommDev;
    OVERLAPPED o = { 0 };

    if (argc < 3) return (RXERR_ARGMISSING | MAKEFUNCARG(3));
    if (argc > 3) return (RXERR_TOOMANYARGS | MAKEFUNCARG(3));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    if (argv[1].strlength)
    {
        ULONG delayMs = 0;
        if (!str2num(&argv[1], &delayMs, DEC2ULONG))
            return (RXERR_ARGWHOLENUM | MAKEFUNCARG(2));
        if (delayMs) Sleep(delayMs);
    }

    if (argv[2].strlength)
    {
        DWORD bytesWritten = 0;
        o.hEvent = CreateEventA(NULL, FALSE, FALSE, NULL);

        if (!WriteFile(hCommDev, argv[2].strptr, (DWORD)argv[2].strlength, &bytesWritten, &o))
        {
            DWORD err = GetLastError();
            if (err != ERROR_IO_PENDING)
            {
                CloseHandle(o.hEvent);
                return finish_up(-1, retstr, API_RXCOMMWRITE);
            }
        }

        if (GetOverlappedResult(hCommDev, &o, &bytesWritten, TRUE))
        {
            rc = (LONG)(argv[2].strlength - bytesWritten);
            if (rc)
            {
                SetLastError(ERROR_SEM_TIMEOUT);
                rexxSetLastError(-1, retstr);
            }
        }
        else
            rc = -1;

        CloseHandle(o.hEvent);
    }

    return finish_up(rc, retstr, API_RXCOMMWRITE);
}

/*********************************************************************
 * RXCOMM Functions (Part 2A)
 *********************************************************************/

RexxReturnCode  APIENTRY RxCommClearError(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    DWORD dwCommErrors;
    COMSTAT commStat;

    if (argc > 3) return (RXERR_TOOMANYARGS | MAKEFUNCARG(3));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    if (ClearCommError(hCommDev, &dwCommErrors, &commStat))
    {
        const char *ptr;
        const DWORD *mask;
        RXSTRING stem = { 0, NULL };

        if (argc >= 2 && (stem.strlength = argv[1].strlength))
            stem.strptr = argv[1].strptr;

        ptr = CommError_BitNames;
        mask = CommError_BitMasks;

        while (*ptr && !rc)
        {
            rc |= rexxSetBool(&stem, ptr, dwCommErrors & *mask++, retstr);
            while (*ptr++);
        }

        if (!rc)
        {
            stem.strlength = 0;
            if (argc >= 3 && (stem.strlength = argv[2].strlength))
                stem.strptr = argv[2].strptr;

            ptr = CommStat_BitNames;
            mask = (const DWORD *)&commStat;
            dwCommErrors = *mask;
            while (*ptr && !rc)
            {
                rc |= rexxSetBool(&stem, ptr, dwCommErrors & 0x00000001, retstr);
                dwCommErrors >>= 1;
                while (*ptr++);
            }

            rc |= rexxSetUnsigned(&stem, cbInQue, commStat.cbInQue, retstr);
            rc |= rexxSetUnsigned(&stem, cbOutQue, commStat.cbOutQue, retstr);
        }

        if (rc) rc = -2;
    }
    else
        rc = -1;

    return finish_up(rc, retstr, API_RXCOMMCLEARERROR);
}

RexxReturnCode  APIENTRY RxCommRead(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    HANDLE hCommDev;
    COMSTAT commStat;
    ULONG ulBytesToRead = 0;
    ULONG val = 0;
    DWORD bytesRead = 0;
    OVERLAPPED o = { 0 };
    char *outBuf;

    if (argc > 3) return (RXERR_TOOMANYARGS | MAKEFUNCARG(3));
    if ((val = (ULONG)get_comhandle(argc, &argv[0], &hCommDev, NULL))) return val;

    if (argc >= 3 && argv[2].strlength)
    {
        if (!str2num(&argv[2], &ulBytesToRead, DEC2ULONG))
            return (RXERR_ARGWHOLENUM | MAKEFUNCARG(3));
    }

    if (argc >= 2 && argv[1].strlength)
    {
        if (!str2num(&argv[1], &val, DEC2ULONG))
            return (RXERR_ARGWHOLENUM | MAKEFUNCARG(2));
        if (val) Sleep(val);
    }

    outBuf = retstr->strptr;

    if (argc < 3 || !argv[2].strlength)
    {
        DWORD errFlags = 0;
        if (!ClearCommError(hCommDev, &errFlags, &commStat))
        {
            rexxSetLastError(-1, retstr);
            retstr->strlength = 0;
            return RXFUNC_OK;
        }
        ulBytesToRead = commStat.cbInQue;
    }

    if (ulBytesToRead == 0)
    {
        retstr->strlength = 0;
        return RXFUNC_OK;
    }

    if (retstr->strlength < ulBytesToRead)
    {
        outBuf = (char *)RexxAllocateMemory(ulBytesToRead);
        if (!outBuf) return RXERR_STORAGE_EXHAUSTED;
    }

    retstr->strlength = 0;
    o.hEvent = CreateEventA(NULL, FALSE, FALSE, NULL);

    if (!ReadFile(hCommDev, outBuf, ulBytesToRead, &bytesRead, &o))
    {
        DWORD err = GetLastError();
        if (err != ERROR_IO_PENDING)
        {
            rexxSetLastError(-1, retstr);
            if (outBuf != retstr->strptr) RexxFreeMemory(outBuf);
            if (o.hEvent) CloseHandle(o.hEvent);
            retstr->strlength = 0;
            return RXFUNC_OK;
        }
    }

    if (GetOverlappedResult(hCommDev, &o, &bytesRead, TRUE))
    {
        if (bytesRead != ulBytesToRead)
        {
            char errBuf[RXAUTOBUFLEN];
            RXSTRING tmpRx = { sizeof(errBuf), errBuf };
            SetLastError(ERROR_SEM_TIMEOUT);
            rexxSetLastError(-1, &tmpRx);
        }
        retstr->strptr = outBuf;
        retstr->strlength = bytesRead;
    }
    else
    {
        rexxSetLastError(-1, retstr);
        if (outBuf != retstr->strptr) RexxFreeMemory(outBuf);
        retstr->strlength = 0;
    }

    if (o.hEvent) CloseHandle(o.hEvent);
    return RXFUNC_OK;
}
/*********************************************************************
 * RXCOMM Functions (Part 2B)
 *********************************************************************/

RexxReturnCode  APIENTRY RxCommGetTimeouts(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    COMMTIMEOUTS commTimeouts;
    RXSTRING stem = { 0, NULL };

    if (argc > 2) return (RXERR_TOOMANYARGS | MAKEFUNCARG(2));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    if (argc >= 2 && argv[1].strlength)
        stem = argv[1];

    if (GetCommTimeouts(hCommDev, &commTimeouts))
    {
        rc = rexxSetUnsigned(&stem, ReadIntervalTimeout, commTimeouts.ReadIntervalTimeout, retstr);
        rc |= rexxSetUnsigned(&stem, ReadTotalTimeoutMultiplier, commTimeouts.ReadTotalTimeoutMultiplier, retstr);
        rc |= rexxSetUnsigned(&stem, ReadTotalTimeoutConstant, commTimeouts.ReadTotalTimeoutConstant, retstr);
        rc |= rexxSetUnsigned(&stem, WriteTotalTimeoutMultiplier, commTimeouts.WriteTotalTimeoutMultiplier, retstr);
        rc |= rexxSetUnsigned(&stem, WriteTotalTimeoutConstant, commTimeouts.WriteTotalTimeoutConstant, retstr);
        if (rc) rc = -2;
    }
    else
        rc = -1;

    return finish_up(rc, retstr, API_RXCOMMGETTIMEOUTS);
}

RexxReturnCode  APIENTRY RxCommSetTimeouts(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    COMMTIMEOUTS commTimeouts;

    if (argc > 6) return (RXERR_TOOMANYARGS | MAKEFUNCARG(6));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    if (argc < 2 || !argv[1].strlength)
        commTimeouts.ReadIntervalTimeout = MAXDWORD;
    else if (!str2num(&argv[1], &commTimeouts.ReadIntervalTimeout, DEC2ULONG))
        return (RXERR_ARGWHOLENUM | MAKEFUNCARG(2));

    if (argc < 3 || !argv[2].strlength)
        commTimeouts.ReadTotalTimeoutMultiplier = MAXDWORD;
    else if (!str2num(&argv[2], &commTimeouts.ReadTotalTimeoutMultiplier, DEC2ULONG))
        return (RXERR_ARGWHOLENUM | MAKEFUNCARG(3));

    if (argc < 4 || !argv[3].strlength)
        commTimeouts.ReadTotalTimeoutConstant = MAXDWORD;
    else if (!str2num(&argv[3], &commTimeouts.ReadTotalTimeoutConstant, DEC2ULONG))
        return (RXERR_ARGWHOLENUM | MAKEFUNCARG(4));

    if (argc < 5 || !argv[4].strlength)
        commTimeouts.WriteTotalTimeoutMultiplier = MAXDWORD;
    else if (!str2num(&argv[4], &commTimeouts.WriteTotalTimeoutMultiplier, DEC2ULONG))
        return (RXERR_ARGWHOLENUM | MAKEFUNCARG(5));

    if (argc < 6 || !argv[5].strlength)
        commTimeouts.WriteTotalTimeoutConstant = MAXDWORD;
    else if (!str2num(&argv[5], &commTimeouts.WriteTotalTimeoutConstant, DEC2ULONG))
        return (RXERR_ARGWHOLENUM | MAKEFUNCARG(6));

    if (!SetCommTimeouts(hCommDev, &commTimeouts)) rc = -1;

    return finish_up(rc, retstr, API_RXCOMMSETTIMEOUTS);
}

RexxReturnCode  APIENTRY RxCommSetMask(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    DWORD dwCommMask;

    if (argc > 2) return (RXERR_TOOMANYARGS | MAKEFUNCARG(2));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    dwCommMask = EV_BREAK | EV_CTS | EV_DSR | EV_ERR | EV_RING | EV_RLSD | EV_RXCHAR | EV_RXFLAG | EV_TXEMPTY;
    if (argc > 1 && argv[1].strlength)
    {
        if ((rc = parseFlags(&argv[1], WaitOpts, WaitMasks, &dwCommMask, retstr)))
        {
            if (rc != RXERR_TOO_LONG_STRING) rc |= MAKEFUNCARG(2);
            return rc;
        }
    }

    if (!SetCommMask(hCommDev, dwCommMask)) rc = -1;

    return finish_up(rc, retstr, API_RXCOMMSETMASK);
}

RexxReturnCode  APIENTRY RxCommGetMask(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    DWORD dwCommMask;

    if (argc > 2) return (RXERR_TOOMANYARGS | MAKEFUNCARG(2));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    if (GetCommMask(hCommDev, &dwCommMask))
    {
        const char *ptr = WaitOpts;
        RXSTRING stem = { 0, NULL };
        DWORD bitMask = dwCommMask;

        if (argc >= 2 && (stem.strlength = argv[1].strlength))
            stem.strptr = argv[1].strptr;

        do
        {
            rc |= rexxSetBool(&stem, ptr + 3, bitMask & 0x00000001, retstr);
            bitMask >>= 1;
            while (*ptr++);
        } while (*ptr && !rc);

        if (!rc)
        {
            if (!UseRxCommError)
            {
                char buf[128];
                const char *optName = WaitOpts;
                char *dst = buf;
                int first = 1;
                bitMask = dwCommMask;

                while (*optName)
                {
                    size_t len = strlen(optName);
                    if (bitMask & 0x00000001)
                    {
                        if (!first) *dst++ = ' ';
                        first = 0;
                        CopyMemory(dst, optName, len);
                        dst += len;
                    }
                    bitMask >>= 1;
                    optName += len + 1;
                }
                rc = rexxSetString(&stem, CommMask, buf, dst - buf, retstr);
            }
            else
                rc = rexxSetHexLong(&stem, CommMask, dwCommMask, retstr);
        }

        if (rc) rc = -2;
    }
    else
        rc = -1;

    return finish_up(rc, retstr, API_RXCOMMGETMASK);
}

/*********************************************************************
 * RXCOMM Functions (Part 2C)
 *********************************************************************/

RexxReturnCode  APIENTRY RxCommConfigDialog(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    COMMCONFIG cc;
    DWORD dwSize;

    if (argc < 2 || !argv[1].strlength) return (RXERR_ARGMISSING | MAKEFUNCARG(1));
    if (argc > 2) return (RXERR_TOOMANYARGS | MAKEFUNCARG(3));
    if (argv[1].strlength >= RXAUTOBUFLEN) return RXERR_TOO_LONG_STRING;

    CopyMemory(retstr->strptr, argv[1].strptr, argv[1].strlength);
    retstr->strptr[argv[1].strlength] = '\0';

    if (argv[0].strlength)
    {
        if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;
    }
    else if ((hCommDev = CreateFileA(retstr->strptr, GENERIC_READ | GENERIC_WRITE,
                                     0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL)) == INVALID_HANDLE_VALUE)
    {
        return finish_up(-1, retstr, API_RXCOMMCONFIGDIALOG);
    }

    dwSize = sizeof(cc);
    if (GetCommConfig(hCommDev, &cc, &dwSize))
    {
        rc = CommConfigDialogA(retstr->strptr, NULL, &cc) ? 0 : -1;
    }
    else
        rc = -1;

    if (!argv[0].strlength)
    {
        DWORD savedErr = GetLastError();
        CloseHandle(hCommDev);
        SetLastError(savedErr);
    }

    return finish_up(rc, retstr, API_RXCOMMCONFIGDIALOG);
}

RexxReturnCode  APIENTRY RxCommWaitEvent(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    DWORD dwOldMask = 0, dwNewMask = EV_RXCHAR;
    DWORD dwEventMask = 0;
    DWORD dwVoid = 0;
    OVERLAPPED o = { 0 };
    BOOL maskChanged = FALSE;

    if (argc > 2) return (RXERR_TOOMANYARGS | MAKEFUNCARG(2));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    if (argc > 1 && argv[1].strlength)
    {
        if ((rc = parseFlags(&argv[1], WaitOpts, WaitMasks, &dwNewMask, retstr)))
        {
            if (rc != RXERR_TOO_LONG_STRING) rc |= MAKEFUNCARG(2);
            return rc;
        }
        if (!GetCommMask(hCommDev, &dwOldMask) || !SetCommMask(hCommDev, dwNewMask))
            goto bad;
        maskChanged = TRUE;
    }

    o.hEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
    rc = WaitCommEvent(hCommDev, &dwEventMask, &o);
    if (!rc && GetLastError() == ERROR_IO_PENDING)
    {
        rc = GetOverlappedResult(hCommDev, &o, &dwVoid, TRUE);
    }

    if (o.hEvent) CloseHandle(o.hEvent);

    if (maskChanged)
    {
        DWORD savedErr = GetLastError();
        SetCommMask(hCommDev, dwOldMask);
        SetLastError(savedErr);
    }

    if (rc)
    {
        if (!UseRxCommError)
        {
            const DWORD *values = WaitMasks;
            const char *optName = WaitOpts;
            char *dst = retstr->strptr;
            int first = 1;

            while (*optName)
            {
                size_t len = strlen(optName);
                if (dwEventMask & *values)
                {
                    if (!first) *dst++ = ' ';
                    first = 0;
                    CopyMemory(dst, optName, len);
                    dst += len;
                }
                ++values;
                optName += len + 1;
            }
            retstr->strlength = dst - retstr->strptr;
        }
        else
            retstr->strlength = snprintf(retstr->strptr, RXAUTOBUFLEN, FormHexLong, dwEventMask);

        return RXFUNC_OK;
    }

bad:
    rexxSetLastError(-1, retstr);
    if (!UseRxCommError)
        retstr->strlength = 0;
    else
    {
        retstr->strlength = 1;
        *retstr->strptr = '0';
    }
    return RXFUNC_OK;
}

RexxReturnCode  APIENTRY RxCommSetBreak(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    if (argc > 1) return (RXERR_TOOMANYARGS | MAKEFUNCARG(1));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;
    if (!SetCommBreak(hCommDev)) rc = -1;
    return finish_up(rc, retstr, API_RXCOMMSETBREAK);
}

RexxReturnCode  APIENTRY RxCommClearBreak(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    if (argc > 1) return (RXERR_TOOMANYARGS | MAKEFUNCARG(1));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;
    if (!ClearCommBreak(hCommDev)) rc = -1;
    return finish_up(rc, retstr, API_RXCOMMCLEARBREAK);
}
/*********************************************************************
 * RXCOMM Functions (Part 2D - Final)
 *********************************************************************/

RexxReturnCode  APIENTRY RxCommEscapeFunction(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    HANDLE hCommDev;
    DWORD dwFunction = CLRDTR | 0x80000000;
    LONG rc;

    if (argc < 2 || !argv[1].strlength) return (RXERR_ARGMISSING | MAKEFUNCARG(2));
    if (argc > 2) return (RXERR_TOOMANYARGS | MAKEFUNCARG(2));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    if ((rc = parseFlags(&argv[1], EscOpts, EscMasks, &dwFunction, retstr)))
    {
        if (rc != RXERR_TOO_LONG_STRING) rc |= MAKEFUNCARG(2);
        return rc;
    }

    if (!EscapeCommFunction(hCommDev, dwFunction)) rc = -1;
    return finish_up(rc, retstr, API_RXCOMMESCAPEFUNCTION);
}

RexxReturnCode  APIENTRY RxCommPurge(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    DWORD dwFlags = PURGE_RXCLEAR;

    if (argc < 2 || !argv[1].strlength) return (RXERR_ARGMISSING | MAKEFUNCARG(2));
    if (argc > 2) return (RXERR_TOOMANYARGS | MAKEFUNCARG(2));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    if ((rc = parseFlags(&argv[1], PurgeOpts, PurgeMasks, &dwFlags, retstr)))
    {
        if (rc != RXERR_TOO_LONG_STRING) rc |= MAKEFUNCARG(2);
        return rc;
    }

    if (!PurgeComm(hCommDev, dwFlags)) rc = -1;
    return finish_up(rc, retstr, API_RXCOMMPURGE);
}

RexxReturnCode  APIENTRY RxCommFlush(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    if (argc > 1) return (RXERR_TOOMANYARGS | MAKEFUNCARG(1));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;
    if (!FlushFileBuffers(hCommDev)) rc = -1;
    return finish_up(rc, retstr, API_RXCOMMFLUSH);
}

RexxReturnCode  APIENTRY RxCommTransmitChar(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    if (argc < 2 || !argv[1].strlength) return (RXERR_ARGMISSING | MAKEFUNCARG(1));
    if (argc > 2) return (RXERR_TOOMANYARGS | MAKEFUNCARG(2));
    if (argv[1].strlength > 1) return (RXERR_ONECHAR | MAKEFUNCARG(2));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;
    if (!TransmitCommChar(hCommDev, *argv[1].strptr)) rc = -1;
    return finish_up(rc, retstr, API_RXCOMMTRANSMITCHAR);
}

RexxReturnCode  APIENTRY RxCommGetModemStatus(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    DWORD dwModemStat;

    if (argc > 2) return (RXERR_TOOMANYARGS | MAKEFUNCARG(2));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    if (GetCommModemStatus(hCommDev, &dwModemStat))
    {
        const char *ptr = ModemStatOpts;
        RXSTRING stem = { 0, NULL };
        DWORD bitFlag = MS_CTS_ON;

        if (argc >= 2 && (stem.strlength = argv[1].strlength))
            stem.strptr = argv[1].strptr;

        while (*ptr && !rc)
        {
            rc |= rexxSetBool(&stem, ptr, dwModemStat & bitFlag, retstr);
            bitFlag <<= 1;
            while (*ptr++);
        }
        if (!rc) rc = rexxSetHexLong(&stem, CommMask, dwModemStat, retstr);
        if (rc) rc = -2;
    }
    else
        rc = -1;

    return finish_up(rc, retstr, API_RXCOMMGETMODEMSTATUS);
}

RexxReturnCode  APIENTRY RxCommSetup(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    DWORD dwInQueue, dwOutQueue;

    if (argc < 2 || !argv[1].strlength) return (RXERR_ARGMISSING | MAKEFUNCARG(2));
    if (argc < 3 || !argv[2].strlength) return (RXERR_ARGMISSING | MAKEFUNCARG(3));
    if (argc > 3) return (RXERR_TOOMANYARGS | MAKEFUNCARG(3));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    if (!str2num(&argv[1], &dwInQueue, DEC2ULONG)) return (RXERR_ARGWHOLENUM | MAKEFUNCARG(2));
    if (!str2num(&argv[2], &dwOutQueue, DEC2ULONG)) return (RXERR_ARGWHOLENUM | MAKEFUNCARG(3));

    if (!SetupComm(hCommDev, dwInQueue, dwOutQueue)) rc = -1;
    return finish_up(rc, retstr, API_RXCOMMSETUP);
}

RexxReturnCode  APIENTRY RxCommSetState(const char *name, size_t argc, RXSTRING argv[], const char *queuename, PRXSTRING retstr)
{
    LONG rc;
    HANDLE hCommDev;
    DCB dcb;

    if (argc < 2) return (RXERR_TOOFEWARGS | MAKEFUNCARG(2));
    if (argc > 3) return (RXERR_TOOMANYARGS | MAKEFUNCARG(2));
    if ((rc = get_comhandle(argc, &argv[0], &hCommDev, NULL))) return rc;

    if (!argv[1].strlength)
    {
        DWORD cnt = 0, flags = 0;
        const char *bitName = DCB_BitNames;

        if (argc < 3 || !argv[2].strlength)
            return (RXERR_ARGMISSING | MAKEFUNCARG(2));

        while (*bitName && !rc)
        {
            DWORD temp = 0;
            rc |= rexxGetValue(&argv[2], bitName, &temp, retstr, 4);
            if (cnt == 4 || cnt == 11)
            {
                flags <<= 2;
                temp &= 0x00000003;
            }
            else
            {
                flags <<= 1;
                temp &= 0x00000001;
            }
            flags |= temp;
            ++cnt;
            while (*bitName++);
        }

        ((DWORD *)&dcb)[1] = flags;

        rc |= rexxGetValue(&argv[2], BaudRate, &dcb.BaudRate, retstr, 4) |
              rexxGetValue(&argv[2], XonLim, &dcb.XonLim, retstr, 2) |
              rexxGetValue(&argv[2], XoffLim, &dcb.XoffLim, retstr, 2) |
              rexxGetValue(&argv[2], ByteSize, &dcb.ByteSize, retstr, 1) |
              rexxGetValue(&argv[2], Parity, &dcb.Parity, retstr, 1) |
              rexxGetValue(&argv[2], StopBits, &dcb.StopBits, retstr, 1) |
              rexxGetValue(&argv[2], XonChar, &dcb.XonChar, retstr, 0) |
              rexxGetValue(&argv[2], XoffChar, &dcb.XoffChar, retstr, 0) |
              rexxGetValue(&argv[2], ErrorChar, &dcb.ErrorChar, retstr, 0) |
              rexxGetValue(&argv[2], EofChar, &dcb.EofChar, retstr, 0) |
              rexxGetValue(&argv[2], EvtChar, &dcb.EvtChar, retstr, 0);

        if (rc) rc = -2;
        else
        {
            dcb.wReserved1 = dcb.wReserved = 0;
            dcb.DCBlength = sizeof(DCB);
            goto setit;
        }
    }
    else
    {
        COMMTIMEOUTS commTimeouts;
        if (argv[1].strlength >= RXAUTOBUFLEN) return RXERR_TOO_LONG_STRING;

        CopyMemory(retstr->strptr, argv[1].strptr, argv[1].strlength);
        retstr->strptr[argv[1].strlength] = '\0';

        if (GetCommState(hCommDev, &dcb) && GetCommTimeouts(hCommDev, &commTimeouts) &&
            BuildCommDCBAndTimeoutsA(retstr->strptr, &dcb, &commTimeouts))
        {
            if (!SetCommTimeouts(hCommDev, &commTimeouts)) rc = -1;
setit:      if (!SetCommState(hCommDev, &dcb)) rc = -1;
        }
        else
            rc = -1;
    }

    return finish_up(rc, retstr, API_RXCOMMSETSTATE);
}
