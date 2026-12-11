#pragma once

#include <stdint.h>

namespace ShawnOS::Boot {

constexpr uint32_t MULTIBOOT2_BOOT_MAGIC = 0x36D76289u;
constexpr uint32_t MULTIBOOT2_TAG_END = 0;
constexpr uint32_t MULTIBOOT2_TAG_MODULE = 3;
constexpr uint32_t MULTIBOOT2_TAG_MEMORY_MAP = 6;
constexpr uint32_t MULTIBOOT2_TAG_FRAMEBUFFER = 8;

struct __attribute__((packed)) Info {
    uint32_t totalSize;
    uint32_t reserved;
};

struct __attribute__((packed)) Tag {
    uint32_t type;
    uint32_t size;
};

struct __attribute__((packed)) FramebufferTag {
    Tag tag;
    uint64_t address;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;
    uint8_t bpp;
    uint8_t type;
    uint16_t reserved;
};

struct __attribute__((packed)) RGBInfo {
    uint8_t redPosition;
    uint8_t redMaskSize;
    uint8_t greenPosition;
    uint8_t greenMaskSize;
    uint8_t bluePosition;
    uint8_t blueMaskSize;
};

struct Framebuffer {
    uint64_t physicalAddress;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;
    uint8_t bpp;
    uint8_t type;
    RGBInfo rgb;
    bool hasRGBInfo;
    volatile uint8_t* pixels;
};

bool initialize(uint32_t magic, uint32_t infoAddress);
const Info* information();
const Framebuffer* framebuffer();
bool mapFramebuffer();

}
