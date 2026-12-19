#include "../../regular_session/drivers/Keyboard.hpp"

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


namespace {
    bool shiftPressed = false;
    bool capsLock = false;
    bool extended = false;

    char decodeScancode(uint8_t code) {
        bool upper = shiftPressed ^ capsLock;

        switch (code) {
            // Letters
            case 0x1E: return upper ? 'A' : 'a';
            case 0x30: return upper ? 'B' : 'b';
            case 0x2E: return upper ? 'C' : 'c';
            case 0x20: return upper ? 'D' : 'd';
            case 0x12: return upper ? 'E' : 'e';
            case 0x21: return upper ? 'F' : 'f';
            case 0x22: return upper ? 'G' : 'g';
            case 0x23: return upper ? 'H' : 'h';
            case 0x17: return upper ? 'I' : 'i';
            case 0x24: return upper ? 'J' : 'j';
            case 0x25: return upper ? 'K' : 'k';
            case 0x26: return upper ? 'L' : 'l';
            case 0x32: return upper ? 'M' : 'm';
            case 0x31: return upper ? 'N' : 'n';
            case 0x18: return upper ? 'O' : 'o';
            case 0x19: return upper ? 'P' : 'p';
            case 0x10: return upper ? 'Q' : 'q';
            case 0x13: return upper ? 'R' : 'r';
            case 0x1F: return upper ? 'S' : 's';
            case 0x14: return upper ? 'T' : 't';
            case 0x16: return upper ? 'U' : 'u';
            case 0x2F: return upper ? 'V' : 'v';
            case 0x11: return upper ? 'W' : 'w';
            case 0x2D: return upper ? 'X' : 'x';
            case 0x15: return upper ? 'Y' : 'y';
            case 0x2C: return upper ? 'Z' : 'z';

            // Numbers
            case 0x02: return shiftPressed ? '!' : '1';
            case 0x03: return shiftPressed ? '@' : '2';
            case 0x04: return shiftPressed ? '#' : '3';
            case 0x05: return shiftPressed ? '$' : '4';
            case 0x06: return shiftPressed ? '%' : '5';
            case 0x07: return shiftPressed ? '^' : '6';
            case 0x08: return shiftPressed ? '&' : '7';
            case 0x09: return shiftPressed ? '*' : '8';
            case 0x0A: return shiftPressed ? '(' : '9';
            case 0x0B: return shiftPressed ? ')' : '0';

            // Punctuation
            case 0x0C: return shiftPressed ? '_' : '-';
            case 0x0D: return shiftPressed ? '+' : '=';
            case 0x1A: return shiftPressed ? '{' : '[';
            case 0x1B: return shiftPressed ? '}' : ']';
            case 0x27: return shiftPressed ? ':' : ';';
            case 0x28: return shiftPressed ? '"' : '\'';
            case 0x29: return shiftPressed ? '~' : '`';
            case 0x2B: return shiftPressed ? '|' : '\\';
            case 0x33: return shiftPressed ? '<' : ',';
            case 0x34: return shiftPressed ? '>' : '.';
            case 0x35: return shiftPressed ? '?' : '/';

            case 0x1C: return '\n';
            case 0x0E: return '\b';
            case 0x0F: return '\t';
            case 0x39: return ' ';

            default: return 0;
        }
    }
}

KeyEvent Drivers::Keyboard::readEvent() {
    static uint8_t pauseBytesRemaining = 0;

    if (!available())
        return { KeyEventType::None, 0 };

    const uint8_t raw = readScancode();

    // PS/2 Set 1 Pause is a six-byte sequence beginning with E1.
    if (pauseBytesRemaining) {
        --pauseBytesRemaining;
        return { KeyEventType::None, 0 };
    }
    if (raw == 0xE1) {
        extended = false;
        pauseBytesRemaining = 5;
        return { KeyEventType::None, 0 };
    }
    if (raw == 0xE0) {
        extended = true;
        return { KeyEventType::None, 0 };
    }

    if (extended) {
        extended = false;
        const bool released = (raw & 0x80u) != 0;
        if (released)
            return { KeyEventType::None, 0 };

        switch (raw) {
            case 0x48: return { KeyEventType::ArrowUp, 0 };
            case 0x50: return { KeyEventType::ArrowDown, 0 };
            case 0x4B: return { KeyEventType::ArrowLeft, 0 };
            case 0x4D: return { KeyEventType::ArrowRight, 0 };
            default: return { KeyEventType::None, 0 };
        }
    }

    const bool released = (raw & 0x80u) != 0;
    const uint8_t code = raw & 0x7Fu;

    if (code == 0x2A || code == 0x36) {
        shiftPressed = !released;
        return { KeyEventType::None, 0 };
    }

    if (code == 0x3A) {
        if (!released)
            capsLock = !capsLock;
        return { KeyEventType::None, 0 };
    }

    // Treat Enter as one press until its break scancode arrives. This
    // prevents typematic repeats from activating the next recovery screen.
    static bool enterPressed = false;
    if (code == 0x1C) {
        if (released) {
            enterPressed = false;
            return { KeyEventType::None, 0 };
        }
        if (enterPressed)
            return { KeyEventType::None, 0 };
        enterPressed = true;
        return { KeyEventType::Character, '\\n' };
    }

    if (released)
        return { KeyEventType::None, 0 };

    const char character = decodeScancode(code);
    if (!character)
        return { KeyEventType::None, 0 };

    return { KeyEventType::Character, character };
}

char Drivers::Keyboard::readCleanKbInput() {
    const KeyEvent event = readEvent();
    return event.type == KeyEventType::Character ? event.character : 0;
}
