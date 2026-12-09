BITS 32

; Multiboot v1 header
section .multiboot
align 4

MAGIC    equ 0x1BADB002
FLAGS    equ 0x00000003
CHECKSUM equ -(MAGIC + FLAGS)

dd MAGIC
dd FLAGS
dd CHECKSUM

section .text
global _start
extern kernel_entry

_start:
    cli
    cld

    ; Set up the kernel stack.
    mov esp, stack_top
    and esp, 0xFFFFFFF0

    ; Clear the VGA text buffer before the C++ kernel writes to it.
    mov edi, 0xB8000
    mov ecx, 80 * 25
    mov ax, 0x0F20
    rep stosw

    ; Enter the C++ kernel.
    call kernel_entry

.halt:
    cli
    hlt
    jmp .halt

section .bss
align 16

stack_bottom:
    resb 16384
stack_top:
