#include "n64_video.h"
#include "video_layout.hpp"
#include <atomic>

#include "gx2/gx2_renderer.hpp"
#include "gx2/gx2_text.hpp"
#include "gx2/gx2_image.hpp"
#include "video_ui.h"
#include "report.h"

#include <coreinit/cache.h>
#include <proc_ui/procui.h>
#include <whb/gfx.h>
#include <gx2/display.h>
#include <coreinit/memdefaultheap.h>
#include <gx2/context.h>
#include <gx2/draw.h>
#include <gx2/event.h>
#include <gx2/mem.h>
#include <gx2/state.h>
#include <gx2/surface.h>
#include <gx2/swap.h>
#include <gx2/texture.h>
#include <cstring>
#include <algorithm>
#include <string>
#include <mutex>

extern const unsigned char _binary_n64_png_start[];
extern const unsigned char _binary_n64_png_end[];
extern const unsigned char _binary_ui_ttf_start[];
extern const unsigned char _binary_ui_ttf_end[];
namespace gx2 { void restoreState(); }

// WHB registers the same foreground callbacks on every GX2 init but its
// shutdown does not remove them. Later HOME events must not run GX2 release
// again after the first callback has already released the foreground buffers.
extern "C" void __real_ProcUIRegisterCallback(ProcUICallbackType, ProcUICallback, void *, uint32_t);
extern "C" void __wrap_ProcUIRegisterCallback(ProcUICallbackType type, ProcUICallback callback,
                                               void *param, uint32_t priority)
{
    struct Entry { ProcUICallbackType type; ProcUICallback callback; void *param; uint32_t priority; };
    static Entry entries[32];
    static unsigned count;
    for (unsigned i = 0; i < count; ++i)
        if (entries[i].type == type && entries[i].callback == callback &&
            entries[i].param == param && entries[i].priority == priority) return;
    if (count < 32) entries[count++] = {type, callback, param, priority};
    __real_ProcUIRegisterCallback(type, callback, param, priority);
}

static bool s_loading;
extern "C" void __real_GX2SetTVEnable(BOOL);
extern "C" void __real_GX2SetDRCEnable(BOOL);
extern "C" void __wrap_GX2SetTVEnable(BOOL enabled) { __real_GX2SetTVEnable(s_loading ? FALSE : enabled); }
extern "C" void __wrap_GX2SetDRCEnable(BOOL enabled) { __real_GX2SetDRCEnable(s_loading ? FALSE : enabled); }
extern "C" void n64_video_begin_loading() {
    s_loading = true;
    __real_GX2SetTVEnable(FALSE);
    __real_GX2SetDRCEnable(FALSE);
}
extern "C" void n64_video_end_loading() { s_loading = false; }

