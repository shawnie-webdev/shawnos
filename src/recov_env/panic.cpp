#include <stdint.h>

namespace {
    volatile int recoveryPanicState = 0;
}

extern "C" [[noreturn]] void shawnos_kernel_panic(const char*) {
    recoveryPanicState = 1;
    for (;;) {
        asm volatile("cli; hlt");
    }
}

extern "C" int shawnos_kernel_panic_state() {
    return recoveryPanicState;
}

extern "C" [[noreturn]] void shawnos_kernel_panic(const char*);

extern "C" void exception_handler(const void*) {
    shawnos_kernel_panic("CPU exception in recovery environment");
}
