#include "FAT32.hpp"
#include "DevFS.hpp"
#include <stddef.h>

namespace {
    constexpr uint32_t SECTOR_SIZE=512;
    constexpr uint32_t FAT_EOC=0x0FFFFFF8;
    constexpr uint32_t FAT_MASK=0x0FFFFFFF;

    using Volume = Drivers::FAT32::FileSystem::State;
    Volume* activeVolume = nullptr;
#define vol (*activeVolume)
#define sector (activeVolume->sector)

    struct __attribute__((packed)) Entry {
        uint8_t name[11];
        uint8_t attributes;
        uint8_t ntReserved;
        uint8_t createTimeTenth;
        uint16_t createTime, createDate, accessDate, clusterHigh;
        uint16_t writeTime, writeDate, clusterLow;
        uint32_t size;
    };

    bool readSector(uint32_t lba,uint8_t* out) {
        return activeVolume && DevFS::readBlock(activeVolume->device,lba,out);
    }
    bool writeSector(uint32_t lba,const uint8_t* in) {
        return activeVolume && DevFS::writeBlock(activeVolume->device,lba,in);
    }
    uint16_t get16(const uint8_t* p) {
        return static_cast<uint16_t>(p[0]|(static_cast<uint16_t>(p[1])<<8));
    }
    uint32_t get32(const uint8_t* p) {
        return static_cast<uint32_t>(p[0])|(static_cast<uint32_t>(p[1])<<8)|
            (static_cast<uint32_t>(p[2])<<16)|(static_cast<uint32_t>(p[3])<<24);
    }
    void put16(uint8_t* p,uint16_t v){p[0]=v;p[1]=v>>8;}
    void put32(uint8_t* p,uint32_t v){p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24;}
    bool validCluster(uint32_t c){return c>=2 && c<vol.clusterCount+2;}
    uint32_t clusterOf(const Entry& e){return (static_cast<uint32_t>(e.clusterHigh)<<16)|e.clusterLow;}
    void setCluster(Entry& e,uint32_t c){e.clusterHigh=c>>16;e.clusterLow=static_cast<uint16_t>(c);}
    uint32_t clusterLba(uint32_t c){return vol.dataStart+(c-2)*vol.sectorsPerCluster;}

    bool fatGet(uint32_t c,uint32_t& value) {
        uint32_t offset=c*4;
        if(!readSector(vol.fatStart+offset/SECTOR_SIZE,sector)) return false;
        value=get32(sector+(offset%SECTOR_SIZE))&FAT_MASK;
        return true;
    }
    bool fatSet(uint32_t c,uint32_t value) {
        uint32_t offset=c*4, within=offset%SECTOR_SIZE;
        for(uint8_t f=0;f<vol.fatCount;++f) {
            uint32_t lba=vol.fatStart+f*vol.sectorsPerFat+offset/SECTOR_SIZE;
            if(!readSector(lba,sector)) return false;
            uint32_t old=get32(sector+within);
            put32(sector+within,(old&0xF0000000)|(value&FAT_MASK));
            if(!writeSector(lba,sector)) return false;
        }
        return true;
    }
    bool nextCluster(uint32_t c,uint32_t& next){return fatGet(c,next);}
    uint32_t allocateCluster() {
        for(uint32_t c=2;c<vol.clusterCount+2;++c) {
            uint32_t value;
            if(!fatGet(c,value)) return 0;
            if(value==0) {
                if(!fatSet(c,0x0FFFFFFF)) return 0;
                uint8_t zero[SECTOR_SIZE]={};
                for(uint8_t s=0;s<vol.sectorsPerCluster;++s)
                    if(!writeSector(clusterLba(c)+s,zero)) return 0;
                return c;
            }
        }
        return 0;
    }
    bool freeChain(uint32_t first) {
        uint32_t c=first;
        for(uint32_t guard=0;validCluster(c)&&guard<vol.clusterCount;++guard) {
            uint32_t next;
            if(!fatGet(c,next)||!fatSet(c,0)) return false;
            if(next>=FAT_EOC || next<2) return true;
            c=next;
        }
        return first==0 || !validCluster(c);
    }
    bool shortName(const char* text,uint8_t out[11]) {
        for(int i=0;i<11;++i) out[i]=' ';
        if(!text||!*text) return false;
        int base=0,ext=0; bool dot=false;
        for(const char* p=text;*p;++p) {
            char c=*p;
            if(c=='.'){if(dot||base==0)return false;dot=true;continue;}
            if(c=='/'||c=='\\'||c==' '||c<33||c>126||c=='+'||c==','||
               c==';'||c=='='||c=='['||c==']'||c=='*'||c=='?'||c=='"'||
               c=='<'||c=='>'||c==':'||c=='|') return false;
            if(c>='a'&&c<='z') c-=32;
            if(!dot){if(base==8)return false;out[base++]=c;}
            else {if(ext==3)return false;out[8+ext++]=c;}
        }
        return base>0;
    }
    void displayName(const Entry& e,char out[13]) {
        int n=0;
        for(int i=0;i<8&&e.name[i]!=' ';++i) out[n++]=e.name[i];
        bool hasExt=e.name[8]!=' '||e.name[9]!=' '||e.name[10]!=' ';
        if(hasExt){out[n++]='.';for(int i=8;i<11&&e.name[i]!=' ';++i)out[n++]=e.name[i];}
        out[n]=0;
    }

