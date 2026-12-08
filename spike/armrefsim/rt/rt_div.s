; SPDX-License-Identifier: GPL-3.0-or-later
; Integer division helpers Norcroft calls. Shared by the ARMulator
; runtime and the FZ-1 speed test (spike/fz1speed). The only
; dependency is rt_divide_by_zero, which each runtime defines.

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
