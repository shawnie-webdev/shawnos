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

    constexpr uint32_t PROGRAM_LOAD = 1u;
    constexpr uint32_t FLAG_EXECUTE = 1u;
    constexpr uint32_t FLAG_WRITE = 2u;
    constexpr uint32_t FLAG_READ = 4u;

    constexpr uint16_t HEADER_SIZE = 52u;
    constexpr uint16_t PROGRAM_HEADER_SIZE = 32u;
    constexpr uint16_t SECTION_HEADER_SIZE = 40u;

    constexpr uint32_t USER_IMAGE_MIN = 0x40000000u;
    constexpr uint32_t USER_IMAGE_MAX = 0xB0000000u;
    constexpr uint32_t MAX_IMAGE_PAGES = 4096u;
    constexpr uint32_t MAX_PROGRAM_HEADERS = 128u;

    struct __attribute__((packed)) Header {
        uint8_t ident[16];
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

    struct __attribute__((packed)) ProgramHeader {
        uint32_t type;
        uint32_t offset;
        uint32_t virtualAddress;
        uint32_t physicalAddress;
        uint32_t fileSize;
        uint32_t memorySize;
        uint32_t flags;
        uint32_t alignment;
    };

    static_assert(sizeof(Header) == HEADER_SIZE, "ELF32 header size mismatch");
    static_assert(sizeof(ProgramHeader) == PROGRAM_HEADER_SIZE,
                  "ELF32 program header size mismatch");

    // Caller owns this record. It tracks exactly the virtual pages mapped by
    // one image so failed loads and later unloads can release their frames.
    struct Image {
        uint32_t entry;
        uint32_t pageCount;
        uint32_t pages[MAX_IMAGE_PAGES];
    };

    bool isValidExecutable(const void* file, uint32_t fileSize);

    // Loads PT_LOAD segments from an in-memory ELF file into user virtual
    // memory. Requires initialized PMM and VMM. Does not enter user mode.
    bool load(const void* file, uint32_t fileSize, Image* image);

    // Unmaps and releases every frame owned by a successfully loaded image.
    void unload(Image* image);
}
