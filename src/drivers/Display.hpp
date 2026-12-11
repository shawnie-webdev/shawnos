#pragma once
#include <cstdint>

#include "DisplayHDMI.hpp"
#include "../datatypes.hpp"

class Display {
public:
    static inline bool useTextVGA = false;
    static void initialize();

    /* text mode info */
    static void write(const char* text);
    static void write(char character);
    static void write(int number);

    /* hdmi display mode */
    static void setPixel(Vector2u position, Color3 color);
    static void line(Vector2u from, Vector2u to, Color3 color);
    static void poly(const Vector2u* points, uint32_t count, Color3 color);
    static void fill(Vector3u<uint8_t> color);
};
