#include "keyboard.hpp"

static inline uint8_t inb(uint16_t port) {
    uint8_t value;

    asm volatile (
        "inb %1, %0"
        : "=a"(value)
        : "Nd"(port)
    );

    return value;
}

void Drivers::Keyboard::initialize() {
    // PS/2 keyboard initialization can be added here.
}

bool Drivers::Keyboard::available() {
    return (inb(0x64) & 1) != 0;
}

uint8_t Drivers::Keyboard::readScancode() {
    return inb(0x60);
}