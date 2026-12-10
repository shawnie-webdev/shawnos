#include "VFS.hpp"
#include "FAT32.hpp"
#include "DevFS.hpp"

namespace {
constexpr uint32_t MAX_MOUNTS=4;
struct Mount { char path[64]; Filesystem* fs; bool used; };
Mount mounts[MAX_MOUNTS] = {};
DevFS::FileSystem devfs;

bool eq(const char* a,const char* b) {
    if(!a||!b)return false;
    while(*a&&*b&&*a==*b){++a;++b;}
    return *a==*b;
}
bool copy(char* dst,uint32_t cap,const char* src) {
    if(!dst||!src||!cap)return false;
    uint32_t i=0; while(src[i]&&i<cap-1){dst[i]=src[i];++i;}
    if(src[i])return false; dst[i]=0; return true;
}
int add(const char* path,Filesystem* fs) {
    for(uint32_t i=0;i<MAX_MOUNTS;++i)
        if(mounts[i].used&&eq(mounts[i].path,path))return -1;
    for(uint32_t i=0;i<MAX_MOUNTS;++i) if(!mounts[i].used) {
        if(!copy(mounts[i].path,sizeof(mounts[i].path),path))return -1;
        mounts[i].fs=fs; mounts[i].used=true; return (int)i;
    }
    return -1;
}
class FAT32Backend final : public Filesystem {
public:
 int readFile(const char*p,uint8_t*b,uint32_t n) override {
  return Drivers::FAT32::FileSystem::readFile(p,b,n);
 }
 bool writeFile(const char*p,const uint8_t*b,uint32_t n) override {
  return Drivers::FAT32::FileSystem::writeFile(p,b,n);
 }
 bool createFile(const char*p) override {return Drivers::FAT32::FileSystem::createFile(p);}
 bool removeFile(const char*p) override {return Drivers::FAT32::FileSystem::removeFile(p);}
 bool makeDirectory(const char*p) override {return Drivers::FAT32::FileSystem::makeDirectory(p);}
 bool removeDirectory(const char*p) override {return Drivers::FAT32::FileSystem::removeDirectory(p);}
 bool listDirectory(const char*p,FsDirectoryEntry*out,uint32_t cap,uint32_t*count) override {
  if(!out||!count)return false;
  Drivers::FAT32::DirectoryEntry tmp[64];
  uint32_t limit=cap<64?cap:64;
  if(!Drivers::FAT32::FileSystem::listDirectory(p,tmp,limit,count))return false;
  for(uint32_t i=0;i<*count;++i){
   uint32_t j=0;while(tmp[i].name[j]&&j<sizeof(out[i].name)-1){out[i].name[j]=tmp[i].name[j];++j;}
   out[i].name[j]=0;out[i].size=tmp[i].size;out[i].isDirectory=tmp[i].isDirectory;out[i].isDevice=false;
  } return true;
 }
} fat32;

struct Target { Filesystem* fs; const char* path; };
bool resolve(const char* path,Target* out) {
 if(!path||!*path||!out)return false;
 if(path[0]!='/') {
  for(uint32_t i=0;i<MAX_MOUNTS;++i)
   if(mounts[i].used&&eq(mounts[i].path,"/")){out->fs=mounts[i].fs;out->path=path;return true;}
  return false;
 }
 int best=-1;uint32_t bestLen=0;
 for(uint32_t i=0;i<MAX_MOUNTS;++i){
  if(!mounts[i].used)continue;
  const char*m=mounts[i].path;uint32_t n=0;
  while(m[n]&&path[n]==m[n])++n;
  if(m[n]||(n!=1&&path[n]&&path[n]!='/'))continue;
  if(n>=bestLen){best=(int)i;bestLen=n;}
 }
 if(best<0)return false;
 out->fs=mounts[best].fs;
 out->path=(bestLen==1)?path:(path[bestLen]?path+bestLen:"/");
 return true;
}
}

bool VFS::initialize() {
 for(uint32_t i=0;i<MAX_MOUNTS;++i)mounts[i]={};
 if(!DevFS::initialize())return false;
 return add("/dev",&devfs)>=0;
}
bool VFS::mount(const char* device, const char* point) {
 if (!device || !point ||
     !DevFS::isBlockDevice(device) ||
     isMounted(point))
  return false;

 if (!Drivers::FAT32::FileSystem::mount(0))
  return false;

 return add(point, &fat32) >= 0;
}
bool VFS::unmount(const char* point) {
 if(!point||eq(point,"/"))return false;
 for(uint32_t i=0;i<MAX_MOUNTS;++i)if(mounts[i].used&&eq(mounts[i].path,point)){
  mounts[i]={};return true;
 } return false;
}
bool VFS::isMounted(const char* point) {
 if(!point)return false;
 for(uint32_t i=0;i<MAX_MOUNTS;++i)if(mounts[i].used&&eq(mounts[i].path,point))return true;
 return false;
}
int VFS::readFile(const char*p,uint8_t*b,uint32_t n){Target t;return resolve(p,&t)?t.fs->readFile(t.path,b,n):-1;}
bool VFS::writeFile(const char*p,const uint8_t*b,uint32_t n){Target t;return resolve(p,&t)&&t.fs->writeFile(t.path,b,n);}
bool VFS::createFile(const char*p){Target t;return resolve(p,&t)&&t.fs->createFile(t.path);}
bool VFS::removeFile(const char*p){Target t;return resolve(p,&t)&&t.fs->removeFile(t.path);}
bool VFS::makeDirectory(const char*p){Target t;return resolve(p,&t)&&t.fs->makeDirectory(t.path);}
bool VFS::removeDirectory(const char*p){Target t;return resolve(p,&t)&&t.fs->removeDirectory(t.path);}
bool VFS::listDirectory(const char*p,FsDirectoryEntry*e,uint32_t n,uint32_t*c){
 Target t;return resolve(p,&t)&&t.fs->listDirectory(t.path,e,n,c);
}
