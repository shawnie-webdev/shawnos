#include "GlobalRegistry.hpp"
#include "libc/Registry.hpp"
extern "C" [[noreturn]] void shawnos_kernel_panic(const char* reason);
extern "C" int shawnos_kernel_panic_state();
namespace {
int panicState() { return shawnos_kernel_panic_state(); }
int sysrqTrigger(const char* args) {
    int enabled = 0;\n    if (!ShawnOS::dreg.getInt("sysrq/enabled", &enabled) || !enabled) return -3;\n    if (!args || !*args) return -1;
    if (args[0] == 'c' || args[0] == 'C')
        shawnos_kernel_panic("SysRq-triggered panic");
    if (args[0] == 'p' || args[0] == 'P')
        shawnos_kernel_panic("SysRq panic request");
    return -2;
}
}
namespace ShawnOS::GlobalRegistry {
void initialize() {
    Key key{};
    key.type = KeyType::ROKey; key.valueType = RegistryValueType::IntegerGetter;
    key.key = "kernel/panic/state"; key.dataintGetter = panicState; dreg.attach(key);
    key = {}; key.type = KeyType::RWKey; key.valueType = RegistryValueType::Integer;
    key.key = "sysrq/enabled"; key.dataint = 1; dreg.attach(key);
    key = {}; key.type = KeyType::ROKey; key.valueType = RegistryValueType::Command;
    key.key = "sysrq/trigger"; key.command = sysrqTrigger; dreg.attach(key);
    key = {}; key.type = KeyType::ROKey; key.valueType = RegistryValueType::String;
    key.key = "kernel/name"; key.datachr = "ShawnOS"; dreg.attach(key);
    key = {}; key.type = KeyType::ROKey; key.valueType = RegistryValueType::String;
    key.key = "kernel/architecture"; key.datachr = "i386"; dreg.attach(key);
}
}
