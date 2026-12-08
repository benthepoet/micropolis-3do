; SPDX-License-Identifier: GPL-3.0-or-later
; Demon semihosting output for ARMulator test programs.
        AREA    |semihost|, CODE, READONLY
        EXPORT  hl_write0
hl_write0
        SWI     0x2                     ; SWI_Write0: r0 = NUL-terminated string
        MOV     pc, lr
        END
