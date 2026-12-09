#include "pmm.hpp"

namespace {
    constexpr uint32_t PAGE_SIZE = PMM::PAGE_SIZE;
    constexpr uint32_t MAX_PAGES = PMM::MAX_PAGES;
    constexpr uint32_t BITMAP_WORDS = (MAX_PAGES + 31u) / 32u;

    struct __attribute__((packed)) MultibootInfo {
        uint32_t flags;
        uint32_t memLower;
        uint32_t memUpper;
        uint32_t bootDevice;
        uint32_t commandLine;
        uint32_t modulesCount;
        uint32_t modulesAddress;
        uint8_t symbols[16];
        uint32_t mmapLength;
        uint32_t mmapAddress;
    };

    struct __attribute__((packed)) MultibootMemoryMapEntry {
        uint32_t size;
        uint64_t baseAddress;
        uint64_t length;
        uint32_t type;
    };

    struct __attribute__((packed)) MultibootModule {
        uint32_t start;
        uint32_t end;
        uint32_t string;
        uint32_t reserved;
    };

    // A page is allocatable only when usable=1, used=0, reserved=0.
    uint32_t usableBitmap[BITMAP_WORDS];
    uint32_t usedBitmap[BITMAP_WORDS];
    uint32_t reservedBitmap[BITMAP_WORDS];

    uint32_t freePages = 0;
    uint32_t nextHint = 256; // Keep the first MiB unavailable.
    uint32_t managedPages = 0;

    extern "C" uint8_t _kernel_start;
    extern "C" uint8_t _kernel_end;

    bool bitGet(const uint32_t* bitmap, uint32_t index) {
        return (bitmap[index / 32u] & (1u << (index % 32u))) != 0;
    }

    void bitSet(uint32_t* bitmap, uint32_t index) {
        bitmap[index / 32u] |= 1u << (index % 32u);
    }

    void bitClear(uint32_t* bitmap, uint32_t index) {
        bitmap[index / 32u] &= ~(1u << (index % 32u));
    }

    void markUsable(uint64_t start, uint64_t length) {
        if (length == 0 || start >= PMM::MAX_MANAGED_MEMORY)
            return;

        uint64_t end = start + length;
        if (end < start)
            end = PMM::MAX_MANAGED_MEMORY;
        if (end > PMM::MAX_MANAGED_MEMORY)
            end = PMM::MAX_MANAGED_MEMORY;

        uint32_t first = static_cast<uint32_t>(
            (start + PAGE_SIZE - 1u) / PAGE_SIZE);
        uint32_t last = static_cast<uint32_t>(end / PAGE_SIZE);

        if (last > MAX_PAGES)
            last = MAX_PAGES;

        for (uint32_t page = first; page < last; ++page) {
            if (!bitGet(usableBitmap, page))
                ++managedPages;
            bitSet(usableBitmap, page);
            if (bitGet(usedBitmap, page)) {
                bitClear(usedBitmap, page);
                ++freePages;
            }
        }
    }

    void reserveRange(uint64_t start, uint64_t end) {
        if (end <= start || start >= PMM::MAX_MANAGED_MEMORY)
            return;

        if (end > PMM::MAX_MANAGED_MEMORY)
            end = PMM::MAX_MANAGED_MEMORY;

        uint32_t first = static_cast<uint32_t>(start / PAGE_SIZE);
        uint32_t last = static_cast<uint32_t>(
            (end + PAGE_SIZE - 1u) / PAGE_SIZE);

        if (last > MAX_PAGES)
            last = MAX_PAGES;

        for (uint32_t page = first; page < last; ++page) {
            if (bitGet(usableBitmap, page) &&
                !bitGet(usedBitmap, page) && freePages > 0) {
                --freePages;
            }

            bitSet(usedBitmap, page);
            bitSet(reservedBitmap, page);
        }
    }
}

