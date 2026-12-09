#include "../drivers/Terminal.hpp"
#include <stdint.h>

static const char* exceptionNames[] = {
    "Division By Zero",
    "Debug",
    "Non-Maskable Interrupt",
    "Breakpoint",
    "Overflow",
    "Bound Range Exceeded",
    "Invalid Opcode",
    "Device Not Available",
    "Double Fault",
    "Coprocessor Segment Overrun",
    "Invalid TSS",
    "Segment Not Present",
    "Stack-Segment Fault",
    "General Protection Fault",
    "Page Fault",
    "Reserved",
    "x87 Floating Point",
    "Alignment Check",
    "Machine Check",
    "SIMD Floating Point",
    "Virtualization Exception",
    "Control Protection Exception",
    "Reserved",
    "Reserved",
    "Reserved",
    "Reserved",
    "Reserved",
    "Reserved",
    "Hypervisor Injection",
    "VMM Communication",
    "Security Exception",
    "Reserved"
};

extern "C" void exception_handler(
    uint32_t vector,
    uint32_t errorCode
) {
    Terminal::write("\n\n!!! CPU EXCEPTION !!!\n");

    if (vector < 32) {
        Terminal::write(exceptionNames[vector]);
    }

    Terminal::write("\nVector: ");
    Terminal::write(static_cast<int>(vector));

    Terminal::write("\nError code: ");
    Terminal::write(static_cast<int>(errorCode));

    Terminal::write("\nSystem halted.\n");

    asm volatile("cli");

    while (true) {
        asm volatile("hlt");
    }
}
