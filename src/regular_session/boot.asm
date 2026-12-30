BITS 32

; Multiboot2 header
section .multiboot
align 8

extern __bss_start
extern __bss_end

header_start:
    dd 0xE85250D6
    dd 0
    dd header_end - header_start
    dd -(0xE85250D6 + (header_end - header_start))

    ; Request a 1024x768x32 framebuffer. Optional: GRUB may choose another mode.
    align 8
    dw 5
    dw 0
    dd 20
    dd 1024
    dd 768
    dd 32

    align 8
    dw 0
    dw 0
    dd 8
header_end:

section .text
global _start
extern kernel_entry

_start:
    cli
    cld

    ; Preserve Multiboot2 arguments in registers outside the BSS region.
    mov esi, eax
    mov edx, ebx

    ; Do not depend on the temporary GDT supplied by the bootloader.
    lgdt [gdt_descriptor]
    jmp 0x08:.reload_segments

.reload_segments:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    ; Zero BSS after loading a known flat data segment.
    xor eax, eax
    mov edi, __bss_start
    mov ecx, __bss_end
    sub ecx, edi
    rep stosb

    ; Restore Multiboot2 arguments after clearing BSS.
    mov [boot_magic], esi
    mov [boot_info], edx

    ; Set up the kernel stack.
    mov esp, stack_top
    and esp, 0xFFFFFFF0

    ; The kernel switches to the Multiboot2 framebuffer after paging setup.
    ; Keep the stack 16-byte aligned at the call boundary.
    sub esp, 8

    ; cdecl: push arguments right-to-left.
    push dword [boot_info]
    push dword [boot_magic]
    call kernel_entry

.halt:
    cli
    hlt
    jmp .halt

section .rodata
align 8

gdt_start:
    dq 0x0000000000000000       ; Null descriptor
    dq 0x00CF9A000000FFFF       ; 0x08: 4 GiB ring-0 code
    dq 0x00CF92000000FFFF       ; 0x10: 4 GiB ring-0 data
gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

section .bss
alignb 4

boot_magic:
    resd 1
boot_info:
    resd 1

alignb 16
stack_bottom:
    resb 16384
stack_top:
