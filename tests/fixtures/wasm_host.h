// wasm_host.h - a host stand-in for the WASM adapter, off wasm: the input
// block, the frame-time import and a measuring import that counts its
// calls, with the text cache tests' helpers. The text cache and font tests
// share it. Off wasm the import declarations in wollix_wasm.h are plain
// prototypes, so this defines the ones the adapter's measuring path calls.

#ifndef TESTS_FIXTURES_WASM_HOST_H_
#define TESTS_FIXTURES_WASM_HOST_H_

#include "wollix_wasm.h"

// wlx_process_wasm_input copies this block; the tests leave it zeroed.
WLX_Input_State wlx_wasm_input_state;

static int g_tc_host_calls = 0;

// A width that differs with every part of the key: length, last byte, font
// handle and size. Spacing is passed to the host as well (last seen below);
// the width ignores it, so the key alone tells two spacings apart.
static int g_tc_measure_spacing = 99;
static float tc_host_width(const char *text, uint32_t len, uintptr_t font, int font_size) {
    float last = (text != NULL && len > 0) ? (float)(unsigned char)text[len - 1] / 256.0f : 0.0f;
    return (float)len * 10.0f + last + (float)font * 1000.0f + (float)font_size / 4.0f;
}

// The frame-time callback counts frames for the cache's eviction order;
// the tests call it as the core does, once per frame.
float wlx_wasm_import_get_frame_time(void) {
    return 1.0f / 60.0f;
}

static void tc_next_frame(void) {
    (void)wlx_wasm_get_frame_time(NULL);
}

void wlx_wasm_import_measure_text_slice(const char *text, uint32_t len, uintptr_t font,
                                        int font_size, int spacing, float *out_w, float *out_h) {
    g_tc_host_calls++;
    g_tc_measure_spacing = spacing;
    *out_w = tc_host_width(text, len, font, font_size);
    *out_h = (float)font_size;
}

static WLX_Text_Style tc_style(WLX_Font font, int size, int spacing) {
    WLX_Text_Style s = WLX_TEXT_STYLE_DEFAULT;
    s.font = font;
    s.font_size = size;
    s.spacing = spacing;
    return s;
}

// Measures through the adapter's slice callback; returns the width.
static float tc_measure(const char *text, size_t len, WLX_Text_Style style) {
    float w = -1.0f, h = -1.0f;
    wlx_wasm_measure_text_slice(text, len, style, &w, &h, NULL);
    return w;
}

static void tc_reset(void) {
    wlx_wasm_text_cache_clear();
    g_tc_host_calls = 0;
}

#endif // TESTS_FIXTURES_WASM_HOST_H_
