#pragma once
#include "DisplayHDMI.hpp"

class Terminal {
public:
    // Public colors are useful to kernel diagnostics; normal changes should
    // go through the setters so the registry and screen stay synchronized.
    static inline Color3 TERMINAL_BACKGROUND = { 8, 12, 10 };
    static inline Color3 TERMINAL_FOREGROUND = { 190, 235, 195 };

    static bool initialize();
    static bool setFontSize(int scale);
    static bool setScaleX(int scale);
    static bool setScaleY(int scale);
    static bool setForegroundColor(int rgb);
    static bool setBackgroundColor(int rgb);

    // Switch to the fixed, high-contrast kernel-panic palette and clear the
    // display. This deliberately does not modify the user's saved registry.
    static void panicScreen();

    // ANSI CSI sequences are interpreted by default; pass false for raw text.
    static void write(const char* text, bool useANSI = true);
    static void write(char character);
    static void write(int number);

    // Coordinates are character cells, not framebuffer pixels.
    static void setCursor(int x, int y);
    static void clear();
};
