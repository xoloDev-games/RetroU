#include "n64_engine.h"
#include "n64_report.h"
#include "n64_states.h"
#include "n64_video.h"

#include <gctypes.h>
#include "bench.h"
#include "retrou64_jit.h"
#include "player.h"
#include "report.h"
#include "saves.h"
#include "writer.h"
#include "main/rom.h"
#include "main/ROM-Cache.h"
#include "main/wii64config.h"
#include "r4300/r4300.h"
#include "r4300/ppc/Wrappers.h"
#include "gc_memory/memory.h"
#include "gc_memory/MEM2.h"
#include "gc_memory/tlb.h"

#include <coreinit/codegen.h>
#include <coreinit/core.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>

#ifdef RETROU_RSP_SYNC_DIAGNOSTIC
void rsp_sync_trace_begin(void);
void rsp_sync_trace_end(const char *phase);
unsigned int retrou64_mem_tlb, retrou64_mem_other;
static unsigned s_profile_tlb_start, s_profile_other_start;
enum { TIMING_WINDOW_VIS = 300 };
#else
enum { TIMING_WINDOW_VIS = 60 };
#endif

/* Not64's platform storage and generated-code small-data base. */
char retrou64_mem2[RETROU64_MEM2_SIZE] __attribute__((aligned(64)));
char *retrou64_sda_base;
bench_counters g_bench;

extern long long int reg_cop1_fgr_64[32];
extern unsigned int nextLRU;
extern int noCheckInterrupt;
extern const float two16;
extern double retrou64_cvt_tmp;
extern const double retrou64_cvt_magic;
void format_mempacks(void);
unsigned retrou64_dynarec_reset_for_state(void);

static N64EngineHost s_host;
static uint32_t s_ports[4];
#ifdef RETROU_PROFILE_AUTORUN
#ifdef RETROU_PROFILE_GX2
enum { MULTICORE_AUTORUN_VIS = 2400, PROFILE_SCENE_MARKS = 4 };
#else
enum { MULTICORE_AUTORUN_VIS = 1800, PROFILE_SCENE_MARKS = 2 };
#endif
static unsigned s_pace_underruns;
static unsigned s_pace_audio_count;
static unsigned s_pace_marker_count;
static int s_pace_marker_held;
static struct {
    OSTime tick;
    unsigned vi;
} s_pace_markers[PROFILE_SCENE_MARKS];
static struct {
    OSTime tick;
    unsigned vi, delta;
} s_pace_audio[MULTICORE_AUTORUN_VIS];

void n64_profile_mark_button(int held)
{
    if (held && !s_pace_marker_held && s_pace_marker_count < PROFILE_SCENE_MARKS) {
        s_pace_markers[s_pace_marker_count].tick = OSGetSystemTime();
        s_pace_markers[s_pace_marker_count].vi = g_bench.vis;
        ++s_pace_marker_count;
#ifdef RETROU_PROFILE_GX2
        if (s_pace_marker_count == 1) video_gpu_profile(1);
        if (s_pace_marker_count == PROFILE_SCENE_MARKS) video_gpu_profile(0);
#endif
    }
    s_pace_marker_held = held;
}

static void profile_pace_write(const char *logs)
{
#if defined(RETROU_PROFILE_GFX_WAIT_CAP)
    const char *name = "retrordp-waitcap-pace.bin";
#elif defined(RETROU_PROFILE_GX2_TV_ONLY)
    const char *name = "retrordp-tv-pace.bin";
#elif defined(RETROU_PROFILE_GX2)
    const char *name = "retrordp-dual-pace.bin";
#elif defined(RETROU_PROFILE_AUDIO_CORE0)
    const char *name = "multicore-core0-pace.bin";
#else
    const char *name = "multicore-core2-pace.bin";
#endif
    char path[512];
    const int length = snprintf(path, sizeof(path), "%s/%s", logs, name);
    const int written = length >= 0 && (size_t)length < sizeof(path) && video_pace_write_to(path);
    report_line("MULTICORE-PACE file=%s written=%d ticks_per_second=%llu audio_samples=%u",
                name, written, (unsigned long long)OSSecondsToTicks(1), s_pace_audio_count);
    for (unsigned i = 0; i < s_pace_audio_count; ++i)
        report_line("MULTICORE-AUDIO vi=%u tick=%llu underrun_delta=%u",
                    s_pace_audio[i].vi, (unsigned long long)s_pace_audio[i].tick, s_pace_audio[i].delta);
    for (unsigned i = 0; i < s_pace_marker_count; ++i)
        report_line("MULTICORE-MARK index=%u vi=%u tick=%llu", i + 1, s_pace_markers[i].vi,
                    (unsigned long long)s_pace_markers[i].tick);
}
#endif
static uint32_t s_last_plugin_port0;
static unsigned s_plugin_input_changes;
static int s_plugin_input_seen;
static volatile int s_running;
static volatile int s_stop_requested;
static int s_rumble_allowed[4] = {1, 1, 1, 1};
static int s_rumble_previous[4], s_rumble_traces;
static OSTime s_next_vi;
static OSTime s_restore_started;
static unsigned s_restore_vis;
static OSTime s_restore_pace_ticks;
static OSTime s_restore_host_ticks;
static video_stats_t s_restore_video;
static double s_restore_audio_wait_us;
static double s_rsp_wait_base;
static unsigned s_restore_underruns;
static int s_trace_baseline;

