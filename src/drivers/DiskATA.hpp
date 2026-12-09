#pragma once
#include <stdint.h>

namespace Drivers {

    class Disk {
    public:
        // Reads one 512-byte sector into buffer.
        static bool readSector(uint32_t lba, uint16_t* buffer);
    };

}