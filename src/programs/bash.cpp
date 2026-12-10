#include "bash.hpp"
#include "../drivers/__init__.hpp"
#include "../libc/String.hpp"
#include "../filesystem/VFS.hpp"

// Execute one parsed shell command. Used by the SPM script runner below.
void processCommand(ShawnOS::String& command, const char*& cursor, ShawnOS::String& cwd);

namespace {
using ShawnOS::String;

void printLine(const char* text) {
    Terminal::write(text);
    Terminal::write('\n');
}

bool readLine(String& line) {
    line.clear();

    while (true) {
        char c = Drivers::Keyboard::readCleanKbInput();
        if (c == 0)
            continue;

        if (c == '\n') {
            Terminal::write('\n');
            return true;
        }

        if (c == '\b') {
            if (!line.empty()) {
                line.pop();
                Terminal::write('\b');
            }
            continue;
        }

        // Ignore control characters; retain printable ASCII.
        if (c >= 32 && c <= 126) {
            if (line.push(c))
                Terminal::write(c);
        }
    }
}

void skipSpaces(const char*& p) {
    while (*p == ' ' || *p == '\t')
        ++p;
}

bool readToken(const char*& p, String& token) {
    skipSpaces(p);
    token.clear();

    if (!*p)
        return false;

    char quote = 0;
    if (*p == '"' || *p == '\'')
        quote = *p++;

    while (*p) {
        if (quote) {
            if (*p == quote) {
                ++p;
                break;
            }
        } else if (*p == ' ' || *p == '\t') {
            break;
        }

        if (!token.push(*p++))
            return false;
    }

    skipSpaces(p);
    return true;
}

void commandHelp() {
    printLine("Commands:");
    printLine("  help             Show this help");
    printLine("  clear            Clear the terminal");
    printLine("  mount <device>   Mount a disk at / (e.g. /dev/ide0n1)");
    printLine("  ls [path]        List a directory");\n    printLine("  cd [path]        Change the working directory");
    printLine("  touch <file>     Create an empty file");
    printLine("  mkdir <dir>      Create a directory");
    printLine("  rm <file>        Remove a file");
    printLine("  rmdir <dir>      Remove an empty directory");
    printLine("  cat <file>       Display a file");
    printLine("  echo <text>      Print text");
    printLine("  echo \"text\" > <file>  Write text to a file");
    printLine("  shutdown         Power off using ACPI");
    printLine("  reboot           Restart using ACPI");
    printLine("  spm              Shawn's Package Manager");
    printLine("  exit             Return from the shell");
}

void commandList(const char* path) {
    FsDirectoryEntry entries[32];
    uint32_t count = 0;

    if (!VFS::listDirectory(
            path, entries, 32, &count)) {
        printLine("ls: unable to read directory");
        return;
    }

    for (uint32_t i = 0; i < count; ++i) {
        Terminal::write(entries[i].name);
        if (entries[i].isDirectory)
            Terminal::write('/');
        else if (entries[i].isDevice)
            Terminal::write("  [block device]");
        else {
            Terminal::write("  ");
            Terminal::write(static_cast<int>(entries[i].size));
        }
        Terminal::write('\n');
    }
}

void commandEcho(const char* args) {
    skipSpaces(args);
    if (!*args) {
        Terminal::write('\n');
        return;
    }

    String text;
    if (*args == '"' || *args == '\'') {
        char quote = *args++;
        while (*args && *args != quote) {
            if (!text.push(*args++)) {
                printLine("echo: text is too long");
                return;
            }
        }
        if (*args == quote)
            ++args;
    } else {
        while (*args && *args != '>') {
            if (!text.push(*args++)) {
                printLine("echo: text is too long");
                return;
            }
        }
        while (text.length() && text[text.length() - 1] == ' ')
            text.pop();
    }

    skipSpaces(args);
    if (*args == '>') {
        ++args;
        String path;
        if (!readToken(args, path)) {
            printLine("echo: missing file path");
            return;
        }

        const uint8_t* bytes =
            reinterpret_cast<const uint8_t*>(text.c_str());
        if (!VFS::writeFile(
                path.c_str(), bytes, text.length())) {
            printLine("echo: could not write file");
            return;
        }
        return;
    }

    Terminal::write(text.c_str());
    Terminal::write('\n');
}


bool resolvePath(const String& cwd, const String& input, String& output) {
    // Build an absolute path first. All path handling is bounded to String's
    // 255-character payload.
    char combined[String::MAX_CAPACITY];
    unsigned int used = 0;

    const char* source = input.c_str();
    if (source[0] != '/') {
        const char* current = cwd.c_str();
        while (*current) {
            if (used >= sizeof(combined) - 1)
                return false;
            combined[used++] = *current++;
        }

        if (used > 1 && combined[used - 1] != '/') {
            if (used >= sizeof(combined) - 1)
                return false;
            combined[used++] = '/';
        }

        // Root already ends in '/', so don't add another separator.
        while (*source) {
            if (used >= sizeof(combined) - 1)
                return false;
            combined[used++] = *source++;
        }
    } else {
        while (*source) {
            if (used >= sizeof(combined) - 1)
                return false;
            combined[used++] = *source++;
        }
    }
    combined[used] = 0;

    // Normalize repeated '/', '.', and '..' without dynamic allocation.
    unsigned int starts[128];
    unsigned int lengths[128];
    unsigned int count = 0;
    unsigned int i = 0;

    while (i < used) {
        while (i < used && combined[i] == '/')
            ++i;
        if (i >= used)
            break;

        const unsigned int start = i;
        while (i < used && combined[i] != '/')
            ++i;
        const unsigned int length = i - start;

        if (length == 1 && combined[start] == '.')
            continue;

        if (length == 2 && combined[start] == '.' &&
            combined[start + 1] == '.') {
            if (count)
                --count;
            continue;
        }

        if (count >= 128)
            return false;
        starts[count] = start;
        lengths[count] = length;
        ++count;
    }

    output.clear();
    if (!output.push('/'))
        return false;

    for (unsigned int part = 0; part < count; ++part) {
        if (part && !output.push('/'))
            return false;
        for (unsigned int j = 0; j < lengths[part]; ++j) {
            if (!output.push(combined[starts[part] + j]))
                return false;
        }
    }

    return true;
}

// SPM executes a text file as a sequence of shell commands.
// The script is intentionally bounded because ShawnOS currently has no
// dynamic file-backed script buffer or full Bash parser.
bool runScript(const char* path, String& cwd) {
    static uint8_t scriptBuffer[4096];
    static bool scriptRunning = false;

    if (scriptRunning) {
        printLine("spm: nested script execution is not supported yet.");
        return false;
    }

    const int amount = VFS::readFile(
        path, scriptBuffer, sizeof(scriptBuffer) - 1u);

    if (amount == -2) {
        printLine("spm: script is larger than the 4095-byte limit.");
        return false;
    }
    if (amount < 0) {
        printLine("spm: could not read script.");
        return false;
    }

    scriptBuffer[amount] = 0;
    scriptRunning = true;

    String line;
    for (int i = 0; i < amount; ++i) {
        const char c = static_cast<char>(scriptBuffer[i]);

        if (c == '\r')
            continue;

        if (c == '\n') {
            const char* cursor = line.c_str();
            String command;
            if (readToken(cursor, command) &&
                command.c_str()[0] != '#') {
                processCommand(command, cursor, cwd);
            }
            line.clear();
            continue;
        }

        if (!line.push(c)) {
            printLine("spm: script line exceeds 255 characters; stopping.");
            scriptRunning = false;
            return false;
        }
    }

    // Execute a final line even when the file has no trailing newline.
    if (!line.empty()) {
        const char* cursor = line.c_str();
        String command;
        if (readToken(cursor, command) &&
            command.c_str()[0] != '#') {
            processCommand(command, cursor);
        }
    }

    scriptRunning = false;
    return true;
}
}

