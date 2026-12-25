#pragma once

#include <SDL.h>
#include <libretro.h>

#include "rpl_loader.hpp"

#include <cstdint>
#include <array>
#include <string>
#include <vector>

#include "wpad_input.hpp"
#include "core_options.hpp"
#include "msx_keyboard.hpp"
#include "fbneo_content.hpp"
#include "audio_near_unity.hpp"
#include "stick_directions.hpp"
#include "frame_clock.hpp"
#include "netplay_buffer.hpp"
#include <deque>
#include <vpad/input.h>

namespace retrou {

// CTRL-3 (modelo RetroU64): cada acción del core (ids retro 0..11) apunta a UNA
// O VARIAS fuentes físicas (máscara del dispositivo). Una fuente puede estar
// en varias acciones (Y Add comparte); el editor reasigna al reemplazar.
// Las direcciones de los sticks L/R son fuentes pseudo (kStickSrc*), así que
// cada stick puede actuar como D-Pad en las direcciones que haya mapeadas.
struct CoreActionMap {
    static constexpr int kMaxActions = 18; // N64 adds C buttons and four stick directions.
    std::array<uint32_t, kMaxActions> sources{};
};

// Pseudo-masks for the stick directions. Same values for the VPAD and WPAD
// mask spaces; the real button masks of both stay below 0x01000000
// (VPAD tops out at 0x00040000 STICK_L, WPAD at 0x00020000).

class RplCore {
public:
    RplCore();
    ~RplCore();

