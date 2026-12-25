#ifdef RETROU_ATARI_MULTI
#include "atari_core_api.hpp"
#include "atari_family.hpp"
#endif
#include "state_file.hpp"
#include "action_mapping.hpp"
#include "atari_controls.hpp"
#include "msx_machine.hpp"
#include "rpl_core.hpp"
#include "wpad_input.hpp"
#include "rom_settings.hpp"
#include "retrou_paths.hpp"
#include <padscore/wpad.h>
#include <vpad/input.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <fstream>
#include <iterator>
#include <iomanip>
#include <sstream>
#include <sys/stat.h>
#include <vector>

namespace retrou {

RplCore *RplCore::instance_ = nullptr;

namespace {

const char *kSystemDirectory = "/vol/external01/retrou/config/system";
constexpr int kAudioSincTaps = 64;
constexpr int kAudioSincPhases = 256;
constexpr int kAudioSincHistory = kAudioSincTaps / 2;

int16_t clampAudioSample(float value)
{
    if (value < -32768.0f) return -32768;
    if (value > 32767.0f) return 32767;
    return static_cast<int16_t>(value);
}

Uint32 sdlFormatFor(uint32_t format)
{
    switch (format) {
        case RETRO_PIXEL_FORMAT_0RGB1555:
            return SDL_PIXELFORMAT_RGB555;
        case RETRO_PIXEL_FORMAT_XRGB8888:
            return SDL_PIXELFORMAT_ARGB8888;
        case RETRO_PIXEL_FORMAT_RGB565:
        default:
            return SDL_PIXELFORMAT_RGB565;
    }
}

} // namespace

RplCore::RplCore() = default;

RplCore::~RplCore()
{
    unload();
}

void RplCore::log(const std::string &message) const
{
#ifdef RETROU_FBNEO
    if (game_loaded_ && !frontend_paused_) {
        if (runtime_log_.size() == 256) { runtime_log_.pop_front(); ++runtime_log_dropped_; }
        runtime_log_.push_back(message.substr(0, 2048));
        return;
    }
#endif
    std::ofstream out(log_path_, std::ios::app);
    if (out) {
        out << message << "\n";
    }
#ifdef RETROU_CORE_SYSTEM
    if (!appLogDirectory().empty()) {
        std::ofstream app(appLogDirectory() + "/retrou_scan.log", std::ios::app);
        if (app) app << message << "\n";
    }
#endif
}

void RplCore::flushRuntimeLog() const
{
    // Only called once gameplay has stopped; never do SD I/O in retro_run.
    for (const auto &line : runtime_log_) log(line);
    runtime_log_.clear();
    if (runtime_log_dropped_) {
        log("FBNeo: registros antiguos omitidos=" + std::to_string(runtime_log_dropped_));
        runtime_log_dropped_ = 0;
    }
}

void RplCore::flushPerfLog() const
{
    // GBA-PERF-1: called from the frontend while the game is paused or has
    // ended, never from inside retro_run.
    for (const auto &line : perf_log_) log(line);
    perf_log_.clear();
}

void RplCore::setFrontendPaused(bool paused)
{
#ifdef RETROU_FBNEO
    if (paused == frontend_paused_) return;
    frontend_paused_ = paused;
    frame_clock_.reset();
    if (paused) flushRuntimeLog();
    else if (audio_device_) {
        const unsigned frames = static_cast<unsigned>(audio_device_rate_) * std::min(48u, audio_minimum_ms_) / 1000;
        const std::vector<int16_t> silence(frames * 2, 0);
        SDL_QueueAudio(audio_device_, silence.data(), static_cast<Uint32>(silence.size() * sizeof(int16_t)));
    }
#else
    (void)paused;
#endif
}

void RplCore::noteFrontendFrame(double totalMs, double presentMs)
{
#ifdef RETROU_FBNEO
    perf_front_total_ += totalMs;
    perf_front_max_ = std::max(perf_front_max_, totalMs);
    perf_present_max_ = std::max(perf_present_max_, presentMs);
    if (++perf_front_frames_ >= 300 || totalMs >= 200) {
        log("FBNeo frontend frames=" + std::to_string(perf_front_frames_) +
            " avg_ms=" + std::to_string(perf_front_total_ / perf_front_frames_) +
            " max_ms=" + std::to_string(perf_front_max_) + " present_max_ms=" + std::to_string(perf_present_max_));
        perf_front_frames_ = 0; perf_front_total_ = perf_front_max_ = perf_present_max_ = 0;
    }
#else
    (void)totalMs; (void)presentMs;
#endif
}

void RplCore::coreLog(enum retro_log_level level, const char *format, ...)
{
    char buffer[2048]; va_list args; va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args); va_end(args);
    if (instance_) {
        if (instance_->loading_content_) instance_->load_diagnostics_.consume(buffer);
        if (level >= RETRO_LOG_ERROR || (level >= RETRO_LOG_WARN && instance_->last_message_.empty())) instance_->last_message_ = buffer;
        instance_->log(std::string("Core: ") + buffer);
    }
}

bool RplCore::setDisk(unsigned index)
{
    if (!disk_.set_eject_state || !disk_.set_image_index || index >= diskCount()) return false;
    if (!disk_.set_eject_state(true)) return false;
    const bool changed = disk_.set_image_index(index);
    const bool inserted = disk_.set_eject_state(false);
    return changed && inserted;
}

void RplCore::setPortDevices(const std::array<int, 4> &devices, const std::array<int, 4> &channels)
{
    vpad_port_ = -1;
    for (unsigned port = 0; port < 4; ++port) {
        const int device = devices[port];
        wpad_ports_[port] = device > 0 && device <= 4 ? channels[device - 1] : -1;
        if (device == 0) vpad_port_ = static_cast<int>(port);
    }
}

bool RplCore::environmentCallback(unsigned cmd, void *data)
{
    switch (cmd) {
        case RETRO_ENVIRONMENT_SET_ROTATION:
            if (!instance_ || !data) return false;
            instance_->rotation_ = *static_cast<unsigned *>(data) & 3;
            return true;
        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
            if (!data) {
                return false;
            }
            uint32_t format = *static_cast<uint32_t *>(data);
            if (format != RETRO_PIXEL_FORMAT_0RGB1555 &&
                format != RETRO_PIXEL_FORMAT_XRGB8888 &&
                format != RETRO_PIXEL_FORMAT_RGB565) {
                return false;
            }
            if (instance_) {
                instance_->pixel_format_ = format;
            }
            return true;
        }
        case RETRO_ENVIRONMENT_GET_CAN_DUPE:
            if (data) {
                *static_cast<bool *>(data) = true;
            }
            return true;
        case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
            if (data) {
                *static_cast<const char **>(data) = instance_ ? instance_->system_directory_.c_str() : kSystemDirectory;
            }
            return true;
        case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
            if (data) {
                *static_cast<const char **>(data) =
                    instance_ ? instance_->save_directory_.c_str()
                              : "/vol/external01/retrou/saves/default/save";
            }
            return true;
        case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
            return true;
        case RETRO_ENVIRONMENT_GET_VARIABLE: {
            if (!instance_ || !data) return false;
            auto *variable = static_cast<retro_variable *>(data);
            variable->value = variable->key ? instance_->core_options_.get(variable->key) : nullptr;
            return variable->value != nullptr;
        }
        case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
            if (!data) return false;
            *static_cast<unsigned *>(data) = 2; return true;
        case RETRO_ENVIRONMENT_SET_VARIABLES:
            if (!instance_) return false;
            instance_->core_options_.define(static_cast<const retro_variable *>(data)); return true;
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:
            if (!instance_) return false;
            instance_->core_options_.define(static_cast<const retro_core_option_definition *>(data)); return true;
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_INTL:
            if (!instance_ || !data) return false;
            instance_->core_options_.define(static_cast<const retro_core_options_intl *>(data)->us); return true;
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:
            if (!instance_ || !data) return false;
            instance_->core_options_.define(static_cast<const retro_core_options_v2 *>(data)->definitions); return true;
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL: {
            if (!instance_ || !data) return false;
            const auto *options = static_cast<const retro_core_options_v2_intl *>(data)->us;
            if (options) instance_->core_options_.define(options->definitions);
            return options != nullptr;
        }
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY:
            return true;
        case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
            if (!data) return false;
            static_cast<retro_log_callback *>(data)->log = coreLog; return true;
        case RETRO_ENVIRONMENT_SET_MESSAGE:
            if (instance_ && data && static_cast<retro_message *>(data)->msg) {
                instance_->last_message_ = static_cast<retro_message *>(data)->msg;
                instance_->log(instance_->last_message_);
            }
            return true;
        case RETRO_ENVIRONMENT_SET_SUBSYSTEM_INFO:
            if (!instance_ || !data) return false;
            for (auto s = static_cast<const retro_subsystem_info *>(data); s->ident; ++s)
                instance_->subsystems_[s->ident] = s->id;
            return true;
        case RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE:
            if (!instance_ || !data) return false;
            instance_->disk_ = *static_cast<const retro_disk_control_callback *>(data); return true;
        case RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION:
            if (!data) return false;
            *static_cast<unsigned *>(data) = 0; return true;
        case RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK:
            if (!instance_ || !data) return false;
            instance_->keyboard_event_ = static_cast<retro_keyboard_callback *>(data)->callback; return true;
        case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
            if (data) {
                *static_cast<bool *>(data) = instance_ && instance_->core_options_.takeUpdate();
            }
            return true;
        case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
            return false;
#ifdef RETRO_ENVIRONMENT_GET_SAVESTATE_CONTEXT
        case RETRO_ENVIRONMENT_GET_SAVESTATE_CONTEXT:
            if (data) {
                *static_cast<unsigned *>(data) = (instance_ && instance_->netplay_active_)
                    ? RETRO_SAVESTATE_CONTEXT_ROLLBACK_NETPLAY
                    : RETRO_SAVESTATE_CONTEXT_NORMAL;
            }
            return true;
#endif
        case RETRO_ENVIRONMENT_GET_LANGUAGE:
            if (data) {
                *static_cast<unsigned *>(data) = 0;
            }
            return true;
        case RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE:
            if (data) {
                *static_cast<int *>(data) = !instance_ ? 3 :
                    (instance_->netplay_repeating_ ? 0 :
                     (!instance_->render_enabled_ ? 2 : 3));
            }
            return true;
        case RETRO_ENVIRONMENT_SET_AUDIO_BUFFER_STATUS_CALLBACK:
            if (!instance_) return false;
            instance_->audio_buffer_status_ = data ? *static_cast<const retro_audio_buffer_status_callback *>(data) : retro_audio_buffer_status_callback{};
            return true;
        case RETRO_ENVIRONMENT_SET_MINIMUM_AUDIO_LATENCY:
            if (!instance_ || !data) return false;
            instance_->audio_minimum_ms_ = std::max(32u, std::min(256u, *static_cast<unsigned *>(data) ? *static_cast<unsigned *>(data) : 80u));
            return true;
#ifdef RETROU_FBNEO
        case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: {
            if (!instance_ || !data) return false;
            const auto &av = *static_cast<const retro_system_av_info *>(data);
            if (av.timing.fps >= 1 && av.timing.fps <= 1000) instance_->core_fps_ = av.timing.fps;
            if (av.timing.sample_rate >= 8000 && av.timing.sample_rate <= 192000) {
                instance_->sample_rate_ = static_cast<int>(av.timing.sample_rate + 0.5);
                instance_->prepareAudioResampler();
            }
            instance_->frame_clock_.reset();
            return true;
        }
#endif
        case RETRO_ENVIRONMENT_GET_TARGET_REFRESH_RATE:
            if (data) {
                *static_cast<float *>(data) = 60.0f;
            }
            return true;
        case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
            if (!instance_ || !data) return false;
            instance_->input_actions_.clear();
            for (auto d = static_cast<const retro_input_descriptor *>(data); d->description; ++d)
                if (d->port < 4 && d->device == RETRO_DEVICE_JOYPAD)
                    instance_->input_actions_.push_back({d->port, d->id, d->description});
            return true;
        case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
            return true;
        default:
            return false;
    }
}

