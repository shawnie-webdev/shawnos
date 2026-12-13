#include "../drivers/Terminal.hpp"
#include <stdint.h>

namespace {
    struct __attribute__((packed)) ExceptionFrame {
        uint32_t edi;
        uint32_t esi;
        uint32_t ebp;
        uint32_t savedEsp;
        uint32_t ebx;
        uint32_t edx;
        uint32_t ecx;
        uint32_t eax;
        uint32_t vector;
        uint32_t errorCode;
        uint32_t eip;
        uint32_t cs;
        uint32_t eflags;
    };

    constexpr const char* exceptionNames[32] = {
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

    volatile bool panicInProgress = false;

    void writeHex(uint32_t value) {
        static constexpr char digits[] = "0123456789ABCDEF";
        Terminal::write("0x");
        for (int shift = 28; shift >= 0; shift -= 4)
            Terminal::write(digits[(value >> shift) & 0xF]);
    }

    void writeRegister(const char* name, uint32_t value) {
        Terminal::write(name);
        Terminal::write(" = ");
        writeHex(value);
        Terminal::write("\n");
    }

    [[noreturn]] void haltForever() {
        asm volatile("cli" : : : "memory");
        for (;;)
            asm volatile("hlt");
    }
}

#include <cstdint>

// 16x16 bitmap
// 1 = white, 0 = blue
// Rows are ordered top-to-bottom; columns left-to-right.

constexpr uint8_t bitmap[16][16] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0},
    {0, 0, 1, 1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0},
    {0, 0, 1, 1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0},
    {0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0},
    {0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
};

extern "C" [[noreturn]] void exception_handler(const ExceptionFrame* frame) {
    asm volatile("cli" : : : "memory");

    // Preserve the first fault if panic reporting itself faults.
    if (panicInProgress)
        haltForever();
    panicInProgress = true;

    Terminal::TERMINAL_BACKGROUND = Color3{ 0, 0, 255 };
    Terminal::TERMINAL_FOREGROUND = Color3{ 0, 0, 0 };
    Terminal::clear(); // Call clear() if you want the blue background to fill the screen immediately


    Terminal::write("\n");
    Terminal::write("============================================================\n");
    Terminal::write("                    KERNEL PANIC\n");
    Terminal::write("============================================================\n");

    if (frame == nullptr) {
        Terminal::write("Fatal CPU exception: missing exception frame.\n");
        haltForever();
    }

    if (frame->vector < 32) {
        Terminal::write("Exception: ");
        Terminal::write(exceptionNames[frame->vector]);
        Terminal::write("\n");
    } else {
        Terminal::write("Exception: Unknown CPU exception\n");
    }

    Terminal::write("Origin: ");
    Terminal::write((frame->cs & 3u) == 0
        ? "KERNEL MODE\n"
        : "USER MODE (process fault)\n");

    Terminal::write("\n--- Exception state ---\n");
    Terminal::write("Vector: ");
    Terminal::write(static_cast<int>(frame->vector));
    Terminal::write("\nError code: ");
    writeHex(frame->errorCode);
    Terminal::write("\n");

    writeRegister("EIP", frame->eip);
    writeRegister("CS", frame->cs);
    writeRegister("EFLAGS", frame->eflags);

    if (frame->vector == 14) {
        uint32_t faultAddress;
        asm volatile("mov %%cr2, %0" : "=r"(faultAddress));
        writeRegister("CR2 (faulting virtual address)", faultAddress);
    }

    Terminal::write("\n--- General purpose registers ---\n");
    writeRegister("EAX", frame->eax);
    writeRegister("EBX", frame->ebx);
    writeRegister("ECX", frame->ecx);
    writeRegister("EDX", frame->edx);
    writeRegister("ESI", frame->esi);
    writeRegister("EDI", frame->edi);
    writeRegister("EBP", frame->ebp);
    writeRegister("ESP (saved by PUSHA)", frame->savedEsp);

    Terminal::write("\nKernel panic - not syncing: fatal CPU exception.\n");
    Terminal::write("The system cannot safely continue.\n");
    Terminal::write("ShawnOS has been halted.\n");
    Terminal::write("============================================================\n");

    haltForever();
}


// Explicit panic entry point. This halts the current CPU; no APIC/SMP
// broadcast is claimed because the current boot path has no SMP setup.
extern "C" [[noreturn]] void shawnos_kernel_panic(const char* reason) {
    panicInProgress = true;
    asm volatile("cli" : : : "memory");
    Terminal::write("\n============================================================\n");
    Terminal::write("                    KERNEL PANIC\n");
    Terminal::write("============================================================\n");
    Terminal::write("Reason: ");
    Terminal::write(reason ? reason : "unspecified");
    Terminal::write("\nThe system cannot safely continue. CPU halted.\n");
    for (;;) asm volatile("hlt");
}

extern "C" int shawnos_kernel_panic_state() {
    return panicInProgress ? 1 : 0;
}
