#include "drivers/__init__.hpp"
#include "programs/bash.hpp"
#include "api/pmm.hpp"
#include "memory/vmm.hpp"
#include "memory/heap.hpp"
#include "filesystem/VFS.hpp"
#include <stdint.h>

namespace {
    constexpr uint32_t MULTIBOOT_BOOTLOADER_MAGIC = 0x2BADB002u;
}

extern "C" void kernel_entry(uint32_t magic, uint32_t multibootAddress) {
    Drivers::IDT::initialize();
    Terminal::write("IDT initialized.\n");

    Drivers::IRQ::initialize();
    Terminal::write("PIC remapped; IRQs masked until registered.\n");

    Drivers::Keyboard::initialize();

    if (Drivers::ACPI::initialize())
        Terminal::write("ACPI: initialized.\n");
    else
        Terminal::write("ACPI: tables or S5 sleep state unavailable.\n");

    if (magic != MULTIBOOT_BOOTLOADER_MAGIC) {
        Terminal::write("ERROR: invalid Multiboot boot magic.\n");
        for (;;) asm volatile("cli; hlt");
    }

    Terminal::write("Initializing physical memory manager...\n");
    if (!PMM::initialize(multibootAddress)) {
        Terminal::write("ERROR: PMM could not read the Multiboot memory map.\n");
        for (;;) asm volatile("cli; hlt");
    }

    Terminal::write("PMM initialized. Free 4 KiB pages: ");
    Terminal::write(static_cast<int>(PMM::getFreePageCount()));
    Terminal::write("\n");

    Terminal::write("Initializing paging (identity map: 128 MiB)...\n");
    if (!VMM::initialize()) {
        Terminal::write("ERROR: paging initialization failed.\n");
        for (;;) asm volatile("cli; hlt");
    }

    Terminal::write("Paging enabled.\n");

    Terminal::write("Initializing kernel heap...\n");
    if (!Heap::initialize()) {
        Terminal::write("ERROR: kernel heap initialization failed.\n");
        for (;;) asm volatile("cli; hlt");
    }

    Terminal::write("Kernel heap initialized.\n");
    Terminal::write("Initializing VFS and DevFS...\n");
    if (!VFS::initialize()) {
        Terminal::write("ERROR: VFS/DevFS initialization failed.\n");
        for (;;) asm volatile("cli; hlt");
    }
    Terminal::write("VFS initialized; /dev/ide0n1 registered.\n");
    Terminal::write("Initalizing /etc VFS\n");


    Terminal::write("ShawnOS CLI starting...\n");
    bashvga_entry();
}