namespace PMM {
    bool initialize(uint32_t multibootInfoAddress) {
        for (uint32_t i = 0; i < BITMAP_WORDS; ++i) {
            usableBitmap[i] = 0;
            usedBitmap[i] = 0xFFFFFFFFu;
            reservedBitmap[i] = 0;
        }

        freePages = 0;
        managedPages = 0;
        nextHint = 256;

        if (multibootInfoAddress == 0)
            return false;

        const auto* info =
            reinterpret_cast<const MultibootInfo*>(multibootInfoAddress);

        // Multiboot info flag bit 6 means mmap_length/mmap_addr are valid.
        if ((info->flags & (1u << 6)) == 0 ||
            info->mmapAddress == 0 || info->mmapLength < 24u) {
            return false;
        }

        const uint32_t mmapStart = info->mmapAddress;
        if (info->mmapLength > 0xFFFFFFFFu - mmapStart)
            return false;

        const uint32_t mmapEnd = mmapStart + info->mmapLength;
        uint32_t cursor = mmapStart;

        while (cursor < mmapEnd) {
            if (mmapEnd - cursor < sizeof(uint32_t))
                return false;

            const auto* entry =
                reinterpret_cast<const MultibootMemoryMapEntry*>(cursor);

            if (entry->size < 20u)
                return false;

            const uint32_t entryBytes = entry->size + sizeof(uint32_t);
            if (entryBytes < entry->size || entryBytes > mmapEnd - cursor)
                return false;

            if (entry->type == 1u)
                markUsable(entry->baseAddress, entry->length);

            cursor += entryBytes;
        }

        // Keep low memory, the kernel image, and bootloader data unavailable.
        reserveRange(0, 0x00100000u);
        reserveRange(
            reinterpret_cast<uint32_t>(&_kernel_start),
            reinterpret_cast<uint32_t>(&_kernel_end));

        reserveRange(
            multibootInfoAddress,
            static_cast<uint64_t>(multibootInfoAddress) + sizeof(MultibootInfo));

        reserveRange(mmapStart, mmapEnd);

        // Reserve module descriptors and module payloads, if present.
        if (info->modulesCount != 0 && info->modulesAddress != 0 &&
            info->modulesCount <= 1024u) {
            const uint64_t modulesBytes =
                static_cast<uint64_t>(info->modulesCount) *
                sizeof(MultibootModule);

            reserveRange(
                info->modulesAddress,
                static_cast<uint64_t>(info->modulesAddress) + modulesBytes);

            const auto* modules =
                reinterpret_cast<const MultibootModule*>(info->modulesAddress);

            for (uint32_t i = 0; i < info->modulesCount; ++i) {
                if (modules[i].end > modules[i].start)
                    reserveRange(modules[i].start, modules[i].end);
            }
        }

        return true;
    }

    uint32_t allocatePage() {
        if (freePages == 0)
            return 0;

        for (uint32_t scanned = 0; scanned < MAX_PAGES; ++scanned) {
            const uint32_t page = (nextHint + scanned) % MAX_PAGES;

            if (bitGet(usableBitmap, page) &&
                !bitGet(usedBitmap, page) &&
                !bitGet(reservedBitmap, page)) {
                bitSet(usedBitmap, page);
                --freePages;
                nextHint = (page + 1u) % MAX_PAGES;
                return page * PAGE_SIZE;
            }
        }

        freePages = 0;
        return 0;
    }

    void freePage(uint32_t physicalAddress) {
        if ((physicalAddress & (PAGE_SIZE - 1u)) != 0 ||
            physicalAddress >= MAX_MANAGED_MEMORY) {
            return;
        }

        const uint32_t page = physicalAddress / PAGE_SIZE;

        if (!bitGet(usableBitmap, page) ||
            bitGet(reservedBitmap, page) ||
            !bitGet(usedBitmap, page)) {
            return;
        }

        bitClear(usedBitmap, page);
        ++freePages;

        if (page < nextHint)
            nextHint = page;
    }

    uint32_t getFreePageCount() {
        return freePages;
    }

    uint32_t getManagedPageCount() {
        return managedPages;
    }
}
