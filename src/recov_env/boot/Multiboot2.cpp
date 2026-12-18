#include "../../boot/Multiboot2.hpp"

namespace ShawnOS::Boot {
namespace {
const Info* bootInfo = nullptr;
Framebuffer fb = {};
}

bool initialize(uint32_t magic, uint32_t infoAddress) {
    bootInfo = nullptr;
    fb = {};

    if (magic != MULTIBOOT2_BOOT_MAGIC || !infoAddress)
        return false;

    const auto* info = reinterpret_cast<const Info*>(infoAddress);
    if (info->totalSize < sizeof(Info) + sizeof(Tag) ||
        info->totalSize > 16u * 1024u * 1024u ||
        infoAddress > 0xFFFFFFFFu - info->totalSize)
        return false;

    const uint8_t* base = reinterpret_cast<const uint8_t*>(info);
    uint32_t offset = sizeof(Info);
    bool foundEnd = false;

    while (offset <= info->totalSize &&
           sizeof(Tag) <= info->totalSize - offset) {
        const auto* tag = reinterpret_cast<const Tag*>(base + offset);
        if (tag->size < sizeof(Tag) ||
            tag->size > info->totalSize - offset)
            return false;

        if (tag->type == MULTIBOOT2_TAG_END) {
            if (tag->size != 8)
                return false;
            foundEnd = true;
            break;
        }

        if (tag->type == MULTIBOOT2_TAG_FRAMEBUFFER &&
            tag->size >= sizeof(FramebufferTag)) {
            const auto* source = reinterpret_cast<const FramebufferTag*>(tag);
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
    return true;
}

const Info* information() {
    return bootInfo;
}

const Framebuffer* framebuffer() {
    return bootInfo ? &fb : nullptr;
}

// Recovery intentionally uses VGA text mode and does not map a framebuffer.
bool mapFramebuffer() {
    return bootInfo != nullptr;
}
}
