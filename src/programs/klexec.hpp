#pragma once

#include <stdint.h>
#include "../libc/String.hpp"

struct KLExecutable {
    // Parsed KLE header fields.
    uint64_t onstart_size;
    uint64_t onend_size;
    uint32_t pagesize;
    uint32_t pid;

    // Owned allocations. fileData contains the complete on-disk image;
    // onstart/onend point to separately allocated, copied section buffers.
    uint8_t* fileData;
    uint8_t* onstart;
    uint8_t* onend;
    uint32_t fileSize;
    bool loaded;

    KLExecutable();

    // Loads and validates a KLE image into kernel heap memory.
    // This does NOT execute the image.
    void initialize(ShawnOS::String filepath);
    void unload();

    void execute();
};
