// test_wasm_bind.c - binding a context to the WASM adapter, and what it pushes
// to the host. Binding: the core forgets the text-input anchor and the input
// claims it pushed for the context bound before, and the host is told the
// same (no field, nothing claimed), so the two agree and the next change is
// pushed. The claims: each reaches the host as the bit named for it.
//
// Off wasm the imports are plain prototypes. The two this test watches record
// their calls; the others the adapter's backend refers to, which no other
// test defines, do nothing.

static int      g_twb_area_calls;
static int32_t  g_twb_area_active;
static int      g_twb_claims_calls;
static uint32_t g_twb_claims;

void wlx_wasm_import_set_text_input_area(int32_t active, float x, float y, float w,
                                         float h, float cursor, int32_t multiline,
                                         int32_t password) {
    (void)x; (void)y; (void)w; (void)h; (void)cursor; (void)multiline; (void)password;
    g_twb_area_calls++;
    g_twb_area_active = active;
}

void wlx_wasm_import_set_input_claims(uint32_t bits) {
    g_twb_claims_calls++;
    g_twb_claims = bits;
}

void wlx_wasm_import_draw_rect(float x, float y, float w, float h, uint32_t rgba) {
    (void)x; (void)y; (void)w; (void)h; (void)rgba;
}
void wlx_wasm_import_draw_rect_lines(float x, float y, float w, float h, float thick, uint32_t rgba) {
    (void)x; (void)y; (void)w; (void)h; (void)thick; (void)rgba;
}
void wlx_wasm_import_draw_rect_rounded(float x, float y, float w, float h, float roundness,
                                       int segments, uint32_t rgba) {
    (void)x; (void)y; (void)w; (void)h; (void)roundness; (void)segments; (void)rgba;
}
void wlx_wasm_import_draw_rect_rounded_lines(float x, float y, float w, float h, float roundness,
                                             int segments, float thick, uint32_t rgba) {
    (void)x; (void)y; (void)w; (void)h; (void)roundness; (void)segments; (void)thick; (void)rgba;
}
void wlx_wasm_import_draw_circle(float cx, float cy, float radius, int segments, uint32_t rgba) {
    (void)cx; (void)cy; (void)radius; (void)segments; (void)rgba;
}
void wlx_wasm_import_draw_ring(float cx, float cy, float inner_r, float outer_r, int segments,
                               uint32_t rgba) {
    (void)cx; (void)cy; (void)inner_r; (void)outer_r; (void)segments; (void)rgba;
}
void wlx_wasm_import_draw_line(float x1, float y1, float x2, float y2, float thick, uint32_t rgba) {
    (void)x1; (void)y1; (void)x2; (void)y2; (void)thick; (void)rgba;
}
uintptr_t wlx_wasm_import_create_texture(const uint8_t *rgba, uint32_t width, uint32_t height) {
    (void)rgba; (void)width; (void)height;
    return 0;
}
void wlx_wasm_import_destroy_texture(uintptr_t handle) { (void)handle; }
void wlx_wasm_import_draw_texture(uintptr_t handle, float sx, float sy, float sw, float sh,
                                  float dx, float dy, float dw, float dh, uint32_t tint) {
    (void)handle; (void)sx; (void)sy; (void)sw; (void)sh;
    (void)dx; (void)dy; (void)dw; (void)dh; (void)tint;
}
void wlx_wasm_import_begin_scissor(float x, float y, float w, float h) {
    (void)x; (void)y; (void)w; (void)h;
}
void wlx_wasm_import_end_scissor(void) {}
float wlx_wasm_import_content_scale(void) { return 1.0f; }
void wlx_wasm_import_set_cursor(uint32_t shape) { (void)shape; }
#ifdef WLX_PERF
uint64_t wlx_wasm_import_perf_now_ns(void) { return 0; }
#endif

TEST(wasm_bind_forgets_the_anchor_and_the_claims_pushed_before) {
    WLX_Context ctx;
    memset(&ctx, 0, sizeof ctx);
    // What the core pushed for a context bound before: a focused field's
    // anchor, and a claimed Tab.
    ctx.text_entry.applied.active = true;
    ctx.text_entry.applied.line = (WLX_Rect){ 10, 20, 100, 16 };
    ctx.text_entry.applied_owner = 42;
    ctx.input_claims.applied.tab = true;
    g_twb_area_calls = 0;
    g_twb_area_active = -1;
    g_twb_claims_calls = 0;
    g_twb_claims = 99;

    wlx_context_init_wasm(&ctx);

    ASSERT_FALSE(ctx.text_entry.applied.active);
    ASSERT_EQ_INT(0, (long)ctx.text_entry.applied_owner);
    ASSERT_FALSE(ctx.input_claims.applied.tab);
    ASSERT_EQ_INT(1, g_twb_area_calls);
    ASSERT_EQ_INT(0, g_twb_area_active);
    ASSERT_EQ_INT(1, g_twb_claims_calls);
    ASSERT_EQ_INT(0, (long)g_twb_claims);
    wlx_context_destroy(&ctx);
}

// The packer hands each claim to the host as its own bit, the one named for
// it; tools/web_check.py --host-tables holds the names to the host's table.
TEST(wasm_claims_each_reach_the_host_as_their_own_bit) {
    static const struct { size_t offset; uint32_t bit; } claims[] = {
        { offsetof(WLX_Input_Claims, tab),         WLX_WASM_CLAIM_TAB },
        { offsetof(WLX_Input_Claims, shift_tab),   WLX_WASM_CLAIM_SHIFT_TAB },
        { offsetof(WLX_Input_Claims, wheel_up),    WLX_WASM_CLAIM_WHEEL_UP },
        { offsetof(WLX_Input_Claims, wheel_down),  WLX_WASM_CLAIM_WHEEL_DOWN },
        { offsetof(WLX_Input_Claims, wheel_left),  WLX_WASM_CLAIM_WHEEL_LEFT },
        { offsetof(WLX_Input_Claims, wheel_right), WLX_WASM_CLAIM_WHEEL_RIGHT },
    };
    uint32_t seen = 0;
    for (size_t i = 0; i < sizeof claims / sizeof claims[0]; i++) {
        WLX_Input_Claims c;
        memset(&c, 0, sizeof c);
        *(bool *)((char *)&c + claims[i].offset) = true;
        g_twb_claims = 0xFFFFu;
        wlx_wasm_set_input_claims(&c, NULL);
        ASSERT_EQ_INT((long)claims[i].bit, (long)g_twb_claims);
        ASSERT_EQ_INT(0, (long)(seen & claims[i].bit));
        seen |= claims[i].bit;
    }
    ASSERT_EQ_INT(0x3F, (long)seen);
}

SUITE(wasm_bind) {
    RUN_TEST(wasm_bind_forgets_the_anchor_and_the_claims_pushed_before);
    RUN_TEST(wasm_claims_each_reach_the_host_as_their_own_bit);
}
