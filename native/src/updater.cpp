#include "updater.hpp"
#include "update_json.hpp"
#include "rom_settings.hpp"
#include <mbedtls/sha256.h>
#include <zlib.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <sys/stat.h>

namespace retrou::update {
namespace {
constexpr uint64_t maxArchive = 512ull*1024*1024;
bool exists(const std::string &p) { struct stat st{};return stat(p.c_str(),&st)==0 && (st.st_mode&S_IFREG); }
std::string readText(const std::string &p) { std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}}; }
bool safePath(const std::string &p) {
    if(p.empty()||p.size()>240||p.front()=='/'||p.back()=='/'||p.find('\\')!=p.npos||p.find(':')!=p.npos)return false;
    size_t at=0;while(at<p.size()){auto end=p.find('/',at);auto part=p.substr(at,end==p.npos?p.npos:end-at);if(part.empty()||part=="."||part=="..")return false;for(unsigned char c:part)if(c<32)return false;if(end==p.npos)break;at=end+1;}return true;
}
bool allowed(const std::string &p) {
    if(!safePath(p))return false;
    for(auto &a:apps()) {
        const std::string base=std::string("wiiu/apps/")+a.folder+"/";
        if(p==base+a.folder+".wuhb"||p==base+a.folder+".rpx"||p==base+"icon.png"||p==base+"meta.xml")return true;
    }
    return p.compare(0,9,"licenses/")==0 || p.compare(0,24,"retrou/config/msx/system/")==0;
}
std::string hashFile(const std::string &path) {
    FILE *f=std::fopen(path.c_str(),"rb");if(!f)return {};
    mbedtls_sha256_context sha;mbedtls_sha256_init(&sha);mbedtls_sha256_starts_ret(&sha,0);
    std::array<unsigned char,32768> b{};size_t n;
    while((n=std::fread(b.data(),1,b.size(),f)))mbedtls_sha256_update_ret(&sha,b.data(),n);
    bool ok=!std::ferror(f);std::fclose(f);unsigned char digest[32];mbedtls_sha256_finish_ret(&sha,digest);mbedtls_sha256_free(&sha);
    std::string out;char hex[3];for(auto c:digest){std::snprintf(hex,sizeof(hex),"%02x",c);out+=hex;}return ok?out:std::string();
}
bool digestValid(const std::string &s){return s.size()==64&&std::all_of(s.begin(),s.end(),[](unsigned char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');});}
bool version(const std::string &text,std::array<unsigned,3> &v) {
    size_t at=text.size()&&text[0]=='v'?1:0;
    for(unsigned j=0;j<3;++j){size_t start=at;unsigned n=0;while(at<text.size()&&text[at]>='0'&&text[at]<='9'){n=n*10+text[at++]-'0';if(n>99999)return false;}if(at==start)return false;v[j]=n;if(j<2&&(at==text.size()||text[at++]!='.'))return false;}return at==text.size();
}
uint16_t u16(const unsigned char *p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
uint32_t u32(const unsigned char *p){return uint32_t(u16(p))|(uint32_t(u16(p+2))<<16);}
struct Entry{std::string path;uint32_t compressed,size,offset,crc;uint16_t method,flags;};
bool indexZip(FILE *f,std::vector<Entry> &entries,std::string &error) {
    auto fail=[&](const char *msg){error=msg;return false;};
    if(std::fseek(f,0,SEEK_END))return fail("No se pudo leer ZIP");long length=std::ftell(f);
    if(length<22||uint64_t(length)>maxArchive)return fail("Tamano ZIP invalido");
    size_t tailSize=std::min<size_t>(length,65557);std::vector<unsigned char> tail(tailSize);
    std::fseek(f,length-long(tailSize),SEEK_SET);if(std::fread(tail.data(),1,tailSize,f)!=tailSize)return fail("ZIP truncado");
    size_t at=tailSize-22;for(;;){if(u32(tail.data()+at)==0x06054b50&&at+22+u16(tail.data()+at+20)==tailSize)break;if(!at--)return fail("ZIP sin directorio");}
    const auto *end=tail.data()+at;unsigned count=u16(end+10);uint32_t dirSize=u32(end+12),offset=u32(end+16);
    if(u16(end+4)||u16(end+6)||u16(end+8)!=count||count>4096||uint64_t(offset)+dirSize!=uint64_t(length)-tailSize+at)return fail("ZIP no compatible");
    std::fseek(f,offset,SEEK_SET);uint64_t consumed=0;std::set<std::string> names;
    for(unsigned i=0;i<count;++i){
        unsigned char h[46];if(std::fread(h,1,46,f)!=46||u32(h)!=0x02014b50)return fail("Directorio ZIP invalido");
        unsigned nameSize=u16(h+28),extra=u16(h+30),comment=u16(h+32);consumed+=46+nameSize+extra+comment;
        if(!nameSize||nameSize>512||consumed>dirSize||u16(h+34))return fail("Entrada ZIP invalida");
        std::string name(nameSize,' ');if(std::fread(&name[0],1,nameSize,f)!=nameSize)return fail("Nombre ZIP truncado");std::fseek(f,extra+comment,SEEK_CUR);
        if(!names.insert(name).second)return fail("Entradas ZIP duplicadas");
        // Reject traversal everywhere, including entries not selected for installation.
        auto normalized=name;if(normalized.back()=='/')normalized.pop_back();
        if(!safePath(normalized))return fail("Ruta ZIP insegura");
        if(name.back()=='/')continue;
        Entry e{name,u32(h+20),u32(h+24),u32(h+42),u32(h+16),u16(h+10),u16(h+8)};
        if((e.flags&1)||(e.method!=0&&e.method!=8)||e.size>100u*1024*1024||uint64_t(e.offset)+30+e.compressed>offset)return fail("Limites ZIP invalidos");
        // Unix symlink and special-file entries must never reach the SD.
        unsigned mode=u32(h+38)>>16;if((mode&0170000)&&((mode&0170000)!=0100000))return fail("Archivo ZIP no regular");
        entries.push_back(e);
    }
    return consumed==dirSize?true:fail("Directorio ZIP inconsistente");
}
bool extract(FILE *f,const Entry &e,const std::string &target,Progress progress,std::string &error) {
    auto fail=[&](const char *msg){error=msg;return false;};
    unsigned char h[30];if(std::fseek(f,e.offset,SEEK_SET)||std::fread(h,1,30,f)!=30||u32(h)!=0x04034b50||u16(h+8)!=e.method||u16(h+6)!=e.flags)return fail("Cabecera ZIP invalida");
    std::string name(u16(h+26),' ');if(name.size()!=e.path.size()||std::fread(&name[0],1,name.size(),f)!=name.size()||name!=e.path)return fail("Nombre ZIP inconsistente");
    std::fseek(f,u16(h+28),SEEK_CUR);
    if(!makeDataDirectory(target.substr(0,target.find_last_of('/'))))return fail("No se pudo crear carpeta temporal");
    FILE *out=std::fopen(target.c_str(),"wb");if(!out)return fail("No se pudo escribir en la SD");
    std::array<unsigned char,32768> input{},output{};uint64_t produced=0;uint32_t crc=crc32(0,nullptr,0);bool ok=true;uint32_t left=e.compressed;z_stream z{};
    if(e.method==8&&inflateInit2(&z,-MAX_WBITS)!=Z_OK){std::fclose(out);return fail("No se pudo iniciar descompresion");}
    int result=e.method==0?Z_STREAM_END:Z_OK;
    while(ok&&left){unsigned n=std::min<unsigned>(left,input.size());if(std::fread(input.data(),1,n,f)!=n){ok=false;break;}left-=n;
        if(e.method==0){produced+=n;crc=crc32(crc,input.data(),n);ok=produced<=e.size&&std::fwrite(input.data(),1,n,out)==n;}
        else {z.next_in=input.data();z.avail_in=n;
            do {z.next_out=output.data();z.avail_out=output.size();result=inflate(&z,Z_NO_FLUSH);unsigned bytes=output.size()-z.avail_out;produced+=bytes;crc=crc32(crc,output.data(),bytes);
                if(produced>e.size||std::fwrite(output.data(),1,bytes,out)!=bytes){ok=false;break;}
                if(result==Z_STREAM_END)break;
                // Un bloque comprimido puede consumirse a la vez que llena justo
                // la salida: la siguiente llamada devuelve Z_BUF_ERROR sin mas
                // entrada, que solo significa "leer el bloque siguiente". No es
                // un ZIP corrupto (pasaba con RetroNESU.wuhb real y bloqueaba
                // toda instalacion desde el paquete completo).
                if(result==Z_BUF_ERROR&&z.avail_in==0)break;
                if(result!=Z_OK){ok=false;break;}
            }while(z.avail_in);
            if(result==Z_STREAM_END&&(left||z.avail_in))ok=false;
        }
        if(progress&&!progress(produced,e.size)){error="Operacion cancelada";ok=false;}
    }
    if(e.method==8)inflateEnd(&z);
    if(std::fclose(out))ok=false;
    ok=ok&&produced==e.size&&crc==e.crc&&result==Z_STREAM_END;
    if(!ok){std::remove(target.c_str());if(error.empty())error="ZIP corrupto o sin espacio en la SD";}
    return ok;
}
std::string journalPath(const std::string &root){return root+"/retrou/updates/transaction.conf";}
void log(const std::string &root,const std::string &msg){makeDataDirectory(root+"/retrou/logs/system");std::ofstream(root+"/retrou/logs/system/update.log",std::ios::app)<<msg<<'\n';}
}
const std::vector<App> &apps(){static const std::vector<App> all={{"nes","RetroU NES","RetroNESU"},{"snes","RetroU SNES","RetroSNESU"},{"gba","RetroU GBA","RetroGBAU"},{"n64","RetroU N64","RetroN64U"},{"msx","RetroU MSX","RetroMSXU"},{"fbneo","RetroU FBNeo","RetroFBNeoU"},{"atari2600","RetroU Atari","RetroAtari2600U"}};return all;}
std::vector<Installed> installedApps(const std::string &root){std::vector<Installed> out;for(size_t i=0;i<apps().size();++i){const auto &a=apps()[i];auto base=root+"/wiiu/apps/"+a.folder+"/"+a.folder;bool w=exists(base+".wuhb"),r=exists(base+".rpx");if(w||r)out.push_back({int(i),w,r});}return out;}
bool newer(const std::string &remote,const std::string &local){std::array<unsigned,3>a{},b{};return version(remote,a)&&version(local,b)&&a>b;}
bool parseRelease(const std::string &text,Release &r,std::string &error){try {
    const auto root=json::Reader(text).read();if(root.at("draft").boolean()||root.at("prerelease").boolean())throw std::runtime_error("Se ignoro un pre-release");
    Release candidate;candidate.version=root.at("tag_name").str();std::array<unsigned,3> v{};if(!version(candidate.version,v))throw std::runtime_error("Version estable invalida");
    candidate.apps.resize(apps().size());
    auto prefix=std::string("https://github.com/xoloDev-games/RetroU/releases/download/")+candidate.version+"/";
    const std::string name="RetroU-"+candidate.version+".zip";
    const auto &assets=root.at("assets");if(assets.kind!=json::Value::Array)throw std::runtime_error("Lista de archivos invalida");bool found=false;std::set<std::string> names;
    // Archivos individuales .wuhb/.rpx (ademas del ZIP completo). Cada uno debe
    // venir del mismo release oficial, con SHA-256 y tamano publicados.
    auto take=[&](const json::Value &a,Asset &out,const std::string &expected){
        out.url=a.at("browser_download_url").str();if(out.url!=prefix+expected)throw std::runtime_error("Origen de descarga invalido");
        const auto digest=a.at("digest").str();if(digest.compare(0,7,"sha256:")||!digestValid(digest.substr(7)))throw std::runtime_error("Release sin SHA-256 valido");out.sha256=digest.substr(7);
        auto number=a.at("size");if(number.kind!=json::Value::Number||number.text.empty()||number.text.find_first_not_of("0123456789")!=number.text.npos)throw std::runtime_error("Tamano invalido");
        out.bytes=std::stoull(number.text);if(out.bytes<22||out.bytes>maxArchive)throw std::runtime_error("Tamano fuera de limites");
        out.name=expected;out.present=true;
    };
    for(const auto &a:assets.array){
        const auto assetName=a.at("name").str();if(!names.insert(assetName).second)throw std::runtime_error("Archivo de release duplicado");
        if(assetName==name){found=true;candidate.url=a.at("browser_download_url").str();if(candidate.url!=prefix+name)throw std::runtime_error("Origen de descarga invalido");
            const auto digest=a.at("digest").str();if(digest.compare(0,7,"sha256:")||!digestValid(digest.substr(7)))throw std::runtime_error("Release sin SHA-256 valido");candidate.sha256=digest.substr(7);
            auto number=a.at("size");if(number.kind!=json::Value::Number||number.text.empty()||number.text.find_first_not_of("0123456789")!=number.text.npos)throw std::runtime_error("Tamano invalido");
            candidate.bytes=std::stoull(number.text);if(candidate.bytes<22||candidate.bytes>maxArchive)throw std::runtime_error("Tamano fuera de limites");continue;}
        for(size_t i=0;i<apps().size();++i){const auto &app=apps()[i];
            if(assetName==std::string(app.folder)+".wuhb"){take(a,candidate.apps[i].wuhb,assetName);break;}
            if(assetName==std::string(app.folder)+".rpx"){take(a,candidate.apps[i].rpx,assetName);break;}}
    }
    if(!found)throw std::runtime_error("Este release no incluye el ZIP de aplicaciones");r=std::move(candidate);return true;
}catch(const std::exception &e){error=e.what();return false;}}

bool recover(const std::string &root,std::string &error){
    const auto path=journalPath(root);if(!exists(path)&&!exists(path+".bak"))return true;RomSettings journal;if(!journal.load(path)){error="No se pudo leer la recuperacion";return false;}
    const auto state=journal.get("state");const int count=journal.getInt("count",-1,-1,2048);if(count<0||(state!="prepared"&&state!="committing"&&state!="committed")){error="Registro de recuperacion invalido";return false;}
    // Validate every destination before changing any file.
    for(int i=0;i<count;++i){auto key=std::to_string(i)+".";if(!allowed(journal.get(key+"path"))||!digestValid(journal.get(key+"sha256"))){error="Ruta de recuperacion invalida";return false;}}
    for(int i=count-1;i>=0;--i){auto key=std::to_string(i)+".";auto dest=root+"/"+journal.get(key+"path");auto backup=dest+".retrou-old";auto staged=dest+".retrou-new";
        if(state=="committed") {if(exists(backup)&&std::remove(backup.c_str())){error="No se pudo limpiar respaldo";return false;}}
        else if(state=="committing") {
            if(exists(backup)){if(exists(dest)&&std::remove(dest.c_str())){error="No se pudo restaurar aplicacion";return false;}if(std::rename(backup.c_str(),dest.c_str())){error="No se pudo restaurar respaldo";return false;}}
            else if(journal.get(key+"original")=="0"&&exists(dest)) {if(hashFile(dest)!=journal.get(key+"sha256")||std::remove(dest.c_str())){error="Archivo cambiado durante recuperacion";return false;}}
        }
        if(exists(staged)&&std::remove(staged.c_str())){error="No se pudo limpiar archivo temporal";return false;}
    }
    if(exists(path)&&std::remove(path.c_str())){error="No se pudo finalizar recuperacion";return false;}
    if(exists(path+".bak")&&std::remove((path+".bak").c_str())){error="No se pudo limpiar registro anterior";return false;}
    log(root,state=="committed"?"actualizacion_completada":"actualizacion_restaurada");return true;
}

bool install(const std::string &root,const std::string &zip,const Release &r,const std::vector<Installed> &targets,Progress progress,std::string &error){
    if(targets.empty()){error="No se encontraron aplicaciones instaladas";return false;}
    if(!recover(root,error))return false;
    if(!digestValid(r.sha256)||hashFile(zip)!=r.sha256){error="La descarga no coincide con SHA-256";return false;}
    using File=std::unique_ptr<FILE,decltype(&std::fclose)>;File f(std::fopen(zip.c_str(),"rb"),std::fclose);if(!f){error="No se pudo abrir descarga";return false;}
    std::vector<Entry> entries;if(!indexZip(f.get(),entries,error))return false;std::set<std::string> required,optional;bool msx=false;
    for(const auto &t:targets){if(t.app<0||size_t(t.app)>=apps().size()){error="Aplicacion invalida";return false;}const auto &a=apps()[t.app];const std::string base=std::string("wiiu/apps/")+a.folder+"/";if(t.wuhb)required.insert(base+a.folder+".wuhb");if(t.rpx)required.insert(base+a.folder+".rpx");optional.insert(base+"icon.png");optional.insert(base+"meta.xml");msx|=std::string(a.id)=="msx";}
    std::vector<const Entry*> chosen;
    for(const auto &e:entries){if(required.erase(e.path)){chosen.push_back(&e);continue;}if(!exists(root+"/"+e.path)&&((optional.count(e.path))||e.path.compare(0,9,"licenses/")==0||(msx&&e.path.compare(0,24,"retrou/config/msx/system/")==0)))chosen.push_back(&e);}
    if(!required.empty()){error="El release no contiene todas las aplicaciones solicitadas";return false;}
    RomSettings journal;journal.set("state","prepared");journal.set("count",std::to_string(chosen.size()));
    for(size_t i=0;i<chosen.size();++i){const auto &e=*chosen[i];if(!allowed(e.path)){error="Ruta no autorizada";return false;}auto dest=root+"/"+e.path;if(exists(dest+".retrou-old")){error="Hay un respaldo pendiente de revisar";return false;}
        auto key=std::to_string(i)+".";journal.set(key+"path",e.path);journal.set(key+"original",exists(dest)?"1":"0");journal.set(key+"sha256",std::string(64,'0'));}
    if(!journal.save(journalPath(root),&error))return false;
    for(size_t i=0;i<chosen.size();++i){const auto &e=*chosen[i];auto dest=root+"/"+e.path;
        if(!extract(f.get(),e,dest+".retrou-new",[&](uint64_t,uint64_t){return !progress||progress(i,chosen.size());},error)){std::string recovery;recover(root,recovery);return false;}
        journal.set(std::to_string(i)+".sha256",hashFile(dest+".retrou-new"));
    }
    journal.set("state","committing");if(!journal.save(journalPath(root),&error))return false;
    for(const auto *e:chosen){auto dest=root+"/"+e->path;bool had=exists(dest);
        if((had&&std::rename(dest.c_str(),(dest+".retrou-old").c_str()))||std::rename((dest+".retrou-new").c_str(),dest.c_str())){error="No se pudo reemplazar aplicacion; se restaurara el respaldo";std::string recovery;recover(root,recovery);return false;}}
    journal.set("state","committed");if(!journal.save(journalPath(root),&error))return false;
    if(!recover(root,error))return false;
    RomSettings versions;auto versionPath=root+"/retrou/config/installed-versions.conf";versions.load(versionPath);
    for(const auto &t:targets)versions.set(apps()[t.app].id,r.version);
    if(!versions.save(versionPath,&error))return false;
    log(root,"instalada version="+r.version+" apps="+std::to_string(targets.size()));return true;
}

bool installFile(const std::string &root,const std::string &source,int app,bool wuhb,
                 const std::string &sha256,const std::string &version,Progress progress,std::string &error){
    if(app<0||size_t(app)>=apps().size()){error="Aplicacion invalida";return false;}
    if(!recover(root,error))return false;
    if(!digestValid(sha256)||hashFile(source)!=sha256){error="La descarga no coincide con SHA-256";return false;}
    const auto &a=apps()[app];
    const std::string relative=std::string("wiiu/apps/")+a.folder+"/"+a.folder+(wuhb?".wuhb":".rpx");
    if(!allowed(relative)){error="Ruta no autorizada";return false;}
    const std::string dest=root+"/"+relative;
    if(exists(dest+".retrou-old")){error="Hay un respaldo pendiente de revisar";return false;}
    const std::string staged=dest+".retrou-new";
    struct stat info{};if(stat(source.c_str(),&info)!=0){error="No se pudo leer la descarga";return false;}
    const uint64_t total=static_cast<uint64_t>(info.st_size);
    std::ifstream input(source,std::ios::binary);if(!input){error="No se pudo abrir la descarga";return false;}
    if(!makeDataDirectory(dest.substr(0,dest.find_last_of('/')))){error="No se pudo crear la carpeta de la aplicacion";return false;}
    {
        std::ofstream output(staged,std::ios::binary|std::ios::trunc);if(!output){error="No se pudo escribir en la SD";return false;}
        std::array<char,65536> buffer{};uint64_t written=0;bool cancelled=false;
        while(input){input.read(buffer.data(),buffer.size());const auto n=input.gcount();
            if(n>0){output.write(buffer.data(),n);if(!output){error="No se pudo escribir en la SD";break;}written+=static_cast<uint64_t>(n);
                if(progress&&!progress(written,total)){error="Operacion cancelada";cancelled=true;break;}}}
        output.close();if(cancelled||!output||written!=total){if(error.empty())error="No se pudo escribir en la SD";std::remove(staged.c_str());return false;}
    }
    if(hashFile(staged)!=sha256){std::remove(staged.c_str());error="La copia en la SD no coincide con SHA-256";return false;}
    RomSettings journal;journal.set("state","prepared");journal.set("count","1");
    journal.set("0.path",relative);journal.set("0.original",exists(dest)?"1":"0");journal.set("0.sha256",sha256);
    if(!journal.save(journalPath(root),&error)){std::remove(staged.c_str());return false;}
    journal.set("state","committing");if(!journal.save(journalPath(root),&error)){std::string recovery;recover(root,recovery);return false;}
    if((exists(dest)&&std::rename(dest.c_str(),(dest+".retrou-old").c_str()))||std::rename(staged.c_str(),dest.c_str())){
        error="No se pudo reemplazar aplicacion; se restaurara el respaldo";std::string recovery;recover(root,recovery);return false;}
    journal.set("state","committed");if(!journal.save(journalPath(root),&error)){std::string recovery;recover(root,recovery);return false;}
    if(!recover(root,error))return false;
    RomSettings versions;const std::string versionPath=root+"/retrou/config/installed-versions.conf";versions.load(versionPath);
    versions.set(a.id,version);if(!versions.save(versionPath,&error))return false;
    log(root,"instalada aplicacion="+std::string(a.id)+(wuhb?" wuhb":" rpx")+" version="+version);return true;
}

Service::Service(std::string root,std::string app,Download transport):root_(std::move(root)),app_(std::move(app)),transport_(std::move(transport)){}
Service::~Service(){stop();}
void Service::stop(){cancel_=true;if(worker_.joinable())worker_.join();}
void Service::set(State s,std::string message){std::lock_guard<std::mutex> lock(mutex_);status_.state=s;status_.message=std::move(message);}
Status Service::status()const{std::lock_guard<std::mutex> lock(mutex_);return status_;}
void Service::dismiss(){auto s=status().state;if(s!=State::Checking&&s!=State::Downloading&&s!=State::Installing)set(State::Idle,"");}
bool Service::fetchRelease(Release &r,std::string &error){
    if(!recover(root_,error))return false;
    auto dir=root_+"/retrou/updates";if(!makeDataDirectory(dir)){error="No se pudo crear carpeta de actualizaciones";return false;}
    auto path=dir+"/latest.json.part";
    bool ok=transport_("https://api.github.com/repos/xoloDev-games/RetroU/releases/latest",path,1024*1024,[&](uint64_t,uint64_t){return !cancel_;},error);
    if(ok)ok=parseRelease(readText(path),r,error);std::remove(path.c_str());return ok;
}
void Service::check(){auto s=status().state;if(s==State::Checking||s==State::Downloading||s==State::Installing)return;if(worker_.joinable())worker_.join();cancel_=false;set(State::Checking,"Buscando actualizaciones...");
    worker_=std::thread([this]{try{Release r;std::string error;if(!fetchRelease(r,error)){log(root_,"comprobacion_fallida "+error);set(State::Failed,error);return;}
        RomSettings versions;versions.load(root_+"/retrou/config/installed-versions.conf");auto local=versions.get(app_,buildVersion);if(newer(buildVersion,local))local=buildVersion;
        {std::lock_guard<std::mutex> lock(mutex_);status_.release=r;}
        set(newer(r.version,local)?State::Available:State::Current,newer(r.version,local)?"Nueva version disponible":"Ya tienes la version mas reciente");
    }catch(const std::exception &e){set(State::Failed,e.what());}});
}
void Service::apply(int newApp){auto s=status().state;if(s==State::Checking||s==State::Downloading||s==State::Installing)return;if(worker_.joinable())worker_.join();cancel_=false;set(State::Downloading,"Preparando descarga...");
    worker_=std::thread([this,newApp]{std::string archive=root_+"/retrou/updates/release.zip.part";try{
        Release r;std::string error;if(!fetchRelease(r,error)){set(State::Failed,error);return;}
        if(newApp<0&&newer(buildVersion,r.version)){set(State::Failed,"Se rechazo una version anterior");return;}
        // UPDATE-SELF-1: la app en ejecucion no puede reemplazar su propio
        // archivo (Aroma lo tiene en uso). Se omite y se actualiza el resto;
        // para actualizarla hay que lanzar el actualizador desde otra app.
        int running=-1;for(size_t i=0;i<apps().size();++i)if(app_==apps()[i].id)running=int(i);
        auto targets=installedApps(root_);bool skippedRunning=false;
        if(newApp>=0){if(size_t(newApp)>=apps().size()){set(State::Failed,"Aplicacion invalida");return;}if(newApp==running){set(State::Failed,"La aplicacion en uso no se puede reemplazar desde si misma; actualizala desde otra app");return;}targets={{newApp,true,false}};}
        else {const size_t before=targets.size();targets.erase(std::remove_if(targets.begin(),targets.end(),[&](const Installed &t){return t.app==running;}),targets.end());skippedRunning=targets.size()!=before;if(skippedRunning)log(root_,"app_en_uso_omitida="+app_);}
        if(targets.empty()){set(State::Failed,skippedRunning?"Solo esta la aplicacion en uso; actualizala desde otra app":"No se encontraron apps en wiiu/apps; conserva las rutas de instalacion oficiales");return;}
        {std::lock_guard<std::mutex> lock(mutex_);status_.release=r;status_.done=0;status_.total=r.bytes;status_.message="Descargando "+r.version;}
        bool ok=transport_(r.url,archive,r.bytes,[&](uint64_t done,uint64_t total){std::lock_guard<std::mutex> lock(mutex_);status_.done=done;status_.total=total?total:r.bytes;return !cancel_;},error);
        if(ok){set(State::Installing,"Verificando e instalando...");ok=install(root_,archive,r,targets,[&](uint64_t done,uint64_t total){std::lock_guard<std::mutex> lock(mutex_);status_.done=done;status_.total=total;status_.message="Instalando archivo "+std::to_string(done+1)+" de "+std::to_string(total)+"...";return !cancel_;},error);}
        std::remove(archive.c_str());if(!ok){log(root_,"instalacion_fallida "+error);set(State::Failed,error);return;}
        set(State::Complete,newApp>=0?"Aplicacion instalada. Disponible al volver al menu Wii U.":skippedRunning?"Actualizacion completa. La app en uso no se actualizo: hazlo desde otra app.":"Actualizacion completa. Cierra y vuelve a abrir RetroU.");
    }catch(const std::exception &e){std::remove(archive.c_str());set(State::Failed,e.what());}});
}
void Service::applyApps(const std::vector<AppRequest> &selection){auto s=status().state;if(s==State::Checking||s==State::Downloading||s==State::Installing)return;if(worker_.joinable())worker_.join();cancel_=false;set(State::Downloading,"Preparando descarga...");
    worker_=std::thread([this,selection]{std::string error;try{
        Release r;if(!fetchRelease(r,error)){log(root_,"comprobacion_fallida "+error);set(State::Failed,error);return;}
        struct Item{int app;bool wuhb;const Asset *asset;};
        std::vector<Item> items;uint64_t total=0;int running=-1;bool skippedRunning=false;
        for(size_t i=0;i<apps().size();++i)if(app_==apps()[i].id)running=int(i);
        for(const auto &req:selection){if(req.app<0||size_t(req.app)>=apps().size()||r.apps.size()!=apps().size()){set(State::Failed,"Aplicacion invalida");return;}
            if(req.app==running){skippedRunning=true;continue;} // UPDATE-SELF-1
            const auto &app=r.apps[req.app];
            if(req.wuhb){if(!app.wuhb.present){set(State::Failed,std::string("El release no publica ")+apps()[req.app].folder+".wuhb");return;}items.push_back({req.app,true,&app.wuhb});total+=app.wuhb.bytes;}
            if(req.rpx){if(!app.rpx.present){set(State::Failed,std::string("El release no publica ")+apps()[req.app].folder+".rpx");return;}items.push_back({req.app,false,&app.rpx});total+=app.rpx.bytes;}
        }
        if(skippedRunning)log(root_,"app_en_uso_omitida="+app_);
        if(items.empty()){set(State::Failed,skippedRunning?"La aplicacion en uso no se puede actualizar desde si misma; hazlo desde otra app":"No hay aplicaciones seleccionadas");return;}
        if(newer(buildVersion,r.version)){set(State::Failed,"Se rechazo una version anterior");return;}
        {std::lock_guard<std::mutex> lock(mutex_);status_.release=r;status_.done=0;status_.total=total;}
        const std::string dir=root_+"/retrou/updates";if(!makeDataDirectory(dir)){set(State::Failed,"No se pudo crear carpeta de actualizaciones");return;}
        uint64_t base=0;size_t index=0;
        for(const auto &item:items){++index;const auto &asset=*item.asset;const std::string name=asset.name;const std::string path=dir+"/"+name+".part";
            if(cancel_){error="Operacion cancelada";std::remove(path.c_str());log(root_,"instalacion_fallida "+error);set(State::Failed,error);return;}
            set(State::Downloading,"Descargando "+name+" ("+std::to_string(index)+"/"+std::to_string(items.size())+")...");
            bool ok=transport_(asset.url,path,asset.bytes,[&](uint64_t done,uint64_t){std::lock_guard<std::mutex> lock(mutex_);status_.done=base+done;status_.total=total;return !cancel_;},error);
            if(ok){set(State::Installing,"Instalando "+name+" ("+std::to_string(index)+"/"+std::to_string(items.size())+")...");ok=installFile(root_,path,item.app,item.wuhb,asset.sha256,r.version,[&](uint64_t,uint64_t){return !cancel_;},error);}
            std::remove(path.c_str());if(!ok){log(root_,"instalacion_fallida "+error);set(State::Failed,error);return;}
            base+=asset.bytes;{std::lock_guard<std::mutex> lock(mutex_);status_.done=base;status_.total=total;}
        }
        set(State::Complete,skippedRunning?"Aplicaciones instaladas. La app en uso no se actualizo: hazlo desde otra app.":"Aplicaciones instaladas. Cierra y vuelve a abrir RetroU.");
    }catch(const std::exception &e){set(State::Failed,e.what());}});
}
}
