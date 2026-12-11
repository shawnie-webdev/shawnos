#include "Terminal.hpp"
#include "DisplayHDMI.hpp"
#include <stdint.h>

namespace {
constexpr Color3 TERMINAL_BACKGROUND = { 8, 12, 10 };
constexpr Color3 TERMINAL_FOREGROUND = { 190, 235, 195 };
constexpr uint32_t FONT_WIDTH = 8;
constexpr uint32_t FONT_HEIGHT = 8;

uint32_t cursorColumn = 0;
uint32_t cursorRow = 0;

uint32_t columns() {
    return DisplayHDMI::getWidth() / FONT_WIDTH;
}

uint32_t rows() {
    return DisplayHDMI::getHeight() / FONT_HEIGHT;
}

void scrollIfNeeded() {
    const uint32_t lineCount = rows();
    if (lineCount == 0)
        return;

    while (cursorRow >= lineCount) {
        DisplayHDMI::scrollUp(FONT_HEIGHT, TERMINAL_BACKGROUND);
        cursorRow = lineCount - 1;
    }
}

void drawAtCursor(char character) {
    DisplayHDMI::drawCharacter(
        static_cast<int>(cursorColumn * FONT_WIDTH),
        static_cast<int>(cursorRow * FONT_HEIGHT),
        character,
        TERMINAL_FOREGROUND,
        TERMINAL_BACKGROUND
    );
}

void drawCursor() {
    DisplayHDMI::fillRect(
        static_cast<int>(cursorColumn * FONT_WIDTH),
        static_cast<int>(cursorRow * FONT_HEIGHT + FONT_HEIGHT - 1),
        FONT_WIDTH,
        1,
        TERMINAL_FOREGROUND
    );
}

void putCharacter(char character) {
    if (!DisplayHDMI::isInitialized())
        return;

    const uint32_t columnCount = columns();
    if (columnCount == 0 || rows() == 0)
        return;

    if (character == '\n') {
        drawAtCursor(' ');
        cursorColumn = 0;
        ++cursorRow;
        scrollIfNeeded();
        drawCursor();
        return;
    }

    if (character == '\r') {
        drawAtCursor(' ');
        cursorColumn = 0;
        drawCursor();
        return;
    }

    if (character == '\b') {
        if (cursorColumn > 0) {
            --cursorColumn;
        } else if (cursorRow > 0) {
            --cursorRow;
            cursorColumn = columnCount - 1;
        } else {
            return;
        }

        drawAtCursor(' ');
        drawCursor();
        return;
    }

    if (character == '\t') {
        const uint32_t spaces = 4u - (cursorColumn % 4u);
        for (uint32_t i = 0; i < spaces; ++i)
            putCharacter(' ');
        return;
    }

    if (static_cast<uint8_t>(character) < 32 ||
        static_cast<uint8_t>(character) > 127)
        character = '?';

    if (cursorColumn >= columnCount) {
        cursorColumn = 0;
        ++cursorRow;
        scrollIfNeeded();
    }

    drawAtCursor(character);
    ++cursorColumn;

    if (cursorColumn >= columnCount) {
        cursorColumn = 0;
        ++cursorRow;
        scrollIfNeeded();
    }

    drawCursor();
}

void writeUnsigned(uint32_t number) {
    if (number >= 10)
        writeUnsigned(number / 10);
    putCharacter(static_cast<char>('0' + (number % 10)));
}
}

void Terminal::write(char character) {
    putCharacter(character);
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
        const uint32_t magnitude =
            0u - static_cast<uint32_t>(number);
        writeUnsigned(magnitude);
        return;
    }

    writeUnsigned(static_cast<uint32_t>(number));
}

void Terminal::setCursor(int x, int y) {
    if (!DisplayHDMI::isInitialized() || x < 0 || y < 0)
        return;

    const uint32_t columnCount = columns();
    const uint32_t rowCount = rows();

    if (static_cast<uint32_t>(x) >= columnCount ||
        static_cast<uint32_t>(y) >= rowCount)
        return;

    drawAtCursor(' ');
    cursorColumn = static_cast<uint32_t>(x);
    cursorRow = static_cast<uint32_t>(y);
    drawCursor();
}

void Terminal::clear() {
    if (!DisplayHDMI::isInitialized())
        return;

    DisplayHDMI::clear(TERMINAL_BACKGROUND);
    cursorColumn = 0;
    cursorRow = 0;
    drawCursor();
}
