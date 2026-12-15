/* SPDX-License-Identifier: MIT */

.code32
.section .multiboot, "a"
.balign 4
.long 0x1badb002
.long 3
.long -(0x1badb002 + 3)

.section .text.boot, "ax"
.global _start
.type _start, @function
_start:
    cli
    cld
    lgdt .Lgdt_pointer
    ljmp $0x08, $.Lflat
.Lflat:
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    mov %ax, %ss
    mov $__stack_top, %esp
    xor %ebp, %ebp
    mov $__bss_start, %edi
    mov $__bss_end, %ecx
    sub %edi, %ecx
    shr $2, %ecx
    xor %eax, %eax
    rep stosl
    call vPlatformInit
    call main
    push $0
    push $.Lscheduler_returned
    call vPlatformAssert
.size _start, . - _start

/* Normalize exception frames to vector, error code, and saved EIP. */
.macro exception number
.Lexception_\number:
    .if !(\number == 8 || \number == 10 || \number == 11 || \number == 12 || \number == 13 || \number == 14 || \number == 17 || \number == 21 || \number == 29 || \number == 30)
        push $0
    .endif
    push $\number
    jmp .Lexception
.endm
.irp number,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    exception \number
.endr
.Lexception:
    cli
    cld
    mov (%esp), %eax
    mov 4(%esp), %edx
    mov 8(%esp), %ecx
    mov $__stack_top, %esp
    push %edx
    push %ecx
    push %eax
    call vPlatformException

.section .rodata
.balign 8
.Lgdt:
    .quad 0
    .quad 0x00cf9a000000ffff
    .quad 0x00cf92000000ffff
.Lgdt_end:
.Lgdt_pointer:
    .word .Lgdt_end - .Lgdt - 1
    .long .Lgdt
.Lscheduler_returned:
    .asciz "main returned"

.global xPlatformExceptionHandlers
xPlatformExceptionHandlers:
.irp number,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    .long .Lexception_\number
.endr

.section .note.GNU-stack, "", @progbits
