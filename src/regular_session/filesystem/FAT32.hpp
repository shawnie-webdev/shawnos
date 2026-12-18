#pragma once
#include <stdint.h>

namespace Drivers {
namespace FAT32 {
    bool isBlankPartition(const char* devicePath);
    bool format(const char* devicePath);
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
            char mountError[96];
            char device[32];
            uint32_t fatStart, dataStart, sectorsPerFat, rootCluster, clusterCount;
            uint8_t sectorsPerCluster, fatCount;
            uint8_t sector[512];
        };
    private:
        State state_;
    public:
        bool mount(const char* devicePath, uint32_t partitionLba);
        bool mount(const char* devicePath) { return mount(devicePath, 0); }
        // Compatibility overload for instance-based callers that previously
        // selected an LBA on the default primary-master disk.
        bool mount(uint32_t partitionLba) { return mount("/dev/ide0n1", partitionLba); }
        bool mount() { return mount("/dev/ide0n1", 0); }
        bool isMounted() const;
        const char* getMountError() const { return state_.mountError; }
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
