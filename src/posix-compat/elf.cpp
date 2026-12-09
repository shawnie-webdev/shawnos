#include "ELF.hpp"

namespace Executable {

    bool ELF::validate(
        const uint8_t* file,
        uint32_t fileSize
    ) {
        if (!file || fileSize < sizeof(ELF32Header))
            return false;

        const ELF32Header* header =
            reinterpret_cast<const ELF32Header*>(file);

        // Check ELF magic.
        for (int i = 0; i < 4; i++) {
            if (header->ident[i] != ELF_MAGIC[i])
                return false;
        }

        // ELF32 only.
        if (header->ident[4] != ELFCLASS32)
            return false;

        // Little endian only.
        if (header->ident[5] != ELFDATA2LSB)
            return false;

        // ELF version.
        if (header->ident[6] != 1)
            return false;

        // Executable for x86.
        if (header->type != ET_EXEC)
            return false;

        if (header->machine != EM_386)
            return false;

        if (header->version != 1)
            return false;

        // Validate header sizes.
        if (header->ehsize != sizeof(ELF32Header))
            return false;

        if (header->phentsize != sizeof(ELF32ProgramHeader))
            return false;

        // Validate program header table bounds.
        if (header->phoff > fileSize)
            return false;

        if (header->phnum >
            (fileSize - header->phoff) /
            sizeof(ELF32ProgramHeader))
            return false;

        return true;
    }
}

void Executable::ELF::inspect(
    const uint8_t* file,
    uint32_t fileSize
) {
    if (!validate(file, fileSize))
        return;

    const ELF32Header* header =
        reinterpret_cast<const ELF32Header*>(file);

    // Where execution begins.
    uint32_t entryPoint = header->entry;

    // Locate the program header table.
    const ELF32ProgramHeader* programHeaders =
        reinterpret_cast<const ELF32ProgramHeader*>(
            file + header->phoff
        );

    for (uint16_t i = 0; i < header->phnum; i++) {

        const ELF32ProgramHeader& ph =
            programHeaders[i];

        if (ph.type != PT_LOAD)
            continue;

        // Segment information.
        uint32_t fileOffset = ph.offset;
        uint32_t virtualAddress = ph.vaddr;
        uint32_t fileSize = ph.filesz;
        uint32_t memorySize = ph.memsz;
        uint32_t permissions = ph.flags;

        // These are the values your loader needs.
    }
}