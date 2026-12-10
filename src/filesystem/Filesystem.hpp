#pragma once
#include <stdint.h>

struct FsDirectoryEntry {
    char name[64];
    uint32_t size;
    bool isDirectory;
    bool isDevice;
};

class Filesystem {
public:
    virtual int readFile(const char*, uint8_t*, uint32_t) = 0;
    virtual bool writeFile(const char*, const uint8_t*, uint32_t) = 0;
    virtual bool createFile(const char*) = 0;
    virtual bool removeFile(const char*) = 0;
    virtual bool makeDirectory(const char*) = 0;
    virtual bool removeDirectory(const char*) = 0;
    virtual bool listDirectory(const char*, FsDirectoryEntry*, uint32_t, uint32_t*) = 0;
    // VFS and DevFS own static instances; filesystems are never deleted via this interface.
    // A non-virtual destructor avoids requiring sized operator delete in the kernel.
    ~Filesystem() = default;
};
