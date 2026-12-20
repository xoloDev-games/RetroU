#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace retrou::bios {
struct Member { uint32_t size, crc; };
struct Definition {
    std::string id, label, file, url, sha256;
    size_t maxBytes;
    std::vector<Member> required;
    bool raw = false;
    std::string embedded; // Free machine configuration only; never original firmware.
};
struct Content { std::string platform, path; };
struct Result { unsigned checked = 0, installed = 0, failed = 0; bool cancelled = false; };
using Fetch = std::function<bool(const Definition &, const std::string &, std::string &, const std::atomic<bool> *)>;
using Status = std::function<void(const std::string &)>;
const std::vector<Definition> &fbneoCatalog();
const std::vector<Definition> &msxCatalog();
bool validArchive(const std::string &path, const Definition &definition, std::string &error);
std::string sha256File(const std::string &path, size_t maximum);
// Called on the shared download worker, never the UI thread. No ROM extraction.
Result ensure(const std::string &sdRoot, const std::vector<Content> &contents,
              const Fetch &fetch, const Status &status, std::atomic<int> &progress,
              std::atomic<int> &total, std::atomic<int> &failed,
              const std::atomic<bool> &cancel,
              const std::vector<Definition> &catalog = fbneoCatalog(), bool msx = false);
} // namespace retrou::bios
