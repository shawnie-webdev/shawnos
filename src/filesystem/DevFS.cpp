#include "DevFS.hpp"
#include "../drivers/DiskATA.hpp"

namespace {
struct Device {
    char name[32];
    DevFS::ReadSector read;
    DevFS::WriteSector write;
    bool used;
};
Device devices[8] = {};
uint32_t count = 0;

bool equal(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b && *a == *b) { ++a; ++b; }
    return *a == *b;
}
const char* trim(const char* p) {
    if (!p) return "";
    while (*p == '/') ++p;
    // Accept both the device node's full VFS path (/dev/ide0n1)
    // and its DevFS-relative name (ide0n1).
    if (p[0] == 'd' && p[1] == 'e' && p[2] == 'v' && p[3] == '/')
        p += 4;
    return p;
}
int lookup(const char* path) {
    path = trim(path);
    for (uint32_t i=0; i<count; ++i)
        if (devices[i].used && equal(path, devices[i].name)) return (int)i;
    return -1;
}
bool ataRead(uint32_t lba, uint8_t* out) {
    return Drivers::Disk::readSector(lba, out);
}
bool ataWrite(uint32_t lba, const uint8_t* in) {
    return Drivers::Disk::writeSector(lba, in);
}
}

bool DevFS::initialize() {
    for (uint32_t i=0; i<8; ++i) devices[i] = {};
    count = 1;
    const char name[] = "ide0n1";
    for (uint32_t i=0; i<sizeof(name); ++i) devices[0].name[i] = name[i];
    devices[0].read = ataRead;
    devices[0].write = ataWrite;
    devices[0].used = true;
    return true;
}
bool DevFS::isBlockDevice(const char* path) { return lookup(path) >= 0; }
bool DevFS::readBlock(const char* path, uint32_t lba, uint8_t* out) {
    int i=lookup(path); return i>=0 && out && devices[i].read(lba,out);
}
bool DevFS::writeBlock(const char* path, uint32_t lba, const uint8_t* in) {
    int i=lookup(path); return i>=0 && in && devices[i].write(lba,in);
}
int DevFS::FileSystem::readFile(const char*, uint8_t*, uint32_t) { return -1; }
bool DevFS::FileSystem::writeFile(const char*, const uint8_t*, uint32_t) { return false; }
bool DevFS::FileSystem::createFile(const char*) { return false; }
bool DevFS::FileSystem::removeFile(const char*) { return false; }
bool DevFS::FileSystem::makeDirectory(const char*) { return false; }
bool DevFS::FileSystem::removeDirectory(const char*) { return false; }
bool DevFS::FileSystem::listDirectory(const char* path, FsDirectoryEntry* out,
                                      uint32_t capacity, uint32_t* outCount) {
    if (!out || !outCount || *trim(path)) return false;
    *outCount = 0;
    for (uint32_t i=0; i<count; ++i) {
        if (!devices[i].used) continue;
        if (*outCount == capacity) break;
        FsDirectoryEntry& e = out[(*outCount)++];
        uint32_t j=0;
        while (devices[i].name[j] && j<sizeof(e.name)-1) {
            e.name[j]=devices[i].name[j]; ++j;
        }
        e.name[j]=0; e.size=0; e.isDirectory=false; e.isDevice=true;
    }
    return true;
}
