#include "DevFS.hpp"
#include "../drivers/DiskATA.hpp"

namespace {
struct Device { char name[32]; DevFS::ReadSector read; DevFS::WriteSector write; bool used; };
Device devices[8] = {};
uint32_t count = 0;
bool equal(const char* a,const char* b){if(!a||!b)return false;while(*a&&*b&&*a==*b){++a;++b;}return *a==*b;}
const char* trim(const char* p){
 if(!p)return "";
 while(*p=='/')++p;
 if(p[0]=='d'&&p[1]=='e'&&p[2]=='v'&&p[3]=='/')p+=4;
 return p;
}
int lookup(const char* p){p=trim(p);for(uint32_t i=0;i<count;++i)if(devices[i].used&&equal(p,devices[i].name))return (int)i;return -1;}
bool ataRead(uint32_t lba,uint8_t*out){return Drivers::Disk::readSector(lba,out);}
bool ataWrite(uint32_t lba,const uint8_t*in){return Drivers::Disk::writeSector(lba,in);}
int readFile(void*,const char*,uint8_t*,uint32_t){return -1;}
bool noWrite(void*,const char*,const uint8_t*,uint32_t){return false;}
bool noPath(void*,const char*){return false;}
bool list(void*,const char* path,FsDirectoryEntry*out,uint32_t cap,uint32_t* n){
 if(!out||!n||*trim(path))return false;*n=0;
 for(uint32_t i=0;i<count&&*n<cap;++i)if(devices[i].used){
  FsDirectoryEntry&e=out[(*n)++];uint32_t j=0;
  while(devices[i].name[j]&&j<sizeof(e.name)-1){e.name[j]=devices[i].name[j];++j;}
  e.name[j]=0;e.size=0;e.isDirectory=false;e.isDevice=true;
 } return true;
}
}
Filesystem DevFS::filesystem={"devfs",nullptr,readFile,noWrite,noPath,noPath,noPath,noPath,list};
bool DevFS::initialize(){
 for(uint32_t i=0;i<8;++i)devices[i]={};count=1;
 const char name[]="ide0n1";for(uint32_t i=0;i<sizeof(name);++i)devices[0].name[i]=name[i];
 devices[0].read=ataRead;devices[0].write=ataWrite;devices[0].used=true;return true;
}
bool DevFS::isBlockDevice(const char*p){return lookup(p)>=0;}
bool DevFS::readBlock(const char*p,uint32_t lba,uint8_t*out){int i=lookup(p);return i>=0&&out&&devices[i].read(lba,out);}
bool DevFS::writeBlock(const char*p,uint32_t lba,const uint8_t*in){int i=lookup(p);return i>=0&&in&&devices[i].write(lba,in);}