#ifdef RETROU_VR4300_DIAGNOSTIC
#include "r4300/interupt.h"
#include "rsp_lle.h"
#include "vr4300_probe.h"

static void vr4300_rsp_interrupt(void) {}

static int vr4300_run_rsp_probe(void)
{
    static uint32_t sp[8], dpc[8], pc, mi;
    memset(sp, 0, sizeof(sp));
    memset(dpc, 0, sizeof(dpc));
    pc = mi = 0;
    sp[4] = 0x40; /* Enable interrupt on BREAK, with HALT clear. */
    rsp_lle_regs registers = {
        .rdram = rdramb, .dmem = SP_DMEMb, .imem = SP_IMEMb,
        .mi_intr = &mi, .sp_pc = &pc, .check_interrupts = vr4300_rsp_interrupt,
    };
    for (size_t i = 0; i < 8; ++i) {
        registers.sp[i] = &sp[i];
        registers.dpc[i] = &dpc[i];
    }
    memcpy(SP_IMEMb, vr4300_rsp_code, sizeof(vr4300_rsp_code));
    memcpy(SP_DMEMb + 0x100, vr4300_rsp_vectors, sizeof(vr4300_rsp_vectors));
    memset(SP_DMEMb + 0x120, 0xff, 16);
    rsp_lle_init(&registers);
    int status;
    const unsigned long executed = rsp_lle_run(0, 32, 0, &status);
    report_line("VR4300: RSP instrucciones=%lu fin=%d sp_status=%02x mi_intr=%02x",
                executed, status, sp[4], mi);
    for (unsigned i = 0; i < 4; ++i)
        report_line("VR4300 checkpoint index=%u value=%08lx",
                    (unsigned)VR4300_PROBE_DONE + i, SP_DMEM[0x120 / 4 + i]);
    return status == RSP_LLE_BROKE && (sp[4] & 3) == 3 && (mi & 1);
}

#ifndef RETROU_VR4300_FIXED_MODE
static int vr4300_read_mode(const char *config)
{
    char path[512];
    int length = snprintf(path, sizeof(path), "%s/vr4300-mode.txt", config);
    if (length < 0 || (size_t)length >= sizeof(path)) return 0;
    FILE *file = fopen(path, "rb");
    if (!file) return 0;
    char mode[32];
    size_t size = fread(mode, 1, sizeof(mode), file);
    const int complete = feof(file) && !ferror(file);
    fclose(file);
    if (!complete) return 0;
    while (size && (mode[size - 1] == '\r' || mode[size - 1] == '\n')) --size;
    if (size == 7 && !memcmp(mode, "dynarec", size)) return 1;
    if (size == 11 && !memcmp(mode, "interpreter", size)) return 2;
    return 0;
}
#endif
#endif
static uint32_t s_trace_count_base;
static OSTime s_section_start[16], s_section_ticks[16];
static unsigned s_section_calls[16];
#ifdef RETROU_PROFILE_GX2
enum { SPIKE_FIRST_VI = 1380, SPIKE_LAST_VI = 1730 };
typedef struct {
    OSTime begin, end, previous_exit;
    OSTime compile_ticks, interp_ticks;
    unsigned vi, pc;
    double task_us, cpu_wait_us, gpu_wait_us;
} SpikeSample;
static SpikeSample s_spike_samples[SPIKE_LAST_VI - SPIKE_FIRST_VI + 1];
static unsigned s_spike_count;
static OSTime s_spike_prev_begin, s_spike_prev_exit;
static OSTime s_spike_compile_ticks, s_spike_interp_ticks;
static video_stats_t s_spike_prev_video;

static void profile_spike_begin(OSTime now)
{
    video_stats_t video;
    video_stats(&video);
    if (s_spike_prev_begin && now - s_spike_prev_begin >= OSMillisecondsToTicks(25)) {
        const unsigned i = s_spike_count++;
        s_spike_samples[i] = (SpikeSample){
            .begin = s_spike_prev_begin, .end = now, .previous_exit = s_spike_prev_exit,
            .vi = g_bench.vis, .pc = (unsigned)interp_addr,
            .compile_ticks = s_spike_compile_ticks, .interp_ticks = s_spike_interp_ticks,
            .task_us = video.task_us - s_spike_prev_video.task_us,
            .cpu_wait_us = video.cpu_wait_us - s_spike_prev_video.cpu_wait_us,
            .gpu_wait_us = video.gpu_wait_us - s_spike_prev_video.gpu_wait_us,
        };
    }
    s_spike_prev_begin = now;
    s_spike_prev_video = video;
    s_spike_compile_ticks = s_spike_interp_ticks = 0;
}

