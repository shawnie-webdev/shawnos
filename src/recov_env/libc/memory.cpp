#include <stddef.h>
#include <stdint.h>

// Freestanding C memory routines used by the kernel.
// Keep these implementations simple: they must not depend on libc.

extern "C" void* memset(void* destination, int value, size_t count) {
    unsigned char* dest = static_cast<unsigned char*>(destination);
    const unsigned char byte = static_cast<unsigned char>(value);

    for (size_t i = 0; i < count; ++i) {
        dest[i] = byte;
    }

    return destination;
}

extern "C" void* memcpy(void* destination, const void* source, size_t count) {
    unsigned char* dest = static_cast<unsigned char*>(destination);
    const unsigned char* src = static_cast<const unsigned char*>(source);

    for (size_t i = 0; i < count; ++i) {
        dest[i] = src[i];
    }

    return destination;
}

extern "C" void* memmove(void* destination, const void* source, size_t count) {
    unsigned char* dest = static_cast<unsigned char*>(destination);
    const unsigned char* src = static_cast<const unsigned char*>(source);

    const uintptr_t dest_addr = reinterpret_cast<uintptr_t>(destination);
    const uintptr_t src_addr = reinterpret_cast<uintptr_t>(source);

    if (dest_addr < src_addr) {
        for (size_t i = 0; i < count; ++i) {
            dest[i] = src[i];
        }
    } else if (dest_addr > src_addr) {
        for (size_t i = count; i > 0; --i) {
            dest[i - 1] = src[i - 1];
        }
    }

    return destination;
}

extern "C" int memcmp(const void* lhs, const void* rhs, size_t count) {
    const unsigned char* a = static_cast<const unsigned char*>(lhs);
    const unsigned char* b = static_cast<const unsigned char*>(rhs);

    for (size_t i = 0; i < count; ++i) {
        if (a[i] != b[i]) {
            return static_cast<int>(a[i]) - static_cast<int>(b[i]);
        }
    }

    return 0;
}
