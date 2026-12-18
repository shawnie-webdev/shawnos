#include "EtcFS.hpp"
#include <stdint.h>

namespace {
struct VirtualFile { const char* name; const char* data; };
VirtualFile files[]={
 {"hostname","shawnos\n"},
 {"os-release","NAME=ShawnOS\nID=shawnos\nPRETTY_NAME=ShawnOS\n"},
 {"fstab","# ShawnOS filesystem table\n"}
};
bool equal(const char*a,const char*b){if(!a||!b)return false;while(*a&&*b&&*a==*b){++a;++b;}return *a==*b;}
const char* clean(const char*p){if(!p)return "";while(*p=='/')++p;if(p[0]=='e'&&p[1]=='t'&&p[2]=='c'&&p[3]=='/')p+=4;return p;}
int read(void*,const char*p,uint8_t*out,uint32_t cap){
 p=clean(p);for(uint32_t i=0;i<sizeof(files)/sizeof(files[0]);++i)if(equal(p,files[i].name)){
  uint32_t n=0;while(files[i].data[n])++n;if(n>cap)return -2;if(n&&!out)return -1;
  for(uint32_t j=0;j<n;++j)out[j]=(uint8_t)files[i].data[j];return (int)n;
 }return -1;
}
bool noWrite(void*,const char*,const uint8_t*,uint32_t){return false;}
bool noPath(void*,const char*){return false;}
bool list(void*,const char*p,FsDirectoryEntry*out,uint32_t cap,uint32_t*n){
 if(!out||!n||*clean(p))return false;*n=0;
 for(uint32_t i=0;i<sizeof(files)/sizeof(files[0])&&*n<cap;++i){
  FsDirectoryEntry&e=out[(*n)++];uint32_t j=0;while(files[i].name[j]&&j<sizeof(e.name)-1){e.name[j]=files[i].name[j];++j;}
  e.name[j]=0;e.size=0;while(files[i].data[e.size])++e.size;e.isDirectory=false;e.isDevice=false;
 }return true;
}
}
Filesystem EtcFS::filesystem={"etcfs",nullptr,read,noWrite,noPath,noPath,noPath,noPath,list};
bool EtcFS::initialize(){return true;}