static void profile_spike_report(void)
{
    report_line("RETRO-RDP spike_profile=1 first_vi=%u last_vi=%u samples=%u",
                (unsigned)SPIKE_FIRST_VI, (unsigned)SPIKE_LAST_VI, s_spike_count);
    for (unsigned i = 0; i < s_spike_count; ++i) {
        const SpikeSample *sample = &s_spike_samples[i];
        report_line("VI-SPIKE vi=%u pc=%08x begin_tick=%llu end_tick=%llu interval_ms=%.2f"
                    " vi_handler_ms=%.2f between_vi_ms=%.2f compile_ms=%.2f interp_ms=%.2f"
                    " gfx_task_ms=%.2f cpu_wait_ms=%.2f gpu_wait_ms=%.2f",
                    sample->vi, sample->pc, (unsigned long long)sample->begin, (unsigned long long)sample->end,
                    OSTicksToMicroseconds(sample->end - sample->begin) / 1000.0,
                    OSTicksToMicroseconds(sample->previous_exit - sample->begin) / 1000.0,
                    OSTicksToMicroseconds(sample->end - sample->previous_exit) / 1000.0,
                    OSTicksToMicroseconds(sample->compile_ticks) / 1000.0,
                    OSTicksToMicroseconds(sample->interp_ticks) / 1000.0,
                    sample->task_us / 1000.0, sample->cpu_wait_us / 1000.0, sample->gpu_wait_us / 1000.0);
    }
}
#endif
static OSTime s_vi_period;

static int setup_sda(void)
{
    struct { const void *p; unsigned n; } values[] = {
        {reg, sizeof(long long) * 34}, {reg_cop0, 4 * 32},
        {reg_cop1_simple, 4 * 32}, {reg_cop1_double, 4 * 32},
        {reg_cop1_fgr_64, 8 * 32}, {&llbit, 4}, {&local_rs32, 4},
        {&FCR31, 4}, {&last_addr, 4}, {&next_interupt, 4},
        {&nextLRU, 4}, {&noCheckInterrupt, 4}, {&two16, 4},
        {&retrou64_cvt_tmp, 8}, {&retrou64_cvt_magic, 8},
    };
    uintptr_t first = UINTPTR_MAX, end = 0;
    for (unsigned i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        uintptr_t at = (uintptr_t)values[i].p;
        if (at < first) first = at;
        if (at + values[i].n > end) end = at + values[i].n;
    }
    if (end - first > 0xFFF0) return -1;
    retrou64_sda_base = (char *)first + 0x8000;
    return 0;
}

static int is_pal(void)
{
    switch (ROM_HEADER.Country_code) {
    case 'D': case 'F': case 'I': case 'P': case 'S': case 'U':
    case 'X': case 'Y': return 1;
    default: return 0;
    }
}

int player_is_pal(void) { return is_pal(); }

void n64_engine_request_stop(void)
{
    s_stop_requested = 1;
    if (s_running) stop = 1;
}

uint32_t input_keys(int port)
{
    if (port == 0 && (!s_plugin_input_seen ||
        (s_ports[0] != s_last_plugin_port0 && s_plugin_input_changes < 32))) {
        report_line("N64 plugin input: port1=%08X vi=%u", s_ports[0], g_bench.vis);
        s_plugin_input_seen = 1;
        if (s_ports[0] != s_last_plugin_port0) ++s_plugin_input_changes;
        s_last_plugin_port0 = s_ports[0];
    }
    return port >= 0 && port < 4 ? s_ports[port] : 0;
}

void retrou64_rumble(int port, int enabled)
{
    if (port >= 0 && port < 4 && s_rumble_previous[port] != !!enabled) {
        if (s_rumble_traces++ < 64)
            report_line("N64 vibracion VI=%u puerto=%d comando=%d permitido=%d", g_bench.vis, port + 1, !!enabled, s_rumble_allowed[port]);
        s_rumble_previous[port] = !!enabled;
    }
    if (s_host.on_rumble) s_host.on_rumble(s_host.user, port, enabled);
}

void n64_engine_set_rumble(int port, int allowed)
{
    if (port < 0 || port >= 4) return;
    s_rumble_allowed[port] = allowed ? 1 : 0;
    if (s_running) player_set_pak(port, s_rumble_allowed[port]);
}

