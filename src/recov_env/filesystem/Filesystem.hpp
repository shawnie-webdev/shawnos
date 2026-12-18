#pragma once
#include <stdint.h>

struct FsDirectoryEntry {
    char name[64];
    uint32_t size;
    bool isDirectory;
    bool isDevice;
};

// A small callback-based filesystem interface. Implementations keep their
// private state in context; the VFS does not need inheritance or allocation.
struct Filesystem {
    const char* name;
    void* context;
    int (*readFile)(void*, const char*, uint8_t*, uint32_t);
    bool (*writeFile)(void*, const char*, const uint8_t*, uint32_t);
    bool (*createFile)(void*, const char*);
    bool (*removeFile)(void*, const char*);
    bool (*makeDirectory)(void*, const char*);
    bool (*removeDirectory)(void*, const char*);
    bool (*listDirectory)(void*, const char*, FsDirectoryEntry*, uint32_t, uint32_t*);
};
