/* ShawnOS ProcMgr (Process Manager)
 * Freestanding implementation: no hosted C++ standard library required.
 */
#pragma once

#include <stdint.h>

constexpr uint32_t PROCESS_NAME_MAX = 63u;

struct MemoryRange {
    uint32_t start;
    uint32_t end;
};

enum class ProcessState : uint8_t {
    Ready,
    Running,
    Blocked,
    Terminated
};

struct Process {
    uint32_t pid;
    char name[PROCESS_NAME_MAX + 1u];
    MemoryRange memrange;
    ProcessState state;
    Process* next;
};

class ProcessManager {
public:
    Process* processList;
    uint32_t nextPID;

    ProcessManager();

    void initialize();
    uint32_t createProcess(const char* name);
    bool terminateProcess(uint32_t pid);
    Process* getProcess(uint32_t pid);
};
