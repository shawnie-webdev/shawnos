#include <stdint.h>

struct Color3 {
    uint8_t r, g, b;
};

class DisplayHDMI {
private:
    volatile uint8_t* address;

    uint8_t bpp;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;

    uint8_t red;
    uint8_t green;
    uint8_t blue;

    uint8_t redSize;
    uint8_t greenSize;
    uint8_t blueSize;

public:
    bool initialize();
    bool isValidPos(int x, int y);
    uint32_t getPixelAddress(uint32_t x, uint32_t y);
    void setBit(volatile uint8_t* pixels, uint32_t bitIndex, bool value);
    void setPixelRGB(uint32_t x, uint32_t y, Color3 color);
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