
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

_start:
    ; Disable interrupts
    cli

    ; Set up stack
    mov esp, stack_top

    ; Clear VGA text screen
    mov edi, 0xB8000
    mov ecx, 80 * 25
    mov ax, 0x0F20

    call kernel_entry

.clear:
    mov word [edi], ax
    add edi, 2
    loop .clear

    ; Display message
    mov esi, message
    mov edi, 0xB8000
    mov ah, 0x0A

.print:
    lodsb
    test al, al
    jz .done

    stosw
    jmp .print

.done:
    ; Halt the CPU
    cli
.halt:
    hlt
    jmp .halt

section .rodata
message db "Welcome to ShawnOS!", 0

section .bss
align 16

stack_bottom:
    resb 16384
stack_top:
