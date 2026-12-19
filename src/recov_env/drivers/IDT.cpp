#include "../../regular_session/drivers/IDT.hpp"

namespace Drivers::IDT {

    static IDTEntry entries[256];
    static IDTR idtr;

    extern "C" {
        void isr0();  void isr1();  void isr2();  void isr3();
        void isr4();  void isr5();  void isr6();  void isr7();
        void isr8();  void isr9();  void isr10(); void isr11();
        void isr12(); void isr13(); void isr14(); void isr15();
        void isr16(); void isr17(); void isr18(); void isr19();
        void isr20(); void isr21(); void isr22(); void isr23();
        void isr24(); void isr25(); void isr26(); void isr27();
        void isr28(); void isr29(); void isr30(); void isr31();

        void isr32(); void isr33(); void isr34(); void isr35();
        void isr36(); void isr37(); void isr38(); void isr39();
        void isr40(); void isr41(); void isr42(); void isr43();
        void isr44(); void isr45(); void isr46(); void isr47();
    }

    using ISR = void (*)();

    static ISR handlers[48] = {
        isr0, isr1, isr2, isr3, isr4, isr5, isr6, isr7,
        isr8, isr9, isr10, isr11, isr12, isr13, isr14, isr15,
        isr16, isr17, isr18, isr19, isr20, isr21, isr22, isr23,
        isr24, isr25, isr26, isr27, isr28, isr29, isr30, isr31,
        isr32, isr33, isr34, isr35, isr36, isr37, isr38, isr39,
        isr40, isr41, isr42, isr43, isr44, isr45, isr46, isr47
    };

    void setGate(uint8_t vector, uint32_t handler,
                 uint16_t selector, uint8_t attributes) {
        entries[vector].offsetLow = static_cast<uint16_t>(handler & 0xFFFF);
        entries[vector].selector = selector;
        entries[vector].zero = 0;
        entries[vector].attributes = attributes;
        entries[vector].offsetHigh = static_cast<uint16_t>((handler >> 16) & 0xFFFF);
    }

    static inline void loadIDT(const IDTR* ptr) {
        asm volatile("lidt (%0)" : : "r"(ptr) : "memory");
    }

    void initialize() {
        for (unsigned int i = 0; i < 256; ++i)
            entries[i] = {};

        // 0x08 is the kernel code selector installed by boot.asm.
        for (uint8_t i = 0; i < 48; ++i) {
            setGate(i, reinterpret_cast<uint32_t>(handlers[i]), 0x08, 0x8E);
        }

        idtr.limit = sizeof(entries) - 1;
        idtr.base = reinterpret_cast<uint32_t>(entries);
        loadIDT(&idtr);
    }

}
