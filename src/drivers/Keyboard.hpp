#pragma once
#include <stdint.h>

enum class KeyEventType : uint8_t {
    None,
    Character,
    ArrowUp,
    ArrowDown,
    ArrowLeft,
    ArrowRight
};

struct KeyEvent {
    KeyEventType type;
    char character;
};

namespace Drivers {
    class Keyboard {
    public:
        static void initialize();
        static bool available();
        static uint8_t readScancode();
        static char readCleanKbInput();
        static KeyEvent readEvent();
    };
}