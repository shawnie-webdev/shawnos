#include "../../regular_session/drivers/IRQ.hpp"

namespace Drivers::IRQ {

    namespace {
        constexpr uint16_t PIC1_COMMAND = 0x20;
        constexpr uint16_t PIC1_DATA    = 0x21;
        constexpr uint16_t PIC2_COMMAND = 0xA0;
        constexpr uint16_t PIC2_DATA    = 0xA1;
        constexpr uint8_t PIC_EOI       = 0x20;

        constexpr uint8_t MASTER_OFFSET = 0x20;
        constexpr uint8_t SLAVE_OFFSET  = 0x28;

        Handler handlers[16] = {};

        inline void outb(uint16_t port, uint8_t value) {
            asm volatile("outb %0, %1" : : "a"(value), "Nd"(port));
        }

        inline uint8_t inb(uint16_t port) {
            uint8_t value;
            asm volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
            return value;
        }

        inline void ioWait() {
            outb(0x80, 0);
        }

        void setMask(uint8_t irq, bool masked) {
            const uint16_t port = (irq < 8) ? PIC1_DATA : PIC2_DATA;
            const uint8_t line = (irq < 8) ? irq : static_cast<uint8_t>(irq - 8);
            uint8_t mask = inb(port);

            if (masked)
                mask |= static_cast<uint8_t>(1u << line);
            else
                mask &= static_cast<uint8_t>(~(1u << line));

            outb(port, mask);
        }
    }

    void initialize() {
        // Keep every IRQ masked until a driver registers a handler.
        outb(PIC1_DATA, 0xFF);
        outb(PIC2_DATA, 0xFF);

        outb(PIC1_COMMAND, 0x11); ioWait();
        outb(PIC2_COMMAND, 0x11); ioWait();

        outb(PIC1_DATA, MASTER_OFFSET); ioWait();
        outb(PIC2_DATA, SLAVE_OFFSET); ioWait();

        outb(PIC1_DATA, 0x04); ioWait(); // Slave is connected to IRQ2.
        outb(PIC2_DATA, 0x02); ioWait();

        outb(PIC1_DATA, 0x01); ioWait(); // 8086 mode.
        outb(PIC2_DATA, 0x01); ioWait();

        outb(PIC1_DATA, 0xFF);
        outb(PIC2_DATA, 0xFF);
    }

    bool registerHandler(uint8_t irq, Handler handler) {
        if (irq >= 16 || handler == nullptr)
            return false;

        handlers[irq] = handler;
        enable(irq);
        return true;
    }

    void unregisterHandler(uint8_t irq) {
        if (irq >= 16)
            return;

        disable(irq);
        handlers[irq] = nullptr;
    }

    void enable(uint8_t irq) {
        if (irq >= 16)
            return;

        // A slave IRQ requires the master's cascade line (IRQ2).
        if (irq >= 8)
            setMask(2, false);

        setMask(irq, false);
    }

    void disable(uint8_t irq) {
        if (irq < 16)
            setMask(irq, true);
    }

    void enableInterrupts() {
        asm volatile("sti" : : : "memory");
    }

    void disableInterrupts() {
        asm volatile("cli" : : : "memory");
    }

    void dispatch(uint32_t irq) {
        if (irq >= 16)
            return;

        if (handlers[irq])
            handlers[irq](static_cast<uint8_t>(irq));

        // Acknowledge the slave PIC first for IRQ8-15, then the master.
        if (irq >= 8)
            outb(PIC2_COMMAND, PIC_EOI);

        outb(PIC1_COMMAND, PIC_EOI);
    }

}

extern "C" void irq_handler(uint32_t irq) {
    Drivers::IRQ::dispatch(irq);
}
