#include "pmm.hpp"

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

bool isBlankPage(uint32_t start, uint32_t length) {
    auto* memory = reinterpret_cast<uint8_t*>(start);
    bool result = false;

    for (uint32_t i = 0; i < length; i++) {
        uint8_t value = memory[i];

        result = result || value > 0; // will turn true if theres data
    }
    return result;
}

namespace PMM {

    void initialize(uint32_t multibootAddress) {
        auto* info =
            reinterpret_cast<MultibootInfo*>(multibootAddress);
        if (!(info->flags & (1 << 6))) {
            return;
        }

        uint32_t address = info->mmap_addr;
        uint32_t end = address + info->mmap_length;

        while (address < end) {
            auto* entry =
                reinterpret_cast<MultibootMemoryMapEntry*>(address);


            // find a part of RAM where it is not handled by kernel
            // and is filled with zeros
            info //TODO: I HAVE TO FINISH THIS !!!!!!!!
            for (int addr = info.mem_lower; addr <= info.mem_upper; addr+4096) {
                readMemory(addr, 4096);
            }

            }

            if (entry->size < 20)
                return;

            address += entry->size + sizeof(uint32_t);
        }
    }
}