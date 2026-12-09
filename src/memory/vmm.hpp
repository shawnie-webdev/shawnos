#pragma once

#include <stdint.h>

namespace VMM {
    constexpr uint32_t PAGE_SIZE = 4096;
    constexpr uint32_t IDENTITY_MAP_LIMIT = 128u * 1024u * 1024u;

    constexpr uint32_t PAGE_PRESENT = 0x001u;
    constexpr uint32_t PAGE_WRITABLE = 0x002u;
    constexpr uint32_t PAGE_USER = 0x004u;

    // Installs page tables identity-mapping 0..128 MiB and enables paging.
    bool initialize();

    // Maps one aligned physical page at one aligned virtual address.
    bool mapPage(uint32_t virtualAddress, uint32_t physicalAddress,
                 uint32_t flags = PAGE_WRITABLE);

    // Removes a virtual mapping. Physical memory is not freed automatically.
    bool unmapPage(uint32_t virtualAddress);

    // Returns false when the virtual address is not currently mapped.
    bool translate(uint32_t virtualAddress, uint32_t* physicalAddress);
}
