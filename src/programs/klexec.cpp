#include "klexec.hpp"
#include "../posix-compat/procmgr.hpp"
#include "../filesystem/VFS.hpp"
#include "../filesystem/Filesystem.hpp"
#include "../memory/heap.hpp"

using namespace ShawnOS;

namespace {
    constexpr uint32_t KLE_HEADER_SIZE = 0x2Au;
    constexpr uint32_t KLE_ONSTART_OFFSET = 0x00u;
    constexpr uint32_t KLE_ONEND_OFFSET = 0x08u;
    constexpr uint32_t KLE_PAGESIZE_OFFSET = 0x12u;
    constexpr uint32_t KLE_SIGNATURE_OFFSET = 0x1Au;
    constexpr uint32_t KLE_SIGNATURE_SIZE = 16u;
    constexpr uint32_t KLE_MAX_DIRECTORY_ENTRIES = 64u;

    // Shared process-record manager for KLE loader instances.
    ProcessManager kleProcessManager;

    uint64_t readU64LE(const uint8_t* bytes) {
        uint64_t value = 0;
        for (uint32_t i = 0; i < 8u; ++i)
            value |= static_cast<uint64_t>(bytes[i]) << (i * 8u);
        return value;
    }

    uint32_t readU32LE(const uint8_t* bytes) {
        uint32_t value = 0;
        for (uint32_t i = 0; i < 4u; ++i)
            value |= static_cast<uint32_t>(bytes[i]) << (i * 8u);
        return value;
    }

    bool textEquals(const char* a, const char* b) {
        if (a == nullptr || b == nullptr)
            return false;
        while (*a && *b) {
            if (*a++ != *b++)
                return false;
        }
        return *a == *b;
    }

    bool findFileSize(const String& filepath, uint32_t* sizeOut) {
        if (sizeOut == nullptr || filepath.empty())
            return false;

        const char* path = filepath.c_str();
        int32_t slash = -1;
        for (uint32_t i = 0; i < filepath.length(); ++i) {
            if (path[i] == '/')
                slash = static_cast<int32_t>(i);
        }

        String parent;
        String filename;
        if (slash < 0) {
            parent = String("/");
            filename = filepath;
        } else {
            filename = filepath.substring(static_cast<uint32_t>(slash + 1));
            if (slash == 0)
                parent = String("/");
            else
                parent = filepath.substring(0, static_cast<uint32_t>(slash));
        }

        if (filename.empty())
            return false;

        FsDirectoryEntry entries[KLE_MAX_DIRECTORY_ENTRIES];
        uint32_t count = 0;
        if (!VFS::listDirectory(parent.c_str(), entries,
                                KLE_MAX_DIRECTORY_ENTRIES, &count))
            return false;

        for (uint32_t i = 0; i < count; ++i) {
            if (textEquals(entries[i].name, filename.c_str()) &&
                !entries[i].isDirectory) {
                *sizeOut = entries[i].size;
                return entries[i].size != 0u;
            }
        }
        return false;
    }

    bool validSignature(const uint8_t* file) {
        static const char prefix[] = "ValidKLE-SOS";
        for (uint32_t i = 0; i < sizeof(prefix) - 1u; ++i) {
            if (file[KLE_SIGNATURE_OFFSET + i] !=
                static_cast<uint8_t>(prefix[i]))
                return false;
        }

        // Three decimal version digits followed by a NUL terminator.
        for (uint32_t i = 0; i < 3u; ++i) {
            const uint8_t digit = file[KLE_SIGNATURE_OFFSET + 12u + i];
            if (digit < '0' || digit > '9')
                return false;
        }
        return file[KLE_SIGNATURE_OFFSET + 15u] == 0u;
    }

    void copyBytes(uint8_t* destination, const uint8_t* source,
                   uint32_t count) {
        for (uint32_t i = 0; i < count; ++i)
            destination[i] = source[i];
    }
}

KLExecutable::KLExecutable()
    : onstart_size(0), onend_size(0), pagesize(0), pid(0),
      fileData(nullptr), onstart(nullptr), onend(nullptr),
      fileSize(0), loaded(false) {
}

void KLExecutable::unload() {
    if (pid != 0u) {
        kleProcessManager.terminateProcess(pid);
        pid = 0u;
    }

    if (onstart != nullptr) {
        Heap::kfree(onstart);
        onstart = nullptr;
    }
    if (onend != nullptr) {
        Heap::kfree(onend);
        onend = nullptr;
    }
    if (fileData != nullptr) {
        Heap::kfree(fileData);
        fileData = nullptr;
    }

    onstart_size = 0;
    onend_size = 0;
    pagesize = 0;
    fileSize = 0;
    loaded = false;
}

void KLExecutable::initialize(String filepath) {
    unload();

    uint32_t actualSize = 0;
    if (!findFileSize(filepath, &actualSize) ||
        actualSize < KLE_HEADER_SIZE)
        return;

    fileData = static_cast<uint8_t*>(Heap::kmalloc(actualSize));
    if (fileData == nullptr)
        return;

    const int bytesRead = VFS::readFile(filepath.c_str(), fileData, actualSize);
    if (bytesRead < 0 || static_cast<uint32_t>(bytesRead) != actualSize) {
        unload();
        return;
    }
    fileSize = actualSize;

    // Parse the format's explicitly documented byte offsets.
    onstart_size = readU64LE(fileData + KLE_ONSTART_OFFSET);
    onend_size = readU64LE(fileData + KLE_ONEND_OFFSET);
    pagesize = readU32LE(fileData + KLE_PAGESIZE_OFFSET);

    if (!validSignature(fileData) || pagesize == 0u ||
        (pagesize & (pagesize - 1u)) != 0u) {
        unload();
        return;
    }

    // Section payloads follow the 0x2A-byte header:
    // [header][onstart bytes][onend bytes].
    const uint64_t payloadSize = onstart_size + onend_size;
    if (payloadSize < onstart_size ||
        payloadSize > static_cast<uint64_t>(actualSize - KLE_HEADER_SIZE) ||
        onstart_size > 0xFFFFFFFFu || onend_size > 0xFFFFFFFFu) {
        unload();
        return;
    }

    const uint32_t startBytes = static_cast<uint32_t>(onstart_size);
    const uint32_t endBytes = static_cast<uint32_t>(onend_size);
    const uint8_t* payload = fileData + KLE_HEADER_SIZE;

    if (startBytes != 0u) {
        onstart = static_cast<uint8_t*>(Heap::kmalloc(startBytes));
        if (onstart == nullptr) {
            unload();
            return;
        }
        copyBytes(onstart, payload, startBytes);
    }

    if (endBytes != 0u) {
        onend = static_cast<uint8_t*>(Heap::kmalloc(endBytes));
        if (onend == nullptr) {
            unload();
            return;
        }
        copyBytes(onend, payload + startBytes, endBytes);
    }

    // This creates a ProcMgr record only; it does not create an isolated
    // address space, scheduler context, or execute the loaded machine code.
    pid = kleProcessManager.createProcess("klexecutable");
    if (pid == 0u) {
        unload();
        return;
    }

    loaded = true;
}
