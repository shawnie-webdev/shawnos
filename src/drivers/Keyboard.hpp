#pragma once
#include <stdint.h>

namespace Drivers {
    class Keyboard {
    public:
        static void initialize();
        static bool available();
        static uint8_t readScancode();
        static char readCleanKbInput();
    };
}