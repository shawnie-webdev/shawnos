#pragma once
#include <stdint.h>

// KAPI is ShawnOS's stable runtime interface between kernel drivers and KLE
// modules. Interfaces are versioned C-compatible function tables.
namespace KAPI {
    constexpr uint32_t ABI_VERSION = 1u;
    constexpr uint32_t MAX_DRIVERS = 32u;
    constexpr uint32_t NAME_CAPACITY = 32u;

    struct DriverHeader {
        uint32_t version;
        uint32_t size;
    };

    struct DriverInfo {
        char name[NAME_CAPACITY];
        uint32_t version;
        uint32_t size;
    };

    struct DisplayInterface {
        DriverHeader header;
        void (*clear)(uint32_t rgb);
        void (*setPixel)(uint32_t x, uint32_t y, uint32_t rgb);
        void (*fillRect)(int32_t x, int32_t y, uint32_t width,
                         uint32_t height, uint32_t rgb);
    };

    struct KeyboardInterface {
        DriverHeader header;
        bool (*available)();
        char (*readChar)();
    };

    struct DiskInterface {
        DriverHeader header;
        bool (*identify)(uint32_t* sectors);
        bool (*readSector)(uint32_t lba, uint8_t* buffer);
        bool (*writeSector)(uint32_t lba, const uint8_t* buffer);
    };

    bool initialize();
    bool registerDriver(const char* name, const void* interface);
    bool unregisterDriver(const char* name);
    void* getDriver(const char* name, uint32_t minimumVersion,
                    uint32_t minimumSize);
    uint32_t driverCount();
    bool getDriverInfo(uint32_t index, DriverInfo* output);
}

// These unmangled entry points are exported to KLE modules by the KLE loader.
extern "C" {
    void* KAPI_GetDriver(const char* name, uint32_t minimumVersion,
                         uint32_t minimumSize);
    bool KAPI_RegisterDriver(const char* name, const void* interface);
    bool KAPI_UnregisterDriver(const char* name);
    uint32_t KAPI_GetDriverCount();
    bool KAPI_GetDriverInfo(uint32_t index, KAPI::DriverInfo* output);
}