void RplCore::videoCallback(const void *data, unsigned width, unsigned height, size_t pitch)
{
    if (!instance_ || !data || instance_->netplay_repeating_) {
        return;
    }

    instance_->frame_data_ = data;
    instance_->frame_width_ = width;
    instance_->frame_height_ = height;
    instance_->frame_pitch_ = pitch;
    if (instance_->rotation_ && width && height) {
        const unsigned turn = instance_->rotation_;
        const size_t bytes = instance_->pixel_format_ == RETRO_PIXEL_FORMAT_XRGB8888 ? 4 : 2;
        const unsigned outW = turn & 1 ? height : width;
        const unsigned outH = turn & 1 ? width : height;
        auto &pixels = instance_->rotated_frame_;
        pixels.resize(static_cast<size_t>(outW) * outH * bytes);
        for (unsigned y = 0; y < height; ++y) for (unsigned x = 0; x < width; ++x) {
            const unsigned dx = turn == 1 ? y : turn == 2 ? width - 1 - x : height - 1 - y;
            const unsigned dy = turn == 1 ? width - 1 - x : turn == 2 ? height - 1 - y : x;
            std::memcpy(pixels.data() + (static_cast<size_t>(dy) * outW + dx) * bytes,
                        static_cast<const uint8_t *>(data) + y * pitch + x * bytes, bytes);
        }
        instance_->frame_data_ = pixels.data();
        instance_->frame_width_ = outW; instance_->frame_height_ = outH;
        instance_->frame_pitch_ = outW * bytes;
    }
    instance_->updateTexture(instance_->tv_, instance_->tv_texture_);
    instance_->updateTexture(instance_->drc_, instance_->drc_texture_);
}

void RplCore::audioCallback(int16_t left, int16_t right)
{
    if (!instance_ || !instance_->audio_device_ || instance_->netplay_repeating_) {
        return;
    }
    int16_t frame[2] = {left, right};
    instance_->queueAudio(frame, 1);
}

size_t RplCore::audioBatchCallback(const int16_t *data, size_t frames)
{
    if (instance_ && instance_->netplay_repeating_) {
        return frames;
    }
    if (instance_ && data && frames > 0) {
        // GBA-PERF-1: el remuestreo y el encolado ocurren dentro de retro_run;
        // medirlos aqui separa su coste del de la emulacion.
        const auto started = SDL_GetPerformanceCounter();
        instance_->queueAudio(data, frames);
        const double ms = (SDL_GetPerformanceCounter() - started) * 1000.0 /
                          SDL_GetPerformanceFrequency();
        instance_->perf_audio_cb_ms_ += ms;
        instance_->perf_audio_cb_max_ms_ = std::max(instance_->perf_audio_cb_max_ms_, ms);
    }
    return frames;
}

void RplCore::queueAudio(const int16_t *data, size_t frames)
{
    if (netplay_repeating_ || !audio_device_ || !data || frames == 0) {
        return;
    }
    if (debug_stage_hook_) debug_stage_hook_(210u); // audio_enter

    // GBA runs at 59.7275 Hz while the UI clock is near 60 Hz. Pace the
    // producer to the audio device instead of accumulating half a second
    // and periodically cutting the stream during long sessions.
    const uint32_t target_bytes = static_cast<uint32_t>(audio_device_rate_) * 4u /
#ifdef RETROU_FBNEO
        1000u * audio_minimum_ms_;
#else
        10u;
#endif
    if (debug_stage_hook_) debug_stage_hook_(211u); // audio_wait
    const uint32_t wait_start = SDL_GetTicks();
    while (SDL_GetQueuedAudioSize(audio_device_) > target_bytes &&
           SDL_GetAudioDeviceStatus(audio_device_) == SDL_AUDIO_PLAYING &&
           SDL_GetTicks() - wait_start < 100u) SDL_Delay(1);
    perf_audio_wait_ms_ += SDL_GetTicks() - wait_start;
    if (debug_stage_hook_) debug_stage_hook_(212u); // audio_after_wait
    /* Recover if the output device stalled rather than growing without bound. */
    const uint32_t max_bytes = static_cast<uint32_t>(audio_device_rate_) * 4u / 2u;
    if (SDL_GetQueuedAudioSize(audio_device_) > max_bytes) {
        ++perf_audio_drops_;
#ifdef RETROU_FBNEO
        log("FBNeo audio: dispositivo sin consumir; no se anaden muestras a una cola mayor de 500 ms");
        return;
#else
        log("Audio queue exceeded 500 ms; dropping stale samples");
        SDL_ClearQueuedAudio(audio_device_);
#endif
    }
#ifdef RETROU_FBNEO
    if (nearUnityAudioRates(sample_rate_, audio_device_rate_)) {
        const auto converted = near_unity_audio_.convert(data, frames, sample_rate_, audio_device_rate_, audio_volume_);
        if (!converted.empty()) SDL_QueueAudio(audio_device_, converted.data(), static_cast<Uint32>(converted.size() * sizeof(int16_t)));
        return;
    }
#endif
    if (sample_rate_ != audio_device_rate_) {
        if (audio_resample_kernel_.empty()) return;
        if (debug_stage_hook_) debug_stage_hook_(213u); // audio_resample
        if (audio_resample_buffer_.empty()) {
            audio_resample_buffer_.reserve((frames + kAudioSincTaps) * 2);
            for (int i = 0; i < kAudioSincHistory; ++i) {
                audio_resample_buffer_.push_back(data[0]);
                audio_resample_buffer_.push_back(data[1]);
            }
            audio_resample_position_ = kAudioSincHistory;
        }
        audio_resample_buffer_.insert(audio_resample_buffer_.end(), data, data + frames * 2);
        std::vector<int16_t> converted;
        converted.reserve((frames * static_cast<size_t>(audio_device_rate_) /
                           static_cast<size_t>(sample_rate_) + 2) * 2);
        const double step = static_cast<double>(sample_rate_) / audio_device_rate_;
        const size_t available = audio_resample_buffer_.size() / 2;
        while (static_cast<size_t>(audio_resample_position_) + kAudioSincHistory < available) {
            const size_t center = static_cast<size_t>(audio_resample_position_);
            const double fraction = audio_resample_position_ - center;
            const int phase = static_cast<int>(fraction * kAudioSincPhases);
            const float *kernel = audio_resample_kernel_.data() + phase * kAudioSincTaps;
            float sum[2] = {0.0f, 0.0f};
            for (int tap = 0; tap < kAudioSincTaps; ++tap) {
                const size_t source = (center + tap - (kAudioSincHistory - 1)) * 2;
                sum[0] += audio_resample_buffer_[source] * kernel[tap];
                sum[1] += audio_resample_buffer_[source + 1] * kernel[tap];
            }
            const float gain = audio_volume_ / 100.0f;
            converted.push_back(clampAudioSample(sum[0] * gain));
            converted.push_back(clampAudioSample(sum[1] * gain));
            audio_resample_position_ += step;
        }
        const size_t consumed = static_cast<size_t>(audio_resample_position_) - kAudioSincHistory;
        if (consumed > 0) {
            audio_resample_buffer_.erase(audio_resample_buffer_.begin(),
                                         audio_resample_buffer_.begin() + consumed * 2);
            audio_resample_position_ -= consumed;
        }
        if (debug_stage_hook_) debug_stage_hook_(214u); // audio_queue_resampled
        if (!converted.empty() && SDL_QueueAudio(audio_device_, converted.data(),
                           static_cast<uint32_t>(converted.size() * sizeof(int16_t))) != 0)
            log(std::string("SDL_QueueAudio failed: ") + SDL_GetError());
        if (debug_stage_hook_) debug_stage_hook_(215u); // audio_queued
        return;
    }
    if (audio_volume_ == 100) {
        if (debug_stage_hook_) debug_stage_hook_(216u); // audio_queue_direct
        SDL_QueueAudio(audio_device_, data,
                       static_cast<uint32_t>(frames * 2 * sizeof(int16_t)));
        if (debug_stage_hook_) debug_stage_hook_(215u); // audio_queued
    } else {
        // El volumen puede superar el 100 % (hasta 180 % por decisión del
        // usuario). El escalado se satura a int16 para que el recorte sea
        // limpio y no un desbordamiento con distorsión dura.
        std::vector<int16_t> scaled(frames * 2);
        const float gain = audio_volume_ / 100.0f;
        for (size_t i = 0; i < scaled.size(); ++i) {
            scaled[i] = clampAudioSample(static_cast<float>(data[i]) * gain);
        }
        SDL_QueueAudio(audio_device_, scaled.data(),
                       static_cast<uint32_t>(scaled.size() * sizeof(int16_t)));
    }
}

