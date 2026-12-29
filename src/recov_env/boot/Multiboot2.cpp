#include "Multiboot2.hpp"
#include "../memory/vmm.hpp"

namespace ShawnOS::Boot {
namespace {
const Info* bootInfo = nullptr;
Framebuffer fb = {};

bool validRange(uint32_t base, uint32_t size, uint32_t total) {
    return base <= total && size <= total - base;
}
}

bool initialize(uint32_t magic, uint32_t infoAddress) {
    bootInfo = nullptr;
    fb = {};

    if (magic != MULTIBOOT2_BOOT_MAGIC || infoAddress == 0)
        return false;

    const auto* info = reinterpret_cast<const Info*>(infoAddress);
    if (info->totalSize < sizeof(Info) + sizeof(Tag) ||
        info->totalSize > 16u * 1024u * 1024u ||
        infoAddress > 0xFFFFFFFFu - info->totalSize)
        return false;

    const uint8_t* base = reinterpret_cast<const uint8_t*>(info);
    uint32_t offset = sizeof(Info);
    bool foundEnd = false;

    while (validRange(offset, sizeof(Tag), info->totalSize)) {
        const auto* tag = reinterpret_cast<const Tag*>(base + offset);
        if (tag->size < sizeof(Tag) ||
            !validRange(offset, tag->size, info->totalSize))
            return false;

        if (tag->type == MULTIBOOT2_TAG_END) {
            if (tag->size != 8)
                return false;
            foundEnd = true;
            break;
        }

        if (tag->type == MULTIBOOT2_TAG_FRAMEBUFFER) {
            if (tag->size < sizeof(FramebufferTag))
                return false;

            const auto* source =
                reinterpret_cast<const FramebufferTag*>(tag);

            fb.physicalAddress = source->address;
            fb.pitch = source->pitch;
            fb.width = source->width;
            fb.height = source->height;
            fb.bpp = source->bpp;
            fb.type = source->type;
            fb.pixels = nullptr;
            fb.hasRGBInfo = false;

            if (source->type == 1 &&
                tag->size >= sizeof(FramebufferTag) + sizeof(RGBInfo)) {
                const auto* rgb = reinterpret_cast<const RGBInfo*>(
                    base + offset + sizeof(FramebufferTag));
                fb.rgb = *rgb;
                fb.hasRGBInfo = true;
            }
        }

        const uint32_t advance = (tag->size + 7u) & ~7u;
        if (advance < tag->size || advance > info->totalSize - offset)
            return false;
        offset += advance;
    }

    if (!foundEnd)
        return false;

    bootInfo = info;
    // A framebuffer is optional: recovery can still use VGA text mode.
    // Keep the validated Multiboot2 information even when no framebuffer
    // tag was supplied, so Display::initialize(Auto) can select its fallback.
    return true;
}

const Info* information() {
    return bootInfo;
}

const Framebuffer* framebuffer() {
    return bootInfo ? &fb : nullptr;
}

bool mapFramebuffer() {
    if (!bootInfo ||
        fb.physicalAddress == 0 ||
        fb.width == 0 ||
        fb.height == 0 ||
        fb.pitch == 0)
        return false;

    // Calculate framebuffer size.
    const uint64_t bytes =
        static_cast<uint64_t>(fb.pitch) * fb.height;

    // Ensure the framebuffer fits within the 32-bit address space.
    if (bytes == 0 ||
        fb.physicalAddress > 0xFFFFFFFFull ||
        bytes > 0x100000000ull - fb.physicalAddress)
        return false;

    const uint32_t physical = static_cast<uint32_t>(fb.physicalAddress);
    const uint32_t pageBase = physical & ~0xFFFu;
    const uint32_t offset = physical & 0xFFFu;
    const uint64_t span = static_cast<uint64_t>(offset) + bytes;
    const uint64_t rounded = (span + 0xFFFu) & ~0xFFFull;

    if (rounded == 0 || rounded > 0xFFFFFFFFull)
        return false;

    // The first 128 MiB is already identity-mapped by VMM::initialize().
    // Framebuffers commonly live above that range (e.g. 0xFD000000).
    const uint64_t pageEnd = static_cast<uint64_t>(pageBase) + rounded;
    if (pageBase >= VMM::IDENTITY_MAP_LIMIT ||
        pageEnd > VMM::IDENTITY_MAP_LIMIT) {
        if (pageEnd > 0x100000000ull ||
            !VMM::mapRange(pageBase, pageBase,
                           static_cast<uint32_t>(rounded),
                           VMM::PAGE_WRITABLE |
                           VMM::PAGE_CACHE_DISABLE |
                           VMM::PAGE_WRITE_THROUGH))
            return false;
    }

    fb.pixels = reinterpret_cast<volatile uint8_t*>(physical);
    return true;
}
}
