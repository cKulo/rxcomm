// RXCOMM.c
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
// www.kulovits.at
//

#include <windows.h>
#include <limits.h>
#ifndef NDEBUG
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#endif

// Use Reginald's REXXSAA.H since it supports everything the others do
#include "rexxsaa.h"

#include "RxComm.h"
#include "extern.h"






/*****************************************************************
 * non-CONST data Each process must have its own copy. All threads
 * in the process share this data (so multi-threaded scripts should
 * beware. To support multi-threading, we really need to allocate
 * per thread data).
 *****************************************************************/

/* Contains a linked list of RXCOMDEV structs so we can keep track
 * of handles used by the script. This improves error-checking and
 * cleanup
 */
RXCOMDEV *		RxcommHandles = 0;

/* Set to non-zero if using Reginald USER condition for error reporting */
UCHAR			RaiseNum = 0;

/* Set to non-zero if a script wants the RxCommError variable to be set
 * rather than Error
 */
UCHAR			UseRxCommError = 6;






/*****************************************************************
 * CONST data (can be shared by all processes)
 *
 * NOTE: I specify this data section to be Shared (ie, each running rexx
 * script shares these variables, rather than getting its own copies of
 * these variables). This is because, since I have only globals that are
 * read-only or whose value is the same for all processes, I don't need a
 * separate copy of these for each process that uses this DLL. In Visual
 * C++'s Linker settings, I add "/section:Shared,rws"
 *****************************************************************/

#pragma data_seg("Shared")

// The version number
static const char VersionNumber[] = "1.4";

// The internal name of this function library, This should be the
// name of the DLL file
const char LibName[] = RXCOMM_DLL_NAME;

#define API_RXCOMMREAD				1
#define API_RXCOMMOPEN				2
#define API_RXCOMMWRITE				3
#define API_RXCOMMCLOSE				4
#define API_RXCOMMCLEARBREAK		5
#define API_RXCOMMCLEARERROR		6
#define API_RXCOMMCONFIGDIALOG		7
#define API_RXCOMMESCAPEFUNCTION	8
#define API_RXCOMMFLUSH				9
#define API_RXCOMMGETMASK			10
#define API_RXCOMMGETMODEMSTATUS	11
#define API_RXCOMMGETSTATE			12
#define API_RXCOMMGETTIMEOUTS		13
#define API_RXCOMMPURGE				14
#define API_RXCOMMSETBREAK			15
#define API_RXCOMMSETMASK			16
#define API_RXCOMMSETSTATE			17
#define API_RXCOMMSETTIMEOUTS		18
#define API_RXCOMMSETUP				19
#define API_RXCOMMTRANSMITCHAR		20
#define API_RXCOMMWAITEVENT			21
#define API_RXCOMMINIT				22

// FncTable[] is an array containing the names of all of the REXX callable
// functions in this DLL. This is used when we initially register each
// function with the REXX interpreter, and deregister upon closedown.
const char FncTable[] = {"RxCommRead\0\
RxCommOpen\0\
RxCommWrite\0\
RxCommClose\0\
RxCommClearBreak\0\
RxCommClearError\0\
RxCommConfigDialog\0\
RxCommEscapeFunction\0\
RxCommFlush\0\
RxCommGetMask\0\
RxCommGetModemStatus\0\
RxCommGetState\0\
RxCommGetTimeouts\0\
RxCommPurge\0\
RxCommSetBreak\0\
RxCommSetMask\0\
RxCommSetState\0\
RxCommSetTimeouts\0\
RxCommSetup\0\
RxCommTransmitChar\0\
RxCommWaitEvent\0\
RxCommInit\0\
RxCommVersion\0\
RxCommDropFuncs\0\
\0"};

const char LoadFuncsName[] = "RXCOMMLOADFUNCS";

static const char Copyright[] = {"  *--------------------------------------------------------------*\r\n\
  * RxComm 1.4 - REXX function package for serial communications *\r\n\
  * (c)  Copyright 2001 Christian Kulovits                       *\r\n\
  *--------------------------------------------------------------*\r\n"
};

// For RxCommWaitEvent, RxCommGetMask, and RxCommSetMask
static const char WaitOpts[] = {"EV_RXCHAR\0\
EV_RXFLAG\0\
EV_TXEMPTY\0\
EV_CTS\0\
EV_DSR\0\
EV_RLSD\0\
EV_BREAK\0\
EV_ERR\0\
EV_RING\0\
EV_PERR\0\
EV_RX80FULL\0\
EV_EVENT1\0\
EV_EVENT2\0\
\0"};
static const DWORD WaitMasks[] = {EV_RXCHAR,
EV_RXFLAG,
EV_TXEMPTY,
EV_CTS,
EV_DSR,
EV_RLSD,
EV_BREAK,
EV_ERR,
EV_RING,
EV_PERR,
EV_RX80FULL,
EV_EVENT1,
EV_EVENT2};

static const char CommMask[] = "MASK";
static const char RxCommWaitEventName[] = "RXCOMMWAITEVENT";

// For RxCommGetModemStatus
static const char ModemStatOpts[] = {"MS_CTS_ON\0\
MS_DSR_ON\0\
MS_RING_ON\0\
MS_RLSD_ON\0\
\0"};

// For RxCommEscapeFunction
static const char EscOpts[] = {"SETXOFF\0\
SETXON\0\
SETRTS\0\
CLRRTS\0\
SETDTR\0\
CLRDTR\0\
RESETDEV\0\
SETBREAK\0\
CLRBREAK\0\
\0"};
static const DWORD EscMasks[] = {SETXOFF,
SETXON,
SETRTS,
CLRRTS,
SETDTR,
CLRDTR,
RESETDEV,
SETBREAK,
CLRBREAK};

// For RxCommInit
static const char Short_Constants[] = {"NOPARITY\0\
ODDPARITY\0\
EVENPARITY\0\
MARKPARITY\0\
SPACEPARITY\0\
ONESTOPBIT\0\
ONE5STOPBITS\0\
TWOSTOPBITS\0\
\0"};
static const unsigned short Short_Values[] = {NOPARITY,
ODDPARITY,
EVENPARITY,
MARKPARITY,
SPACEPARITY,
ONESTOPBIT,
ONE5STOPBITS,
TWOSTOPBITS};

static const char Short_Constants2[] = {"DATABITS_5\0\
DATABITS_6\0\
DATABITS_7\0\
DATABITS_8\0\
DATABITS_16\0\
DATABITS_16X\0\
STOPBITS_10\0\
STOPBITS_15\0\
STOPBITS_20\0\
PARITY_NONE\0\
PARITY_ODD\0\
PARITY_EVEN\0\
PARITY_MARK\0\
PARITY_SPACE\0\
\0"};
static const unsigned short Short_Values2[] = {
DATABITS_5,
DATABITS_6,
DATABITS_7,
DATABITS_8,
DATABITS_16,
DATABITS_16X,
STOPBITS_10,
STOPBITS_15,
STOPBITS_20,
PARITY_NONE,
PARITY_ODD,
PARITY_EVEN,
PARITY_MARK,
PARITY_SPACE};

static const char MaxDword[] = "MAXDWORD";

// For RxCommGetState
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

static const char DCB_BitNames[] = {"FBINARY\0\
FPARITY\0\
FOUTXCTSFLOW\0\
FOUTXDSRFLOW\0\
FDTRCONTROL\0\
FDSRSENSITIVITY\0\
FTXCONTINUEONXOFF\0\
FOUTX\0\
FINX\0\
FERRORCHAR\0\
FNULL\0\
FRTSCONTROL\0\
FABORTONERROR\0\
\0"};

// For rexxSetLastError
static const char ErrorName[] = {'R','X','C','O','M','M','E','R','R','O','R'};

// For RxCommClearError
static const char One[] = {'1'};
static const char Zero[] = {'0'};

static const char CommStat_BitNames[] = {"FCTSHOLD\0\
FDSRHOLD\0\
FRLSDHOLD\0\
FXOFFHOLD\0\
FXOFFSENT\0\
FEOF\0\
FTXIM\0\
\0"};

static const char CommError_BitNames[] = {"CE_DNS\0\
CE_IOE\0\
CE_OOP\0\
CE_PTO\0\
CE_MODE\0\
CE_BREAK\0\
CE_FRAME\0\
CE_RXOVER\0\
CE_TXFULL\0\
CE_OVERRUN\0\
CE_RXPARITY\0\
\0"};
static const DWORD CommError_BitMasks[] = {CE_DNS,
CE_IOE,
CE_OOP,
CE_PTO,
CE_MODE,
CE_BREAK,
CE_FRAME,
CE_RXOVER,
CE_TXFULL,
CE_OVERRUN,
CE_RXPARITY};

static const char cbInQue[] = "CBINQUE";
static const char cbOutQue[] = "CBOUTQUE";

// For RxCommGetTimeouts
static const char ReadIntervalTimeout[] = "ReadIntervalTimeout";
static const char ReadTotalTimeoutMultiplier[] = "ReadTotalTimeoutMultiplier";
static const char ReadTotalTimeoutConstant[] = "ReadTotalTimeoutConstant";
static const char WriteTotalTimeoutMultiplier[] = "WriteTotalTimeoutMultiplier";
static const char WriteTotalTimeoutConstant[] = "WriteTotalTimeoutConstant";