static void report_restore_timing(const char *reason)
{
    video_stats_t video;
    video_stats(&video);
    const unsigned long long elapsed =
        OSTicksToMilliseconds(OSGetSystemTime() - s_restore_started);
    report_line("N64 estado: phase=%s post_vi=%u reason=%s elapsed_ms=%llu gfx=%u/%u frames=%u shown=%u"
                " cpu_video_ms=%.1f gpu_ms=%.1f ax_wait_ms=%.1f pace_ms=%llu host_ms=%llu underruns=%u",
                s_trace_baseline ? "before" : "after", s_restore_vis, reason, elapsed,
                gfx_tasks_posted(), video_tasks_done(),
                video.game_frames - s_restore_video.game_frames,
                video.frames_shown - s_restore_video.frames_shown,
                (video.cpu_wait_us - s_restore_video.cpu_wait_us) / 1000.0,
                (video.gpu_wait_us - s_restore_video.gpu_wait_us) / 1000.0,
                (audio_wait_us() - s_restore_audio_wait_us) / 1000.0,
                (unsigned long long)OSTicksToMilliseconds(s_restore_pace_ticks),
                (unsigned long long)OSTicksToMilliseconds(s_restore_host_ticks),
                audio_underruns() - s_restore_underruns);
    report_line("N64 estado CPU: phase=%s vi=%u count_delta=%u pc=%08x"
                " compile_calls=%u compile_ms=%.1f interp_calls=%u interp_ms=%.1f"
                " rsp_audio_wait_ms=%.1f screen_ms=%.1f",
                s_trace_baseline ? "before" : "after", s_restore_vis,
                (uint32_t)reg_cop0[9] - s_trace_count_base, (unsigned)interp_addr,
                s_section_calls[COMPILER_SECTION],
                OSTicksToMicroseconds(s_section_ticks[COMPILER_SECTION]) / 1000.0,
                s_section_calls[INTERP_SECTION],
                OSTicksToMicroseconds(s_section_ticks[INTERP_SECTION]) / 1000.0,
                (rsp_audio_wait_us() - s_rsp_wait_base) / 1000.0,
                OSTicksToMicroseconds(s_section_ticks[SCREEN_SECTION]) / 1000.0);
}

#ifndef RETROU_VR4300_DIAGNOSTIC
static void begin_timing_window(int baseline)
{
    s_trace_baseline = baseline;
    s_restore_vis = 0;
    s_restore_pace_ticks = 0;
    s_restore_host_ticks = 0;
    memset(s_section_start, 0, sizeof(s_section_start));
    memset(s_section_ticks, 0, sizeof(s_section_ticks));
    memset(s_section_calls, 0, sizeof(s_section_calls));
    video_stats(&s_restore_video);
    s_restore_audio_wait_us = audio_wait_us();
    s_rsp_wait_base = rsp_audio_wait_us();
    s_restore_underruns = audio_underruns();
    s_trace_count_base = reg_cop0[9];
#ifdef RETROU_RSP_SYNC_DIAGNOSTIC
    s_profile_tlb_start = retrou64_mem_tlb;
    s_profile_other_start = retrou64_mem_other;
#endif
    s_restore_started = OSGetSystemTime();
}
#endif

static N64CheatCode s_cheat_codes[1024];
static unsigned s_cheat_count;
static uint32_t s_cheat_gfx_start;

void n64_engine_set_cheats(const N64CheatCode *codes, unsigned count)
{
    if (count > sizeof(s_cheat_codes) / sizeof(s_cheat_codes[0])) count = 0;
    if (count) memcpy(s_cheat_codes, codes, count * sizeof(*codes));
    __atomic_store_n(&s_cheat_count, count, __ATOMIC_RELEASE);
}

static void apply_cheats(void)
{
    /* The boot loader may still be decompressing executable code into RDRAM.
     * Wait until the game has submitted graphics before patching its memory. */
    if (gfx_tasks_posted() == s_cheat_gfx_start) return;
    const unsigned count = __atomic_load_n(&s_cheat_count, __ATOMIC_ACQUIRE);
    for (unsigned i = 0; i < count; ++i) {
        const unsigned type = s_cheat_codes[i].address >> 24;
        const unsigned address = s_cheat_codes[i].address & 0xffffff;
        const bool wide = type == 0x81 || type == 0xa1 || type == 0xd2 || type == 0xd3;
        if (address >= 0x800000 || (wide && (address & 1))) continue;
        const uint16_t current = wide ? (rdramb[address] << 8) | rdramb[address + 1] : rdramb[address];
        uint16_t value = s_cheat_codes[i].value;
        if (!wide) value &= 0xff;
        if (type >= 0xd0 && type <= 0xd3) {
            if ((current == value) != (type == 0xd0 || type == 0xd2)) ++i;
        } else if (current != value) {
            if (wide) {
                rdramb[address] = value >> 8;
                rdramb[address + 1] = value;
            } else rdramb[address] = value;
            invalidate_func(0x80000000 | address);
            invalidate_func(0xa0000000 | address);
        }
    }
}

