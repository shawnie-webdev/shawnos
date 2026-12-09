#pragma once

class Terminal {
public:
    void write(const char* text);
    void write(char character);
    void write(int number);

    void setCursor(int x, int y);
};