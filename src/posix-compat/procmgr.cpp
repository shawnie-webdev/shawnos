/* ShawnOS ProcMgr (Process Manager) */

#include <stdint.h>
#include <vector>
#include <string>

class MemoryRange {
public:
    uint32_t start = 0;
    uint32_t end = 0;
};

enum class ProcessState {
    Ready,
    Running,
    Blocked,
    Terminated
};

class Process {
public:
    uint32_t pid = 0;
    std::string name;
    MemoryRange memrange;
    ProcessState state = ProcessState::Ready;
};

class ProcessManager {
public:
    std::vector<Process> processList;

    uint32_t nextPID = 1;
    

    void initialize() {

    };
    uint32_t createProcess(const std::string& name);
    bool terminateProcess(uint32_t pid);
    Process* getProcess(uint32_t pid);
};