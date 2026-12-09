#pragma once

#include <stdint.h>

namespace Heap {
    constexpr uint32_t ALIGNMENT = 16u;

    // Initializes the kernel heap. Safe to call more than once.
    bool initialize();

    // Allocates at least size bytes, aligned to 16 bytes.
    // Returns nullptr when the heap is exhausted or the request is invalid.
    void* kmalloc(uint32_t size);

    // Releases a pointer returned by kmalloc(). nullptr is accepted.
    // Invalid pointers and double frees are ignored.
    void kfree(void* pointer);
}
