#pragma once

#include <stdint.h>
#include "DisplayHDMI.hpp"

// Display is the hardware-independent display manager. Terminal and other
// callers use this API instead of talking to a specific display backend.
class Display {
public:
    enum class Backend : uint8_t {
        None,
        Auto,
        Framebuffer,
        VGATextMode
    };

    static bool initialize(Backend preference = Backend::Auto);
    static bool isInitialized();
    static Backend getBackend();

    // Pixel dimensions. VGA text mode reports its logical 8x16 dimensions.
    static uint32_t getWidth();
    static uint32_t getHeight();
    static uint32_t getColumns();
    static uint32_t getRows();
    static uint32_t getCellWidth();
    static uint32_t getCellHeight();
    static bool setTextScale(uint8_t scaleX, uint8_t scaleY);
    static uint8_t getTextScaleX();
    static uint8_t getTextScaleY();
    static uint32_t getPitch();
    static uint8_t getBitsPerPixel();

    // Text-cell operations. x/y are character-cell coordinates.
    static void drawCharacter(uint32_t x, uint32_t y, char character,
                              Color3 foreground, Color3 background);
    static void scrollUp(uint32_t rows, Color3 background);
    static void clear(Color3 color);

    // Pixel operations are available when the active backend is framebuffer.
    static void setPixel(uint32_t x, uint32_t y, Color3 color);
    static void fillRect(int x, int y, uint32_t width, uint32_t height,
                         Color3 color);
};
