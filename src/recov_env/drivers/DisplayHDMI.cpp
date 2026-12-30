#include "../../regular_session/drivers/DisplayHDMI.hpp"
#include "../../regular_session/boot/Multiboot2.hpp"
#include "../../regular_session/drivers/Font8x8.hpp"
#include <stdint.h>

#include "../../regular_session/libc/Registry.hpp"
#include "__init__.hpp"

using namespace ShawnOS;

namespace {
volatile uint8_t* framebufferAddress = nullptr;
uint8_t framebufferBpp = 0;
uint8_t bytesPerPixel = 0;
uint32_t framebufferPitch = 0;
uint32_t framebufferWidth = 0;
uint32_t framebufferHeight = 0;

uint8_t redPosition = 0;
uint8_t greenPosition = 0;
uint8_t bluePosition = 0;
uint8_t redSize = 0;
uint8_t greenSize = 0;
uint8_t blueSize = 0;

bool displayReady = false;

uint32_t scaleChannel(uint8_t value, uint8_t bits) {
    const uint32_t maximum = (1u << bits) - 1u;
    return (static_cast<uint32_t>(value) * maximum + 127u) / 255u;
}

uint32_t packColor(Color3 color) {
    const uint32_t red = scaleChannel(color.r, redSize);
    const uint32_t green = scaleChannel(color.g, greenSize);
    const uint32_t blue = scaleChannel(color.b, blueSize);

    return (red << redPosition) |
           (green << greenPosition) |
           (blue << bluePosition);
}
}

bool DisplayHDMI::initialize() {
    displayReady = false;
    framebufferAddress = nullptr;

    const auto* fb = ShawnOS::Boot::framebuffer();
    if (!fb || !fb->pixels || !fb->hasRGBInfo || fb->type != 1)
        return false;

    if (fb->bpp != 24 && fb->bpp != 32)
        return false;

    const uint8_t pixelBytes = static_cast<uint8_t>(fb->bpp / 8);
    if (fb->width == 0 || fb->height == 0 ||
        fb->pitch < static_cast<uint64_t>(fb->width) * pixelBytes)
        return false;

    const auto& rgb = fb->rgb;
    if (rgb.redMaskSize == 0 || rgb.greenMaskSize == 0 ||
        rgb.blueMaskSize == 0 || rgb.redMaskSize > 8 ||
        rgb.greenMaskSize > 8 || rgb.blueMaskSize > 8)
        return false;

    if (static_cast<unsigned>(rgb.redPosition) + rgb.redMaskSize > fb->bpp ||
        static_cast<unsigned>(rgb.greenPosition) + rgb.greenMaskSize > fb->bpp ||
        static_cast<unsigned>(rgb.bluePosition) + rgb.blueMaskSize > fb->bpp)
        return false;

    framebufferAddress = fb->pixels;
    framebufferBpp = fb->bpp;
    bytesPerPixel = pixelBytes;
    framebufferPitch = fb->pitch;
    framebufferWidth = fb->width;
    framebufferHeight = fb->height;

    redPosition = rgb.redPosition;
    greenPosition = rgb.greenPosition;
    bluePosition = rgb.bluePosition;
    redSize = rgb.redMaskSize;
    greenSize = rgb.greenMaskSize;
    blueSize = rgb.blueMaskSize;

    // add registry keys
    Key key{};
    key.type = KeyType::ROKey;
    key.valueType = RegistryValueType::Integer;

    key.key = "display/hdmi/redpos";
    key.dataint = redPosition;
    dreg.attach(key);

    key.key = "display/hdmi/bluepos";
    key.dataint = bluePosition;
    dreg.attach(key);

    key.key = "display/hdmi/greenpos";
    key.dataint = greenPosition;
    dreg.attach(key);

    key.key = "display/hdmi/redwidth";
    key.dataint = redSize;
    dreg.attach(key);

    key.key = "display/hdmi/bluewidth";
    key.dataint = blueSize;
    dreg.attach(key);

    key.key = "display/hdmi/greenwidth";
    key.dataint = greenSize;
    dreg.attach(key);

    displayReady = true;
    return true;
}

bool DisplayHDMI::isInitialized() {
    return displayReady;
}

uint32_t DisplayHDMI::getWidth() {
    return framebufferWidth;
}

uint32_t DisplayHDMI::getHeight() {
    return framebufferHeight;
}

uint32_t DisplayHDMI::getPitch() {
    return framebufferPitch;
}

uint8_t DisplayHDMI::getBitsPerPixel() {
    return framebufferBpp;
}

bool DisplayHDMI::isValidPos(int x, int y) {
    return displayReady && x >= 0 && y >= 0 &&
           static_cast<uint32_t>(x) < framebufferWidth &&
           static_cast<uint32_t>(y) < framebufferHeight;
}

uint32_t DisplayHDMI::getPixelAddress(uint32_t x, uint32_t y) {
    if (!displayReady || x >= framebufferWidth || y >= framebufferHeight)
        return 0;

    const uint64_t offset =
        static_cast<uint64_t>(y) * framebufferPitch +
        static_cast<uint64_t>(x) * bytesPerPixel;

    return offset <= 0xFFFFFFFFull ? static_cast<uint32_t>(offset) : 0;
}