    // Returns false when not found or when an underlying sector read fails.
    bool findEntry(uint32_t dir,const uint8_t name[11],Entry& result,
                   uint32_t& resultLba,uint16_t& resultOffset) {
        uint32_t c=dir;
        for(uint32_t guard=0;validCluster(c)&&guard<vol.clusterCount;++guard) {
            for(uint8_t s=0;s<vol.sectorsPerCluster;++s) {
                uint32_t lba=clusterLba(c)+s;
                if(!readSector(lba,sector)) return false;
                for(uint16_t off=0;off<SECTOR_SIZE;off+=32) {
                    Entry* e=reinterpret_cast<Entry*>(sector+off);
                    if(e->name[0]==0) return false;
                    if(e->name[0]==0xE5||e->attributes==0x0F) continue;
                    bool same=true;
                    for(int i=0;i<11;++i) if(e->name[i]!=name[i]){same=false;break;}
                    if(same){result=*e;resultLba=lba;resultOffset=off;return true;}
                }
            }
            uint32_t next;
            if(!nextCluster(c,next)||next>=FAT_EOC||!validCluster(next)) return false;
            c=next;
        }
        return false;
    }
    bool findFreeSlot(uint32_t dir,uint32_t& outLba,uint16_t& outOff) {
        uint32_t c=dir;
        for(uint32_t guard=0;validCluster(c)&&guard<vol.clusterCount;++guard) {
            for(uint8_t s=0;s<vol.sectorsPerCluster;++s) {
                uint32_t lba=clusterLba(c)+s;
                if(!readSector(lba,sector)) return false;
                for(uint16_t off=0;off<SECTOR_SIZE;off+=32)
                    if(sector[off]==0||sector[off]==0xE5){outLba=lba;outOff=off;return true;}
            }
            uint32_t next;
            if(!nextCluster(c,next)) return false;
            if(next>=FAT_EOC) {
                uint32_t fresh=allocateCluster();
                if(!fresh||!fatSet(c,fresh)) return false;
                outLba=clusterLba(fresh);outOff=0;return true;
            }
            c=next;
        }
        return false;
    }
    bool writeEntry(uint32_t lba,uint16_t off,const Entry& e) {
        if(!readSector(lba,sector)) return false;
        *reinterpret_cast<Entry*>(sector+off)=e;
        return writeSector(lba,sector);
    }
    bool resolveParent(const char* path,uint32_t& parent,uint8_t name[11]) {
        if(!path||!*path)return false;
        const char* part=path;
        if(*part=='/')++part;
        if(!*part)return false;
        uint32_t current=vol.rootCluster;
        for(;;) {
            const char* slash=part;
            while(*slash&&*slash!='/')++slash;
            if(!*slash) {parent=current;return shortName(part,name);}
            uint32_t len=static_cast<uint32_t>(slash-part);
            if(!len||len>12)return false;
            char component[13];
            for(uint32_t i=0;i<len;++i)component[i]=part[i];
            component[len]=0;
            uint8_t key[11];
            if(!shortName(component,key))return false;
            Entry e;uint32_t lba;uint16_t off;
            if(!findEntry(current,key,e,lba,off)||!(e.attributes&0x10))return false;
            current=clusterOf(e);
            if(!validCluster(current))return false;
            part=slash+1;
            if(!*part)return false;
        }
    }
    bool lookup(const char* path,Entry& e,uint32_t& lba,uint16_t& off) {
        uint32_t parent;uint8_t name[11];
        return resolveParent(path,parent,name)&&findEntry(parent,name,e,lba,off);
    }
    bool addEntry(const char* path,bool directory,Entry& e,uint32_t& lba,uint16_t& off) {
        uint32_t parent;uint8_t name[11];
        if(!resolveParent(path,parent,name))return false;
        Entry existing;uint32_t el;uint16_t eo;
        if(findEntry(parent,name,existing,el,eo))return false;
        if(!findFreeSlot(parent,lba,off))return false;
        e={};
        for(int i=0;i<11;++i)e.name[i]=name[i];
        e.attributes=directory?0x10:0x20;
        if(directory) {
            uint32_t c=allocateCluster();
            if(!c)return false;
            setCluster(e,c);
            uint8_t init[SECTOR_SIZE]={};
            Entry* dots=reinterpret_cast<Entry*>(init);
            for(int i=0;i<11;++i)dots[0].name[i]=' ';
            dots[0].name[0]='.';dots[0].attributes=0x10;setCluster(dots[0],c);
            dots[1]=dots[0];dots[1].name[1]='.';setCluster(dots[1],parent);
            if(!writeSector(clusterLba(c),init))return false;
        }
        return writeEntry(lba,off,e);
    }
    bool readChain(uint32_t first,uint8_t* out,uint32_t bytes) {
        uint32_t c=first,copied=0;
        for(uint32_t guard=0;bytes&&validCluster(c)&&guard<vol.clusterCount&&copied<bytes;++guard) {
            for(uint8_t s=0;s<vol.sectorsPerCluster&&copied<bytes;++s) {
                if(!readSector(clusterLba(c)+s,sector))return false;
                for(uint32_t i=0;i<SECTOR_SIZE&&copied<bytes;++i)out[copied++]=sector[i];
            }
            if(copied>=bytes)break;
            uint32_t next;if(!fatGet(c,next)||next>=FAT_EOC)return false;c=next;
        }
        return copied==bytes;
    }
    bool writeChain(uint32_t& first,const uint8_t* data,uint32_t bytes) {
        first=0;
        if(!bytes)return true;
        uint32_t clusterBytes=SECTOR_SIZE*vol.sectorsPerCluster;
        uint32_t needed=(bytes+clusterBytes-1)/clusterBytes,previous=0;
        for(uint32_t n=0;n<needed;++n) {
            uint32_t c=allocateCluster();if(!c)return false;
            if(!first)first=c;
            if(previous&&!fatSet(previous,c))return false;
            previous=c;
            for(uint8_t s=0;s<vol.sectorsPerCluster;++s) {
                uint8_t buf[SECTOR_SIZE]={};
                uint32_t pos=n*clusterBytes+s*SECTOR_SIZE;
                for(uint32_t i=0;i<SECTOR_SIZE&&pos+i<bytes;++i)buf[i]=data[pos+i];
                if(!writeSector(clusterLba(c)+s,buf))return false;
            }
        }
        return fatSet(previous,0x0FFFFFFF);
    }
}

