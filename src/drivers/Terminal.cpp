#include "Terminal.hpp"
#include "Display.hpp"
#include "../libc/Registry.hpp"
#include <stdint.h>

namespace {
constexpr Color3 TERMINAL_BACKGROUND = { 8, 12, 10 };
constexpr Color3 TERMINAL_FOREGROUND = { 190, 235, 195 };

uint32_t cursorColumn = 0;
uint32_t cursorRow = 0;
int fontSize = 1;
int scaleX = 1, scaleY = 1;

bool applyTextScale() {
    const int effectiveX = fontSize * scaleX;
    const int effectiveY = fontSize * scaleY;
    if (effectiveX < 1 || effectiveX > 4 ||
        effectiveY < 1 || effectiveY > 4 ||
        !Display::setTextScale(static_cast<uint8_t>(effectiveX),
                               static_cast<uint8_t>(effectiveY)))
        return false;
    cursorColumn = cursorRow = 0;
    Terminal::clear();
    return true;
}

bool setFontSizeKey(int v) { return Terminal::setFontSize(v); }
bool setScaleXKey(int v) { return Terminal::setScaleX(v); }
bool setScaleYKey(int v) { return Terminal::setScaleY(v); }

void scrollIfNeeded() {
    const uint32_t lineCount = Display::getRows();
    if (lineCount == 0)
        return;

    while (cursorRow >= lineCount) {
        Display::scrollUp(1, TERMINAL_BACKGROUND);
        cursorRow = lineCount - 1;
    }
}

void drawAtCursor(char character) {
    Display::drawCharacter(cursorColumn, cursorRow, character,
                           TERMINAL_FOREGROUND, TERMINAL_BACKGROUND);
}

void drawCursor() {
    // An underscore works in both the framebuffer font and VGA text mode.
    drawAtCursor('_');
}

void putCharacter(char character) {
    if (!Display::isInitialized())
        return;

    const uint32_t columnCount = Display::getColumns();
    if (columnCount == 0 || Display::getRows() == 0)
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
        drawAtCursor(' ');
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

bool Terminal::initialize() {
    if (!Display::isInitialized()) return false;
    ShawnOS::Key k{}; k.type = ShawnOS::KeyType::RWKey; k.valueType = ShawnOS::RegistryValueType::IntegerSetter;
    k.key = "terminal/font-size"; k.dataint = 1; k.dataintSetter = setFontSizeKey; if (!ShawnOS::dreg.attach(k)) return false;
    k.key = "terminal/scale-x"; k.dataint = 1; k.dataintSetter = setScaleXKey; if (!ShawnOS::dreg.attach(k)) return false;
    k.key = "terminal/scale-y"; k.dataint = 1; k.dataintSetter = setScaleYKey; if (!ShawnOS::dreg.attach(k)) return false;
    return true;
}
bool Terminal::setFontSize(int v) {
    if (v < 1 || v > 4)
        return false;
    const int previous = fontSize;
    fontSize = v;
    if (!applyTextScale()) {
        fontSize = previous;
        return false;
    }
    return true;
}

bool Terminal::setScaleX(int v) {
    if (v < 1 || v > 4)
        return false;
    const int previous = scaleX;
    scaleX = v;
    if (!applyTextScale()) {
        scaleX = previous;
        return false;
    }
    return true;
}

bool Terminal::setScaleY(int v) {
    if (v < 1 || v > 4)
        return false;
    const int previous = scaleY;
    scaleY = v;
    if (!applyTextScale()) {
        scaleY = previous;
        return false;
    }
    return true;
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
        const uint32_t magnitude = 0u - static_cast<uint32_t>(number);
        writeUnsigned(magnitude);
        return;
    }
    writeUnsigned(static_cast<uint32_t>(number));
}

void Terminal::setCursor(int x, int y) {
    if (!Display::isInitialized() || x < 0 || y < 0)
        return;

    if (static_cast<uint32_t>(x) >= Display::getColumns() ||
        static_cast<uint32_t>(y) >= Display::getRows())
        return;

    drawAtCursor(' ');
    cursorColumn = static_cast<uint32_t>(x);
    cursorRow = static_cast<uint32_t>(y);
    drawCursor();
}

void Terminal::clear() {
    if (!Display::isInitialized())
        return;

    Display::clear(TERMINAL_BACKGROUND);
    cursorColumn = 0;
    cursorRow = 0;
    drawCursor();
}
