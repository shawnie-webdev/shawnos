#include "heap.hpp"
#include "vmm.hpp"
#include "../api/pmm.hpp"

namespace {
    constexpr uint32_t HEAP_BASE  = 0xD0000000u;
    constexpr uint32_t HEAP_LIMIT = 0xD1000000u; // 16 MiB initial heap ceiling
    constexpr uint32_t BLOCK_MAGIC = 0x48454150u; // "HEAP"

    struct alignas(16) Block {
        uint32_t magic;
        uint32_t size;       // Payload size, excluding this header.
        bool free;
        uint8_t padding[7];
        Block* previous;
        Block* next;
    };

    static_assert((sizeof(Block) % Heap::ALIGNMENT) == 0,
                  "Heap block headers must preserve payload alignment");

    uint32_t heapEnd = HEAP_BASE;
    Block* firstBlock = nullptr;
    Block* lastBlock = nullptr;
    bool initialized = false;

    uint32_t saveAndDisableInterrupts() {
        uint32_t flags;
        asm volatile("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
        return flags;
    }

    void restoreInterrupts(uint32_t flags) {
        asm volatile("pushl %0; popfl" : : "r"(flags) : "memory");
    }

    bool alignSize(uint32_t value, uint32_t* result) {
        if (result == nullptr ||
            value > 0xFFFFFFFFu - (Heap::ALIGNMENT - 1u))
            return false;

        *result = (value + Heap::ALIGNMENT - 1u) &
                  ~(Heap::ALIGNMENT - 1u);
        return true;
    }

    void mergeWithNext(Block* block) {
        if (block == nullptr || block->next == nullptr ||
            !block->next->free)
            return;

        Block* next = block->next;
        const uint32_t expectedNext =
            reinterpret_cast<uint32_t>(block) +
            sizeof(Block) + block->size;

        if (reinterpret_cast<uint32_t>(next) != expectedNext)
            return;

        block->size += sizeof(Block) + next->size;
        block->next = next->next;

        if (block->next != nullptr)
            block->next->previous = block;
        else
            lastBlock = block;
    }

    bool growHeap(uint32_t minimumPayload) {
        if (heapEnd >= HEAP_LIMIT ||
            minimumPayload > HEAP_LIMIT - heapEnd - sizeof(Block))
            return false;

        const uint32_t required = minimumPayload + sizeof(Block);
        const uint32_t pages =
            (required + VMM::PAGE_SIZE - 1u) / VMM::PAGE_SIZE;
        const uint32_t bytes = pages * VMM::PAGE_SIZE;

        if (bytes > HEAP_LIMIT - heapEnd)
            return false;

        const uint32_t oldEnd = heapEnd;
        uint32_t mapped = 0;

        while (mapped < bytes) {
            const uint32_t frame = PMM::allocatePage();
            if (frame == 0)
                break;

            if (!VMM::mapPage(oldEnd + mapped, frame,
                              VMM::PAGE_WRITABLE)) {
                PMM::freePage(frame);
                break;
            }

            mapped += VMM::PAGE_SIZE;
        }

        if (mapped != bytes) {
            while (mapped != 0) {
                mapped -= VMM::PAGE_SIZE;
                uint32_t physical;
                if (VMM::translate(oldEnd + mapped, &physical)) {
                    VMM::unmapPage(oldEnd + mapped);
                    PMM::freePage(physical & 0xFFFFF000u);
                }
            }
            return false;
        }

        heapEnd += bytes;

        // Extend the last free block when it reaches the old heap end.
        if (lastBlock != nullptr && lastBlock->free &&
            reinterpret_cast<uint32_t>(lastBlock) +
                sizeof(Block) + lastBlock->size == oldEnd) {
            lastBlock->size += bytes;
            return true;
        }

        auto* block = reinterpret_cast<Block*>(oldEnd);
        block->magic = BLOCK_MAGIC;
        block->size = bytes - sizeof(Block);
        block->free = true;
        block->previous = lastBlock;
        block->next = nullptr;

        if (lastBlock != nullptr)
            lastBlock->next = block;
        else
            firstBlock = block;

        lastBlock = block;
        return true;
    }

    Block* findFreeBlock(uint32_t size) {
        for (Block* block = firstBlock; block != nullptr;
             block = block->next) {
            if (block->magic == BLOCK_MAGIC && block->free &&
                block->size >= size)
                return block;
        }
        return nullptr;
    }

    void splitBlock(Block* block, uint32_t requested) {
        if (block->size < requested + sizeof(Block) + Heap::ALIGNMENT)
            return;

        auto* remainder = reinterpret_cast<Block*>(
            reinterpret_cast<uint32_t>(block) + sizeof(Block) + requested);

        remainder->magic = BLOCK_MAGIC;
        remainder->size = block->size - requested - sizeof(Block);
        remainder->free = true;
        remainder->previous = block;
        remainder->next = block->next;

        if (remainder->next != nullptr)
            remainder->next->previous = remainder;
        else
            lastBlock = remainder;

        block->next = remainder;
        block->size = requested;
    }
}

namespace Heap {
    bool initialize() {
        const uint32_t flags = saveAndDisableInterrupts();

        if (initialized) {
            restoreInterrupts(flags);
            return true;
        }

        if (!VMM::isMapped(0x00100000u)) {
            restoreInterrupts(flags);
            return false;
        }

        heapEnd = HEAP_BASE;
        firstBlock = nullptr;
        lastBlock = nullptr;
        initialized = true;

        restoreInterrupts(flags);
        return true;
    }

