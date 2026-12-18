#pragma once

#include <stdint.h>

namespace Drivers {
namespace ACPI {
    // Discovers the RSDP, RSDT, FADT and the firmware's AML _S5 package.
    bool initialize();
    bool isAvailable();

    // Return false if the required firmware information is unavailable.
    // Successful calls should not return because the machine powers off/resets.
    bool shutdown();
    bool reboot();
}
}
