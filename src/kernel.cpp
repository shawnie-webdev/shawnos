#include "drivers/__init__.hpp"
#include "programs/bash.hpp"
#include "api/pmm.hpp"
#include "memory/vmm.hpp"
#include "memory/heap.hpp"
#include "filesystem/VFS.hpp"
#include "boot/Multiboot2.hpp"
#include <stdint.h>
extern "C" void kernel_entry(uint32_t magic,uint32_t multibootAddress){
 Drivers::IDT::initialize();Terminal::write("IDT initialized.\n");
 Drivers::IRQ::initialize();Terminal::write("PIC remapped; IRQs masked until registered.\n");
 Drivers::Keyboard::initialize();
 if(Drivers::ACPI::initialize())Terminal::write("ACPI: initialized.\n");else Terminal::write("ACPI: tables or S5 sleep state unavailable.\n");
 if(!ShawnOS::Boot::initialize(magic,multibootAddress)){Terminal::write("ERROR: invalid Multiboot2 information or framebuffer tag.\n");for(;;)asm volatile("cli; hlt");}
 Terminal::write("Multiboot2 initialized.\n");
 const auto* fb=ShawnOS::Boot::framebuffer();
 Terminal::write("Framebuffer: ");Terminal::write(static_cast<int>(fb->width));Terminal::write("x");Terminal::write(static_cast<int>(fb->height));Terminal::write(" ");Terminal::write(static_cast<int>(fb->bpp));Terminal::write("bpp\n");
 Terminal::write("Initializing physical memory manager...\n");
 if(!PMM::initialize(multibootAddress)){Terminal::write("ERROR: PMM could not read the Multiboot memory map.\n");for(;;)asm volatile("cli; hlt");}
 Terminal::write("PMM initialized. Free 4 KiB pages: ");Terminal::write(static_cast<int>(PMM::getFreePageCount()));Terminal::write("\n");
 Terminal::write("Initializing paging (identity map: 128 MiB)...\n");
 if(!VMM::initialize()){Terminal::write("ERROR: paging initialization failed.\n");for(;;)asm volatile("cli; hlt");}
 Terminal::write("Paging enabled.\n");
 if(!ShawnOS::Boot::mapFramebuffer())Terminal::write("WARNING: framebuffer mapping failed.\n");
 else Terminal::write("Framebuffer mapped.\n");
 Terminal::write("Initializing kernel heap...\n");
 if(!Heap::initialize()){Terminal::write("ERROR: kernel heap initialization failed.\n");for(;;)asm volatile("cli; hlt");}
 Terminal::write("Kernel heap initialized.\nInitializing VFS, DevFS, and EtcFS...\n");
 if(!VFS::initialize()){Terminal::write("ERROR: VFS initialization failed.\n");for(;;)asm volatile("cli; hlt");}
 Terminal::write("VFS initialized; /dev and /etc registered.\nShawnOS CLI starting...\n");
 bashvga_entry();
}