void processCommand(String& command, const char*& cursor, String& cwd) {
    if (command.equals("help")) {
        commandHelp();
    } else if (command.equals("clear")) {
        Terminal::clear();
    } else if (command.equals("exit")) {
        printLine("Leaving ShawnOS shell.");
        return;
    } else if (command.equals("shutdown")) {
        printLine("ShawnOS: requesting ACPI shutdown...");
        if (!Drivers::ACPI::shutdown())
            printLine("shutdown: ACPI shutdown unavailable or not configured.");
    } else if (command.equals("reboot")) {
        printLine("ShawnOS: requesting system reboot...");
        if (!Drivers::ACPI::reboot())
            printLine("reboot: ACPI reset unavailable; reboot request failed.");
    } else if (command.equals("mount")) {
        String device;
        if (!readToken(cursor, device)) {
            printLine("usage: mount <device> (example: mount /dev/ide0n1)");
        } else if (VFS::mount(device.c_str(), "/")) {
            printLine("FAT32 volume mounted at /.");
        } else {
            printLine("mount: failed (unknown device, unsupported filesystem, or / already mounted).");
        }
    } else if (command.equals("ls")) {
        String path;
        if (cwd.c_str() != "/") {
            path.append(cwd.c_str());
        }
        if (!readToken(cursor, path)) {
            commandList("/");
        } else {
            commandList(path.c_str());

    } else if (command.equals("touch")) {
        String path;
        if (cwd.c_str() != "/") {
            path.append(cwd.c_str());
        }
        if (!readToken(cursor, path))
            printLine("usage: touch <file>");
        else if (VFS::createFile(path.c_str()))
            printLine("File created.");
        else
            printLine("touch: could not create file.");
    } else if (command.equals("mkdir")) {
        String path;
        if (cwd.c_str() != "/") {
            path.append(cwd.c_str());
        }
        if (!readToken(cursor, path))
            printLine("usage: mkdir <directory>");
        else if (VFS::makeDirectory(path.c_str()))
            printLine("Directory created.");
        else
            printLine("mkdir: could not create directory.");
    } else if (command.equals("rm")) {
        String path;
        if (cwd.c_str() != "/") {
            path.append(cwd.c_str());
        }
        if (!readToken(cursor, path))
            printLine("usage: rm <file>");
        else if (VFS::removeFile(path.c_str()))
            printLine("File removed.");
        else
            printLine("rm: could not remove file.");
    } else if (command.equals("rmdir")) {
        String path;
        if (cwd.c_str() != "/") {
            path.append(cwd.c_str());
        }
        if (!readToken(cursor, path))
            printLine("usage: rmdir <directory>");
        else if (VFS::removeDirectory(path.c_str()))
            printLine("Directory removed.");
        else
            printLine("rmdir: could not remove directory.");
    } else if (command.equals("cat")) {
        String path;
        if (cwd.c_str() != "/") {
            path.append(cwd.c_str());
        }
        if (!readToken(cursor, path)) {
            printLine("usage: cat <file>");
        } else {
            uint8_t buffer[1024];
            int amount = VFS::readFile(
                path.c_str(), buffer, sizeof(buffer) - 1);
            if (amount < 0) {
                printLine("cat: could not read file.");
            } else {
                buffer[amount] = 0;
                Terminal::write(reinterpret_cast<const char*>(buffer));
                Terminal::write('\n');
            }
        }
    } else if (command.equals("echo")) {
        commandEcho(cursor);
    } else if (command.equals("spm")) {
        String path;
        if (cwd.c_str() != "/") {
            path.append(cwd.c_str());
        }
        if (!readToken(cursor, path)) {
            printLine("usage: spm <script>");
        } else {
            runScript(path.c_str(), cwd);
        }
    } else if (command.equals("cd")) {
        String requested;
        String target;

        // No argument means return to the root directory.
        if (!readToken(cursor, requested))
            requested.append("/");

        if (!resolvePath(cwd, requested, target)) {
            printLine("cd: path is too long or invalid.");
            return;
        }

        FsDirectoryEntry entries[32];
        uint32_t count = 0;
        if (!VFS::listDirectory(target.c_str(), entries, 32, &count)) {
            printLine("cd: not a directory or directory does not exist.");
            return;
        }

        cwd = target;
    } else {
                    if (VFS::listDirectory(path.append(item.c_str(.c_str() ) ) ) {
                        path.append(item.c_str());
                    } else {
                        printLine("cd: invalid directory.");
                        path.trimSuffix(item.c_str());
                    }
                }
            }
        }
    } else {
        Terminal::write("sh: command not found: ");
        Terminal::write(command.c_str());
        Terminal::write('\n');
    }
}

extern "C" void bashvga_entry() {
    printLine("ShawnOS shell");
    printLine("Type 'help' for available commands.");

    String cwd;
    cwd.append("/");

    while (true) {
        Terminal::write("root@shawniso:");
        Terminal::write(cwd.c_str());
        Terminal::write("$");

        String line;
        if (!readLine(line))
            continue;
        if (line.empty())
            continue;

        const char* cursor = line.c_str();
        String command;

        if (!readToken(cursor, command))
            continue;

        processCommand(command, cursor, cwd);
    };
}
