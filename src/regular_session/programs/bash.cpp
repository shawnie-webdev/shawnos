#include "bash.hpp"
#include "klexec.hpp"
#include "../api/kapi.hpp"
#include "../../recov_env/drivers/__init__.hpp"
#include "../libc/String.hpp"
#include "../libc/Registry.hpp"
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

bool readToken(const char*& p, String& token, bool* wasQuoted = nullptr) {
    skipSpaces(p);
    token.clear();
    if (wasQuoted)
        *wasQuoted = false;

    if (!*p)
        return false;

    char quote = 0;
    if (*p == '"' || *p == '\'') {
        quote = *p++;
        if (wasQuoted)
            *wasQuoted = true;
    }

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


bool parseInteger(const char* text, int* output) {
    if (!text || !*text || !output)
        return false;

    bool negative = false;
    unsigned int i = 0;
    if (text[i] == '-' || text[i] == '+') {
        negative = text[i] == '-';
        ++i;
    }
    if (!text[i])
        return false;

    // Accumulate against the signed 32-bit limits without overflowing.
    unsigned int value = 0;
    const unsigned int limit = negative ? 2147483648u : 2147483647u;
    for (; text[i]; ++i) {
        if (text[i] < '0' || text[i] > '9')
            return false;
        const unsigned int digit = static_cast<unsigned int>(text[i] - '0');
        if (value > (limit - digit) / 10u)
            return false;
        value = value * 10u + digit;
    }

    if (negative) {
        if (value == 2147483648u)
            *output = (-2147483647 - 1);
        else
            *output = -static_cast<int>(value);
    } else {
        *output = static_cast<int>(value);
    }
    return true;
}

void printRegistryInfo(const ShawnOS::Key& key) {
    Terminal::write(key.key);
    Terminal::write(" [");
    Terminal::write(key.type == ShawnOS::KeyType::ROKey ? "RO" : "RW");
    Terminal::write("] ");

    switch (key.valueType) {
        case ShawnOS::RegistryValueType::Integer:
            Terminal::write("Integer = ");
            Terminal::write(key.dataint);
            break;
        case ShawnOS::RegistryValueType::String:
            Terminal::write("String = ");
            Terminal::write(key.datachr ? key.datachr : "");
            break;
        case ShawnOS::RegistryValueType::IntegerSetter:
            Terminal::write("IntegerSetter = ");
            Terminal::write(key.dataint);
            break;
        case ShawnOS::RegistryValueType::IntegerGetter: {
            int value = 0;
            Terminal::write("IntegerGetter = ");
            if (ShawnOS::dreg.getInt(key.key, &value))
                Terminal::write(value);
            else
                Terminal::write("<unavailable>");
            break;
        }
        case ShawnOS::RegistryValueType::Command:
            Terminal::write("Command");
            break;
    }
    Terminal::write('\n');
}

void commandDreg(const char* args) {
    String action;
    if (!readToken(args, action)) {
        printLine("usage: registry <list|lookup|info|set|exec|save|reload> ...");
        return;
    }

    if (action.equals("list")) {
        for (unsigned int i = 0; i < ShawnOS::dreg.size(); ++i) {
            const ShawnOS::Key* key = ShawnOS::dreg.at(i);
            if (key) printRegistryInfo(*key);
        }
        Terminal::write("Keys: ");
        Terminal::write(static_cast<int>(ShawnOS::dreg.size()));
        Terminal::write('\n');
        return;
    }
    if (action.equals("save")) {
        if (ShawnOS::dreg.save("/etc/registry.cfg"))
            printLine("registry: saved /etc/registry.cfg");
        else
            printLine("registry: save failed; check that / is mounted and /etc exists.");
        return;
    }
    if (action.equals("reload")) {
        if (ShawnOS::dreg.load("/etc/registry.cfg"))
            printLine("registry: loaded /etc/registry.cfg");
        else
            printLine("registry: load failed; current values were retained where possible.");
        return;
    }
    if (action.equals("exec")) {
        String name;
        if (!readToken(args, name)) { printLine("usage: registry exec <key> [args]"); return; }
        int result = 0;
        if (!ShawnOS::dreg.execute(name.c_str(), args, &result)) { printLine("registry: command not found or failed."); return; }
        Terminal::write("registry: command returned ");
        Terminal::write(result);
        Terminal::write('\n');
        return;
    }
    if (action.equals("lookup")) {
        String keyword;
        if (!readToken(args, keyword) || keyword.empty()) {
            printLine("usage: dreg lookup \"keyword\"");
            return;
        }

        unsigned int matches = 0;
        for (unsigned int i = 0; i < ShawnOS::dreg.size(); ++i) {
            const ShawnOS::Key* key = ShawnOS::dreg.at(i);
            if (!key)
                continue;
            String name(key->key);
            if (name.contains(keyword.c_str())) {
                printRegistryInfo(*key);
                ++matches;
            }
        }
        if (!matches)
            printLine("registry: no matching keys.");
        else {
            Terminal::write("Matches: ");
            Terminal::write(static_cast<int>(matches));
            Terminal::write('\n');
        }
        return;
    }

    if (action.equals("info")) {
        String name;
        if (!readToken(args, name)) {
            printLine("usage: dreg info \"key name\"");
            return;
        }
        const ShawnOS::Key* key = ShawnOS::dreg.lookup(name.c_str());
        if (!key) {
            printLine("registry: key not found.");
            return;
        }
        printRegistryInfo(*key);
        return;
    }

    if (action.equals("set") || action.equals("update")) {
        String name;
        String value;
        bool quotedValue = false;
        if (!readToken(args, name) ||
            !readToken(args, value, &quotedValue)) {
            printLine("usage: dreg update \"keyname\" \"new data\"/123456");
            return;
        }

        const ShawnOS::Key* key = ShawnOS::dreg.lookup(name.c_str());
        if (!key) {
            printLine("dreg: key not found.");
            return;
        }
        if (key->type != ShawnOS::KeyType::RWKey) {
            printLine("registry: key is read-only.");
            return;
        }

        bool updated = false;
        if (quotedValue) {
            updated = ShawnOS::dreg.updateString(name.c_str(), value.c_str());
        } else {
            int integer = 0;
            if (!parseInteger(value.c_str(), &integer)) {
                printLine("dreg: unquoted values must be valid integers; quote strings.");
                return;
            }
            updated = ShawnOS::dreg.updateInt(name.c_str(), integer);
        }

        if (updated)
            printLine("registry: value updated.");
        else
            printLine("registry: update failed (type mismatch or string too long).");
        return;
    }

    printLine("usage: registry <list|lookup|info|set|exec|save|reload> ...");
}

void commandHelp() {
    printLine("Commands:");
    printLine("  help             Show this help");
    printLine("  registry list           List every registered key");
    printLine("  registry lookup <text>  Search all registry keys");
    printLine("  registry info <key>     Read a registry key");
    printLine("  registry set <key> <value>  Update an RW key");
    printLine("  registry exec <key> [args]   Run a registry command");
    printLine("  registry save                Save writable keys to /etc/registry.cfg");
    printLine("  registry reload              Reload writable keys from /etc/registry.cfg");
    printLine("  dreg ...                Legacy alias for registry");
    printLine("  dreg info <key>        Show registry key details");
    printLine("  dreg update <key> <value>  Update an RW registry key");
    printLine("  clear            Clear the terminal");
    printLine("  mount <device>   Mount a disk at / (e.g. /dev/ide0n1)");
    printLine("  ls [path]        List a directory");
    printLine("  cd [path]        Change the working directory");
    printLine("  touch <file>     Create an empty file");
    printLine("  mkdir <dir>      Create a directory");
    printLine("  rm <file>        Remove a file");
    printLine("  rmdir <dir>      Remove an empty directory");
    printLine("  cat <file>       Display a file");
    printLine("  echo <text>      Print text");
    printLine("  echo \"text\" > <file>  Write text to a file");
    printLine("  shutdown         Power off using ACPI");
    printLine("  reboot           Restart using ACPI");
    printLine("  kle load <file>  Load a Ring 0 kernel module");
    printLine("  kle unload <name> Stop and unload a module");
    printLine("  kle list         List loaded kernel modules");
    printLine("  kle api drivers  List registered KAPI drivers");
    printLine("  kle api info <name>  Show a driver interface");
    printLine("  kle api test <name>  Validate a driver interface");
    printLine("  kle api symbols  List KAPI module imports");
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
            processCommand(command, cursor, cwd);
        }
    }

    scriptRunning = false;
    return true;
}
}

