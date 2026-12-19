#include "drivers/__init__.hpp"
#include "filesystem/Filesystem.hpp"
#include "RecoveryEnvironment.hpp"
#include <cstddef> // Guaranteed in freestanding C++
#include "libc/String.hpp"
#include "regular_session/libc/Registry.hpp"

using namespace ShawnOS;
using namespace Drivers;

namespace {
    constexpr uint32_t strlen(const char* str) {
        if (!str) return 0; // Safety check for nullptr

        uint32_t len = 0;
        while (str[len] != '\0') {
            ++len;
        }
        return len;
    }

    void drawHeader(const char* text) {
        Terminal::setCursor(0, 0);
        uint32_t cols = Display::getColumns();

        Terminal::setBackgroundColor(16777215);

        for (uint32_t i = 0; i < cols-1; i++) Terminal::write(" ");
        Terminal::setCursor( ( cols/2 - strlen(text)/2 )-1, 0);
        Terminal::write(text);
        Terminal::setCursor(0, 1);

        Terminal::setBackgroundColor(0);
        for (uint32_t i = 0; i < cols-1; i++) Terminal::write("=");
        Terminal::write("");

        Terminal::setBackgroundColor(0);
        Terminal::setForegroundColor(16777215);

        Terminal::setCursor(0, Display::getRows()-1);
        for (uint32_t i = 0; i < cols-1; i++) Terminal::write(" ");
        Terminal::setCursor(0, Display::getRows()-1);
        Terminal::write("[UP/DOWN] - Navigate | [ENTER] - Choose                   ");

        Terminal::setBackgroundColor(5263615);
        Terminal::setForegroundColor(0);
    }

    void drawList(uint8_t x, uint8_t y, StringList options, uint8_t select, uint8_t width, uint8_t height) {
        //draw bounding box
        Terminal::setBackgroundColor(550815);
        for (uint32_t dx = x; dx < x+width-1; ++dx) {
            for (uint32_t dy = y; dy < y+height-1; ++dy) {
                Terminal::setCursor(dx, dy);
                Terminal::write("");
            }
        }

        // draw options
        for (uint32_t item = 0; item < options.size()-1; item++) {
            Terminal::setCursor(x, y+item);
            if (item == select) {
                Terminal::setBackgroundColor(16777215); // white
            } else {
                Terminal::setBackgroundColor(550815); //regular
            }

            Terminal::write(options[item].c_str());
        }

    }

    int optionMenu(uint8_t x, uint8_t y, StringList options) {
        bool enterPressed = false;

        uint8_t width = 0;
        uint8_t height = 0;
        for (int i = 0; i < options.size(); i++) {
            if (options[i].length() > width) width = options[i].length();
            height = i;
        }

        uint8_t select = 0;
        drawList(x, y, options, select, width, height);

        while (!enterPressed) {
            switch (Keyboard::readEvent().type) {
                case KeyEventType::None:
                    break;
                case KeyEventType::ArrowDown:
                    if (select > 0) {select--;}
                    drawList(x, y, options, select, width, height);
                    break;
                case KeyEventType::ArrowUp:
                    if (select < options.size()) {select++;}
                    drawList(x, y, options, select, width, height);
                    break;
            }
        }
        return select;
    }

    void showHomepage() {
        Terminal::setCursor(0, 0);
        drawHeader("Recovery/");

        String optionsClean;
        optionsClean.append("Filesystem check/System integrity check/Driver fix/Diagnose system/Return to GRUB");

        optionMenu(2, 5, optionsClean.split("/"));

    }
}

void launchRecovEnv() {
    Terminal::setBackgroundColor(5263615);
    Terminal::setForegroundColor(0);
    Terminal::clear();

    showHomepage();
}
