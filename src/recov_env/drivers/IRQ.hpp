#pragma once

#include <stdint.h>

namespace Drivers::IRQ {

    using Handler = void (*)(uint8_t irq);

    // Remap the legacy 8259 PIC to vectors 32-47 and mask all IRQ lines.
    void initialize();

    // Registering a handler also unmasks that IRQ line.
    bool registerHandler(uint8_t irq, Handler handler);
    void unregisterHandler(uint8_t irq);

    void enable(uint8_t irq);
    void disable(uint8_t irq);

    // Enable/disable CPU-level maskable interrupts (STI/CLI).
    void enableInterrupts();
    void disableInterrupts();

    // Called by the assembly IRQ stubs. Do not call directly.
    void dispatch(uint32_t irq);

}
