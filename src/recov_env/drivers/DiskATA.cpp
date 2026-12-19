#include "../../regular_session/drivers/DiskATA.hpp"

namespace {

constexpr uint16_t DATA    = 0x1F0;
constexpr uint16_t COUNT   = 0x1F2;
constexpr uint16_t LBA0    = 0x1F3;
constexpr uint16_t LBA1    = 0x1F4;
constexpr uint16_t LBA2    = 0x1F5;
constexpr uint16_t DRIVE   = 0x1F6;
constexpr uint16_t STATUS  = 0x1F7;
constexpr uint16_t COMMAND = 0x1F7;

constexpr uint8_t BSY = 0x80;
constexpr uint8_t DF  = 0x20;
constexpr uint8_t ERR = 0x01;
constexpr uint8_t DRQ = 0x08;

constexpr uint32_t TIMEOUT = 1000000;

inline void outb(uint16_t port, uint8_t value) {
    asm volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

inline uint8_t inb(uint16_t port) {
    uint8_t value;
    asm volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

inline uint16_t inw(uint16_t port) {
    uint16_t value;
    asm volatile("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

inline void outw(uint16_t port, uint16_t value) {
    asm volatile("outw %0, %1" : : "a"(value), "Nd"(port));
}

void delay400ns() {
    for (int i = 0; i < 4; ++i) {
        (void)inb(0x3F6);
    }
}

bool waitStatus(bool requireData) {
    for (uint32_t i = 0; i < TIMEOUT; ++i) {
        uint8_t status = inb(STATUS);
        if (status == 0 || status == 0xFF) {
            return false;
        }
        if (status & BSY) {
            continue;
        }
        if (status & (ERR | DF)) {
            return false;
        }
        if (!requireData || (status & DRQ)) {
            return true;
        }
    }
    return false;
}

bool issue(uint32_t lba, uint8_t cmd) {
    if (lba > 0x0FFFFFFF) {
        return false;
    }

    outb(DRIVE, static_cast<uint8_t>(0xE0 | ((lba >> 24) & 0x0F)));
    delay400ns();
    if (!waitStatus(false)) {
        return false;
    }

    outb(COUNT, 1);
    outb(LBA0, static_cast<uint8_t>(lba));
    outb(LBA1, static_cast<uint8_t>(lba >> 8));
    outb(LBA2, static_cast<uint8_t>(lba >> 16));
    outb(COMMAND, cmd);

    return waitStatus(true);
}

} // namespace

bool Drivers::Disk::identify(uint32_t* sectors) {
    if (!sectors) {
        return false;
    }

    outb(DRIVE, 0xA0);
    delay400ns();
    outb(COUNT, 0);
    outb(LBA0, 0);
    outb(LBA1, 0);
    outb(LBA2, 0);
    outb(COMMAND, 0xEC);

    uint8_t status = inb(STATUS);
    if (!status || status == 0xFF) {
        return false;
    }

    for (uint32_t i = 0; i < TIMEOUT; ++i) {
        status = inb(STATUS);
        if (status & BSY) {
            continue;
        }
        if (status & (ERR | DF)) {
            return false;
        }
        if (status & DRQ) {
            break;
        }
        if (i + 1 == TIMEOUT) {
            return false;
        }
    }

    uint16_t words[256];
    for (int i = 0; i < 256; ++i) {
        words[i] = inw(DATA);
    }

    uint32_t count = static_cast<uint32_t>(words[60]) |
                     (static_cast<uint32_t>(words[61]) << 16);
    if (!count) {
        return false;
    }

    *sectors = count;
    return true;
}

bool Drivers::Disk::readSector(uint32_t lba, uint8_t* buffer) {
    if (!buffer || !issue(lba, 0x20)) {
        return false;
    }

    for (int i = 0; i < 256; ++i) {
        uint16_t word = inw(DATA);
        buffer[i * 2]     = static_cast<uint8_t>(word);
        buffer[i * 2 + 1] = static_cast<uint8_t>(word >> 8);
    }

    delay400ns();
    return waitStatus(false);
}

bool Drivers::Disk::writeSector(uint32_t lba, const uint8_t* buffer) {
    if (!buffer || !issue(lba, 0x30)) {
        return false;
    }

    for (int i = 0; i < 256; ++i) {
        uint16_t word = static_cast<uint16_t>(buffer[i * 2]) |
                        (static_cast<uint16_t>(buffer[i * 2 + 1]) << 8);
        outw(DATA, word);
    }

    delay400ns();
    return waitStatus(false);
}