;
; Coprocessor interface registers of an MC68881 or MC68882 wired as an 8 bit
; peripheral (SIZE low, A0 used). The most significant byte is at the lower
; address.
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;
; The base port is resolved when a program is linked. The default is in
; lib/crt/classic/crt_rules_mc68882.inc, override it with
; -pragma-define:IO_MC68882_BASE_PORT=nn
;

    EXTERN  __IO_MC68882_BASE_PORT

defc    __IO_FPU_RESPONSE_H = __IO_MC68882_BASE_PORT + 0x00  ; read
defc    __IO_FPU_RESPONSE_L = __IO_MC68882_BASE_PORT + 0x01
defc    __IO_FPU_RESTORE_H  = __IO_MC68882_BASE_PORT + 0x06  ; read and write
defc    __IO_FPU_RESTORE_L  = __IO_MC68882_BASE_PORT + 0x07
defc    __IO_FPU_COMMAND_H  = __IO_MC68882_BASE_PORT + 0x0A  ; write
defc    __IO_FPU_COMMAND_L  = __IO_MC68882_BASE_PORT + 0x0B
defc    __IO_FPU_OPERAND_0  = __IO_MC68882_BASE_PORT + 0x10  ; read and write
defc    __IO_FPU_OPERAND_1  = __IO_MC68882_BASE_PORT + 0x11
defc    __IO_FPU_OPERAND_2  = __IO_MC68882_BASE_PORT + 0x12
defc    __IO_FPU_OPERAND_3  = __IO_MC68882_BASE_PORT + 0x13

; Response primitives, most significant byte with come again (bit 7) masked off
defc    __FPU_PRIM_NULL     = 0x08          ; bit 0 is IA, mask it too
defc    __FPU_PRIM_4_BYTES  = 0x04          ; low byte, no other primitive has it
defc    __FPU_PRIM_TO_FPU   = 0x15          ; the FPU wants 4 bytes or fewer
defc    __FPU_PRIM_FROM_FPU = 0x31          ; the FPU has 4 bytes or fewer

defc    __FPU_NULL_PF_BIT   = 1             ; null, low byte: nothing running

; Command words, most significant byte. The register is FP0.
defc    __FPU_CMD_LONG_IN   = 0x40          ; <op>.L <ea>,FP0
defc    __FPU_CMD_SINGLE_IN = 0x44          ; <op>.S <ea>,FP0
defc    __FPU_CMD_LONG_OUT  = 0x60          ; FMOVE.L FP0,<ea>
defc    __FPU_CMD_SINGLE_OUT= 0x64          ; FMOVE.S FP0,<ea>

; Command words, least significant byte: the operation
defc    __FPU_OP_FMOVE      = 0x00
defc    __FPU_OP_FINT       = 0x01
defc    __FPU_OP_FSINH      = 0x02
defc    __FPU_OP_FINTRZ     = 0x03
defc    __FPU_OP_FSQRT      = 0x04
defc    __FPU_OP_FLOGNP1    = 0x06
defc    __FPU_OP_FETOXM1    = 0x08
defc    __FPU_OP_FTANH      = 0x09
defc    __FPU_OP_FATAN      = 0x0A
defc    __FPU_OP_FASIN      = 0x0C
defc    __FPU_OP_FATANH     = 0x0D
defc    __FPU_OP_FSIN       = 0x0E
defc    __FPU_OP_FTAN       = 0x0F
defc    __FPU_OP_FETOX      = 0x10
defc    __FPU_OP_FTWOTOX    = 0x11
defc    __FPU_OP_FTENTOX    = 0x12
defc    __FPU_OP_FLOGN      = 0x14
defc    __FPU_OP_FLOG10     = 0x15
defc    __FPU_OP_FLOG2      = 0x16
defc    __FPU_OP_FCOSH      = 0x19
defc    __FPU_OP_FACOS      = 0x1C
defc    __FPU_OP_FCOS       = 0x1D
defc    __FPU_OP_FDIV       = 0x20
defc    __FPU_OP_FMOD       = 0x21
defc    __FPU_OP_FADD       = 0x22
defc    __FPU_OP_FMUL       = 0x23
defc    __FPU_OP_FREM       = 0x25
defc    __FPU_OP_FSCALE     = 0x26
defc    __FPU_OP_FSUB       = 0x28

; Added to an operation that sends an operand, it works on FP1 and not FP0
defc    __FPU_TO_FP1        = 0x80

; Whole command words that send nothing. Add the operation: source, destination
defc    __FPU_FP0_FP0       = 0x0000
defc    __FPU_FP1_FP0       = 0x0400
defc    __FPU_FP1_FP1       = 0x0480
defc    __FPU_FP2_FP0       = 0x0800

; Whole command words that load a constant. Add which one.
defc    __FPU_ROM_FP0       = 0x5C00
defc    __FPU_ROM_FP1       = 0x5C80
defc    __FPU_ROM_FP2       = 0x5D00
defc    __FPU_ROM_PI        = 0x00
defc    __FPU_ROM_ONE       = 0x32

; Results of asm_mc68882_compare_callee, one bit each
defc    __FPU_CMP_EQ        = 0x01
defc    __FPU_CMP_LT        = 0x02
defc    __FPU_CMP_GT        = 0x04
defc    __FPU_CMP_UN        = 0x08          ; unordered, one of them is a NaN
