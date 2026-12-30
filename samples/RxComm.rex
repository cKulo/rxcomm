/* Example of RxComm usage */

/* Required for 64-bit Windows HANDLE values */
numeric digits 20

parse source src
parse version ver
say "Running " ver src
say ""

dv = RXFUNCADD('SysDumpVariables', 'rexxutil', 'SysDumpVariables')

/* Here is the name of the COM port we will open */
PortName = 'COM1'

SAY "Initializing RXCOMM ================================="

/* Load RXCOMM.DLL and RxCommLoadFuncs */
/*err = RxCommDropFuncs()*/

err = RXFUNCADD('RxCommLoadFuncs', 'rxcomm', 'RxCommLoadFuncs')
/*err = RXFUNCADD('RxCommLoadFuncs', 'rxcomm', 'RxCommLoadFuncs')*/
IF err \== 0 THEN DO
   SAY "Failure loading RxComm!"

   /* Note: If using the Regina or Regina REXX interpreters, you can
    * get a more informative error message by replacing the above with:
    *
    * SAY "Rxcomm DLL failure:" RXFUNCERRMSG()
    */
   /*RETURN*/
END

/* Load all the other RxComm functions */
err = RxCommLoadFuncs()
IF err \== 0 THEN DO
   SAY "Failure loading RxComm functions:" err
   /*RETURN*/
END

say "Using RxComm version" RxCommVersion()

/* Do manual error-checking if an RxComm function fails */
err = RxCommInit(, , 1)
IF err \== 0 THEN DO
  SAY "Failure initializing RxComm:" RxCommError
  RETURN
END

SAY;SAY "Opening" PortName "========================================"
PortHandle = RxCommOpen(PortName)
IF PortHandle == -1 THEN DO
   SAY "RxCommOpen failed:" RxCommError
   RETURN
END

SAY;SAY "Calling RxCommGetModemStatus ========================"
err = RxCommGetModemStatus()
IF err \== 0 THEN SAY RxCommError
ELSE CALL ModemStatus

SAY;SAY "Calling RxCommClearError ============================"
err = RxCommClearError(, 'CommError.', 'CommStat.')
IF err \== 0 THEN SAY RxCommError
ELSE DO
   CALL CommError 'CommError.'
   CALL CommStat  'CommStat.'
END

SAY;SAY "Calling RxCommGetState =============================="
err = RxCommGetState(, 'dcb!.')
IF err \== 0 THEN SAY RxcommError
call Dcb 'dcb!.'

SAY;SAY "Calling RxCommGetMask/RxCommSetMask ================="
err = RxCommGetMask(, 'CommMask.')
IF err \== 0 THEN SAY "RxCommGetMask failed:" RxcommError
ELSE DO
   SAY "  Initial settings of events:"
   CALL CommMask 'CommMask.'
END

SAY
SAY "   Setting the following events:"
sAY "     EV_RXFLAG"
sAY "     EV_TXEMPTY"
sAY "     EV_CTS"
sAY "     EV_DSR"
sAY "     EV_RLSD"
sAY "     EV_BREAK"
sAY "     EV_ERR"
sAY "     EV_PERR"
sAY "     EV_EVENT1"
sAY "     EV_EVENT2"
err = RxCommSetMask(, "EV_RXFLAG EV_TXEMPTY EV_CTS EV_DSR EV_RLSD EV_BREAK EV_ERR EV_PERR EV_EVENT1 EV_EVENT2")
IF err \== 0 THEN SAY "RxCommSetMask failed:" RxcommError

err = RxCommGetMask(, 'CommMask.')
IF err \== 0 THEN SAY RxcommError
ELSE DO
   SAY;SAY "  New settings of events:"
   CALL CommMask 'CommMask.'
END

