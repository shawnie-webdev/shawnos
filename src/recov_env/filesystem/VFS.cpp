#include "VFS.hpp"
#include "FAT32.hpp"
#include "DevFS.hpp"
#include "EtcFS.hpp"

namespace {
constexpr uint32_t MAX_MOUNTS=8;
struct Mount {char path[64];Filesystem*fs;bool used;};
Mount mounts[MAX_MOUNTS]={};
char lastMountError[128]="no mount attempted";
void setMountError(const char* message){uint32_t i=0;while(message&&message[i]&&i<sizeof(lastMountError)-1){lastMountError[i]=message[i];++i;}lastMountError[i]=0;}
bool eq(const char*a,const char*b){if(!a||!b)return false;while(*a&&*b&&*a==*b){++a;++b;}return *a==*b;}
bool copy(char*d,uint32_t cap,const char*s){if(!d||!s||!cap)return false;uint32_t i=0;while(s[i]&&i<cap-1){d[i]=s[i];++i;}if(s[i])return false;d[i]=0;return true;}
bool validMount(const char*p){return p&&p[0]=='/'&&p[1]!=0;}
int add(const char*p,Filesystem*f){
 if(!p||!f)return -1;for(uint32_t i=0;i<MAX_MOUNTS;++i)if(mounts[i].used&&eq(mounts[i].path,p))return -1;
 for(uint32_t i=0;i<MAX_MOUNTS;++i)if(!mounts[i].used){if(!copy(mounts[i].path,sizeof(mounts[i].path),p))return -1;mounts[i].fs=f;mounts[i].used=true;return (int)i;}return -1;
}
int fatRead(void* ctx,const char*p,uint8_t*b,uint32_t n){return static_cast<Drivers::FAT32::FileSystem*>(ctx)->readFile(p,b,n);}
bool fatWrite(void* ctx,const char*p,const uint8_t*b,uint32_t n){return static_cast<Drivers::FAT32::FileSystem*>(ctx)->writeFile(p,b,n);}
bool fatCreate(void* ctx,const char*p){return static_cast<Drivers::FAT32::FileSystem*>(ctx)->createFile(p);}
bool fatRemove(void* ctx,const char*p){return static_cast<Drivers::FAT32::FileSystem*>(ctx)->removeFile(p);}
bool fatMkdir(void* ctx,const char*p){return static_cast<Drivers::FAT32::FileSystem*>(ctx)->makeDirectory(p);}
bool fatRmdir(void* ctx,const char*p){return static_cast<Drivers::FAT32::FileSystem*>(ctx)->removeDirectory(p);}
bool fatList(void* ctx,const char*p,FsDirectoryEntry*out,uint32_t cap,uint32_t*n){
 if(!out||!n)return false;Drivers::FAT32::DirectoryEntry temp[64];uint32_t limit=cap<64?cap:64,count=0;
 if(!static_cast<Drivers::FAT32::FileSystem*>(ctx)->listDirectory(p,temp,limit,&count))return false;
 for(uint32_t i=0;i<count;++i){uint32_t j=0;while(temp[i].name[j]&&j<sizeof(out[i].name)-1){out[i].name[j]=temp[i].name[j];++j;}out[i].name[j]=0;out[i].size=temp[i].size;out[i].isDirectory=temp[i].isDirectory;out[i].isDevice=false;}*n=count;return true;
}
struct FatMount { Drivers::FAT32::FileSystem fs; Filesystem iface; bool used; };
FatMount fatMounts[MAX_MOUNTS] = {};
struct Target{Filesystem*fs;const char*path;};
bool resolve(const char*p,Target*t){
 if(!p||!*p||!t)return false;int best=-1;uint32_t bestLen=0;
 for(uint32_t i=0;i<MAX_MOUNTS;++i)if(mounts[i].used){
  const char*m=mounts[i].path;uint32_t n=0;while(m[n]&&p[n]==m[n])++n;
  if(m[n]||(n!=1&&p[n]&&p[n]!='/'))continue;
  if(n>=bestLen){best=(int)i;bestLen=n;}
 }
 if(best<0)return false;t->fs=mounts[best].fs;
 t->path=bestLen==1?p:(p[bestLen]?p+bestLen:"/");return true;
}
bool childName(const char*mount,const char*dir,char*out,uint32_t cap){
 uint32_t d=0;while(dir[d])++d;if(d>1&&dir[d-1]=='/')--d;
 uint32_t m=0;while(mount[m])++m;
 bool root=(d==1&&dir[0]=='/');
 if(root){if(m<2||mount[0]!='/')return false;}
 else {if(m<=d||mount[d]!='/')return false;for(uint32_t i=0;i<d;++i)if(mount[i]!=dir[i])return false;}
 uint32_t start=root?1:d+1,end=start;while(mount[end]&&mount[end]!='/')++end;
 uint32_t len=end-start;if(!len||len>=cap)return false;
 for(uint32_t i=0;i<len;++i)out[i]=mount[start+i];out[len]=0;return true;
}
}
bool VFS::initialize(){
 for(uint32_t i=0;i<MAX_MOUNTS;++i)mounts[i]={};
 for(uint32_t i=0;i<MAX_MOUNTS;++i)fatMounts[i]={};
 if(!DevFS::initialize()||!EtcFS::initialize())return false;
 return add("/dev",&DevFS::filesystem)>=0;
}
bool VFS::registerFilesystem(const char*p,Filesystem*f){return validMount(p)&&add(p,f)>=0;}
bool VFS::mount(const char*device,const char*point){
 setMountError("unknown mount failure");
 if(!device||!point){setMountError("null device or mount-point argument");return false;}
 if(isMounted(point)){setMountError("mount point is already occupied");return false;}
 if(!DevFS::isBlockDevice(device)){
  setMountError("block device not registered; check ATA detection and MBR partition table (GPT unsupported)");
  return false;
 }
 for(uint32_t i=0;i<MAX_MOUNTS;++i)if(!fatMounts[i].used){
  FatMount& m=fatMounts[i];
  if(!m.fs.mount(device,0)){setMountError(m.fs.getMountError());return false;}
  m.iface={"fat32",&m.fs,fatRead,fatWrite,fatCreate,fatRemove,fatMkdir,fatRmdir,fatList};
  int slot=add(point,&m.iface);
  if(slot<0){setMountError("could not register filesystem mount point");return false;}
  m.used=true;setMountError("mounted successfully");return true;
 }
 setMountError("maximum number of FAT mounts reached");
 return false;
}
bool VFS::unmount(const char*p){if(!p||eq(p,"/"))return false;for(uint32_t i=0;i<MAX_MOUNTS;++i)if(mounts[i].used&&eq(mounts[i].path,p)){Filesystem* old=mounts[i].fs;mounts[i]={};for(uint32_t j=0;j<MAX_MOUNTS;++j)if(fatMounts[j].used&& &fatMounts[j].iface==old){fatMounts[j].used=false;fatMounts[j].fs=Drivers::FAT32::FileSystem{};fatMounts[j].iface={};}return true;}return false;}
const char* VFS::getLastMountError(){return lastMountError;}
bool VFS::isMounted(const char*p){if(!p)return false;for(uint32_t i=0;i<MAX_MOUNTS;++i)if(mounts[i].used&&eq(mounts[i].path,p))return true;return false;}
int VFS::readFile(const char*p,uint8_t*b,uint32_t n){Target t;return resolve(p,&t)&&t.fs->readFile?t.fs->readFile(t.fs->context,t.path,b,n):-1;}
bool VFS::writeFile(const char*p,const uint8_t*b,uint32_t n){Target t;return resolve(p,&t)&&t.fs->writeFile&&t.fs->writeFile(t.fs->context,t.path,b,n);}
bool VFS::createFile(const char*p){Target t;return resolve(p,&t)&&t.fs->createFile&&t.fs->createFile(t.fs->context,t.path);}
bool VFS::removeFile(const char*p){Target t;return resolve(p,&t)&&t.fs->removeFile&&t.fs->removeFile(t.fs->context,t.path);}
bool VFS::makeDirectory(const char*p){Target t;return resolve(p,&t)&&t.fs->makeDirectory&&t.fs->makeDirectory(t.fs->context,t.path);}
bool VFS::removeDirectory(const char*p){Target t;return resolve(p,&t)&&t.fs->removeDirectory&&t.fs->removeDirectory(t.fs->context,t.path);}
bool VFS::listDirectory(const char*p,FsDirectoryEntry*e,uint32_t cap,uint32_t*count){
 Target t;if(!e||!count||!resolve(p,&t)||!t.fs->listDirectory||!t.fs->listDirectory(t.fs->context,t.path,e,cap,count))return false;
 // Add mountpoint directories to the parent listing (e.g. /dev and /etc).
 for(uint32_t i=0;i<MAX_MOUNTS&&*count<cap;++i)if(mounts[i].used){
  char name[64];if(!childName(mounts[i].path,p,name,sizeof(name)))continue;
  bool exists=false;for(uint32_t j=0;j<*count;++j)if(eq(e[j].name,name)){exists=true;break;}
  if(exists)continue;FsDirectoryEntry&x=e[(*count)++];copy(x.name,sizeof(x.name),name);x.size=0;x.isDirectory=true;x.isDevice=false;
 }return true;
}
