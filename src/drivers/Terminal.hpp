#pragma once

class Terminal {
public:
    static void write(const char* text);
    static void write(char character);
    static void write(int number);

    static void setCursor(int x, int y);
    static void clear();
};