void RplCore::prepareAudioResampler()
{
    audio_resample_kernel_.clear();
    audio_resample_buffer_.clear();
    audio_resample_position_ = 0.0;
    near_unity_audio_.reset();
    if (sample_rate_ == audio_device_rate_ || audio_device_rate_ <= 0) return;
#ifdef RETROU_FBNEO
    if (nearUnityAudioRates(sample_rate_, audio_device_rate_)) {
        log("Audio clock drift resampler: " + std::to_string(sample_rate_) + " -> " + std::to_string(audio_device_rate_) + " Hz");
        return;
    }
#endif

    // RetroArch resamples core PCM before submitting it to Wii U's 48 kHz
    // output. Use a windowed-sinc low-pass here so mGBA's 65,536 Hz signal
    // can be downsampled without folding frequencies above Nyquist into noise.
    const double pi = 3.14159265358979323846;
    const double cutoff = std::min(1.0, static_cast<double>(audio_device_rate_) / sample_rate_) * 0.90;
    audio_resample_kernel_.resize(kAudioSincPhases * kAudioSincTaps);
    for (int phase = 0; phase < kAudioSincPhases; ++phase) {
        const double fraction = static_cast<double>(phase) / kAudioSincPhases;
        double total = 0.0;
        for (int tap = 0; tap < kAudioSincTaps; ++tap) {
            const double position = tap - (kAudioSincHistory - 1) - fraction;
            const double x = pi * cutoff * position;
            const double sinc = std::abs(x) < 1e-9 ? 1.0 : std::sin(x) / x;
            const double window = 0.42 - 0.5 * std::cos(2.0 * pi * tap / (kAudioSincTaps - 1)) +
                                  0.08 * std::cos(4.0 * pi * tap / (kAudioSincTaps - 1));
            const double coefficient = cutoff * sinc * window;
            audio_resample_kernel_[phase * kAudioSincTaps + tap] = static_cast<float>(coefficient);
            total += coefficient;
        }
        for (int tap = 0; tap < kAudioSincTaps; ++tap)
            audio_resample_kernel_[phase * kAudioSincTaps + tap] /= static_cast<float>(total);
    }
    log("Audio sinc resampler: " + std::to_string(sample_rate_) + " -> " +
        std::to_string(audio_device_rate_) + " Hz, 64 taps");
}

void RplCore::startAudio()
{
    if (!get_av_info_) {
        return;
    }

    retro_system_av_info av{};
    get_av_info_(&av);
    if (av.timing.fps >= 1 && av.timing.fps <= 1000) core_fps_ = av.timing.fps;
    frame_clock_.reset();
    sample_rate_ = av.timing.sample_rate > 0
                       ? static_cast<int>(av.timing.sample_rate + 0.5)
                       : 44100;

    if (audio_device_) {
        SDL_ClearQueuedAudio(audio_device_);
        prepareAudioResampler();
        return;
    }

    if (external_audio_) {
        audio_device_ = external_audio_;
        audio_device_rate_ = external_audio_rate_ > 0 ? external_audio_rate_ : sample_rate_;
        log("Audio reusing external device: " + std::to_string(sample_rate_) +
            " Hz -> " + std::to_string(audio_device_rate_) + " Hz");
        prepareAudioResampler();
        return;
    }

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        log(std::string("SDL audio init failed: ") + SDL_GetError());
        return;
    }

    SDL_AudioSpec want{};
    SDL_AudioSpec have{};
    want.freq = sample_rate_;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = audio_latency_ == 0 ? 512 : audio_latency_ == 2 ? 2048 : 1024;
    want.callback = nullptr;

    audio_device_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (!audio_device_) {
        log(std::string("SDL_OpenAudioDevice failed: ") + SDL_GetError());
        return;
    }

    log("Audio opened: " + std::to_string(have.freq) + " Hz, " +
        std::to_string(have.channels) + " ch");
    audio_device_rate_ = have.freq;
    prepareAudioResampler();
    SDL_PauseAudioDevice(audio_device_, 0);
}

void RplCore::stopAudio()
{
    // SDL_CloseAudioDevice hangs on Wii U hardware, so keep the device open and
    // let the OS reclaim it at app exit. Do NOT reset audio_device_ so that
    // startAudio() skips re-opening the device on the next loaded game.
    log("stopAudio: skipped close");
}

void RplCore::inputPollCallback()
{
    if (instance_) {
        instance_->pollInput();
    }
}

// CTRL-3 (modelo RetroU64): cada acción con fuentes mapeadas se activa si
// cualquiera de ellas está pulsada. Acción == bit retro (0..11).
static void applyActionMap(const CoreActionMap &m, uint32_t hold, uint16_t &state)
{
    state |= mappedJoypadState(m.sources.data(), CoreActionMap::kMaxActions, hold);
}

