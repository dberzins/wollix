// test_wasm_shortcuts.c - wlx_wasm_keep_shortcut against a host stand-in.
//
// The call hands one key code to the host and returns its answer. Which keys
// the host refuses, and which presses it keeps from the browser, is decided in
// web/wollix_wasm.js (web_host.test.mjs, and tools/web_check.py in a browser).

#include "wollix_wasm.h"

static uint32_t g_tks_key = 0;
static uint32_t g_tks_answer = 1;
static int      g_tks_calls = 0;

uint32_t wlx_wasm_import_keep_shortcut(uint32_t key) {
    g_tks_calls++;
    g_tks_key = key;
    return g_tks_answer;
}

TEST(wasm_keep_shortcut_asks_the_host_and_returns_its_answer) {
    g_tks_calls = 0;
    g_tks_answer = 1;
    ASSERT_TRUE(wlx_wasm_keep_shortcut(WLX_KEY_F3));
    ASSERT_EQ_INT(1, g_tks_calls);
    ASSERT_EQ_INT(WLX_KEY_F3, (int)g_tks_key);

    g_tks_answer = 0;
    ASSERT_FALSE(wlx_wasm_keep_shortcut(WLX_KEY_C));
    ASSERT_EQ_INT(2, g_tks_calls);
    ASSERT_EQ_INT(WLX_KEY_C, (int)g_tks_key);
}

SUITE(wasm_shortcuts) {
    RUN_TEST(wasm_keep_shortcut_asks_the_host_and_returns_its_answer);
}
