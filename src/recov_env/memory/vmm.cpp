#include "vmm.hpp"
#include "../api/pmm.hpp"

namespace {
    constexpr uint32_t PAGE_ENTRIES = 1024;
    constexpr uint32_t STATIC_TABLE_COUNT =
        VMM::IDENTITY_MAP_LIMIT / (VMM::PAGE_SIZE * PAGE_ENTRIES);
    constexpr uint32_t ADDRESS_MASK = 0xFFFFF000u;
    constexpr uint32_t FLAGS_MASK = 0x00000FFFu;

    // These structures live in the kernel image and are identity-mapped.
    alignas(4096) uint32_t pageDirectory[PAGE_ENTRIES];
    alignas(4096) uint32_t identityPageTables[STATIC_TABLE_COUNT][PAGE_ENTRIES];

    bool pagingInitialized = false;

    inline void invalidatePage(uint32_t address) {
        asm volatile("invlpg (%0)" : : "r"(address) : "memory");
    }

    inline void loadPageDirectory(uint32_t address) {
        asm volatile("mov %0, %%cr3" : : "r"(address) : "memory");
    }

    inline void enablePaging() {
        uint32_t cr0;
        asm volatile("mov %%cr0, %0" : "=r"(cr0));
        cr0 |= 0x80000000u; // CR0.PG
        cr0 |= 0x00010000u; // CR0.WP
        asm volatile("mov %0, %%cr0" : : "r"(cr0) : "memory");
    }

    inline uint32_t directoryIndex(uint32_t address) {
        return address >> 22;
    }

    inline uint32_t tableIndex(uint32_t address) {
        return (address >> 12) & 0x3FFu;
    }

    // All PMM frames are below 128 MiB and therefore identity-mapped.
    // This lets the kernel edit page tables without a temporary mapping window.
    uint32_t* getPageTable(uint32_t directoryEntry) {
        const uint32_t physical = directoryEntry & ADDRESS_MASK;
        if (physical >= VMM::IDENTITY_MAP_LIMIT)
            return nullptr;
        return reinterpret_cast<uint32_t*>(physical);
    }

    uint32_t* getOrCreatePageTable(uint32_t index, uint32_t flags) {
        uint32_t entry = pageDirectory[index];

        if ((entry & VMM::PAGE_PRESENT) != 0) {
            uint32_t* table = getPageTable(entry);
            if (table == nullptr)
                return nullptr;

            if ((flags & VMM::PAGE_USER) != 0)
                pageDirectory[index] |= VMM::PAGE_USER;
            if ((flags & VMM::PAGE_WRITABLE) != 0)
                pageDirectory[index] |= VMM::PAGE_WRITABLE;
            return table;
        }

        const uint32_t frame = PMM::allocatePage();
        if (frame == 0 || frame >= VMM::IDENTITY_MAP_LIMIT) {
            if (frame != 0)
                PMM::freePage(frame);
            return nullptr;
        }

        auto* table = reinterpret_cast<uint32_t*>(frame);
        for (uint32_t i = 0; i < PAGE_ENTRIES; ++i)
            table[i] = 0;

        pageDirectory[index] = frame | VMM::PAGE_PRESENT |
            VMM::PAGE_WRITABLE |
            (flags & VMM::PAGE_USER);
        return table;
    }
}

namespace VMM {
    bool initialize() {
        if (pagingInitialized)
            return false;

        for (uint32_t i = 0; i < PAGE_ENTRIES; ++i)
            pageDirectory[i] = 0;

        for (uint32_t table = 0; table < STATIC_TABLE_COUNT; ++table) {
            for (uint32_t page = 0; page < PAGE_ENTRIES; ++page) {
                const uint32_t physical =
                    (table * PAGE_ENTRIES + page) * PAGE_SIZE;
                identityPageTables[table][page] =
                    physical | PAGE_PRESENT | PAGE_WRITABLE;
            }

            const uint32_t tableAddress =
                reinterpret_cast<uint32_t>(&identityPageTables[table][0]);

            pageDirectory[table] =
                tableAddress | PAGE_PRESENT | PAGE_WRITABLE;
        }

        const uint32_t directoryAddress =
            reinterpret_cast<uint32_t>(&pageDirectory[0]);

        loadPageDirectory(directoryAddress);
        enablePaging();
        pagingInitialized = true;
        return true;
    }

    bool mapPage(uint32_t virtualAddress, uint32_t physicalAddress,
                 uint32_t flags) {
        if (!pagingInitialized ||
            (virtualAddress & (PAGE_SIZE - 1u)) != 0 ||
            (physicalAddress & (PAGE_SIZE - 1u)) != 0) {
            return false;
        }

        const uint32_t pdIndex = directoryIndex(virtualAddress);
        const uint32_t ptIndex = tableIndex(virtualAddress);
        uint32_t* table = getOrCreatePageTable(pdIndex, flags);
        if (table == nullptr || (table[ptIndex] & PAGE_PRESENT) != 0)
            return false;

        table[ptIndex] = (physicalAddress & ADDRESS_MASK) |
            (flags & FLAGS_MASK) | PAGE_PRESENT;
        invalidatePage(virtualAddress);
        return true;
    }