namespace {
GX2ContextState *s_copy_context;
GX2ColorBuffer s_shaped[2]; // TV and GamePad may need different integer canvases.
std::atomic<uint32_t> s_video_options{0};
std::atomic<unsigned> s_video_quality{1};
struct LayoutTrace { uint32_t sourceW = 0, sourceH = 0, screenW = 0, screenH = 0, options = ~0u; };
LayoutTrace s_layout_trace[2];
std::mutex s_state_restore_mutex;
int s_slot_generation = -1;
bool s_menu_ready = false;
retrou::gx2::Texture s_pad = -1;
bool s_menu_drawn = false;
retrou::gx2::Texture s_slot_textures[4] = {-1, -1, -1, -1};
bool copy_context();

void loadSlotTextures(const N64MenuView &view)
{
    using namespace retrou::gx2;
    auto *rgba = static_cast<uint8_t *>(MEMAllocFromDefaultHeapEx(160 * 120 * 4, 64));
    if (!rgba) return;
    for (int slot = 0; slot < 4; ++slot) {
        if (!view.slot_thumbnails[slot]) {
            if (s_slot_textures[slot] >= 0) destroyTexture(s_slot_textures[slot]);
            s_slot_textures[slot] = -1;
            continue;
        }
        for (int i = 0; i < 160 * 120; ++i) {
            const uint16_t color = view.slot_thumbnails[slot][i];
            rgba[i * 4] = static_cast<uint8_t>(((color >> 11) & 31) * 255 / 31);
            rgba[i * 4 + 1] = static_cast<uint8_t>(((color >> 5) & 63) * 255 / 63);
            rgba[i * 4 + 2] = static_cast<uint8_t>((color & 31) * 255 / 31);
            rgba[i * 4 + 3] = 255;
        }
        if (s_slot_textures[slot] >= 0) updateTexture(s_slot_textures[slot], rgba);
        else s_slot_textures[slot] = createTexture(160, 120, rgba);
    }
    MEMFreeToDefaultHeap(rgba);
}

void captureThumbOnGraphicsCore(void *argument)
{
    auto *out = static_cast<uint16_t *>(argument);
    std::memset(out, 0, 160 * 120 * sizeof(uint16_t));
    GX2ColorBuffer *frame = video_last_frame();
    if (!frame || !copy_context()) return;
    GX2Surface linear = frame->surface;
    linear.use = GX2_SURFACE_USE_TEXTURE;
    linear.tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
    linear.image = nullptr;
    GX2CalcSurfaceSizeAndAlignment(&linear);
    linear.image = MEMAllocFromDefaultHeapEx(linear.imageSize, linear.alignment);
    if (!linear.image) return;
    GX2SetContextState(s_copy_context);
    GX2CopySurface(&frame->surface, 0, 0, &linear, 0, 0);
    GX2DrawDone();
    DCInvalidateRange(linear.image, linear.imageSize);
    const uint32_t width = linear.width, height = linear.height;
    const uint32_t cropWidth = width < height * 4 / 3 ? width : height * 4 / 3;
    const uint32_t cropHeight = height < width * 3 / 4 ? height : width * 3 / 4;
    const uint32_t left = (width - cropWidth) / 2;
    const uint32_t top = (height - cropHeight) / 2;
    const auto *rgba = static_cast<const uint8_t *>(linear.image);
    for (uint32_t y = 0; y < 120; ++y)
        for (uint32_t x = 0; x < 160; ++x) {
            const uint32_t sx = left + x * cropWidth / 160;
            const uint32_t sy = top + y * cropHeight / 120;
            const uint8_t *p = rgba + (static_cast<size_t>(sy) * linear.pitch + sx) * 4;
            out[y * 160 + x] = static_cast<uint16_t>((p[0] >> 3) << 11 |
                                  (p[1] >> 2) << 5 | (p[2] >> 3));
        }
    MEMFreeToDefaultHeap(linear.image);
    gx2::restoreState();
}

retrou::gx2::Color menuColor(const uint8_t rgba[4])
{
    return {rgba[0], rgba[1], rgba[2], rgba[3]};
}

void menuOnGraphicsCore(void *argument)
{
    using namespace retrou::gx2;
    const auto &view = *static_cast<const N64MenuView *>(argument);
    s_menu_drawn = false;
    if (!s_menu_ready) {
        video_set_hold(true);
        s_pad = -1;
        if (!attach()) {
            video_set_hold(false);
            report_line("N64: no se pudo adjuntar el renderizador del menu");
            return;
        }
        if (!text::loadFont(_binary_ui_ttf_start,
                            static_cast<size_t>(_binary_ui_ttf_end - _binary_ui_ttf_start))) {
            shutdown();
            video_set_hold(false);
            gx2::restoreState();
            report_line("N64: no se pudo cargar la fuente del menu");
            return;
        }
        const char *labels[] = {"MENU", "Continuar", "Guardar estado", "Cargar estado",
                                "Controles", "Reiniciar", "Salir del juego", "Cerrar aplicación",
                                "A  Aceptar    B  Volver",
                                "Slot 1", "Slot 2", "Slot 3", "Slot 4",
                                "Los controles se configuran en Ajustes"};
        for (const char *label : labels) text::prewarm(label, 20);
        text::prewarm("MENU", 26);
        text::prewarm("Guardar estado", 26);
        text::prewarm("Cargar estado", 26);
        text::prewarm("Controles", 26);
        text::prewarm("Volviendo a la biblioteca...", 26);
        text::prewarm("Reiniciando...", 26);
        text::prewarm("A  Aceptar    B  Volver", 15);
        text::prewarm("No se pudo guardar el estado", 18);
        s_menu_ready = true;
        s_slot_generation = -1;
    }
    if (view.thumbnail_generation != s_slot_generation) {
        GX2DrawDone();
        loadSlotTextures(view);
        s_slot_generation = view.thumbnail_generation;
    }
    setOutputMode(view.output_mode);
    const Color white{255, 255, 255, 255};
    const Color muted{148, 163, 184, 255};
    const Color panel{21, 27, 40, 245};
    const Color accent = menuColor(view.accent);
    beginFrame(menuColor(view.background));
    drawGradient(0, 0, 1280, 720, menuColor(view.background_top),
                 menuColor(view.background));
    if (view.page == 0) {
        drawRoundRect(390, 150, 500, 504, 18, panel);
        text::drawText(view.online_mode ? (view.online_mode == 1 ? "MENU ONLINE (HOST)" : "MENU ONLINE") : "MENU",
                       430, 200, 26, white);
        const char *defaults[] = {"Continuar", "Guardar estado", "Cargar estado",
                                  "Ajustes", "Trucos", "Reiniciar", "Salir del juego", "Cerrar aplicación"};
        for (int i = 0; i < 8; ++i) {
            const char *label = (view.online_mode && view.item_labels[i][0]) ? view.item_labels[i] : defaults[i];
            const bool hiddenOnline = view.online_mode && (i == 5 && !view.item_labels[5][0]);
            text::drawText(label, 430, 270 + i * 44, 20,
                           hiddenOnline ? Color{90, 98, 112, 255} :
                           (i == view.selected ? accent : muted));
        }
        text::drawText("A  Aceptar    B  Volver", 430, 625, 15, muted);
    } else if (view.page == 11 || view.page == 12) {
        drawRoundRect(250, 100, 780, 520, 18, panel);
        text::drawText(view.online_title[0] ? view.online_title : (view.page == 12 ? "Expulsar invitado" : "Sala online"),
                       300, 132, 26, white);
        const int count = std::max(0, std::min(8, view.online_line_count));
        for (int i = 0; i < count; ++i) {
            const bool selected = view.page == 12 && i == view.online_selected;
            if (selected) drawRoundRect(285, 185 + i * 46, 710, 40, 8, Color{245, 217, 127, 40});
            const auto line = text::fitText(view.online_lines[i], 20, 680);
            text::drawText(line.c_str(), 305, 192 + i * 46, 20, selected ? white : muted);
        }
        if (view.online_hint[0])
            text::drawText(view.online_hint, 300, 592, 16, accent);
        else
            text::drawText(view.page == 12 ? "A  EXPULSAR    B  VOLVER" : "A/B  VOLVER", 300, 592, 16, accent);
    } else if (view.page == 9) {
        drawRoundRect(286, 120, 708, 480, 18, panel);
        text::drawText("Trucos", 320, 150, 25, white);
        for (int i = 0; i < view.cheat_count; ++i) {
            const auto line = text::fitText(view.cheat_lines[i], 20, 620);
            text::drawText(line.c_str(), 320, 210 + i * 44, 20,
                           i == view.cheat_selected ? accent : muted);
        }
        text::drawText("A  Seleccionar    B  Volver", 320, 501, 16, muted);
    } else if (view.page == 4 || view.page == 10) {
        text::drawText(view.page == 10 ? "Reiniciando..." : "Volviendo a la biblioteca...",
                       370, 330, 26, white);
    } else if (view.page == 6 || view.page == 7) {
        text::drawText(view.page == 7 ? "Orden de mandos" : "Controles", 48, 22, 36, white);
        text::drawText(view.page == 7 ? "Pulsa A en cada mando para unirte una sola vez" :
            "Elige un puerto y pulsa A en el mando que quieras asignar", 50, 78, 17, muted);
        for (int port = 0; port < 4; ++port) {
            const float x = 70 + port * 295;
            const bool selected = port == view.control_port;
            if (selected) drawRoundRect(x - 3, 147, 261, 286, 20, white);
            drawRoundRect(x, 150, 255, 280, 18, panel);
            if (view.control_row == port && view.page == 6) drawRoundRect(x, 424, 255, 5, 2, accent);
            text::drawText(("Mando " + std::to_string(port + 1)).c_str(), x + 25, 176, 27, white);
            const int device = view.devices[port];
            const bool connected = device >= 0 && (view.connected_devices & (1u << device));
            if (connected) {
                drawRoundRect(x + 62, 225, 130, 68, 17, white);
                drawRoundRect(x + 90, 238, 74, 42, 5, muted);
            }
            text::drawText(text::fitText(view.device_labels[port], 21, 205).c_str(), x + 25, 333, 21, connected ? white : muted);
            if (view.page == 6 && view.control_row == port) text::drawText("A  ASIGNAR", x + 25, 391, 15, accent);
        }
        if (view.page == 6) {
            const int rows[] = {5, 4}; const char *labels[] = {"Mapear botones", "Cambiar orden"};
            for (int i = 0; i < 2; ++i) {
                const float x = 70 + i * 590;
                drawRoundRect(x, 458, 550, 66, 12, view.control_row == rows[i] ? Color{70,70,55,255} : panel);
                text::drawText(labels[i], x + 26, 474, 22, view.control_row == rows[i] ? white : muted);
            }
            drawRoundRect(70, 540, 1140, 60, 12, view.control_row == 6 ? Color{70,70,55,255} : panel);
            text::drawText(view.rumble_label, 96, 554, 22, view.control_row == 6 ? white : muted);
        } else text::drawText(("Asignados " + std::to_string(view.order_joined) + "/" + std::to_string(view.order_needed)).c_str(), 70, 485, 24, accent);
        text::drawText("A  ELEGIR    IZQ/DER  CAMBIAR    B  ATRAS", 50, 679, 15, muted);
    } else if (view.page == 3) {
        text::drawText("Mapear botones", 48, 22, 36, white);
        text::drawText(view.map_device ? "Dispositivo: Mando Pro / Classic  (L/R cambia)" : "Dispositivo: GamePad  (L/R cambia)", 50, 78, 17, muted);
        const int first = std::max(0, std::min(14, view.control_row - 3));
        for (int i = 0; i < 4; ++i) {
            const int row = first + i; const float y = 140 + i * 64;
            if (row == view.control_row) drawRoundRect(38, y - 6, 870, 54, 8, Color{245,217,127,40});
            text::drawText(text::fitText(view.control_lines[row], 23, 835).c_str(), 60, y + 6, 23, row == view.control_row ? white : muted);
        }
        if (s_pad < 0) s_pad = retrou::gx2::image::loadFromMemory(_binary_n64_png_start, _binary_n64_png_end - _binary_n64_png_start);
        drawTexture(s_pad, 930, 180, 320, 320.0f * 469 / 610);
        const auto &sp = view.pad_spots[view.control_row]; const float scale = 320.0f / 610;
        if (sp[2] > 0) drawRoundRect(930+(sp[0]-sp[2])*scale,180+(sp[1]-sp[2])*scale,sp[2]*2*scale,sp[2]*2*scale,sp[2]*scale,Color{64,230,96,170});
        if (view.control_row == 2 || view.control_row == 8 || view.control_row == 9)
            text::drawText(view.control_row == 2 ? "Z: gatillo trasero" : view.control_row == 8 ? "L: hombro izquierdo" : "R: hombro derecho", 930, 455, 15, muted);
        if (view.capture) text::drawText((std::string(view.capture == 2 ? "Suelta y pulsa para anadir: " : "Suelta y pulsa el nuevo boton: ") + std::to_string(view.capture_seconds)).c_str(), 60, 490, 22, accent);
        text::drawText("A CAMBIAR   Y ANADIR   X DESASIGNAR   - REINICIAR   L/R DISPOSITIVO   + PERFILES   B VOLVER", 28, 679, 15, muted);
    } else if (view.page == 8) {
        text::drawText("Perfiles del mando", 48, 22, 36, white);
        for (int slot = 0; slot < 3; ++slot) {
            const float y = 190 + slot * 95;
            drawRoundRect(280, y, 720, 65, 10, slot == view.profile_slot ? Color{245,217,127,40} : panel);
            text::drawText(("Perfil " + std::to_string(slot + 1)).c_str(), 315, y + 15, 24, slot == view.profile_slot ? white : muted);
        }
        text::drawText(view.status, 315, 500, 20, accent);
        text::drawText("A CARGAR   Y GUARDAR   B VOLVER", 28, 679, 16, muted);
    } else {
        drawRoundRect(290, 110, 700, 500, 18, panel);
        const char *title = view.page == 1 ? "Guardar estado" :
                            view.page == 2 ? "Cargar estado" : view.page == 5 ? "Ajustes" : "Controles";
        text::drawText(title, 330, 138, 26, white);
        if (view.page == 3 || view.page == 5) {
            const std::string heading = "Mando " + std::to_string(view.control_port + 1) +
                                        "    IZQ/DER  Cambiar mando";
            text::drawText(view.page == 5 ? view.rom_title : heading.c_str(), 330, 190, 18, accent);
            const int first = view.page == 5 ? 0 : std::max(0, std::min(11, view.control_row - 3));
            const int rowCount = view.page == 5 ? 6 : 7;
            for (int i = 0; i < rowCount; ++i) {
                const int row = first + i;
                const float y = 240 + i * 43;
                if (row == view.control_row)
                    drawRoundRect(315, y - 7, 650, 36, 8, Color{245, 217, 127, 40});
                text::drawText(view.control_lines[row], 330, y, 17,
                               row == view.control_row ? white : muted);
            }
        } else {
            const char *slots[] = {"Slot 1", "Slot 2", "Slot 3", "Slot 4"};
            for (int i = 0; i < 4; ++i) {
                const float y = 205 + i * 88;
                if (i == view.slot)
                    drawRoundRect(315, y - 10, 650, 78, 10, Color{245, 217, 127, 40});
                if (s_slot_textures[i] >= 0)
                    drawTexture(s_slot_textures[i], 335, y - 5, 90, 68);
                text::drawText(slots[i], 455, y + 18, 20, i == view.slot ? accent : muted);
            }
        }
        text::drawText("A  Aceptar    B  Volver", 330, 570, 15, muted);
        if (view.capture) text::drawText("Suelta botones y pulsa el nuevo boton", 330, 540, 17, accent);
    }
    if (view.toast[0]) {
        drawRoundRect(280, 618, 720, 48, 12, (view.page == 9 ? view.cheat_error : view.state_error)
                      ? Color{85,25,20,245} : Color{20,60,35,245});
        text::drawText(text::fitText(view.toast, 19, 670).c_str(), 305, 631, 19, white);
    }
    endFrame();
    s_menu_drawn = true;
    gx2::restoreState();
}

void hideMenuOnGraphicsCore(void *)
{
    if (s_menu_ready) {
        GX2DrawDone();
        for (auto &texture : s_slot_textures) {
            if (texture >= 0) retrou::gx2::destroyTexture(texture);
            texture = -1;
        }
        retrou::gx2::text::unloadFont();
        retrou::gx2::shutdown();
        s_menu_ready = false;
    }
    video_set_hold(false);
    gx2::restoreState();
}

bool alloc_buffer(GX2ColorBuffer *buffer, uint32_t width, uint32_t height)
{
    std::memset(buffer, 0, sizeof(*buffer));
    buffer->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
    buffer->surface.width = width;
    buffer->surface.height = height;
    buffer->surface.depth = 1;
    buffer->surface.mipLevels = 1;
    buffer->surface.format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8;
    buffer->surface.aa = GX2_AA_MODE1X;
    buffer->surface.use = GX2_SURFACE_USE_TEXTURE_COLOR_BUFFER_TV;
    buffer->surface.tileMode = GX2_TILE_MODE_DEFAULT;
    buffer->viewNumSlices = 1;
    GX2CalcSurfaceSizeAndAlignment(&buffer->surface);
    GX2InitColorBufferRegs(buffer);
    buffer->surface.image = MEMAllocFromDefaultHeapEx(buffer->surface.imageSize,
                                                       buffer->surface.alignment);
    return buffer->surface.image != nullptr;
}

bool copy_context()
{
    if (s_copy_context) return true;
    s_copy_context = static_cast<GX2ContextState *>(
        MEMAllocFromDefaultHeapEx(sizeof(GX2ContextState), GX2_CONTEXT_STATE_ALIGNMENT));
    if (!s_copy_context) return false;
    GX2SetupContextStateEx(s_copy_context, TRUE);
    return true;
}

GX2ColorBuffer *shape(GX2ColorBuffer *frame, unsigned target, uint32_t screenW,
                      uint32_t screenH, uint32_t options)
{
    const uint32_t width = frame->surface.width, height = frame->surface.height;
    const auto layout = n64VideoLayout(width, height, screenW, screenH, options);
    auto &trace = s_layout_trace[target];
    const bool sourceChanged = trace.sourceW != width || trace.sourceH != height;
    const bool changed = sourceChanged ||
        trace.screenW != screenW || trace.screenH != screenH || trace.options != options;
    if (changed) {
        trace = {width, height, screenW, screenH, options};
        report_line("N64 video: %s aspect=%u scale=%u source=%ux%u screen=%ux%u canvas=%ux%u at=%u,%u",
                    target ? "GamePad" : "TV", options & 3, (options >> 2) & 3,
                    width, height, screenW, screenH, layout.width, layout.height, layout.x, layout.y);
    }
    if (!layout.valid() || (layout.width == width && layout.height == height) || !copy_context()) return frame;
    auto &shaped = s_shaped[target];
    if (shaped.surface.image && (changed || shaped.surface.width != layout.width || shaped.surface.height != layout.height)) {
        // A previous scanout copy may still read this allocation.
        // Recreate on source changes too: old pixels must not remain in bars.
        GX2DrawDone();
        MEMFreeToDefaultHeap(shaped.surface.image);
        shaped.surface.image = nullptr;
    }
    if (!shaped.surface.image) {
        if (!alloc_buffer(&shaped, layout.width, layout.height)) {
            if (changed) report_line("N64 video: no se pudo crear el marco %s", target ? "GamePad" : "TV");
            return frame;
        }
        // Outside the fixed copy rectangle stays black for this allocation.
        std::memset(shaped.surface.image, 0, shaped.surface.imageSize);
        DCFlushRange(shaped.surface.image, shaped.surface.imageSize);
    }
    GX2Rect source = {0, 0, static_cast<int32_t>(width), static_cast<int32_t>(height)};
    GX2Point destination = {static_cast<int32_t>(layout.x), static_cast<int32_t>(layout.y)};
    GX2SetContextState(s_copy_context);
    GX2CopySurfaceEx(&frame->surface, 0, 0, &shaped.surface, 0, 0, 1, &source, &destination);
    GX2Flush();
    return &shaped;
}
}

