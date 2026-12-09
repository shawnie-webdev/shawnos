#pragma once

struct SyscallFrame {
    uint32_t eax;
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;
    uint32_t esi;
    uint32_t edi;
    uint32_t ebp;
};

extern "C" int32_t syscall_handler(SyscallFrame* frame);

extern "C" uint32_t syscall_handler(
    uint32_t number,
    uint32_t arg1,
    uint32_t arg2,
    uint32_t arg3
);