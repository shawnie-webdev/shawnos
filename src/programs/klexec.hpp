#pragma once
#include <stdint.h>
#include "../libc/String.hpp"

struct KLExecutable {
    uint64_t onstart_size;
    uint64_t onend_size;

    uint32_t pagesize;
    uint32_t pid;

    void initialize(const char[] filepath);
    void execute();
}