#include "Terminal/Terminal.hpp"

static volatile unsigned short* VGA =
    (unsigned short*)0xB8000;

static unsigned int cursor = 0;

void Terminal::write(char c) {
    VGA[cursor++] = (0x0F << 8) | c;
}

void Terminal::write(const char* text) {
    while (*text) {
        write(*text++);
    }
}

void Terminal::write(int number) {
    if (number < 0) {
        write('-');
        number = -number;
    }

    if (number >= 10)
        write(number / 10);

    write('0' + number % 10);
}

void Terminal::setCursor(int x, int y) {
    if (x < 0 || x >= 80 || y < 0 || y >= 25)
        return;

    cursor = y * 80 + x;
}