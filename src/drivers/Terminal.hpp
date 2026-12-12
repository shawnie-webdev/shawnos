#pragma once

class Terminal {
public:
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