// For RxCommPurge
static const char PurgeOpts[] = {"PURGE_TXABORT\0\
PURGE_RXABORT\0\
PURGE_TXCLEAR\0\
PURGE_RXCLEAR\0\
\0"};
static const unsigned long PurgeMasks[] = {PURGE_TXABORT,
PURGE_RXABORT,
PURGE_TXCLEAR,
PURGE_RXCLEAR};

// For wsprintf
static const char FormUnsigned[] = "%u";
static const char FormHexLong[] = "%8.8X";
static const char FormHexShort[] = "%4.4X";
static const char FormUnknown[] = "Unknown error: %08X";
static const char RexxVarErr[] = "Error setting or fetching a REXX variable";
static const char FormSigned[] = "%d";

// End of shared data
#pragma data_seg()





/*********************************************************************
 *
 * Helper Functions
 *
 *********************************************************************/

/**************************** str2num() **************************
 * Validates and converts an RXSTRING to the designated number.
 *
 * RETURNS: FALSE if the number is not valid, TRUE if the number
 * was successfully converted.                                             
 *
 * Syntax:  fail = str2num(source, target, type)
 */
/*-------------------------------------------------------------------
 Function:  Str2Num( source, length, target, type )                   
                                                                   
 Purpose:   Validates and converts a (null terminated) string to         
            to designated number. Returns FALSE if the number 
            is not valid, TRUE if the number was successfully      
            converted.                                             
                                                                   
-------------------------------------------------------------------*/
 
BOOL str2num(RXSTRING *rx, PVOID pNumber, DWORD numTyp)
{
	PSZ				numStr;
	DWORD			numLth;
	ULONG			number = 0;
	
	ULONG  max;
	USHORT radix;
	USHORT length;
	USHORT ind    = 0;
	USHORT pos    = 0;
	SHORT  Sign   = 0;
	CHAR   digit[2];
	
	digit[1] = '\0';

	if ((numLth = rx->strlength))
	{
		numStr = rx->strptr;
			
		switch( numTyp )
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
	
			case HEX2BYTE:   length =  2; radix = 16; max = CHAR_MAX;  break;
			case HEX2SHORT:  length =  4; radix = 16; max = SHRT_MAX;  break;
			case HEX2USHORT: length =  4; radix = 16; max = USHRT_MAX; break;
			case HEX2LONG:   length =  8; radix = 16; max = LONG_MAX;  break;
			case HEX2ULONG:  length =  8; radix = 16; max = ULONG_MAX; break;
	
			default:
				return( FALSE );
		}
		
		while (numLth > 0)
		{if (*numStr == ' ') { numStr++; numLth--; } else break;}       // skip leading blanks
		
		if (numLth > 0)
			if (*numStr == '+') { numStr++; numLth--; }              // skip positive sign
			
		if (numLth > 0)
			if (*numStr == '-')
			{
				switch( numTyp )
				{
				case DEC2SHORT:
				case DEC2LONG:
					break;
				default:
					return( FALSE );
				}
				Sign = -1;                                  // set negative and skip sign
				numStr++;
				numLth--;
			}
				
		if (!numLth) { return( FALSE ); } // not a number
				
		do {
			digit[0] = numStr[0];

			if (*numStr >= '0' && *numStr <= '9')
				ind = *numStr - '0';
			else
			{
				ind = (unsigned char)*numStr;
				ind = 10 + (unsigned char)CharUpper((LPTSTR)ind) - 'A';
			}

//			ind = strcspn( "0123456789ABCDEFabcdef", digit );
//			if (ind > 15) { ind = ind - 6; }             // adjust ind for lowercase hex
			if (ind < radix)
			{
				number = number * radix + ind;
				if (number > (max - Sign)) { return( FALSE ); } // exceeds limit
				pos++;
				numStr++;
				numLth--;
			} // else not a valid digit or end of string
					
		} while ((pos < length) && (ind < radix) && (numLth > 0));
				
		while (numLth > 0)
			{if (*numStr == ' ') { numStr++; numLth--;} else break;}     // skip trailing blanks
	}

	if (numLth > 0)
		if (*numStr != '\0') { return( FALSE ); }    // not a number
		
	switch( numTyp )
		{
		case BIN2BYTE:
		case OCT2BYTE:
		case DEC2BYTE:
		case HEX2BYTE:
			*((PBYTE) pNumber)   = (BYTE) number;
			break;
		case BIN2USHORT:
		case OCT2USHORT:
		case DEC2USHORT:
		case HEX2USHORT:
			*((PUSHORT) pNumber) = (USHORT) number;
			break;
		case BIN2ULONG:
		case OCT2ULONG:
		case DEC2ULONG:
		case HEX2ULONG:
			*((PULONG) pNumber)  = (ULONG) number;
			break;
		case BIN2SHORT:
		case OCT2SHORT:
		case DEC2SHORT:
		case HEX2SHORT:
			if (Sign < 0)
			{ *((PSHORT) pNumber)  = (SHORT) 0 - (SHORT) number; }
			else
			{ *((PSHORT) pNumber)  = (SHORT) number; }
			break;
		case BIN2LONG:
		case OCT2LONG:
		case DEC2LONG:
		case HEX2LONG:
			if (Sign < 0)
			{ *((PLONG) pNumber)   = (LONG) 0 - (LONG) number; }
			else
			{ *((PLONG) pNumber)   = (LONG) number; }
			break;
		default:
			return( FALSE );
		}
		
		return( TRUE );

}

/*************************** init_stem() ***************************
 * Initializes the SHVBLOCK struct with the variable of "stem.tail".
 *
 * block =	SHVBLOCK struct to initialize.
 * stem =	Name of stem variable.
 * tail =	Name of tail.
 * rx =		A temporary RXSTRING of size RXAUTOBUFLEN into which
 *			we can construct the compound variable name.
 */

static void init_stem(PSHVBLOCK block, const RXSTRING *stem, const char *tail, PRXSTRING rx)
{
	// Make a copy of the stem name in 'rx'
	if (stem->strlength) CopyMemory(rx->strptr, stem->strptr, stem->strlength);

	// Append the tail name to create a compound variable name of "stem.tail".
	// Also set the length
	lstrcpy(stem->strlength + rx->strptr, tail);
	block->shvnamelen = block->shvname.strlength = stem->strlength + lstrlen(tail);
	block->shvname.strptr = rx->strptr;

	// No next
	block->shvnext = 0;
	block->shvret = 0;

	// Operation = Set a variable's value
	block->shvcode = RXSHV_SYSET;
}

long rexxSetUnsigned(const RXSTRING *stem, const char *tail, DWORD value, RXSTRING *rx)
{
	SHVBLOCK	block;
	char		num[32];

	// Initialize SHVBLOCK with the variable name
	init_stem(&block, stem, tail, rx);

	// Format the unsigned value as an ascii numeric string
	block.shvvalue.strlength = block.shvvaluelen = wsprintf(&num[0], &FormUnsigned[0], value);
	block.shvvalue.strptr = &num[0];

	// Set the REXX variable
	return((*RexxVariablePoolA)(&block) & ~RXSHV_NEWV);
}

long rexxSetChar(const RXSTRING *stem, const char *tail, char * value, RXSTRING *rx)
{
	SHVBLOCK	block;

	// Initialize SHVBLOCK with the variable name
	init_stem(&block, stem, tail, rx);

	// Format the unsigned value as an ascii numeric string
	block.shvvalue.strlength = block.shvvaluelen = 1;
	block.shvvalue.strptr = value;

	// Set the REXX variable
	return((*RexxVariablePoolA)(&block) & ~RXSHV_NEWV);
}

long rexxSetBool(const RXSTRING *stem, const char *tail, DWORD value, RXSTRING *rx)
{
	SHVBLOCK	block;

	// Initialize SHVBLOCK with the variable name
	init_stem(&block, stem, tail, rx);

	// Format the unsigned value as an ascii numeric string
	block.shvvalue.strlength = block.shvvaluelen = 1;
	block.shvvalue.strptr = value ? (char *)One : (char *)Zero;

	// Set the REXX variable
	return((*RexxVariablePoolA)(&block) & ~RXSHV_NEWV);
}

long rexxSetHexLong(const RXSTRING *stem, const char *tail, DWORD value, RXSTRING *rx)
{
	SHVBLOCK	block;
	char		num[32];

	// Initialize SHVBLOCK with the variable name
	init_stem(&block, stem, tail, rx);

	// Format the unsigned value as an ascii numeric string
	block.shvvalue.strlength = block.shvvaluelen = wsprintf(&num[0], &FormHexLong[0], value);
	block.shvvalue.strptr = &num[0];

	// Set the REXX variable
	return((*RexxVariablePoolA)(&block) & ~RXSHV_NEWV);
}

long rexxSetHexShort(const RXSTRING *stem, const char *tail, DWORD value, RXSTRING *rx)
{
	SHVBLOCK	block;
	char		num[32];

	// Initialize SHVBLOCK with the variable name
	init_stem(&block, stem, tail, rx);

	// Format the unsigned value as an ascii numeric string
	block.shvvalue.strlength = block.shvvaluelen = wsprintf(&num[0], &FormHexShort[0], value);
	block.shvvalue.strptr = &num[0];

	// Set the REXX variable
	return((*RexxVariablePoolA)(&block) & ~RXSHV_NEWV);
}

