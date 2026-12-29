
RxComm -- REXX function package for serial communications

Copyright (C) 2001 Christian Kulovits 

This program is free software; you can redistribute it and/or modify it under 
the terms of the GNU General Public License as published by the Free Software 
Foundation; either version 2 of the License, or (at your option) any later 
version.


Changes to RxComm

RxComm Version 1.1  (enhancements provided by Jeff Glatt)

1) Added support for Regina and Reginald REXX
   interpreters, in addition to Object REXX. 
2) Corrected some omissions and errors in the
   documentation, and converted it to HTML format. 
3) The DLL now keeps a list of ports open and will close
   them down automatically if the script doesn't
   properly clean up (or crashes). 
4) Add more informative error messages when run under
   Reginald. 
5) Added support to raise a USER condition for errors,
   when run under Reginald. 
6) Completed RxCommGetState() so that it sets all of
   the variables mentioned in the docs. 
7) Bullet-proofed the error checking so that all
   instances of a RexxVariablePool failure are reported
   to the script. 
8) Allowed a choice between setting the "Error" 
   variable, or a variable named "RxCommError".
9) Added support for specifying options by "string",
   for example, passing "EV_RING EV_RXCHAR" to 
   RxCommWaitEvent or RxCommSetMask.
10) Finished (and fixed) RxCommConfigDialog. 
11) Added support for Reginald's auto-loading. 
12) Allowed many arguments to have default values if
    they are omitted. Now the script doesn't need to
    pass so many values. 
13) Always sets "Error" or "RxCommError" to an
    informative message whenever an error occurs.
14) Revamped RxCommGetState so that it can retrieve
    variables in the same way that RxCommSetState sets
    them.


RxComm Version 1.2

1) Added support for Enterprise Rexx and Personal Rexx   
interpreters, in addition to Object REXX, Regina Rexx
and    Reginald Rexx.

RxComm Version 1.3

1) Enhancments in support for Enterprise Rexx and Personal Rexx   
interpreters.

RxComm Version 1.4

1) Added support for overlapped I/O´s to enable concurrency.