#pragma once
#include <libretro.h>
#include <string>

extern "C" {
decltype(retro_api_version) atari2600_retro_api_version;
decltype(retro_init) atari2600_retro_init;
decltype(retro_set_controller_port_device) atari2600_retro_set_controller_port_device;
decltype(retro_deinit) atari2600_retro_deinit;
decltype(retro_set_environment) atari2600_retro_set_environment;
decltype(retro_set_video_refresh) atari2600_retro_set_video_refresh;
decltype(retro_set_audio_sample) atari2600_retro_set_audio_sample;
decltype(retro_set_audio_sample_batch) atari2600_retro_set_audio_sample_batch;
decltype(retro_set_input_poll) atari2600_retro_set_input_poll;
decltype(retro_set_input_state) atari2600_retro_set_input_state;
decltype(retro_get_system_info) atari2600_retro_get_system_info;
decltype(retro_get_system_av_info) atari2600_retro_get_system_av_info;
decltype(retro_load_game) atari2600_retro_load_game;
decltype(retro_load_game_special) atari2600_retro_load_game_special;
decltype(retro_unload_game) atari2600_retro_unload_game;
decltype(retro_run) atari2600_retro_run;
decltype(retro_reset) atari2600_retro_reset;
decltype(retro_serialize_size) atari2600_retro_serialize_size;
decltype(retro_serialize) atari2600_retro_serialize;
decltype(retro_unserialize) atari2600_retro_unserialize;
decltype(retro_get_memory_data) atari2600_retro_get_memory_data;
decltype(retro_get_memory_size) atari2600_retro_get_memory_size;
decltype(retro_cheat_reset) atari2600_retro_cheat_reset;
decltype(retro_cheat_set) atari2600_retro_cheat_set;
decltype(retro_api_version) atari5200_retro_api_version;
decltype(retro_init) atari5200_retro_init;
decltype(retro_set_controller_port_device) atari5200_retro_set_controller_port_device;
decltype(retro_deinit) atari5200_retro_deinit;
decltype(retro_set_environment) atari5200_retro_set_environment;
decltype(retro_set_video_refresh) atari5200_retro_set_video_refresh;
decltype(retro_set_audio_sample) atari5200_retro_set_audio_sample;
decltype(retro_set_audio_sample_batch) atari5200_retro_set_audio_sample_batch;
decltype(retro_set_input_poll) atari5200_retro_set_input_poll;
decltype(retro_set_input_state) atari5200_retro_set_input_state;
decltype(retro_get_system_info) atari5200_retro_get_system_info;
decltype(retro_get_system_av_info) atari5200_retro_get_system_av_info;
decltype(retro_load_game) atari5200_retro_load_game;
decltype(retro_load_game_special) atari5200_retro_load_game_special;
decltype(retro_unload_game) atari5200_retro_unload_game;
decltype(retro_run) atari5200_retro_run;
decltype(retro_reset) atari5200_retro_reset;
decltype(retro_serialize_size) atari5200_retro_serialize_size;
decltype(retro_serialize) atari5200_retro_serialize;
decltype(retro_unserialize) atari5200_retro_unserialize;
decltype(retro_get_memory_data) atari5200_retro_get_memory_data;
decltype(retro_get_memory_size) atari5200_retro_get_memory_size;
decltype(retro_cheat_reset) atari5200_retro_cheat_reset;
decltype(retro_cheat_set) atari5200_retro_cheat_set;
decltype(retro_api_version) atari7800_retro_api_version;
decltype(retro_init) atari7800_retro_init;
decltype(retro_set_controller_port_device) atari7800_retro_set_controller_port_device;
decltype(retro_deinit) atari7800_retro_deinit;
decltype(retro_set_environment) atari7800_retro_set_environment;
decltype(retro_set_video_refresh) atari7800_retro_set_video_refresh;
decltype(retro_set_audio_sample) atari7800_retro_set_audio_sample;
decltype(retro_set_audio_sample_batch) atari7800_retro_set_audio_sample_batch;
decltype(retro_set_input_poll) atari7800_retro_set_input_poll;
decltype(retro_set_input_state) atari7800_retro_set_input_state;
decltype(retro_get_system_info) atari7800_retro_get_system_info;
decltype(retro_get_system_av_info) atari7800_retro_get_system_av_info;
decltype(retro_load_game) atari7800_retro_load_game;
decltype(retro_load_game_special) atari7800_retro_load_game_special;
decltype(retro_unload_game) atari7800_retro_unload_game;
decltype(retro_run) atari7800_retro_run;
decltype(retro_reset) atari7800_retro_reset;
decltype(retro_serialize_size) atari7800_retro_serialize_size;
decltype(retro_serialize) atari7800_retro_serialize;
decltype(retro_unserialize) atari7800_retro_unserialize;
decltype(retro_get_memory_data) atari7800_retro_get_memory_data;
decltype(retro_get_memory_size) atari7800_retro_get_memory_size;
decltype(retro_cheat_reset) atari7800_retro_cheat_reset;
decltype(retro_cheat_set) atari7800_retro_cheat_set;
}
namespace retrou {
struct AtariCoreApi {
    decltype(&retro_set_controller_port_device) set_controller_port_device;
    decltype(&retro_api_version) api_version;
    decltype(&retro_init) init;
    decltype(&retro_deinit) deinit;
    decltype(&retro_set_environment) set_environment;
    decltype(&retro_set_video_refresh) set_video_refresh;
    decltype(&retro_set_audio_sample) set_audio_sample;
    decltype(&retro_set_audio_sample_batch) set_audio_sample_batch;
    decltype(&retro_set_input_poll) set_input_poll;
    decltype(&retro_set_input_state) set_input_state;
    decltype(&retro_get_system_info) get_system_info;
    decltype(&retro_get_system_av_info) get_system_av_info;
    decltype(&retro_load_game) load_game;
    decltype(&retro_load_game_special) load_game_special;
    decltype(&retro_unload_game) unload_game;
    decltype(&retro_run) run;
    decltype(&retro_reset) reset;
    decltype(&retro_serialize_size) serialize_size;
    decltype(&retro_serialize) serialize;
    decltype(&retro_unserialize) unserialize;
    decltype(&retro_get_memory_data) get_memory_data;
    decltype(&retro_get_memory_size) get_memory_size;
    decltype(&retro_cheat_reset) cheat_reset;
    decltype(&retro_cheat_set) cheat_set;
};
inline const AtariCoreApi *atariCoreApi(const std::string &system) {
    static const AtariCoreApi atari2600 = {atari2600_retro_set_controller_port_device,atari2600_retro_api_version,atari2600_retro_init,atari2600_retro_deinit,atari2600_retro_set_environment,atari2600_retro_set_video_refresh,atari2600_retro_set_audio_sample,atari2600_retro_set_audio_sample_batch,atari2600_retro_set_input_poll,atari2600_retro_set_input_state,atari2600_retro_get_system_info,atari2600_retro_get_system_av_info,atari2600_retro_load_game,atari2600_retro_load_game_special,atari2600_retro_unload_game,atari2600_retro_run,atari2600_retro_reset,atari2600_retro_serialize_size,atari2600_retro_serialize,atari2600_retro_unserialize,atari2600_retro_get_memory_data,atari2600_retro_get_memory_size,atari2600_retro_cheat_reset,atari2600_retro_cheat_set};
    static const AtariCoreApi atari5200 = {atari5200_retro_set_controller_port_device,atari5200_retro_api_version,atari5200_retro_init,atari5200_retro_deinit,atari5200_retro_set_environment,atari5200_retro_set_video_refresh,atari5200_retro_set_audio_sample,atari5200_retro_set_audio_sample_batch,atari5200_retro_set_input_poll,atari5200_retro_set_input_state,atari5200_retro_get_system_info,atari5200_retro_get_system_av_info,atari5200_retro_load_game,atari5200_retro_load_game_special,atari5200_retro_unload_game,atari5200_retro_run,atari5200_retro_reset,atari5200_retro_serialize_size,atari5200_retro_serialize,atari5200_retro_unserialize,atari5200_retro_get_memory_data,atari5200_retro_get_memory_size,atari5200_retro_cheat_reset,atari5200_retro_cheat_set};
    static const AtariCoreApi atari7800 = {atari7800_retro_set_controller_port_device,atari7800_retro_api_version,atari7800_retro_init,atari7800_retro_deinit,atari7800_retro_set_environment,atari7800_retro_set_video_refresh,atari7800_retro_set_audio_sample,atari7800_retro_set_audio_sample_batch,atari7800_retro_set_input_poll,atari7800_retro_set_input_state,atari7800_retro_get_system_info,atari7800_retro_get_system_av_info,atari7800_retro_load_game,atari7800_retro_load_game_special,atari7800_retro_unload_game,atari7800_retro_run,atari7800_retro_reset,atari7800_retro_serialize_size,atari7800_retro_serialize,atari7800_retro_unserialize,atari7800_retro_get_memory_data,atari7800_retro_get_memory_size,atari7800_retro_cheat_reset,atari7800_retro_cheat_set};
    return system == "atari2600" ? &atari2600 : system == "atari5200" ? &atari5200 : system == "atari7800" ? &atari7800 : nullptr;
}
}
