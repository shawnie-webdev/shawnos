
#include "../boot/Multiboot2.hpp"
#include <stdint.h>

using namespace ShawnOS::Boot;

struct Color3 {
    uint8_t r, g, b;
};

class DisplayHDMI {
private:
    volatile uint8_t* address = nullptr;

    uint8_t bpp = 0;
    uint32_t pitch = 0;
    uint32_t width = 0;
    uint32_t height = 0;

    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;

    uint8_t redSize = 0;
    uint8_t greenSize = 0;
    uint8_t blueSize = 0;

public:
    bool initialize() {
        const auto* fb = framebuffer();

        if (!fb || !fb->pixels)
            return false;

        address = fb->pixels;

        bpp = fb->bpp;
        pitch = fb->pitch;
        width = fb->width;
        height = fb->height;

        red = fb->rgb.redPosition;
        green = fb->rgb.greenPosition;
        blue = fb->rgb.bluePosition;

        redSize = fb->rgb.redMaskSize;
        greenSize = fb->rgb.greenMaskSize;
        blueSize = fb->rgb.blueMaskSize;

        if (bpp != 24 && bpp != 32)
            return false;

        if (fb->type != 1)
            return false;

        if (redSize == 0 || greenSize == 0 || blueSize == 0 ||
            redSize > 8 || greenSize > 8 || blueSize > 8)
            return false;

        if (red + redSize > bpp ||
            green + greenSize > bpp ||
            blue + blueSize > bpp)
            return false;

        return true;
    }

    bool isValidPos(int x, int y) const {
        return x >= 0 && x < static_cast<int>(width) &&
               y >= 0 && y < static_cast<int>(height);
    }

    uint32_t getPixelAddress(uint32_t x, uint32_t y) const {
        return (y * pitch) + (x * (bpp / 8));
    }

    void setBit(volatile uint8_t* pixels,
                uint32_t bitIndex, bool value) {
        uint32_t byteIndex = bitIndex / 8;
        uint8_t bitOffset = bitIndex % 8;

        uint8_t mask = static_cast<uint8_t>(1u << bitOffset);

        if (value)
            pixels[byteIndex] |= mask;
        else
            pixels[byteIndex] &= static_cast<uint8_t>(~mask);
    }

    void setPixelRGB(uint32_t x, uint32_t y, Color3 color) {
        if (!address || !isValidPos(x, y))
            return;

        uint32_t pixelOffset = getPixelAddress(x, y);

        // Convert 8-bit color channels to their framebuffer bit widths.
        uint32_t r = (color.r * ((1u << redSize) - 1)) / 255;
        uint32_t g = (color.g * ((1u << greenSize) - 1)) / 255;
        uint32_t b = (color.b * ((1u << blueSize) - 1)) / 255;

        // Assemble the pixel according to the framebuffer's RGB positions.
        uint32_t pixel =
            (r << red) |
            (g << green) |
            (b << blue);

        // Write the pixel in little-endian byte order (x86).
        uint8_t bytesPerPixel = bpp / 8;

        for (uint8_t i = 0; i < bytesPerPixel; i++) {
            address[pixelOffset + i] =
                static_cast<uint8_t>(pixel >> (i * 8));
        }
    }
};

/* TODO
* 1. Stage 1 — Framebuffer initialization

Get the framebuffer information from GRUB and initialize the framebuffer driver.
2. Stage 2 — Pixel operations

Implement putPixel(), clear(), drawRect(), drawLine().
3. Stage 3 — Font rendering

Implement a PSF2 loader and drawChar() / drawText().
4. Stage 4 — Graphics terminal

Replace your VGA terminal with a framebuffer-backed terminal while preserving its existing API where practical.
5. Stage 5 — Double buffering

Render into a RAM buffer and copy the completed frame to the framebuffer to reduce flickering.
6. Stage 6 — Graphical environment

Build windows, buttons, mouse support, and eventually a desktop.

*/