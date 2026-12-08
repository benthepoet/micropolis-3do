; SPDX-License-Identifier: GPL-3.0-or-later
; ARMulator refsim runtime: entry point and the Demon semihosting SWIs.
; Host-run tests only; not used on the 3DO.

        AREA    |!!!Startup|, CODE, READONLY
        IMPORT  rt_entry
        IMPORT  |Image$$ZI$$Limit|
        EXPORT  __main
        EXPORT  _main_arg
        EXPORT  _main
        ENTRY
; Norcroft's main() imports one of these only to pull in the C library
; (__main and _main_arg for main(argc, argv), _main for main(void)).
; None is called.
__main
_main_arg
_main
        SWI     0x10                    ; SWI_GetEnv: r0 = command line, r1 = top of memory
        MOV     sp, r1
        MOV     r10, #0                 ; sl: no stack checking (-zpno_check_stack)
        MOV     r11, #0                 ; fp
        MOV     r2, r1                  ; arg 3: top of memory
        LDR     r1, =|Image$$ZI$$Limit| ; arg 2: heap base
        BL      rt_entry                ; arg 1: command line
        SWI     0x11                    ; SWI_Exit
        LTORG

        AREA    |rt$$swi|, CODE, READONLY
        EXPORT  rt_swi_write0
        EXPORT  rt_swi_exit
        EXPORT  rt_swi_open
        EXPORT  rt_swi_close
        EXPORT  rt_swi_write
        EXPORT  rt_swi_read
        EXPORT  rt_swi_seek
        EXPORT  rt_swi_flen
; Each takes its arguments in r0-r3 and returns r0, as the SWI does.
rt_swi_write0                           ; (const char *s)
        SWI     0x2
        MOV     pc, lr
rt_swi_exit                             ; (void)
        SWI     0x11
        MOV     pc, lr
rt_swi_open                             ; (name, mode) -> handle or -1
        SWI     0x66
        MOV     pc, lr
rt_swi_close                            ; (handle) -> 0 on success
        SWI     0x68
        MOV     pc, lr
rt_swi_write                            ; (handle, buf, len) -> bytes NOT written
        SWI     0x69
        MOV     pc, lr
rt_swi_read                             ; (handle, buf, len) -> bytes NOT read
        SWI     0x6a
        MOV     pc, lr
rt_swi_seek                             ; (handle, pos) -> 0 on success
        SWI     0x6b
        MOV     pc, lr
rt_swi_flen                             ; (handle) -> length or -1
        SWI     0x6c
        MOV     pc, lr

        END