bool Drivers::FAT32::isBlankPartition(const char* devicePath) {
    if(!devicePath)return false;
    // "sector" is a file-local macro for the mounted volume scratch buffer.
    // Use a different identifier here to avoid macro substitution.
    uint8_t bootSector[SECTOR_SIZE];
    if(!DevFS::readBlock(devicePath,0,bootSector))return false;
    for(uint32_t i=0;i<SECTOR_SIZE;++i)if(bootSector[i]!=0)return false;
    return true;
}

bool Drivers::FAT32::format(const char* devicePath) {
    uint32_t partitionStart=0,total=0;
    if(!devicePath || !DevFS::getPartitionBounds(devicePath,&partitionStart,&total))
        return false;
    // Destructive formatting is allowed only for a completely zeroed VBR.
    if(!isBlankPartition(devicePath))return false;
    if(total<=32+2+65525)return false;

    constexpr uint32_t RESERVED=32;
    constexpr uint32_t FAT_COUNT=2;
    constexpr uint32_t SPC=1;
    uint32_t fatSize=1,clusters=0;
    bool stable=false;
    for(uint32_t pass=0;pass<16;++pass) {
        uint32_t overhead=RESERVED+FAT_COUNT*fatSize;
        if(total<=overhead)return false;
        clusters=(total-overhead)/SPC;
        uint32_t required=((clusters+2)*4+SECTOR_SIZE-1)/SECTOR_SIZE;
        if(required==fatSize){stable=true;break;}
        fatSize=required;
    }
    if(!stable)return false;
    uint32_t overhead=RESERVED+FAT_COUNT*fatSize;
    clusters=(total-overhead)/SPC;
    if(clusters<65525)return false;

    uint8_t buf[SECTOR_SIZE]={};
    buf[0]=0xEB;buf[1]=0x58;buf[2]=0x90;
    const char oem[8]={'S','H','A','W','N','O','S',' '};
    for(uint32_t i=0;i<8;++i)buf[3+i]=oem[i];
    put16(buf+11,512);buf[13]=SPC;put16(buf+14,RESERVED);
    buf[16]=FAT_COUNT;put16(buf+17,0);put16(buf+19,0);buf[21]=0xF8;
    put16(buf+22,0);put16(buf+24,63);put16(buf+26,255);
    put32(buf+28,partitionStart);put32(buf+32,total);put32(buf+36,fatSize);
    put16(buf+40,0);put16(buf+42,0);put32(buf+44,2);
    put16(buf+48,1);put16(buf+50,6);
    buf[64]=0x80;buf[66]=0x29;put32(buf+67,0x53484F53);
    const char label[11]={'S','H','A','W','N','O','S',' ',' ',' ',' '};
    for(uint32_t i=0;i<11;++i)buf[71+i]=label[i];
    const char type[8]={'F','A','T','3','2',' ',' ',' '};
    for(uint32_t i=0;i<8;++i)buf[82+i]=type[i];
    buf[510]=0x55;buf[511]=0xAA;
    if(!DevFS::writeBlock(devicePath,0,buf))return false;

    for(uint32_t i=0;i<SECTOR_SIZE;++i)buf[i]=0;
    put32(buf,0x41615252);put32(buf+484,0x61417272);
    put32(buf+488,clusters-1);put32(buf+492,3);put32(buf+508,0xAA550000);
    if(!DevFS::writeBlock(devicePath,1,buf))return false;

    if(!DevFS::readBlock(devicePath,0,buf)||!DevFS::writeBlock(devicePath,6,buf))return false;
    if(!DevFS::readBlock(devicePath,1,buf)||!DevFS::writeBlock(devicePath,7,buf))return false;

    for(uint32_t fat=0;fat<FAT_COUNT;++fat) {
        for(uint32_t s=0;s<fatSize;++s) {
            for(uint32_t i=0;i<SECTOR_SIZE;++i)buf[i]=0;
            if(s==0){put32(buf,0x0FFFFFF8);put32(buf+4,0xFFFFFFFF);put32(buf+8,0x0FFFFFFF);}
            if(!DevFS::writeBlock(devicePath,RESERVED+fat*fatSize+s,buf))return false;
        }
    }
    for(uint32_t i=0;i<SECTOR_SIZE;++i)buf[i]=0;
    return DevFS::writeBlock(devicePath,RESERVED+FAT_COUNT*fatSize,buf);
}