void processCommand(String& command, const char*& cursor, String& cwd) {
    if (command.equals("dreg") || command.equals("registry")) {
        commandDreg(cursor);
    } else if (command.equals("help")) {
        commandHelp();
    } else if (command.equals("clear")) {
        Terminal::clear();
    } else if (command.equals("exit")) {
        printLine("Leaving ShawnOS shell.");
    } else if (command.equals("shutdown")) {
        if (!ShawnOS::dreg.updateInt("kernel/clean-shutdown", 1)) {
            printLine("shutdown: could not save clean-shutdown marker.");
            return;
        }
        printLine("ShawnOS: requesting ACPI shutdown...");
        if (!Drivers::ACPI::shutdown()) {
            ShawnOS::dreg.updateInt("kernel/clean-shutdown", 0);
            printLine("shutdown: ACPI shutdown unavailable or not configured.");
        }
    } else if (command.equals("reboot")) {
        if (!ShawnOS::dreg.updateInt("kernel/clean-shutdown", 1)) {
            printLine("reboot: could not save clean-shutdown marker.");
            return;
        }
        printLine("ShawnOS: requesting system reboot...");
        if (!Drivers::ACPI::reboot()) {
            ShawnOS::dreg.updateInt("kernel/clean-shutdown", 0);
            printLine("reboot: ACPI reset unavailable; reboot request failed.");
        }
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
        String requested;
        String target;
        if (!readToken(cursor, requested))
            requested = cwd;
        if (!resolvePath(cwd, requested, target)) {
            printLine("ls: invalid or overlong path.");
            return;
        }
        commandList(target.c_str());
    } else if (command.equals("cd")) {
        String requested;
        String target;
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
    } else if (command.equals("touch") || command.equals("mkdir") ||
               command.equals("rm") || command.equals("rmdir") ||
               command.equals("cat")) {
        String requested;
        String path;
        if (!readToken(cursor, requested)) {
            if (command.equals("touch"))
                printLine("usage: touch <file>");
            else if (command.equals("mkdir"))
                printLine("usage: mkdir <directory>");
            else if (command.equals("rm"))
                printLine("usage: rm <file>");
            else if (command.equals("rmdir"))
                printLine("usage: rmdir <directory>");
            else
                printLine("usage: cat <file>");
            return;
        }
        if (!resolvePath(cwd, requested, path)) {
            printLine("path: path is too long or invalid.");
            return;
        }

        if (command.equals("touch")) {
            if (VFS::createFile(path.c_str()))
                printLine("File created.");
            else
                printLine("touch: could not create file.");
        } else if (command.equals("mkdir")) {
            if (VFS::makeDirectory(path.c_str()))
                printLine("Directory created.");
            else
                printLine("mkdir: could not create directory.");
        } else if (command.equals("rm")) {
            if (VFS::removeFile(path.c_str()))
                printLine("File removed.");
            else
                printLine("rm: could not remove file.");
        } else if (command.equals("rmdir")) {
            if (VFS::removeDirectory(path.c_str()))
                printLine("Directory removed.");
            else
                printLine("rmdir: could not remove directory.");
        } else {
            uint8_t buffer[1024];
            int amount = VFS::readFile(path.c_str(), buffer, sizeof(buffer) - 1);
            if (amount < 0) {
                printLine("cat: could not read file.");
            } else {
                buffer[amount] = 0;
                Terminal::write(reinterpret_cast<const char*>(buffer));
                Terminal::write('\n');
            }
        }
    } else if (command.equals("kle")) {
        String action;
        if (!readToken(cursor, action)) {
            printLine("usage: kle <load|unload|list|api> ...");
        } else if (action.equals("api")) {
            String apiAction;
            if (!readToken(cursor, apiAction)) {
                printLine("usage: kle api <drivers|list|info|test|symbols> ...");
            } else if (apiAction.equals("drivers") || apiAction.equals("list")) {
                const uint32_t total = KAPI::driverCount();
                if (!total) printLine("KAPI: no drivers registered.");
                for (uint32_t i = 0; i < total; ++i) {
                    KAPI::DriverInfo info{};
                    if (!KAPI::getDriverInfo(i, &info)) continue;
                    Terminal::write(info.name);
                    Terminal::write("  ABI=");
                    Terminal::write(static_cast<int>(info.version));
                    Terminal::write("  bytes=");
                    Terminal::write(static_cast<int>(info.size));
                    Terminal::write('\n');
                }
            } else if (apiAction.equals("info") || apiAction.equals("test")) {
                String driverName;
                if (!readToken(cursor, driverName)) {
                    printLine(apiAction.equals("info")
                        ? "usage: kle api info <driver-name>"
                        : "usage: kle api test <driver-name>");
                    return;
                }
                KAPI::DriverInfo info{};
                bool found = false;
                for (uint32_t i = 0; i < KAPI::driverCount(); ++i) {
                    KAPI::DriverInfo candidate{};
                    if (KAPI::getDriverInfo(i, &candidate) &&
                        driverName.equals(candidate.name)) {
                        info = candidate;
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    printLine("KAPI: driver not registered.");
                    return;
                }
                void* interface = KAPI::getDriver(
                    driverName.c_str(), KAPI::ABI_VERSION,
                    sizeof(KAPI::DriverHeader));
                if (apiAction.equals("info")) {
                    Terminal::write("Driver: "); Terminal::write(info.name);
                    Terminal::write("\nABI version: "); Terminal::write(static_cast<int>(info.version));
                    Terminal::write("\nInterface size: "); Terminal::write(static_cast<int>(info.size));
                    Terminal::write("\nStatus: "); printLine(interface ? "available" : "incompatible");
                } else {
                    bool valid = interface != nullptr;
                    if (driverName.equals("display") && valid) {
                        auto* api = static_cast<KAPI::DisplayInterface*>(interface);
                        valid = info.size >= sizeof(KAPI::DisplayInterface) &&
                            api->clear && api->setPixel && api->fillRect;
                    } else if (driverName.equals("keyboard") && valid) {
                        auto* api = static_cast<KAPI::KeyboardInterface*>(interface);
                        valid = info.size >= sizeof(KAPI::KeyboardInterface) &&
                            api->available && api->readChar;
                    } else if (driverName.equals("disk") && valid) {
                        auto* api = static_cast<KAPI::DiskInterface*>(interface);
                        valid = info.size >= sizeof(KAPI::DiskInterface) &&
                            api->identify && api->readSector && api->writeSector;
                    }
                    printLine(valid ? "KAPI: interface validation passed."
                                    : "KAPI: interface validation failed.");
                }
            } else if (apiAction.equals("symbols")) {
                printLine("KAPI exports:");
                printLine("  KAPI_GetDriver");
                printLine("  KAPI_RegisterDriver");
                printLine("  KAPI_UnregisterDriver");
                printLine("  KAPI_GetDriverCount");
                printLine("  KAPI_GetDriverInfo");
                printLine("  KLE_Print");
            } else {
                printLine("usage: kle api <drivers|list|info|test|symbols> ...");
            }
        } else if (action.equals("load")) {
            String requested;
            String path;
            if (!readToken(cursor, requested)) printLine("usage: kle load <file.KLE>");
            else if (!resolvePath(cwd, requested, path)) printLine("KLE: invalid or overlong module path.");
            else if (KLE::load(path.c_str())) printLine("KLE: module loaded and initialized in Ring 0.");
            else printLine("KLE: load failed (format, relocation, symbol, or initialization error).");
        } else if (action.equals("unload")) {
            String name;
            if (!readToken(cursor, name)) printLine("usage: kle unload <module-name>");
            else if (KLE::unload(name.c_str())) printLine("KLE: module stopped and memory released.");
            else printLine("KLE: module not found or could not be unloaded.");
        } else if (action.equals("list")) {
            bool any = false;
            for (uint32_t i = 0; i < KLE::MAX_MODULES; ++i) {
                KLE::ModuleInfo info{};
                if (!KLE::getInfo(i, &info)) continue;
                any = true;
                Terminal::write(info.name);
                Terminal::write("  state=");
                switch (info.state) {
                    case KLE::State::Loaded: Terminal::write("loaded"); break;
                    case KLE::State::Initializing: Terminal::write("initializing"); break;
                    case KLE::State::Active: Terminal::write("active"); break;
                    case KLE::State::Stopping: Terminal::write("stopping"); break;
                    case KLE::State::Failed: Terminal::write("failed"); break;
                    default: Terminal::write("unknown"); break;
                }
                Terminal::write("  bytes=");
                Terminal::write(static_cast<int>(info.imageSize));
                Terminal::write('\n');
            }
            if (!any) printLine("KLE: no modules loaded.");
        } else {
            printLine("usage: kle <load|unload|list|api> ...");
        }
    } else if (command.equals("echo")) {
        commandEcho(cursor);
    } else if (command.equals("spm")) {
        String requested;
        String path;
        if (!readToken(cursor, requested)) {
            printLine("usage: spm <script>");
            return;
        }
        if (!resolvePath(cwd, requested, path)) {
            printLine("spm: invalid or overlong script path.");
            return;
        }
        runScript(path.c_str(), cwd);
    } else {
        Terminal::write("sh: command not found: ");
        Terminal::write(command.c_str());
        Terminal::write('\n');
    }
}

extern "C" void bash_entry() {
    ShawnOS::dreg.updateInt("terminal/init", 1);
    // initialize terminal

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
