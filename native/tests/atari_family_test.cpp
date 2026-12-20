#include "atari_family.hpp"
#include "atari_controls.hpp"
#include <cassert>
#include <iostream>
int main() {
    using namespace retrou;
    assert(isAtariSystem("atari5200") && !isAtariSystem("atari800"));
    assert(std::string(atariEngine("atari2600")) == "stella2014");
    assert(std::string(atariEngine("atari5200")) == "a5200");
    assert(std::string(atariEngine("atari7800")) == "prosystem");
    assert(atariDataNamespace("atari2600") == "atari2600");
    assert(atariDataNamespace("atari5200") == "atari5200/a5200");
    assert(atariDataNamespace("atari7800") == "atari7800/prosystem");
    assert(atariDataNamespace("unknown").empty());
    uint8_t header[128] = {};
    assert(atariContentHeader("raw.A52","atari5200",header,128,8192));
    assert(!atariContentHeader("short.bin","atari5200",header,128,17));
    assert(!atariContentHeader("game.a78","atari7800",header,128,8192));
    std::memcpy(header+1,"ATARI7800",9); header[51]=16; // 4096 payload bytes
    assert(atariContentHeader("game.A78","atari7800",header,128,4224));
    assert(!atariContentHeader("game.bin","atari5200",header,128,4224));
    assert(!atariContentHeader("game.bin","atari2600",header,128,4224));
    assert(!atariContentHeader("short.a78","atari7800",header,64,4224));
    assert(!atariContentHeader("short.a78","atari7800",header,128,4096));
    assert(!atariExtension("cart.car","atari5200") && !atariExtension("bios.rom","atari5200"));
    assert(!atariExtension("cart.zip","atari7800"));
    for (const auto *sys : {"atari5200","atari7800"}) {
        std::string state=atariStateTag(sys)+"payload"; size_t offset=0;
        assert(atariStatePayload(sys,reinterpret_cast<const uint8_t*>(state.data()),state.size(),offset));
        assert(state.substr(offset)=="payload");
        assert(!atariStatePayload(sys==std::string("atari5200")?"atari7800":"atari5200",reinterpret_cast<const uint8_t*>(state.data()),state.size(),offset));
        assert(!atariStatePayload("atari2600",reinterpret_cast<const uint8_t*>(state.data()),state.size(),offset));
        assert(!atariStatePayload(sys,reinterpret_cast<const uint8_t*>(state.data()),10,offset));
    }
    size_t offset=99; const uint8_t legacy[]={1,2,3,4};
    assert(atariStatePayload("atari2600",legacy,4,offset) && offset==0);
    assert(!atariStatePayload("atari5200",legacy,4,offset));
    assert(std::string(atariActionToken(8,"atari5200"))=="Fire1");
    assert(std::string(atariActionToken(9,"atari7800"))=="Reset");
    std::cout << "OK: Atari engine routing, raw/header formats, isolated namespaces and cross-engine state rejection\n";
}
