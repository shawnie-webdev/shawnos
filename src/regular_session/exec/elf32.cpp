#include "elf32.hpp"
#include "../memory/vmm.hpp"
#include "../api/pmm.hpp"

namespace {
    bool copyHeader(const void* file, uint32_t fileSize,
                    ELF32::Header* output) {
        if (file == nullptr || output == nullptr ||
            fileSize < sizeof(ELF32::Header))
            return false;

        const auto* source = static_cast<const uint8_t*>(file);
        auto* destination = reinterpret_cast<uint8_t*>(output);
        for (uint32_t i = 0; i < sizeof(ELF32::Header); ++i)
            destination[i] = source[i];
        return true;
    }

    bool copyProgramHeader(const uint8_t* file, uint32_t fileSize,
                           const ELF32::Header& header, uint32_t index,
                           ELF32::ProgramHeader* output) {
        if (file == nullptr || output == nullptr ||
            index >= header.programHeaderCount ||
            header.programHeaderEntrySize != sizeof(ELF32::ProgramHeader))
            return false;

        const uint64_t offset =
            static_cast<uint64_t>(header.programHeaderOffset) +
            static_cast<uint64_t>(index) * header.programHeaderEntrySize;

        if (offset + sizeof(ELF32::ProgramHeader) > fileSize)
            return false;

        const auto* source = file + static_cast<uint32_t>(offset);
        auto* destination = reinterpret_cast<uint8_t*>(output);
        for (uint32_t i = 0; i < sizeof(ELF32::ProgramHeader); ++i)
            destination[i] = source[i];
        return true;
    }

    bool validIdentity(const ELF32::Header& header) {
        return header.ident[0] == ELF32::ELF_MAGIC_0 &&
            header.ident[1] == ELF32::ELF_MAGIC_1 &&
            header.ident[2] == ELF32::ELF_MAGIC_2 &&
            header.ident[3] == ELF32::ELF_MAGIC_3 &&
            header.ident[4] == ELF32::CLASS_32 &&
            header.ident[5] == ELF32::DATA_LITTLE_ENDIAN &&
            header.ident[6] == ELF32::IDENT_VERSION_CURRENT &&
            header.type == ELF32::TYPE_EXECUTABLE &&
            header.machine == ELF32::MACHINE_386 &&
            header.version == ELF32::VERSION_CURRENT &&
            header.headerSize == ELF32::HEADER_SIZE;
    }

    bool tableFits(uint32_t offset, uint32_t count,
                   uint32_t entrySize, uint32_t expectedSize,
                   uint32_t fileSize) {
        if (count == 0)
            return true;
        if (entrySize != expectedSize || offset > fileSize)
            return false;
        return count <= (fileSize - offset) / entrySize;
    }

    bool pageAlreadyTracked(const ELF32::Image& image, uint32_t page) {
        for (uint32_t i = 0; i < image.pageCount; ++i) {
            if (image.pages[i] == page)
                return true;
        }
        return false;
    }

    void clearImage(ELF32::Image* image) {
        image->entry = 0;
        image->pageCount = 0;
    }

    void rollback(ELF32::Image* image) {
        for (uint32_t i = image->pageCount; i > 0; --i) {
            const uint32_t address = image->pages[i - 1u];
            uint32_t physical;
            if (VMM::translate(address, &physical)) {
                VMM::unmapPage(address);
                PMM::freePage(physical & 0xFFFFF000u);
            }
        }
        clearImage(image);
    }

    bool validLoadSegment(const ELF32::ProgramHeader& ph,
                          uint32_t fileSize) {
        if (ph.type != ELF32::PROGRAM_LOAD)
            return true;

        if (ph.memorySize == 0 || ph.fileSize > ph.memorySize ||
            ph.offset > fileSize ||
            ph.fileSize > fileSize - ph.offset)
            return false;

        const uint64_t end =
            static_cast<uint64_t>(ph.virtualAddress) + ph.memorySize;
        if (ph.virtualAddress < ELF32::USER_IMAGE_MIN ||
            end > ELF32::USER_IMAGE_MAX || end <= ph.virtualAddress)
            return false;

        // ELF requires p_vaddr and p_offset to have matching alignment.
        if ((ph.virtualAddress & 0xFFFu) != (ph.offset & 0xFFFu))
            return false;

        if (ph.alignment > 1u) {
            if ((ph.alignment & (ph.alignment - 1u)) != 0 ||
                (ph.virtualAddress % ph.alignment) !=
                    (ph.offset % ph.alignment))
                return false;
        }
        return true;
    }
}