void RplCore::pollInput()
{
    if (netplay_active_ && netplay_injected_ && !netplay_sampling_) {
        input_states_.fill(0);
#if defined(RETROU_ATARI2600) || defined(RETROU_FBNEO)
        analog_states_ = {};
#endif
        if (netplay_slot_mode_) {
            for (int p = 0; p < 6; ++p) input_states_[p] = netplay_slot_buttons_[p];
        } else {
            const int local_port = netplay_host_ ? 0 : 1;
            const int remote_port = netplay_host_ ? 1 : 0;
            if (local_port >= 0 && local_port < 4) input_states_[local_port] = netplay_local_buttons_;
            if (remote_port >= 0 && remote_port < 4) input_states_[remote_port] = netplay_remote_buttons_;
        }
        input_state_ = input_states_[0];
        return;
    }
    if (!input_enabled_) {
        input_states_.fill(0);
#if defined(RETROU_ATARI2600) || defined(RETROU_FBNEO)
        analog_states_ = {};
#endif
        input_state_ = 0;
        releaseKeys();
        return;
    }
    // Frontends that push samples (the GX2 app) are consumed here; the rest
    // fall back to polling KPAD from this callback.
    const bool wpadPushed = wpad_samples_used_ != wpad_samples_seq_;
    if (wpadPushed) {
        wpad_samples_used_ = wpad_samples_seq_;
    } else {
        wpad_input_poll();
    }
    for (int port = 0; port < 4; ++port) {
#if defined(RETROU_ATARI2600) || defined(RETROU_FBNEO)
        analog_states_[port] = {};
#endif
        uint16_t state = 0;
        SDL_GameController *controller = controllers_[port];
        if (controller) {
            auto pressed = [controller](SDL_GameControllerButton button) {
                return SDL_GameControllerGetButton(controller, button) != 0;
            };
            const auto &map = control_maps_[port];
            if (pressed(static_cast<SDL_GameControllerButton>(map[0]))) state |= 1u << RETRO_DEVICE_ID_JOYPAD_A;
            if (pressed(static_cast<SDL_GameControllerButton>(map[1]))) state |= 1u << RETRO_DEVICE_ID_JOYPAD_B;
            if (pressed(static_cast<SDL_GameControllerButton>(map[2]))) state |= 1u << RETRO_DEVICE_ID_JOYPAD_X;
            if (pressed(static_cast<SDL_GameControllerButton>(map[3]))) state |= 1u << RETRO_DEVICE_ID_JOYPAD_Y;
            if (pressed(static_cast<SDL_GameControllerButton>(map[6]))) state |= 1u << RETRO_DEVICE_ID_JOYPAD_START;
            if (pressed(static_cast<SDL_GameControllerButton>(map[7]))) state |= 1u << RETRO_DEVICE_ID_JOYPAD_SELECT;
            if (pressed(static_cast<SDL_GameControllerButton>(map[4]))) state |= 1u << RETRO_DEVICE_ID_JOYPAD_L;
            if (pressed(static_cast<SDL_GameControllerButton>(map[5]))) state |= 1u << RETRO_DEVICE_ID_JOYPAD_R;
            if (pressed(SDL_CONTROLLER_BUTTON_DPAD_UP)) state |= 1u << RETRO_DEVICE_ID_JOYPAD_UP;
            if (pressed(SDL_CONTROLLER_BUTTON_DPAD_DOWN)) state |= 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
            if (pressed(SDL_CONTROLLER_BUTTON_DPAD_LEFT)) state |= 1u << RETRO_DEVICE_ID_JOYPAD_LEFT;
            if (pressed(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) state |= 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;

            const int deadzone = 12000;
            int lx = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX);
            int ly = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY);
#if defined(RETROU_ATARI2600) || defined(RETROU_FBNEO)
            analog_states_[port] = {static_cast<int16_t>(lx), static_cast<int16_t>(ly),
                SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTX),
                SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_RIGHTY)};
#endif
            if (lx < -deadzone) state |= 1u << RETRO_DEVICE_ID_JOYPAD_LEFT;
            if (lx > deadzone) state |= 1u << RETRO_DEVICE_ID_JOYPAD_RIGHT;
            if (ly < -deadzone) state |= 1u << RETRO_DEVICE_ID_JOYPAD_UP;
            if (ly > deadzone) state |= 1u << RETRO_DEVICE_ID_JOYPAD_DOWN;
        }
        if (wpad_ports_[port] >= 0) {
            const WpadSnapshot pad = wpadPushed
                ? wpad_samples_[wpad_ports_[port]]
                : wpad_input_state(wpad_ports_[port]);
            if (pad.connected) {
#if defined(RETROU_ATARI2600) || defined(RETROU_FBNEO)
                analog_states_[port] = {atariAnalogAxis(pad.left_x / 32767.0f), atariAnalogAxis(-pad.left_y / 32767.0f),
                    atariAnalogAxis(pad.right_x / 32767.0f), atariAnalogAxis(-pad.right_y / 32767.0f)};
#endif
                const uint32_t hold = (pad.buttons & (pad.type == WPAD_TYPE_PRO ? 0x0003ffffu : 0x0000ffffu)) |
                    gameplayStickSources(pad.left_x / 32767.0f, pad.left_y / 32767.0f,
                                    pad.right_x / 32767.0f, pad.right_y / 32767.0f);
                applyActionMap(wpad_map_, hold, state);
            }
        }
        if (vpad_enabled_ && port == vpad_port_ && !controllers_[port] && wpad_ports_[port] < 0) {
            VPADReadError vpadError = VPAD_READ_NO_SAMPLES;
            VPADStatus sample{};
            if (vpad_sample_used_ != vpad_sample_seq_) {
                // Fresh sample pushed by the frontend this frame.
                vpad_sample_used_ = vpad_sample_seq_;
                vpadError = vpad_sample_error_;
                sample = vpad_sample_;
            } else {
                // No frontend sample (e.g. the SDL frontend path): read here.
                VPADRead(VPAD_CHAN_0, &sample, 1, &vpadError);
            }
            last_vpad_error_ = vpadError;
            if (vpadError == VPAD_READ_SUCCESS) {
#if defined(RETROU_ATARI2600) || defined(RETROU_FBNEO)
                analog_states_[port] = {atariAnalogAxis(sample.leftStick.x), atariAnalogAxis(-sample.leftStick.y),
                    atariAnalogAxis(sample.rightStick.x), atariAnalogAxis(-sample.rightStick.y)};
#endif
                const uint32_t hold = (sample.hold & 0x000fffffu) |
                    gameplayStickSources(sample.leftStick.x, sample.leftStick.y,
                                    sample.rightStick.x, sample.rightStick.y);
                applyActionMap(vpad_map_, hold, state);
            }
        } else if (port == vpad_port_) {
            last_vpad_error_ = static_cast<VPADReadError>(-100);
        }
        if (port == 0) {
            state |= pulse_buttons_; pulse_buttons_ = 0;
            if (content_system_ == "msx" || content_system_ == "msx2") msx_keyboard_.update(state, keys_);
        }
#ifdef RETROU_FBNEO
        // Native analog delivery must respect explicitly unmapped/rebound
        // directions rather than bypassing the user's action map.
        if (!controllers_[port]) {
            const auto &map = vpad_enabled_ && port == vpad_port_ && wpad_ports_[port] < 0 ? vpad_map_ : wpad_map_;
            auto &axis = analog_states_[port];
            if ((axis[0] < 0 && !(map.sources[6] & kStickSrcLeft)) || (axis[0] > 0 && !(map.sources[7] & kStickSrcRight))) axis[0] = 0;
            if ((axis[1] < 0 && !(map.sources[4] & kStickSrcUp)) || (axis[1] > 0 && !(map.sources[5] & kStickSrcDown))) axis[1] = 0;
        }
#endif
        input_states_[port] = state;
        if (port == 0) input_state_ = state;
    }

    // One compact input summary per ROM keeps the runtime log useful.
    if (input_diag_pending_) {
        input_diag_pending_ = false;
        int vpadBound = 0;
        int wpadBound = 0;
        for (int a = 0; a < CoreActionMap::kMaxActions; ++a) {
            vpadBound += vpad_map_.sources[a] != 0 ? 1 : 0;
            wpadBound += wpad_map_.sources[a] != 0 ? 1 : 0;
        }
        char buf[192];
        std::snprintf(buf, sizeof(buf),
                      "input summary: st0=0x%04x st1=0x%04x vpadErr=%d vpadOn=%d wpad=[%d,%d] maps=[%d,%d]",
                      input_states_[0], input_states_[1],
                      static_cast<int>(last_vpad_error_),
                      static_cast<int>(vpad_enabled_), wpad_ports_[0], wpad_ports_[1],
                      vpadBound, wpadBound);
        log(buf);
    }
}

int16_t RplCore::inputStateCallback(unsigned port, unsigned device, unsigned index, unsigned id)
{
    (void)index;
    if (!instance_ || port >= 6 ||
        (!instance_->input_enabled_ &&
         !(instance_->netplay_active_ && instance_->netplay_injected_))) {
        return 0;
    }
#if defined(RETROU_ATARI2600) || defined(RETROU_FBNEO)
    if ((device & RETRO_DEVICE_MASK) == RETRO_DEVICE_ANALOG)
        return index < 2 && id < 2 ? instance_->analog_states_[port][index * 2 + id] : 0;
#endif
    if ((device & RETRO_DEVICE_MASK) == RETRO_DEVICE_KEYBOARD)
        return id < instance_->keys_.size() && instance_->keys_[id];
    if ((device & RETRO_DEVICE_MASK) != RETRO_DEVICE_JOYPAD) {
        return 0;
    }
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK) {
        return static_cast<int16_t>(instance_->input_states_[port]);
    }
    if (id >= 16) {
        return 0;
    }
    return (instance_->input_states_[port] & (1u << id)) ? 1 : 0;
}

netplay_input RplCore::captureNetplayInput()
{
    netplay_input input;
    std::memset(&input, 0, sizeof(input));
    input.port = 0;
    input.device = 1;
    if (!input_enabled_) {
        return input;
    }
    // La entrada fisica se lee una sola vez por frame y se reutiliza al
    // inyectar despues las entradas locales/remotas en pollInput().
    netplay_sampling_ = true;
    pollInput();
    netplay_sampling_ = false;
    input.buttons = input_states_[0];
    return input;
}

