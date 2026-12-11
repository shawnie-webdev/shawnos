#include <cstdint>
#include "Terminal.hpp"
#include "Display.hpp"
#include "DisplayHDMI.hpp"

class Display {
private:
    static inline DisplayHDMI hdmi;

public:
    static inline bool useTextVGA = false;
    static void initialize() {
        if (useTextVGA) {
            Terminal::initialize();
        } else {
            hdmi.initialize();
        }
    }

    static void write(auto text) {
        if (useTextVGA) {
            Terminal::write(text);
        } else {
            asm volatile("int $0x30");
        }
    };

    static void setPixel(Vector2u position, Color3 color) {
        if (!useTextVGA) {
            hdmi.setPixelRGB(position.x, position.y, color);
        } else {
            asm volatile("int $0x30");
        }
    };

    static void line(Vector2u from, Vector2u to, Color3 color);
    // do some Bresenham's line function thing

    static void poly(const Vector2u points[], uint32_t count, Color3 color) {
        if (!useTextVGA) {
            for (int i = 1; i < sizeof(point)-1; i++) {
                line(points[i], points[i-1], color);
            }
        } else {
            asm volatile("int $0x30");
        }
    };
};