#pragma once
#include "Filesystem.hpp"
#include <stdint.h>

namespace DevFS {
using ReadSector = bool (*)(uint32_t, uint8_t*);
using WriteSector = bool (*)(uint32_t, const uint8_t*);
extern Filesystem filesystem;
bool initialize();
bool isBlockDevice(const char* path);
bool readBlock(const char* path, uint32_t lba, uint8_t* buffer);
bool writeBlock(const char* path, uint32_t lba, const uint8_t* buffer);
}