bool Drivers::FAT32::FileSystem::mount(const char* devicePath, uint32_t partitionLba) {
    state_ = {};
    auto fail = [this](const char* reason) -> bool {
        uint32_t i=0;
        while(reason[i] && i<sizeof(state_.mountError)-1) {
            state_.mountError[i]=reason[i];
            ++i;
        }
        state_.mountError[i]=0;
        state_.mounted=false;
        return false;
    };

    if (!devicePath || !*devicePath)
        return fail("empty device path");

    uint32_t di=0;
    while(devicePath[di] && di<sizeof(state_.device)-1) {
        state_.device[di]=devicePath[di];
        ++di;
    }
    if(devicePath[di])
        return fail("device path is too long");

    activeVolume = &state_;
    vol.mounted=false;

    uint32_t partitionStart=0, partitionSectors=0;
    const bool isPartition = DevFS::getPartitionBounds(devicePath,&partitionStart,&partitionSectors);
    uint8_t boot[SECTOR_SIZE];
    if(!readSector(partitionLba,boot))
        return fail("ATA/device read failed at partition boot sector");

    uint32_t start=partitionLba;
    bool hasBpb=(get16(boot+11)==512 && boot[13]!=0);
    // A registered partition device is already offset by DevFS. Its sector 0
    // is the FAT volume boot record, never an MBR; do not parse it as a disk.
    if(!isPartition && partitionLba==0 && !hasBpb) {
        if(boot[510]!=0x55 || boot[511]!=0xAA)
            return fail("whole-disk sector 0 has no MBR signature");
        bool found=false;
        for(int i=0;i<4;++i) {
            uint8_t* p=boot+446+i*16;
            if(p[4]==0x0B || p[4]==0x0C) {
                start=get32(p+8);
                found=true;
                break;
            }
        }
        if(!found)
            return fail("MBR has no FAT32 partition (types 0x0B/0x0C)");
        if(!readSector(start,boot))
            return fail("ATA read failed at MBR partition start");
    } else if(isPartition && !hasBpb) {
        return fail("partition boot sector has no valid FAT32 BPB; partition may be unformatted");
    }

    if(boot[510]!=0x55 || boot[511]!=0xAA)
        return fail("invalid FAT boot-sector signature (expected 0xAA55)");
    if(get16(boot+11)!=512)
        return fail("unsupported bytes-per-sector (expected 512)");

    uint8_t spc=boot[13], fats=boot[16];
    uint16_t reserved=get16(boot+14);
    uint32_t total=get16(boot+19);
    if(!total) total=get32(boot+32);
    uint32_t fatSize=get32(boot+36);
    uint32_t root=get32(boot+44)&FAT_MASK;

    if(!spc)
        return fail("BPB sectors-per-cluster is zero");
    if(spc&(spc-1))
        return fail("BPB sectors-per-cluster is not a power of two");
    if(!reserved)
        return fail("BPB reserved-sector count is zero");
    if(!fats)
        return fail("BPB FAT count is zero");
    if(!fatSize)
        return fail("BPB FAT32 size is zero");
    if(root<2)
        return fail("BPB root cluster is below cluster 2");

    if(isPartition && total>partitionSectors)
        return fail("BPB volume size exceeds partition boundary");

    uint32_t overhead=reserved+static_cast<uint32_t>(fats)*fatSize;
    if(total<=overhead)
        return fail("BPB total sectors do not cover reserved area and FATs");

    uint32_t clusters=(total-overhead)/spc;
    if(clusters<65525)
        return fail("cluster count is below FAT32 minimum (65525)");
    if(clusters>=0x0FFFFFF5)
        return fail("cluster count exceeds FAT32 maximum");

    if(fatSize < ((clusters+2+127)/128))
        return fail("FAT is too small for the declared data clusters");
    if(root>=clusters+2)
        return fail("root cluster is outside the data-cluster range");

    vol.fatStart=start+reserved;
    vol.sectorsPerFat=fatSize;
    vol.dataStart=start+overhead;
    vol.rootCluster=root;
    vol.clusterCount=clusters;
    vol.sectorsPerCluster=spc;
    vol.fatCount=fats;
    vol.mounted=true;
    return true;
}

