#pragma once
#include <cstdio>
namespace graphics { class ContextImpl; }

// RetroU64: the backend that draws nothing (null_ContextImpl.cpp).
graphics::ContextImpl * retrou64_createNullContext();
extern unsigned retrou64_null_draws; // draw calls the decoder made
extern FILE * retrou64_trace;    // when set, every draw and texture upload is hashed into it
extern bool retrou64_trace_verbose; // and every hashed value is printed too
