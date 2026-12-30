# RxComm 1.5 (Windows x64 for ooRexx)

**RxComm** is a REXX external function package for serial port communications on Windows.

## What's New in v1.5
* **Windows x64 Port:** Native 64-bit build compatible with **Open Object Rexx (ooRexx 5.2+)** using modern MSVC.
* **Removed Reginald REXX Support:** Dropped legacy 32-bit Reginald-specific function pointers and `USER` condition trapping (`RaiseNum`). Standard error reporting via the `Error` / `RxCommError` variable remains fully supported.
* **64-Bit Bug Fixes:** Fixed pointer truncation on `HANDLE` values, corrected `size_t` vs. `DWORD` mismatches in `RXSTRING` handling, and updated string formatting.
* **Documentation Fixes:** Updated `RxCommOpen` documentation (returns the port handle on success, or `-1` on error) and rebuilt HTML Help (`RxComm.chm`).

> **Note:** Looking for the original 32-bit version with Reginald REXX support? Check out the [v1.4 tag](../../releases/tag/v1.4).

## Quick Start (ooRexx x64)

### Option 1: Windows Installer (Recommended)
1. Download **`RxComm-1.5-x64-Setup.exe`** from the **Releases** section.
2. Run the installer. It automatically detects your existing ooRexx (x64) installation folder and installs `RxComm.dll`, the HTML documentation (`RxComm.chm`), and sample scripts.
   *(Note: Because the installer is unsigned, Windows SmartScreen or UAC may show a warning on first launch—click **More info -> Run anyway** to proceed.)*

### Option 2: Manual Installation
1. Download **`RxComm.dll`** from the **Releases** section and place it in your ooRexx directory (e.g. `C:\Program Files\ooRexx`) or your script's folder.

### Usage Example
> **Important (64-bit Handles):** Always set `NUMERIC DIGITS 20` at the top of your REXX script. By default, REXX uses `NUMERIC DIGITS 9`, which truncates or converts 64-bit Windows port handles (`HANDLE`) into exponential notation and causes subsequent calls to fail.

```rexx
/* Required for 64-bit Windows HANDLE values */
numeric digits 20

call RxFuncAdd 'RxCommLoadFuncs', 'RXCOMM', 'RxCommLoadFuncs'
call RxCommLoadFuncs

say 'RxComm Version:' RxCommVersion()

/* Open COM3 (use '\\.\COM10' for ports >= COM10) */
h = RxCommOpen('COM3:')
if h \= -1 then do
    call RxCommSetState h, 'baud=9600 parity=N data=8 stop=1'
    call RxCommWrite h, 0, 'AT' || '0D0A'x
    say 'Response:' RxCommRead(h, 100)
    call RxCommClose h
end
else
    say 'Error opening port:' Error

call RxCommDropFuncs
```

## Building from Source (MSVC x64)

Open the **x64 Native Tools Command Prompt for VS** and run:

```cmd
cl /LD /O2 /W3 /I"C:\Program Files\ooRexx\api" RXCOMM.c /Fe:RxComm.dll /link /DEF:RxComm.def "C:\Program Files\ooRexx\api\rexx.lib" "C:\Program Files\ooRexx\api\rexxapi.lib" user32.lib
```
