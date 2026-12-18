#pragma once
#include <stdint.h>

enum class SpecialKey;

namespace Drivers {
    class Keyboard {
    public:
        static void initialize();
        static bool available();
        static uint8_t readScancode();
        static char readCleanKbInput();
        static SpecialKey readArrowInput();
    };
}