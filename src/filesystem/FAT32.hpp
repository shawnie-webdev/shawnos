#pragma once
#include <stdint.h>

namespace Drivers {
namespace FAT32 {
    struct DirectoryEntry {
        char name[13];
        uint32_t size;
        bool isDirectory;
    };

    // FAT32 with 512-byte sectors and short 8.3 names (no VFAT long names yet).
    class FileSystem {
    public:
        // All mutable volume metadata and the sector scratch buffer belong to
        // this instance. One instance can therefore represent one mounted volume.
        struct State {
            bool mounted;
            char device[32];
            uint32_t fatStart, dataStart, sectorsPerFat, rootCluster, clusterCount;
            uint8_t sectorsPerCluster, fatCount;
            uint8_t sector[512];
        };
    private:
        State state_{};
    public:
        FileSystem() = default;
        bool mount(const char* devicePath, uint32_t partitionLba = 0);
        // Compatibility overload for code that previously mounted by LBA.
        bool mount(uint32_t partitionLba = 0) { return mount("/dev/ide0n1", partitionLba); }
        bool isMounted() const;
        bool createFile(const char* path);
        bool writeFile(const char* path, const uint8_t* data, uint32_t size);
        int readFile(const char* path, uint8_t* buffer, uint32_t capacity);
        bool removeFile(const char* path);
        bool makeDirectory(const char* path);
        bool removeDirectory(const char* path);
        bool listDirectory(const char* path, DirectoryEntry* entries,
                           uint32_t capacity, uint32_t* count);
    };
}
}
