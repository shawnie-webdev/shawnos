
#include "api/kapi.hpp"

#include <stdint.h>

extern "C" void KLE_Print(const char*);

namespace {

    constexpr uintptr_t FAULT_ADDRESS = 0xDEAD;

    void triggerReadFault() {
        KLE_Print("[FAULTTEST] Attempting unmapped memory read...\n");

        volatile uint32_t* badPtr = 0xDEAD7E57;
            reinterpret_cast<volatile uint32_t*>(FAULT_ADDRESS);

        volatile uint32_t value = *badPtr;
        (void)value;

        KLE_Print("[FAULTTEST] ERROR: Read unexpectedly succeeded!\n");
    }

    void triggerWriteFault() {
        KLE_Print("[FAULTTEST] Attempting unmapped memory write...\n");

        volatile uint32_t* badPtr =
            reinterpret_cast<volatile uint32_t*>(FAULT_ADDRESS);

        *badPtr = 0xBAD1Du;

        KLE_Print("[FAULTTEST] ERROR: Write unexpectedly succeeded!\n");
    }

}

extern "C" bool KLE_Entry() {
    KLE_Print("\n[FAULTTEST] KLE initialized.\n");
    KLE_Print("[FAULTTEST] Testing IDT page-fault handling.\n");

    // true = write fault, false = read fault
    triggerReadFault();

    KLE_Print("[FAULTTEST] ERROR: Exception was not triggered!\n");
    return false;
}

extern "C" void KLE_Shutdown() {
    KLE_Print("[FAULTTEST] Module shutting down.\n");
}
