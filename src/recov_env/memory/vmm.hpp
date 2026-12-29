#pragma once

#include <stdint.h>

namespace VMM {
    constexpr uint32_t PAGE_SIZE = 4096;
    constexpr uint32_t IDENTITY_MAP_LIMIT = 128u * 1024u * 1024u;

    constexpr uint32_t PAGE_PRESENT  = 0x001u;
    constexpr uint32_t PAGE_WRITABLE = 0x002u;
    constexpr uint32_t PAGE_USER     = 0x004u;
    constexpr uint32_t PAGE_WRITE_THROUGH = 0x008u;
    constexpr uint32_t PAGE_CACHE_DISABLE = 0x010u;

    // Builds a 32-bit, non-PAE page directory, identity maps the first 128 MiB,
    // loads CR3, and enables CR0.PG + CR0.WP. Call after PMM::initialize().
    bool initialize();

    // Maps one aligned physical page at one aligned virtual address.
    // Creates a page table on demand. Returns false if already mapped or
    // allocation/validation fails. Physical pages may be anywhere in 32-bit space.
    bool mapPage(uint32_t virtualAddress, uint32_t physicalAddress,
                 uint32_t flags = PAGE_WRITABLE);

    // Maps/unmaps a page-aligned range. length must be non-zero and page-aligned.
    // mapRange rolls back mappings it created if a later page fails.
    bool mapRange(uint32_t virtualAddress, uint32_t physicalAddress,
                  uint32_t length, uint32_t flags = PAGE_WRITABLE);
    bool unmapRange(uint32_t virtualAddress, uint32_t length);

    // Removes a mapping but does not release the physical frame.
    bool unmapPage(uint32_t virtualAddress);

    // Changes the flags on an existing mapping (PAGE_PRESENT is retained).
    bool protectPage(uint32_t virtualAddress, uint32_t flags);

    // Resolves a virtual address, including its offset within the page.
    bool translate(uint32_t virtualAddress, uint32_t* physicalAddress);
    bool isMapped(uint32_t virtualAddress);
}
