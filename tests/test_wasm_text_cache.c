// test_wasm_text_cache.c - the WASM adapter's measurement cache against a
// host stand-in.
//
// The adapter answers whole-string measures from a table when the same
// bytes were measured before in the same font, size and spacing, so a frame
// that repeats an earlier one makes no measuring call into the host. Off
// wasm the import declarations in wollix_wasm.h are plain prototypes, so
// this TU defines the one the cache sits in front of and counts its calls.
//
// Never reference wlx_backend_wasm() here: its initializer takes the address
// of every import wrapper and would pull all the undefined imports into the
// link.

#ifndef WOLLIX_H_
#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#endif
#ifndef TESTS_H_
#include "tests.h"
#endif
#ifndef TEST_MOCK_BACKEND_H_
#include "test_mock_backend.h"
#endif
#include "wollix_wasm.h"

// ============================================================================
// Host stand-in
// ============================================================================

// wlx_process_wasm_input copies this block; the tests leave it zeroed.
WLX_Input_State wlx_wasm_input_state;

static int g_tc_host_calls = 0;

// A width that differs with every part of the key: length, last byte, font
// handle and size (spacing reaches the host only through the key).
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
                                        int font_size, float *out_w, float *out_h) {
    g_tc_host_calls++;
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

// ============================================================================
// Tests
// ============================================================================

// The second measure of the same bytes in the same style is answered by the
// table, with the host's own numbers.
TEST(wasm_text_cache_hit_makes_no_host_call) {
    tc_reset();
    WLX_Text_Style s = tc_style(0, 14, 0);
    float a = tc_measure("hello", 5, s);
    ASSERT_EQ_INT(1, g_tc_host_calls);
    float b = tc_measure("hello", 5, s);
    ASSERT_EQ_INT(1, g_tc_host_calls);
    ASSERT_EQ_F(a, b, 0.0f);
    ASSERT_EQ_F(tc_host_width("hello", 5, 0, 14), b, 0.0f);

    float w = -1.0f, h = -1.0f;
    wlx_wasm_measure_text_slice("hello", 5, s, &w, &h, NULL);
    ASSERT_EQ_F(14.0f, h, 0.0f);
}

// Font, size, spacing, length and the bytes themselves are all in the key.
TEST(wasm_text_cache_key_tells_apart_every_part) {
    tc_reset();
    tc_measure("hello", 5, tc_style(0, 14, 0));
    ASSERT_EQ_INT(1, g_tc_host_calls);

    tc_measure("hello", 5, tc_style(1, 14, 0));     // font
    tc_measure("hello", 5, tc_style(0, 16, 0));     // size
    tc_measure("hello", 5, tc_style(0, 14, 2));     // spacing
    tc_measure("hello", 4, tc_style(0, 14, 0));     // length
    tc_measure("hellp", 5, tc_style(0, 14, 0));     // bytes
    ASSERT_EQ_INT(6, g_tc_host_calls);

    // Each is now cached on its own.
    tc_measure("hello", 5, tc_style(1, 14, 0));
    tc_measure("hello", 5, tc_style(0, 16, 0));
    tc_measure("hello", 5, tc_style(0, 14, 2));
    tc_measure("hello", 4, tc_style(0, 14, 0));
    tc_measure("hellp", 5, tc_style(0, 14, 0));
    tc_measure("hello", 5, tc_style(0, 14, 0));
    ASSERT_EQ_INT(6, g_tc_host_calls);
    ASSERT_EQ_F(tc_host_width("hellp", 5, 0, 14), tc_measure("hellp", 5, tc_style(0, 14, 0)), 0.0f);
}

// wlx_wasm_text_cache_clear drops everything.
TEST(wasm_text_cache_clear_drops_every_entry) {
    tc_reset();
    WLX_Text_Style s = tc_style(0, 14, 0);
    tc_measure("one", 3, s);
    tc_measure("two", 3, s);
    ASSERT_EQ_INT(2, g_tc_host_calls);
    wlx_wasm_text_cache_clear();
    tc_measure("one", 3, s);
    tc_measure("two", 3, s);
    ASSERT_EQ_INT(4, g_tc_host_calls);
}

// The C-string measure takes the slice path and shares its entries.
TEST(wasm_text_cache_c_string_and_slice_share_an_entry) {
    tc_reset();
    WLX_Text_Style s = tc_style(0, 14, 0);
    float w = -1.0f, h = -1.0f;
    wlx_wasm_measure_text("abc", s, &w, &h, NULL);
    ASSERT_EQ_INT(1, g_tc_host_calls);
    ASSERT_EQ_F(tc_measure("abc", 3, s), w, 0.0f);
    ASSERT_EQ_INT(1, g_tc_host_calls);

    // A NULL string measures as the empty one, through the host once.
    wlx_wasm_measure_text(NULL, s, &w, &h, NULL);
    ASSERT_EQ_F(tc_host_width(NULL, 0, 0, 14), w, 0.0f);
    ASSERT_EQ_F(w, tc_measure(NULL, 5, s), 0.0f);
    ASSERT_EQ_F(w, tc_measure("", 0, s), 0.0f);
    ASSERT_EQ_INT(2, g_tc_host_calls);
}

// A change of the core's text environment (a style transform, a content
// scale) drops the table at the next input step; a steady one keeps it.
TEST(wasm_text_cache_clears_when_the_text_environment_changes) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    tc_reset();
    wlx_process_wasm_input(&ctx);                  // adopt this context's generation
    WLX_Text_Style s = tc_style(0, 14, 0);
    tc_measure("steady", 6, s);
    ASSERT_EQ_INT(1, g_tc_host_calls);

    wlx_process_wasm_input(&ctx);
    tc_measure("steady", 6, s);
    ASSERT_EQ_INT(1, g_tc_host_calls);

    ctx.text_env_generation++;
    wlx_process_wasm_input(&ctx);
    tc_measure("steady", 6, s);
    ASSERT_EQ_INT(2, g_tc_host_calls);

    wlx_process_wasm_input(&ctx);
    tc_measure("steady", 6, s);
    ASSERT_EQ_INT(2, g_tc_host_calls);
    wlx_context_destroy(&ctx);
}

