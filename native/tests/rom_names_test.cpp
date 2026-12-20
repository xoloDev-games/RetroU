#include "fat_names.hpp"
#include "rom_name_policy.hpp"
#include "rom_paths.hpp"
#include "rom_settings.hpp"
#include "gx2/retrou_data.hpp"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace retrou;
namespace fs = std::filesystem;
using Sector = std::array<uint8_t,512>;
static void put16(uint8_t *p, uint16_t v) { p[0]=v&255; p[1]=v>>8; }
static void put32(uint8_t *p, uint32_t v) { put16(p,v&65535); put16(p+2,v>>16); }
struct Disk {
    std::map<uint32_t,Sector> sectors;
    uint32_t data = 582;
    Disk() {
        auto &b=sectors[0]; b[0]=0xeb; b[2]=0x90; put16(&b[11],512); b[13]=1;
        put16(&b[14],32); b[16]=1; put32(&b[32],70000); put32(&b[36],550); put32(&b[44],2); put16(&b[510],0xaa55);
        link(2,20); link(20,0x0fffffff); link(3,0x0fffffff); link(10,11); link(11,0x0fffffff);
    }
    void link(unsigned cluster, uint32_t next) { put32(&sectors[32+cluster/128][(cluster%128)*4],next); }
    bool read(uint64_t sector,uint32_t count,void *out) {
        if (sector+count>70000) return false;
        auto *p=static_cast<uint8_t*>(out);
        for(unsigned i=0;i<count;++i) { auto found=sectors.find(static_cast<uint32_t>(sector+i));
            if(found==sectors.end()) std::memset(p+i*512,0,512); else std::memcpy(p+i*512,found->second.data(),512); }
        return true;
    }
    std::vector<std::array<uint8_t,32>> entries;
    void file(const std::u16string &longName,const char *shortName,unsigned cluster,unsigned size=1,bool directory=false) {
        std::array<uint8_t,32> shortEntry{}; std::memcpy(shortEntry.data(),shortName,11);
        shortEntry[11]=directory?0x10:0x20; put16(&shortEntry[26],cluster); put32(&shortEntry[28],size);
        uint8_t sum=0;for(int i=0;i<11;++i)sum=uint8_t((sum>>1)|(sum<<7))+shortEntry[i];
        const auto n=(longName.size()+13)/13;
        for(size_t seq=n;seq;--seq) {
            std::array<uint8_t,32> lfn{};lfn[0]=static_cast<uint8_t>(seq|(seq==n?0x40:0));lfn[11]=0x0f;lfn[13]=sum;
            const unsigned offsets[]={1,3,5,7,9,14,16,18,20,22,24,28,30};
            for(unsigned j=0;j<13;++j) { const auto at=(seq-1)*13+j;
                put16(&lfn[offsets[j]],at<longName.size()?longName[at]:at==longName.size()?0:0xffff); }
            entries.push_back(lfn);
        }
        entries.push_back(shortEntry);
    }
    void flush() { for(size_t i=0;i<entries.size();++i) std::memcpy(&sectors[data+(i<16?0:18)][(i%16)*32],entries[i].data(),32); }
};
static void write(const std::string &name,const std::string &value) {
    const auto path=fs::u8path(name);fs::create_directories(path.parent_path());std::ofstream(path,std::ios::binary)<<value;
}
static std::string read(const std::string &path) { std::ifstream input(fs::u8path(path),std::ios::binary);return {std::istreambuf_iterator<char>(input),{}}; }
int main(int argc,char **argv) {
    assert(argc==2);
    const auto decisions=planRomNames({u8"D\u00eda.z64","Dia.z64",u8"T\u00fa.z64",u8"T\u00fc.z64",u8"C\u00f3lision.z64","COLISION.z64"});
    assert(decisions[0].conflict && !decisions[1].conflict && decisions[2].conflict && decisions[3].conflict);
    assert(decisions[4].conflict && !decisions[5].conflict);
    assert(normalizeRomName(u8"Ni\u00f1o - Pok\u00e9mon \u00fc.z64")=="Nino - Pokemon u.z64");
    assert(normalizeRomName(u8"Nin\u0303o - Di\u0301a.z64")=="Nino - Dia.z64");
    assert(normalizeRomName("ngp_pacman.zip")=="ngp_pacman.zip");
    assert(normalizeRomName(u8"\u65e5\u672c.z64")==u8"\u65e5\u672c.z64");
    assert(normalizeRomName(std::string("Bad\xe0\x8c\x81.z64"))==std::string("Bad\xe0\x8c\x81.z64"));
    Disk disk;
    disk.file(u"Juegos Espa\u00f1oles","JUEGOS~1   ",3,0,true);
    disk.file(u"D\u00eda.z64","DIA~1   Z64",10,900);
    disk.file(u"D\u00efa.z64","DIA~2   Z64",10,900);
    disk.file(u"Dia.z64","DIA     Z64",10,900);
    disk.file(u"Extra One.z64","EXTRA~1 Z64",10,900);
    disk.file(u"Extra Two.z64","EXTRA~2 Z64",10,900);
    disk.file(u"Largo para cruzar el limite del sector - \U0001f3ae.z64","LARGO~1 Z64",10,900);
    disk.flush();
    disk.sectors[disk.data+8].fill(0x42);disk.sectors[disk.data+9].fill(0x43);
    FatNames fat([&](uint64_t s,uint32_t n,void *p){return disk.read(s,n,p);});assert(fat.mount());
    std::vector<FatName> names;assert(fat.directory(fat.rootCluster(),names));assert(names.size()==7);
    FatName entry;std::string alias;
    assert(fat.lookup(u8"D\u00eda.z64",entry,&alias) && alias=="DIA~1.Z64");
    assert(!fat.lookup("D_a.z64",entry));assert(!fat.lookup("../DIA~1.Z64",entry));
    assert(fat.lookup(u8"D\u00efa.z64",entry,&alias)&&alias=="DIA~2.Z64");
    assert(fat.lookup(u8"Largo para cruzar el limite del sector - \U0001f3ae.z64",entry));
    std::vector<uint8_t> contents(550);assert(fat.readFile(entry,350,550,contents.data()));
    assert(contents[0]==0x42&&contents[161]==0x42&&contents[162]==0x43&&contents.back()==0x43);
    assert(!fat.readFile(entry,850,100,contents.data()));
    // A stale/deleted/corrupt LFN must never be attached to another short entry.
    auto corrupt=disk;corrupt.sectors[corrupt.data][13]^=1;
    FatNames bad([&](uint64_t s,uint32_t n,void *p){return corrupt.read(s,n,p);});assert(bad.mount());
    assert(!bad.lookup(u8"Juegos Espa\u00f1oles",entry));assert(bad.lookup("JUEGOS~1",entry));
    auto cycle=disk;cycle.entries.clear();cycle.sectors[cycle.data].fill(0xe5);cycle.link(2,2);
    FatNames loop([&](uint64_t s,uint32_t n,void *p){return cycle.read(s,n,p);});assert(loop.mount());assert(!loop.directory(2,names));
    Disk fat16;fat16.sectors[0]={};auto &boot=fat16.sectors[0];boot[0]=0xeb;put16(&boot[11],512);boot[13]=1;
    put16(&boot[14],1);boot[16]=1;put16(&boot[17],512);put16(&boot[19],8000);put16(&boot[22],32);put16(&boot[510],0xaa55);
    fat16.sectors[33]=disk.sectors[disk.data];fat16.sectors[34]=disk.sectors[disk.data+18];
    FatNames small([&](uint64_t s,uint32_t n,void *p){return fat16.read(s,n,p);});assert(small.mount());assert(small.lookup(u8"D\u00eda.z64",entry,&alias)&&alias=="DIA~1.Z64");
    Disk mbr=disk;mbr.sectors.clear();for(const auto &sector:disk.sectors)mbr.sectors[sector.first+2048]=sector.second;
    mbr.sectors[0]={};mbr.sectors[0][450]=0x0c;put32(&mbr.sectors[0][454],2048);put32(&mbr.sectors[0][458],70000);put16(&mbr.sectors[0][510],0xaa55);
    FatNames partition([&](uint64_t s,uint32_t n,void *p){
        auto *out=static_cast<uint8_t*>(p);for(unsigned i=0;i<n;++i){auto it=mbr.sectors.find(static_cast<uint32_t>(s+i));
            if(it==mbr.sectors.end())std::memset(out+i*512,0,512);else std::memcpy(out+i*512,it->second.data(),512);}return true;});
    assert(partition.mount()&&partition.lookup(u8"D\u00eda.z64",entry));
    // Real files in an isolated fixture: collisions preserve all bytes, including
    // the canonical spelling, while successful renames preserve prior data.
    const std::string root=std::string(argv[1])+"/case-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const std::string roms=root+"/retrou/roms/n64/";
    for (const auto &name : {std::string("ASCII.z64"),std::string("Dia.z64"),std::string(u8"D\u00eda.z64"),std::string(u8"T\u00fa.z64"),std::string(u8"T\u00fc.z64"),std::string("COLISION.z64"),std::string(u8"C\u00f3lision.z64")}) write(roms+name,name);
    const std::string original=roms+u8"Ni\u00f1ez/Jueg\u00f3.z64", normalized=roms+"Ninez/Juego.z64";
    write(original,"exact original ROM bytes");
    write(roms+u8".Ni\u00f1ez/Oculto.z64","hidden backup");
    const auto legacy=legacyRomPath(original);
    const auto oldOptions=romOptionsPath(root,"n64",legacy),newOptions=romOptionsPath(root,"n64",normalized);
    write(oldOptions,"v1\n\"rumble.0\" \"0\"\n");
    const std::string oldMap=root+"/retrou/config/n64/rom-maps/"+pathHash(legacy)+".conf";
    const std::string newMap=root+"/retrou/config/n64/rom-maps/"+pathHash(normalized)+".conf";
    write(oldMap,"previous controller map");
    write(favoritesPath(root,"n64"),legacy+"\n");
    Library library;library.sd_root=root;scanRoms(library,"n64",true);
    assert(library.names_normalized==2&&library.name_conflicts==4&&library.name_failures==0);
    assert(library.roms.size()==4);assert(read(normalized)=="exact original ROM bytes");assert(!fs::exists(fs::u8path(original)));
    assert(read(roms+u8".Ni\u00f1ez/Oculto.z64")=="hidden backup"&&!fs::exists(fs::u8path(roms+".Ninez")));
    assert(read(roms+u8"D\u00eda.z64")==u8"D\u00eda.z64"&&read(roms+"Dia.z64")=="Dia.z64");
    assert(fs::exists(fs::u8path(roms+u8"T\u00fa.z64"))&&fs::exists(fs::u8path(roms+u8"T\u00fc.z64")));
    assert(originalRomPath(normalized)==original);assert(redirectedRomPath(original)==normalized);
    loadFavorites(library,"n64");migrateNormalizedRomData(library,"n64");
    assert(read(newOptions)==read(oldOptions)&&read(newMap)==read(oldMap));
    bool favorite=false;for(const auto &rom:library.roms) if(rom.path==normalized) favorite=rom.favorite;assert(favorite);
    write(oldOptions,"different old value");migrateNormalizedRomData(library,"n64");assert(read(newOptions)!="different old value");
    scanRoms(library,"n64",true);assert(library.names_normalized==0&&library.name_conflicts==4);assert(originalRomPath(normalized)==original);
    std::string failure;assert(!renameRomPath(roms+u8"D\u00eda.z64",roms+"Dia.z64",failure));assert(read(roms+"Dia.z64")=="Dia.z64");
    const std::string nes=root+"/retrou/roms/nes/";write(nes+u8"Jueg\u00f3.nes","cartridge");
    write(root+"/retrou/saves/nes/save/Jueg_.srm","SRAM");
    write(root+"/retrou/snap/nes/Jueg_-1.state","state");write(root+"/retrou/snap/nes/Jueg_-1.png","thumbnail");
    write(root+"/retrou/thumbnails/nes/Jueg_.png","existing cover");write(root+"/retrou/backdrops/nes/Jueg_.png","existing backdrop");
    scanRoms(library,"nes",true);migrateNormalizedRomData(library,"nes");
    assert(read(root+"/retrou/saves/nes/save/Juego.srm")=="SRAM");
    assert(read(root+"/retrou/snap/nes/Juego-1.state")=="state"&&read(root+"/retrou/snap/nes/Juego-1.png")=="thumbnail");
    assert(read(root+"/retrou/saves/nes/save/Jueg_.srm")=="SRAM");
    assert(read(root+"/retrou/thumbnails/nes/Juego.png")=="existing cover"&&read(root+"/retrou/backdrops/nes/Juego.png")=="existing backdrop");
    std::cout<<"OK: FAT LFN/SFN, Unicode, corrupt metadata, loops, collision omissions, no overwrite, journal restart and saved-data preservation\n";
}