int RplCore::captureNetplayLocalPorts(uint16_t out[4])
{
    if (!out) return 0;
    netplay_sampling_ = true;
    pollInput();
    netplay_sampling_ = false;
    for (int i = 0; i < 4; ++i) out[i] = input_states_[i];
    return 4;
}

void RplCore::setNetplayInput(const netplay_input *local, const netplay_input *remote,
                              bool repeating)
{
    netplay_local_buttons_ = local ? local->buttons : 0;
    netplay_remote_buttons_ = remote ? remote->buttons : 0;
    netplay_injected_ = true;
    netplay_repeating_ = repeating;
    netplay_slot_mode_ = false;
}

void RplCore::setNetplaySlotButtons(const uint16_t buttons[6])
{
    for (int i = 0; i < 6; ++i) netplay_slot_buttons_[i] = buttons ? buttons[i] : 0;
    netplay_injected_ = true;
    netplay_repeating_ = false;
    netplay_slot_mode_ = true;
}

size_t RplCore::netplaySerializeSize() const
{
    if (!game_loaded_ || !serialize_size_) {
        return 0;
    }
    return serialize_size_();
}

bool RplCore::netplaySerialize(void *data, size_t size)
{
    if (!game_loaded_ || !serialize_ || !data || size == 0) {
        return false;
    }
    return serialize_(data, size);
}

bool RplCore::netplayUnserialize(const void *data, size_t size)
{
    if (!game_loaded_ || !unserialize_ || !data || size == 0) {
        return false;
    }
    if (serialize_size_) {
        const size_t expected = serialize_size_();
        if (expected != 0 && expected != size) {
            return false;
        }
    }
    return unserialize_(data, size);
}

uint32_t RplCore::netplayStateHash() const
{
    if (!get_memory_data_ || !get_memory_size_) {
        return 0;
    }
    uint32_t hash = 2166136261u;
    const unsigned regions[] = {
        RETRO_MEMORY_SAVE_RAM, RETRO_MEMORY_SYSTEM_RAM,
        RETRO_MEMORY_VIDEO_RAM, RETRO_MEMORY_RTC
    };
    for (unsigned region : regions) {
        const size_t size = get_memory_size_(region);
        const uint8_t *data = static_cast<const uint8_t *>(get_memory_data_(region));
        if (!data || size == 0) {
            continue;
        }
        hash ^= region;
        hash *= 16777619u;
        size_t i = 0;
        for (; i + 4 <= size; i += 4) {
            hash ^= data[i];
            hash *= 16777619u;
            hash ^= data[i + 1];
            hash *= 16777619u;
            hash ^= data[i + 2];
            hash *= 16777619u;
            hash ^= data[i + 3];
            hash *= 16777619u;
        }
        for (; i < size; ++i) {
            hash ^= data[i];
            hash *= 16777619u;
        }
    }
    return hash;
}

void *RplCore::resolve(const char *symbol, std::string &error)
{
    void *address = loader_.findExport(symbol);
    if (!address) {
        error = std::string("Falta export ") + symbol;
        return nullptr;
    }
    return address;
}

bool RplCore::load(const std::string &path, SDL_Renderer *tv, SDL_Renderer *drc,
                   std::string &error)
{
    unload();
    instance_ = this;
    tv_ = tv;
    drc_ = drc;
    static_test_ = false;
    log_path_ = appLogDirectory().empty() ? "/vol/external01/retrou/logs/legacy/retrou_rpl.log"
                                          : appLogDirectory() + "/retrou_rpl.log";
    log("RplCore::load " + path);

    if (!loader_.load(path, error)) {
        log("RplCore loader failed: " + error);
        return false;
    }
    loaded_ = true;
    log("RplCore loader ok");

    api_version_ = reinterpret_cast<ApiVersionFn>(resolve("retro_api_version", error));
    init_ = reinterpret_cast<InitFn>(resolve("retro_init", error));
    deinit_ = reinterpret_cast<DeinitFn>(resolve("retro_deinit", error));
    set_environment_ = reinterpret_cast<SetEnvironmentFn>(resolve("retro_set_environment", error));
    set_video_ = reinterpret_cast<SetVideoFn>(resolve("retro_set_video_refresh", error));
    set_audio_ = reinterpret_cast<SetAudioFn>(resolve("retro_set_audio_sample", error));
    set_audio_batch_ = reinterpret_cast<SetAudioBatchFn>(resolve("retro_set_audio_sample_batch", error));
    set_input_poll_ = reinterpret_cast<SetInputPollFn>(resolve("retro_set_input_poll", error));
    set_input_state_ = reinterpret_cast<SetInputStateFn>(resolve("retro_set_input_state", error));
    get_system_info_ = reinterpret_cast<GetSystemInfoFn>(resolve("retro_get_system_info", error));
    get_av_info_ = reinterpret_cast<GetAvInfoFn>(resolve("retro_get_system_av_info", error));
    load_game_ = reinterpret_cast<LoadGameFn>(resolve("retro_load_game", error));
    unload_game_ = reinterpret_cast<UnloadGameFn>(resolve("retro_unload_game", error));
    run_ = reinterpret_cast<RunFn>(resolve("retro_run", error));
    reset_ = reinterpret_cast<ResetFn>(resolve("retro_reset", error));

    if (!error.empty()) {
        log("RplCore resolve failed: " + error);
        unload();
        return false;
    }
    log("RplCore exports ok");

    if (api_version_) {
        log("retro_api_version ptr=" +
                 std::to_string(reinterpret_cast<uintptr_t>(api_version_)));
        log("before retro_api_version");
        unsigned version = api_version_();
        log("after retro_api_version " + std::to_string(version));
    }

    set_environment_(environmentCallback);
    set_video_(videoCallback);
    set_audio_(audioCallback);
    set_audio_batch_(audioBatchCallback);
    set_input_poll_(inputPollCallback);
    set_input_state_(inputStateCallback);

    retro_system_info info{};
    get_system_info_(&info);
    name_ = info.library_name ? info.library_name : "core";
    library_version_ = info.library_version ? info.library_version : "";

    log("RplCore before retro_init");
    init_();
    initialized_ = true;
    log("RplCore after retro_init");
    return true;
}

#ifdef RETROU_STATIC_CORE
bool RplCore::loadStaticCore(SDL_Renderer *tv, SDL_Renderer *drc, std::string &error)
{
    (void)error;
    unload();
    instance_ = this;
    tv_ = tv;
    drc_ = drc;
    static_test_ = true;
    log_path_ = appLogDirectory().empty() ? "/vol/external01/retrou/logs/legacy/retrou_rpx.log"
                                          : appLogDirectory() + "/retrou_rpx.log";
    mkdir("/vol/external01/retrou/config/system", 0777);
    mkdir("/vol/external01/retrou/saves/default/save", 0777);
    log("RplCore::loadStaticCore");

#ifdef RETROU_ATARI_MULTI
    const auto *api = atariCoreApi(atari_system_);
    if (!api) { error = "Sistema Atari desconocido"; return false; }
    api_version_ = api->api_version;
    init_ = api->init;
    deinit_ = api->deinit;
    set_environment_ = api->set_environment;
    set_video_ = api->set_video_refresh;
    set_audio_ = api->set_audio_sample;
    set_audio_batch_ = api->set_audio_sample_batch;
    set_input_poll_ = api->set_input_poll;
    set_input_state_ = api->set_input_state;
    get_system_info_ = api->get_system_info;
    get_av_info_ = api->get_system_av_info;
    load_game_ = api->load_game;
    load_special_ = api->load_game_special;
    unload_game_ = api->unload_game;
    run_ = api->run;
    reset_ = api->reset;
    serialize_size_ = api->serialize_size;
    serialize_ = api->serialize;
    unserialize_ = api->unserialize;
    get_memory_data_ = api->get_memory_data;
    get_memory_size_ = api->get_memory_size;
    cheat_reset_ = api->cheat_reset;
    cheat_set_ = api->cheat_set;
#else
    api_version_ = retro_api_version;
    init_ = retro_init;
    deinit_ = retro_deinit;
    set_environment_ = retro_set_environment;
    set_video_ = retro_set_video_refresh;
    set_audio_ = retro_set_audio_sample;
    set_audio_batch_ = retro_set_audio_sample_batch;
    set_input_poll_ = retro_set_input_poll;
    set_input_state_ = retro_set_input_state;
    get_system_info_ = retro_get_system_info;
    get_av_info_ = retro_get_system_av_info;
    load_game_ = retro_load_game;
    load_special_ = retro_load_game_special;
    unload_game_ = retro_unload_game;
    run_ = retro_run;
    reset_ = retro_reset;
    serialize_size_ = retro_serialize_size;
    serialize_ = retro_serialize;
    unserialize_ = retro_unserialize;
    get_memory_data_ = retro_get_memory_data;
    get_memory_size_ = retro_get_memory_size;
    cheat_reset_ = retro_cheat_reset;
    cheat_set_ = retro_cheat_set;
#endif
    loaded_ = true;

    set_environment_(environmentCallback);
    set_video_(videoCallback);
    set_audio_(audioCallback);
    set_audio_batch_(audioBatchCallback);
    set_input_poll_(inputPollCallback);
    set_input_state_(inputStateCallback);

    retro_system_info info{};
    get_system_info_(&info);
    name_ = info.library_name ? info.library_name : "static test";
    library_version_ = info.library_version ? info.library_version : "";

    // Default maps are the frontend's responsibility (setVpadActionMap /
    // setWpadActionMap); leave them empty here so unconfigured bindings
    // produce no input.

    log("RplCore before retro_init (static)");
    init_();
    initialized_ = true;
    log("RplCore after retro_init (static)");
#ifdef RETROU_ATARI_MULTI
    if (atari_system_ == "atari5200")
        for (unsigned port = 0; port < 2; ++port) api->set_controller_port_device(port, RETRO_DEVICE_JOYPAD);
#endif
    initial_core_options_ = core_options_;
    return true;
}
#endif

