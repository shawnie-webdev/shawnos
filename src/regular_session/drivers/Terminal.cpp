#include "../../regular_session/drivers/Terminal.hpp"
#include "Display.hpp"
#include "../../regular_session/libc/Registry.hpp"
#include "../../regular_session/libc/String.hpp"
#include <stdint.h>

using namespace ShawnOS;

namespace {
    uint32_t cursorColumn = 0;
    uint32_t cursorRow = 0;
    int fontSize = 1;
    int scaleX = 1, scaleY = 1;

    bool isInit = false;

    bool setIsInit(int v) {
        if (v == 0 || v == 1) {
            isInit = static_cast<bool>(v);
            return true;
        } else {
            return false;
        }

    }

    bool applyTextScale() {
        if (!isInit) { return false; }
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
    bool setForegroundColorKey(int v) { return Terminal::setForegroundColor(v); }
    bool setBackgroundColorKey(int v) { return Terminal::setBackgroundColor(v); }

    void scrollIfNeeded() {
        if (!isInit) { return; }
        const uint32_t lineCount = Display::getRows();
        if (lineCount == 0)
            return;

        while (cursorRow >= lineCount) {
            Display::scrollUp(1, Terminal::TERMINAL_BACKGROUND);
            cursorRow = lineCount - 1;
        }
    }

    void drawAtCursor(char character) {
        if (!isInit) { return; }
        Display::drawCharacter(cursorColumn, cursorRow, character,
                               Terminal::TERMINAL_FOREGROUND,
                               Terminal::TERMINAL_BACKGROUND);
    }

    void drawCursor() {
        drawAtCursor('_');
    }

    void putCharacter(char character) {
        if (!Display::isInitialized())
            return;
        if (!isInit) { return; }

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

    const Color3 DEFAULT_FOREGROUND(190, 235, 195);
    const Color3 DEFAULT_BACKGROUND(8, 12, 10);

    Color3 ansiColor(int index) {
        switch (index) {
            case 0: return Color3(0x000000u);
            case 1: return Color3(0xAA0000u);
            case 2: return Color3(0x00AA00u);
            case 3: return Color3(0xAA5500u);
            case 4: return Color3(0x0000AAu);
            case 5: return Color3(0xAA00AAu);
            case 6: return Color3(0x00AAAAu);
            case 7: return Color3(0xAAAAAAu);
            case 8: return Color3(0x555555u);
            case 9: return Color3(0xFF5555u);
            case 10: return Color3(0x55FF55u);
            case 11: return Color3(0xFFFF55u);
            case 12: return Color3(0x5555FFu);
            case 13: return Color3(0xFF55FFu);
            case 14: return Color3(0x55FFFFu);
            default: return Color3(0xFFFFFFu);
        }
    }

    void eraseCell(uint32_t x, uint32_t y) {
        Display::drawCharacter(x, y, ' ', Terminal::TERMINAL_FOREGROUND,
                               Terminal::TERMINAL_BACKGROUND);
    }

    void eraseDisplay(int mode) {
        const uint32_t columns = Display::getColumns();
        const uint32_t rows = Display::getRows();
        if (!columns || !rows)
            return;

        for (uint32_t y = 0; y < rows; ++y) {
            for (uint32_t x = 0; x < columns; ++x) {
                const bool beforeCursor = y < cursorRow ||
                    (y == cursorRow && x <= cursorColumn);
                const bool afterCursor = y > cursorRow ||
                    (y == cursorRow && x >= cursorColumn);

                if (mode == 2 || (mode == 0 && afterCursor) ||
                    (mode == 1 && beforeCursor))
                    eraseCell(x, y);
            }
        }
        drawCursor();
    }

    void eraseLine(int mode) {
        const uint32_t columns = Display::getColumns();
        if (!columns)
            return;

        for (uint32_t x = 0; x < columns; ++x) {
            if (mode == 2 || (mode == 0 && x >= cursorColumn) ||
                (mode == 1 && x <= cursorColumn))
                eraseCell(x, cursorRow);
        }
        drawCursor();
    }

    int parameterOr(const int* params, unsigned int count,
                    unsigned int index, int fallback) {
        if (index >= count || params[index] == 0)
            return fallback;
        return params[index];
    }

    void processSGR(const int* params, unsigned int count) {
        for (unsigned int i = 0; i < count; ++i) {
            const int code = params[i];

            if (code == 0) {
                Terminal::TERMINAL_FOREGROUND = DEFAULT_FOREGROUND;
                Terminal::TERMINAL_BACKGROUND = DEFAULT_BACKGROUND;
            } else if (code == 39) {
                Terminal::TERMINAL_FOREGROUND = DEFAULT_FOREGROUND;
            } else if (code == 49) {
                Terminal::TERMINAL_BACKGROUND = DEFAULT_BACKGROUND;
            } else if (code >= 30 && code <= 37) {
                Terminal::TERMINAL_FOREGROUND = ansiColor(code - 30);
            } else if (code >= 90 && code <= 97) {
                Terminal::TERMINAL_FOREGROUND = ansiColor(code - 90 + 8);
            } else if (code >= 40 && code <= 47) {
                Terminal::TERMINAL_BACKGROUND = ansiColor(code - 40);
            } else if (code >= 100 && code <= 107) {
                Terminal::TERMINAL_BACKGROUND = ansiColor(code - 100 + 8);
            }
            // Unsupported SGR attributes are safely ignored.
        }
    }

    void processCSI(const int* params, unsigned int count, char command) {
        const uint32_t columns = Display::getColumns();
        const uint32_t rows = Display::getRows();
        if (!columns || !rows)
            return;

        const int amount = parameterOr(params, count, 0, 1);
        switch (command) {
            case 'A': {
                const uint32_t distance = static_cast<uint32_t>(amount);
                const uint32_t row = distance > cursorRow ? 0 : cursorRow - distance;
                Terminal::setCursor(static_cast<int>(cursorColumn), static_cast<int>(row));
                break;
            }
            case 'B': {
                const uint32_t distance = static_cast<uint32_t>(amount);
                const uint32_t last = rows - 1;
                const uint32_t row = distance > last - cursorRow
                    ? last : cursorRow + distance;
                Terminal::setCursor(static_cast<int>(cursorColumn), static_cast<int>(row));
                break;
            }
            case 'C': {
                const uint32_t distance = static_cast<uint32_t>(amount);
                const uint32_t last = columns - 1;
                const uint32_t column = distance > last - cursorColumn
                    ? last : cursorColumn + distance;
                Terminal::setCursor(static_cast<int>(column), static_cast<int>(cursorRow));
                break;
            }
            case 'D': {
                const uint32_t distance = static_cast<uint32_t>(amount);
                const uint32_t column = distance > cursorColumn
                    ? 0 : cursorColumn - distance;
                Terminal::setCursor(static_cast<int>(column), static_cast<int>(cursorRow));
                break;
            }
            case 'H':
            case 'f': {
                const int row = parameterOr(params, count, 0, 1);
                const int column = parameterOr(params, count, 1, 1);
                Terminal::setCursor(column - 1, row - 1);
                break;
            }
            case 'G': {
                const int column = parameterOr(params, count, 0, 1);
                Terminal::setCursor(column - 1, static_cast<int>(cursorRow));
                break;
            }
            case 'd': {
                const int row = parameterOr(params, count, 0, 1);
                Terminal::setCursor(static_cast<int>(cursorColumn), row - 1);
                break;
            }
            case 'J':
                eraseDisplay(count ? params[0] : 0);
                break;
            case 'K':
                eraseLine(count ? params[0] : 0);
                break;
            case 'm':
                processSGR(params, count);
                break;
            default:
                break;
        }
    }

    const char* parseCSI(const char* input) {
        int params[8] = {};
        unsigned int count = 1;
        bool valid = true;
        const char* p = input;

        while (*p) {
            const unsigned char ch = static_cast<unsigned char>(*p);

            if (ch >= '0' && ch <= '9') {
                const int digit = ch - '0';
                if (params[count - 1] > 99999)
                    valid = false;
                else
                    params[count - 1] = params[count - 1] * 10 + digit;
            } else if (ch == ';') {
                if (count >= 8)
                    valid = false;
                else
                    ++count;
            } else if (ch >= 0x40 && ch <= 0x7E) {
                if (valid)
                    processCSI(params, count, static_cast<char>(ch));
                return p + 1;
            } else {
                valid = false;
            }
            ++p;
        }
        return p;
    }
}

bool Terminal::initialize() {
    if (!Display::isInitialized())
        return false;

    ShawnOS::Key k{};
    k.type = ShawnOS::KeyType::RWKey;
    k.valueType = ShawnOS::RegistryValueType::IntegerSetter;

    k.key = "terminal/font-size";
    k.dataint = 1;
    k.dataintSetter = setFontSizeKey;
    if (!ShawnOS::dreg.attach(k)) return false;

    k.key = "terminal/scale-x";
    k.dataint = 1;
    k.dataintSetter = setScaleXKey;
    if (!ShawnOS::dreg.attach(k)) return false;

    k.key = "terminal/scale-y";
    k.dataint = 1;
    k.dataintSetter = setScaleYKey;
    if (!ShawnOS::dreg.attach(k)) return false;

    k.key = "terminal/foreground";
    k.dataint = static_cast<int>(Terminal::TERMINAL_FOREGROUND.toRGB());
    k.dataintSetter = setForegroundColorKey;
    if (!ShawnOS::dreg.attach(k)) return false;

    k.key = "terminal/background";
    k.dataint = static_cast<int>(Terminal::TERMINAL_BACKGROUND.toRGB());
    k.dataintSetter = setBackgroundColorKey;
    if (!ShawnOS::dreg.attach(k)) return false;

    if (!setIsInit(1))
        return false;

    k.key = "terminal/init";
    k.dataint = static_cast<int>(isInit);
    k.dataintSetter = setIsInit;

    if (!ShawnOS::dreg.attach(k))
        return false;

    return true;
}

bool Terminal::setFontSize(int v) {
    if (!isInit) { return false; }
    if (v < 1 || v > 4) {
        return false;
    }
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

bool Terminal::setForegroundColor(int rgb) {
    if (rgb < 0 || static_cast<uint32_t>(rgb) > 0xFFFFFFu)
        return false;
    TERMINAL_FOREGROUND = Color3(static_cast<uint32_t>(rgb));
    return true;
}

bool Terminal::setBackgroundColor(int rgb) {
    if (rgb < 0 || static_cast<uint32_t>(rgb) > 0xFFFFFFu)
        return false;
    TERMINAL_BACKGROUND = Color3(static_cast<uint32_t>(rgb));
    clear();
    return true;
}

void Terminal::panicScreen() {
    // Classic blue-screen palette: white text on deep blue.
    TERMINAL_FOREGROUND = Color3(0xFFFFFFu);
    TERMINAL_BACKGROUND = Color3(0x0000AAu);
    clear();
}

void Terminal::write(char character) {
    putCharacter(character);
}

void Terminal::write(const char* ctext, bool useANSI) {
    if (!ctext)
        return;

    const char* p = ctext;
    while (*p) {
        if (useANSI && static_cast<uint8_t>(*p) == 0x1B) {
            ++p;
            if (*p == '[') {
                ++p;
                p = parseCSI(p);
            }
            // Unsupported ESC sequences are consumed, not rendered as glyphs.
            continue;
        }

        putCharacter(*p++);
    }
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

    Display::clear(Terminal::TERMINAL_BACKGROUND);
    cursorColumn = 0;
    cursorRow = 0;
    drawCursor();
}
