# ShawnOS Kernel Level Executables (KLE)

KLE v002 is a 42-byte ShawnOS wrapper around a little-endian ELF32 i386
`ET_REL` object. It is a trusted Ring 0 kernel module format, not a
sandboxed application format. A faulty or incompatible module can corrupt or
halt the whole kernel.

## Container layout

| Offset | Size | Meaning |
|---:|---:|---|
| 0 | 8 | ELF payload size, unsigned little-endian |
| 8 | 8 | Reserved; must be zero |
| 16 | 2 | Reserved; currently zero |
| 18 | 4 | Page size; must be 4096 |
| 22 | 4 | Reserved; currently zero |
| 26 | 16 | `ValidKLE-SOS002` followed by NUL |
| 42 | variable | ELF32 `ET_REL` payload |

The ELF object must contain allocatable sections, a symbol table, and a
`KLE_Entry` symbol. `KLE_Shutdown` is optional. Supported relocations are
`R_386_32`, `R_386_PC32`, and `R_386_PLT32`; `R_386_NONE` is ignored. The only kernel symbol
currently exported is `KLE_Print`.

## Building a module

Compile every module source file as freestanding 32-bit code. For example:

```sh
g++ -m32 -march=i386 -ffreestanding -fno-pic -fno-pie \
  -fno-exceptions -fno-rtti -fno-stack-protector -fno-builtin \
  -fno-use-cxa-atexit -fno-threadsafe-statics -c hello.cpp -o hello.o
./tools klepack hello.o HELLO.KLE
```

A minimal module exports:

```cpp
extern "C" void KLE_Print(const char*);

extern "C" bool KLE_Entry() {
    KLE_Print("Hello from a ShawnOS kernel module.\n");
    return true;
}

extern "C" void KLE_Shutdown() {
    KLE_Print("Hello module stopped.\n");
}
```

Place the `.KLE` file on the mounted FAT32 volume, then use:

- `kle load /HELLO.KLE`
- `kle list`
- `kle unload HELLO.KLE`

## Current implementation limits

- Module images are allocated from the kernel heap. The current x86 paging
  setup does not provide NX, per-module address spaces, or W^X protection.
- Modules execute in Ring 0 and must be trusted.
- There is no dependency resolver yet; undefined symbols must be in the
  current export table.
- Relocations other than the three listed above, common symbols, constructors,
  TLS, exception metadata, and dynamic linking are unsupported.
- Unloading is safe only when a module has stopped all callbacks/interrupt
  handlers and released external registrations in `KLE_Shutdown`.

## Kernel API (KAPI)

KAPI is initialized by the kernel and registers the built-in `display`,
`keyboard`, and `disk` driver interfaces. Every interface starts with a
`KAPI::DriverHeader` containing an ABI version and the interface structure
size. Modules should request the minimum version and size they require.

Include `../src/regular_session/api` while building a module. For example:

```cpp
#include "api/kapi.hpp"

extern "C" bool KLE_Entry() {
    auto* display = static_cast<KAPI::DisplayInterface*>(
        KAPI_GetDriver("display", KAPI::ABI_VERSION,
                       sizeof(KAPI::DisplayInterface)));
    if (!display || !display->clear)
        return false;

    display->clear(0x00102030); // packed 0xRRGGBB
    return true;
}
```

The module must be compiled with the ShawnOS source root on its include path
(e.g. add `-I/path/to/shawnos`). KAPI functions are resolved by the KLE
relocation loader at module load time; this is runtime symbol linking, not
runtime C++ preprocessing.

Available shell inspection commands:

- `kle api drivers` (or `kle api list`)
- `kle api info display`
- `kle api test display`
- `kle api symbols`

A module that registers its own interface must call
`KAPI_UnregisterDriver(name)` from `KLE_Shutdown` before its interface
memory is released. KAPI does not yet track module ownership or automatically
remove module-registered interfaces. A stale interface pointer after unload
would be unsafe.