#ifdef RETROU_ATARI_MULTI
bool RplCore::selectAtariCore(const std::string &system, std::string &error)
{
    if (!isAtariSystem(system)) { error = "Sistema Atari desconocido"; return false; }
    if (atari_system_ == system && loaded_) return true;
    if (game_loaded_) { error = "Cierra el juego antes de cambiar de motor"; return false; }
    auto *tv = tv_; auto *drc = drc_;
    unload();
    core_options_ = CoreOptions{}; initial_core_options_ = CoreOptions{};
    subsystems_.clear(); disk_ = {}; keyboard_event_ = nullptr;
    input_states_.fill(0); input_state_ = 0; analog_states_ = {};
    keys_.fill(false); input_actions_.clear();
    frame_width_ = frame_height_ = 0; frame_pitch_ = 0;
    pixel_format_ = RETRO_PIXEL_FORMAT_RGB565;
    rotation_ = 0; rotated_frame_.clear(); content_data_.clear(); last_message_.clear();
    atari_system_ = system;
    log("atari_core_switch system=" + system + " engine=" + atariEngine(system));
    return loadStaticCore(tv, drc, error);
}
#endif

bool RplCore::loadGame(const std::string &rom_path, std::string &error)
{
#ifdef RETROU_ATARI_MULTI
    struct stat cartridge{};
    if (stat(rom_path.c_str(), &cartridge) || !atariContentFile(rom_path, atari_system_, cartridge.st_size)) {
        error = "Formato o cabecera incompatible con el sistema Atari"; return false;
    }
#endif
    if (!loaded_ || !load_game_) {
        error = "Core no cargado";
        return false;
    }
    if (game_loaded_) unloadGame();
#ifdef RETROU_ATARI_MULTI
    if (content_system_ != atari_system_) { error = "Motor incompatible con el sistema de la ROM"; return false; }
    if (atari_system_ == "atari5200" && !core_options_.values().count("a5200_bios")) {
        std::ifstream bios(system_directory_ + "/5200.rom", std::ios::binary);
        core_options_.set("a5200_bios", bios ? "official" : "internal");
    }
    if (atari_system_ == "atari5200" && std::string(core_options_.get("a5200_bios")) == "official") {
        std::ifstream bios(system_directory_ + "/5200.rom", std::ios::binary | std::ios::ate);
        if (!bios || bios.tellg() != 2048) {
            error = "BIOS 5200 original ausente o invalida. Instala 5200.rom (2048 bytes) o elige Interna en Ajustes.";
            return false;
        }
    }
#endif
    if (content_system_ == "msx" || content_system_ == "msx2" || content_system_ == "neocd") {
        const auto dot = rom_path.find_last_of('.');
        std::string extension = dot == std::string::npos ? "" : rom_path.substr(dot);
        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return std::tolower(c); });
        if (extension == ".m3u" || extension == ".cue") {
            std::ifstream media(rom_path); std::string line; unsigned files = 0;
            while (std::getline(media, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty() || line[0] == '#') continue;
                if (extension == ".cue") {
                    std::istringstream row(line); std::string command; row >> command;
                    if (command != "FILE") continue;
                    row >> std::quoted(line);
                }
                const auto path = rom_path.substr(0, rom_path.find_last_of('/')) + "/" + line;
                std::ifstream file(path, std::ios::binary);
                if (!file) { error = "Falta medio/pista: " + line; log(error); return false; }
                ++files;
            }
            if (!files) { error = "Lista de medios vacia o ilegible"; return false; }
        }
    }
    if (content_system_ == "msx" || content_system_ == "msx2") {
        for (const char *folder : {"Machines", "Databases"}) {
            struct stat status{};
            if (stat((system_directory_ + "/" + folder).c_str(), &status) || !S_ISDIR(status.st_mode)) {
                error = std::string("Falta ") + folder + " en retrou/config/msx/system";
                log(error); return false;
            }
        }
    }
    if (content_system_ == "msx" || content_system_ == "msx2") {
        const char *selected = core_options_.get("bluemsx_msxtype");
        std::string machine = selected ? selected : "Auto", missing;
        if (machine != "Auto" && !msxMachineReady(system_directory_, machine, missing)) {
            error = "BIOS MSX incompleta: " + missing + ". Revisa Assets > BIOS";
            log(error); return false;
        }
    }
    retro_game_info game{};
    rom_path_ = rom_path;
    audio_resample_position_ = 0.0;
    audio_resample_buffer_.clear();
    log("RplCore loadGame " + rom_path_);
    game.path = rom_path_.c_str();
#ifdef RETROU_FBNEO
    if (content_system_ == "pocket" || content_system_ == "pocketcolor") {
        if (content_driver_.size() <= 4 || content_driver_.compare(0, 4, "ngp_") != 0 || content_driver_.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_", 4) != std::string::npos) {
            error = "No se pudo identificar el cartucho Pocket"; return false;
        }
        const std::string directory = system_directory_ + "/fbneo/pocket-cache";
        const auto dot = rom_path.find_last_of('.');
        std::string extension = dot == std::string::npos ? "" : rom_path.substr(dot);
        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return std::tolower(c); });
        const auto slash = rom_path.find_last_of("/\\");
        std::string stem = rom_path.substr(slash == std::string::npos ? 0 : slash + 1, dot - (slash == std::string::npos ? 0 : slash + 1));
        std::transform(stem.begin(), stem.end(), stem.begin(), [](unsigned char c) { return std::tolower(c); });
        const bool raw = rawPocketExtension(rom_path);
        if (raw) log("Pocket: preparar ZIP temporal desde cartucho " + rom_path_);
        if (raw || stem != content_driver_.substr(4)) {
            content_alias_ = directory + "/" + content_driver_.substr(4) + (raw ? ".zip" : extension);
            if ((!raw && extension != ".zip" && extension != ".7z") || !makeDataDirectory(directory) ||
                !(raw ? packagePocketCartridge(rom_path, content_alias_) : copyPocketAlias(rom_path, content_alias_))) {
                content_alias_.clear(); error = "No se pudo preparar el cartucho en retrou/config/fbneo/system/fbneo/pocket-cache"; return false;
            }
            // Preserve the documented game-directory BIOS lookup for long names.
            const std::string adjacent = rom_path.substr(0, slash + 1) + "ngp.zip";
            std::ifstream bios(adjacent, std::ios::binary);
            if (bios) {
                bios.close(); content_alias_bios_ = directory + "/ngp.zip";
                if (!copyPocketAlias(adjacent, content_alias_bios_)) {
                    std::remove(content_alias_.c_str()); content_alias_.clear(); content_alias_bios_.clear();
                    error = "No se pudo preparar la BIOS Pocket junto al cartucho temporal"; return false;
                }
            }
            game.path = content_alias_.c_str();
        }
        log("Pocket content driver=" + content_driver_ + " alias=" + content_alias_);
    }
#endif
    game.data = nullptr;
    game.size = 0;
    game.meta = nullptr;
    last_message_.clear(); releaseKeys(); pulse_buttons_ = 0;
    retro_system_info info{}; get_system_info_(&info);
    content_data_.clear();
    if (!info.need_fullpath) {
        std::ifstream in(rom_path_, std::ios::binary);
        if (!in) { error = "No se pudo leer la ROM"; return false; }
        content_data_.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        game.data = content_data_.data(); game.size = content_data_.size();
    }
    std::string subsystem;
    if (content_system_ == "pocket" || content_system_ == "pocketcolor") subsystem = "ngp";
    if (content_system_ == "neocd") subsystem = "neocd";
    bool success = false;
    load_diagnostics_.reset(); loading_content_ = true;
    if (!subsystem.empty()) {
        const auto selected = subsystems_.find(subsystem);
        if (!load_special_ || selected == subsystems_.end()) {
            loading_content_ = false;
            if (!content_alias_.empty()) { std::remove(content_alias_.c_str()); content_alias_.clear(); }
            if (!content_alias_bios_.empty()) { std::remove(content_alias_bios_.c_str()); content_alias_bios_.clear(); }
            error = "El core no expone el subsistema " + subsystem; return false;
        }
        log("Loading subsystem " + subsystem);
        success = load_special_(selected->second, &game, 1);
    } else success = load_game_(&game);
    loading_content_ = false;
