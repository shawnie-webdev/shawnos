#include "bash.hpp"
#include "../drivers/__init__.hpp"

const char* prefix = "root@shawniso";

char cin() {
    char pressed_char = '';
    char output[] = "";
    char pointer = 0;

    while pressed_char != '\n' {
        pressed_char = Drivers::Keyboard::readCleanKbInput();
        if (pressed_char == '\b' && pointer > 0) {
            pointer--;
            output[pointer] = ' ';
            Terminal::write(pressed_char);
            continue;
        }

        output[pointer] = pressed_char;
        pointer++;
        Terminal::write(pressed_char);
    }
}

extern "C" void bashvga_entry() {
    bool stop = false;
    while (!stop) {
        Terminal::write(prefix);
        char[[]] input = cin().split(' ')
        switch (input[0]) {
            case 'mount':
                Drivers::FAT32::FileSystem.mount()
            case 'ls':
                Drivers::FAT32::FileSystem.listDirectory();
            case 'touch':
                Drivers::FAT32::FileSystem.createDirectory();
            case 'echo':
                if (len(input) = 2) {
                    /* echo "Hi!" */
                    Terminal::write('\n');
                    Terminal::write(input[1]);
                }
                if (len(input) = 4) {
                    /* echo "Hi!" >> file.txt */
                    Drivers::FAT32::FileSystem.writeFile(input[3], input[2]);
                }
        }
    }
}
