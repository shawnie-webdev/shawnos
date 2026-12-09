#pragma once
#include <stdint.h>

namespace Drivers {
    class Disk {
    public:
        // Primary-channel ATA PIO, one 512-byte sector, 28-bit LBA.
        // Byte buffers avoid alignment and strict-aliasing problems.
        static bool readSector(uint32_t lba, uint8_t* buffer);
        static bool writeSector(uint32_t lba, const uint8_t* buffer);
    };
}
