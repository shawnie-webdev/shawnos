#include "drivers/__init__.hpp"

extern "C" void kernel_entry() {
    Drivers::Keyboard::initialize();

    Terminal::write("ShawnOS keyboard test\n");
    Terminal::write("Press a key (raw PS/2 scancodes):\n");

    while (true) {
        if (Drivers::Keyboard::available()) {
            const uint8_t scancode =
                Drivers::Keyboard::readScancode();

            Terminal::write(static_cast<int>(scancode));
            Terminal::write("\n");
        }
    }
}
