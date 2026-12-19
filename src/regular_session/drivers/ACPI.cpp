#include "../../regular_session/drivers/ACPI.hpp"
#include "__init__.hpp"
#include "../../regular_session/libc/Registry.hpp"

namespace Drivers {
namespace ACPI {
namespace {
    struct __attribute__((packed)) SDTHeader {
        char signature[4];
        uint32_t length;
        uint8_t revision;
        uint8_t checksum;
        char oemId[6];
        char oemTableId[8];
        uint32_t oemRevision;
        uint32_t creatorId;
        uint32_t creatorRevision;
    };

    struct __attribute__((packed)) RSDP1 {
        char signature[8];
        uint8_t checksum;
        char oemId[6];
        uint8_t revision;
        uint32_t rsdtAddress;
    };

    struct GAS {
        uint8_t addressSpace;
        uint8_t bitWidth;
        uint8_t bitOffset;
        uint8_t accessSize;
        uint64_t address;
    };

    static SDTHeader* rsdt = 0;
    static uint16_t pm1aControl = 0;
    static uint16_t pm1bControl = 0;
    static uint8_t pm1ControlLength = 0;
    static uint8_t sleepTypeA = 0;
    static uint8_t sleepTypeB = 0;
    static GAS resetRegister = {};
    static uint8_t resetValue = 0;
    static bool hasResetRegister = false;
    static bool ready = false;

    uint8_t inb(uint16_t port) {
        uint8_t value;
        asm volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
        return value;
    }

    uint16_t inw(uint16_t port) {
        uint16_t value;
        asm volatile ("inw %1, %0" : "=a"(value) : "Nd"(port));
        return value;
    }

    void outb(uint16_t port, uint8_t value) {
        asm volatile ("outb %0, %1" :: "a"(value), "Nd"(port));
    }

    void outw(uint16_t port, uint16_t value) {
        asm volatile ("outw %0, %1" :: "a"(value), "Nd"(port));
    }

    bool checksumValid(const void* data, uint32_t length) {
        const uint8_t* bytes = static_cast<const uint8_t*>(data);
        uint8_t sum = 0;
        for (uint32_t i = 0; i < length; ++i)
            sum = static_cast<uint8_t>(sum + bytes[i]);
        return sum == 0;
    }

    bool signatureEquals(const char* actual, const char* expected) {
        for (unsigned i = 0; i < 4; ++i)
            if (actual[i] != expected[i])
                return false;
        return true;
    }

    RSDP1* scanRSDP(uint32_t start, uint32_t length) {
        for (uint32_t address = start; address + sizeof(RSDP1) <= start + length; address += 16) {
            RSDP1* candidate = reinterpret_cast<RSDP1*>(address);
            if (candidate->signature[0] != 'R' || candidate->signature[1] != 'S' ||
                candidate->signature[2] != 'D' || candidate->signature[3] != ' ' ||
                candidate->signature[4] != 'P' || candidate->signature[5] != 'T' ||
                candidate->signature[6] != 'R' || candidate->signature[7] != ' ')
                continue;
            if (checksumValid(candidate, sizeof(RSDP1)))
                return candidate;
        }
        return 0;
    }

    RSDP1* findRSDP() {
        // The EBDA segment pointer is stored by the BIOS at physical 0x40E.
        uint16_t ebdaSegment = *reinterpret_cast<volatile uint16_t*>(0x40E);
        uint32_t ebda = static_cast<uint32_t>(ebdaSegment) << 4;
        RSDP1* found = 0;
        if (ebda >= 0x400 && ebda < 0xA0000)
            found = scanRSDP(ebda, 1024);
        if (!found)
            found = scanRSDP(0xE0000, 0x20000);
        return found;
    }

    SDTHeader* findTable(const char* signature) {
        if (!rsdt || rsdt->length < sizeof(SDTHeader))
            return 0;
        uint32_t entries = (rsdt->length - sizeof(SDTHeader)) / sizeof(uint32_t);
        uint32_t* addresses = reinterpret_cast<uint32_t*>(
            reinterpret_cast<uint8_t*>(rsdt) + sizeof(SDTHeader));
        for (uint32_t i = 0; i < entries; ++i) {
            SDTHeader* table = reinterpret_cast<SDTHeader*>(addresses[i]);
            if (!table || table->length < sizeof(SDTHeader))
                continue;
            if (signatureEquals(table->signature, signature) &&
                checksumValid(table, table->length))
                return table;
        }
        return 0;
    }

