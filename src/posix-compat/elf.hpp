#pragma once

#include <stdint.h>

namespace Executable {

    constexpr uint8_t ELF_MAGIC[4] = {
        0x7F, 0x45, 0x4C, 0x46
    };

    constexpr uint16_t ELFCLASS32 = 1;
    constexpr uint16_t ELFDATA2LSB = 1;
    constexpr uint16_t ET_EXEC = 2;
    constexpr uint16_t EM_386 = 3;

    constexpr uint32_t PT_LOAD = 1;

    constexpr uint32_t PF_X = 1;
    constexpr uint32_t PF_W = 2;
    constexpr uint32_t PF_R = 4;

#pragma pack(push, 1)

    struct ELF32Header {
        uint8_t ident[16];

        uint16_t type;
        uint16_t machine;
        uint32_t version;

        uint32_t entry;
        uint32_t phoff;
        uint32_t shoff;

        uint32_t flags;

        uint16_t ehsize;
        uint16_t phentsize;
        uint16_t phnum;

        uint16_t shentsize;
        uint16_t shnum;
        uint16_t shstrndx;
    };

    struct ELF32ProgramHeader {
        uint32_t type;
        uint32_t offset;
        uint32_t vaddr;
        uint32_t paddr;
        uint32_t filesz;
        uint32_t memsz;
        uint32_t flags;
        uint32_t align;
    };

#pragma pack(pop)

    class ELF {
    public:
        static bool validate(
            const uint8_t* file,
            uint32_t fileSize
        );

        static void inspect(
            const uint8_t* file,
            uint32_t fileSize
        );
    };
}