    bool load(const std::string &path, SDL_Renderer *tv, SDL_Renderer *drc,
              std::string &error);
    void unload();
    bool loadGame(const std::string &rom_path, std::string &error);
    // Unloads only the running game (keeps the core initialized and audio open).
    // Used when returning to the library so we don't deinit/reinit the core.
    void unloadGame();
    bool loadSram();
    bool saveSram();
    bool copySram(std::vector<uint8_t> &out) const;
    bool copySramTo(uint8_t *out, size_t capacity, size_t *sizeOut) const;
    bool restoreSram(const std::vector<uint8_t> &data);
    bool saveState(const std::string &path);
    bool loadState(const std::string &path);
    void runFrame();
    void present(SDL_Renderer *renderer, int width, int height) const;
    // Frame access for a GX2 frontend: the core exposes the last rendered
    // frame so the renderer can upload it as a texture (see uploadFrame).
    bool hasFrame() const { return frame_data_ != nullptr && frame_width_ > 0; }
    const void *frameData() const { return frame_data_; }
    uint32_t frameWidth() const { return frame_width_; }
    uint32_t frameHeight() const { return frame_height_; }
    uint64_t frameSerial() const { return frame_serial_; }
    size_t framePitch() const { return frame_pitch_; }
    uint32_t pixelFormat() const { return pixel_format_; }
    void setSaveDirectory(const std::string &path) { save_directory_ = path; }
    const std::string &saveDirectory() const { return save_directory_; }
    void setSystemDirectory(const std::string &path) { system_directory_ = path; }
    void setContentSystem(const std::string &system) { content_system_ = system; }
    void setContentDriver(const std::string &driver) { content_driver_ = driver; }
    CoreOptions &coreOptions() { return core_options_; }
    const CoreOptions &coreOptions() const { return core_options_; }
    bool resetGame() { if (!game_loaded_ || !reset_) return false; reset_(); return true; }
    void cheatReset() { if (cheat_reset_) cheat_reset_(); }
    void cheatSet(unsigned index, bool enabled, const char *code) {
        if (cheat_set_) cheat_set_(index, enabled, code);
    }
    bool cheatsSupported() const { return cheat_set_ != nullptr; }
    unsigned diskCount() const { return disk_.get_num_images ? disk_.get_num_images() : 0; }
    unsigned diskIndex() const { return disk_.get_image_index ? disk_.get_image_index() : 0; }
    bool setDisk(unsigned index);
    void setKey(unsigned key, bool down) { if (key < keys_.size()) keys_[key] = down; }
    void releaseKeys() { keys_.fill(false); }
    void setKeyMapping(unsigned action, unsigned key) { msx_keyboard_.map(action, key); }
    void setRumbleSettings(const std::array<bool, 4> &) {}
    void pulseButton(unsigned id) { if (id < 16) pulse_buttons_ |= 1u << id; }
    void setPortDevices(const std::array<int, 4> &devices, const std::array<int, 4> &channels);
    const std::string &lastMessage() const { return last_message_; }
    struct InputAction { unsigned port, id; std::string description; };
    const std::vector<InputAction> &inputActions() const { return input_actions_; }
    void setController(SDL_GameController *controller) { controllers_[0] = controller; }
    void setControllers(SDL_GameController *first, SDL_GameController *second) {
        controllers_[0] = first;
        controllers_[1] = second;
    }
    void setControlProfile(int profile) { control_profile_ = profile; }
    void setControlMaps(const std::array<std::array<int, 8>, 2> &maps) { control_maps_[0] = maps[0]; control_maps_[1] = maps[1]; }
    void setWpadPorts(int first, int second) { wpad_ports_[0] = first; wpad_ports_[1] = second; }
    void setVpadEnabled(bool enabled) { vpad_enabled_ = enabled; }
    // Which core port (0/1) the GamePad feeds; -1 = GamePad not assigned.
    void setVpadPort(int port) { vpad_port_ = port; }
    // Action maps (CTRL-3, modelo RetroU64): acción -> máscaras físicas.
    void setVpadActionMap(const CoreActionMap &map) { vpad_map_ = map; }
    void setWpadActionMap(const CoreActionMap &map) { wpad_map_ = map; }
    void setInputEnabled(bool on) { input_enabled_ = on; }
    // NET-2: captura de entrada fisica una vez por frame y sustitucion por
    // entradas locales/remotas de la sesion de rollback. El host inyecta su
    // entrada local en el puerto 0; el guest en el puerto 1.
    void setNetplayActive(bool active) {
        if (active != netplay_active_) frame_clock_.reset();
        netplay_active_ = active;
        if (!active) {
            netplay_injected_ = false;
            netplay_sampling_ = false;
            netplay_repeating_ = false;
        }
    }
    void setNetplayHost(bool host) { netplay_host_ = host; }
    void setDebugStageHook(void (*hook)(unsigned)) { debug_stage_hook_ = hook; }
    netplay_input captureNetplayInput();
    int captureNetplayLocalPorts(uint16_t out[4]);
    void setNetplayInput(const netplay_input *local, const netplay_input *remote,
                         bool repeating);
    void setNetplaySlotButtons(const uint16_t buttons[6]);
    size_t netplaySerializeSize() const;
    bool netplaySerialize(void *data, size_t size);
    bool netplayUnserialize(const void *data, size_t size);
    uint32_t netplayStateHash() const;
    // The frontend reads VPAD once per frame; the core must reuse that
    // sample, because a second VPADRead in the same frame returns
    // NO_SAMPLES (the queue only refills between frames). The frontend
    // pushes it here right after its own read.
    void pushVpadSample(const VPADStatus &vpad, VPADReadError error) {
        vpad_sample_ = vpad;
        vpad_sample_error_ = error;
        ++vpad_sample_seq_;
    }
    // Same idea for the KPAD/WPAD controllers: the frontend polls once per
    // frame and pushes all four channels; the core reuses them.
    void pushWpadSamples(const std::array<WpadSnapshot, 4> &states) {
        wpad_samples_ = states;
        ++wpad_samples_seq_;
    }
    void setExternalAudioDevice(SDL_AudioDeviceID device, int rate) {
        external_audio_ = device;
        external_audio_rate_ = rate;
    }
    void setVideoOptions(int aspect, int scale, int filter) {
        video_aspect_ = aspect;
        video_scale_ = scale;
        video_filter_ = filter;
    }
    void setAudioOptions(int volume, int latency) {
        audio_volume_ = volume;
        audio_latency_ = latency;
    }
    void startAudio();
    void stopAudio();
    void setFrontendPaused(bool paused);
    // GBA-PERF-1: vuelca las metricas guardadas en RAM; solo con el juego pausado.
    void flushPerfLog() const;
    void noteFrontendFrame(double totalMs, double presentMs);

