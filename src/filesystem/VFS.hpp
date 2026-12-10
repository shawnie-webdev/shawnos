#pragma once
#include "Filesystem.hpp"
#include <stdint.h>

namespace VFS {
bool initialize();
bool mount(const char* devicePath, const char* mountPoint = "/");
bool unmount(const char* mountPoint);
bool isMounted(const char* mountPoint);
int readFile(const char* path, uint8_t* buffer, uint32_t capacity);
bool writeFile(const char* path, const uint8_t* data, uint32_t size);
bool createFile(const char* path);
bool removeFile(const char* path);
bool makeDirectory(const char* path);
bool removeDirectory(const char* path);
bool listDirectory(const char* path, FsDirectoryEntry* entries,
                   uint32_t capacity, uint32_t* count);
}
