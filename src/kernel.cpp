#include "drivers/__init__.hpp"
#include "programs/bash.hpp"
#include <stdint.h>
#include "api/pmm.hpp"

struct MultibootInfo {
    uint32_t flags;
    uint32_t mem_lower;
    uint32_t mem_upper;
    uint32_t boot_device;
    uint32_t cmdline;
    uint32_t mods_count;
    uint32_t mods_addr;
    uint8_t syms[16];
    uint32_t mmap_length;
    uint32_t mmap_addr;
};

struct MultibootMemoryMapEntry {
    uint32_t size;
    uint64_t baseAddress;
    uint64_t length;
    uint32_t type;
};

void printMemoryMap(uint32_t multibootAddress) {
    auto* info = reinterpret_cast<MultibootInfo*>(multibootAddress);

    // Bit 6 indicates that the memory map is available.
    if (!(info->flags & (1 << 6))) {
        Terminal::write("Memory map unavailable.\n");
        return;
    }

    uint32_t address = info->mmap_addr;
    uint32_t end = address + info->mmap_length;

    while (address < end) {
        auto* entry =
            reinterpret_cast<MultibootMemoryMapEntry*>(address);

        if (entry->type == 1) {
            Terminal::write("Available RAM region found.\n");
        }

        address += entry->size + sizeof(uint32_t);
    }
}

extern "C" void kernel_entry(uint32_t multibootAddress) {
    Drivers::IDT::initialize();
    Terminal::write("IDT initialized.\n");

    Drivers::IRQ::initialize();
    Terminal::write("PIC remapped; IRQs masked until registered.\n");

    Drivers::Keyboard::initialize();

    if (Drivers::ACPI::initialize())
        Terminal::write("ACPI: initialized.\n");
    else
        Terminal::write("ACPI: tables or S5 sleep state unavailable.\n");

    printMemoryMap(multibootAddress);
    Terminal::write("Loading memory map to PMM.\n");
    PMM::initialize(multibootAddress);

    Terminal::write("ShawnOS CLI starting...\n");
    bashvga_entry();
}