bool Drivers::FAT32::FileSystem::isMounted() const { return state_.mounted; }

bool Drivers::FAT32::FileSystem::createFile(const char* path) {
    activeVolume = &state_;
    if(!vol.mounted)return false;
    Entry e;uint32_t lba;uint16_t off;
    return addEntry(path,false,e,lba,off);
}

bool Drivers::FAT32::FileSystem::writeFile(const char* path,const uint8_t* data,uint32_t size) {
    activeVolume = &state_;
    if(!vol.mounted||(!data&&size))return false;
    Entry e;uint32_t lba;uint16_t off;
    if(!lookup(path,e,lba,off)) {
        if(!addEntry(path,false,e,lba,off))return false;
    } else {
        if(e.attributes&0x10)return false;
        if(!freeChain(clusterOf(e)))return false;
    }
    uint32_t first;
    if(!writeChain(first,data,size))return false;
    setCluster(e,first);e.size=size;
    return writeEntry(lba,off,e);
}

int Drivers::FAT32::FileSystem::readFile(const char* path,uint8_t* buffer,uint32_t capacity) {
    activeVolume = &state_;
    if(!vol.mounted)return -1;
    Entry e;uint32_t lba;uint16_t off;
    if(!lookup(path,e,lba,off)||(e.attributes&0x10))return -1;

    // Do not silently return a truncated file. Executable loaders need to
    // know that the complete file was read before parsing its headers.
    if(e.size > capacity) return -2;
    if(e.size && !buffer) return -1;
    if(e.size > 0x7FFFFFFF) return -1;
    if(e.size && !readChain(clusterOf(e),buffer,e.size))return -1;
    return static_cast<int>(e.size);
}

