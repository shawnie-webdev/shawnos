#pragma once

#include <stdint.h>

namespace PMM {
    constexpr uint32_t PAGE_SIZE = 4096;
    constexpr uint32_t MAX_MANAGED_MEMORY = 128u * 1024u * 1024u;
    constexpr uint32_t MAX_PAGES = MAX_MANAGED_MEMORY / PAGE_SIZE;

    // Initializes the allocator from the Multiboot2 memory-map tag.
    // Must be called before paging is enabled.
    bool initialize(uint32_t multiboot2InfoAddress);

    // Returns a physical page address, or 0 if no page is available.
    uint32_t allocatePage();

    // Releases a page previously returned by allocatePage().
    void freePage(uint32_t physicalAddress);

    uint32_t getFreePageCount();
    uint32_t getManagedPageCount();
}
