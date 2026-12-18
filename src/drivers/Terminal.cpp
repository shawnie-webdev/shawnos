#include "Terminal.hpp"
#include "Display.hpp"
#include "../libc/Registry.hpp"
#include "../libc/String.hpp"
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

    StringList getANSIcode(const char* ctext) {
        String text;
        text.append(ctext);

        return text.replace("\0x33[", "")
                .split("m");

        // WARN: .split returns a StringList!!
    }

    void processANSI(String text) {
        if (text.endsWith("A")) {
            // Cursor UP
            Terminal::setCursor(cursorColumn,
                cursorRow + text.replace("A", "").toInt()
                );
        }
        if (text.endsWith("B")) {
            // Cursor UP
            Terminal::setCursor(cursorColumn,
                cursorRow - text.replace("B", "").toInt()
                );
        }
        if (text.endsWith("C")) {
            // Cursor UP
            Terminal::setCursor(cursorColumn + text.replace("C", "").toInt(),
                cursorRow
                );
        }
        if (text.endsWith("D")) {
            // Cursor UP
            Terminal::setCursor(cursorColumn - text.replace("D", "").toInt(),
                cursorRow
                );
        }

        switch (text.c_str()) {
            case "0J":
                for (uint32_t i = cursorRow; i < Display::getRows(); ++i) {
                    Terminal::write(' ');
                }
                break;
            case "1J":
                for (uint32_t i = cursorRow; i > 0 --i) {
                    Terminal::write(' ');
                }
                break;
        }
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
    clear();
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

void Terminal::write(const char* ctext, bool useANSI = false) {
    String text;
    text.append(ctext);

    if (!ctext)
        return;
    if (!useANSI || text.startsWith("\033[")) {
        while (*ctext)
            putCharacter(*ctext++);
    } else {
        // get the code
        StringList codes = text.split("\033[");

        for (uint32_t i = 0; i < codes.size(); i++) {
            StringList data = getANSIcode(codes[i].c_str());

            processANSI(data[0]);
            if (data[1]) {
                Terminal::write(data[1]);
            }
        }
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
