#pragma once
// Deterministic HTTP transport for native tests only; never linked on Wii U.
#include <cstdio>
#include <cstdarg>
#include <string>
#include <vector>
using CURLcode = int;
using curl_off_t = long long;
constexpr long CURL_GLOBAL_DEFAULT = 0;
constexpr int CURLE_OK = 0, CURLE_HTTP_RETURNED_ERROR = 22;
enum { CURLOPT_URL, CURLOPT_USERAGENT, CURLOPT_FOLLOWLOCATION, CURLOPT_FAILONERROR,
    CURLOPT_CONNECTTIMEOUT, CURLOPT_TIMEOUT, CURLOPT_NOSIGNAL, CURLOPT_SSL_VERIFYPEER,
    CURLOPT_SSL_VERIFYHOST, CURLOPT_WRITEFUNCTION, CURLOPT_WRITEDATA, CURLOPT_NOPROGRESS,
    CURLOPT_XFERINFOFUNCTION, CURLOPT_XFERINFODATA, CURLINFO_RESPONSE_CODE,
    // Updater additions: TLS pinning and hard HTTPS policy knobs (ignored by the fake).
    CURLOPT_PROTOCOLS_STR, CURLOPT_REDIR_PROTOCOLS_STR, CURLOPT_MAXREDIRS,
    CURLOPT_LOW_SPEED_LIMIT, CURLOPT_LOW_SPEED_TIME, CURLOPT_CAINFO_BLOB };
constexpr int CURL_BLOB_NOCOPY = 1;
struct curl_blob { char *data; size_t length; unsigned int flags; };
namespace fakecurl {
inline bool offline = false, failImage = false, truncated = false, failMetadata = false;
inline std::vector<std::string> requests;
inline std::string png() {
    unsigned char data[33] = {137,80,78,71,13,10,26,10,0,0,0,13,'I','H','D','R',0,0,0,1,0,0,0,1};
    return std::string(reinterpret_cast<char *>(data), sizeof(data));
}
}
struct CURL {
    std::string url; void *output = nullptr; long status = 200;
    size_t (*write)(void *, size_t, size_t, void *) = nullptr;
};
inline int curl_global_init(long) { return CURLE_OK; }
inline void curl_global_cleanup() {}
inline CURL *curl_easy_init() { return new CURL; }
inline void curl_easy_cleanup(CURL *curl) { delete curl; }
inline CURLcode curl_easy_setopt(CURL *curl, int option, ...) {
    va_list args; va_start(args, option);
    if (option == CURLOPT_URL) curl->url = va_arg(args, const char *);
    else if (option == CURLOPT_WRITEDATA) curl->output = va_arg(args, void *);
    else if (option == CURLOPT_WRITEFUNCTION) curl->write = va_arg(args, decltype(curl->write));
    va_end(args);
    return CURLE_OK;
}
inline CURLcode curl_easy_perform(CURL *curl) {
    fakecurl::requests.push_back(curl->url);
    std::string data;
    if (curl->url.find("api.github.com") != std::string::npos) {
        if (fakecurl::offline) { curl->status = 503; return CURLE_HTTP_RETURNED_ERROR; }
        const bool subtree = curl->url.find("master%3A") != std::string::npos;
        data = std::string("{\"truncated\": ") + (fakecurl::truncated ? "true" : "false") +
            (subtree ? ",\"tree\":[{\"path\":\"Test (USA).png\"}]}" :
             ",\"tree\":[{\"path\":\"Named_Boxarts/Test (USA).png\"},{\"path\":\"Named_Snaps/Test (USA).png\"}]}");
    } else if (curl->url.find("metadat/fbneo-split/") != std::string::npos) {
        if (fakecurl::failMetadata) { curl->status = 404; return CURLE_HTTP_RETURNED_ERROR; }
        data = "clrmamepro (\n name \"FBNeo - Arcade Games\"\n)\ngame (\n name \"Test (USA)\"\n releaseyear \"1996\"\n publisher \"Publisher\"\n)\n";
    } else if (curl->url.find(".png") != std::string::npos) {
        if (fakecurl::failImage) { curl->status = 404; return CURLE_HTTP_RETURNED_ERROR; }
        data = fakecurl::png();
    } else data = "fixture metadata\n";
    if (curl->write && curl->write(data.data(), 1, data.size(), curl->output) != data.size()) return 23;
    return CURLE_OK;
}
inline void curl_easy_getinfo(CURL *curl, int, long *status) { *status = curl->status; }
inline const char *curl_easy_strerror(CURLcode) { return "fixture HTTP failure"; }