// A table filled well past its slots by earlier frames (a long document's
// line numbers, paged through) still keeps what the current frames repeat:
// a miss in a full probe window evicts the entry used longest ago, never one
// this frame used. Frames are counted by the frame-time callback, whatever
// input handler runs. Every answer stays the host's.
TEST(wasm_text_cache_keeps_a_frames_strings_in_a_full_table) {
    tc_reset();
    tc_next_frame();
    WLX_Text_Style s = tc_style(0, 14, 0);
    char buf[16];

    // Earlier frames: three tables' worth of distinct strings, 64 a frame.
    int filler = 3 * (int)WLX_WASM_TEXT_CACHE_SLOTS;
    for (int i = 0; i < filler; i++) {
        if (i % 64 == 0) tc_next_frame();
        int n = snprintf(buf, sizeof buf, "x%d", i);
        tc_measure(buf, (size_t)n, s);
    }

    // The current frames: 80 strings, the same each frame.
    for (int frame = 0; frame < 4; frame++) {
        tc_next_frame();
        g_tc_host_calls = 0;
        for (int i = 0; i < 80; i++) {
            int n = snprintf(buf, sizeof buf, "%d", 3150 + i);
            float w = tc_measure(buf, (size_t)n, s);
            ASSERT_EQ_F(tc_host_width(buf, (uint32_t)n, 0, 14), w, 0.0f);
        }
        if (frame == 0) ASSERT_EQ_INT(80, g_tc_host_calls);   // all new
        else ASSERT_EQ_INT(0, g_tc_host_calls);               // all kept
    }
}

// A string measured on every frame stays in the table however many new
// strings pass beside it: each hit stamps the entry with the current frame,
// so the eviction that makes room for the new ones takes entries used
// longest ago, never this frame's. 80 strings a frame beside 64 new ones a
// frame, for six tables' worth of new strings: after the first frame the 80
// never reach the host. An eviction by age of storage alone would drop them
// once the new strings had filled the table.
TEST(wasm_text_cache_keeps_strings_used_every_frame_beside_new_ones) {
    tc_reset();
    WLX_Text_Style s = tc_style(0, 14, 0);
    char buf[16];
    int frames = 6 * (int)WLX_WASM_TEXT_CACHE_SLOTS / 64;
    int hot_misses = 0;
    for (int frame = 0; frame < frames; frame++) {
        tc_next_frame();
        int before = g_tc_host_calls;
        for (int i = 0; i < 80; i++) {
            int n = snprintf(buf, sizeof buf, "hot%d", i);
            float w = tc_measure(buf, (size_t)n, s);
            ASSERT_EQ_F(tc_host_width(buf, (uint32_t)n, 0, 14), w, 0.0f);
        }
        if (frame > 0) hot_misses += g_tc_host_calls - before;
        for (int i = 0; i < 64; i++) {
            int n = snprintf(buf, sizeof buf, "new%d", frame * 64 + i);
            tc_measure(buf, (size_t)n, s);
        }
    }
    ASSERT_EQ_INT(0, hot_misses);
}

SUITE(wasm_text_cache) {
    RUN_TEST(wasm_text_cache_hit_makes_no_host_call);
    RUN_TEST(wasm_text_cache_key_tells_apart_every_part);
    RUN_TEST(wasm_text_cache_clear_drops_every_entry);
    RUN_TEST(wasm_text_cache_c_string_and_slice_share_an_entry);
    RUN_TEST(wasm_text_cache_clears_when_the_text_environment_changes);
    RUN_TEST(wasm_text_cache_keeps_a_frames_strings_in_a_full_table);
    RUN_TEST(wasm_text_cache_keeps_strings_used_every_frame_beside_new_ones);
}
