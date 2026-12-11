#include "drivers/__init__.hpp"
#include "programs/bash.hpp"
#include "api/pmm.hpp"
#include "memory/vmm.hpp"
#include "memory/heap.hpp"
#include "filesystem/VFS.hpp"
#include "boot/Multiboot2.hpp"
#include <stdint.h>

namespace {
[[noreturn]] void haltKernel() {
    for (;;)
        asm volatile("cli; hlt");
}
}

extern "C" void kernel_entry(uint32_t magic, uint32_t multibootAddress) {
    // Bring up interrupt and input infrastructure before graphics.
    Drivers::IDT::initialize();
    Drivers::IRQ::initialize();
    Drivers::Keyboard::initialize();
    const bool acpiReady = Drivers::ACPI::initialize();

    // Parse Multiboot2 before the PMM/VMM setup.
    if (!ShawnOS::Boot::initialize(magic, multibootAddress))
        haltKernel();

    if (!PMM::initialize(multibootAddress))
        haltKernel();

    if (!VMM::initialize())
        haltKernel();

    if (!ShawnOS::Boot::mapFramebuffer())
        haltKernel();

    // The terminal must not write to the framebuffer until it is mapped
    // and the pixel format has been validated.
    if (!DisplayHDMI::initialize())
        haltKernel();

    Terminal::clear();
    Terminal::write("ShawnOS framebuffer console initialized.\n");
    Terminal::write("Display: ");
    Terminal::write(static_cast<int>(DisplayHDMI::getWidth()));
    Terminal::write("x");
    Terminal::write(static_cast<int>(DisplayHDMI::getHeight()));
    Terminal::write(" ");
    Terminal::write(static_cast<int>(DisplayHDMI::getBitsPerPixel()));
    Terminal::write("bpp\n");

    Terminal::write("IDT initialized.\n");
    Terminal::write("PIC remapped; IRQs masked until registered.\n");
    Terminal::write(acpiReady
        ? "ACPI: initialized.\n"
        : "ACPI: tables or S5 sleep state unavailable.\n");

    Terminal::write("Physical memory manager initialized. Free 4 KiB pages: ");
    Terminal::write(static_cast<int>(PMM::getFreePageCount()));
    Terminal::write("\nPaging enabled.\n");

    Terminal::write("Framebuffer mapped; initializing kernel heap...\n");
    if (!Heap::initialize()) {
        Terminal::write("ERROR: kernel heap initialization failed.\n");
        haltKernel();
    }

    Terminal::write("Kernel heap initialized.\n");
    Terminal::write("Initializing VFS, DevFS, and EtcFS...\n");
    if (!VFS::initialize()) {
        Terminal::write("ERROR: VFS initialization failed.\n");
        haltKernel();
    }

    Terminal::write("VFS initialized; /dev and /etc registered.\n");
    Terminal::write("ShawnOS CLI starting...\n");
    bash_entry();
}
