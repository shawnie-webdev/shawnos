#pragma once
#include <stdint.h>
namespace KLE {
    constexpr uint32_t MAX_MODULES = 16u;
    constexpr uint32_t PAGE_SIZE = 4096u;
    enum class State : uint8_t { Empty, Loaded, Initializing, Active, Stopping, Failed };
    struct ModuleInfo {
        char name[64];
        State state;
        uint32_t imageSize;
        uint32_t sectionCount;
        uint32_t entryAddress;
    };
    bool initialize();
    bool registerSymbol(const char* name, uint32_t address);
    bool unregisterSymbol(const char* name);
    bool load(const char* path);
    bool unload(const char* name);
    uint32_t count();
    bool getInfo(uint32_t index, ModuleInfo* output);
    extern "C" void KLE_Print(const char* text);
}
