#include "drivers/keyboard.hpp"
#include "drivers/Terminal.hpp"

extern "C" void kernel_entry() {
    Terminal::write("Press a key:\n");

    while (true) {
        if (Drivers::Keyboard::available()) {
            uint8_t scancode =
                Drivers::Keyboard::readScancode();

            Terminal::write((int)scancode);
            Terminal::write("\n");
        }
    }
}