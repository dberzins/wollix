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

#include "wollix_wasm.h"

// ============================================================================
// Host stand-in
// ============================================================================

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

// A NULL text measures as the empty span, whatever length it comes with,
// through the host once and from the same entry after.
TEST(wasm_text_cache_null_measures_as_the_empty_span) {
    tc_reset();
    WLX_Text_Style s = tc_style(0, 14, 0);
    float w = tc_measure(NULL, 5, s);
    ASSERT_EQ_F(tc_host_width(NULL, 0, 0, 14), w, 0.0f);
    ASSERT_EQ_INT(1, g_tc_host_calls);
    ASSERT_EQ_F(w, tc_measure("", 0, s), 0.0f);
    ASSERT_EQ_INT(1, g_tc_host_calls);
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

// The frame-time callback is the adapter's frame hook: the core calls it
// exactly once per frame, whatever input handler runs, and each call counts
// one frame for the measurement cache's eviction order (the core suite
// covers the order itself).
TEST(wasm_frame_hook_counts_each_frame_for_the_cache) {
    uint32_t before = g_wlx_wasm_text_cache.frame;
    for (int i = 0; i < 3; i++) tc_next_frame();
    ASSERT_EQ_INT(3, (int)(g_wlx_wasm_text_cache.frame - before));
}

// A space measured at ten sizes every frame, as the core's line-height probe
// does in a page of ten text styles, crosses into the host once per size.
TEST(wasm_text_cache_keeps_a_space_in_many_sizes) {
    tc_reset();
    for (int frame = 0; frame < 5; frame++) {
        tc_next_frame();
        g_tc_host_calls = 0;
        for (int size = 10; size < 20; size++) tc_measure(" ", 1, tc_style(0, size, 0));
        ASSERT_EQ_INT(frame == 0 ? 10 : 0, g_tc_host_calls);
    }
}

// NULL outputs measure nothing: no host call and no write, the rule every
// adapter shares (wlx_measure_args).
TEST(wasm_measure_with_null_outputs_does_nothing) {
    tc_reset();
    WLX_Text_Style s = tc_style(0, 14, 0);
    float w = -1.0f;
    wlx_wasm_measure_text_slice("abc", 3, s, &w, NULL, NULL);
    wlx_wasm_measure_text_slice("abc", 3, s, NULL, NULL, NULL);
    ASSERT_EQ_INT(0, g_tc_host_calls);
    ASSERT_EQ_F(-1.0f, w, 0.0f);
}

#ifdef WLX_PERF
// A clear starts the cache counters over, as on Raylib.
TEST(wasm_text_cache_clear_zeroes_the_cache_counters) {
    g_wlx_perf_wasm_state.current.text_cache_hits = 5;
    g_wlx_perf_wasm_state.last.text_cache_misses = 7;
    wlx_wasm_text_cache_clear();
    ASSERT_EQ_INT(0, (int)g_wlx_perf_wasm_state.current.text_cache_hits);
    ASSERT_EQ_INT(0, (int)g_wlx_perf_wasm_state.last.text_cache_misses);
}
#endif

// The host's draw and batched advances, for the spacing tests: the draw
// keeps the spacing it was given; the advances count their calls.
static int g_tc_draw_spacing = 99;
static int g_tc_advances_calls = 0;
void wlx_wasm_import_draw_text_slice(const char *text, uint32_t len, float x, float y,
                                     uintptr_t font, int font_size, int spacing, uint32_t rgba) {
    (void)text; (void)len; (void)x; (void)y; (void)font; (void)font_size; (void)rgba;
    g_tc_draw_spacing = spacing;
}
uint32_t wlx_wasm_import_measure_text_advances(const char *text, uint32_t len, uintptr_t font,
        int font_size, const size_t *unit_ends, uint32_t unit_count, float *out_advances) {
    (void)text; (void)len; (void)font; (void)font_size;
    g_tc_advances_calls++;
    for (uint32_t i = 0; i < unit_count; i++) out_advances[i] = (float)unit_ends[i] * 10.0f;
    return unit_count;
}

// The text pair carries the style's spacing to the host, which applies it
// (canvas letterSpacing): the draw and the measure both receive it.
TEST(wasm_text_pair_passes_spacing_to_the_host) {
    tc_reset();
    wlx_wasm_draw_text_slice("ab", 2, 1.0f, 2.0f, tc_style(0, 14, 3), NULL);
    ASSERT_EQ_INT(3, g_tc_draw_spacing);
    (void)tc_measure("ab", 2, tc_style(0, 14, -1));
    ASSERT_EQ_INT(-1, g_tc_measure_spacing);
    ASSERT_EQ_INT(1, g_tc_host_calls);
}

// Spaced text fills no batched advances and makes no host call: the core
// measures each prefix whole through the spaced measure instead. At spacing
// 0 the host answers the batch.
TEST(wasm_advances_under_spacing_fill_nothing) {
    tc_reset();
    g_tc_advances_calls = 0;
    size_t ends[3] = { 1, 2, 3 };
    float adv[3] = { -1.0f, -1.0f, -1.0f };
    ASSERT_EQ_INT(0, (int)wlx_wasm_measure_text_advances("abc", 3, tc_style(0, 14, 2),
                                                         ends, 3, adv, NULL));
    ASSERT_EQ_INT(0, g_tc_advances_calls);
    ASSERT_EQ_F(-1.0f, adv[0], 0.0f);
    ASSERT_EQ_INT(3, (int)wlx_wasm_measure_text_advances("abc", 3, tc_style(0, 14, 0),
                                                         ends, 3, adv, NULL));
    ASSERT_EQ_INT(1, g_tc_advances_calls);
}

SUITE(wasm_text_cache) {
    RUN_TEST(wasm_text_cache_hit_makes_no_host_call);
    RUN_TEST(wasm_text_cache_key_tells_apart_every_part);
    RUN_TEST(wasm_text_cache_clear_drops_every_entry);
    RUN_TEST(wasm_text_cache_null_measures_as_the_empty_span);
    RUN_TEST(wasm_text_pair_passes_spacing_to_the_host);
    RUN_TEST(wasm_advances_under_spacing_fill_nothing);
    RUN_TEST(wasm_text_cache_clears_when_the_text_environment_changes);
    RUN_TEST(wasm_frame_hook_counts_each_frame_for_the_cache);
    RUN_TEST(wasm_text_cache_keeps_a_space_in_many_sizes);
    RUN_TEST(wasm_measure_with_null_outputs_does_nothing);
#ifdef WLX_PERF
    RUN_TEST(wasm_text_cache_clear_zeroes_the_cache_counters);
#endif
}
