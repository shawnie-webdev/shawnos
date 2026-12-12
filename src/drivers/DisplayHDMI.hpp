#pragma once

#include <stdint.h>

struct Color3 {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

// Framebuffer-backed display driver. The name is retained for compatibility;
// this driver operates on the Multiboot2 linear framebuffer, not HDMI registers.
class DisplayHDMI {
public:
    static bool initialize();
    static bool isInitialized();

    static uint32_t getWidth();
    static uint32_t getHeight();
    static uint8_t getBitsPerPixel();
    static uint32_t getPitch();

    static bool isValidPos(int x, int y);
    static uint32_t getPixelAddress(uint32_t x, uint32_t y);

    static void setPixelRGB(uint32_t x, uint32_t y, Color3 color);
    static void fillRect(int x, int y, uint32_t width, uint32_t height, Color3 color);
    static void drawCharacter(int x, int y, char character, Color3 foreground, Color3 background,
                       uint8_t scaleX = 1, uint8_t scaleY = 1);
    static void drawText(int x, int y, const char* text, Color3 foreground, Color3 background);
    static void clear(Color3 color);
    static void scrollUp(uint32_t pixelRows, Color3 background);
};