    bool readAmlInteger(const uint8_t*& p, const uint8_t* end, uint64_t& value) {
        if (p >= end) return false;
        uint8_t opcode = *p++;
        if (opcode == 0x00) { value = 0; return true; } // ZeroOp
        if (opcode == 0x01) { value = 1; return true; } // OneOp
        if (opcode == 0x0A) { // BytePrefix
            if (p + 1 > end) return false;
            value = *p++; return true;
        }
        if (opcode == 0x0B) { // WordPrefix
            if (p + 2 > end) return false;
            value = p[0] | (static_cast<uint64_t>(p[1]) << 8); p += 2; return true;
        }
        if (opcode == 0x0C) { // DWordPrefix
            if (p + 4 > end) return false;
            value = p[0] | (static_cast<uint64_t>(p[1]) << 8) |
                    (static_cast<uint64_t>(p[2]) << 16) |
                    (static_cast<uint64_t>(p[3]) << 24);
            p += 4; return true;
        }
        if (opcode == 0x0E) { // QWordPrefix
            if (p + 8 > end) return false;
            value = 0;
            for (unsigned i = 0; i < 8; ++i)
                value |= static_cast<uint64_t>(p[i]) << (i * 8);
            p += 8; return true;
        }
        return false;
    }

    bool readPackageLength(const uint8_t*& p, const uint8_t* end, uint32_t& length) {
        if (p >= end) return false;
        uint8_t lead = *p++;
        uint8_t follow = lead >> 6;
        if (follow == 0) {
            length = lead & 0x3F;
            return true;
        }
        if (p + follow > end) return false;
        length = lead & 0x0F;
        for (uint8_t i = 0; i < follow; ++i)
            length |= static_cast<uint32_t>(*p++) << (4 + i * 8);
        return true;
    }

    bool findS5(SDTHeader* dsdt) {
        if (!dsdt || dsdt->length <= sizeof(SDTHeader))
            return false;
        const uint8_t* aml = reinterpret_cast<const uint8_t*>(dsdt) + sizeof(SDTHeader);
        const uint8_t* end = reinterpret_cast<const uint8_t*>(dsdt) + dsdt->length;

        // Basic AML NameOp + PackageOp parser for the conventional root-level _S5 object.
        for (const uint8_t* p = aml; p + 7 < end; ++p) {
            if (p[0] != 0x08 || p[1] != '_' || p[2] != 'S' ||
                p[3] != '5' || p[4] != '_' || p[5] != 0x12)
                continue;

            const uint8_t* q = p + 6;
            uint32_t packageLength = 0;
            if (!readPackageLength(q, end, packageLength) || packageLength < 3)
                continue;
            const uint8_t* packageEnd = q + packageLength - 1;
            if (packageEnd > end || q >= packageEnd)
                continue;

            uint8_t elements = *q++;
            if (elements < 2)
                continue;
            uint64_t a = 0, b = 0;
            if (!readAmlInteger(q, packageEnd, a) ||
                !readAmlInteger(q, packageEnd, b))
                continue;
            if (a > 7 || b > 7)
                continue;
            sleepTypeA = static_cast<uint8_t>(a);
            sleepTypeB = static_cast<uint8_t>(b);
            return true;
        }
        return false;
    }

    bool acpiEnabled() {
        if (!pm1aControl || pm1ControlLength < 2)
            return false;
        // SCI_EN is bit 0 in PM1 Control. Do not issue sleep writes while
        // firmware has left legacy ACPI mode active.
        return (inw(pm1aControl) & 1) != 0;
    }

    void haltForever() {
        for (;;) asm volatile ("cli; hlt");
    }


