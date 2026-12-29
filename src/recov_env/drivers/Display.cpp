#include "../../regular_session/drivers/Display.hpp"
#include "../../regular_session/libc/Registry.hpp"
#include <stdint.h>
#include <algorithm>

namespace {
constexpr uint32_t VGA_COLUMNS = 80;
constexpr uint32_t VGA_ROWS = 25;
constexpr uint32_t VGA_CELL_WIDTH = 8;
constexpr uint32_t VGA_CELL_HEIGHT = 16;
constexpr uintptr_t VGA_MEMORY = 0xB8000;

Display::Backend activeBackend = Display::Backend::None;
uint8_t textScaleX = 1;
uint8_t textScaleY = 1;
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

int regPixelWidth() { return static_cast<int>(Display::getWidth()); }
int regPixelHeight() { return static_cast<int>(Display::getHeight()); }
int regTextColumns() { return static_cast<int>(Display::getColumns()); }
int regTextRows() { return static_cast<int>(Display::getRows()); }
int regCurrentMode() { return static_cast<int>(Display::getBackend()); }
int regBitsPerPixel() { return static_cast<int>(Display::getBitsPerPixel()); }
int regPitch() { return static_cast<int>(Display::getPitch()); }
int regInitialized() { return Display::isInitialized() ? 1 : 0; }
int regFramebufferActive() {
    return Display::getBackend() == Display::Backend::Framebuffer ? 1 : 0;
}

void registerDisplayKeys() {
    using namespace ShawnOS;

    Key key{};
    key.type = KeyType::ROKey;
    key.valueType = RegistryValueType::IntegerGetter;

    key.key = "display/pixel-width";
    key.dataintGetter = regPixelWidth;
    dreg.attach(key);

    key.key = "display/pixel-height";
    key.dataintGetter = regPixelHeight;
    dreg.attach(key);

    key.key = "display/text-cols";
    key.dataintGetter = regTextColumns;
    dreg.attach(key);

    key.key = "display/text-rows";
    key.dataintGetter = regTextRows;
    dreg.attach(key);

    // Numeric Backend values: None=0, Auto=1, Framebuffer=2, VGATextMode=3.
    key.key = "display/currentdispmode";
    key.dataintGetter = regCurrentMode;
    dreg.attach(key);

    key.key = "display/framebuffer/bpp";
    key.dataintGetter = regBitsPerPixel;
    dreg.attach(key);

    key.key = "display/framebuffer/pitch";
    key.dataintGetter = regPitch;
    dreg.attach(key);

    key.key = "display/initialized";
    key.dataintGetter = regInitialized;
    dreg.attach(key);

    key.key = "display/framebuffer/active";
    key.dataintGetter = regFramebufferActive;
    dreg.attach(key);
}
}

bool Display::initialize(Backend preference) {
    activeBackend = Backend::None;

    if (preference == Backend::Auto || preference == Backend::Framebuffer) {
        if (DisplayHDMI::initialize()) {
            activeBackend = Backend::Framebuffer;
            registerDisplayKeys();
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
        registerDisplayKeys();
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
        ? DisplayHDMI::getWidth() / std::max(Display::getCellWidth(), 1u) : VGA_COLUMNS;
}

uint32_t Display::getRows() {
    return activeBackend == Backend::Framebuffer
        ? DisplayHDMI::getHeight() / std::max(Display::getCellHeight(), 1u) : VGA_ROWS;
}

uint32_t Display::getCellWidth() {
    return activeBackend == Backend::Framebuffer ? 8u * textScaleX : VGA_CELL_WIDTH;
}
uint32_t Display::getCellHeight() {
    return activeBackend == Backend::Framebuffer ? 8u * textScaleY : VGA_CELL_HEIGHT;
}

bool Display::setTextScale(uint8_t sx, uint8_t sy) {
    if (sx < 1 || sx > 4 || sy < 1 || sy > 4) return false;
    if (activeBackend == Backend::VGATextMode && (sx != 1 || sy != 1)) return false;
    textScaleX = sx; textScaleY = sy; return true;
}
uint8_t Display::getTextScaleX() { return textScaleX; }
uint8_t Display::getTextScaleY() { return textScaleY; }

uint32_t Display::getPitch() {
    return activeBackend == Backend::Framebuffer
        ? DisplayHDMI::getPitch() : VGA_COLUMNS * sizeof(uint16_t);
}

uint8_t Display::getBitsPerPixel() {
    return activeBackend == Backend::Framebuffer
        ? DisplayHDMI::getBitsPerPixel() : 16u;
}

void Display::drawCharacter(uint32_t x, uint32_t y, char character,
                            Color3 foreground, Color3 background) {
    if (activeBackend == Backend::Framebuffer) {
        DisplayHDMI::drawCharacter(
            static_cast<int>(x * getCellWidth()), static_cast<int>(y * getCellHeight()),
            character, foreground, background, textScaleX, textScaleY);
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
        DisplayHDMI::scrollUp(rowCount * getCellHeight(), background);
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
