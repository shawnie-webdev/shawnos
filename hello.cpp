#include "api/kapi.hpp"

extern "C" void KLE_Print(const char*);

extern "C" bool KLE_Entry() {
    KLE_Print("Hello from my KLE module!\n");

    auto* display = static_cast<KAPI::DisplayInterface*>(
        KAPI_GetDriver("display", KAPI::ABI_VERSION,
                       sizeof(KAPI::DisplayInterface))
    );

    if (!display)
        return false;

    display->clear(0x00102030);
    return true;
}

extern "C" void KLE_Shutdown() {
    KLE_Print("KLE module shutting down!\n");
}