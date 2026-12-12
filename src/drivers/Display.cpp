#include "Display.hpp"
#include <stdint.h>

namespace {
constexpr uint32_t VGA_COLUMNS = 80;
constexpr uint32_t VGA_ROWS = 25;
constexpr uint32_t VGA_CELL_WIDTH = 8;
constexpr uint32_t VGA_CELL_HEIGHT = 16;
constexpr uintptr_t VGA_MEMORY = 0xB8000;

Display::Backend activeBackend = Display::Backend::None;
volatile uint16_t* vgaMemory =
    reinterpret_cast<volatile uint16_t*>(VGA_MEMORY);

uint8_t toVgaColor(Color3 color) {
    // VGA's standard 16-color RGBI palette, selected by nearest RGB value.
    static const uint8_t palette[16][3] = {
        {0,0,0}, {0,0,170}, {0,170,0}, {0,170,170},
        {170,0,0}, {170,0,170}, {170,85,0}, {170,170,170},
        {85,85,85}, {85,85,255}, {85,255,85}, {85,255,255},
        {255,85,85}, {255,85,255}, {255,255,85}, {255,255,255}
    };

    uint32_t bestDistance = 0xFFFFFFFFu;
    uint8_t best = 7;
    for (uint8_t i = 0; i < 16; ++i) {
        const int dr = static_cast<int>(color.r) - palette[i][0];
        const int dg = static_cast<int>(color.g) - palette[i][1];
        const int db = static_cast<int>(color.b) - palette[i][2];
        const uint32_t distance =
            static_cast<uint32_t>(dr * dr + dg * dg + db * db);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
    }
    return best;
}

uint8_t vgaAttribute(Color3 foreground, Color3 background) {
    const uint8_t fg = toVgaColor(foreground);
    const uint8_t bg = toVgaColor(background);
    return static_cast<uint8_t>((bg << 4) | fg);
}

void clearVGA(Color3 color) {
    const uint16_t cell = static_cast<uint16_t>(
        (static_cast<uint16_t>(vgaAttribute(color, color)) << 8) | ' ');
    for (uint32_t i = 0; i < VGA_COLUMNS * VGA_ROWS; ++i)
        vgaMemory[i] = cell;
}
}

bool Display::initialize(Backend preference) {
    activeBackend = Backend::None;

    if (preference == Backend::Auto || preference == Backend::Framebuffer) {
        if (DisplayHDMI::initialize()) {
            activeBackend = Backend::Framebuffer;
            return true;
        }
        if (preference == Backend::Framebuffer)
            return false;
    }

    if (preference == Backend::Auto || preference == Backend::VGATextMode) {
        // This backend assumes the bootloader left the machine in VGA text
        // mode. It writes the conventional color text buffer at 0xB8000.
        vgaMemory = reinterpret_cast<volatile uint16_t*>(VGA_MEMORY);
        activeBackend = Backend::VGATextMode;
        clearVGA({0, 0, 0});
        return true;
    }

    return false;
}

bool Display::isInitialized() {
    return activeBackend != Backend::None;
}

Display::Backend Display::getBackend() {
    return activeBackend;
}

uint32_t Display::getWidth() {
    return activeBackend == Backend::Framebuffer
        ? DisplayHDMI::getWidth() : VGA_COLUMNS * VGA_CELL_WIDTH;
}

uint32_t Display::getHeight() {
    return activeBackend == Backend::Framebuffer
        ? DisplayHDMI::getHeight() : VGA_ROWS * VGA_CELL_HEIGHT;
}

uint32_t Display::getColumns() {
    return activeBackend == Backend::Framebuffer
        ? DisplayHDMI::getWidth() / 8u : VGA_COLUMNS;
}

uint32_t Display::getRows() {
    return activeBackend == Backend::Framebuffer
        ? DisplayHDMI::getHeight() / 8u : VGA_ROWS;
}

void Display::drawCharacter(uint32_t x, uint32_t y, char character,
                            Color3 foreground, Color3 background) {
    if (activeBackend == Backend::Framebuffer) {
        DisplayHDMI::drawCharacter(
            static_cast<int>(x * 8u), static_cast<int>(y * 8u),
            character, foreground, background);
        return;
    }

    if (activeBackend == Backend::VGATextMode &&
        x < VGA_COLUMNS && y < VGA_ROWS) {
        const uint8_t attribute = vgaAttribute(foreground, background);
        vgaMemory[y * VGA_COLUMNS + x] =
            static_cast<uint16_t>((static_cast<uint16_t>(attribute) << 8) |
                                  static_cast<uint8_t>(character));
    }
}

void Display::scrollUp(uint32_t rowCount, Color3 background) {
    if (rowCount == 0 || activeBackend == Backend::None)
        return;

    if (activeBackend == Backend::Framebuffer) {
        DisplayHDMI::scrollUp(rowCount * 8u, background);
        return;
    }

    if (rowCount >= VGA_ROWS) {
        clear(background);
        return;
    }

    for (uint32_t y = 0; y < VGA_ROWS - rowCount; ++y) {
        for (uint32_t x = 0; x < VGA_COLUMNS; ++x)
            vgaMemory[y * VGA_COLUMNS + x] =
                vgaMemory[(y + rowCount) * VGA_COLUMNS + x];
    }

    const uint16_t blank = static_cast<uint16_t>(
        (static_cast<uint16_t>(vgaAttribute(background, background)) << 8) | ' ');
    for (uint32_t y = VGA_ROWS - rowCount; y < VGA_ROWS; ++y) {
        for (uint32_t x = 0; x < VGA_COLUMNS; ++x)
            vgaMemory[y * VGA_COLUMNS + x] = blank;
    }
}

void Display::clear(Color3 color) {
    if (activeBackend == Backend::Framebuffer) {
        DisplayHDMI::clear(color);
    } else if (activeBackend == Backend::VGATextMode) {
        clearVGA(color);
    }
}

void Display::setPixel(uint32_t x, uint32_t y, Color3 color) {
    if (activeBackend == Backend::Framebuffer)
        DisplayHDMI::setPixelRGB(x, y, color);
}

void Display::fillRect(int x, int y, uint32_t width, uint32_t height,
                       Color3 color) {
    if (activeBackend == Backend::Framebuffer)
        DisplayHDMI::fillRect(x, y, width, height, color);
}