SAY;SAY "Setting/Retrieving Timeouts ========================="
SAY "   Setting to:"
say '     ReadIntervalTimeout = 11'
say '     ReadTotalTimeoutMultiplier = 12'
say '     ReadTotalTimeoutConstant = 13'
say '     WriteTotalTimeoutMultiplier = 0'
say '     WriteTotalTimeoutConstant = 0'
err = RxCommSetTimeouts(, 11, 12, 13, 0, 0)
IF err \== 0 THEN SAY "RxCommSetTimeouts failed:" RxcommError
SAY;SAY "   Retrieved values:"
err = RxCommGetTimeouts(, 'CommTimeouts.')
IF err \== 0 THEN SAY "RxCommGetTimeouts failed:" RxcommError
ELSE CALL CommTimeouts 'CommTimeouts.'
err = RxCommSetTimeouts(, 66, 1, 500, 0, 0)

SAY;SAY "Sending ATZ command to modem on COM3 ================"
crlf = D2C(13)''D2C(10)
Remaining = 0
pending = RxCommWrite(, 0, 'ATZ'crlf)

SAY;SAY "Retrieving response from modem on COM3 =============="
input = RxCommRead(, 100)
SAY "Response =" input

SAY;SAY "   Error and status from RxCommClearError:"
err = RxCommClearError(, 'CommErr.', 'CommStat.')
call CommError 'CommErr.'
call CommStat 'CommStat.'

input = RxCommRead()

SAY "Ouput from SysDumpVariables";SAY
call SysDumpVariables
SAY;SAY 'Press any key to continue ...'
PARSE PULL
RETURN


rc = RxCommSetTimeouts( PortHandle, 0, 0, 0, 0, 0)
pendung = RxCommWrite( PortHandle, 0, 'ATM1L3DT066911'crlf )
input = RxCommRead( PortHandle )

input = ''
do forever
   Event = RxCommWaitEvent( PortHandle, '1FFF' ) /*bitor(bitor(bitor(0, EV_DSR), EV_RXCHAR), EV_RXFLAG) )*/
call SysDumpVariables
   rc = RxCommGetMask( PortHandle, 'CommMask.')
call SysDumpVariables
   say CommMask.Mask
   input = input || RxCommRead( PortHandle )

   if bitand(Event, EV_RXCHAR) = EV_RXCHAR then do
      input = input || RxCommRead( PortHandle )
      end

   if bitand(Event, EV_RXFLAG) = EV_RXFLAG then do
      input = input || RxCommRead( PortHandle )
      if pos('ID=',input) > 0 then do
         pending = RxCommWrite( PortHandle, 0, d2c(13) )
         end
      end

   if bitand(Event, EV_TXEMPTY) = EV_TXEMPTY then do
      end

   if bitand(Event, EV_CTS) = EV_CTS then do 
/*      pending = RxCommWrite( PortHandle, 0, d2c(13) )*/
      end

   if bitand(Event,EV_DSR) = EV_DSR then do  /* EV_DSR */
      end

   if bitand(Event,EV_RLSD) = EV_RLSD then do  /* EV_RLSD */
      end

   if bitand(Event,EV_BREAK) = EV_BREAK then do  /* EV_BREAK */
      end

   if bitand(Event,EV_ERR) = EV_ERR then do  /* EV_ERR */
      end

   if bitand(Event,EV_RING) = EV_RING then do  /* EV_RING */
      end

   if bitand(Event,EV_PERR) = EV_PERR then do  /* EV_PERR */
      end

   if bitand(Event,EV_RX80FULL) = EV_RX80FULL then do  /* EV_RX80FULL */
      end

   if bitand(Event,EV_EVENT1) = EV_EVENT1 then do  /* EV_EVENT1 */
      end

   if bitand(Event,EV_EVENT2) = EV_EVENT2 then do  /* EV_EVENT2 */
      end

   if pos('NO CARRIER',input) > 0 then Return -1
   if pos('BUSY',input) > 0 then Return -1
   end

input = RxCommRead( PortHandle, 1)
input = RxCommRead( PortHandle )