void new_vi(void)
{
    ++g_bench.vis;
#ifdef RETROU_VR4300_DIAGNOSTIC
    stop = 1;
    return;
#endif
    const int tracing = s_restore_vis < TIMING_WINDOW_VIS && s_restore_started;
    const OSTime host_begin = tracing ? OSGetSystemTime() : 0;
#ifdef RETROU_PROFILE_GX2
    const int spike_window = g_bench.vis >= SPIKE_FIRST_VI && g_bench.vis <= SPIKE_LAST_VI;
    if (spike_window) profile_spike_begin(host_begin ? host_begin : OSGetSystemTime());
#endif
    if (tracing) {
        ++s_restore_vis;
#ifndef RETROU_RSP_SYNC_DIAGNOSTIC
        if (s_restore_vis == 60 || (!s_trace_baseline &&
            (s_restore_vis == 1 || s_restore_vis == 10 || s_restore_vis == 30)))
            report_restore_timing("sample");
#endif
    }
    if (g_ai_stream) ai_stream_tick();
    if (s_host.on_vi && s_host.on_vi(s_host.user, g_bench.vis, s_ports))
        s_stop_requested = 1;
    if (!s_stop_requested && !stop) apply_cheats();
#ifdef RETROU_PROFILE_AUTORUN
    const unsigned underruns = audio_underruns();
    if (underruns != s_pace_underruns && s_pace_audio_count < MULTICORE_AUTORUN_VIS) {
        s_pace_audio[s_pace_audio_count].tick = OSGetSystemTime();
        s_pace_audio[s_pace_audio_count].vi = g_bench.vis;
        s_pace_audio[s_pace_audio_count].delta = underruns - s_pace_underruns;
        ++s_pace_audio_count;
        s_pace_underruns = underruns;
    }
    memset(s_ports, 0, sizeof(s_ports));
#endif
    saves_poll(report_now_us());
    if (s_stop_requested) stop = 1;
    OSTime now = OSGetSystemTime();
    if (tracing) s_restore_host_ticks += now - host_begin;
    s_next_vi += s_vi_period;
    if (s_next_vi > now) {
        OSSleepTicks(s_next_vi - now);
        if (tracing) s_restore_pace_ticks += OSGetSystemTime() - now;
    } else if (now - s_next_vi > 4 * s_vi_period)
        s_next_vi = now;
#ifdef RETROU_RSP_SYNC_DIAGNOSTIC
    if (tracing && s_restore_vis == TIMING_WINDOW_VIS && !s_stop_requested) {
        report_restore_timing("multicore_baseline");
        report_line("MULTICORE end_vi=%u mem_tlb_calls=%u mem_other_calls=%u", g_bench.vis,
                    retrou64_mem_tlb - s_profile_tlb_start,
                    retrou64_mem_other - s_profile_other_start);
        begin_timing_window(1);
    }
#endif
#ifdef RETROU_PROFILE_AUTORUN
    if (g_bench.vis >= MULTICORE_AUTORUN_VIS)
        stop = 1;
#endif
#ifdef RETROU_PROFILE_GX2
    if (spike_window) s_spike_prev_exit = OSGetSystemTime();
#endif
}

void new_frame(void) {}
unsigned player_vis(void) { return g_bench.vis; }
double player_ahead_us(void)
{
    if (!s_running || !s_vi_period) return 0;
    OSTime now = OSGetSystemTime();
    OSTime next = s_next_vi + s_vi_period;
    return next > now ? (double)OSTicksToMicroseconds(next - now) : 0;
}
int player_sync_gfx(void) { return 0; }
int player_sync_before(void) { return 0; }
int player_capturing(void) { return 0; }
void player_capture_start(void) {}
void player_capture_task(uint32_t task) { (void)task; }
void bench_on_gfx_task(void) { ++g_bench.gfx_tasks; }

void retrou64_bad_mem_call(unsigned addr, unsigned value, int count, int type,
                        unsigned pc, int delay)
{
    report_line("N64 memoria: direccion=%08x valor=%08x repeticiones=%d tipo=%d pc=%08x delay=%d",
                addr, value, count, type, pc, delay);
}

void states_write_done(int what, int ok)
{
    if (!ok) report_line("N64 guardado fallido: tipo=%d", what);
}

void DEBUG_print(char *message, int position)
{
    (void)position;
    if (message) report_line("N64 DEBUG: %s", message);
}
void DEBUG_stats(int id, char *info, unsigned type, unsigned adj)
{
    (void)id; (void)info; (void)type; (void)adj;
}
void InitTimer(void) {}
#ifndef RETROU_VR4300_DIAGNOSTIC
static int sampled_section(int section)
{
    return section == COMPILER_SECTION || section == INTERP_SECTION || section == SCREEN_SECTION;
}
#endif

void start_section(int section)
{
#ifdef RETROU_VR4300_DIAGNOSTIC
    if (section == COMPILER_SECTION)
#else
    if (s_restore_started && s_restore_vis < TIMING_WINDOW_VIS && sampled_section(section))
#endif
        s_section_start[section] = OSGetSystemTime();
}

