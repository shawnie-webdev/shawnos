#include "IDT.hpp"

namespace Drivers::IDT {

    static IDTEntry entries[256];
    static IDTR idtr;

    extern "C" {
        extern void* isr0;
        extern void* isr1;
        extern void* isr2;
        extern void* isr3;
        extern void* isr4;
        extern void* isr5;
        extern void* isr6;
        extern void* isr7;
        extern void* isr8;
        extern void* isr9;
        extern void* isr10;
        extern void* isr11;
        extern void* isr12;
        extern void* isr13;
        extern void* isr14;
        extern void* isr15;
        extern void* isr16;
        extern void* isr17;
        extern void* isr18;
        extern void* isr19;
        extern void* isr20;
        extern void* isr21;
        extern void* isr22;
        extern void* isr23;
        extern void* isr24;
        extern void* isr25;
        extern void* isr26;
        extern void* isr27;
        extern void* isr28;
        extern void* isr29;
        extern void* isr30;
        extern void* isr31;
    }

    static void* handlers[32] = {
        &isr0,  &isr1,  &isr2,  &isr3,
        &isr4,  &isr5,  &isr6,  &isr7,
        &isr8,  &isr9,  &isr10, &isr11,
        &isr12, &isr13, &isr14, &isr15,
        &isr16, &isr17, &isr18, &isr19,
        &isr20, &isr21, &isr22, &isr23,
        &isr24, &isr25, &isr26, &isr27,
        &isr28, &isr29, &isr30, &isr31
    };

    void setGate(
        uint8_t vector,
        uint32_t handler,
        uint16_t selector,
        uint8_t attributes
    ) {
        entries[vector].offsetLow =
            handler & 0xFFFF;

        entries[vector].selector = selector;
        entries[vector].zero = 0;
        entries[vector].attributes = attributes;

        entries[vector].offsetHigh =
            (handler >> 16) & 0xFFFF;
    }

    static inline void loadIDT(IDTR* ptr) {
        asm volatile("lidt (%0)" : : "r"(ptr));
    }

    void initialize() {
        for (int i = 0; i < 256; i++) {
            entries[i] = {};
        }

        for (uint8_t i = 0; i < 32; i++) {
            setGate(
                i,
                reinterpret_cast<uint32_t>(handlers[i]),
                0x10,
                0x8E
            );
        }

        idtr.limit = sizeof(entries) - 1;
        idtr.base = reinterpret_cast<uint32_t>(&entries);

        loadIDT(&idtr);
    }

}