long rexxSetString(const RXSTRING *stem, const char *tail, char *string, DWORD len, RXSTRING *rx)
{
	SHVBLOCK	block;

	// Initialize SHVBLOCK with the variable name
	init_stem(&block, stem, tail, rx);

	// Stuff the string into the SHVBLOCK
	block.shvvalue.strlength = block.shvvaluelen = len;
	block.shvvalue.strptr = string;

	// Set the REXX variable
	return((*RexxVariablePoolA)(&block) & ~RXSHV_NEWV);
}

/************************* rexxGetValue() ****************************
 * Fetches a REXX compound variable's value.
 *
 * stem =		Stem name
 * tail =		Tail name
 * value =		Where to return the DWORD.
 * rx =			RXSTRING where variable name may be formed.
 * flag =		0 if fetching a char, 1 if a byte, 2 if a short, 4 if a long.
 *
 * RETURNS: 0 for success, non-zero for an error from RexxVariablePool().
 **********************************************************************/

long rexxGetValue(const RXSTRING *stem, const char *tail, void *value, RXSTRING *rx, unsigned char flag)
{
	SHVBLOCK	block;
	char		num[32];

	// Initialize SHVBLOCK with the variable name
	init_stem(&block, stem, tail, rx);

	// Setup for the variable's value
	block.shvvalue.strptr = &num[0];
	block.shvvalue.strlength = block.shvvaluelen = 31;

	// The shvcode is set to RXSHV_SYFET, which means we're fetching the variable
	// with tail substitution
	block.shvcode = RXSHV_SYFET;

	// NOTE: The REXX interpreter sets 'shvret'

	// Call the REXX variable pool to fetch this REXX variable
	if ((*RexxVariablePoolA)(&block)) goto bad;

	// Need to be converted to a numeric value?
	if (flag)
	{
		// Convert to DWORD
		if (!str2num(&block.shvvalue, &block.shvvalue.strlength, DEC2ULONG))
bad:		return(1);

		switch (flag)
		{
			case 4:
			{
				*((DWORD *)value) = block.shvvalue.strlength;
				break;
			}

			case 2:
			{
				if (block.shvvalue.strlength > 0xFFFF) goto bad;
				*((WORD *)value) = (WORD)block.shvvalue.strlength;
				break;
			}

			case 1:
			{
				if (block.shvvalue.strlength > 0xFF) goto bad;
				*((BYTE *)value) = (BYTE)block.shvvalue.strlength;
			}
		}

		return(0);
	}

	if (block.shvvalue.strlength != 1) goto bad;
	*((char *)value) = num[0];
	return(0);
}

/********************* rexxSetLastError ********************
 * Sets the REXX variable named "ERROR" (or RxCommError) to
 * the last RxComm error message.
 */

DWORD rexxSetLastError(int rc, RXSTRING *rx)
{
	SHVBLOCK	block;

	// If the error was with a COMM function, get the error message from
	// the operating system
	if (rc == -1)
	{	
		rc = GetLastError();
		if (!FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,
			NULL,
			rc,
			0,
			(LPTSTR)rx->strptr,
			rx->strlength,
			NULL))
		{
			wsprintf(rx->strptr, &FormUnknown[0], rc);
		}
	}

	// Otherwise, a RexxVariablePool error
	else
	{
		lstrcpy(rx->strptr, &RexxVarErr[0]);
		rc = 0;
	}

	// Initialize SHVBLOCK with the variable name
	block.shvnamelen = block.shvname.strlength = UseRxCommError ? sizeof(ErrorName) - 6 : sizeof(ErrorName);
	block.shvname.strptr = (char *)&ErrorName[UseRxCommError];

	// No next
	block.shvnext = 0;

	// Operation = Set a variable's value
	block.shvcode = RXSHV_SYSET;

	// Store the value
	block.shvvalue.strptr = rx->strptr;
	block.shvvalue.strlength = block.shvvaluelen = lstrlen(block.shvvalue.strptr);

	// Set the REXX variable
	(*RexxVariablePoolA)(&block);

	return((DWORD)rc);
}

/********************** finish_up() ***********************
 * Called by the RXCOMM functions to set the "Error" (or
 * "RxcommError") variable in the script, and to perhaps raise
 * a Reginald USER condition if RxcommError is not 0 and the
 * script wants the USER condition raised.
 *
 * rc = The value that will be returned to the script from
 * the function.
 *
 * retstr = Where to format the return value to the script.
 *
 * funcNum = Which RxComm function is calling here.
 */

APIRET finish_up(int rc, RXSTRING *retstr, ULONG funcNum)
{
	// Is it an API or REXX error?
	if (rc == -1 || (rc == -2 && funcNum > 3))
	{
		DWORD	rcode;

		// Set the REXX variable "Error" (or "RxcommError")
		rcode = rexxSetLastError(rc, retstr);

		// If using Reginald, and there's an error, see if script wants to raise a USER condition
		if (RaiseNum)
		{
			const char	*ptr;

			// Get function name
			ptr = &FncTable[0];
			while (*ptr && funcNum--)
			{
				while (*(ptr)++);
			}

			if (*ptr &&

				// Raise the condition and have the function name returned from CONDITION('D')
				// and the error number returned from CONDITION('E')
				(*RexxRaiseConditionA)(RaiseNum, rcode, ptr, 0) == RXARI_MEM)
			{
				return(RXERR_STORAGE_EXHAUSTED);
			}
		}
	}

	// Return rcode
	retstr->strlength = wsprintf(retstr->strptr, &FormSigned[0], rc);

	return(RXFUNC_OK);
}

/************************ get_comhandle() ***********************
 * Goes through our internal list of RXCOMDEV structs and makes
 * sure that the specified RXCOMDEV is in the list.
 *
 * SYNTAX:
 *		error = get_socket(rx, handle, parent)
 *
 * PARAMS:
 * rx = RXSTRING containing the COM handle.
 * handle = Where to return the HANDLE.
 * parent = Where to return the parent RXCOMDEV, or 0 if not needed.
 *
 * RETURNS:
 * Pointer to the RXCOMDEV struct if the specified handle is found
 * in the list. 0 if not found in the list.
 */

APIRET get_comhandle(ULONG argc, RXSTRING *rx, HANDLE *hCommDev, RXCOMDEV **prev)
{
	RXCOMDEV	*item;
	RXCOMDEV	*previous;

	previous = (RXCOMDEV *)&RxcommHandles;

	// Was the handle supplied?
	if (!argc || !rx->strlength)
	{
		// No. Just use the last opened COM port
		if (RxcommHandles && (*hCommDev = RxcommHandles->handle)) goto found;
		return(RXERR_ARGMISSING | MAKEFUNCARG(1));
	}

	// Convert the RXSTRING to a HANDLE
	if (!str2num(rx, hCommDev, DEC2ULONG))
		return(RXERR_ARGWHOLENUM | MAKEFUNCARG(1));

	// Look through the list for this handle's RXCOMDEV
	while ((item = previous->next))
	{
		if (item->handle == *hCommDev)
		{
			// Found it!
found:		if (prev) *prev = previous;
			return(0);
		}
		previous = item;
	}

	// Not found
	return(RXERR_INVALID_VAR | MAKEFUNCARG(1));
}

/**************************** parseFlags() ******************************
 * Parses passed option string consisting of options seperated by a space,
 * and converts to a bitmask of respective, selected bits.
 *
 * 'rx'			= REXX script's nul-terminated string consisting of the options.
 * 'strs'		= An array that contains the allowable options.
 * 'values'		= An array containing the DWORD masks for 'strs'.
 * 'dest'		= Pointer to where the unsigned long bitmask is stored.
 * 'retstr'		= Where to formulate a string of the allowable options if
 *				  an unknown option is encountered.
 *
 * RETURNS: 0 if no error, or an RXERR_ symbol if encountered an error
 * (and retstr is setup with an error message if needed).
 *
 * NOTE: The caller must initialize 'dest' to some default value before
 * calling here. This is the value that will be returned if the option
 * string is empty. If caller wants only one option to be allowed, then
 * 'dest' should be OR'ed with 0x80000000.
 *
 * This is limited to 30 options, and none of the bitmasks can be 0x8000000
 * or 0x40000000.
 *************************************************************************/

