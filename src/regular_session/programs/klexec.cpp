#include "klexec.hpp"
#include "../filesystem/VFS.hpp"
#include "../filesystem/Filesystem.hpp"
#include "../memory/heap.hpp"
#include "../../recov_env/drivers/Terminal.hpp"
#include "../api/kapi.hpp"

namespace {
constexpr uint32_t KLE_HEADER_SIZE = 42u;
constexpr uint32_t KLE_MAX_FILE = 8u * 1024u * 1024u;
constexpr uint32_t ELF_HEADER_SIZE = 52u;
constexpr uint32_t MAX_SECTIONS = 128u;
constexpr uint32_t SHF_ALLOC = 2u;
constexpr uint32_t SHT_SYMTAB = 2u;
constexpr uint32_t SHT_STRTAB = 3u;
constexpr uint32_t SHT_NOBITS = 8u;
constexpr uint32_t SHT_REL = 9u;
constexpr uint32_t ET_REL = 1u;
constexpr uint32_t EM_386 = 3u;
constexpr uint32_t R_386_NONE = 0u;
constexpr uint32_t R_386_32 = 1u;
constexpr uint32_t R_386_PC32 = 2u;
constexpr uint32_t R_386_PLT32 = 4u;
constexpr uint32_t SHN_UNDEF = 0u;
constexpr uint32_t SHN_ABS = 0xFFF1u;

struct __attribute__((packed)) ElfHeader {
    uint8_t ident[16]; uint16_t type; uint16_t machine; uint32_t version;
    uint32_t entry; uint32_t phoff; uint32_t shoff; uint32_t flags;
    uint16_t ehsize; uint16_t phentsize; uint16_t phnum;
    uint16_t shentsize; uint16_t shnum; uint16_t shstrndx;
};
struct __attribute__((packed)) Section {
    uint32_t name,type,flags,addr,offset,size,link,info,addralign,entsize;
};
struct __attribute__((packed)) Symbol {
    uint32_t name,value,size; uint8_t info,other; uint16_t shndx;
};
struct __attribute__((packed)) Rel {
    uint32_t offset,info;
};
static_assert(sizeof(ElfHeader)==ELF_HEADER_SIZE, "ELF header layout");
static_assert(sizeof(Section)==40u, "ELF section layout");
static_assert(sizeof(Symbol)==16u, "ELF symbol layout");
static_assert(sizeof(Rel)==8u, "ELF REL layout");

struct ExportedSymbol { char name[64]; uint32_t address; bool used; };
ExportedSymbol exportedSymbols[64] = {};

struct Record {
    KLE::ModuleInfo info;
    void* image;
    void (*shutdown)();
};
Record modules[KLE::MAX_MODULES] = {};
bool initialized = false;

uint16_t u16(const uint8_t* p) { return uint16_t(p[0]) | (uint16_t(p[1])<<8); }
uint32_t u32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1])<<8) |
           (uint32_t(p[2])<<16) | (uint32_t(p[3])<<24);
}
uint64_t u64(const uint8_t* p) { return uint64_t(u32(p)) | (uint64_t(u32(p+4))<<32); }
bool range(uint32_t off,uint32_t len,uint32_t total) {
    return off<=total && len<=total-off;
}
bool strEqual(const char* a,const char* b) {
    if(!a||!b)return false;
    while(*a&&*b){if(*a++!=*b++)return false;}
    return *a==*b;
}
bool copyName(char* out,uint32_t cap,const char* in) {
    if(!out||!cap||!in)return false;
    uint32_t i=0; while(in[i]&&i+1<cap){out[i]=in[i];++i;}
    if(in[i])return false; out[i]=0; return i!=0;
}
bool validString(const uint8_t* table,uint32_t size,uint32_t offset) {
    if(!table||offset>=size)return false;
    for(uint32_t i=offset;i<size;++i)if(table[i]==0)return true;
    return false;
}
int findFileSize(const char* path,uint32_t* size) {
    if(!path||!size)return -1;
    uint32_t len=0; while(path[len])++len;
    if(!len)return -1;
    int32_t slash=-1;
    for(uint32_t i=0;i<len;++i)if(path[i]=='/')slash=(int32_t)i;
    char parent[256],name[64]; uint32_t n=0;
    if(slash<0){parent[0]='/';parent[1]=0;n=0;}
    else {n=(uint32_t)slash;if(n==0)n=1;if(n>=sizeof(parent))return -1;
        for(uint32_t i=0;i<n;++i)parent[i]=path[i];parent[n]=0;}
    const char* base=path+(slash+1);
    if(!copyName(name,sizeof(name),base))return -1;
    FsDirectoryEntry entries[64]; uint32_t count=0;
    if(!VFS::listDirectory(parent,entries,64,&count))return -1;
    for(uint32_t i=0;i<count;++i)if(!entries[i].isDirectory&&strEqual(entries[i].name,name)){
        *size=entries[i].size;return entries[i].size?0:-1;
    }
    return -1;
}
int freeSlot() {
    for(uint32_t i=0;i<KLE::MAX_MODULES;++i)
        if(modules[i].info.state==KLE::State::Empty)return (int)i;
    return -1;
}
int findModule(const char* name) {
    for(uint32_t i=0;i<KLE::MAX_MODULES;++i)
        if(modules[i].info.state!=KLE::State::Empty&&strEqual(modules[i].info.name,name))return (int)i;
    return -1;
}
uint32_t alignUp(uint32_t value,uint32_t alignment,bool* ok) {
    if(alignment<=1)return value;
    if((alignment&(alignment-1u))!=0||value>0xFFFFFFFFu-(alignment-1u)){*ok=false;return 0;}
    return (value+alignment-1u)&~(alignment-1u);
}
bool getSection(const uint8_t* elf,uint32_t size,const ElfHeader& h,uint32_t index,Section* out) {
    if(index>=h.shnum||h.shentsize!=sizeof(Section))return false;
    uint64_t off=uint64_t(h.shoff)+uint64_t(index)*h.shentsize;
    if(off+sizeof(Section)>size)return false;
    const uint8_t* p=elf+(uint32_t)off;
    out->name=u32(p);out->type=u32(p+4);out->flags=u32(p+8);out->addr=u32(p+12);
    out->offset=u32(p+16);out->size=u32(p+20);out->link=u32(p+24);out->info=u32(p+28);
    out->addralign=u32(p+32);out->entsize=u32(p+36);return true;
}
bool readSymbol(const uint8_t* elf,uint32_t elfSize,const Section& symtab,uint32_t index,Symbol* out) {
    if(symtab.entsize!=sizeof(Symbol)||index>=symtab.size/sizeof(Symbol))return false;
    uint32_t off=symtab.offset+index*sizeof(Symbol);
    if(!range(off,sizeof(Symbol),elfSize))return false;
    const uint8_t* p=elf+off;
    out->name=u32(p);out->value=u32(p+4);out->size=u32(p+8);
    out->info=p[12];out->other=p[13];out->shndx=u16(p+14);return true;
}
uint32_t exportedSymbol(const char* name) {
    if (!name) return 0;
    for (uint32_t i=0;i<64;++i)
        if (exportedSymbols[i].used && strEqual(exportedSymbols[i].name,name))
            return exportedSymbols[i].address;
    return 0;
}
bool resolveSymbol(const uint8_t* elf,uint32_t elfSize,const Section* sections,
                   uint32_t sectionCount,const uint32_t* bases,uint32_t imageBase,
                   const Section& symtab,const uint8_t* strings,uint32_t stringsSize,
                   uint32_t symbolIndex,uint32_t* address) {
    Symbol sym{};
    if(!readSymbol(elf,elfSize,symtab,symbolIndex,&sym)||
       !validString(strings,stringsSize,sym.name))return false;
    if(sym.shndx==SHN_UNDEF) {
        *address=exportedSymbol(reinterpret_cast<const char*>(strings+sym.name));
        return *address!=0;
    }
    if(sym.shndx==SHN_ABS){*address=sym.value;return true;}
    if(sym.shndx>=sectionCount||(sections[sym.shndx].flags&SHF_ALLOC)==0||
       sym.value>sections[sym.shndx].size)return false;
    // Section bases are offsets within the allocated image, not addresses.
    // Add the image base so relocations point at the module's actual memory.
    if (bases[sym.shndx] > 0xFFFFFFFFu - imageBase ||
        sym.value > 0xFFFFFFFFu - (imageBase + bases[sym.shndx]))
        return false;
    *address=imageBase+bases[sym.shndx]+sym.value;
    return true;
}
void releaseImage(void* image) { if(image)Heap::kfree(image); }
}