namespace ELF32 {
    bool isValidExecutable(const void* file, uint32_t fileSize) {
        Header header{};
        if (!copyHeader(file, fileSize, &header) ||
            !validIdentity(header) ||
            header.programHeaderCount == 0 ||
            header.programHeaderCount > MAX_PROGRAM_HEADERS)
            return false;

        if (!tableFits(header.programHeaderOffset,
                       header.programHeaderCount,
                       header.programHeaderEntrySize,
                       PROGRAM_HEADER_SIZE, fileSize))
            return false;

        if (!tableFits(header.sectionHeaderOffset,
                       header.sectionHeaderCount,
                       header.sectionHeaderEntrySize,
                       SECTION_HEADER_SIZE, fileSize))
            return false;

        return true;
    }

    bool load(const void* file, uint32_t fileSize, Image* image) {
        if (image == nullptr)
            return false;

        clearImage(image);

        if (!isValidExecutable(file, fileSize))
            return false;

        const auto* bytes = static_cast<const uint8_t*>(file);
        Header header{};
        if (!copyHeader(file, fileSize, &header))
            return false;

        bool hasLoadSegment = false;
        bool entryIsExecutable = false;

        for (uint32_t i = 0; i < header.programHeaderCount; ++i) {
            ProgramHeader ph{};
            if (!copyProgramHeader(bytes, fileSize, header, i, &ph) ||
                !validLoadSegment(ph, fileSize) ||
                ph.type == 2u || ph.type == 3u) { // No PT_DYNAMIC / PT_INTERP yet
                rollback(image);
                return false;
            }

            if (ph.type != PROGRAM_LOAD)
                continue;

            hasLoadSegment = true;
            const uint64_t segmentEnd =
                static_cast<uint64_t>(ph.virtualAddress) + ph.memorySize;

            if ((ph.flags & FLAG_EXECUTE) != 0 &&
                header.entry >= ph.virtualAddress &&
                static_cast<uint64_t>(header.entry) < segmentEnd)
                entryIsExecutable = true;

            const uint32_t firstPage =
                ph.virtualAddress & ~(VMM::PAGE_SIZE - 1u);
            const uint32_t lastPage = static_cast<uint32_t>(
                (segmentEnd + VMM::PAGE_SIZE - 1u) &
                ~(static_cast<uint64_t>(VMM::PAGE_SIZE) - 1u));
            const uint32_t pageCount =
                (lastPage - firstPage) / VMM::PAGE_SIZE;

            if (pageCount == 0 ||
                pageCount > MAX_IMAGE_PAGES - image->pageCount) {
                rollback(image);
                return false;
            }

            // Refuse overlapping page ranges: this keeps ownership and
            // per-segment permissions unambiguous in this first loader.
            for (uint32_t p = 0; p < pageCount; ++p) {
                const uint32_t page = firstPage + p * VMM::PAGE_SIZE;
                if (pageAlreadyTracked(*image, page)) {
                    rollback(image);
                    return false;
                }
            }

            for (uint32_t p = 0; p < pageCount; ++p) {
                const uint32_t page = firstPage + p * VMM::PAGE_SIZE;
                const uint32_t frame = PMM::allocatePage();
                if (frame == 0) {
                    rollback(image);
                    return false;
                }

                if (!VMM::mapPage(page, frame,
                                  VMM::PAGE_USER | VMM::PAGE_WRITABLE)) {
                    PMM::freePage(frame);
                    rollback(image);
                    return false;
                }

                image->pages[image->pageCount++] = page;

                auto* destination = reinterpret_cast<volatile uint8_t*>(page);
                for (uint32_t b = 0; b < VMM::PAGE_SIZE; ++b)
                    destination[b] = 0;
            }

            // Copy initialized bytes; the remaining memory is already zero.
            auto* destination =
                reinterpret_cast<volatile uint8_t*>(ph.virtualAddress);
            const uint8_t* source = bytes + ph.offset;
            for (uint32_t b = 0; b < ph.fileSize; ++b)
                destination[b] = source[b];

            uint32_t finalFlags = VMM::PAGE_USER;
            if ((ph.flags & FLAG_WRITE) != 0)
                finalFlags |= VMM::PAGE_WRITABLE;

            for (uint32_t p = 0; p < pageCount; ++p) {
                const uint32_t page = firstPage + p * VMM::PAGE_SIZE;
                if (!VMM::protectPage(page, finalFlags)) {
                    rollback(image);
                    return false;
                }
            }
        }

        if (!hasLoadSegment || !entryIsExecutable) {
            rollback(image);
            return false;
        }

        image->entry = header.entry;
        return true;
    }

    void unload(Image* image) {
        if (image == nullptr)
            return;
        rollback(image);
    }
}
