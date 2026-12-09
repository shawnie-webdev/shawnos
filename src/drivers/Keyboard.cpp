#include "Keyboard.hpp"

namespace {
    constexpr uint16_t DATA_PORT = 0x60;
    constexpr uint16_t STATUS_PORT = 0x64;
    constexpr uint8_t OUTPUT_BUFFER_FULL = 0x01;

    inline uint8_t inb(uint16_t port) {
        uint8_t value;
        asm volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
        return value;
    }
}

void Drivers::Keyboard::initialize() {
    // Drain stale bytes with a bounded loop; do not wait indefinitely.
    for (unsigned int i = 0; i < 32; ++i) {
        if ((inb(STATUS_PORT) & OUTPUT_BUFFER_FULL) == 0)
            break;
        (void)inb(DATA_PORT);
    }
}

bool Drivers::Keyboard::available() {
    return (inb(STATUS_PORT) & OUTPUT_BUFFER_FULL) != 0;
}

uint8_t Drivers::Keyboard::readScancode() {
    if (!available())
        return 0;
    return inb(DATA_PORT);
}