bool Drivers::FAT32::FileSystem::removeFile(const char* path) {
    activeVolume = &state_;
    if(!vol.mounted)return false;
    Entry e;uint32_t lba;uint16_t off;
    if(!lookup(path,e,lba,off)||(e.attributes&0x10))return false;
    if(!freeChain(clusterOf(e))||!readSector(lba,sector))return false;
    sector[off]=0xE5;return writeSector(lba,sector);
}

bool Drivers::FAT32::FileSystem::makeDirectory(const char* path) {
    activeVolume = &state_;
    if(!vol.mounted)return false;
    Entry e;uint32_t lba;uint16_t off;
    return addEntry(path,true,e,lba,off);
}

bool Drivers::FAT32::FileSystem::removeDirectory(const char* path) {
    activeVolume = &state_;
    if(!vol.mounted)return false;
    Entry e;uint32_t lba;uint16_t off;
    if(!lookup(path,e,lba,off)||!(e.attributes&0x10))return false;
    uint32_t c=clusterOf(e);
    for(uint32_t guard=0;validCluster(c)&&guard<vol.clusterCount;++guard) {
        for(uint8_t s=0;s<vol.sectorsPerCluster;++s) {
            if(!readSector(clusterLba(c)+s,sector))return false;
            for(uint16_t pos=0;pos<SECTOR_SIZE;pos+=32) {
                Entry* child=reinterpret_cast<Entry*>(sector+pos);
                if(child->name[0]==0)break;
                if(child->name[0]==0xE5||child->attributes==0x0F)continue;
                if(child->name[0]=='.'&&(child->name[1]==' '||child->name[1]=='.'))continue;
                return false;
            }
        }
        uint32_t next;if(!fatGet(c,next))return false;
        if(next>=FAT_EOC)break;c=next;
    }
    if(!freeChain(clusterOf(e))||!readSector(lba,sector))return false;
    sector[off]=0xE5;return writeSector(lba,sector);
}

bool Drivers::FAT32::FileSystem::listDirectory(
    const char* path,DirectoryEntry* entries,uint32_t capacity,uint32_t* count
) {
    activeVolume = &state_;
    if(!vol.mounted||!entries||!count)return false;
    *count=0;
    uint32_t dir=vol.rootCluster;
    if(path&&*path&&!(path[0]=='/'&&path[1]==0)) {
        Entry e;uint32_t lba;uint16_t off;
        if(!lookup(path,e,lba,off)||!(e.attributes&0x10))return false;
        dir=clusterOf(e);
    }
    uint32_t c=dir;
    for(uint32_t guard=0;validCluster(c)&&guard<vol.clusterCount;++guard) {
        for(uint8_t s=0;s<vol.sectorsPerCluster;++s) {
            if(!readSector(clusterLba(c)+s,sector))return false;
            for(uint16_t pos=0;pos<SECTOR_SIZE;pos+=32) {
                Entry* e=reinterpret_cast<Entry*>(sector+pos);
                if(e->name[0]==0)return true;
                if(e->name[0]==0xE5||e->attributes==0x0F||e->name[0]=='.')continue;
                if(*count>=capacity)return true;
                displayName(*e,entries[*count].name);
                entries[*count].size=e->size;
                entries[*count].isDirectory=(e->attributes&0x10)!=0;
                ++*count;
            }
        }
        uint32_t next;if(!fatGet(c,next))return false;
        if(next>=FAT_EOC)break;c=next;
    }
    return true;
}
