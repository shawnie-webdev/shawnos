#include "vmm.hpp"

namespace {
    constexpr uint32_t PAGE_ENTRIES = 1024;
    constexpr uint32_t TABLE_COUNT =
        VMM::IDENTITY_MAP_LIMIT / (VMM::PAGE_SIZE * PAGE_ENTRIES);

    alignas(4096) uint32_t pageDirectory[PAGE_ENTRIES];
    alignas(4096) uint32_t pageTables[TABLE_COUNT][PAGE_ENTRIES];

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
        cr0 |= 0x00010000u; // CR0.WP: honor read-only pages in ring 0.
        asm volatile("mov %0, %%cr0" : : "r"(cr0) : "memory");
    }
}

namespace VMM {
    bool initialize() {
        for (uint32_t i = 0; i < PAGE_ENTRIES; ++i)
            pageDirectory[i] = 0;

        for (uint32_t table = 0; table < TABLE_COUNT; ++table) {
            for (uint32_t page = 0; page < PAGE_ENTRIES; ++page) {
                const uint32_t physical =
                    (table * PAGE_ENTRIES + page) * PAGE_SIZE;
                pageTables[table][page] =
                    physical | PAGE_PRESENT | PAGE_WRITABLE;
            }

            const uint32_t tableAddress =
                reinterpret_cast<uint32_t>(&pageTables[table][0]);

            pageDirectory[table] =
                tableAddress | PAGE_PRESENT | PAGE_WRITABLE;
        }

        const uint32_t directoryAddress =
            reinterpret_cast<uint32_t>(&pageDirectory[0]);

        loadPageDirectory(directoryAddress);
        enablePaging();
        return true;
    }

    bool mapPage(uint32_t virtualAddress, uint32_t physicalAddress,
                 uint32_t flags) {
        if ((virtualAddress & (PAGE_SIZE - 1u)) != 0 ||
            (physicalAddress & (PAGE_SIZE - 1u)) != 0 ||
            virtualAddress >= IDENTITY_MAP_LIMIT) {
            return false;
        }

        const uint32_t directoryIndex = virtualAddress >> 22;
        const uint32_t tableIndex =
            (virtualAddress >> 12) & 0x3FFu;

        if (directoryIndex >= TABLE_COUNT ||
            (pageDirectory[directoryIndex] & PAGE_PRESENT) == 0) {
            return false;
        }

        if ((flags & PAGE_USER) != 0)
            pageDirectory[directoryIndex] |= PAGE_USER;

        pageTables[directoryIndex][tableIndex] =
            (physicalAddress & 0xFFFFF000u) |
            (flags & 0xFFFu) | PAGE_PRESENT;

        invalidatePage(virtualAddress);
        return true;
    }

    bool unmapPage(uint32_t virtualAddress) {
        if ((virtualAddress & (PAGE_SIZE - 1u)) != 0 ||
            virtualAddress >= IDENTITY_MAP_LIMIT) {
            return false;
        }

        const uint32_t directoryIndex = virtualAddress >> 22;
        const uint32_t tableIndex =
            (virtualAddress >> 12) & 0x3FFu;

        if ((pageDirectory[directoryIndex] & PAGE_PRESENT) == 0)
            return false;

        pageTables[directoryIndex][tableIndex] = 0;
        invalidatePage(virtualAddress);
        return true;
    }

    bool translate(uint32_t virtualAddress, uint32_t* physicalAddress) {
        if (physicalAddress == nullptr ||
            virtualAddress >= IDENTITY_MAP_LIMIT) {
            return false;
        }

        const uint32_t directoryIndex = virtualAddress >> 22;
        const uint32_t tableIndex =
            (virtualAddress >> 12) & 0x3FFu;

        if ((pageDirectory[directoryIndex] & PAGE_PRESENT) == 0)
            return false;

        const uint32_t entry = pageTables[directoryIndex][tableIndex];
        if ((entry & PAGE_PRESENT) == 0)
            return false;

        *physicalAddress =
            (entry & 0xFFFFF000u) | (virtualAddress & 0xFFFu);
        return true;
    }
}