void end_section(int section)
{
#ifdef RETROU_VR4300_DIAGNOSTIC
    if (section != COMPILER_SECTION || !s_section_start[section]) return;
#else
    if (!s_restore_started || !sampled_section(section) || !s_section_start[section]) return;
#endif
    const OSTime elapsed = OSGetSystemTime() - s_section_start[section];
    s_section_ticks[section] += elapsed;
#ifdef RETROU_PROFILE_GX2
    if (g_bench.vis >= SPIKE_FIRST_VI && g_bench.vis < SPIKE_LAST_VI) {
        if (section == COMPILER_SECTION) s_spike_compile_ticks += elapsed;
        if (section == INTERP_SECTION) s_spike_interp_ticks += elapsed;
    }
#endif
    s_section_start[section] = 0;
    ++s_section_calls[section];
}
void refresh_stat(void) {}

int n64_engine_play(const char *rom_path, const N64EnginePaths *paths, const N64EngineHost *host)
{
    uintptr_t caller_sda;
    __asm__ volatile("mr %0,13" : "=r"(caller_sda));
    if (host && host->on_stage) host->on_stage(host->user, 2);
    struct stat st;
    if (!rom_path || !paths || !host || !host->on_vi ||
        !rom_path[0])
        return -1;
    if (host->on_stage) host->on_stage(host->user, 3);
    const int file_status = stat(rom_path, &st);
    if (file_status || st.st_size <= 0x1000 || st.st_size > UINT32_MAX) {
#if defined(RETROU_VR4300_DIAGNOSTIC) || defined(RETROU_RSP_SYNC_DIAGNOSTIC)
        const int failure = file_status ? errno : EINVAL;
        char log_path[512]; snprintf(log_path, sizeof(log_path), "%s/retrou_scan.log", paths->logs);
        FILE *out = fopen(log_path, "a");
        if (out) { fprintf(out, "N64 preflight fallo path=\"%s\" errno=%d (%s)\n", rom_path, failure, strerror(failure)); fclose(out); }
#endif
        return -1;
    }
    if (host->on_stage) host->on_stage(host->user, 4);
    if (OSGetCoreId() != OSGetCodegenCore()) return -2;
    if (host->on_stage) host->on_stage(host->user, 5);
    if (n64_report_open(paths->config, paths->logs, paths->shaders)) return -3;
#ifdef RETROU_VR4300_DIAGNOSTIC
#ifdef RETROU_VR4300_FIXED_MODE
    const int mode = RETROU_VR4300_FIXED_MODE;
#else
    const int mode = vr4300_read_mode(paths->config);
    if (!mode) {
        report_line("VR4300: vr4300-mode.txt debe contener interpreter o dynarec");
        n64_report_close();
        return -9;
    }
#endif
#endif
    if (host->on_stage) host->on_stage(host->user, 6);
    report_line("N64: inicio ROM=%s bytes=%lu", rom_path, (unsigned long)st.st_size);
    s_host = *host;
    memset(s_ports, 0, sizeof(s_ports));
    s_last_plugin_port0 = 0;
    s_plugin_input_changes = 0;
    s_plugin_input_seen = 0;
    memset(&g_bench, 0, sizeof(g_bench));
    s_running = s_stop_requested = 0;
    s_restore_started = 0;
    s_restore_vis = 0;
    int result = -4, graphics_up = 0, audio_up = 0;
    int cpu_up = 0, memory_up = 0, saves_up = 0, writer_up = 0, states_up = 0;
    int rom_opened = 0, video_up = 0;
#ifdef RETROU_RSP_SYNC_DIAGNOSTIC
    int trace_started = 0;
#endif
    unsigned gfx_core = OSGetCodegenCore() == 1 ? 2 : 1;
    report_line("N64: iniciando hilo grafico core=%u", gfx_core);
    if (video_thread_start(gfx_core)) goto done;
    graphics_up = 1;
    if (host->on_stage) host->on_stage(host->user, 7);
    report_line("N64: hilo grafico listo");
    if (retrou64_jit_init() || setup_sda()) goto done;
    if (host->on_stage) host->on_stage(host->user, 8);
    report_line("N64: JIT y SDA listos");
    __asm__ volatile("mr 13,%0" : : "r"(retrou64_sda_base));
    if (audio_start()) report_line("N64: audio no disponible");
    else audio_up = 1;
    fileBrowser_file file;
    memset(&file, 0, sizeof(file));
    snprintf(file.name, sizeof(file.name), "%s", rom_path);
    file.size = (unsigned)st.st_size;
    format_mempacks();
    tlb_mem2_init();
    report_line("N64: memoria de cartucho lista");
    rom_opened = 1;
    if (rom_read(&file)) { result = -5; goto done; }
    if (host->on_stage) host->on_stage(host->user, 9);
    report_line("N64: ROM leida");
    if (init_memory()) { result = -6; goto done; }
    memory_up = 1;
    s_rumble_traces = 0;
    memset(s_rumble_previous, 0, sizeof(s_rumble_previous));
    player_plugins_init();
    player_set_paks(s_rumble_allowed);
    count_per_op = 2;
    cpu_init();
    cpu_up = 1;
    report_line("N64: CPU lista");
#if !defined(RETROU_VR4300_DIAGNOSTIC) && !defined(RETROU_RSP_SYNC_DIAGNOSTIC)
    if (!n64_states_init(paths->states)) states_up = 1;
    else report_line("N64: estados no disponibles en esta sesion");
    if (!writer_start()) writer_up = 1;
    if (writer_up && !saves_start(paths->saves, paths->mount)) saves_up = 1;
#endif
    report_line("N64: iniciando video");
    if (video_start()) { result = -7; goto done; }
    video_up = 1;
    report_line("N64: video listo");
    report_line("N64: tareas graficas puente=%u video=%u", gfx_tasks_posted(), video_tasks_done());
    if (gfx_tasks_posted() != video_tasks_done()) {
        report_line("N64: inicio cancelado por contadores graficos desincronizados");
        result = -8;
        goto done;
    }
    s_vi_period = OSSecondsToTicks(1) / (is_pal() ? 50 : 60);
    s_next_vi = OSGetSystemTime();
#ifdef RETROU_VR4300_DIAGNOSTIC
    dynacore = mode;
    // The game boot starts Count at 0x5000, already beyond the first VI.
    // Give the synthetic boot program a full interval before the stop at VI.
    Count = 0;
    init_interupt();
    for (size_t i = 0; i < sizeof(vr4300_probe) / sizeof(vr4300_probe[0]); ++i)
        SP_DMEM[0x40 / 4 + i] = vr4300_probe[i];
    for (size_t i = 0; i < sizeof(vr4300_probe_refill) / sizeof(vr4300_probe_refill[0]); ++i)
        rdram[i] = vr4300_probe_refill[i];
    for (size_t i = 0; i < sizeof(vr4300_probe_handler) / sizeof(vr4300_probe_handler[0]); ++i)
        rdram[VR4300_PROBE_VECTOR / 4 + i] = vr4300_probe_handler[i];
    for (size_t i = 0; i < sizeof(vr4300_probe_tlb) / sizeof(vr4300_probe_tlb[0]); ++i)
        rdram[VR4300_PROBE_TLB_HANDLER / 4 + i] = vr4300_probe_tlb[i];
    for (size_t i = 0; i < sizeof(vr4300_probe_code) / sizeof(vr4300_probe_code[0]); ++i)
        rdram[VR4300_PROBE_CODE / 4 + i] = vr4300_probe_code[i];
    for (size_t i = 0; i <= VR4300_PROBE_DONE; ++i)
        rdram[VR4300_PROBE_OFFSET / 4 + i] = 0;
    rdram[0x4000 / 4] = 0x13579bdf;
    rdram[0x4004 / 4] = 0x2468ace0;
    rdram[0x4008 / 4] = rdram[0x400c / 4] = 0;
    rdram[0x413c / 4] = 0xffffffff;
    rdram[0x10a0 / 4] = rdram[0x10a4 / 4] = 0;
    if (host->on_stage) host->on_stage(host->user, 10);
    report_line("VR4300: count inicial=%lu primer VI=%lu", Count, next_vi);
    report_line("VR4300: reinicio_tablas=en_bloque");
    report_line("VR4300 begin suite=boot-v7 mode=%s rom=%08x:%08x",
                mode == 1 ? "dynarec" : "interpreter", ROM_HEADER.CRC1, ROM_HEADER.CRC2);
    s_section_start[COMPILER_SECTION] = 0;
    s_section_ticks[COMPILER_SECTION] = 0;
    s_section_calls[COMPILER_SECTION] = 0;
    const OSTime probe_start = OSGetSystemTime();
    go();
    const unsigned blocks = s_section_calls[COMPILER_SECTION];
    const unsigned long long compile_us = OSTicksToMicroseconds(s_section_ticks[COMPILER_SECTION]);
    const unsigned long long elapsed_us = OSTicksToMicroseconds(OSGetSystemTime() - probe_start);
    report_line("VR4300: JIT compilaciones=%u compile_us=%llu total_us=%llu",
                blocks, compile_us, elapsed_us);
    report_line("VR4300: SI count_antes=%lu count_irq=%lu",
                rdram[0x10a0 / 4], rdram[0x10a4 / 4]);
    const unsigned long *signature = &rdram[VR4300_PROBE_OFFSET / 4];
    for (size_t i = 0; i < VR4300_PROBE_DONE; ++i)
        report_line("VR4300 checkpoint index=%u value=%08lx", (unsigned)i, signature[i]);
    const int rsp_passed = vr4300_run_rsp_probe();
    const int completed = g_bench.vis == 1 && signature[VR4300_PROBE_DONE] == VR4300_PROBE_MAGIC && rsp_passed;
    report_line("VR4300 end vi=%u signature=%08lx", g_bench.vis, signature[VR4300_PROBE_DONE]);
    result = completed ? 0 : -10;
#else
    dynacore = 1;
#ifdef RETROU_RSP_SYNC_DIAGNOSTIC
    rsp_sync_trace_begin();
    trace_started = 1;
    report_line("MULTICORE cpu_core=%u gfx_core=%u jit_heap_bytes=%u backing_bytes=%u window_vi=%u",
                OSGetCoreId(), gfx_core, retrou64_jit_heap_size(),
                (unsigned)RETROU64_MEM2_SIZE, (unsigned)TIMING_WINDOW_VIS);
#ifdef RETROU_PROFILE_AUTORUN
    report_line("MULTICORE workload=boot_no_input limit_vi=%u", (unsigned)MULTICORE_AUTORUN_VIS);
#ifdef RETROU_PROFILE_GX2
    s_spike_count = 0;
    s_spike_prev_begin = s_spike_prev_exit = 0;
#ifdef RETROU_PROFILE_GFX_WAIT_CAP
    report_line("RETRO-RDP gfx_wait_cap_us=1000");
#endif
#ifdef RETROU_PROFILE_GX2_TV_ONLY
    report_line("RETRO-RDP output=tv_only");
#else
    report_line("RETRO-RDP output=tv_gamepad");
#endif
#endif
    s_pace_audio_count = 0;
    s_pace_marker_count = 0;
    s_pace_marker_held = 1; /* Ignore A held from opening the ROM. */
    s_pace_underruns = audio_underruns();
    video_pace_start();
#endif
#endif
    stop = 0;
    s_running = 1;
    if (host->on_stage) host->on_stage(host->user, 10);
    report_line("N64: ejecutando region=%c", ROM_HEADER.Country_code);
    s_cheat_gfx_start = gfx_tasks_posted();
#ifdef RETROU_PROFILE_GX2
    n64_report_capture_begin();
#endif
    begin_timing_window(1);
    for (;;) {
        if (!n64_states_load_pending()) go();
        if (s_restore_started && s_restore_vis < 60)
            report_restore_timing("dispatch_exit");
        s_restore_started = 0;
        if (s_stop_requested || !n64_states_load_pending()) break;
        n64_video_state_restore_begin();
        gfx_reset();
        const int restored = n64_states_apply_load() == 0;
        if (restored)
            report_line("N64 estado: dynarec_cache_reset blocks=%u", retrou64_dynarec_reset_for_state());
        n64_video_state_restore_end();
        s_next_vi = OSGetSystemTime();
        stop = 0;
        // Re-enter the host pause before executing restored instructions. A
        // second load can be requested here without entering go() in between.
        if (s_host.on_vi && s_host.on_vi(s_host.user, g_bench.vis, s_ports)) break;
        if (restored) begin_timing_window(0);
    }
    s_running = 0;
    result = 0;
#ifdef RETROU_PROFILE_GX2
    n64_report_capture_end();
#endif
    report_line("N64: detenido tras %u VI", g_bench.vis);
#ifdef RETROU_RSP_SYNC_DIAGNOSTIC
    rsp_sync_trace_end("play");
#endif
#ifdef RETROU_PROFILE_GX2
    video_gpu_profile(0);
    profile_spike_report();
    if (s_pace_marker_count == PROFILE_SCENE_MARKS) {
        char gpu_report[640];
        video_gpu_profile_report(gpu_report, sizeof(gpu_report));
        report_line("RETRO-RDP scan_profile=v3 %s", gpu_report[0] ? gpu_report : "GPU profile unavailable");
    } else {
        report_line("RETRO-RDP GPU profile incomplete: scene_marks=%u", s_pace_marker_count);
    }
#endif
#endif
done:
    s_running = 0;
    if (graphics_up) {
        n64_video_begin_loading();
        n64_video_menu_hide();
    }
    if (video_up) {
        // Match RetroU64 teardown: no RSP, audio task or DMA survives the ROM.
        gfx_reset();
#ifdef RETROU_RSP_SYNC_DIAGNOSTIC
        if (trace_started) rsp_sync_trace_end("drain");
#endif
        report_line("N64: tareas drenadas puente=%u video=%u", gfx_tasks_posted(), video_tasks_done());
        video_stop();
#ifdef RETROU_PROFILE_AUTORUN
        if (trace_started) profile_pace_write(paths->logs);
#endif
    }
    if (states_up) n64_states_finish();
    if (saves_up) saves_stop();
    if (writer_up) writer_stop();
    if (cpu_up) cpu_deinit();
    if (memory_up) free_memory();
    if (rom_opened) ROMCache_deinit();
    if (audio_up) {
        unsigned pushed, dropped, rate;
        int playing;
        audio_stop();
        audio_debug(&pushed, &dropped, &rate, &playing);
        report_line("N64 AX: rate=%u pushed=%u dropped=%u underruns=%u includes_pause=1",
                    rate, pushed, dropped, audio_underruns());
    }
    if (graphics_up) {
        video_thread_stop();
        n64_video_release();
    }
    report_line("N64: fin resultado=%d", result);
    report_save();
    n64_report_close();
    memset(&s_host, 0, sizeof(s_host));
    // r13 is callee-saved. The generated-code SDA must not escape this thread entry.
    __asm__ volatile("mr 13,%0" : : "r"(caller_sda));
    return result;
}