    bool loaded() const { return loaded_; }
    const std::string &name() const { return name_; }
    const std::string &libraryVersion() const { return library_version_; }

#ifdef RETROU_STATIC_CORE
    bool loadStaticCore(SDL_Renderer *tv, SDL_Renderer *drc, std::string &error);
#ifdef RETROU_ATARI_MULTI
    bool selectAtariCore(const std::string &system, std::string &error);
    const std::string &atariSystem() const { return atari_system_; }
#endif
#endif

private:
    using ApiVersionFn = unsigned (*)();
    using InitFn = void (*)();
    using DeinitFn = void (*)();
    using SetEnvironmentFn = void (*)(retro_environment_t);
    using SetVideoFn = void (*)(retro_video_refresh_t);
    using SetAudioFn = void (*)(retro_audio_sample_t);
    using SetAudioBatchFn = void (*)(retro_audio_sample_batch_t);
    using SetInputPollFn = void (*)(retro_input_poll_t);
    using SetInputStateFn = void (*)(retro_input_state_t);
    using GetSystemInfoFn = void (*)(retro_system_info *);
    using GetAvInfoFn = void (*)(retro_system_av_info *);
    using LoadGameFn = bool (*)(const retro_game_info *);
    using LoadSpecialFn = bool (*)(unsigned, const retro_game_info *, size_t);
    using UnloadGameFn = void (*)();
    using RunFn = void (*)();
    using ResetFn = void (*)();
    using SerializeSizeFn = size_t (*)();
    using SerializeFn = bool (*)(void *, size_t);
    using UnserializeFn = bool (*)(const void *, size_t);
    using GetMemoryDataFn = void *(*)(unsigned);
    using GetMemorySizeFn = size_t (*)(unsigned);
    using CheatResetFn = void (*)();
    using CheatSetFn = void (*)(unsigned, bool, const char *);
    SerializeSizeFn serialize_size_ = nullptr;
    SerializeFn serialize_ = nullptr;
    UnserializeFn unserialize_ = nullptr;
    GetMemoryDataFn get_memory_data_ = nullptr;
    GetMemorySizeFn get_memory_size_ = nullptr;
    CheatResetFn cheat_reset_ = nullptr;
    CheatSetFn cheat_set_ = nullptr;
    std::string sramPath() const;
    using SetControllerFn = void (*)(unsigned, unsigned);

    RplLoader loader_;
    SDL_Renderer *tv_ = nullptr;    SDL_Renderer *drc_ = nullptr;
    SDL_Texture *tv_texture_ = nullptr;
    SDL_Texture *drc_texture_ = nullptr;
    uint32_t pixel_format_ = RETRO_PIXEL_FORMAT_RGB565;
    unsigned texture_width_ = 0;
    unsigned texture_height_ = 0;
    const void *frame_data_ = nullptr;
    uint64_t frame_serial_ = 0;
    unsigned frame_width_ = 0;
    unsigned frame_height_ = 0;
    size_t frame_pitch_ = 0;
    bool game_loaded_ = false;
    bool initialized_ = false;
    bool loaded_ = false;
    bool static_test_ = false;
    std::string log_path_ = "/vol/external01/retrou/logs/legacy/retrou_rpl.log";
    std::string name_;
    std::string library_version_;
    std::string rom_path_;
    std::string system_directory_ = "/vol/external01/retrou/config/system";
    std::string content_system_, last_message_;
    std::string content_driver_, content_alias_, content_alias_bios_;
    bool loading_content_ = false;
    FbneoLoadDiagnostics load_diagnostics_;
    NearUnityAudio near_unity_audio_;
    unsigned perf_frames_ = 0;
    double perf_run_ms_ = 0, perf_max_ms_ = 0, perf_audio_wait_ms_ = 0;
    unsigned perf_audio_drops_ = 0;
    // GBA-PERF-1: coste del callback de audio dentro de retro_run.
    double perf_audio_cb_ms_ = 0, perf_audio_cb_max_ms_ = 0;
    double core_fps_ = 60;
    FrameClock frame_clock_;
    bool frontend_paused_ = true, render_enabled_ = true;
    unsigned audio_minimum_ms_ = 80;
    retro_audio_buffer_status_callback audio_buffer_status_{};
    mutable std::deque<std::string> runtime_log_;
    mutable unsigned runtime_log_dropped_ = 0;
    void flushRuntimeLog() const;
    // GBA-PERF-1: perf lines live in RAM and only reach the SD when the game
    // pauses or ends, so the measurement cannot cause the stutter it measures.
    mutable std::vector<std::string> perf_log_;
    unsigned perf_front_frames_ = 0;
    double perf_front_total_ = 0, perf_front_max_ = 0, perf_present_max_ = 0;
    CoreOptions core_options_;
    CoreOptions initial_core_options_;
#ifdef RETROU_ATARI_MULTI
    std::string atari_system_ = "atari2600";
#endif
    unsigned rotation_ = 0;
    std::vector<uint8_t> rotated_frame_;
    MsxKeyboard msx_keyboard_;
    std::map<std::string, unsigned> subsystems_;
    std::vector<InputAction> input_actions_;
    retro_disk_control_callback disk_{};
    retro_keyboard_event_t keyboard_event_ = nullptr;
    std::array<bool, RETROK_LAST> keys_{};
    unsigned pulse_buttons_ = 0;
    std::vector<uint8_t> content_data_;
    std::string save_directory_ = "/vol/external01/retrou/saves/default/save";

