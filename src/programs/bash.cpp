#include "bash.hpp"
#include "../drivers/__init__.hpp"

extern "C" void bashvga_entry() {
    Terminal::write("bashvga");
}
