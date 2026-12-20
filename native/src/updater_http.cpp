#include "updater.hpp"
#include "update_ca_bundle.hpp"
#include <curl/curl.h>
#include <cstdio>
#include <limits>

namespace retrou::update {
namespace {
struct Transfer { FILE *file; uint64_t limit, written=0; Progress progress; };
size_t write(void *data,size_t size,size_t count,void *opaque){
    auto &t=*static_cast<Transfer*>(opaque);
    if(size&&count>std::numeric_limits<size_t>::max()/size)return 0;
    const size_t bytes=size*count;
    if(t.written>t.limit||bytes>t.limit-t.written)return 0;
    const auto wrote=std::fwrite(data,1,bytes,t.file);t.written+=wrote;return wrote;
}
int progress(void *opaque,curl_off_t total,curl_off_t now,curl_off_t,curl_off_t){
    auto &t=*static_cast<Transfer*>(opaque);return t.progress&&!t.progress(now>0?uint64_t(now):0,total>0?uint64_t(total):0)?1:0;
}
}
bool download(const std::string &url,const std::string &path,uint64_t limit,Progress callback,std::string &error){
    // Do not reuse the legacy thumbnail client's permissive TLS policy for executables.
    static const CURLcode runtime=curl_global_init(CURL_GLOBAL_DEFAULT);
    if(runtime!=CURLE_OK){error="No se pudo iniciar HTTPS";return false;}
    FILE *f=std::fopen(path.c_str(),"wb");if(!f){error="No se pudo escribir descarga";return false;}
    auto *curl=curl_easy_init();if(!curl){std::fclose(f);std::remove(path.c_str());error="No se pudo iniciar descarga";return false;}
    Transfer t{f,limit,0,std::move(callback)};
    curl_blob ca{const_cast<char*>(kUpdateCaBundle),sizeof(kUpdateCaBundle)-1,CURL_BLOB_NOCOPY};
    auto result=curl_easy_setopt(curl,CURLOPT_CAINFO_BLOB,&ca);
    curl_easy_setopt(curl,CURLOPT_URL,url.c_str());
    curl_easy_setopt(curl,CURLOPT_USERAGENT,("RetroU-Updater/"+std::string(buildVersion)).c_str());
    curl_easy_setopt(curl,CURLOPT_PROTOCOLS_STR,"https");
    curl_easy_setopt(curl,CURLOPT_REDIR_PROTOCOLS_STR,"https");
    curl_easy_setopt(curl,CURLOPT_FOLLOWLOCATION,1L);
    curl_easy_setopt(curl,CURLOPT_MAXREDIRS,5L);
    curl_easy_setopt(curl,CURLOPT_SSL_VERIFYPEER,1L);
    curl_easy_setopt(curl,CURLOPT_SSL_VERIFYHOST,2L);
    curl_easy_setopt(curl,CURLOPT_FAILONERROR,1L);
    curl_easy_setopt(curl,CURLOPT_CONNECTTIMEOUT,10L);
    // Sin limite de tiempo total: un ZIP de ~140 MiB por el Wi-Fi de Wii U
    // puede superar los 15 minutos. Solo se corta si la velocidad sostenida
    // es casi nula (30 s por debajo de 1 KiB/s).
    curl_easy_setopt(curl,CURLOPT_TIMEOUT,0L);
    curl_easy_setopt(curl,CURLOPT_LOW_SPEED_LIMIT,1024L);
    curl_easy_setopt(curl,CURLOPT_LOW_SPEED_TIME,30L);
    curl_easy_setopt(curl,CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(curl,CURLOPT_WRITEFUNCTION,write);
    curl_easy_setopt(curl,CURLOPT_WRITEDATA,&t);
    curl_easy_setopt(curl,CURLOPT_NOPROGRESS,0L);
    curl_easy_setopt(curl,CURLOPT_XFERINFOFUNCTION,progress);
    curl_easy_setopt(curl,CURLOPT_XFERINFODATA,&t);
    if(result==CURLE_OK)result=curl_easy_perform(curl);
    long http=0;curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&http);
    bool ok=result==CURLE_OK&&http==200;
    if(!ok)error=std::string(curl_easy_strerror(result))+" HTTP="+std::to_string(http);
    curl_easy_cleanup(curl);if(std::fclose(f)){ok=false;error="No se pudo completar descarga en SD";}
    if(!ok)std::remove(path.c_str());return ok;
}
}
