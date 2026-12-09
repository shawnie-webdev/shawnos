#include "Terminal.hpp"
#include <stdint.h>

namespace {
constexpr uint16_t VGA_WIDTH = 80;
constexpr uint16_t VGA_HEIGHT = 25;
constexpr uint16_t VGA_SIZE = VGA_WIDTH * VGA_HEIGHT;
// VGA text memory is at physical address 0xB8000; this must be 32-bit.
constexpr uint32_t VGA_MEMORY_ADDRESS = 0xB8000;
constexpr uint16_t VGA_INDEX_PORT = 0x3D4;
constexpr uint16_t VGA_DATA_PORT = 0x3D5;
constexpr uint8_t VGA_CURSOR_LOW = 0x0F;
constexpr uint8_t VGA_CURSOR_HIGH = 0x0E;
constexpr uint8_t DEFAULT_COLOR = 0x0F;

volatile uint16_t* const VGA =
    reinterpret_cast<volatile uint16_t*>(VGA_MEMORY_ADDRESS);
uint16_t cursor = 0;

inline void outb(uint16_t port, uint8_t value) {
    asm volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

void updateHardwareCursor() {
    outb(VGA_INDEX_PORT, VGA_CURSOR_LOW);
    outb(VGA_DATA_PORT, static_cast<uint8_t>(cursor & 0xFF));
    outb(VGA_INDEX_PORT, VGA_CURSOR_HIGH);
    outb(VGA_DATA_PORT, static_cast<uint8_t>((cursor >> 8) & 0xFF));
}

void scrollIfNeeded() {
    while (cursor >= VGA_SIZE) {
        for (uint16_t i = 0; i < VGA_SIZE - VGA_WIDTH; ++i)
            VGA[i] = VGA[i + VGA_WIDTH];

        for (uint16_t i = VGA_SIZE - VGA_WIDTH; i < VGA_SIZE; ++i)
            VGA[i] = (static_cast<uint16_t>(DEFAULT_COLOR) << 8) | ' ';

        cursor -= VGA_WIDTH;
    }
}

void putCharacter(char c) {
    if (c == '\n') {
        cursor = static_cast<uint16_t>(
            ((cursor / VGA_WIDTH) + 1) * VGA_WIDTH);
        scrollIfNeeded();
        updateHardwareCursor();
        return;
    }

    if (c == '\r') {
        cursor = static_cast<uint16_t>(
            (cursor / VGA_WIDTH) * VGA_WIDTH);
        updateHardwareCursor();
        return;
    }

    if (c == '\b') {
        if (cursor > 0) {
            --cursor;
            VGA[cursor] =
                (static_cast<uint16_t>(DEFAULT_COLOR) << 8) | ' ';
        }
        updateHardwareCursor();
        return;
    }

    if (c == '\t') {
        unsigned int spaces = 4 - (cursor % 4);
        while (spaces--)
            putCharacter(' ');
        return;
    }

    scrollIfNeeded();
    VGA[cursor] =
        (static_cast<uint16_t>(DEFAULT_COLOR) << 8) |
        static_cast<uint8_t>(c);
    ++cursor;
    scrollIfNeeded();
    updateHardwareCursor();
}
}

void Terminal::write(char c) {
    putCharacter(c);
}

void Terminal::write(const char* text) {
    if (!text)
        return;

    while (*text)
        putCharacter(*text++);
}

void Terminal::write(int number) {
    if (number < 0) {
        putCharacter('-');
        // Avoid signed overflow for INT_MIN.
        unsigned int magnitude = 0u - static_cast<unsigned int>(number);
        if (magnitude >= 10)
            write(static_cast<int>(magnitude / 10));
        putCharacter(static_cast<char>('0' + magnitude % 10));
        return;
    }

    if (number >= 10)
        write(number / 10);

    putCharacter(static_cast<char>('0' + number % 10));
}

void Terminal::setCursor(int x, int y) {
    if (x < 0 || x >= VGA_WIDTH || y < 0 || y >= VGA_HEIGHT)
        return;

    cursor = static_cast<uint16_t>(y * VGA_WIDTH + x);
    updateHardwareCursor();
}

void Terminal::clear() {
    for (uint16_t i = 0; i < VGA_SIZE; ++i) {
        VGA[i] = 0;
    }
    Terminal::setCursor(0, 0);
}
