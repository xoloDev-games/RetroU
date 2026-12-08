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
static uint32_t s_trace_count_base;
static OSTime s_section_start[16], s_section_ticks[16];
static unsigned s_section_calls[16];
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
    s_restore_started = OSGetSystemTime();
}

void new_vi(void)
{
    ++g_bench.vis;
    const int tracing = s_restore_vis < 60 && s_restore_started;
    const OSTime host_begin = tracing ? OSGetSystemTime() : 0;
    if (tracing) {
        ++s_restore_vis;
        if (s_restore_vis == 60 || (!s_trace_baseline &&
            (s_restore_vis == 1 || s_restore_vis == 10 || s_restore_vis == 30)))
            report_restore_timing("sample");
    }
    if (g_ai_stream) ai_stream_tick();
    if (s_host.on_vi && s_host.on_vi(s_host.user, g_bench.vis, s_ports))
        s_stop_requested = 1;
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
static int sampled_section(int section)
{
    return section == COMPILER_SECTION || section == INTERP_SECTION || section == SCREEN_SECTION;
}

void start_section(int section)
{
    if (s_restore_started && s_restore_vis < 60 && sampled_section(section))
        s_section_start[section] = OSGetSystemTime();
}

void end_section(int section)
{
    if (!s_restore_started || !sampled_section(section) || !s_section_start[section]) return;
    s_section_ticks[section] += OSGetSystemTime() - s_section_start[section];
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
        const int failure = file_status ? errno : EINVAL;
        char log_path[512]; snprintf(log_path, sizeof(log_path), "%s/retrou_scan.log", paths->logs);
        FILE *out = fopen(log_path, "a");
        if (out) { fprintf(out, "N64 preflight fallo path=\"%s\" errno=%d (%s)\n", rom_path, failure, strerror(failure)); fclose(out); }
        return -1;
    }
    if (host->on_stage) host->on_stage(host->user, 4);
    if (OSGetCoreId() != OSGetCodegenCore()) return -2;
    if (host->on_stage) host->on_stage(host->user, 5);
    if (n64_report_open(paths->config, paths->logs, paths->shaders)) return -3;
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
    if (!n64_states_init(paths->states)) states_up = 1;
    else report_line("N64: estados no disponibles en esta sesion");
    if (!writer_start()) writer_up = 1;
    if (writer_up && !saves_start(paths->saves, paths->mount)) saves_up = 1;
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
    dynacore = 1;
    stop = 0;
    s_running = 1;
    if (host->on_stage) host->on_stage(host->user, 10);
    report_line("N64: ejecutando region=%c", ROM_HEADER.Country_code);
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
    report_line("N64: detenido tras %u VI", g_bench.vis);
done:
    s_running = 0;
    if (graphics_up) {
        n64_video_begin_loading();
        n64_video_menu_hide();
    }
    if (video_up) {
        // Match RetroU64 teardown: no RSP, audio task or DMA survives the ROM.
        gfx_reset();
        report_line("N64: tareas drenadas puente=%u video=%u", gfx_tasks_posted(), video_tasks_done());
        video_stop();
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