void DisplayHDMI::setPixelRGB(uint32_t x, uint32_t y, Color3 color) {
    if (!displayReady || x >= framebufferWidth || y >= framebufferHeight)
        return;

    const uint64_t offset =
        static_cast<uint64_t>(y) * framebufferPitch +
        static_cast<uint64_t>(x) * bytesPerPixel;

    const uint32_t packed = packColor(color);
    for (uint8_t i = 0; i < bytesPerPixel; ++i)
        framebufferAddress[offset + i] =
            static_cast<uint8_t>((packed >> (i * 8u)) & 0xFFu);
}

void DisplayHDMI::fillRect(
    int x, int y, uint32_t width, uint32_t height, Color3 color
) {
    if (!displayReady || width == 0 || height == 0)
        return;

    const int64_t leftCandidate = x;
    const int64_t topCandidate = y;
    const int64_t rightCandidate = leftCandidate + width;
    const int64_t bottomCandidate = topCandidate + height;

    const int64_t left = leftCandidate < 0 ? 0 : leftCandidate;
    const int64_t top = topCandidate < 0 ? 0 : topCandidate;
    const int64_t right = rightCandidate > framebufferWidth
        ? framebufferWidth : rightCandidate;
    const int64_t bottom = bottomCandidate > framebufferHeight
        ? framebufferHeight : bottomCandidate;

    if (left >= right || top >= bottom)
        return;

    for (uint32_t py = static_cast<uint32_t>(top);
         py < static_cast<uint32_t>(bottom); ++py) {
        for (uint32_t px = static_cast<uint32_t>(left);
             px < static_cast<uint32_t>(right); ++px) {
            setPixelRGB(px, py, color);
        }
    }
}

void DisplayHDMI::drawCharacter(
    int x, int y, char character, Color3 foreground, Color3 background,
    uint8_t scaleX, uint8_t scaleY
) {
    if (!displayReady)
        return;

    const uint8_t glyphIndex = static_cast<uint8_t>(character);
    const uint8_t* glyph = font8x8_basic[glyphIndex];

    for (uint32_t row = 0; row < 8; ++row) {
        const uint8_t bits = glyph[row];
        for (uint32_t column = 0; column < 8; ++column) {
            const bool set = (bits & (1u << column)) != 0;
            const uint32_t sx = scaleX ? scaleX : 1, sy = scaleY ? scaleY : 1;
            const int px = x + static_cast<int>(column * sx);
            const int py = y + static_cast<int>(row * sy);
            for (uint32_t dy = 0; dy < sy; ++dy) for (uint32_t dx = 0; dx < sx; ++dx) {
                const int ox = px + static_cast<int>(dx), oy = py + static_cast<int>(dy);
                if (ox >= 0 && oy >= 0 && static_cast<uint32_t>(ox) < framebufferWidth && static_cast<uint32_t>(oy) < framebufferHeight)
                    setPixelRGB(static_cast<uint32_t>(ox), static_cast<uint32_t>(oy), set ? foreground : background);
            }
        }
    }
}

void DisplayHDMI::drawText(
    int x, int y, const char* text, Color3 foreground, Color3 background
) {
    if (!text)
        return;

    int cursorX = x;
    int cursorY = y;

    while (*text) {
        if (*text == '\n') {
            cursorX = x;
            cursorY += 8;
        } else if (*text == '\r') {
            cursorX = x;
        } else {
            drawCharacter(cursorX, cursorY, *text, foreground, background);
            cursorX += 8;
        }
        ++text;
    }
}

void DisplayHDMI::clear(Color3 color) {
    if (!displayReady || !framebufferAddress)
        return;

    // Convert the RGB color to the framebuffer's pixel format once.
    const uint32_t packed = packColor(color);
    const uint8_t pixel0 = static_cast<uint8_t>(packed & 0xFFu);
    const uint8_t pixel1 = static_cast<uint8_t>((packed >> 8u) & 0xFFu);
    const uint8_t pixel2 = static_cast<uint8_t>((packed >> 16u) & 0xFFu);
    const uint8_t pixel3 = static_cast<uint8_t>((packed >> 24u) & 0xFFu);

    // Use the real pitch for each row; it may include padding.
    for (uint32_t y = 0; y < framebufferHeight; ++y) {
        volatile uint8_t* row =
            framebufferAddress + static_cast<uint64_t>(y) * framebufferPitch;

        for (uint32_t x = 0; x < framebufferWidth; ++x) {
            volatile uint8_t* pixel =
                row + static_cast<uint64_t>(x) * bytesPerPixel;

            pixel[0] = pixel0;
            pixel[1] = pixel1;
            pixel[2] = pixel2;

            if (bytesPerPixel == 4)
                pixel[3] = pixel3;
        }
    }
}

void DisplayHDMI::scrollUp(uint32_t pixelRows, Color3 background) {
    if (!displayReady || pixelRows == 0)
        return;

    if (pixelRows >= framebufferHeight) {
        clear(background);
        return;
    }

    const uint64_t bytesToMove =
        static_cast<uint64_t>(framebufferHeight - pixelRows) * framebufferPitch;
    const uint64_t sourceOffset =
        static_cast<uint64_t>(pixelRows) * framebufferPitch;

    for (uint64_t i = 0; i < bytesToMove; ++i)
        framebufferAddress[i] = framebufferAddress[sourceOffset + i];

    fillRect(0, static_cast<int>(framebufferHeight - pixelRows),
             framebufferWidth, pixelRows, background);
}