extern "C" int n64_video_menu_show(const N64MenuView *view)
{
    if (!view) return 0;
    std::lock_guard<std::mutex> lock(s_state_restore_mutex);
    s_menu_drawn = false;
    video_call(menuOnGraphicsCore, const_cast<N64MenuView *>(view));
    return s_menu_drawn ? 1 : 0;
}

extern "C" void n64_video_menu_hide(void)
{
    std::lock_guard<std::mutex> lock(s_state_restore_mutex);
    if (s_menu_ready) video_call(hideMenuOnGraphicsCore, nullptr);
}

extern "C" void n64_video_capture_thumb(uint16_t *pixels)
{
    std::lock_guard<std::mutex> lock(s_state_restore_mutex);
    if (pixels) video_call(captureThumbOnGraphicsCore, pixels);
}

GX2ColorBuffer *ui_gfx_overlay(GX2ColorBuffer *frame) { return frame; }

void ui_gfx_loading_progress(unsigned done, unsigned total)
{
    if (total && (done == 0 || done + 1 == total))
        report_line("N64: preparando graficos %u/%u", done + 1, total);
}

#ifdef RETROU_PROFILE_GX2
extern "C" void retrou64_gx2_prof_mark(const char *what);
#endif

void ui_gfx_scan(GX2ColorBuffer *frame)
{
    if (!frame) return;
    const uint32_t options = s_video_options.load(std::memory_order_relaxed);
    const auto *tv = WHBGfxGetTVColourBuffer();
    auto *tvFrame = shape(frame, 0, tv ? tv->surface.width : 1280, tv ? tv->surface.height : 720, options);
#ifdef RETROU_PROFILE_GX2
    if (tvFrame != frame) retrou64_gx2_prof_mark("shape TV");
#endif
#ifndef RETROU_PROFILE_GX2_TV_ONLY
    const auto *drc = WHBGfxGetDRCColourBuffer();
    auto *drcFrame = shape(frame, 1, drc ? drc->surface.width : 854, drc ? drc->surface.height : 480, options);
#ifdef RETROU_PROFILE_GX2
    if (drcFrame != frame) retrou64_gx2_prof_mark("shape GamePad");
#endif
#endif
    GX2CopyColorBufferToScanBuffer(tvFrame, GX2_SCAN_TARGET_TV);
#ifdef RETROU_PROFILE_GX2
    retrou64_gx2_prof_mark("copy scan TV");
#endif
#ifndef RETROU_PROFILE_GX2_TV_ONLY
    GX2CopyColorBufferToScanBuffer(drcFrame, GX2_SCAN_TARGET_DRC);
#ifdef RETROU_PROFILE_GX2
    retrou64_gx2_prof_mark("copy scan GamePad");
#endif
#endif
    GX2SwapScanBuffers();
    if (s_loading) {
        GX2DrawDone();
        GX2WaitForVsync();
        s_loading = false;
        __real_GX2SetTVEnable(TRUE);
#ifdef RETROU_PROFILE_GX2_TV_ONLY
        __real_GX2SetDRCEnable(FALSE);
#else
        __real_GX2SetDRCEnable(TRUE);
#endif
    }
}

