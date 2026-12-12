#include "DiskATA.hpp"
namespace {
constexpr uint16_t DATA=0x1F0,COUNT=0x1F2,LBA0=0x1F3,LBA1=0x1F4,LBA2=0x1F5,DRIVE=0x1F6,STATUS=0x1F7,COMMAND=0x1F7;
constexpr uint8_t BSY=0x80,DF=0x20,ERR=0x01,DRQ=0x08;
constexpr uint32_t TIMEOUT=1000000;
inline void outb(uint16_t p,uint8_t v){asm volatile("outb %0,%1"::"a"(v),"Nd"(p));}
inline uint8_t inb(uint16_t p){uint8_t v;asm volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
inline uint16_t inw(uint16_t p){uint16_t v;asm volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
inline void outw(uint16_t p,uint16_t v){asm volatile("outw %0,%1"::"a"(v),"Nd"(p));}
void delay400ns(){for(int i=0;i<4;++i)(void)inb(0x3F6);}
bool waitStatus(bool data){for(uint32_t i=0;i<TIMEOUT;++i){uint8_t s=inb(STATUS);if(s==0||s==0xFF)return false;if(s&BSY)continue;if(s&(ERR|DF))return false;if(!data||(s&DRQ))return true;}return false;}
bool issue(uint32_t lba,uint8_t cmd){if(lba>0x0FFFFFFF)return false;outb(DRIVE,static_cast<uint8_t>(0xE0|((lba>>24)&15)));delay400ns();if(!waitStatus(false))return false;outb(COUNT,1);outb(LBA0,lba);outb(LBA1,lba>>8);outb(LBA2,lba>>16);outb(COMMAND,cmd);return waitStatus(true);}
}
bool Drivers::Disk::identify(uint32_t* sectors){
 if(!sectors)return false;
 outb(DRIVE,0xA0);delay400ns();outb(COUNT,0);outb(LBA0,0);outb(LBA1,0);outb(LBA2,0);outb(COMMAND,0xEC);
 uint8_t s=inb(STATUS);if(!s||s==0xFF)return false;
 for(uint32_t i=0;i<TIMEOUT;++i){s=inb(STATUS);if(s&BSY)continue;if(s&(ERR|DF))return false;if(s&DRQ)break;if(i+1==TIMEOUT)return false;}
 uint16_t words[256];for(int i=0;i<256;++i)words[i]=inw(DATA);
 uint32_t count=static_cast<uint32_t>(words[60])|(static_cast<uint32_t>(words[61])<<16);
 if(!count)return false;
 *sectors=count;return true;
}
bool Drivers::Disk::readSector(uint32_t lba,uint8_t* b){if(!b||!issue(lba,0x20))return false;for(int i=0;i<256;++i){uint16_t w=inw(DATA);b[i*2]=w;b[i*2+1]=w>>8;}delay400ns();return waitStatus(false);}
bool Drivers::Disk::writeSector(uint32_t lba,const uint8_t* b){if(!b||!issue(lba,0x30))return false;for(int i=0;i<256;++i)outw(DATA,static_cast<uint16_t>(b[i*2])|(static_cast<uint16_t>(b[i*2+1])<<8));delay400ns();return waitStatus(false);}
