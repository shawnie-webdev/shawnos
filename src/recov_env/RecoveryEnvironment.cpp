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
        Terminal::write("[UP/DOWN] - Navigate | [ENTER] - Choose/Exit message                  ");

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
            Terminal::setCursor(x, y + item);

            const String& option = options[item];

            for (uint32_t column = 0; column < width; ++column) {
                if (column < option.length()) {
                    Terminal::write(option[column]);
                } else {
                    Terminal::write(' ');
                }
            }
        }

        Terminal::setBackgroundColor(0x0d2361);
        for (uint32_t cleany = 0; cleany < options.size(); ++cleany) {
            if (cleany == select) { continue; }

            Terminal::setCursor(static_cast<int>(x+width+1), static_cast<int>(y + cleany));
            Terminal::setCursor(static_cast<int>(x+width), static_cast<int>(y + cleany));
            Terminal::write(" ");
        }

        Terminal::setBackgroundColor(0x08661F);
        Terminal::setForegroundColor(0xFFFFFF);
    }

    void waitForEnter() {
        KeyEvent event;

        do {
            event = Keyboard::readEvent();
            if (event.type == KeyEventType::None)
                asm volatile("pause");
        } while (
            event.type != KeyEventType::Character ||
            event.character != '\n'
        );
    }

    void errormsg(const char* header, const char* text) {
        constexpr uint32_t boxWidth = 40;
        constexpr uint32_t messageRows = 3;

        const uint32_t screenWidth = Display::getColumns();
        const uint32_t screenHeight = Display::getRows();

        const uint32_t width =
            boxWidth < screenWidth ? boxWidth : screenWidth;

        const uint32_t cx = screenWidth / 2;
        const uint32_t cy = screenHeight / 2;

        const uint32_t x = cx - width / 2;
        const uint32_t y = cy - 2;

        // Draw header background
        Terminal::setBackgroundColor(0xFFFFFF);
        Terminal::setForegroundColor(0x000000);
        Terminal::setCursor(x, y);

        uint32_t headerLength = strlen(header);

        for (uint32_t i = 0; i < width; ++i) {
            Terminal::write(i < headerLength ? header[i] : ' ');
        }

        // Draw message background
        Terminal::setBackgroundColor(0x0d2361);
        Terminal::setForegroundColor(0xFFFFFF);

        const char* ptr = text;

        for (uint32_t line = 0; line < messageRows; ++line) {
            Terminal::setCursor(x, y + 1 + line);

            uint32_t written = 0;

            // Skip spaces at the beginning of a line
            //while (*ptr == ' ')
            //    ++ptr;

            while (*ptr && written < width) {
                // Find the next word
                const char* word = ptr;
                uint32_t wordLength = 0;

                while (word[wordLength] && word[wordLength] != ' ')
                    ++wordLength;

                // Wrap if the word doesn't fit
                if (written > 0 && written + wordLength > width)
                    break;

                // Handle words longer than the entire line
                if (written == 0 && wordLength > width) {
                    wordLength = width;
                }

                for (uint32_t i = 0; i < wordLength; ++i) {
                    Terminal::write(*ptr++);
                    ++written;
                }

                while (*ptr == ' ')
                    ++ptr;

                if (*ptr && written < width) {
                    Terminal::write(' ');
                    ++written;
                }
            }

            // Fill remaining space
            while (written < width) {
                Terminal::write(' ');
                ++written;
            }
        }

        waitForEnter();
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


    void showFS() {
        Terminal::setBackgroundColor(5263615);
        Terminal::setForegroundColor(0);
        Terminal::clear();

        Terminal::clear();
        drawHeader("Recovery/Filesystem");

        String optionsClean;
        optionsClean.append(" Return / im just a placeholder");
        const StringList options = optionsClean.split("/");

        Terminal::clear();
        drawHeader("Recovery/");

        Terminal::setCursor(2, 4);
        Terminal::write("Select a device here:");
        switch (optionMenu(2, 5, options)) {
            default:
                break;
        }
    }

    void showHomepage() {
        String optionsClean;
        optionsClean.append(" Filesystem options  / System integrity check  / Driver fix  / Diagnose system  / Return to GRUB  ");
        const StringList options = optionsClean.split("/");

        // Keep returning to the menu without growing the kernel stack.
        while (true) {
            Terminal::clear();
            Terminal::setBackgroundColor(5263615);
            Terminal::setForegroundColor(0);
            Terminal::clear();
            drawHeader("Recovery/");

            switch (optionMenu(2, 5, options)) {
                case 0:
                    showFS();
                    break;
                case 4:
                    ACPI::reboot();
                    break;
                default:
                    errormsg("ERROR!", "Unknown option.");
                    Terminal::setBackgroundColor(5263615);
                    Terminal::setForegroundColor(0);
                    Terminal::clear();
                    break;
            }
        }
    }
}

void launchRecovEnv() {
    Terminal::setBackgroundColor(5263615);
    Terminal::setForegroundColor(0);
    Terminal::clear();
    showHomepage();
}