#ifdef RETROU_FBNEO
    // FBNeo returns true after starting its error screen. Do not call this a
    // running game, or let it overwrite saves/settings belonging to a valid ROM.
    if (success && load_diagnostics_.missing) {
        if (unload_game_) unload_game_();
        frame_data_ = nullptr;
        last_message_ = load_diagnostics_.error();
        success = false;
    }
#endif
    if (!success) {
        error = last_message_.empty() ? "No se pudo abrir el juego. Comprueba ROMset y BIOS en Configuracion." : last_message_;
        content_data_.clear();
        if (!content_alias_.empty()) { std::remove(content_alias_.c_str()); content_alias_.clear(); }
        if (!content_alias_bios_.empty()) { std::remove(content_alias_bios_.c_str()); content_alias_bios_.clear(); }
        log("retro_load_game failed");
        return false;
    }

    log("retro_load_game ok");
    game_loaded_ = true;
    perf_frames_ = 0; perf_run_ms_ = perf_max_ms_ = perf_audio_wait_ms_ = 0;
    perf_audio_drops_ = 0;
    perf_audio_cb_ms_ = perf_audio_cb_max_ms_ = 0;
    perf_log_.clear();
    input_diag_pending_ = true;
    loadSram();

    startAudio();

    return true;
}

void RplCore::unloadGame()
{
    setFrontendPaused(true);
    log("unloadGame: start");
    if (game_loaded_ && unload_game_) {
        saveSram();
        unload_game_();
    }
    log("unloadGame: after unload_game_");
    if (!content_alias_.empty()) { std::remove(content_alias_.c_str()); content_alias_.clear(); }
    if (!content_alias_bios_.empty()) { std::remove(content_alias_bios_.c_str()); content_alias_bios_.clear(); }
    game_loaded_ = false;
    netplay_active_ = false; netplay_injected_ = false;
    netplay_sampling_ = false; netplay_repeating_ = false;
    frame_clock_.reset(); render_enabled_ = true;
    releaseKeys(); pulse_buttons_ = 0; content_data_.clear();
    core_options_ = initial_core_options_;
    input_actions_.clear(); rotation_ = 0; rotated_frame_.clear();
    frame_data_ = nullptr;
    frame_width_ = 0;
    frame_height_ = 0;
    frame_pitch_ = 0;
    log("unloadGame: done");
}

std::string RplCore::sramPath() const
{
    std::string name = rom_path_;
    const size_t slash = name.find_last_of("/\\");
    if (slash != std::string::npos) name = name.substr(slash + 1);
    const size_t dot = name.find_last_of('.');
    if (dot != std::string::npos) name = name.substr(0, dot);
    return save_directory_ + "/" + name + ".srm";
}

bool RplCore::loadSram()
{
    if (!get_memory_data_ || !get_memory_size_) return false;
    const size_t size = get_memory_size_(RETRO_MEMORY_SAVE_RAM);
    if (size == 0) return false;
    void *data = get_memory_data_(RETRO_MEMORY_SAVE_RAM);
    if (!data) return false;
    std::ifstream in(sramPath(), std::ios::binary);
    if (!in) in.open(sramPath() + ".bak", std::ios::binary);
    if (!in) return false;
    in.read(static_cast<char *>(data), static_cast<std::streamsize>(size));
    if (static_cast<size_t>(in.gcount()) != size) return false;
    log("loadSram " + sramPath() + " size=" + std::to_string(size));
    return true;
}

bool RplCore::copySram(std::vector<uint8_t> &out) const
{
    out.clear();
    if (debug_stage_hook_) debug_stage_hook_(220u); // sram_mem_size
    if (!get_memory_data_ || !get_memory_size_) return false;
    const size_t size = get_memory_size_(RETRO_MEMORY_SAVE_RAM);
    if (size == 0) return false;
    if (debug_stage_hook_) debug_stage_hook_(221u); // sram_mem_data
    const uint8_t *data = static_cast<const uint8_t *>(
        get_memory_data_(RETRO_MEMORY_SAVE_RAM));
    if (!data) return false;
    if (debug_stage_hook_) debug_stage_hook_(222u); // sram_assign
    out.assign(data, data + size);
    return true;
}

bool RplCore::copySramTo(uint8_t *out, size_t capacity, size_t *sizeOut) const
{
    if (!out || !sizeOut || capacity == 0) return false;
    *sizeOut = 0;
    if (!get_memory_data_ || !get_memory_size_) return false;
    if (debug_stage_hook_) debug_stage_hook_(220u); // sram_mem_size
    const size_t size = get_memory_size_(RETRO_MEMORY_SAVE_RAM);
    if (size == 0 || size > capacity) return false;
    if (debug_stage_hook_) debug_stage_hook_(221u); // sram_mem_data
    const uint8_t *data = static_cast<const uint8_t *>(
        get_memory_data_(RETRO_MEMORY_SAVE_RAM));
    if (!data) return false;
    if (debug_stage_hook_) debug_stage_hook_(222u); // sram_memcpy
    memcpy(out, data, size);
    *sizeOut = size;
    return true;
}

bool RplCore::restoreSram(const std::vector<uint8_t> &data)
{
    if (!get_memory_data_ || !get_memory_size_) return false;
    const size_t size = get_memory_size_(RETRO_MEMORY_SAVE_RAM);
    if (size == 0 || data.size() != size) return false;
    void *target = get_memory_data_(RETRO_MEMORY_SAVE_RAM);
    if (!target) return false;
    memcpy(target, data.data(), size);
    return true;
}

bool RplCore::saveSram()
{
    if (!get_memory_data_ || !get_memory_size_) return false;
    const size_t size = get_memory_size_(RETRO_MEMORY_SAVE_RAM);
    if (size == 0) return false;
    void *data = get_memory_data_(RETRO_MEMORY_SAVE_RAM);
    if (!data) return false;
    const std::string path = sramPath();
    const std::string temporary = path + ".tmp";
    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(static_cast<const char *>(data), static_cast<std::streamsize>(size));
    out.close();
    if (!out) {
        std::remove(temporary.c_str());
        log("saveSram failed " + path);
        return false;
    }
    const std::string backup = path + ".bak";
    struct stat oldFile{};
    const bool hadOld = stat(path.c_str(), &oldFile) == 0;
    if (hadOld) {
        std::remove(backup.c_str());
        if (std::rename(path.c_str(), backup.c_str()) != 0) {
            std::remove(temporary.c_str());
            log("saveSram backup failed " + path);
            return false;
        }
    }
    if (std::rename(temporary.c_str(), path.c_str()) != 0) {
        if (hadOld) std::rename(backup.c_str(), path.c_str());
        std::remove(temporary.c_str());
        log("saveSram replace failed " + path);
        return false;
    }
    if (hadOld) std::remove(backup.c_str());
    log("saveSram " + path + " size=" + std::to_string(size));
    return true;
}

bool RplCore::saveState(const std::string &path)
{
    saveSram();
    if (!serialize_size_ || !serialize_) return false;
    const size_t size = serialize_size_();
    if (size == 0) return false;
    std::vector<uint8_t> buf(size);
    if (!serialize_(buf.data(), size)) return false;
#ifdef RETROU_ATARI_MULTI
    if (atari_system_ != "atari2600") {
        const std::string tag = atariStateTag(atari_system_);
        buf.insert(buf.begin(), tag.begin(), tag.end());
    }
#endif
    const bool ok = writeStateFile(path, buf.data(), buf.size());
    log("saveState " + path + " ok=" + (ok ? "1" : "0"));
    return ok;
}

bool RplCore::loadState(const std::string &path)
{
    if (!unserialize_) return false;
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::vector<uint8_t> buf((std::istreambuf_iterator<char>(in)),
                             std::istreambuf_iterator<char>());
    if (buf.empty()) return false;
    size_t offset = 0;
#ifdef RETROU_ATARI_MULTI
    if (!atariStatePayload(atari_system_, buf.data(), buf.size(), offset)) {
        log("loadState rejected incompatible Atari engine tag"); return false;
    }
#endif
    const bool ok = unserialize_(buf.data() + offset, buf.size() - offset);
    log("loadState " + path + " ok=" + (ok ? "1" : "0"));
    return ok;
}

