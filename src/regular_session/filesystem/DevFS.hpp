#pragma once
#include "Filesystem.hpp"
#include <stdint.h>
namespace DevFS {
using ReadSector=bool(*)(uint32_t,uint8_t*);
using WriteSector=bool(*)(uint32_t,const uint8_t*);
extern Filesystem filesystem;
bool initialize();
bool prepareBlankDisk(bool* created);
bool isBlockDevice(const char*);
bool readBlock(const char*,uint32_t,uint8_t*);
bool writeBlock(const char*,uint32_t,const uint8_t*);
bool registerPartition(const char*,uint32_t,uint32_t);
bool getPartitionBounds(const char*,uint32_t*,uint32_t*);
}