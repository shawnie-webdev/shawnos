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
        static bool mount(uint32_t partitionLba = 0);
        static bool isMounted();
        static bool createFile(const char* path);
        static bool writeFile(const char* path, const uint8_t* data, uint32_t size);
        // Returns bytes read, -1 on I/O/not-found/invalid input, or -2 when
        // the destination buffer is too small (no truncated data is returned).
        static int readFile(const char* path, uint8_t* buffer, uint32_t capacity);
        static bool removeFile(const char* path);
        static bool makeDirectory(const char* path);
        static bool removeDirectory(const char* path);
        static bool listDirectory(const char* path, DirectoryEntry* entries,
                                  uint32_t capacity, uint32_t* count);
    };
}
}