void RplCore::runFrame()
{
    static int frame_count = 0;
    if (frame_count < 3) {
        log("retro_run before " + std::to_string(frame_count));
    }
    if (run_) {
        const auto started = SDL_GetPerformanceCounter();
#ifdef RETROU_FBNEO
        const uint64_t nowUs = static_cast<uint64_t>(started * 1000000.0 / SDL_GetPerformanceFrequency());
        /* En multi-peer cada frame de red debe ejecutar exactamente un paso
         * del core: el reloj real puede devolver 0..3 pasos distintos en host
         * y guest y provocar desync. En local se conserva FrameClock. */
        const unsigned steps = (netplay_active_ && netplay_slot_mode_)
                                   ? 1u
                                   : frame_clock_.due(nowUs, core_fps_);
        for (unsigned step = 0; step < steps; ++step) {
            if (step) {
                if (vpad_sample_seq_) vpad_sample_used_ = vpad_sample_seq_ - 1;
                if (wpad_samples_seq_) wpad_samples_used_ = wpad_samples_seq_ - 1;
            }
            render_enabled_ = step + 1 == steps;
            if (audio_buffer_status_.callback && audio_device_) {
                const unsigned queued = SDL_GetQueuedAudioSize(audio_device_);
                const unsigned capacity = static_cast<unsigned>(audio_device_rate_) * 4u * audio_minimum_ms_ / 1000;
                const unsigned low = static_cast<unsigned>(audio_device_rate_ * 4.0 / core_fps_);
                audio_buffer_status_.callback(SDL_GetAudioDeviceStatus(audio_device_) == SDL_AUDIO_PLAYING,
                    capacity ? std::min(100u, queued * 100u / capacity) : 0, queued < low);
            }
            if (debug_stage_hook_) debug_stage_hook_(201u); // core_run
            run_();
            if (debug_stage_hook_) debug_stage_hook_(202u); // core_after_run
            ++frame_serial_;
        }
        render_enabled_ = true;
#else
        // GBA-PERF-1 (fase 1): el frameskip automatico de mGBA necesita saber
        // como va la cola de audio; sin esto el core lo desactiva.
        if (audio_buffer_status_.callback && audio_device_) {
            const unsigned queued = SDL_GetQueuedAudioSize(audio_device_);
            const unsigned capacity = static_cast<unsigned>(audio_device_rate_) * 4u * audio_minimum_ms_ / 1000;
            const unsigned low = static_cast<unsigned>(audio_device_rate_ * 4.0 / core_fps_);
            audio_buffer_status_.callback(SDL_GetAudioDeviceStatus(audio_device_) == SDL_AUDIO_PLAYING,
                capacity ? std::min(100u, queued * 100u / capacity) : 0, queued < low);
        }
        if (debug_stage_hook_) debug_stage_hook_(201u); // core_run
        run_();
        if (debug_stage_hook_) debug_stage_hook_(202u); // core_after_run
        ++frame_serial_;
#endif
        // GBA-PERF-1: metricas para todos los cores Libretro; solo medicion,
        // la cadencia (frame_clock en FBNeo, 1 retro_run en el resto) no cambia.
        const double ms = (SDL_GetPerformanceCounter() - started) * 1000.0 / SDL_GetPerformanceFrequency();
        perf_run_ms_ += ms; perf_max_ms_ = std::max(perf_max_ms_, ms);
        if (++perf_frames_ == 300) {
            // FBNeo conserva la etiqueta historica que documentan las suites;
            // el resto de cores emite la misma informacion como "perf".
            // Se guarda en RAM: escribir en la SD desde retro_run provocaria
            // justo los tirones que se estan midiendo.
            std::string line;
#ifdef RETROU_FBNEO
            line = "FBNeo timing frames=300 run_avg_ms=" + std::to_string(perf_run_ms_ / 300) +
                " max_ms=" + std::to_string(perf_max_ms_) + " audio_wait_ms=" + std::to_string(perf_audio_wait_ms_) +
                " queued_ms=" + std::to_string(audio_device_ && audio_device_rate_ > 0
                    ? SDL_GetQueuedAudioSize(audio_device_) * 1000.0 / (audio_device_rate_ * 4.0) : 0.0) +
                " audio_drops=" + std::to_string(perf_audio_drops_) +
                " audio_cb_avg_ms=" + std::to_string(perf_audio_cb_ms_ / 300) +
                " audio_cb_max_ms=" + std::to_string(perf_audio_cb_max_ms_);
#else
            line = "perf frames=300 run_avg_ms=" + std::to_string(perf_run_ms_ / 300) +
                " run_max_ms=" + std::to_string(perf_max_ms_) +
                " audio_wait_ms=" + std::to_string(perf_audio_wait_ms_) +
                " queued_ms=" + std::to_string(audio_device_ && audio_device_rate_ > 0
                    ? SDL_GetQueuedAudioSize(audio_device_) * 1000.0 / (audio_device_rate_ * 4.0) : 0.0) +
                " audio_drops=" + std::to_string(perf_audio_drops_) +
                " audio_cb_avg_ms=" + std::to_string(perf_audio_cb_ms_ / 300) +
                " audio_cb_max_ms=" + std::to_string(perf_audio_cb_max_ms_);
#endif
            if (perf_log_.size() >= 4096) perf_log_.erase(perf_log_.begin());
            perf_log_.push_back(std::move(line));
            perf_frames_ = 0; perf_run_ms_ = perf_max_ms_ = perf_audio_wait_ms_ = 0;
            perf_audio_drops_ = 0; perf_audio_cb_ms_ = perf_audio_cb_max_ms_ = 0;
        }
    }
    if (frame_count < 3) {
        log("retro_run after " + std::to_string(frame_count));
        ++frame_count;
    }
}

void RplCore::updateTexture(SDL_Renderer *renderer, SDL_Texture *&texture)
{
    if (!renderer || !frame_data_ || frame_width_ == 0 || frame_height_ == 0) {
        return;
    }

    if (!texture || texture_width_ != frame_width_ || texture_height_ != frame_height_) {
        if (texture) {
            SDL_DestroyTexture(texture);
        }
        texture = SDL_CreateTexture(renderer, sdlFormatFor(pixel_format_),
                                    SDL_TEXTUREACCESS_STREAMING,
                                    static_cast<int>(frame_width_),
                                    static_cast<int>(frame_height_));
        texture_width_ = frame_width_;
        texture_height_ = frame_height_;
        if (texture) {
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
        }
    }

    if (texture) {
        SDL_UpdateTexture(texture, nullptr, frame_data_, static_cast<int>(frame_pitch_));
    }
}

void RplCore::present(SDL_Renderer *renderer, int width, int height) const
{
    SDL_Texture *texture = renderer == tv_ ? tv_texture_ : drc_texture_;
    if (!renderer || !texture || frame_width_ == 0 || frame_height_ == 0) {
        return;
    }

    float frame_aspect = static_cast<float>(frame_width_) / static_cast<float>(frame_height_);
    if (video_aspect_ == 1) frame_aspect = 4.0f / 3.0f;
    else if (video_aspect_ == 2) frame_aspect = 16.0f / 9.0f;
    float screen_aspect = static_cast<float>(width) / static_cast<float>(height);
    int draw_w = width;
    int draw_h = height;

    if (video_scale_ == 1) {
        int sx = static_cast<int>(width) / static_cast<int>(frame_width_);
        int sy = static_cast<int>(height) / static_cast<int>(frame_height_);
        int scale = std::max(1, std::min(sx, sy));
        draw_w = static_cast<int>(frame_width_) * scale;
        draw_h = static_cast<int>(frame_height_) * scale;
    } else if (frame_aspect > screen_aspect) {
        draw_h = static_cast<int>(width / frame_aspect);
    } else {
        draw_w = static_cast<int>(height * frame_aspect);
    }

    SDL_Rect dest{(width - draw_w) / 2, (height - draw_h) / 2, draw_w, draw_h};
    SDL_SetTextureScaleMode(texture, video_filter_ ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
    SDL_RenderCopy(renderer, texture, nullptr, &dest);
}

void RplCore::destroyTextures()
{
    if (tv_texture_) {
        SDL_DestroyTexture(tv_texture_);
        tv_texture_ = nullptr;
    }
    if (drc_texture_) {
        SDL_DestroyTexture(drc_texture_);
        drc_texture_ = nullptr;
    }
    texture_width_ = 0;
    texture_height_ = 0;
}

void RplCore::unload()
{
    setFrontendPaused(true);
    log("RplCore::unload");
    if (loaded_) {
        if (game_loaded_ && unload_game_) {
            saveSram();
            unload_game_();
        }
        game_loaded_ = false;
        netplay_active_ = false; netplay_injected_ = false;
        netplay_sampling_ = false; netplay_repeating_ = false;
        stopAudio();
        log("unload: after stopAudio");
        if (initialized_ && deinit_) {
            deinit_();
        }
        log("unload: after deinit");
        initialized_ = false;
        destroyTextures();
        if (!static_test_) {
            loader_.unload();
        }
        loaded_ = false;
    }
    static_test_ = false;
    if (!content_alias_.empty()) { std::remove(content_alias_.c_str()); content_alias_.clear(); }
    if (!content_alias_bios_.empty()) { std::remove(content_alias_bios_.c_str()); content_alias_bios_.clear(); }

    if (instance_ == this) {
        instance_ = nullptr;
    }
    tv_ = nullptr;
    drc_ = nullptr;
    frame_data_ = nullptr;
    name_.clear();
    log("unload: end");
}

} // namespace retrou