    bool mapRange(uint32_t virtualAddress, uint32_t physicalAddress,
                  uint32_t length, uint32_t flags) {
        if (length == 0 ||
            (virtualAddress & (PAGE_SIZE - 1u)) != 0 ||
            (physicalAddress & (PAGE_SIZE - 1u)) != 0 ||
            (length & (PAGE_SIZE - 1u)) != 0 ||
            virtualAddress > 0xFFFFFFFFu - (length - 1u) ||
            physicalAddress > 0xFFFFFFFFu - (length - 1u)) {
            return false;
        }

        uint32_t mapped = 0;
        while (mapped < length) {
            if (!mapPage(virtualAddress + mapped,
                         physicalAddress + mapped, flags)) {
                // Undo only mappings created by this call.
                while (mapped != 0) {
                    mapped -= PAGE_SIZE;
                    unmapPage(virtualAddress + mapped);
                }
                return false;
            }
            mapped += PAGE_SIZE;
        }
        return true;
    }

    bool unmapPage(uint32_t virtualAddress) {
        if (!pagingInitialized ||
            (virtualAddress & (PAGE_SIZE - 1u)) != 0) {
            return false;
        }

        const uint32_t pdIndex = directoryIndex(virtualAddress);
        const uint32_t ptIndex = tableIndex(virtualAddress);
        const uint32_t directoryEntry = pageDirectory[pdIndex];

        if ((directoryEntry & PAGE_PRESENT) == 0)
            return false;

        uint32_t* table = getPageTable(directoryEntry);
        if (table == nullptr || (table[ptIndex] & PAGE_PRESENT) == 0)
            return false;

        table[ptIndex] = 0;
        invalidatePage(virtualAddress);

        // Reclaim dynamically allocated page tables once their last mapping
        // disappears. The first 32 tables are permanent identity-map tables.
        if (pdIndex >= STATIC_TABLE_COUNT) {
            bool empty = true;
            for (uint32_t i = 0; i < PAGE_ENTRIES; ++i) {
                if ((table[i] & PAGE_PRESENT) != 0) {
                    empty = false;
                    break;
                }
            }

            if (empty) {
                const uint32_t tableFrame = directoryEntry & ADDRESS_MASK;
                pageDirectory[pdIndex] = 0;
                asm volatile("mov %%cr3, %%eax; mov %%eax, %%cr3"
                             : : : "eax", "memory");
                PMM::freePage(tableFrame);
            }
        }
        return true;
    }

    bool unmapRange(uint32_t virtualAddress, uint32_t length) {
        if (length == 0 ||
            (virtualAddress & (PAGE_SIZE - 1u)) != 0 ||
            (length & (PAGE_SIZE - 1u)) != 0 ||
            virtualAddress > 0xFFFFFFFFu - (length - 1u)) {
            return false;
        }

        bool allUnmapped = true;
        for (uint32_t offset = 0; offset < length; offset += PAGE_SIZE) {
            if (!unmapPage(virtualAddress + offset))
                allUnmapped = false;
        }
        return allUnmapped;
    }

    bool protectPage(uint32_t virtualAddress, uint32_t flags) {
        if (!pagingInitialized ||
            (virtualAddress & (PAGE_SIZE - 1u)) != 0)
            return false;

        const uint32_t pdIndex = directoryIndex(virtualAddress);
        const uint32_t ptIndex = tableIndex(virtualAddress);
        const uint32_t directoryEntry = pageDirectory[pdIndex];
        if ((directoryEntry & PAGE_PRESENT) == 0)
            return false;

        uint32_t* table = getPageTable(directoryEntry);
        if (table == nullptr || (table[ptIndex] & PAGE_PRESENT) == 0)
            return false;

        // User permission must be enabled at both directory and table levels.
        if ((flags & PAGE_USER) != 0)
            pageDirectory[pdIndex] |= PAGE_USER;
        table[ptIndex] = (table[ptIndex] & ADDRESS_MASK) |
            (flags & FLAGS_MASK) | PAGE_PRESENT;
        invalidatePage(virtualAddress);
        return true;
    }

    bool translate(uint32_t virtualAddress, uint32_t* physicalAddress) {
        if (!pagingInitialized || physicalAddress == nullptr)
            return false;

        const uint32_t directoryEntry =
            pageDirectory[directoryIndex(virtualAddress)];
        if ((directoryEntry & PAGE_PRESENT) == 0)
            return false;

        uint32_t* table = getPageTable(directoryEntry);
        if (table == nullptr)
            return false;

        const uint32_t entry = table[tableIndex(virtualAddress)];
        if ((entry & PAGE_PRESENT) == 0)
            return false;

        *physicalAddress =
            (entry & ADDRESS_MASK) | (virtualAddress & (PAGE_SIZE - 1u));
        return true;
    }

    bool isMapped(uint32_t virtualAddress) {
        uint32_t ignored;
        return translate(virtualAddress, &ignored);
    }
}
