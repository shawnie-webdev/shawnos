#pragma once

#include <stdint.h>

namespace ELF32 {
    constexpr uint8_t ELF_MAGIC_0 = 0x7Fu;
    constexpr uint8_t ELF_MAGIC_1 = 'E';
    constexpr uint8_t ELF_MAGIC_2 = 'L';
    constexpr uint8_t ELF_MAGIC_3 = 'F';

    constexpr uint8_t CLASS_32 = 1u;
    constexpr uint8_t DATA_LITTLE_ENDIAN = 1u;
    constexpr uint8_t IDENT_VERSION_CURRENT = 1u;

    constexpr uint16_t TYPE_EXECUTABLE = 2u;
    constexpr uint16_t MACHINE_386 = 3u;
    constexpr uint32_t VERSION_CURRENT = 1u;

    constexpr uint16_t HEADER_SIZE = 52u;
    constexpr uint16_t PROGRAM_HEADER_SIZE = 32u;
    constexpr uint16_t SECTION_HEADER_SIZE = 40u;

    // ELF specification's 32-bit file header. All fields are little-endian
    // on the i386 target used by ShawnOS.
    struct __attribute__((packed)) Header {
        uint8_t  ident[16];
        uint16_t type;
        uint16_t machine;
        uint32_t version;
        uint32_t entry;
        uint32_t programHeaderOffset;
        uint32_t sectionHeaderOffset;
        uint32_t flags;
        uint16_t headerSize;
        uint16_t programHeaderEntrySize;
        uint16_t programHeaderCount;
        uint16_t sectionHeaderEntrySize;
        uint16_t sectionHeaderCount;
        uint16_t sectionNameStringIndex;
    };

    static_assert(sizeof(Header) == HEADER_SIZE,
                  "ELF32 header must be exactly 52 bytes");

    // Checks the ELF identity, i386 executable type, header size, and that
    // the declared program/section header tables fit inside the file.
    // This validates the file header only; it does not load or execute it.
    inline bool isValidExecutable(const void* file, uint32_t fileSize) {
        if (file == nullptr || fileSize < sizeof(Header))
            return false;

        Header header{};
        const auto* source = static_cast<const uint8_t*>(file);
        auto* destination = reinterpret_cast<uint8_t*>(&header);

        for (uint32_t i = 0; i < sizeof(Header); ++i)
            destination[i] = source[i];

        if (header.ident[0] != ELF_MAGIC_0 ||
            header.ident[1] != ELF_MAGIC_1 ||
            header.ident[2] != ELF_MAGIC_2 ||
            header.ident[3] != ELF_MAGIC_3 ||
            header.ident[4] != CLASS_32 ||
            header.ident[5] != DATA_LITTLE_ENDIAN ||
            header.ident[6] != IDENT_VERSION_CURRENT ||
            header.type != TYPE_EXECUTABLE ||
            header.machine != MACHINE_386 ||
            header.version != VERSION_CURRENT ||
            header.headerSize != HEADER_SIZE) {
            return false;
        }

        if (header.programHeaderCount != 0) {
            if (header.programHeaderEntrySize != PROGRAM_HEADER_SIZE ||
                header.programHeaderOffset > fileSize ||
                header.programHeaderCount >
                    (fileSize - header.programHeaderOffset) /
                        header.programHeaderEntrySize) {
                return false;
            }
        }

        if (header.sectionHeaderCount != 0) {
            if (header.sectionHeaderEntrySize != SECTION_HEADER_SIZE ||
                header.sectionHeaderOffset > fileSize ||
                header.sectionHeaderCount >
                    (fileSize - header.sectionHeaderOffset) /
                        header.sectionHeaderEntrySize) {
                return false;
            }
        }

        return header.programHeaderCount != 0;
    }
}
