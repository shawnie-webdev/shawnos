/* ShawnOS ProcMgr (Process Manager) */

#include "procmgr.hpp"
#include "../memory/heap.hpp"

namespace {
    uint32_t stringLength(const char* text) {
        if (text == nullptr)
            return 0;

        uint32_t length = 0;
        while (text[length] != '\0')
            ++length;
        return length;
    }

    void copyName(char* destination, const char* source, uint32_t length) {
        for (uint32_t i = 0; i < length; ++i)
            destination[i] = source[i];
        destination[length] = '\0';
    }
}

ProcessManager::ProcessManager()
    : processList(nullptr), nextPID(1u) {
}

void ProcessManager::initialize() {
    // Release any records left by an earlier initialization.
    Process* current = processList;
    while (current != nullptr) {
        Process* next = current->next;
        Heap::kfree(current);
        current = next;
    }

    processList = nullptr;
    nextPID = 1u;
}

uint32_t ProcessManager::createProcess(const char* name) {
    if (name == nullptr)
        return 0u;

    const uint32_t length = stringLength(name);
    if (length == 0u || length > PROCESS_NAME_MAX)
        return 0u;

    Process* process = static_cast<Process*>(Heap::kmalloc(sizeof(Process)));
    if (process == nullptr)
        return 0u;

    // Find an unused non-zero PID, including after integer wraparound.
    uint32_t candidate = nextPID;
    if (candidate == 0u)
        candidate = 1u;

    const uint32_t firstCandidate = candidate;
    while (getProcess(candidate) != nullptr) {
        ++candidate;
        if (candidate == 0u)
            candidate = 1u;

        if (candidate == firstCandidate) {
            Heap::kfree(process);
            return 0u;
        }
    }

    process->pid = candidate;
    copyName(process->name, name, length);
    process->memrange.start = 0u;
    process->memrange.end = 0u;
    process->state = ProcessState::Ready;
    process->next = processList;

    processList = process;
    nextPID = candidate + 1u;
    if (nextPID == 0u)
        nextPID = 1u;

    return candidate;
}

bool ProcessManager::terminateProcess(uint32_t pid) {
    if (pid == 0u)
        return false;

    Process* previous = nullptr;
    Process* current = processList;

    while (current != nullptr) {
        if (current->pid == pid) {
            if (previous != nullptr)
                previous->next = current->next;
            else
                processList = current->next;

            current->state = ProcessState::Terminated;
            Heap::kfree(current);
            return true;
        }

        previous = current;
        current = current->next;
    }

    return false;
}

Process* ProcessManager::getProcess(uint32_t pid) {
    if (pid == 0u)
        return nullptr;

    Process* current = processList;
    while (current != nullptr) {
        if (current->pid == pid)
            return current;
        current = current->next;
    }

    return nullptr;
}