    void* kmalloc(uint32_t size) {
        if (size == 0)
            size = 1;

        uint32_t requested;
        if (!alignSize(size, &requested))
            return nullptr;

        const uint32_t flags = saveAndDisableInterrupts();

        if (!initialized) {
            restoreInterrupts(flags);
            return nullptr;
        }

        Block* block = findFreeBlock(requested);
        if (block == nullptr) {
            if (!growHeap(requested)) {
                restoreInterrupts(flags);
                return nullptr;
            }
            block = findFreeBlock(requested);
        }

        if (block == nullptr) {
            restoreInterrupts(flags);
            return nullptr;
        }

        splitBlock(block, requested);
        block->free = false;

        void* result = reinterpret_cast<void*>(
            reinterpret_cast<uint32_t>(block) + sizeof(Block));

        restoreInterrupts(flags);
        return result;
    }

    void kfree(void* pointer) {
        if (pointer == nullptr)
            return;

        const uint32_t address = reinterpret_cast<uint32_t>(pointer);
        const uint32_t flags = saveAndDisableInterrupts();

        // Find the exact allocation before touching memory derived from the
        // caller's pointer. This safely rejects foreign/interior pointers.
        Block* block = firstBlock;
        while (block != nullptr) {
            if (reinterpret_cast<uint32_t>(block) + sizeof(Block) == address)
                break;
            block = block->next;
        }

        if (block == nullptr || block->magic != BLOCK_MAGIC || block->free) {
            restoreInterrupts(flags);
            return;
        }

        block->free = true;
        mergeWithNext(block);

        if (block->previous != nullptr && block->previous->free)
            mergeWithNext(block->previous);

        restoreInterrupts(flags);
    }
    void* krealloc(void* pointer, uint32_t newSize) {
        if (pointer == nullptr)
            return newSize == 0 ? nullptr : kmalloc(newSize);
        if (newSize == 0) {
            kfree(pointer);
            return nullptr;
        }

        uint32_t requested;
        if (!alignSize(newSize, &requested))
            return nullptr;

        const uint32_t flags = saveAndDisableInterrupts();
        const uint32_t address = reinterpret_cast<uint32_t>(pointer);
        Block* block = firstBlock;

        while (block != nullptr &&
               reinterpret_cast<uint32_t>(block) + sizeof(Block) != address)
            block = block->next;

        if (block == nullptr || block->magic != BLOCK_MAGIC || block->free) {
            restoreInterrupts(flags);
            return nullptr;
        }

        const uint32_t oldSize = block->size;

        if (requested <= oldSize) {
            splitBlock(block, requested);
            if (block->next != nullptr && block->next->free)
                mergeWithNext(block);
            restoreInterrupts(flags);
            return pointer;
        }

        if (block->next != nullptr && block->next->free) {
            mergeWithNext(block);
            if (block->size >= requested) {
                splitBlock(block, requested);
                restoreInterrupts(flags);
                return pointer;
            }
        }

        // Keep the original allocation intact if the replacement fails.
        void* replacement = kmalloc(newSize);
        if (replacement == nullptr) {
            restoreInterrupts(flags);
            return nullptr;
        }

        auto* source = static_cast<const uint8_t*>(pointer);
        auto* destination = static_cast<uint8_t*>(replacement);
        for (uint32_t i = 0; i < oldSize; ++i)
            destination[i] = source[i];

        kfree(pointer);
        restoreInterrupts(flags);
        return replacement;
    }

}
