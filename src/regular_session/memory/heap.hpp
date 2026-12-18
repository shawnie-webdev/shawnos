#pragma once

#include <stdint.h>

namespace Heap {
    constexpr uint32_t ALIGNMENT = 16u;

    bool initialize();
    void* kmalloc(uint32_t size);
    void kfree(void* pointer);

    // Resizes an allocation. Existing data is preserved up to min(old,new).
    // nullptr behaves like kmalloc(); size zero frees and returns nullptr.
    void* krealloc(void* pointer, uint32_t newSize);
}
