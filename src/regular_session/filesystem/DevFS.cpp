#include "DevFS.hpp"
#include "../../recov_env/drivers/DiskATA.hpp"
namespace {
struct Device{char name[32];uint32_t start,sectors;DevFS::ReadSector read;DevFS::WriteSector write;bool used,partition;};
Device devices[8]={};uint32_t count=0;
bool equal(const char*a,const char*b){if(!a||!b)return false;while(*a&&*b&&*a==*b){++a;++b;}return *a==*b;}
const char* trim(const char*p){if(!p)return "";while(*p=='/')++p;if(p[0]=='d'&&p[1]=='e'&&p[2]=='v'&&p[3]=='/')p+=4;return p;}
int lookup(const char*p){p=trim(p);for(uint32_t i=0;i<count;++i)if(devices[i].used&&equal(p,devices[i].name))return i;return -1;}
bool ataRead(uint32_t l,uint8_t*b){return Drivers::Disk::readSector(l,b);}
bool ataWrite(uint32_t l,const uint8_t*b){return Drivers::Disk::writeSector(l,b);}
bool readFile(void*,const char*,uint8_t*,uint32_t){return false;}
int readFileCount(void*,const char*,uint8_t*,uint32_t){return -1;}
bool noPath(void*,const char*){return false;}
bool list(void*,const char*p,FsDirectoryEntry*out,uint32_t cap,uint32_t*n){if(!out||!n||*trim(p))return false;*n=0;for(uint32_t i=0;i<count&&*n<cap;++i)if(devices[i].used){auto&e=out[(*n)++];uint32_t j=0;while(devices[i].name[j]&&j<sizeof(e.name)-1){e.name[j]=devices[i].name[j];++j;}e.name[j]=0;e.size=0;e.isDirectory=false;e.isDevice=true;}return true;}
}
Filesystem DevFS::filesystem={"devfs",nullptr,readFileCount,nullptr,nullptr,nullptr,nullptr,nullptr,list};
bool DevFS::initialize(){
 for(uint32_t i=0;i<8;++i)devices[i]={};
 count=1;
 const char n[]="ide0n1";
 for(uint32_t i=0;i<sizeof(n);++i)devices[0].name[i]=n[i];
 devices[0].read=ataRead;devices[0].write=ataWrite;devices[0].used=true;
 uint8_t mbr[512];
 if(Drivers::Disk::readSector(0,mbr)&&mbr[510]==0x55&&mbr[511]==0xAA){
  for(uint32_t i=0;i<4&&count<8;++i){
   const uint8_t* part=mbr+446+i*16;
   uint32_t start=static_cast<uint32_t>(part[8])|(static_cast<uint32_t>(part[9])<<8)|(static_cast<uint32_t>(part[10])<<16)|(static_cast<uint32_t>(part[11])<<24);
   uint32_t sectors=static_cast<uint32_t>(part[12])|(static_cast<uint32_t>(part[13])<<8)|(static_cast<uint32_t>(part[14])<<16)|(static_cast<uint32_t>(part[15])<<24);
   if(part[4]==0||!start||!sectors)continue;
   char name[]="ide0n1p1";
   name[7]=static_cast<char>('1'+i);
   registerPartition(name,start,sectors);
  }
 }
 return true;
}
bool DevFS::prepareBlankDisk(bool* created) {
 if(created)*created=false;
 uint8_t mbr[512];
 if(!Drivers::Disk::readSector(0,mbr))return false;

 bool blank=true;
 for(uint32_t i=0;i<512;++i)if(mbr[i]!=0){blank=false;break;}

 bool validMbr=(mbr[510]==0x55&&mbr[511]==0xAA);
 if(!blank&&!validMbr)return false;

 // Never repartition a disk that already contains any partition entry.
 bool hasPartition=false;
 if(validMbr) {
  for(uint32_t i=0;i<4;++i) {
   const uint8_t* p=mbr+446+i*16;
   uint32_t start=static_cast<uint32_t>(p[8])|
       (static_cast<uint32_t>(p[9])<<8)|
       (static_cast<uint32_t>(p[10])<<16)|
       (static_cast<uint32_t>(p[11])<<24);
   uint32_t size=static_cast<uint32_t>(p[12])|
       (static_cast<uint32_t>(p[13])<<8)|
       (static_cast<uint32_t>(p[14])<<16)|
       (static_cast<uint32_t>(p[15])<<24);
   if(p[4]!=0||start!=0||size!=0){hasPartition=true;break;}
  }
 }
 if(hasPartition)return true;

 uint32_t diskSectors=0;
 if(!Drivers::Disk::identify(&diskSectors))return false;
 constexpr uint32_t FIRST_LBA=2048;
 if(diskSectors<=FIRST_LBA+65525)return false;
 uint32_t partitionSectors=diskSectors-FIRST_LBA;

 // For a truly blank image, initialize the sector; for an existing empty
 // MBR, preserve its boot-code area and only populate the partition table.
 if(blank)for(uint32_t i=0;i<512;++i)mbr[i]=0;
 uint8_t* p=mbr+446;
 for(uint32_t i=0;i<16;++i)p[i]=0;
 p[0]=0x00;p[1]=0xFE;p[2]=0xFF;p[3]=0xFF;p[4]=0x0C;
 p[5]=0xFE;p[6]=0xFF;p[7]=0xFF;
 p[8]=static_cast<uint8_t>(FIRST_LBA);
 p[9]=static_cast<uint8_t>(FIRST_LBA>>8);
 p[10]=static_cast<uint8_t>(FIRST_LBA>>16);
 p[11]=static_cast<uint8_t>(FIRST_LBA>>24);
 p[12]=static_cast<uint8_t>(partitionSectors);
 p[13]=static_cast<uint8_t>(partitionSectors>>8);
 p[14]=static_cast<uint8_t>(partitionSectors>>16);
 p[15]=static_cast<uint8_t>(partitionSectors>>24);
 mbr[510]=0x55;mbr[511]=0xAA;
 if(!Drivers::Disk::writeSector(0,mbr))return false;
 if(!registerPartition("/dev/ide0n1p1",FIRST_LBA,partitionSectors))return false;
 if(created)*created=true;
 return true;
}

bool DevFS::registerPartition(const char*n,uint32_t start,uint32_t sectors){if(!n||!sectors||lookup(n)>=0||count>=8)return false;Device&d=devices[count++];uint32_t i=0;while(n[i]&&i<sizeof(d.name)-1){d.name[i]=n[i];++i;}if(n[i]){d={};--count;return false;}d.name[i]=0;d.start=start;d.sectors=sectors;d.read=ataRead;d.write=ataWrite;d.used=true;d.partition=true;return true;}
bool DevFS::getPartitionBounds(const char*p,uint32_t*start,uint32_t*sectors){int i=lookup(p);if(i<0||!devices[i].partition||!start||!sectors)return false;*start=devices[i].start;*sectors=devices[i].sectors;return true;}
bool DevFS::isBlockDevice(const char*p){return lookup(p)>=0;}
bool DevFS::readBlock(const char*p,uint32_t l,uint8_t*b){int i=lookup(p);return i>=0&&b&&(!devices[i].partition||l<devices[i].sectors)&&devices[i].read(devices[i].start+l,b);}
bool DevFS::writeBlock(const char*p,uint32_t l,const uint8_t*b){int i=lookup(p);return i>=0&&b&&(!devices[i].partition||l<devices[i].sectors)&&devices[i].write(devices[i].start+l,b);}