DWORD parseFlags(RXSTRING *rx, const char *strs, const DWORD *values, DWORD *dest, RXSTRING *retstr)
{
	const char	*ptr;
	char		*arg;
	char		*match;
	DWORD		mask;
	const DWORD	*vals;

	// We may need to upper-case the options string so copy it to retstr
	if (rx->strlength + 1 > RXAUTOBUFLEN)
		return(RXERR_TOO_LONG_STRING);
	match = retstr->strptr;
	CopyMemory(match, rx->strptr, rx->strlength);
	*(match + rx->strlength) = 0;

	// Skip leading blanks
	while (*match == ' ' || *match == '\t') ++match;

	// Ok, see if he passed a numeric arg. If so, then don't check for options, but
	// rather, assume he passed the bitmask verbatim
	if (*match >= '0' && *match <= '9')
	{
		if (!str2num(rx, dest, HEX2ULONG))
			return(RXERR_ARGWHOLENUM);

		return(0);
	}

	// Upper-case the options string
	CharUpper(match);

	// Indicate first time
	*(dest) |= 0x40000000;

	// Isolate the next option
parseme:
	arg = match;
	for (;;)
	{
		{
		unsigned char byte;

		// Skip leading blanks
		while (*arg == ' ' || *arg == '\t') ++arg;
		match = arg;

		// Locate the next space or a NULL (ie, end of the option)
		while ((byte = *(match)++) && byte != ' ' && byte != '\t');

		// Nul-terminate it
		*(match - 1) = 0;

		// Any more to match?
		if (!(*arg))
		{
			// Turn off highest 2 bits, and return what we have
			*dest &= 0x3FFFFFFF;
			return(0);
		}

		// If last char is NULL, don't go past it
		if (!byte) --match;
		}

		// Search the 'strs' list until we either find a match, or get to the end of the
		// list (ends with an extra 0)
		ptr = strs;

		// Get first value
		vals = values;
		mask = *(vals)++;

		do
		{
			// A match?
			if (!lstrcmp(ptr, arg))
			{
				// Limit to one option? If so, then only one value is allowed
				if (*dest & 0x80000000)
				{
					*dest = mask;
					return(0);
				}

				// First option? Clear default value
				if (*dest & 0x40000000) *dest = 0;

				// OR value associated with the match in 'strs'
				*dest |= mask;

				// Next option
				goto parseme;
			}

			// Next value
			mask = *(vals)++;

			// Next option
			while (*(ptr)++);

		} while (*ptr);

		// This option is not found. Construct allowable options in retstr
		arg = retstr->strptr;
		match = strs;
		while (*match)
		{
			while ((*(arg)++ = *(match)++));
			*(arg - 1) = ' ';
		}
		*(--arg) = 0;

		retstr->strlength = arg - retstr->strptr;
		return(RXERR_INVOPT);
	}
}









/*********************************************************************/
/*                                                                   */
/* Function:  RXCOMM Functions                                       */
/*                                                                   */
/*********************************************************************/


/************************ RxCommLoadFuncs() **************************
 * Loads the RxComm functions.
 *
 * Syntax:	rc = RxCommLoadFuncs([Nologo])
 *
 * Params:	Nologo - Suppress copyright info.
 *
 * Return: 0 success, non-zero is the error number from RexxRegisterFunctionDll.
 *********************************************************************/

APIRET APIENTRY RxCommLoadFuncs(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	long	rc;

	if (!(rc = register_funcs()) && !argc)
	{
		HANDLE fh = GetStdHandle(STD_OUTPUT_HANDLE);
		WriteFile(fh, Copyright, sizeof(Copyright) - 1, &argc, 0);
	}

	retstr->strlength = wsprintf(retstr->strptr, &FormSigned[0], rc);

	// Success
    return(RXFUNC_OK);
}





/*************************RxCommDropFuncs() **************************
 * Unloads the RxComm functions
 *
 * Syntax:	call RxCommDropFuncs
 *********************************************************************/

APIRET APIENTRY RxCommDropFuncs(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	// Deregister RxCommLoadFuncs() on behalf of the script
	if ((*RexxDeregisterFunctionA)((char *)&LoadFuncsName[0]) == RXFUNC_OK)
	{
		// Was RxCommLoadFuncs() registered? If so, then the script
		// must have manually loaded that in order to call it. After all,
		// this DLL does not auto-register RxCommLoadFuncs(). In that case,
		// we're going to honor its request to unload all functions.
		// Otherwise, the script must have never called RxCommLoadFuncs().
		// In that case, we will ignore its attempt to deregister all of
		// the functions now. Instead, this DLL itself will call
		// deregister_funcs() when the DLL is ready to unload

		// Deregister all funcs in FncTable[]
		deregister_funcs((const char *)-1);
	}
	
	// Set RC=""
	retstr->strlength = 0;

	// Success
	return(RXFUNC_OK);
}




/************************** RxCommVersion() *************************
 * Displays dll version
 *
 * Syntax:	call RxCommVersion
 *********************************************************************/

APIRET APIENTRY RxCommVersion(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	if (argc)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(0));

	lstrcpy(retstr->strptr, VersionNumber);
	retstr->strlength = lstrlen(retstr->strptr); 

	return(RXFUNC_OK);
}






/*************************** RxCommInit() *****************************
 * Initializes use of RxComm, and sets some variables in the REXX
 * script for use with various RxComm functions.
 *
 * Syntax:	rc = RxCommInit(stem, raiseNum, useRxCommError)
 *
 * Params:	stem   - stem name for setting REXX variables
 *			raiseNum - Reginald USER condition to raise
 *			useRxCommError - 1 to use RxCommError instead of Error.
 *
 * Return: 0 if success, or -2 if REXX error.
 *********************************************************************/

APIRET APIENTRY RxCommInit(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG				rc;
	RXSTRING			stem;
	const char			*ptr;
	const unsigned long	*longs;
	const unsigned short *shorts;

	// Check args
	if	(argc > 3)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(3));

	rc = stem.strlength = 0;
	if (argc == 1 && (stem.strlength = argv[0].strlength))
		stem.strptr = argv[0].strptr;

	// Disable USER condition raising
	RaiseNum = 0;

	// Use "Error"
	UseRxCommError = 6;

	// Check if there's a RaiseNum arg
	if (argc > 1)
	{
		// See if he wants to use "RxCommError" and new style arguments
		if (argc > 2 && argv[2].strlength == 1)
			UseRxCommError = 0;

		// See if he wants USER condition raised for errors
		if (argv[1].strlength)
		{
			// If no RexxRaiseCondition function, then USER conditions aren't supported
			if (!RexxRaiseConditionA) return(40);

			// Get the USER condition #
			if (!str2num(&argv[1], &argc, DEC2ULONG))
				return(RXERR_ARGZEROPOS | MAKEFUNCARG(2));

			// Reginald USER conditions must be numbered 1 to 50
			if (!argc || argc >= 50)
				return(RXERR_INVALID_RESULT | MAKEFUNCARG(2));

			RaiseNum = (unsigned char)(argc + NUMREXXCONDITIONS);
		}
	}

	// If not using the new error-reporting features, then fall back on supporting
	// the old way of specifying args to functions
	else
	{
		// Set RxCommWaitEvent constants
		ptr = &WaitOpts[0];

		// Another constant?
		argc = 0x00000001;
		while (*ptr && !rc)
		{
			// Set the appropriate REXX Variable to the DWORD value
			rc = rexxSetHexLong(&stem, ptr, argc, retstr);
			argc <<= 1;
			while (*(ptr)++);
		}

		// Set RxCommGetModemStatus constants
		ptr = &ModemStatOpts[0];
		argc = MS_CTS_ON;
		while (*ptr && !rc)
		{
			rc = rexxSetHexLong(&stem, ptr, argc, retstr);
			argc <<= 1;
			while (*(ptr)++);
		}

		// Set RxCommEscapeFunction constants
		ptr = &EscOpts[0];
		longs = &EscMasks[0];
		while (*ptr && !rc)
		{
			rc = rexxSetUnsigned(&stem, ptr, *(longs)++, retstr);
			while (*(ptr)++);
		}

		// Set RxCommPurge constants
		ptr = &PurgeOpts[0];
		longs = &PurgeMasks[0];
		while (*ptr && !rc)
		{
			rc = rexxSetHexShort(&stem, ptr, *(longs)++, retstr);
			while (*(ptr)++);
		}

		// Set RxCommSetState constants
		ptr = &Short_Constants[0];
		shorts = &Short_Values[0];
		while (*ptr && !rc)
		{
			rc = rexxSetUnsigned(&stem, ptr, *(shorts)++, retstr);
			while (*(ptr)++);
		}
		ptr = &Short_Constants2[0];
		shorts = &Short_Values2[0];
		while (*ptr && !rc)
		{
			rc = rexxSetHexShort(&stem, ptr, *(shorts)++, retstr);
			while (*(ptr)++);
		}

		// Set MAXDWORD
		if (!rc) rc = rexxSetUnsigned(&stem, (const char *)&MaxDword, MAXDWORD, retstr);
		if (rc) rc = -2;
	}

	return(finish_up(rc, retstr, API_RXCOMMINIT));
}






/****************************** RxCommOpen() *************************
 * Opens the specified port.
 *
 * Syntax:	handle = RxCommOpen(name)
 *
 * Params:	name = name of com port or named pipe
 *
 * Return:
 *   Port handle if success, or -1 if error.
 ********************************************************************/

APIRET APIENTRY RxCommOpen(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	RXCOMDEV	*dev;
	HANDLE		hCommDev;

	// Check args
	if (!argc || !argv[0].strlength)
		return(RXERR_ARGMISSING | MAKEFUNCARG(1));
	if (argc > 1)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(1));

	// Some of the supported REXX interpreters do not properly nul-terminate
	// their args, so temporarily copy it to retstr and nul-terminate
	CopyMemory(retstr->strptr, argv[0].strptr, argv[0].strlength);
	*(retstr->strptr + argv[0].strlength) = 0;

	// Open the COM device
	if ((hCommDev = CreateFile(
		retstr->strptr,					// device name to open ("COM1:")
		GENERIC_READ | GENERIC_WRITE,	// open for read/write
		0,								// comm devices must be opened w/exclusive-access
		NULL,							// no security attributes
		OPEN_EXISTING,					// comm devices must use OPEN_EXISTING
		FILE_FLAG_OVERLAPPED,			// asynchronous I/O
		NULL)) !=						// hTemplate must be NULL for comm devices

		// If it opened ok, get a RXCOMMDEV struct and link it into our list of open devices
		INVALID_HANDLE_VALUE) 
	{
		// Get an RXCOMDEV struct and link it into the list
		if ((dev = GlobalAlloc(GMEM_FIXED, sizeof(RXCOMDEV))))
		{
			dev->handle = hCommDev;
			dev->next = RxcommHandles;
			RxcommHandles = dev;
		}

		else
		{
			CloseHandle(hCommDev);
			return(RXERR_STORAGE_EXHAUSTED);
		}
	}

	return(finish_up((LONG)hCommDev, retstr, API_RXCOMMOPEN));
}





