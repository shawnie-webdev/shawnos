#pragma once
#include "DisplayHDMI.hpp"

class Terminal {
public:
    static inline Color3 TERMINAL_BACKGROUND = { 8, 12, 10 };
    static inline Color3 TERMINAL_FOREGROUND = { 190, 235, 195 };

    static bool initialize();
    static bool setFontSize(int scale);
    static bool setScaleX(int scale);
    static bool setScaleY(int scale);
    static void write(const char* text);
    static void write(char character);
    static void write(int number);

    // Coordinates are character cells, not framebuffer pixels.
    static void setCursor(int x, int y);
    static void clear();
};
