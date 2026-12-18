#pragma once
#include <stdint.h>
namespace Drivers {
class Disk {
public:
 static bool readSector(uint32_t lba,uint8_t* buffer);
 static bool writeSector(uint32_t lba,const uint8_t* buffer);
 static bool identify(uint32_t* sectorCount);
};
}