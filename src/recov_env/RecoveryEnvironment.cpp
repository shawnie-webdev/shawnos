#include "drivers/__init__.hpp"
#include "filesystem/Filesystem.hpp"
#include "RecoveryEnvironment.hpp"
#include <cstddef> // Guaranteed in freestanding C++
#include "libc/String.hpp"
#include "regular_session/libc/Registry.hpp"
#include "filesystem/VFS.hpp"
#include "filesystem/Filesystem.hpp"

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
        const uint32_t columns = Display::getColumns();
        const uint32_t rows = Display::getRows();
        if (columns == 0 || rows == 0)
            return;

        const Color3 headerBackground(0xFFFFFFu);
        const Color3 headerForeground(0x000000u);
        const Color3 separatorColor(0xFFFFFFu);
        const Color3 footerBackground(5263615u);
        const Color3 footerForeground(0x000000u);

        // Paint the header row directly. Avoid Terminal::setCursor() here:
        // it also draws at the previous cursor position.
        for (uint32_t x = 0; x < columns; ++x)
            Display::drawCharacter(x, 0, ' ', headerForeground, headerBackground);

        const uint32_t textLength = strlen(text);
        const uint32_t visibleLength = textLength < columns ? textLength : columns;
        const uint32_t startX = (columns - visibleLength) / 2;

        for (uint32_t i = 0; i < visibleLength; ++i)
            Display::drawCharacter(startX + i, 0, text[i],
                                   headerForeground, headerBackground);

        // Draw the separator on the next row, if it exists.
        if (rows > 1) {
            for (uint32_t x = 0; x < columns; ++x)
                Display::drawCharacter(x, 1, '=', separatorColor,
                                       Color3(0x000000u));
        }

        // Keep the navigation hint on the bottom row.
        Terminal::setBackgroundColor(0x000000);
        Terminal::setForegroundColor(0xFFFFFF);

        if (rows > 2) {
            constexpr char footer[] =
                "[UP/DOWN] - Navigate | [ENTER] - Choose/Exit message";
            const uint32_t footerLength = strlen(footer);
            const uint32_t visibleFooter =
                footerLength < columns ? footerLength : columns;

            for (uint32_t x = 0; x < columns; ++x)
                Display::drawCharacter(x, rows - 1, ' ',
                                       footerForeground, footerBackground);

            for (uint32_t i = 0; i < visibleFooter; ++i)
                Display::drawCharacter(i, rows - 1, footer[i],
                                       footerForeground, footerBackground);
        }

        Terminal::setBackgroundColor(5263615);
        Terminal::setForegroundColor(0x000000u);
    }

    void drawListRow(uint32_t x, uint32_t y, const StringList& options,
                      uint32_t item, uint32_t select, uint32_t width) {
        const uint32_t rows = Display::getRows();
        const uint32_t columns = Display::getColumns();

        if (item >= options.size() || x >= columns || y + item >= rows)
            return;

        if (width > columns - x)
            width = columns - x;

        const bool selected = item == select;
        const Color3 background(selected ? 0xFFFFFFu : 0x0d2361u);
        const Color3 foreground(selected ? 0x000000u : 0xFFFFFFu);
        const String& option = options[item];

        // Draw directly to the display. Terminal::setCursor() paints at its
        // previous cursor position, which creates extra framebuffer writes
        // when a menu row is redrawn.
        for (uint32_t column = 0; column < width; ++column) {
            const char character =
                column < option.length() ? option[column] : ' ';
            Display::drawCharacter(x + column, y + item, character,
                                   foreground, background);
        }
    }

    void drawList(uint32_t x, uint32_t y, const StringList& options,
                  uint32_t select, uint32_t width) {
        const uint32_t rows = Display::getRows();
        if (x >= Display::getColumns() || y >= rows)
            return;

        const uint32_t visibleItems =
            options.size() < rows - y ? options.size() : rows - y;

        for (uint32_t item = 0; item < visibleItems; ++item)
            drawListRow(x, y, options, item, select, width);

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
                    if (select + 1 < options.size()) {
                        const uint32_t previous = select;
                        ++select;
                        drawListRow(x, y, options, previous, select, width);
                        drawListRow(x, y, options, select, select, width);
                    }
                    break;

                case KeyEventType::ArrowUp:
                    if (select > 0) {
                        const uint32_t previous = select;
                        --select;
                        drawListRow(x, y, options, previous, select, width);
                        drawListRow(x, y, options, select, select, width);
                    }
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
        drawHeader("Recovery/Filesystem ");

        String optionsClean;

        FsDirectoryEntry entries[32];
        uint32_t count = 0;

        if (!VFS::listDirectory("/dev", entries, 32, &count)) {
            errormsg("VFS device list ERROR", "VFS could not list directory");
            return;
        }

        for (uint16_t i = 0; i < count; ++i) {
            optionsClean.append(entries[i].name);
            optionsClean.append(" \\\\ ");
        }
        optionsClean.append("Return                     ");
        StringList options = optionsClean.split(" \\\\ ");
        Terminal::setCursor(2, 4);
        Terminal::write("Select a device here: (note: partitions do not show up here)");
        int selected = optionMenu(2, 5, options);

        if (selected == 0) {return; }
        String device = options[selected];

        Terminal::setBackgroundColor(5263615);
        Terminal::setForegroundColor(0);

        String header("Recovery/Filesystem/");
        header.append(device.c_str());
        drawHeader(header.c_str());

        Terminal::setCursor(2, 4);
        Terminal::write("What do we do with this device?");
        String optionsClean2;
        optionsClean2.append("Dump driver metadata /Clean & Repair/Return");
        StringList options2 = optionsClean2.split("/");
        int selected2 = optionMenu(2, 5, options2);
        return;
    }

    void showHomepage() {
        String optionsClean;
        optionsClean.append(" Filesystem options  / System integrity check  / Driver fix  / Diagnose system  / Return to GRUB  ");
        const StringList options = optionsClean.split("/");

        // Keep returning to the menu without growing the kernel stack.
        while (true) {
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
    Terminal::setFontSize(2);

    Terminal::setBackgroundColor(5263615);
    Terminal::setForegroundColor(0);
    Terminal::clear();
    showHomepage();
}