namespace KLE {
bool initialize() {
    if (initialized) return true;
    for(uint32_t i=0;i<MAX_MODULES;++i)modules[i]=Record{};
    for(uint32_t i=0;i<64;++i)exportedSymbols[i]=ExportedSymbol{};
    initialized=true;
    return registerSymbol("KLE_Print",reinterpret_cast<uint32_t>(&KLE_Print)) &&
           registerSymbol("KAPI_GetDriver",reinterpret_cast<uint32_t>(&KAPI_GetDriver)) &&
           registerSymbol("KAPI_RegisterDriver",reinterpret_cast<uint32_t>(&KAPI_RegisterDriver)) &&
           registerSymbol("KAPI_UnregisterDriver",reinterpret_cast<uint32_t>(&KAPI_UnregisterDriver)) &&
           registerSymbol("KAPI_GetDriverCount",reinterpret_cast<uint32_t>(&KAPI_GetDriverCount)) &&
           registerSymbol("KAPI_GetDriverInfo",reinterpret_cast<uint32_t>(&KAPI_GetDriverInfo));
}
bool registerSymbol(const char* name,uint32_t address) {
    if(!initialized||!name||!name[0]||!address)return false;
    for(uint32_t i=0;i<64;++i)if(exportedSymbols[i].used&&strEqual(exportedSymbols[i].name,name))
        return exportedSymbols[i].address==address;
    for(uint32_t i=0;i<64;++i)if(!exportedSymbols[i].used) {
        if(!copyName(exportedSymbols[i].name,sizeof(exportedSymbols[i].name),name))return false;
        exportedSymbols[i].address=address;exportedSymbols[i].used=true;return true;
    }
    return false;
}
bool unregisterSymbol(const char* name) {
    if(!initialized||!name)return false;
    for(uint32_t i=0;i<64;++i)if(exportedSymbols[i].used&&strEqual(exportedSymbols[i].name,name)) {
        exportedSymbols[i]=ExportedSymbol{};return true;
    }
    return false;
}
extern "C" void KLE_Print(const char* text) {
    if(text)Terminal::write(text);
}
bool load(const char* path) {
    if(!initialized||!path)return false;
    uint32_t fileSize=0;
    if(findFileSize(path,&fileSize)!=0||fileSize<KLE_HEADER_SIZE+ELF_HEADER_SIZE||
       fileSize>KLE_MAX_FILE)return false;
    uint32_t slot=(uint32_t)freeSlot();
    if((int32_t)slot<0)return false;
    uint32_t nameLen=0;while(path[nameLen])++nameLen;
    uint32_t start=nameLen;while(start&&path[start-1]!='/')--start;
    char moduleName[64];if(!copyName(moduleName,sizeof(moduleName),path+start)||
       findModule(moduleName)>=0)return false;

    uint8_t* file=static_cast<uint8_t*>(Heap::kmalloc(fileSize));
    if(!file)return false;
    int got=VFS::readFile(path,file,fileSize);
    if(got<0||(uint32_t)got!=fileSize){Heap::kfree(file);return false;}
    const uint8_t* sig=file+26;
    static const char prefix[]="ValidKLE-SOS";
    for(uint32_t i=0;i<12;++i)if(sig[i]!=(uint8_t)prefix[i]){Heap::kfree(file);return false;}
    if(sig[12]!='0'||sig[13]!='0'||sig[14]!='2'||sig[15]!=0||
       u64(file+8)!=0||u16(file+16)!=0||u32(file+18)!=PAGE_SIZE||u32(file+22)!=0||
       u64(file)!=(uint64_t)(fileSize-KLE_HEADER_SIZE)) {Heap::kfree(file);return false;}

    const uint8_t* elf=file+KLE_HEADER_SIZE;
    const uint32_t elfSize=fileSize-KLE_HEADER_SIZE;
    if(elfSize<sizeof(ElfHeader)||elf[0]!=0x7f||elf[1]!='E'||elf[2]!='L'||elf[3]!='F'||
       elf[4]!=1||elf[5]!=1||elf[6]!=1){Heap::kfree(file);return false;}
    ElfHeader h{};
    h.type=u16(elf+16);h.machine=u16(elf+18);h.version=u32(elf+20);
    h.shoff=u32(elf+32);h.ehsize=u16(elf+40);h.shentsize=u16(elf+46);
    h.shnum=u16(elf+48);h.shstrndx=u16(elf+50);
    if(h.type!=ET_REL||h.machine!=EM_386||h.version!=1||h.ehsize!=sizeof(ElfHeader)||
       h.shnum==0||h.shnum>MAX_SECTIONS||h.shentsize!=sizeof(Section)||
       !range(h.shoff,(uint32_t)h.shnum*sizeof(Section),elfSize)||
       h.shstrndx>=h.shnum){Heap::kfree(file);return false;}

    Section sections[MAX_SECTIONS]{};uint32_t bases[MAX_SECTIONS]{};
    uint32_t total=0;bool ok=true;uint32_t allocCount=0;
    for(uint32_t i=0;i<h.shnum;++i){
        if(!getSection(elf,elfSize,h,i,&sections[i])){ok=false;break;}
        Section& s=sections[i];
        if(s.type!=SHT_NOBITS&&!range(s.offset,s.size,elfSize)){ok=false;break;}
        if((s.flags&SHF_ALLOC)!=0){
            total=alignUp(total,s.addralign?s.addralign:1,&ok);
            if(!ok||s.size>0xFFFFFFFFu-total){ok=false;break;}
            bases[i]=total;total+=s.size;++allocCount;
        }
    }
    if(!ok||!total||total>4u*1024u*1024u||!allocCount||
       sections[h.shstrndx].type!=SHT_STRTAB){Heap::kfree(file);return false;}
    void* image=Heap::kmalloc(total);
    if(!image){Heap::kfree(file);return false;}
    auto* out=static_cast<uint8_t*>(image);
    for(uint32_t i=0;i<total;++i)out[i]=0;
    for(uint32_t i=0;i<h.shnum;++i)if((sections[i].flags&SHF_ALLOC)!=0&&sections[i].type!=SHT_NOBITS)
        for(uint32_t j=0;j<sections[i].size;++j)out[bases[i]+j]=elf[sections[i].offset+j];

    uint32_t entry=0,shutdown=0;
    bool foundSymtab=false;
    for(uint32_t si=0;si<h.shnum&&ok;++si) {
        Section& symtab=sections[si];
        if(symtab.type!=SHT_SYMTAB)continue;
        foundSymtab=true;
        if(symtab.link>=h.shnum||sections[symtab.link].type!=SHT_STRTAB||
           symtab.entsize!=sizeof(Symbol)||symtab.size%sizeof(Symbol)!=0){ok=false;break;}
        const Section& strsec=sections[symtab.link];
        const uint8_t* strings=elf+strsec.offset;
        for(uint32_t ri=0;ri<h.shnum&&ok;++ri) {
            Section& relsec=sections[ri];
            if(relsec.type!=SHT_REL||relsec.info>=h.shnum)continue;
            if(relsec.link!=si)continue;
            if((sections[relsec.info].flags&SHF_ALLOC)==0)continue;
            if(relsec.entsize!=sizeof(Rel)||relsec.size%sizeof(Rel)!=0){ok=false;break;}
            Section& target=sections[relsec.info];
            for(uint32_t r=0;r<relsec.size/sizeof(Rel);++r) {
                uint32_t ro=relsec.offset+r*sizeof(Rel);
                if(!range(ro,sizeof(Rel),elfSize)){ok=false;break;}
                uint32_t offset=u32(elf+ro),info=u32(elf+ro+4);
                uint32_t type=info&0xffu,symIndex=info>>8;
                if(type==R_386_NONE)continue;
                if((type!=R_386_32&&type!=R_386_PC32&&type!=R_386_PLT32)||offset>target.size||4u>target.size-offset){ok=false;break;}
                uint32_t symbol=0;
                if(!resolveSymbol(elf,elfSize,sections,h.shnum,bases,
                    reinterpret_cast<uint32_t>(out),symtab,strings,
                    strsec.size,symIndex,&symbol)){ok=false;break;}
                uint32_t place=reinterpret_cast<uint32_t>(out)+bases[relsec.info]+offset;
                uint32_t* patch=reinterpret_cast<uint32_t*>(place);
                uint32_t addend=*patch;
                *patch=type==R_386_32?symbol+addend:symbol+addend-place;
            }
        }
        const uint32_t symbolCount=symtab.size/sizeof(Symbol);
        for(uint32_t i=0;i<symbolCount&&ok;++i) {
            Symbol sym{};if(!readSymbol(elf,elfSize,symtab,i,&sym)||!validString(strings,strsec.size,sym.name)){ok=false;break;}
            const char* name=reinterpret_cast<const char*>(strings+sym.name);
            uint32_t address=0;
            if(sym.shndx!=SHN_UNDEF&&sym.shndx!=SHN_ABS) {
                if(sym.shndx>=h.shnum||(sections[sym.shndx].flags&SHF_ALLOC)==0||sym.value>sections[sym.shndx].size){ok=false;break;}
                address=reinterpret_cast<uint32_t>(out)+bases[sym.shndx]+sym.value;
            } else if(sym.shndx==SHN_ABS)address=sym.value;
            if(strEqual(name,"KLE_Entry"))entry=address;
            else if(strEqual(name,"KLE_Shutdown"))shutdown=address;
        }
    }
    Heap::kfree(file);
    const uint32_t imageBase=reinterpret_cast<uint32_t>(image);
    if(!ok||!foundSymtab||!entry||entry<imageBase||entry>=imageBase+total||
       (shutdown&&(shutdown<imageBase||shutdown>=imageBase+total))){releaseImage(image);return false;}

    Record& record=modules[slot];
    if(!copyName(record.info.name,sizeof(record.info.name),moduleName)){releaseImage(image);return false;}
    record.image=image;record.shutdown=reinterpret_cast<void(*)()>(shutdown);
    record.info.state=State::Loaded;record.info.imageSize=total;
    record.info.sectionCount=allocCount;record.info.entryAddress=entry;
    record.info.state=State::Initializing;
    bool (*entryPoint)()=reinterpret_cast<bool(*)()>(entry);
    if(!entryPoint()) {
        if (record.shutdown) record.shutdown();
        record.info.state=State::Failed;
        releaseImage(record.image);record=Record{};return false;
    }
    record.info.state=State::Active;
    return true;
}
bool unload(const char* name) {
    if(!name)return false;
    int index=findModule(name);if(index<0)return false;
    Record& r=modules[index];
    if(r.info.state==State::Initializing||r.info.state==State::Stopping)return false;
    if(r.info.state==State::Active&&r.shutdown){r.info.state=State::Stopping;r.shutdown();}
    releaseImage(r.image);r=Record{};return true;
}
uint32_t count() {
    uint32_t n=0;for(uint32_t i=0;i<MAX_MODULES;++i)if(modules[i].info.state!=State::Empty)++n;return n;
}
bool getInfo(uint32_t index,ModuleInfo* output) {
    if(!output||index>=MAX_MODULES||modules[index].info.state==State::Empty)return false;
    *output=modules[index].info;return true;
}
}
