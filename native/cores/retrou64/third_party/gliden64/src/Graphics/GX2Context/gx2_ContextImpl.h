#pragma once
// RetroU64 GX2 backend for the Wii U (switched on with RETROU64_GX2_GFX). See
// docs/feasibility.md, stage 3, in the RetroU64 repository.
#include <gx2/surface.h>
#include <Graphics/ContextImpl.h>

graphics::ContextImpl * retrou64_createGX2Context();

namespace gx2 {

// The "window": an offscreen color buffer the size of the display window.
GX2ColorBuffer * screenColorBuffer();

// The screen turned the right way up for the TV (rows top first).
GX2ColorBuffer * presentColorBuffer();

// Ends a frame: waits for the GPU and recycles per-frame memory.
void endFrame();

// Puts GLideN64's GPU state back after the app presented a frame between frames.
void restoreState();

// Copies the screen into _dest as RGB rows, bottom row first (as glReadPixels).
void readScreen(u8 * _dest, u32 _width, u32 _height);

}

// Set by the app to show each finished frame (e.g. copy it to the TV).
extern void (*retrou64_gx2_present)(GX2ColorBuffer * _screen);
// RetroU64: called before each saved shader is built while a game loads (the
// loading screen's "Preparing graphics 12/17"). On the graphics core.
extern void (*retrou64_gx2_shader_progress)(unsigned _done, unsigned _total);
extern const char * retrou64_gx2_debug; // debug variants, see gx2_ContextImpl.cpp