/**************************** RxCommClose ****************************
 * Closes the specified port
 *
 * Syntax:	rc = RxCommClose(port)
 *
 * Params:	port - COM handle returned by RxCommOpen
 *
 * Return: 0 if success, -1 if close failed.
 *********************************************************************/

APIRET APIENTRY RxCommClose(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;
	RXCOMDEV	*parent;

	rc = 0;
	
	// Check args
	if (argc > 1)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(1));

	// Check that the port is open. If not, do not regard this as an error
	if (!get_comhandle(argc, &argv[0], &hCommDev, &parent))
	{
		// Close the port
		if (!CloseHandle(hCommDev)) rc = -1;

		// If successful, unlink it from the list and free the RXCOMDEV struct
		else
		{
			RXCOMDEV	*item;

			item = parent->next;
			parent->next = item->next;
			GlobalFree(item);
		}
	}

	return(finish_up(rc, retstr, API_RXCOMMCLOSE));
}






/************************** RxCommGetState ***************************
 * Retrieves the current configuration of the specified port.
 *
 * Syntax:	rc = RxCommGetState(port, stem)
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			stem   - stem name for setting REXX variables
 *
 * Return: 0 success, -1 COM error, -2 REXX error
 *********************************************************************/

APIRET APIENTRY RxCommGetState(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG	rc;
	DCB		dcb;
	HANDLE	hCommDev;

	// Check args
//	if (argc < 2 || !argv[1].strlength)
//		return(RXERR_ARGMISSING | MAKEFUNCARG(2));
	if (argc > 2)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(2));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	dcb.DCBlength = sizeof(DCB);
	if (GetCommState(hCommDev, &dcb))
	{
		DWORD		*mask;
		DWORD		cnt;

		// Set the bitmask variables such as fBinary, fParity, etc
		queuename = (char *)&DCB_BitNames[0];

		mask = (DWORD *)&dcb;
		argc = mask[1];
		cnt = 0;
		while (*queuename && !rc)
		{
			// fDtrControl and fRtsControl are 2 bits instead of one
			if (cnt == 4 || cnt == 11)
			{
				rc |= rexxSetUnsigned(&argv[1], queuename, argc & 0x00000003, retstr);
				argc >>= 2;
			}
			else
			{
				rc |= rexxSetBool(&argv[1], queuename, argc & 0x00000001, retstr);
				argc >>= 1;
			}

			++cnt;
			while (*(queuename)++);
		}

		// Set other variables
		rc = rexxSetUnsigned(&argv[1], (const char *)&BaudRate, dcb.BaudRate, retstr);
		rc |= rexxSetUnsigned(&argv[1], (const char *)&XonLim, dcb.XonLim, retstr);
		rc |= rexxSetUnsigned(&argv[1], (const char *)&XoffLim, dcb.XoffLim, retstr);
		rc |= rexxSetUnsigned(&argv[1], (const char *)&ByteSize, dcb.ByteSize, retstr);
		rc |= rexxSetUnsigned(&argv[1], (const char *)&Parity, dcb.Parity, retstr);
		rc |= rexxSetUnsigned(&argv[1], (const char *)&StopBits, dcb.StopBits, retstr);
		rc |= rexxSetChar(&argv[1], (const char *)&XonChar, &dcb.XonChar, retstr);
		rc |= rexxSetChar(&argv[1], (const char *)&XoffChar, &dcb.XoffChar, retstr);
		rc |= rexxSetChar(&argv[1], (const char *)&ErrorChar, &dcb.ErrorChar, retstr);
		rc |= rexxSetChar(&argv[1], (const char *)&EofChar, &dcb.EofChar, retstr);
		rc |= rexxSetChar(&argv[1], (const char *)&EvtChar, &dcb.EvtChar, retstr);

		if (rc) rc = -2;
	}
	else
		rc = -1;

	return(finish_up(rc, retstr, API_RXCOMMGETSTATE));
}





/**************************** RxCommWrite() **************************
 * Writes a string to the specified port.
 *
 * Syntax:	rc = RxCommWrite(port, delay, string)
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			delay  - delay amount in millseconds before writing
 *			string - string to be written
 *
 * Return: Unwritten count or -1 if an error.
 *********************************************************************/

APIRET APIENTRY RxCommWrite(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;
    OVERLAPPED	o;

	// Check args
	if (argc < 3)
		return(RXERR_ARGMISSING | MAKEFUNCARG(3));
	if (argc > 3)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(3));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	// Delay if caller wants that
	if (argc > 1  && argv[1].strlength)
	{
		if (!str2num(&argv[1], &argc, DEC2ULONG))
			return(RXERR_ARGWHOLENUM | MAKEFUNCARG(2));
		if (argc) Sleep(argc);
	}

	// Write the string (if not empty)
	if (argv[2].strlength)
	{
		// Create an event object for use by WaitCommEvent. 
		
		o.hEvent = CreateEvent(
			NULL,   // default security attributes 
			FALSE,  // auto reset event 
			FALSE,  // not signaled 
			NULL    // no name
			);
		
		
		// Intialize the rest of the OVERLAPPED structure to zero.
		o.Internal = 0;
		o.InternalHigh = 0;
		o.Offset = 0;
		o.OffsetHigh = 0;
		
		if (!WriteFile(hCommDev, argv[2].strptr, argv[2].strlength, (DWORD *)&rc, &o))
		{
			rc = GetLastError();
		
			switch (rc)
			{
				case ERROR_IO_PENDING: 
				break;

				rc = rexxSetLastError(-1, retstr);
			}
		}


		// Check on an asynchronous write operation.
		if (GetOverlappedResult(hCommDev, &o, (DWORD *)&rc, TRUE))
		{
			rc = argv[2].strlength - rc;
		
			// See if a time-out. In that case, we would have gotten back less
			// bytes than we requested if not using overlapped I/O. Let's just
			// use ERROR_SEM_TIMEOUT. It's close to the error message we want
			// in that it at least mentions a timeout
			if (rc)
			{
				SetLastError(ERROR_SEM_TIMEOUT);
				rexxSetLastError(-1, retstr);
				//				rc = -1;
			}
		}
		else rc = -1;
	}

	return(finish_up(rc, retstr, API_RXCOMMWRITE));
}





/*********************** RxCommClearError() **************************
 * Retrieve information about a communications error and reports the
 * current status of the specified port.
 *
 * Syntax:	rc = RxCommClearError(port [, error, status])
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			error - stem name for setting REXX variables for errors.
 *			status - stem name for setting REXX variables for status.
 *
 * Return: 0 success, -1 COM error, -2 REXX error
 *********************************************************************/

APIRET APIENTRY RxCommClearError(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;
	DWORD		dwCommErrors;
	COMSTAT		commStat;

	// Check args
	if (argc > 3)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(3));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	if (ClearCommError(hCommDev, &dwCommErrors, &commStat))
	{
		const char		*ptr;
		const DWORD		*mask;
		RXSTRING		stem;

		// Set rexx variables
		stem.strlength = 0;
		if (argc >= 2 && (stem.strlength = argv[1].strlength))
			stem.strptr = argv[1].strptr;

		ptr = &CommError_BitNames[0];
		mask = &CommError_BitMasks[0];

		while (*ptr && !rc)
		{
			rc |= rexxSetBool(&stem, ptr, dwCommErrors & *(mask)++, retstr);
			while (*(ptr)++);
		}

		if (!rc)
		{
			stem.strlength = 0;
			if (argc >= 3 && (stem.strlength = argv[2].strlength))
				stem.strptr = argv[2].strptr;

			ptr = &CommStat_BitNames[0];

			mask = (const DWORD *)&commStat;
			dwCommErrors = *mask;
			while (*ptr && !rc)
			{
				rc |= rexxSetBool(&stem, ptr, dwCommErrors & 0x00000001, retstr);
				dwCommErrors >>= 1;
				while (*(ptr)++);
			}

			rc = rexxSetUnsigned(&stem, (const char *)&cbInQue, commStat.cbInQue, retstr);
			rc |= rexxSetUnsigned(&stem, (const char *)&cbOutQue, commStat.cbOutQue, retstr);
		}

		if (rc) rc = -2;
	}
	else
		rc = -1;

	return(finish_up(rc, retstr, API_RXCOMMCLEARERROR));
}





/*************************** RxCommRead() ****************************
 * Get available bytes from the specified port.
 *
 * Syntax:	chars = RxCommRead(port [, delay, max])
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			delay - delay amount in milliseconds before reading.
 *			max - desired number of bytes to read. If omitted, then all
 *					available bytes are read.
 *
 * Return: The bytes read, or an empty string if error or timeout.
 *********************************************************************/

