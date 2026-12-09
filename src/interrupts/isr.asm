BITS 32

section .text

extern exception_handler
extern irq_handler

%macro ISR_NO_ERROR 1
global isr%1
isr%1:
    push dword 0
    push dword %1
    jmp isr_exception_common
%endmacro

%macro ISR_ERROR 1
global isr%1
isr%1:
    ; The CPU already pushed the error code.
    push dword %1
    jmp isr_exception_common
%endmacro

%macro IRQ_STUB 1
global isr%1
isr%1:
    push dword (%1 - 32)
    jmp isr_irq_common
%endmacro

; CPU exceptions 0-31.
ISR_NO_ERROR 0
ISR_NO_ERROR 1
ISR_NO_ERROR 2
ISR_NO_ERROR 3
ISR_NO_ERROR 4
ISR_NO_ERROR 5
ISR_NO_ERROR 6
ISR_NO_ERROR 7
ISR_ERROR    8
ISR_NO_ERROR 9
ISR_ERROR    10
ISR_ERROR    11
ISR_ERROR    12
ISR_ERROR    13
ISR_ERROR    14
ISR_NO_ERROR 15
ISR_NO_ERROR 16
ISR_ERROR    17
ISR_NO_ERROR 18
ISR_NO_ERROR 19
ISR_NO_ERROR 20
ISR_ERROR    21
ISR_NO_ERROR 22
ISR_NO_ERROR 23
ISR_NO_ERROR 24
ISR_NO_ERROR 25
ISR_NO_ERROR 26
ISR_NO_ERROR 27
ISR_NO_ERROR 28
ISR_ERROR    29
ISR_ERROR    30
ISR_NO_ERROR 31

isr_exception_common:
    pusha

    ; Stack after PUSHA: vector at +32, error code at +36.
    ; cdecl arguments are pushed right-to-left: error, then vector.
    push dword [esp + 36]
    push dword [esp + 36]
    call exception_handler
    add esp, 8

    popa
    add esp, 8              ; discard normalized vector + error code
    iretd

; Hardware IRQs 0-15 map to IDT vectors 32-47.
IRQ_STUB 32
IRQ_STUB 33
IRQ_STUB 34
IRQ_STUB 35
IRQ_STUB 36
IRQ_STUB 37
IRQ_STUB 38
IRQ_STUB 39
IRQ_STUB 40
IRQ_STUB 41
IRQ_STUB 42
IRQ_STUB 43
IRQ_STUB 44
IRQ_STUB 45
IRQ_STUB 46
IRQ_STUB 47

isr_irq_common:
    pusha

    ; Only the IRQ number was pushed by the stub.
    push dword [esp + 32]
    call irq_handler
    add esp, 4

    popa
    add esp, 4              ; discard IRQ number
    iretd
