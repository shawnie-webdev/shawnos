#include "Terminal.hpp"

static volatile unsigned short* VGA =
    (unsigned short*)0xB8000;

static unsigned int cursor = 0;

void Terminal::write(char c) {
    if (c == '\n') {
        cursor = ((cursor / 80) + 1) * 80;
        return;
    }

    if (cursor >= 80 * 25)
        cursor = 0;
    if (c == '\b' && cursor > 0) {
        cursor--;
        VGA[cursor] = (0x0F << 8) | ' ';
        return;
    }

    VGA[cursor++] = (0x0F << 8) | static_cast<unsigned char>(c);
}

void Terminal::write(const char* text) {
    while (*text) {
        write(*text++);
    }
}

void Terminal::write(int number) {
    if (number < 0) {
        write('-');
        // Avoid signed overflow for INT_MIN.
        unsigned int magnitude = 0u - static_cast<unsigned int>(number);
        if (magnitude >= 10)
            write(static_cast<int>(magnitude / 10));
        write(static_cast<char>('0' + magnitude % 10));
        return;
    }

    if (number >= 10)
        write(number / 10);

    write(static_cast<char>('0' + number % 10));
}

void Terminal::setCursor(int x, int y) {
    if (x < 0 || x >= 80 || y < 0 || y >= 25)
        return;

    cursor = y * 80 + x;
}