APIRET APIENTRY RxCommRead(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	HANDLE		hCommDev;		// Communications port handle 
	COMSTAT		commStat;		// communications status
	ULONG		ulBytesToRead;	// Number of chars we want
	ULONG		val;
    OVERLAPPED	o;

	// Check args
	if (argc > 3)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(3));

	// Check that the port is open
	if ((val = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(val);

	// Get the # of bytes to read
	if (argc >= 3 && argv[2].strlength)
	{
		if (!str2num(&argv[2], &ulBytesToRead, DEC2ULONG))
			return(RXERR_ARGWHOLENUM | MAKEFUNCARG(3));
	}

	// Get delay amount and delay
	if (argc >= 2 && argv[1].strlength)
	{
		if (!str2num(&argv[1], &val, DEC2ULONG))
			return(RXERR_ARGWHOLENUM | MAKEFUNCARG(2));
		if (val) Sleep(val);
	}

	// Assume we'll use the supplied buffer
	name = retstr->strptr;

	// Did he specify a number of bytes to read?
	if (argc < 3)
	{
		// No, he didn't. Return whatever is there
		// Get number of bytes in port's internal buffer
		if (!ClearCommError(hCommDev, &val, &commStat)) goto err;
		ulBytesToRead = commStat.cbInQue;
	}

	// See if we need to allocate a buffer
	if (retstr->strlength < ulBytesToRead)
	{	
		if (!(name = (*RexxAllocateMemoryA)(ulBytesToRead))) return(RXERR_STORAGE_EXHAUSTED);
	}

	retstr->strlength = 0;

	// Create an event object for use by WaitCommEvent. 

    o.hEvent = CreateEvent(
        NULL,   // default security attributes 
        FALSE,  // auto reset event 
        FALSE,  // not signaled 
        NULL    // no name
		);
    

    // Intialize the rest of the OVERLAPPED structure to zero.
    o.Internal = 0;
    o.InternalHigh = 0;
    o.Offset = 0;
    o.OffsetHigh = 0;

	if (!ReadFile(hCommDev, name, ulBytesToRead, &retstr->strlength, &o))
	{
err:	argc = rexxSetLastError(-1, retstr);
		
		switch (argc)
		{
			case ERROR_IO_PENDING: 
			break;
			
			
			// If using Reginald, and there's an error, see if script wants to raise a USER condition
			if (RaiseNum)
			{
				// Raise the condition and have the function name returned from CONDITION('D')
				// and the error number returned from CONDITION('E')
				if ((*RexxRaiseConditionA)(RaiseNum, argc, &FncTable[0], 0) == RXARI_MEM)
				{
					if (name != retstr->strptr) (*RexxFreeMemoryA)(name);
					return(RXERR_STORAGE_EXHAUSTED);
				}
			}
			
		}
		retstr->strlength = 0;
	}


// Check on an asynchronous read operation.
	if (GetOverlappedResult(hCommDev, &o, &retstr->strlength, TRUE))
	{
		// See if a time-out. In that case, we would have gotten back less
		// bytes than we requested if not using overlapped I/O. Let's just
		// use ERROR_SEM_TIMEOUT. It's close to the error message we want
		// in that it at least mentions a timeout
		if (retstr->strlength != ulBytesToRead)
		{
			char	buffer[80];

			// Let's not overwrite the data returned from ReadFile
			retstr->strptr = &buffer[0];
			ulBytesToRead = retstr->strlength;

			SetLastError(ERROR_SEM_TIMEOUT);
			argc = rexxSetLastError(-1, retstr);

			retstr->strlength = ulBytesToRead;
		}

		retstr->strptr = name;
	}


	return(RXFUNC_OK);
}






/************************ RxCommGetTimeouts() ************************
 * Retrieve the time-out parameters for all read and write operations.
 *
 * Syntax:	rc = RxCommGetTimeouts(port, stem)
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			stem - stem name for setting REXX variables.
 *
 * Return: 0 success, -1 COM error, -2 REXX error
 *********************************************************************/

APIRET APIENTRY RxCommGetTimeouts(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG			rc;
	HANDLE			hCommDev;
	COMMTIMEOUTS	commTimeouts;
	
	// Check args
//	if (argc < 2 || !argv[1].strlength)
//		return(RXERR_ARGMISSING | MAKEFUNCARG(2));
	if (argc > 2)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(2));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	if (GetCommTimeouts(hCommDev, &commTimeouts))
	{
		rc = rexxSetUnsigned(&argv[1], (const char *)&ReadIntervalTimeout, commTimeouts.ReadIntervalTimeout, retstr);
		rc |= rexxSetUnsigned(&argv[1], (const char *)&ReadTotalTimeoutMultiplier, commTimeouts.ReadTotalTimeoutMultiplier, retstr);
		rc |= rexxSetUnsigned(&argv[1], (const char *)&ReadTotalTimeoutConstant, commTimeouts.ReadTotalTimeoutConstant, retstr);
		rc |= rexxSetUnsigned(&argv[1], (const char *)&WriteTotalTimeoutMultiplier, commTimeouts.WriteTotalTimeoutMultiplier, retstr);
		rc |= rexxSetUnsigned(&argv[1], (const char *)&WriteTotalTimeoutConstant, commTimeouts.WriteTotalTimeoutConstant, retstr);
		if (rc) rc = -2;
	}
	else
		rc = -1;
	
	return(finish_up(rc, retstr, API_RXCOMMGETTIMEOUTS));
}






/************************* RxCommSetTimeouts *************************
 * Sets timeouts for reading/writing.
 *
 * Syntax:	rc = RxCommSetTimeouts(port [, t1, t2, t3, t4, t5])
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			t1 to t5 - timeout amounts. If omitted, MAXDWORD is used.
 *
 * Return: 0 success, -1 COM error.
 *********************************************************************/

APIRET APIENTRY RxCommSetTimeouts(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG			rc;
	HANDLE			hCommDev;
	COMMTIMEOUTS	commTimeouts;

	// Check args
	if (argc > 6) return(RXERR_TOOMANYARGS | MAKEFUNCARG(6));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	if (argc < 2 || !argv[1].strlength)
		commTimeouts.ReadIntervalTimeout = MAXDWORD;
	else if (!str2num(&argv[1], &commTimeouts.ReadIntervalTimeout, DEC2LONG))
		return(RXERR_ARGWHOLENUM | MAKEFUNCARG(2));

	if (argc < 3 || !argv[2].strlength)
		commTimeouts.ReadTotalTimeoutMultiplier = MAXDWORD;
	else if (!str2num(&argv[2], &commTimeouts.ReadTotalTimeoutMultiplier, DEC2LONG))
		return(RXERR_ARGWHOLENUM | MAKEFUNCARG(3));

	if (argc < 4 || !argv[3].strlength)
		commTimeouts.ReadTotalTimeoutConstant = MAXDWORD;
	else if (!str2num(&argv[3], &commTimeouts.ReadTotalTimeoutConstant, DEC2LONG))
		return(RXERR_ARGWHOLENUM | MAKEFUNCARG(4));

	if (argc < 5 || !argv[4].strlength)
		commTimeouts.WriteTotalTimeoutMultiplier = MAXDWORD;
	else if (!str2num(&argv[4], &commTimeouts.WriteTotalTimeoutMultiplier, DEC2LONG))
		return(RXERR_ARGWHOLENUM | MAKEFUNCARG(5));

	if (argc < 6 || !argv[5].strlength)
		commTimeouts.WriteTotalTimeoutConstant = MAXDWORD;
	else if (!str2num(&argv[5], &commTimeouts.WriteTotalTimeoutConstant, DEC2LONG))
		return(RXERR_ARGWHOLENUM | MAKEFUNCARG(6));

	if (!SetCommTimeouts(hCommDev, &commTimeouts)) rc = -1;

	return(finish_up(rc, retstr, API_RXCOMMSETTIMEOUTS));
}





/************************** RxCommSetMask() ***************************
 * Sets the events that RxCommWaitEvent waits for by default.
 *
 * Syntax:	rc = RxCommSetMask(port [, mask])
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			mask - Events to check for. See Docs
 *
 * Return: 0 success, -1 COM error.
 *********************************************************************/

APIRET APIENTRY RxCommSetMask(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;
	DWORD		dwCommMask;

	// Check args
	if (argc > 2)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(2));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	// Get the events mask
	dwCommMask = EV_BREAK|EV_CTS|EV_DSR|EV_ERR|EV_RING|EV_RLSD|EV_RXCHAR|EV_RXFLAG|EV_TXEMPTY;
	if (argc > 1 && argv[1].strlength)
	{
		if ((rc = parseFlags(&argv[1], &WaitOpts[0], &WaitMasks[0], &dwCommMask, retstr)))
		{
			if (rc != RXERR_TOO_LONG_STRING) rc |= MAKEFUNCARG(2);
			return(rc);
		}
	}

	if (!SetCommMask(hCommDev, dwCommMask)) rc = -1;
	
	return(finish_up(rc, retstr, API_RXCOMMSETMASK));
}





/************************** RxCommGetMask() ***************************
 *
 * Syntax:	rc = RxCommGetMask(port [, stem])
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			stem - stem name for setting REXX variables.
 *
 * Return: 0 success, -1 COM error, -2 REXX error
 *********************************************************************/

