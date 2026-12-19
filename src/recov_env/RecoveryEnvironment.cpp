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

    void drawList(uint32_t x, uint32_t y, const StringList& options,
                  uint32_t select, uint32_t width) {
        const uint32_t rows = Display::getRows();
        const uint32_t columns = Display::getColumns();
        if (x >= columns || y >= rows)
            return;

        if (width > columns - x)
            width = columns - x;

        const uint32_t visibleItems =
            options.size() < rows - y ? options.size() : rows - y;

        for (uint32_t item = 0; item < visibleItems; ++item) {
            const bool selected = item == select;
            Terminal::setBackgroundColor(selected ? 0xFFFFFF : 0x0d2361);
            Terminal::setForegroundColor(selected ? 0x000000 : 0xFFFFFF);
            Terminal::setCursor(static_cast<int>(x), static_cast<int>(y + item));

            String option;
            option.append(options[item].c_str());
            option.pop();
            Terminal::write(option.c_str());
        }

        // this part here tries to cover out that weird white thing
        // its not doing that ig
        Terminal::setBackgroundColor(0x00FFAA); // changed color to see where it's putting it
        for (uint32_t cleany = 0; cleany < options.size(); ++cleany) {
            Terminal::setCursor(static_cast<int>(x+width+1), static_cast<int>(y + cleany));
            Terminal::setCursor(static_cast<int>(x+width), static_cast<int>(y + cleany));
            Terminal::write("C");
        }

        Terminal::setBackgroundColor(0x08661F);
        Terminal::setForegroundColor(0xFFFFFF);
    }

    int optionMenu(uint32_t x, uint32_t y, const StringList& options) {
        if (options.empty())
            return -1;

        const uint32_t rows = Display::getRows();
        const uint32_t columns = Display::getColumns();
        if (x >= columns || y >= rows)
            return -1;

        uint32_t width = 0;
        for (uint32_t i = 0; i < options.size(); ++i) {
            if (options[i].length() > width)
                width = options[i].length();
        }

        if (width > columns - x)
            width = columns - x;
        width = width + 2; // padding

        uint32_t select = 0;
        drawList(x, y, options, select, width);

        while (true) {
            const KeyEvent event = Keyboard::readEvent();

            switch (event.type) {
                case KeyEventType::ArrowDown:
                    if (select + 1 < options.size())
                        ++select;
                    drawList(x, y, options, select, width);
                    break;

                case KeyEventType::ArrowUp:
                    if (select > 0)
                        --select;
                    drawList(x, y, options, select, width);
                    break;

                case KeyEventType::Character:
                    if (event.character == '\n')
                        return static_cast<int>(select);
                    break;

                default:
                    asm volatile("pause");
                    break;
            }
        }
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
