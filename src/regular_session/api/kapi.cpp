#include "kapi.hpp"
#include "../drivers/Display.hpp"
#include "../../recov_env/drivers/Keyboard.hpp"
#include "../../recov_env/drivers/DiskATA.hpp"

namespace {
struct DriverRecord {
    KAPI::DriverInfo info;
    const void* interface;
    bool used;
};

DriverRecord records[KAPI::MAX_DRIVERS] = {};
bool initialized = false;

bool equal(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (*a++ != *b++) return false;
    }
    return *a == *b;
}

bool copyName(char* output, const char* input) {
    if (!output || !input || !input[0]) return false;
    uint32_t i = 0;
    while (input[i] && i + 1u < KAPI::NAME_CAPACITY) {
        output[i] = input[i];
        ++i;
    }
    if (input[i]) return false;
    output[i] = 0;
    return true;
}

uint32_t rgb(uint32_t value) { return value & 0x00FFFFFFu; }
Color3 unpackColor(uint32_t value) {
    value = rgb(value);
    return {
        static_cast<uint8_t>((value >> 16) & 0xFFu),
        static_cast<uint8_t>((value >> 8) & 0xFFu),
        static_cast<uint8_t>(value & 0xFFu)
    };
}

void displayClear(uint32_t color) { Display::clear(unpackColor(color)); }
void displaySetPixel(uint32_t x, uint32_t y, uint32_t color) {
    Display::setPixel(x, y, unpackColor(color));
}
void displayFillRect(int32_t x, int32_t y, uint32_t width,
                     uint32_t height, uint32_t color) {
    Display::fillRect(x, y, width, height, unpackColor(color));
}

bool keyboardAvailable() { return Drivers::Keyboard::available(); }
char keyboardReadChar() { return Drivers::Keyboard::readCleanKbInput(); }

KAPI::DisplayInterface displayInterface = {
    {KAPI::ABI_VERSION, sizeof(KAPI::DisplayInterface)},
    displayClear, displaySetPixel, displayFillRect
};
KAPI::KeyboardInterface keyboardInterface = {
    {KAPI::ABI_VERSION, sizeof(KAPI::KeyboardInterface)},
    keyboardAvailable, keyboardReadChar
};
KAPI::DiskInterface diskInterface = {
    {KAPI::ABI_VERSION, sizeof(KAPI::DiskInterface)},
    Drivers::Disk::identify, Drivers::Disk::readSector,
    Drivers::Disk::writeSector
};
}

namespace KAPI {
bool registerDriver(const char* name, const void* interface) {
    if (!initialized || !name || !name[0] || !interface) return false;
    const DriverHeader* header = static_cast<const DriverHeader*>(interface);
    if (header->version == 0 || header->size < sizeof(DriverHeader)) return false;

    for (uint32_t i = 0; i < MAX_DRIVERS; ++i) {
        if (records[i].used && equal(records[i].info.name, name))
            return records[i].interface == interface;
    }
    for (uint32_t i = 0; i < MAX_DRIVERS; ++i) {
        if (records[i].used) continue;
        DriverRecord record{};
        if (!copyName(record.info.name, name)) return false;
        record.info.version = header->version;
        record.info.size = header->size;
        record.interface = interface;
        record.used = true;
        records[i] = record;
        return true;
    }
    return false;
}

bool unregisterDriver(const char* name) {
    if (!initialized || !name) return false;
    for (uint32_t i = 0; i < MAX_DRIVERS; ++i) {
        if (records[i].used && equal(records[i].info.name, name)) {
            records[i] = DriverRecord{};
            return true;
        }
    }
    return false;
}

void* getDriver(const char* name, uint32_t minimumVersion,
                uint32_t minimumSize) {
    if (!initialized || !name) return nullptr;
    for (uint32_t i = 0; i < MAX_DRIVERS; ++i) {
        if (!records[i].used || !equal(records[i].info.name, name)) continue;
        if (records[i].info.version < minimumVersion ||
            records[i].info.size < minimumSize)
            return nullptr;
        return const_cast<void*>(records[i].interface);
    }
    return nullptr;
}

uint32_t driverCount() {
    uint32_t count = 0;
    for (uint32_t i = 0; i < MAX_DRIVERS; ++i)
        if (records[i].used) ++count;
    return count;
}

bool getDriverInfo(uint32_t index, DriverInfo* output) {
    if (!output) return false;
    uint32_t current = 0;
    for (uint32_t i = 0; i < MAX_DRIVERS; ++i) {
        if (!records[i].used) continue;
        if (current++ == index) {
            *output = records[i].info;
            return true;
        }
    }
    return false;
}

bool initialize() {
    if (initialized) return true;
    for (uint32_t i = 0; i < MAX_DRIVERS; ++i)
        records[i] = DriverRecord{};
    initialized = true;

    if (!registerDriver("display", &displayInterface) ||
        !registerDriver("keyboard", &keyboardInterface) ||
        !registerDriver("disk", &diskInterface)) {
        initialized = false;
        return false;
    }
    return true;
}
}

extern "C" void* KAPI_GetDriver(const char* name, uint32_t minimumVersion,
                                uint32_t minimumSize) {
    return KAPI::getDriver(name, minimumVersion, minimumSize);
}
extern "C" bool KAPI_RegisterDriver(const char* name, const void* interface) {
    return KAPI::registerDriver(name, interface);
}
extern "C" bool KAPI_UnregisterDriver(const char* name) {
    return KAPI::unregisterDriver(name);
}
extern "C" uint32_t KAPI_GetDriverCount() { return KAPI::driverCount(); }
extern "C" bool KAPI_GetDriverInfo(uint32_t index, KAPI::DriverInfo* output) {
    return KAPI::getDriverInfo(index, output);
}
