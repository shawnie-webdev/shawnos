#include "drivers/Terminal.hpp"

extern "C" void kernel_entry() {
    Terminal::setCursor(0, 0);
    Terminal::write("Hello World!");
}
