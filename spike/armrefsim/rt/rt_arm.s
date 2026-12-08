; SPDX-License-Identifier: GPL-3.0-or-later
; ARMulator refsim runtime: entry point, Demon semihosting SWIs and the
; integer division helpers Norcroft calls. Host-run tests only; not used
; on the 3DO.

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

; Integer division, Norcroft's calling convention: r0 = divisor,
; r1 = dividend; returns r0 = quotient, r1 = remainder. Truncates toward
; zero, as C89 on x86 does. Dividing by zero stops the run (x86 traps).
        AREA    |rt$$div|, CODE, READONLY
        IMPORT  rt_divide_by_zero
        EXPORT  __rt_udiv
        EXPORT  __rt_sdiv
        EXPORT  __rt_udiv10
        EXPORT  __rt_sdiv10
        EXPORT  __rt_divtest
__rt_udiv
        CMP     r0, #0
        BEQ     rt_divide_by_zero
        MOV     r2, r0                  ; shifted divisor
        MOV     r0, #0                  ; quotient
        MOV     r3, #1                  ; quotient bit
udiv_up
        CMP     r2, #0x80000000
        CMPCC   r2, r1
        MOVCC   r2, r2, LSL #1
        MOVCC   r3, r3, LSL #1
        BCC     udiv_up
udiv_down
        CMP     r1, r2
        SUBCS   r1, r1, r2
        ORRCS   r0, r0, r3
        MOVS    r3, r3, LSR #1
        MOVNE   r2, r2, LSR #1
        BNE     udiv_down
        MOV     pc, lr

__rt_sdiv
        STMFD   sp!, {r4, r5, lr}
        MOV     r4, r1                  ; remainder takes the dividend's sign
        EOR     r5, r0, r1              ; quotient sign
        CMP     r0, #0
        RSBLT   r0, r0, #0
        CMP     r1, #0
        RSBLT   r1, r1, #0
        BL      __rt_udiv
        CMP     r5, #0
        RSBLT   r0, r0, #0
        CMP     r4, #0
        RSBLT   r1, r1, #0
        LDMFD   sp!, {r4, r5, pc}

__rt_udiv10                             ; r0 = dividend
        MOV     r1, r0
        MOV     r0, #10
        B       __rt_udiv
__rt_sdiv10                             ; r0 = dividend
        MOV     r1, r0
        MOV     r0, #10
        B       __rt_sdiv

__rt_divtest                            ; r0 = divisor about to be used
        CMP     r0, #0
        MOVNE   pc, lr
        B       rt_divide_by_zero
        END
