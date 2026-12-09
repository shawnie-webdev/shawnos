#pragma once

#include <stdint.h>

namespace Drivers::IDT {

    struct __attribute__((packed)) IDTEntry {
        uint16_t offsetLow;
        uint16_t selector;
        uint8_t zero;
        uint8_t attributes;
        uint16_t offsetHigh;
    };

    struct __attribute__((packed)) IDTR {
        uint16_t limit;
        uint32_t base;
    };

    void setGate(
        uint8_t vector,
        uint32_t handler,
        uint16_t selector,
        uint8_t attributes
    );

    void initialize();

}
