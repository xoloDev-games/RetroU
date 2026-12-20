#include "retrou_assets.hpp"
#include <curl/curl.h>
#include <algorithm>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace retrou::assets;
int main(int argc, char **argv) {
    assert(argc == 2); const std::string root = argv[1];
    auto prepare = [&](const std::string &name) {
        const auto path = root + "/" + name;
        std::filesystem::create_directories(path + "/retrou"); return path;
    };
    const auto online = prepare("online");
    std::string boundedError;
    const std::string bounded = online + "/bounded.download";
    assert(!downloadToFile("https://fixture/large", bounded, &boundedError, nullptr, 4));
    assert(!std::filesystem::exists(bounded) && !boundedError.empty());
    std::atomic<int> progress{0}, failed{0};
    std::map<std::string, std::string> metadata = {
        {"Sonic The Hedgehog - Pocket Adventure (World)", "1999"},
        {"Ambiguous (USA)", "1998"}, {"Ambiguous (Europe)", "1999"},
        {"Metal Slug 2", "1998"}};
    addMetadataAliases({"Sonic the Hedgehog: Pocket Adventure (World)",
        "Ambiguous (World)", "Metal Slug"}, metadata);
    assert(metadata.at("Sonic the Hedgehog: Pocket Adventure (World)") == "1999");
    assert(!metadata.count("Ambiguous (World)") && !metadata.count("Metal Slug"));
    assert(metadata.at("Ambiguous (USA)") == "1998");
    for (const char *system : {"msx", "gba", "snes", "n64", "atari2600", "atari5200", "atari7800"}) {
        fakecurl::requests.clear(); progress = 0; failed = 0;
        assert(downloadAll(online, system, {"Test (USA)"}, true, true, true, &progress, &failed) == 1);
        assert(progress == 2 && failed == 0);
        if (std::string(system) == "atari2600")
            assert(std::any_of(fakecurl::requests.begin(), fakecurl::requests.end(), [](const std::string &url) {
                return url.find("Atari%20-%202600") != std::string::npos;
            }));
        assert(std::count_if(fakecurl::requests.begin(), fakecurl::requests.end(), [](const std::string &s) {
            return s.find("api.github.com") != std::string::npos; }) == 1);
        assert(std::none_of(fakecurl::requests.begin(), fakecurl::requests.end(), [](const std::string &s) {
            return s.find("thumbnails.libretro.com") != std::string::npos; }));
    }
    fakecurl::requests.clear(); progress=0;failed=0;
    assert(downloadAll(prepare("atari-mixed"),"atari2600",{"Test (USA)","atari5200|Test (USA)","atari7800|Test (USA)"},true,true,true,&progress,&failed)==3);
    assert(progress==6 && failed==0);
    for(const char *repo:{"Atari_-_2600","Atari_-_5200","Atari_-_7800"})
        assert(std::any_of(fakecurl::requests.begin(),fakecurl::requests.end(),[&](const std::string &url){return url.find(repo)!=std::string::npos;}));
    for (const char *system : {"fb-neogeo", "fb-neocd", "fb-pocket", "fb-pocketcolor",
                              "fb-cps1", "fb-cps2", "fb-cps3"}) {
        fakecurl::requests.clear(); progress = 0; failed = 0;
        assert(downloadAll(online, system, {"Test (USA)"}, true, true, true, &progress, &failed) == 1);
        assert(progress == 2 && failed == 0);
        assert(std::count_if(fakecurl::requests.begin(), fakecurl::requests.end(), [](const std::string &s) {
            return s.find("git/trees/master%3A") != std::string::npos; }) == 2);
        assert(std::none_of(fakecurl::requests.begin(), fakecurl::requests.end(), [](const std::string &s) {
            return s.find("thumbnails.libretro.com") != std::string::npos ||
                s.find("metadat/developer/FBNeo") != std::string::npos ||
                s.find("metadat/releaseyear/SNK%20-%20Neo%20Geo.") != std::string::npos; }));
        const std::string expectedRepo = std::string(system).find("cps") != std::string::npos ?
            "FBNeo_-_Arcade_Games" : std::string(system) == "fb-neogeo" ? "SNK_-_Neo_Geo" :
            std::string(system) == "fb-neocd" ? "SNK_-_Neo_Geo_CD" :
            std::string(system) == "fb-pocket" ? "SNK_-_Neo_Geo_Pocket" : "SNK_-_Neo_Geo_Pocket_Color";
        assert(std::any_of(fakecurl::requests.begin(), fakecurl::requests.end(), [&](const std::string &s) {
            return s.find(expectedRepo + "/master/Named_Boxarts/Test%20%28USA%29.png") != std::string::npos; }));
        if (std::string(system) == "fb-neocd")
            assert(std::none_of(fakecurl::requests.begin(), fakecurl::requests.end(), [](const std::string &s) {
                return s.find("metadat/") != std::string::npos; }));
    }
    // CPS families share one source: do not repeat index/metadata per group.
    fakecurl::requests.clear(); progress = 0; failed = 0;
    assert(downloadAll(online, "fbneo", {"cps1|Test (USA)", "cps2|Test (USA)",
        "cps3|Test (USA)"}, true, true, true, &progress, &failed) == 3);
    assert(progress == 6 && failed == 0);
    assert(std::count_if(fakecurl::requests.begin(), fakecurl::requests.end(), [](const std::string &s) {
        return s.find("api.github.com") != std::string::npos; }) == 2);
    assert(std::count_if(fakecurl::requests.begin(), fakecurl::requests.end(), [](const std::string &s) {
        return s.find("metadat/fbneo-split/") != std::string::npos; }) == 1);
    const auto yearPath = online + "/retrou/metadata/fbneo-releaseyear.dat";
    auto read = [](const std::string &path) { std::ifstream f(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f), {}); };
    const auto previousYear = read(yearPath);
    assert(previousYear.find("releaseyear \"1996\"") != std::string::npos);
    fakecurl::failMetadata = true;
    downloadAll(online, "fb-cps1", {}, false, false, false);
    assert(read(yearPath) == previousYear);
    fakecurl::failMetadata = false;
    // A failed forced replacement must retain the previous local image.
    fakecurl::failImage = true; progress = 0; failed = 0;
    assert(downloadAll(online, "msx", {"Test (USA)"}, true, false, true, &progress, &failed) == 0);
    assert(failed == 1);
    std::ifstream in(online + "/retrou/thumbnails/msx/Test (USA).png", std::ios::binary);
    const std::string intact((std::istreambuf_iterator<char>(in)), {}); assert(intact == fakecurl::png());
    progress = 0; failed = 0;
    assert(downloadAll(online, "fb-cps1", {"Test (USA)"}, true, false, true, &progress, &failed) == 0);
    assert(failed == 1 && read(online + "/retrou/thumbnails/fb-cps1/Test (USA).png") == fakecurl::png());
    for (bool truncated : {false, true}) {
        fakecurl::requests.clear(); fakecurl::offline = !truncated; fakecurl::truncated = truncated;
        progress = 0; failed = 0;
        assert(downloadAll(prepare(truncated ? "truncated" : "offline"), "msx",
            {"One", "Two", "Three"}, true, true, true, &progress, &failed) == 0);
        assert(progress == 6 && failed == 6);
        assert(std::none_of(fakecurl::requests.begin(), fakecurl::requests.end(), [](const std::string &s) {
            return s.find(".png") != std::string::npos; }));
    }
    fakecurl::truncated = false; fakecurl::offline = true;
    fakecurl::requests.clear(); progress = 0; failed = 0;
    assert(downloadAll(prepare("fbneo-offline"), "fb-cps2", {"One", "Two"},
        true, true, true, &progress, &failed) == 0);
    assert(progress == 4 && failed == 4);
    assert(std::none_of(fakecurl::requests.begin(), fakecurl::requests.end(), [](const std::string &s) {
        return s.find(".png") != std::string::npos; }));
    std::cout << "OK: official routing, FBNeo category indexes/shared sources, available metadata, preservation and unavailable-source request bound\n";
}