/*do forever
   call Sleep 1
   if RxCommClearError(PortHandle, 'MM.') > 0 then do
call SysDumpVariables
      say MM.cbInQue
      say MM.cbOutQue
      input = RxCommRead(PortHandle)
      leave
      end
   end*/

say 'Press any key to continue ...'
parse pull
input = RxCommRead( PortHandle)

call Sleep 1
pending = RxCommWrite( PortHandle, 0, d2c(13)d2c(13) )

rc = RxCommSetTimeouts( PortHandle, 0, 0, 0, 0, 0)
input = RxCommRead( PortHandle, 5 )
input = RxCommRead( PortHandle )

exit

pending = RxCommWrite( PortHandle, 0, d2c(13) )

call Sleep 1
input = RxCommRead( PortHandle)
pending = RxCommWrite( PortHandle, 0, d2c(13) )

call Sleep 1
input = RxCommRead( PortHandle)
pending = RxCommWrite( PortHandle, 0, d2c(13) )

rc = RxCommClose( PortHandle )
say PortHandle

call RxCommDropFuncs

return

CommError:
parse arg StemName .
say '   CE_Dns =' value(StemName'CE_Dns')
say '   CE_Ioe =' value(StemName'CE_Ioe')
say '   CE_Oop =' value(StemName'CE_Oop')
say '   CE_Pto =' value(StemName'CE_Pto')
say '   CE_Mode =' value(StemName'CE_Mode')
say '   CE_Break =' value(StemName'CE_Break')
say '   CE_Frame =' value(StemName'CE_Frame')
say '   CE_Rxover =' value(StemName'CE_Rxover')
say '   CE_Txfull =' value(StemName'CE_Txfull')
say '   CE_Overrun =' value(StemName'CE_Overrun')
say '   CE_Rxparity =' value(StemName'CE_Rxparity')
return

CommStat:
parse arg StemName .
say '   fCtsHold =' value(StemName'fCtsHold')
say '   fDsrHold =' value(StemName'fDsrHold')
say '   fRlsdHold =' value(StemName'fRlsdHold')
say '   fXoffHold =' value(StemName'fXoffHold')
say '   fXoffSent =' value(StemName'fXoffSent')
say '   fEof =' value(StemName'fEof')
say '   fTxim =' value(StemName'fTxim')
say '   cbInQue =' value(StemName'cbInQue')
say '   cbOutQue =' value(StemName'cbOutQue')
return

CommMask:
Parse arg StemName .
say '   Mask =' value(StemName'Mask')
say '   BREAK =' value(StemName'BREAK')
say '   CTS =' value(StemName'CTS')
say '   DSR =' value(StemName'DSR')
say '   ERR =' value(StemName'ERR')
say '   EVENT1 =' value(StemName'EVENT1')
say '   EVENT2 =' value(StemName'EVENT2')
say '   PERR =' value(StemName'PERR')
say '   RING =' value(StemName'RING')
say '   RLSD =' value(StemName'RLSD')
say '   RX80FULL =' value(StemName'RX80FULL')
say '   RXCHAR =' value(StemName'RXCHAR')
say '   RXFLAG =' value(StemName'RXFLAG')
say '   TXEMPTY =' value(StemName'TXEMPTY')
return

CommTimeouts:
Parse arg StemName .
say '     ReadIntervalTimeout =' value(StemName'ReadIntervalTimeout')
say '     ReadTotalTimeoutMultiplier =' value(StemName'ReadTotalTimeoutMultiplier')
say '     ReadTotalTimeoutConstant =' value(StemName'ReadTotalTimeoutConstant')
say '     WriteTotalTimeoutMultiplier =' value(StemName'WriteTotalTimeoutMultiplier')
say '     WriteTotalTimeoutConstant =' value(StemName'WriteTotalTimeoutConstant')
return

