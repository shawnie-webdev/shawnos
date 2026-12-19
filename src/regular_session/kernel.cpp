#include "../recov_env/drivers/__init__.hpp"
#include "./programs/bash.hpp"
#include "./programs/klexec.hpp"
#include "api/kapi.hpp"
#include "api/pmm.hpp"
#include "./memory/vmm.hpp"
#include "./memory/heap.hpp"
#include "./filesystem/VFS.hpp"
#include "./filesystem/DevFS.hpp"
#include "./filesystem/FAT32.hpp"
#include "./libc/Registry.hpp"
#include "GlobalRegistry.hpp"
#include "./boot/Multiboot2.hpp"
#include <stdint.h>

namespace {
    bool validCleanShutdownValue(int value) { return value == 0 || value == 1; }

    [[noreturn]] void haltKernel() {
        for (;;)
            asm volatile("cli; hlt");
    }
}

extern "C" void kernel_entry(uint32_t magic, uint32_t multibootAddress) {
    // Registry storage is zero-initialized; reset it before drivers register keys.
    ShawnOS::dreg.initialize();
    ShawnOS::GlobalRegistry::initialize();

    Drivers::IDT::initialize();
    Drivers::IRQ::initialize();
    Drivers::Keyboard::initialize();
    const bool acpiReady = Drivers::ACPI::initialize();

    if (!ShawnOS::Boot::initialize(magic, multibootAddress))
        haltKernel();

    if (!PMM::initialize(multibootAddress))
        haltKernel();

    if (!VMM::initialize())
        haltKernel();

    // Initialize the selected display backend before writing to the terminal.
    // Terminal is the text-console layer on top of Display, not a hardware backend.
    ShawnOS::Boot::mapFramebuffer();

    if (!Display::initialize(Display::Backend::Auto))
        haltKernel();
    if (!Terminal::initialize())
        haltKernel();

    Terminal::clear();
    Terminal::write("ShawnOS display initialized.\n");
    Terminal::write("Backend: ");
    Terminal::write(Display::getBackend() == Display::Backend::Framebuffer
        ? "Framebuffer\n"
        : "VGA text mode\n");
    Terminal::write("Resolution: ");
    Terminal::write(static_cast<int>(Display::getWidth()));
    Terminal::write("x");
    Terminal::write(static_cast<int>(Display::getHeight()));
    Terminal::write("\n");

    Terminal::write("IDT initialized.\n");
    Terminal::write("PIC remapped; IRQs masked until registered.\n");
    Terminal::write(acpiReady
        ? "ACPI: initialized.\n"
        : "ACPI: tables or S5 sleep state unavailable.\n");

    Terminal::write("Physical memory manager initialized. Free 4 KiB pages: ");
    Terminal::write(static_cast<int>(PMM::getFreePageCount()));
    Terminal::write("\nPaging enabled.\n");

    Terminal::write("Initializing kernel heap...\n");
    if (!Heap::initialize()) {
        Terminal::write("ERROR: kernel heap initialization failed.\n");
        haltKernel();
    }

    Terminal::write("Kernel heap initialized.\n");
    if (!KAPI::initialize()) {
        Terminal::write("ERROR: KAPI driver registry initialization failed.\n");
        haltKernel();
    }
    Terminal::write("KAPI initialized; built-in display, keyboard, and disk interfaces registered.\n");
    Terminal::write("Initializing VFS, DevFS, and EtcFS...\n");
    if (!VFS::initialize()) {
        Terminal::write("ERROR: VFS initialization failed.\n");
        haltKernel();
    }

    bool firstBoot=false;
    Terminal::write("Checking system disk and partition table...\n");
    if (!DevFS::prepareBlankDisk(&firstBoot)) {
        Terminal::write("ERROR: disk has no supported MBR partition table or ATA initialization failed.\n");
        haltKernel();
    }
    if (firstBoot)
        Terminal::write("First boot detected: partition table created.\n");
    else
        Terminal::write("Existing MBR detected; checking root filesystem.\n");

    if (Drivers::FAT32::isBlankPartition("/dev/ide0n1p1")) {
        Terminal::write("Blank root partition detected; formatting FAT32...\n");
        if (!Drivers::FAT32::format("/dev/ide0n1p1")) {
            Terminal::write("ERROR: FAT32 first-boot formatting failed.\n");
            haltKernel();
        }
        Terminal::write("FAT32 formatting complete.\n");
    } else {
        Terminal::write("Root partition contains data; filesystem will not be reformatted.\n");
    }

    Terminal::write("Mounting root partition from /dev/ide0n1p1...\n");
    if (!VFS::mount("/dev/ide0n1p1", "/")) {
        Terminal::write("ERROR: root FAT32 partition mount failed.\n");
        Terminal::write("FAT32 mount diagnostic: ");
        Terminal::write(VFS::getLastMountError());
        Terminal::write("\n");
        haltKernel();
    }
    FsDirectoryEntry etcEntries[8];
    uint32_t etcCount = 0;
    if (!VFS::listDirectory("/etc", etcEntries, 8, &etcCount) &&
        !VFS::makeDirectory("/etc")) {
        Terminal::write("ERROR: could not create /etc on root partition.\n");
        haltKernel();
    }
    // Register before loading so the saved value can be restored.
    ShawnOS::Key cleanShutdownKey{};
    cleanShutdownKey.key = "kernel/clean-shutdown";
    cleanShutdownKey.type = ShawnOS::KeyType::RWKey;
    cleanShutdownKey.valueType = ShawnOS::RegistryValueType::IntegerSetter;
    cleanShutdownKey.dataint = 1;
    cleanShutdownKey.dataintSetter = validCleanShutdownValue;
    if (!ShawnOS::dreg.attach(cleanShutdownKey)) {
        Terminal::write("ERROR: could not register clean-shutdown status.\n");
        haltKernel();
    }
    Terminal::write("Loading registry configuration from /etc/registry.cfg...\n");
    if (!ShawnOS::dreg.load()) {
        Terminal::write("WARNING: registry configuration could not be loaded.\n");
    } else {
        Terminal::write("Registry configuration loaded (or initialized on first boot).\n");
    }
    Terminal::write("VFS initialized; /etc is persistent on the root partition.\n");
    if (!KLE::initialize()) {
        Terminal::write("ERROR: KLE module manager initialization failed.\n");
        haltKernel();
    }
    int previousCleanShutdown = 1;
    if (!ShawnOS::dreg.getInt("kernel/clean-shutdown", &previousCleanShutdown))
        previousCleanShutdown = 1;

    if (previousCleanShutdown == 0)
        Terminal::write("Previous session ended unexpectedly; recovery mode recommended.\n");

    if (!ShawnOS::dreg.updateInt("kernel/clean-shutdown", 0))
        Terminal::write("WARNING: could not persist unclean-session marker.\n");

    Terminal::write("KLE kernel module manager initialized.\n");
    Terminal::write("ShawnOS CLI starting...\n");
    bash_entry();
}