    bool isBoolish(int v) { return (v == 0 || v == 1); }
}

int isAvailableINT();


using namespace ShawnOS;

bool initialize() {
    ready = false;
    ShawnOS::Key readyKey{};
    readyKey.key = "acpi/isready";
    readyKey.type = ShawnOS::KeyType::ROKey;
    readyKey.valueType = ShawnOS::RegistryValueType::IntegerGetter;
    readyKey.dataintGetter = isAvailableINT;
    ShawnOS::dreg.attach(readyKey);
    RSDP1* rsdp = findRSDP();
    if (!rsdp || !rsdp->rsdtAddress)
        return false;

    rsdt = reinterpret_cast<SDTHeader*>(rsdp->rsdtAddress);
    if (!signatureEquals(rsdt->signature, "RSDT") ||
        rsdt->length < sizeof(SDTHeader) || !checksumValid(rsdt, rsdt->length))
        return false;

    SDTHeader* fadt = findTable("FACP");
    if (!fadt || fadt->length < 90)
        return false;

    const uint8_t* f = reinterpret_cast<const uint8_t*>(fadt);
    uint32_t dsdtAddress = *reinterpret_cast<const uint32_t*>(f + 40);
    pm1aControl = *reinterpret_cast<const uint32_t*>(f + 64) & 0xFFFF;
    pm1bControl = *reinterpret_cast<const uint32_t*>(f + 68) & 0xFFFF;
    pm1ControlLength = f[89];

    // FADT ResetReg GAS (offset 116) and ResetValue (offset 128).
    if (fadt->length >= 129 && ( *reinterpret_cast<const uint32_t*>(f + 112) & (1u << 10))) {
        const uint8_t* gas = f + 116;
        resetRegister.addressSpace = gas[0];
        resetRegister.bitWidth = gas[1];
        resetRegister.bitOffset = gas[2];
        resetRegister.accessSize = gas[3];
        resetRegister.address = *reinterpret_cast<const uint64_t*>(gas + 4);
        resetValue = f[128];
        hasResetRegister = resetRegister.address != 0;
    }

    SDTHeader* dsdt = reinterpret_cast<SDTHeader*>(dsdtAddress);
    if (!dsdt || !signatureEquals(dsdt->signature, "DSDT") ||
        dsdt->length < sizeof(SDTHeader) || !checksumValid(dsdt, dsdt->length))
        return false;

    ready = findS5(dsdt);

    // init registry main

    Key k{};
    k.type = KeyType::RWKey;
    k.valueType = RegistryValueType::IntegerSetter;

    k.key = "acpi/ison";
    k.dataint = 1;
    k.dataintSetter = isBoolish;
    if (!dreg.attach(k)) return false;

    return ready;
}

bool isAvailable() {
    return ready;
}

int isAvailableINT() {
    int r = ready;
    return r;
}

bool shutdown() {
    if (!ready || !acpiEnabled())
        return false;

    uint32_t savedFlags;
    asm volatile ("pushfl; popl %0" : "=r"(savedFlags));
    asm volatile ("cli");

    uint16_t a = inw(pm1aControl);
    a = static_cast<uint16_t>((a & ~(7u << 10)) |
        (static_cast<uint16_t>(sleepTypeA) << 10) | (1u << 13));
    outw(pm1aControl, a);

    if (pm1bControl) {
        uint16_t b = inw(pm1bControl);
        b = static_cast<uint16_t>((b & ~(7u << 10)) |
            (static_cast<uint16_t>(sleepTypeB) << 10) | (1u << 13));
        outw(pm1bControl, b);
    }

    // A successful S5 transition stops execution. If we are still running
    // after this bounded wait, report failure so the caller can undo its
    // clean-shutdown marker instead of falsely recording a clean shutdown.
    for (volatile uint32_t i = 0; i < 10000000u; ++i)
        asm volatile ("pause");

    if (savedFlags & (1u << 9))
        asm volatile ("sti");
    return false;
}

bool reboot() {
    uint32_t savedFlags;
    asm volatile ("pushfl; popl %0" : "=r"(savedFlags));
    asm volatile ("cli");

    if (hasResetRegister) {
        if (resetRegister.addressSpace == 1 && resetRegister.address <= 0xFFFF) {
            outb(static_cast<uint16_t>(resetRegister.address), resetValue);
            for (volatile uint32_t i = 0; i < 1000000u; ++i)
                asm volatile ("pause");
        } else if (resetRegister.addressSpace == 0 &&
                   resetRegister.address <= 0xFFFFFFFFULL) {
            *reinterpret_cast<volatile uint8_t*>(
                static_cast<uint32_t>(resetRegister.address)) = resetValue;
            for (volatile uint32_t i = 0; i < 1000000u; ++i)
                asm volatile ("pause");
        }
    }

    // Legacy 8042 reset fallback. Do not write while the input buffer is full.
    bool inputBufferEmpty = false;
    for (uint32_t i = 0; i < 1000000u; ++i) {
        if ((inb(0x64) & 0x02) == 0) {
            inputBufferEmpty = true;
            break;
        }
        asm volatile ("pause");
    }

    if (inputBufferEmpty) {
        outb(0x64, 0xFE);
        for (volatile uint32_t i = 0; i < 1000000u; ++i)
            asm volatile ("pause");
    }

    // If neither reset mechanism restarted the machine, return control to
    // the shell. It will restore kernel/clean-shutdown to zero.
    if (savedFlags & (1u << 9))
        asm volatile ("sti");
    return false;
}
}
}