ModemStatus:
Parse arg StemName .
say '   MASK =' value(StemName'MASK')
say '   MS_CTS_ON =' value(StemName'MS_CTS_ON')
say '   MS_DSR_ON =' value(StemName'MS_DSR_ON')
say '   MS_RING_ON =' value(StemName'MS_RING_ON')
say '   MS_RLSD_ON =' value(StemName'MS_RLSD_ON')
return

Dcb:
Parse arg StemName .
SAY '   Baudrate =' value(StemName'Baudrate')
SAY '   fParity =' value(StemName'fParity')
SAY '   XonLim =' value(StemName'XonLim')
SAY '   XoffLim =' value(StemName'XoffLim')
SAY '   ByteSize =' value(StemName'ByteSize')

Parity = value(StemName'Parity')
SELECT
	WHEN Parity = 0 THEN SAY '   Parity =' Parity '(No parity)'
	WHEN Parity = 1 THEN SAY '   Parity =' Parity '(Odd parity)'
	WHEN Parity = 2 THEN SAY '   Parity =' Parity '(Even parity)'
	WHEN Parity = 3 THEN SAY '   Parity =' Parity '(Mark parity)'
	WHEN Parity = 4 THEN SAY '   Parity =' Parity '(Space parity)'
	OTHERWISE SAY '   Parity =' Parity
END

StopBits = value(StemName'StopBits')
SELECT
	WHEN StopBits = 0 THEN SAY '   StopBits =' StopBits '(One stop bit)'
	WHEN StopBits = 1 THEN SAY '   StopBits =' StopBits '(One and a half stop bits)'
	WHEN StopBits = 2 THEN SAY '   StopBits =' StopBits '(Two stop bits)'
	OTHERWISE SAY '   StopBits =' StopBits
END

SAY '   XonChar =' value(StemName'XonChar')   c2x(value(StemName'XonChar'))
SAY '   XoffChar =' value(StemName'XoffChar')  c2x(value(StemName'XoffChar'))
SAY '   ErrorChar =' value(StemName'ErrorChar') c2x(value(StemName'ErrorChar'))
SAY '   EofChar =' value(StemName'EofChar')   c2x(value(StemName'EofChar'))
SAY '   EvtChar =' value(StemName'EvtChar')   c2x(value(StemName'EvtChar'))

SAY '   fOutxCtsFlow =' value(StemName'fOutxCtsFlow')
SAY '   fOutxDsrFlow =' value(StemName'fOutxDsrFlow')
SAY '   fDsrSensitivity =' value(StemName'fDsrSensitivity')
SAY '   fTXContinueOnXoff =' value(StemName'fTXContinueOnXoff')
SAY '   fOutX =' value(StemName'fOutX')
SAY '   fInX =' value(StemName'fInX')
SAY '   fNull =' value(StemName'fNull')
SAY '   fAbortOnError =' value(StemName'fAbortOnError')

fRtsControl = value(StemName'fRtsControl')
SELECT
	WHEN fRtsControl = 0 THEN SAY '   fRtsControl =' fRtsControl 'RTS line permanently disabled'
	WHEN fRtsControl = 1 THEN SAY '   fRtsControl =' fRtsControl 'RTS line permanently enabled'
	WHEN fRtsControl = 2 THEN SAY '   fRtsControl =' fRtsControl 'RTS handshaking enabled'
	WHEN fRtsControl = 3 THEN SAY '   fRtsControl =' fRtsControl 'RTS line is high during transmission'
	OTHERWISE SAY '   fRtsControl =' fRtsControl
END

fDtrControl = value(StemName'fDtrControl')
SELECT
	WHEN fRtsControl = 0 THEN SAY '   fDtrControl =' fDtrControl 'DTR line permanently disabled'
	WHEN fRtsControl = 1 THEN SAY '   fDtrControl =' fDtrControl 'DTR line permanently enabled'
	WHEN fRtsControl = 2 THEN SAY '   fDtrControl =' fDtrControl 'DTR handshaking enabled'
	OTHERWISE SAY '   fDtrControl =' fDtrControl
END

RETURN
