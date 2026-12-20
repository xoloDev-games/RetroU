#include "rom_settings.hpp"
#include "core_options.hpp"
#include "msx_keyboard.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace retrou;
int main(int argc, char **argv)
{
    assert(argc == 2);
    const std::string root = argv[1]; assert(makeDataDirectory(root));
    const auto a = romOptionsPath(root, "fbneo", "roms/neogeo/game.zip");
    const auto b = romOptionsPath(root, "fbneo", "roms/pocket/game.zip");
    assert(a != b && a == romOptionsPath(root, "fbneo", "roms\\neogeo\\game.zip"));
    RomSettings settings, general, other;
    general.set("core.test", "base");
    settings.set("core.test", "exception"); settings.set("aspect", "2");
    settings.set("output", "2"); settings.set("audio_rate", "48000");
    assert(settings.save(a)); assert(other.load(a));
    assert(other.get("aspect") == "2" && other.get("output").empty());
    assert(other.coreValues(general)["test"] == "exception");
    other.reset(); general.set("core.test", "new");
    assert(other.coreValues(general)["test"] == "new");
    settings.set("aspect", "1"); assert(settings.save(a)); assert(other.load(a));
    assert(other.getInt("aspect", 0, 0, 2) == 1);
    assert(other.save(b)); settings.reset(); assert(settings.save(a));
    assert(other.load(b) && other.get("aspect") == "1");
    std::ofstream(a, std::ios::trunc) << "v1\n\"broken\"";
    assert(!settings.load(a) && settings.empty());
    settings.set("aspect", "9999999999999999999999999"); assert(settings.getInt("aspect", 2, 0, 2) == 2);
    const auto blocker = root + "/blocked"; { std::ofstream file(blocker); file << "keep"; }
    assert(!settings.save(blocker + "/config"));
    std::ifstream intact(blocker); std::string value; intact >> value; assert(value == "keep");
    const retro_variable variables[] = {{"test", "Test; a|b"}, {nullptr, nullptr}};
    CoreOptions options; options.define(variables); assert(std::string(options.get("test")) == "a");
    assert(!options.set("test", "bad")); assert(options.set("test", "b"));
    assert(options.takeUpdate() && !options.takeUpdate());
    options.setValues({{"test", "bad"}}); assert(std::string(options.get("test")) == "a");
    MsxKeyboard keyboard; std::array<bool, RETROK_LAST> keys{};
    keyboard.map(RETRO_DEVICE_ID_JOYPAD_X, RETROK_SPACE);
    keyboard.update(1u << RETRO_DEVICE_ID_JOYPAD_X, keys); assert(keys[RETROK_SPACE]);
    keyboard.update(0, keys); assert(!keys[RETROK_SPACE]);
    std::cout << "OK: identity, inheritance, persistence, recovery, options and keyboard\n";
}
