#include "pmm.hpp"

extern "C" uint8_t _kernel_start;
extern "C" uint8_t _kernel_end;

namespace {
    constexpr uint32_t PAGE_SIZE = PMM::PAGE_SIZE;
    constexpr uint32_t MAX_PAGES = PMM::MAX_PAGES;
    constexpr uint32_t BITMAP_WORDS = (MAX_PAGES + 31u) / 32u;

    struct __attribute__((packed)) Multiboot2Info {
        uint32_t totalSize;
        uint32_t reserved;
    };

    struct __attribute__((packed)) Multiboot2Tag {
        uint32_t type;
        uint32_t size;
    };

    struct __attribute__((packed)) Multiboot2MemoryMapTag {
        Multiboot2Tag tag;
        uint32_t entrySize;
        uint32_t entryVersion;
    };

    struct __attribute__((packed)) Multiboot2MemoryMapEntry {
        uint64_t baseAddress;
        uint64_t length;
        uint32_t type;
        uint32_t reserved;
    };

    struct __attribute__((packed)) Multiboot2ModuleTag {
        Multiboot2Tag tag;
        uint32_t start;
        uint32_t end;
    };

    // A page is allocatable only when usable=1, used=0, reserved=0.
    uint32_t usableBitmap[BITMAP_WORDS];
    uint32_t usedBitmap[BITMAP_WORDS];
    uint32_t reservedBitmap[BITMAP_WORDS];

    uint32_t freePages = 0;
    uint32_t nextHint = 256; // Keep the first MiB unavailable.
    uint32_t managedPages = 0;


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
            if (bitGet(usedBitmap, page) &&
                !bitGet(reservedBitmap, page)) {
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
            reinterpret_cast<const Multiboot2Info*>(multibootInfoAddress);
        if (info->totalSize < 16u ||
            info->totalSize > 16u * 1024u * 1024u ||
            multibootInfoAddress > 0xFFFFFFFFu - info->totalSize)
            return false;

        const uint32_t infoEnd = multibootInfoAddress + info->totalSize;
        uint32_t cursor = multibootInfoAddress + sizeof(Multiboot2Info);
        bool foundMemoryMap = false;
        uint32_t moduleCount = 0;

        while (cursor <= infoEnd && infoEnd - cursor >= sizeof(Multiboot2Tag)) {
            const auto* tag = reinterpret_cast<const Multiboot2Tag*>(cursor);
            if (tag->size < sizeof(Multiboot2Tag) ||
                tag->size > infoEnd - cursor)
                return false;

            if (tag->type == 0)
                break;

            if (tag->type == 6) {
                if (tag->size < sizeof(Multiboot2MemoryMapTag))
                    return false;
                const auto* mmap =
                    reinterpret_cast<const Multiboot2MemoryMapTag*>(tag);
                if (mmap->entrySize < sizeof(Multiboot2MemoryMapEntry) ||
                    mmap->entrySize == 0)
                    return false;

                uint32_t entryOffset = sizeof(Multiboot2MemoryMapTag);
                while (entryOffset <= tag->size &&
                       tag->size - entryOffset >= mmap->entrySize) {
                    const auto* entry =
                        reinterpret_cast<const Multiboot2MemoryMapEntry*>(
                            cursor + entryOffset);
                    if (entry->type == 1u)
                        markUsable(entry->baseAddress, entry->length);
                    entryOffset += mmap->entrySize;
                }
                foundMemoryMap = true;
            } else if (tag->type == 3) {
                if (tag->size < sizeof(Multiboot2ModuleTag))
                    return false;
                const auto* module =
                    reinterpret_cast<const Multiboot2ModuleTag*>(tag);
                if (module->end > module->start)
                    reserveRange(module->start, module->end);
                ++moduleCount;
            } else if (tag->type == 8) {
                // Reserve a framebuffer if it happens to overlap managed RAM.
                if (tag->size >= 32u) {
                    const uint8_t* raw =
                        reinterpret_cast<const uint8_t*>(tag);
                    const uint64_t address =
                        *reinterpret_cast<const uint64_t*>(raw + 8);
                    const uint32_t pitch =
                        *reinterpret_cast<const uint32_t*>(raw + 16);
                    const uint32_t height =
                        *reinterpret_cast<const uint32_t*>(raw + 24);
                    const uint64_t bytes =
                        static_cast<uint64_t>(pitch) * height;
                    if (bytes != 0 && address + bytes >= address)
                        reserveRange(address, address + bytes);
                }
            }

            const uint32_t advance = (tag->size + 7u) & ~7u;
            if (advance < tag->size || advance > infoEnd - cursor)
                return false;
            cursor += advance;
        }

        if (!foundMemoryMap)
            return false;

        // Reserve low memory, kernel image, and the complete Multiboot2 block.
        reserveRange(0, 0x00100000u);
        reserveRange(
            reinterpret_cast<uint32_t>(&_kernel_start),
            reinterpret_cast<uint32_t>(&_kernel_end));
        reserveRange(multibootInfoAddress, infoEnd);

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
