#pragma once
#include "Filesystem.hpp"
#include <stdint.h>

namespace DevFS {
using ReadSector = bool (*)(uint32_t, uint8_t*);
using WriteSector = bool (*)(uint32_t, const uint8_t*);
bool initialize();
bool isBlockDevice(const char* path);
bool readBlock(const char* path, uint32_t lba, uint8_t* buffer);
bool writeBlock(const char* path, uint32_t lba, const uint8_t* buffer);

class FileSystem final : public Filesystem {
public:
    int readFile(const char*, uint8_t*, uint32_t) override;
    bool writeFile(const char*, const uint8_t*, uint32_t) override;
    bool createFile(const char*) override;
    bool removeFile(const char*) override;
    bool makeDirectory(const char*) override;
    bool removeDirectory(const char*) override;
    bool listDirectory(const char*, FsDirectoryEntry*, uint32_t, uint32_t*) override;
};
}
