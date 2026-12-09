
#include "Disk.hpp"

namespace {

    constexpr uint16_t DATA       = 0x1F0;
    constexpr uint16_t ERROR_REG  = 0x1F1;
    constexpr uint16_t SECCOUNT   = 0x1F2;
    constexpr uint16_t LBA_LOW    = 0x1F3;
    constexpr uint16_t LBA_MID    = 0x1F4;
    constexpr uint16_t LBA_HIGH   = 0x1F5;
    constexpr uint16_t DRIVE      = 0x1F6;
    constexpr uint16_t STATUS     = 0x1F7;
    constexpr uint16_t COMMAND    = 0x1F7;

    constexpr uint8_t BSY = 0x80;
    constexpr uint8_t DF  = 0x20;
    constexpr uint8_t ERR = 0x01;
    constexpr uint8_t DRQ = 0x08;

    constexpr uint32_t TIMEOUT = 1000000;

    inline void outb(uint16_t port, uint8_t value) {
        asm volatile (
            "outb %0, %1"
            :
            : "a"(value), "Nd"(port)
        );
    }

    inline uint8_t inb(uint16_t port) {
        uint8_t value;

        asm volatile (
            "inb %1, %0"
            : "=a"(value)
            : "Nd"(port)
        );

        return value;
    }

    inline uint16_t inw(uint16_t port) {
        uint16_t value;

        asm volatile (
            "inw %1, %0"
            : "=a"(value)
            : "Nd"(port)
        );

        return value;
    }

    // Approximately 400 ns of ATA I/O delay.
    void ioWait() {
        for (int i = 0; i < 4; ++i)
            (void)inb(STATUS);
    }

    bool waitForData() {
        for (uint32_t i = 0; i < TIMEOUT; ++i) {
            uint8_t status = inb(STATUS);

            if (status == 0x00 || status == 0xFF)
                return false;

            if (status & (ERR | DF))
                return false;

            if (!(status & BSY) && (status & DRQ))
                return true;
        }

        return false;
    }

}

bool Drivers::Disk::readSector(
    uint32_t lba,
    uint16_t* buffer
) {
    // This implementation supports 28-bit LBA.
    if (buffer == nullptr || lba > 0x0FFFFFFF)
        return false;

    // Select primary-channel master in LBA mode.
    outb(DRIVE, 0xE0 | ((lba >> 24) & 0x0F));

    ioWait();

    // Make sure the drive is no longer busy.
    bool ready = false;

    for (uint32_t i = 0; i < TIMEOUT; ++i) {
        uint8_t status = inb(STATUS);

        if (status == 0x00 || status == 0xFF)
            return false;

        if (status & (ERR | DF))
            return false;

        if (!(status & BSY)) {
            ready = true;
            break;
        }
    }

    if (!ready)
        return false;

    // Request one sector.
    outb(SECCOUNT, 1);
    outb(LBA_LOW,  lba & 0xFF);
    outb(LBA_MID,  (lba >> 8) & 0xFF);
    outb(LBA_HIGH, (lba >> 16) & 0xFF);

    // READ SECTORS command.
    outb(COMMAND, 0x20);

    // Wait for the controller to provide data.
    if (!waitForData())
        return false;

    // One sector = 512 bytes = 256 words.
    for (int i = 0; i < 256; ++i)
        buffer[i] = inw(DATA);

    return true;
}
```

This implementation:
- Uses 28-bit LBA addressing.
- Reads one 512-byte sector.
- Checks for absent devices, errors and timeouts.
- Uses polling rather than interrupts.

It assumes a 512-byte logical sector and a legacy ATA-compatible primary master. It doesn't yet implement drive identification, writes, multiple-sector transfers, or modern AHCI/NVMe.

## 4. Attach a virtual HDD in QEMU

Create a 16 MB virtual disk:

```bash
qemu-img create -f raw shawnos-disk.img 16M
```

When launching QEMU, attach it as an IDE disk:

```bash
-drive file=shawnos-disk.img,format=raw,if=ide,index=0
```

For example, add that argument to your existing QEMU command. Keep your GRUB ISO attached as well.

## 5. Test the driver

Add the disk header to `src/drivers/__init__.hpp`:

```cpp
#include "Disk.hpp"
```

Then temporarily test sector 0 in `kernel.cpp`:

```cpp
#include "drivers/__init__.hpp"

extern "C" void kernel_entry() {
    static uint16_t sector[256];

    Terminal::write("ShawnOS ATA test\n");

    if (Drivers::Disk::readSector(0, sector)) {
        Terminal::write("Sector 0 read successfully!\n");

        // Print the first two bytes.
        Terminal::write(static_cast<int>(sector[0] & 0xFF));
        Terminal::write("\n");
        Terminal::write(static_cast<int>(sector[0] >> 8));
    } else {
        Terminal::write("ATA read failed!\n");
    }

    while (true) {
        asm volatile ("hlt");
    }
}