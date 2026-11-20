// test_wasm_fonts.c - the WASM adapter's font calls against a host stand-in.
//
// wlx_wasm_font_load hands the path to the host and returns its handle; the
// first load installs a poll that wlx_process_wasm_input runs each frame,
// reading the host's font count and bumping the context's text environment
// when it moved. Off wasm the import declarations in wollix_wasm.h are plain
// prototypes, so this TU defines the three font imports and records what
// the adapter asked.
//
// Order matters inside this runner: the poll, once installed, stays for the
// rest of the process, so the first case here checks the state before any
// load, and the measurement cache suite (test_wasm_text_cache.c, which this
// file reuses for its measure stand-in) runs before this one.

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

static int      g_tf_load_calls = 0;
static char     g_tf_load_path[64];
static uint32_t g_tf_load_len = 0;
static uint32_t g_tf_next_handle = 7;
static int      g_tf_unload_calls = 0;
static uint32_t g_tf_unloaded = 0;
static int      g_tf_generation_calls = 0;
static uint32_t g_tf_generation = 0;

uint32_t wlx_wasm_import_font_load(const char *path, uint32_t len) {
    g_tf_load_calls++;
    g_tf_load_len = len;
    size_t n = len < sizeof g_tf_load_path - 1 ? len : sizeof g_tf_load_path - 1;
    memcpy(g_tf_load_path, path, n);
    g_tf_load_path[n] = '\0';
    return g_tf_next_handle;
}

void wlx_wasm_import_font_unload(uint32_t handle) {
    g_tf_unload_calls++;
    g_tf_unloaded = handle;
}

uint32_t wlx_wasm_import_font_generation(void) {
    g_tf_generation_calls++;
    return g_tf_generation;
}

// ============================================================================
// Tests
// ============================================================================

// Before any load, the input step never asks the host for its font count.
TEST(wasm_fonts_no_poll_before_a_load) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    g_tf_generation_calls = 0;
    wlx_process_wasm_input(&ctx);
    wlx_process_wasm_input(&ctx);
    ASSERT_EQ_INT(0, g_tf_generation_calls);
    wlx_context_destroy(&ctx);
}

// A NULL or empty path is refused without a call, and installs nothing.
TEST(wasm_fonts_load_refuses_an_empty_path) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    g_tf_load_calls = 0;
    g_tf_generation_calls = 0;
    ASSERT_TRUE(wlx_wasm_font_load(NULL) == WLX_FONT_DEFAULT);
    ASSERT_TRUE(wlx_wasm_font_load("") == WLX_FONT_DEFAULT);
    ASSERT_EQ_INT(0, g_tf_load_calls);
    wlx_process_wasm_input(&ctx);
    ASSERT_EQ_INT(0, g_tf_generation_calls);

    // A host that refuses (handle 0) installs nothing either.
    g_tf_next_handle = 0;
    ASSERT_TRUE(wlx_wasm_font_load("refused.ttf") == WLX_FONT_DEFAULT);
    ASSERT_EQ_INT(1, g_tf_load_calls);
    wlx_process_wasm_input(&ctx);
    ASSERT_EQ_INT(0, g_tf_generation_calls);
    g_tf_next_handle = 7;
    wlx_context_destroy(&ctx);
}

// A load passes the path and its length once and returns the host's handle;
// from then on every input step polls the host's font count.
TEST(wasm_fonts_load_returns_the_host_handle_and_installs_the_poll) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    g_tf_load_calls = 0;
    g_tf_generation_calls = 0;
    g_tf_generation = g_wlx_wasm_font_generation;   // the host has not moved
    WLX_Font f = wlx_wasm_font_load("fonts/Mono.ttf");
    ASSERT_TRUE(f == (WLX_Font)7);
    ASSERT_EQ_INT(1, g_tf_load_calls);
    ASSERT_EQ_INT(14, (int)g_tf_load_len);
    ASSERT_EQ_STR("fonts/Mono.ttf", g_tf_load_path);
    wlx_process_wasm_input(&ctx);
    wlx_process_wasm_input(&ctx);
    ASSERT_EQ_INT(2, g_tf_generation_calls);
    wlx_context_destroy(&ctx);
}

// A change of the host's count bumps the text environment once, however far
// the count moved; a steady count bumps nothing.
TEST(wasm_fonts_count_change_bumps_the_text_environment_once) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    (void)wlx_wasm_font_load("a.ttf");
    g_tf_generation = g_wlx_wasm_font_generation;
    wlx_process_wasm_input(&ctx);
    uint32_t env = ctx.text_env_generation;

    wlx_process_wasm_input(&ctx);
    ASSERT_EQ_INT((int)env, (int)ctx.text_env_generation);

    g_tf_generation += 1;
    wlx_process_wasm_input(&ctx);
    ASSERT_EQ_INT((int)env + 1, (int)ctx.text_env_generation);
    wlx_process_wasm_input(&ctx);
    ASSERT_EQ_INT((int)env + 1, (int)ctx.text_env_generation);

    g_tf_generation += 3;
    wlx_process_wasm_input(&ctx);
    ASSERT_EQ_INT((int)env + 2, (int)ctx.text_env_generation);
    wlx_context_destroy(&ctx);
}

// The poll runs before the measurement cache's environment check, so the
// frame a face arrives in already measures without the cached widths.
TEST(wasm_fonts_arrival_clears_the_cache_in_the_same_frame) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    (void)wlx_wasm_font_load("a.ttf");
    g_tf_generation = g_wlx_wasm_font_generation;
    wlx_process_wasm_input(&ctx);
    tc_reset();
    WLX_Text_Style s = tc_style((WLX_Font)7, 14, 0);
    tc_measure("abc", 3, s);
    tc_measure("abc", 3, s);
    ASSERT_EQ_INT(1, g_tc_host_calls);

    g_tf_generation += 1;                           // the face arrived
    wlx_process_wasm_input(&ctx);
    tc_measure("abc", 3, s);
    ASSERT_EQ_INT(2, g_tc_host_calls);
    wlx_context_destroy(&ctx);
}

// Unloading passes the handle; the default face is ignored.
TEST(wasm_fonts_unload_passes_the_handle) {
    g_tf_unload_calls = 0;
    wlx_wasm_font_unload(WLX_FONT_DEFAULT);
    ASSERT_EQ_INT(0, g_tf_unload_calls);
    wlx_wasm_font_unload((WLX_Font)7);
    ASSERT_EQ_INT(1, g_tf_unload_calls);
    ASSERT_EQ_INT(7, (int)g_tf_unloaded);
}

SUITE(wasm_fonts) {
    RUN_TEST(wasm_fonts_no_poll_before_a_load);
    RUN_TEST(wasm_fonts_load_refuses_an_empty_path);
    RUN_TEST(wasm_fonts_load_returns_the_host_handle_and_installs_the_poll);
    RUN_TEST(wasm_fonts_count_change_bumps_the_text_environment_once);
    RUN_TEST(wasm_fonts_arrival_clears_the_cache_in_the_same_frame);
    RUN_TEST(wasm_fonts_unload_passes_the_handle);
}
