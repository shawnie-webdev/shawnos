#include "./drivers/__init__.hpp"
#include "./filesystem/VFS.hpp"
#include "./filesystem/DevFS.hpp"
#include "./filesystem/FAT32.hpp"
#include "./libc/Registry.hpp"
#include "GlobalRegistry.hpp"
#include "./boot/Multiboot2.hpp"
#include <stdint.h>

#include "RecoveryEnvironment.hpp"

namespace {
    bool validCleanShutdownValue(int value) { return value == 0 || value == 1; }

    [[noreturn]] void haltKernel() {
        for (;;)
            asm volatile("cli; hlt");
    }
}

extern "C" void kernel_entry(uint32_t magic, uint32_t multibootAddress) {
    // 1. Initialize kernel registries
    ShawnOS::dreg.initialize();
    ShawnOS::GlobalRegistry::initialize();

    // 2. Initialize interrupt infrastructure
    Drivers::IDT::initialize();
    Drivers::IRQ::initialize();

    // 3. Initialize boot information and framebuffer
    if (!ShawnOS::Boot::initialize(magic, multibootAddress))
        haltKernel();

    // Framebuffer support is optional. If mapping fails or GRUB did not
    // provide a usable framebuffer, Display::initialize(Auto) can use VGA.
    const bool framebufferMapped = ShawnOS::Boot::mapFramebuffer();

    // 4. Initialize display
    if (!Display::initialize(Display::Backend::Auto))
        haltKernel();

    // 5. Initialize terminal
    if (!Terminal::initialize())
        haltKernel();

    Terminal::clear();
    Terminal::write("ShawnOS recovery environment\n");
    Terminal::write("Display initialized.\n");
    if (framebufferMapped) {
        Terminal::write("Framebuffer mapped successfully.\n");
    } else {
        Terminal::write("Framebuffer unavailable; using VGA fallback if supported.\n");
    }
    Terminal::write(Display::getBackend() == Display::Backend::Framebuffer
        ? "Display backend: Multiboot2 framebuffer.\n"
        : "Display backend: VGA text mode.\n");

    // 6. Initialize ACPI
    const bool acpiReady = Drivers::ACPI::initialize();

    Terminal::write(acpiReady
        ? "ACPI initialized.\n"
        : "ACPI unavailable.\n");

    // 7. Initialize keyboard
    Drivers::Keyboard::initialize();

    Terminal::write("Keyboard initialized.\n");

    // 8. Initialize VFS
    Terminal::write("Initializing VFS...\n");

    if (!VFS::initialize()) {
        Terminal::write("ERROR: VFS initialization failed.\n");
        haltKernel();
    }

    // 9. Initialize disk and filesystem devices
    bool firstBoot = false;

    Terminal::write("Checking system disk...\n");

    if (!DevFS::prepareBlankDisk(&firstBoot)) {
        Terminal::write("ERROR: Disk initialization failed.\n");
        haltKernel();
    }


    // TODO: code
    Terminal::write("Launching RecovEnv");
    launchRecovEnv();
}