    SDL_AudioDeviceID audio_device_ = 0;
    int sample_rate_ = 44100;
    int audio_device_rate_ = 44100;
    int external_audio_rate_ = 0;
    double audio_resample_position_ = 0.0;
    std::vector<int16_t> audio_resample_buffer_;
    std::vector<float> audio_resample_kernel_;
    int audio_volume_ = 100;
    int audio_latency_ = 1;
    int video_aspect_ = 0;
    int video_scale_ = 0;
    int video_filter_ = 0;
    int wpad_ports_[4] = {-1, -1, -1, -1};
    bool vpad_enabled_ = false;
    int vpad_port_ = 0;
    bool input_enabled_ = true;
    VPADReadError last_vpad_error_ = VPAD_READ_NO_SAMPLES;
    VPADStatus vpad_sample_{};
    VPADReadError vpad_sample_error_ = VPAD_READ_NO_SAMPLES;
    int vpad_sample_seq_ = 0;   // bumped by every pushVpadSample()
    int vpad_sample_used_ = 0;  // seq consumed by the last poll
    std::array<WpadSnapshot, 4> wpad_samples_{};
    int wpad_samples_seq_ = 0;
    int wpad_samples_used_ = 0;
    CoreActionMap vpad_map_;
    CoreActionMap wpad_map_;
    SDL_AudioDeviceID external_audio_ = 0;
    SDL_GameController *controller_ = nullptr;
    std::array<SDL_GameController *, 4> controllers_ = {nullptr, nullptr, nullptr, nullptr};
    uint16_t input_state_ = 0;
    std::array<uint16_t, 6> input_states_{};
    bool netplay_active_ = false;
    bool netplay_host_ = true;
    bool netplay_injected_ = false;
    bool netplay_sampling_ = false;
    bool netplay_repeating_ = false;
    bool netplay_slot_mode_ = false;
    void (*debug_stage_hook_)(unsigned) = nullptr;
    uint16_t netplay_local_buttons_ = 0;
    uint16_t netplay_remote_buttons_ = 0;
    std::array<uint16_t, 6> netplay_slot_buttons_{};
#if defined(RETROU_ATARI2600) || defined(RETROU_FBNEO)
    std::array<std::array<int16_t, 4>, 6> analog_states_{};
#endif
    bool input_diag_pending_ = true;
    int control_profile_ = 0;
    std::array<std::array<int, 8>, 4> control_maps_ = {{
        {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X,
         SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
         SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_START,
         SDL_CONTROLLER_BUTTON_BACK},
        {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X,
         SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
         SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_START,
         SDL_CONTROLLER_BUTTON_BACK}
    }};

    ApiVersionFn api_version_ = nullptr;
    InitFn init_ = nullptr;
    DeinitFn deinit_ = nullptr;
    SetEnvironmentFn set_environment_ = nullptr;
    SetVideoFn set_video_ = nullptr;
    SetAudioFn set_audio_ = nullptr;
    SetAudioBatchFn set_audio_batch_ = nullptr;
    SetInputPollFn set_input_poll_ = nullptr;
    SetInputStateFn set_input_state_ = nullptr;
    GetSystemInfoFn get_system_info_ = nullptr;
    GetAvInfoFn get_av_info_ = nullptr;
    LoadGameFn load_game_ = nullptr;
    LoadSpecialFn load_special_ = nullptr;
    UnloadGameFn unload_game_ = nullptr;
    RunFn run_ = nullptr;
    ResetFn reset_ = nullptr;

    static RplCore *instance_;
    static bool environmentCallback(unsigned cmd, void *data);
    static void coreLog(enum retro_log_level level, const char *format, ...);
    static void videoCallback(const void *data, unsigned width, unsigned height, size_t pitch);
    static void audioCallback(int16_t left, int16_t right);
    static size_t audioBatchCallback(const int16_t *data, size_t frames);
    static void inputPollCallback();
    static int16_t inputStateCallback(unsigned port, unsigned device, unsigned index, unsigned id);

    void *resolve(const char *name, std::string &error);
    void log(const std::string &message) const;
    void queueAudio(const int16_t *data, size_t frames);
    void prepareAudioResampler();
    void pollInput();
    void updateTexture(SDL_Renderer *renderer, SDL_Texture *&texture);
    void destroyTextures();};

} // namespace retrou
