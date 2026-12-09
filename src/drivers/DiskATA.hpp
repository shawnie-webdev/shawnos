#pragma once
#include <stdint.h>

namespace Drivers {
    class Disk {
    public:
        // Primary-channel ATA PIO, one 512-byte sector, 28-bit LBA.
        static bool readSector(uint32_t lba, uint16_t* buffer);
        static bool writeSector(uint32_t lba, const uint16_t* buffer);
    };
}
