#include "drivers/__init__.hpp"
#include "programs/bash.hpp"

extern "C" void kernel_entry() {
    Drivers::Keyboard::initialize();

    Terminal::write("ShawnOS CLI starting...\n");
    bashvga_entry();
}
