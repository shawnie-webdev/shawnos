#include "drivers/__init__.hpp"
#include "programs/bash.hpp"

extern "C" void kernel_entry() {
    Drivers::IDT::initialize();
    Terminal::write("IDT initialized.\n");

    Drivers::IRQ::initialize();
    Terminal::write("PIC remapped; IRQs masked until registered.\n");

    Drivers::Keyboard::initialize();

    if (Drivers::ACPI::initialize())
        Terminal::write("ACPI: initialized.\n");
    else
        Terminal::write("ACPI: tables or S5 sleep state unavailable.\n");

    Terminal::write("ShawnOS CLI starting...\n");
    bashvga_entry();
}
