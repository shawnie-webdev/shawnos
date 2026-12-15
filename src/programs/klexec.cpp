#include "klexec.hpp"
#include "../posix-compat/procmgr.hpp"
#include "../filesystem/VFS.hpp"
#include "../libc/String.hpp"

using namespace ShawnOS;
using namespace VFS;

/* .kle FILE HEADER
    0x00 - 0x08 - On start size
    0x09 - 0x11 - On end size
    0x12 - 0x1A - Page size
    0x1A - 0x2A - .kle file header check

    KLE FILE HEADER CHECK 
    ValidKLE-SOSxxx[null terminator]

    * where 'xxx' is a 3-digit number
    * 'xxx' is a KLE file version, for
    * example 001
    
*/

void KLExecutable::initialize(String filepath) {
    // Unload file
    uint8_t fileData[];
    int size = VFS::readFile(
        filepath.c_str,
        fileData,
        sizeof(fileData)
    );



    // Create a proccess and get a PID
    pid = ProcessManager::createProcess("klexecutable");
}