#include "DiskATA.hpp"

namespace {
    constexpr uint16_t DATA=0x1F0, COUNT=0x1F2, LBA0=0x1F3,
        LBA1=0x1F4, LBA2=0x1F5, DRIVE=0x1F6, STATUS=0x1F7, COMMAND=0x1F7;
    constexpr uint8_t BSY=0x80, DF=0x20, ERR=0x01, DRQ=0x08;
    constexpr uint32_t TIMEOUT=1000000;

    inline void outb(uint16_t p,uint8_t v){asm volatile("outb %0,%1"::"a"(v),"Nd"(p));}
    inline uint8_t inb(uint16_t p){uint8_t v;asm volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
    inline uint16_t inw(uint16_t p){uint16_t v;asm volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
    inline void outw(uint16_t p,uint16_t v){asm volatile("outw %0,%1"::"a"(v),"Nd"(p));}

    // Four alternate-status reads provide the ATA 400 ns delay without
    // acknowledging/clearing an interrupt on the regular status port.
    void delay400ns(){for(int i=0;i<4;++i)(void)inb(0x3F6);}

    bool waitStatus(bool needData) {
        for(uint32_t i=0;i<TIMEOUT;++i) {
            uint8_t s=inb(STATUS);
            if(s==0 || s==0xFF) return false;
            if(s&BSY) continue;
            if(s&(ERR|DF)) return false;
            if(!needData || (s&DRQ)) return true;
        }
        return false;
    }

    bool issue(uint32_t lba,uint8_t command) {
        if(lba>0x0FFFFFFF) return false;

        outb(DRIVE,static_cast<uint8_t>(0xE0|((lba>>24)&0x0F)));
        delay400ns();

        // Wait for the selected device to become ready before programming
        // the task-file registers.
        if(!waitStatus(false)) return false;

        outb(COUNT,1);
        outb(LBA0,static_cast<uint8_t>(lba));
        outb(LBA1,static_cast<uint8_t>(lba>>8));
        outb(LBA2,static_cast<uint8_t>(lba>>16));
        outb(COMMAND,command);
        return waitStatus(true);
    }
}

bool Drivers::Disk::readSector(uint32_t lba,uint8_t* buffer) {
    if(!buffer || !issue(lba,0x20)) return false;

    for(int i=0;i<256;++i) {
        uint16_t word=inw(DATA);
        buffer[i*2]=static_cast<uint8_t>(word);
        buffer[i*2+1]=static_cast<uint8_t>(word>>8);
    }

    delay400ns();
    return waitStatus(false);
}

bool Drivers::Disk::writeSector(uint32_t lba,const uint8_t* buffer) {
    if(!buffer || !issue(lba,0x30)) return false;

    for(int i=0;i<256;++i) {
        uint16_t word=static_cast<uint16_t>(buffer[i*2]) |
            (static_cast<uint16_t>(buffer[i*2+1])<<8);
        outw(DATA,word);
    }

    delay400ns();
    return waitStatus(false);
}