APIRET APIENTRY RxCommGetMask(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;
	DWORD		dwCommMask;

	// Check args
	if (argc > 2)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(2));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);
	
	if (GetCommMask(hCommDev, &dwCommMask))
	{
		const char		*ptr;
		RXSTRING		stem;

		stem.strlength = 0;
		if (argc >= 2 && (stem.strlength = argv[1].strlength))
			stem.strptr = argv[1].strptr;

		ptr = &WaitOpts[0];

		// Set rexx variables
		argc = dwCommMask;
		do
		{
			rc |= rexxSetBool(&stem, ptr + 3 /* To skip the "EV_" */, argc & 0x00000001, retstr);
			argc >>= 1;
			while (*(ptr)++);
		} while (*ptr && !rc);

		// If using new style arguments, then set "MASK" to a string containing the names of
		// which bits are set. If old style arguments, then set it to the mask
		if (!rc)
		{
			if (!UseRxCommError)
			{
				char		buf[128];

				name = &WaitOpts[0];
				queuename = buf;
				while (*name)
				{
					argc = lstrlen(name);
					if (dwCommMask & 0x00000001)
					{
						if (!rc) *(queuename)++ = ' ';
						rc = 0;
						CopyMemory(queuename, name, argc);
						queuename += argc;
					}

					dwCommMask >>= 1;
					name += argc + 1;
				}

				rc = rexxSetString(&stem, (const char *)&CommMask, buf, queuename - buf, retstr);
			}
			else
				rc = rexxSetHexLong(&stem, (const char *)&CommMask, dwCommMask, retstr);
		}

		if (rc) rc = -2;
	}
	else
		rc = -1;

	return(finish_up(rc, retstr, API_RXCOMMGETMASK));
}





/************************* RxCommConfigDialog() **********************
 * Displays a driver-supplied configuration dialog box.
 *
 * Syntax:	rc = RxCommConfigDialog([port], name )
 *
 * Params:	port - COM handle returned by RxCommOpen
 *          name - Name of port
 *
 * Return: 0 success, -1 COM error.
 *********************************************************************/

APIRET APIENTRY RxCommConfigDialog(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;
	COMMCONFIG	cc;
	DWORD		dwSize;

	// Check args
	if (argc < 2 || !argv[1].strlength)
		return(RXERR_ARGMISSING | MAKEFUNCARG(1));
	if (argc > 2)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(3));

	// Some of the supported REXX interpreters do not properly nul-terminate
	// their args, so temporarily copy it to retstr and nul-terminate
	CopyMemory(retstr->strptr, argv[1].strptr, argv[1].strlength);
	*(retstr->strptr + argv[1].strlength) = 0;

	// Get port handle
	if (argv[0].strlength)
	{
		if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);
	}

	// We need to open the port
	else if ((hCommDev = CreateFile(retstr->strptr, GENERIC_READ | GENERIC_WRITE,
									0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL)) ==
									INVALID_HANDLE_VALUE)
	{
		rc = -1;
	}

	else
	{
		dwSize = sizeof(cc);
		if (GetCommConfig(hCommDev, &cc, &dwSize))
		{
			if (!CommConfigDialog(retstr->strptr, NULL, &cc)) rc = -1;
			else rc = 0;
		}
		else
			rc = -1;

		// Close the device if we opened it above
		if (argc > 1 && argv[1].strlength)
		{
			argc = GetLastError();
			CloseHandle(hCommDev);
			SetLastError(argc);
		}
	}

	return(finish_up(rc, retstr, API_RXCOMMCONFIGDIALOG));
}





/************************ RxComWaitEvent() ***************************
 * Waits for specific events on the specified port.
 *
 * Syntax:	events = RxCommWaitEvent(port [, events])
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			events - Events to wait for. See docs.
 *
 * Return: 0 success, -1 COM error.
 *********************************************************************/

APIRET APIENTRY RxCommWaitEvent(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;
	DWORD		dwOldMask, dwNewMask;
	DWORD		dwEventMask;
	DWORD		dwVoid;
    OVERLAPPED	o;
	
	// Check args
	if (argc > 2)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(2));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	// Get the events mask
	dwNewMask = EV_RXCHAR;
	if (argc > 1 && argv[1].strlength)
	{
		if ((rc = parseFlags(&argv[1], &WaitOpts[0], &WaitMasks[0], &dwNewMask, retstr)))
		{
			if (rc != RXERR_TOO_LONG_STRING) rc |= MAKEFUNCARG(2);
			return(rc);
		}

		if (!GetCommMask(hCommDev, &dwOldMask) || !SetCommMask(hCommDev, dwNewMask))
			goto bad;
	}

	// Create an event object for use by WaitCommEvent. 

    o.hEvent = CreateEvent(
        NULL,   // default security attributes 
        FALSE,  // auto reset event 
        FALSE,  // not signaled 
        NULL    // no name
		);
    

    // Intialize the rest of the OVERLAPPED structure to zero.
    o.Internal = 0;
    o.InternalHigh = 0;
    o.Offset = 0;
    o.OffsetHigh = 0;

	// Wait for the event
	rc = WaitCommEvent(hCommDev, &dwEventMask, &o);
	if (!rc)
	{
		rc = GetOverlappedResult(hCommDev, &o, &dwVoid, TRUE);
	}

	// Restore the original mask if we altered it above
	if (argc > 1 && argv[1].strlength)
	{
		argc = GetLastError();
		SetCommMask(hCommDev, dwOldMask);
		SetLastError(argc);
	}

	// Was there an error?
	if (rc)
	{
		// If we're using the new style of returns, then
		// we want to return a string with the events in it, each
		// separated by a space, for example, "EV_CTS EV_DSR"
		if (!UseRxCommError)
		{
			const DWORD	*values;

			name = &WaitOpts[0];
			values = &WaitMasks[0];
			queuename = retstr->strptr;
			while (*name)
			{
				argc = lstrlen(name);
				if (dwEventMask & *values)
				{
					if (!rc) *(queuename)++ = ' ';
					rc = 0;
					CopyMemory(queuename, name, argc);
					queuename += argc;
				}

				++values;
				name += argc + 1;
			}

			retstr->strlength = queuename - retstr->strptr;
		}
		else
			retstr->strlength = wsprintf(retstr->strptr, &FormHexLong[0], dwEventMask);

		return(RXFUNC_OK);
	}

bad:
	// Set the REXX variable "Error" (or "RxcommError")
	rc = rexxSetLastError(-1, retstr);

	// If using Reginald, and there's an error, see if script wants to raise a USER condition
	if (RaiseNum)
	{
		// Raise the condition and have the function name returned from CONDITION('D')
		// and the error number returned from CONDITION('E')
		if ((*RexxRaiseConditionA)(RaiseNum, rc, &RxCommWaitEventName[0], 0) == RXARI_MEM)
		{
			return(RXERR_STORAGE_EXHAUSTED);
		}
	}

	// If we're using the new style of error returns, then
	// we want to return an empty string. Otherwise, we
	// return a 0
	if (!UseRxCommError)
	{
		retstr->strlength = 0;
	}
	else
	{
		retstr->strlength = 1;
		*retstr->strptr = '0';
	}
	return(RXFUNC_OK);
}





/************************** RxCommSetBreak ***************************
 * Sets a break on the specified port.
 *
 * Syntax:	rc = RxCommSetBreak(port)
 *
 * Params:	port - COM handle returned by RxCommOpen
 *
 * Return: 0 success, -1 COM error.
 *********************************************************************/

APIRET APIENTRY RxCommSetBreak(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;

	// Check args
	if (argc > 1)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(1));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	if (!SetCommBreak(hCommDev)) rc = -1;

	return(finish_up(rc, retstr, API_RXCOMMSETBREAK));
}





/************************* RxCommClearBreak **************************
 * Clears a break on the specified port.
 *
 * Syntax:	rc = RxCommClearBreak(port)
 *
 * Params:	port - COM handle returned by RxCommOpen
 *
 * Return: 0 success, -1 COM error.
 *********************************************************************/

APIRET APIENTRY RxCommClearBreak(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;

	// Check args
	if (argc > 1)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(1));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	if (!ClearCommBreak(hCommDev)) rc = -1;

	return(finish_up(rc, retstr, API_RXCOMMCLEARBREAK));
}





/*********************** RxCommEscapeFunction() **********************
 * Performs an extended operation on the specified port.
 *
 * Syntax:	rc = RxCommEscapeFunction(port, operation)
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			operation - See docs.
 *
 * Return: 0 success, -1 COM error.
 *********************************************************************/

APIRET APIENTRY RxCommEscapeFunction(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	HANDLE		hCommDev;
	DWORD		dwFunction;
	LONG		rc;
	
	// Check args
//	if (argc < 2 || !argv[1].strlength)
//		return(RXERR_ARGMISSING | MAKEFUNCARG(2));
	if (argc > 2)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(2));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	// Get the operation (allow only one operation to be specified)
	dwFunction = CLRDTR | 0x80000000;
	if ((rc = parseFlags(&argv[1], &EscOpts[0], &EscMasks[0], &dwFunction, retstr)))
	{
		if (rc != RXERR_TOO_LONG_STRING) rc |= MAKEFUNCARG(2);
		return(rc);
	}

	if (!EscapeCommFunction(hCommDev, dwFunction)) rc = -1;

	return(finish_up(rc, retstr, API_RXCOMMESCAPEFUNCTION));
}