void ui_gfx_screens_changed() {}
extern "C" void n64_video_set_quality(int filter, int edges, int sharpness, int anisotropy, int crt) {
    s_video_quality.store(1u | (unsigned(filter != 0) << 2) |
                         (unsigned(edges != 0) << 3) | (unsigned(std::clamp(sharpness, 0, 3)) << 4) |
                         (unsigned(std::clamp(edges, 0, 3)) << 6) |
                         (unsigned(std::clamp(anisotropy, 0, 2)) << 8) | (unsigned(crt != 0) << 10),
                         std::memory_order_relaxed);
}
extern "C" unsigned n64_video_quality() { return s_video_quality.load(std::memory_order_relaxed); }
extern "C" void n64_video_set_options(int aspect, int scale) {
    s_video_options.store(n64VideoOptions(aspect, scale), std::memory_order_relaxed);
}
void ui_gfx_set_picture_43(bool enabled) { n64_video_set_options(enabled ? 1 : 2, 0); }

bool ui_gfx_copy_frame(GX2ColorBuffer *frame, GX2ColorBuffer *to)
{
    if (!frame || !to || !copy_context()) return false;
    if (to->surface.image &&
        (to->surface.width != frame->surface.width ||
         to->surface.height != frame->surface.height)) {
        // Queued GX2 copies may still reference the previous allocation.
        GX2DrawDone();
        MEMFreeToDefaultHeap(to->surface.image);
        to->surface.image = nullptr;
    }
    if (!to->surface.image &&
        !alloc_buffer(to, frame->surface.width, frame->surface.height))
        return false;
    GX2SetContextState(s_copy_context);
    GX2CopySurface(&frame->surface, 0, 0, &to->surface, 0, 0);
    GX2Invalidate(GX2_INVALIDATE_MODE_TEXTURE, to->surface.image,
                  to->surface.imageSize);
    GX2Flush();
    return true;
}

extern "C" void n64_video_release()
{
    // The engine has joined and drained GPU work before frontend teardown.
    for (auto &buffer : s_shaped) {
        if (buffer.surface.image) MEMFreeToDefaultHeap(buffer.surface.image);
        buffer.surface.image = nullptr;
    }
    for (auto &trace : s_layout_trace) trace = {};
    if (s_copy_context) {
        MEMFreeToDefaultHeap(s_copy_context);
        s_copy_context = nullptr;
    }
}

extern "C" void n64_video_state_restore_begin(void) { s_state_restore_mutex.lock(); }
extern "C" void n64_video_state_restore_end(void) { s_state_restore_mutex.unlock(); }
