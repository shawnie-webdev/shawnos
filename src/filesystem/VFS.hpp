#pragma once
#include "Filesystem.hpp"
#include <stdint.h>

namespace VFS {
    bool initialize();
    bool registerFilesystem(const char* mountPoint, Filesystem* filesystem);
    bool mount(const char* devicePath,const char* mountPoint="/");
    bool unmount(const char* mountPoint);
    bool isMounted(const char* mountPoint);
    const char* getLastMountError();
    int readFile(const char*,uint8_t*,uint32_t);
    bool writeFile(const char*,const uint8_t*,uint32_t);
    bool createFile(const char*);
    bool removeFile(const char*);
    bool makeDirectory(const char*);
    bool removeDirectory(const char*);
    bool listDirectory(const char*,FsDirectoryEntry*,uint32_t,uint32_t*);
}