/***************************** RxCommPurge() *************************
 * Discards all characters from the output or input buffer of the
 * specified port, and terminates all reads/writes.
 *
 * Syntax:    rc = RxCommPurge(port [, flags])
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			flags - See docs.
 *
 * Return: 0 success, -1 COM error.
 *********************************************************************/

APIRET APIENTRY RxCommPurge(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;
	DWORD		dwFlags;
	
	// Check args
	if (argc < 2 || !argv[1].strlength)
		return(RXERR_ARGMISSING | MAKEFUNCARG(2));
	if (argc > 2)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(2));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	// Parse the flags
	dwFlags = PURGE_RXCLEAR;
	if ((rc = parseFlags(&argv[1], &PurgeOpts[0], &PurgeMasks[0], &dwFlags, retstr)))
	{
		if (rc != RXERR_TOO_LONG_STRING) rc |= MAKEFUNCARG(2);
		return(rc);
	}

	if (!PurgeComm(hCommDev, dwFlags)) rc = -1;

	return(finish_up(rc, retstr, API_RXCOMMPURGE));
}





/************************** RxCommFlush() ****************************
 * Flushes all output to the port.
 *
 * Syntax:    rc = RxCommFlush( port)
 *
 * Params:	port - COM handle returned by RxCommOpen
 *
 * Return: 0 success, -1 COM error.
 *********************************************************************/

APIRET APIENTRY RxCommFlush(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;
	
	// Check args
	if (argc > 1)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(1));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	if (!FlushFileBuffers(hCommDev)) rc = -1;
	
	return(finish_up(rc, retstr, API_RXCOMMFLUSH));
}





/*********************** RxCommTransmitChar() ************************
 * Transmits 1 character.
 *
 * Syntax:	rc = RxCommTransmitChar(port, char)
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			char - character to send.
 *
 * Return: 0 success, -1 COM error.
 *********************************************************************/

APIRET APIENTRY RxCommTransmitChar(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;
	
	// Check args
	if (argc < 2 || !argv[1].strlength)
		return(RXERR_ARGMISSING | MAKEFUNCARG(1));
	if (argc > 2)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(2));
	if (argv[1].strlength > 1)
		return(RXERR_ONECHAR | MAKEFUNCARG(2));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	if (!TransmitCommChar(hCommDev, *argv[1].strptr)) rc = -1;

	return(finish_up(rc, retstr, API_RXCOMMTRANSMITCHAR));
}





/**********************RxCommGetModemStatus() ************************
 * Get the status of the specified port.
 *
 * Syntax:	rc = RxCommGetModemStatus(port [, stem])
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			stem - stem name for setting REXX variables.
 *
 * Return: 0 success, -1 COM error, -2 if REXX error.
 *********************************************************************/

APIRET APIENTRY RxCommGetModemStatus(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;
	DWORD		dwModemStat;
	
	// Check args
	if (argc > 2)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(2));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	if (GetCommModemStatus(hCommDev, &dwModemStat))
	{
		const char		*ptr;
		RXSTRING		stem;

		stem.strlength = 0;
		if (argc >= 2 && (stem.strlength = argv[1].strlength))
			stem.strptr = argv[1].strptr;

		ptr = &ModemStatOpts[0];
		argc = MS_CTS_ON;

		// Set rexx variables
		while (*ptr && !rc)
		{
			rc |= rexxSetBool(&stem, ptr, dwModemStat & argc, retstr);
			argc <<= 1;
			while (*(ptr)++);
		}
		if (!rc) rc = rexxSetHexLong(&stem, (const char *)&CommMask, dwModemStat, retstr);

		if (rc) rc = -2;
	}
	else
		rc = -1;
	
	return(finish_up(rc, retstr, API_RXCOMMGETMODEMSTATUS));
}





/*************************** RxCommSetup() ***************************
 *
 * Syntax:    rc = RxCommSetup( port, insize, outsize )
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			insize - size of input buffer
 *			outsize - size of output buffer.
 *
 * Return: 0 success, -1 COM error.
 *********************************************************************/

APIRET APIENTRY RxCommSetup(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG		rc;
	HANDLE		hCommDev;
	DWORD		dwInQueue;             // size of input buffer
	DWORD		dwOutQueue;            // size of output buffer
		
	// Check args
	if (argc < 2 || !argv[1].strlength)
		return(RXERR_ARGMISSING | MAKEFUNCARG(2));
	if (argc < 3 || !argv[2].strlength)
		return(RXERR_ARGMISSING | MAKEFUNCARG(3));
	if (argc > 3)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(3));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);
	
	if (!str2num(&argv[1], &dwInQueue, DEC2ULONG))
		return(RXERR_ARGWHOLENUM | MAKEFUNCARG(2));
	
	if (!str2num(&argv[2], &dwOutQueue, DEC2ULONG))
		return(RXERR_ARGWHOLENUM | MAKEFUNCARG(3));
	
	if (!SetupComm(hCommDev, dwInQueue, dwOutQueue))
		rc = -1;

	return(finish_up(rc, retstr, API_RXCOMMSETUP));
}






/************************* RxCommSetState() **************************
 * Configures the time-outs and state of the specified port according
 * to the devicecontrol string.
 *
 * Syntax:    rc = RxCommSetState(port [, devicecontrol, dcb])
 *
 * Params:	port - COM handle returned by RxCommOpen
 *			devicecontrol - string filled with settings.
 *
 * Return: 0 success, -1 COM error.
 *********************************************************************/

APIRET APIENTRY RxCommSetState(PSZ name, LONG argc, RXSTRING argv[], PSZ queuename, PRXSTRING retstr)
{
	LONG			rc;
	HANDLE			hCommDev;
	DCB				dcb;

	// Check args
	if (argc < 2)
		return(RXERR_TOOFEWARGS | MAKEFUNCARG(2));
	if (argc > 3)
		return(RXERR_TOOMANYARGS | MAKEFUNCARG(2));

	// Check that the port is open
	if ((rc = get_comhandle(argc, &argv[0], &hCommDev, 0))) return(rc);

	// Did he pass a devicecontrol string, or the name of a stem variable containing the DCB?
	if (!argv[1].strlength)
	{
		DWORD		cnt;

		if (argc < 3 || !argv[2].strlength)
			return(RXERR_ARGMISSING | MAKEFUNCARG(2));

		// Retrieve the bitmask variables such as fBinary, fParity, etc
		queuename = (char *)&DCB_BitNames[0];

		cnt = argc = 0;
		while (*queuename && !rc)
		{
			DWORD	temp;

			rc |= rexxGetValue(&argv[2], queuename, &temp, retstr, 4);

			// fDtrControl and fRtsControl are 2 bits instead of one
			if (cnt == 4 || cnt == 11)
			{
				argc <<= 2;
				temp &= 0x00000003;
			}
			else
			{
				argc <<= 1;
				temp &= 0x00000001;
			}

			argc |= temp;

			++cnt;
			while (*(queuename)++);
		}
		{
		DWORD	*mask;

		mask = (DWORD *)&dcb;
		mask[1] = argc;
		}

		// Fetch other variables
		rc |= rexxGetValue(&argv[2], (const char *)&BaudRate, &dcb.BaudRate, retstr, 4) |
			rexxGetValue(&argv[2], (const char *)&XonLim, &dcb.XonLim, retstr, 2) |
			rexxGetValue(&argv[2], (const char *)&XoffLim, &dcb.XoffLim, retstr, 2) |
			rexxGetValue(&argv[2], (const char *)&ByteSize, &dcb.ByteSize, retstr, 1) |
			rexxGetValue(&argv[2], (const char *)&Parity, &dcb.Parity, retstr, 1) |
			rexxGetValue(&argv[2], (const char *)&StopBits, &dcb.StopBits, retstr, 1) |
			rexxGetValue(&argv[2], (const char *)&XonChar, &dcb.XonChar, retstr, 0) |
			rexxGetValue(&argv[2], (const char *)&XoffChar, &dcb.XoffChar, retstr, 0) |
			rexxGetValue(&argv[2], (const char *)&ErrorChar, &dcb.ErrorChar, retstr, 0) |
			rexxGetValue(&argv[2], (const char *)&EofChar, &dcb.EofChar, retstr, 0) |
			rexxGetValue(&argv[2], (const char *)&EvtChar, &dcb.EvtChar, retstr, 0);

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
		COMMTIMEOUTS	commTimeouts;

		// Some of the supported REXX interpreters do not properly nul-terminate
		// their args, so temporarily copy it to retstr and nul-terminate
		CopyMemory(retstr->strptr, argv[1].strptr, argv[1].strlength);
		*(retstr->strptr + argv[1].strlength) = 0;

		if (GetCommState(hCommDev, &dcb) && GetCommTimeouts(hCommDev, &commTimeouts) &&
			BuildCommDCBAndTimeouts(retstr->strptr, &dcb, &commTimeouts))
		{
			if (!SetCommTimeouts(hCommDev, &commTimeouts)) rc = -1;
setit:		if (!SetCommState(hCommDev, &dcb)) rc = -1;
		}
		else
			rc = -1;
	}

	return(finish_up(rc, retstr, API_RXCOMMSETSTATE));
}
