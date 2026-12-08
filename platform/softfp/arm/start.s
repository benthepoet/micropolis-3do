; SPDX-License-Identifier: GPL-3.0-or-later
; Minimal ARMulator startup for host-run tests: set a stack, call main,
; exit through the Demon semihosting SWI. Not used on the 3DO.
        AREA    |!!!Startup|, CODE, READONLY
        IMPORT  main
        EXPORT  __main
        EXPORT  _main
        ENTRY
__main
_main
        LDR     sp, =0x00800000         ; 8 MB, above any test image
        BL      main
        SWI     0x11                    ; SWI_Exit
        END
