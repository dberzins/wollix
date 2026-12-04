// editor.h - the editor test fixtures that several runner files share.
// Include after wollix_editor.h, test_mock_backend.h and recorder.h.
//
// Three families, each named for the file that owns its tests and whose
// head comment states the geometry it assumes:
//   ev_  test_editor_view.c: one editor per context, frames with input,
//        the line index and state, short-line documents, text and rect
//        captures;
//   gc_  test_editor_geom_cache.c: frames that count measure calls, the
//        geometry store's checks;
//   wo_  test_editor_windowed_origin.c: frames over a counting measure,
//        the window's origin, giant one-line documents;
//   ew_  test_editor_wrap.c: frames with the wrap controls;
//   tue_ test_text_undo.c: the index's parity with a fresh scan.

#ifndef TESTS_FIXTURES_EDITOR_H_
#define TESTS_FIXTURES_EDITOR_H_

// ============================================================================
// ev_: test_editor_view.c
// ============================================================================

// One editor per test: the single state entry of matching size is its state,
// and the single index cache entry is its line index.
static WLX_Editor_State *ev_state(WLX_Context *ctx) {
    for (size_t i = 0; i < ctx->states.capacity; i++) {
        WLX_State_Map_Slot *slot = &ctx->states.slots[i];
        if (slot->id != 0 && slot->data_size == sizeof(WLX_Editor_State))
            return (WLX_Editor_State *)slot->data;
    }
    return NULL;
}

static WLX_Line_Index *ev_index(WLX_Context *ctx) {
    return ctx->editor_indices.count > 0 ? &ctx->editor_indices.items[0] : NULL;
}

static bool ev_editor(WLX_Context *ctx, char *buf, size_t cap, size_t *len, uint32_t revision) {
    bool focused = false;
    (void)wlx_editor_impl(ctx, NULL, buf, cap, len,
        wlx_default_editor_opt(.content_padding = 4, .font_size = 10,
            .border_width = 0, .revision = revision, .out_focused = &focused),
        __FILE__, __LINE__);
    return focused;
}

static bool ev_frame_full(WLX_Context *ctx, char *buf, size_t cap, size_t *len, uint32_t rev,
                          int mx, int my, bool down, bool clicked, float wheel, uint32_t mods,
                          const bool *keys_pressed) {
    test_frame_begin_full(ctx, mx, my, down, clicked, wheel, NULL, keys_pressed, NULL, mods, NULL);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    bool focused = ev_editor(ctx, buf, cap, len, rev);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return focused;
}

static bool ev_frame(WLX_Context *ctx, char *buf, size_t cap, size_t *len, uint32_t rev) {
    return ev_frame_full(ctx, buf, cap, len, rev, 0, 0, false, false, 0.0f, 0, NULL);
}

// Whole-struct staging variant for contract fields the parameter helpers do
// not carry (horizontal wheel, right/middle buttons).
static bool ev_frame_input(WLX_Context *ctx, char *buf, size_t cap, size_t *len, uint32_t rev,
                           const WLX_Input_State *in) {
    test_frame_begin_input(ctx, in);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    bool focused = ev_editor(ctx, buf, cap, len, rev);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return focused;
}

static bool ev_frame_key(WLX_Context *ctx, char *buf, size_t cap, size_t *len, uint32_t rev,
                         WLX_Key_Code key) {
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[key] = true;
    return ev_frame_full(ctx, buf, cap, len, rev, 200, 50, false, false, 0.0f, 0, keys_pressed);
}

// Fill buf with n short lines "l00\n".."lNN\n" (4 bytes each), returning the
// length. Content height with line_h 10 is (n + trailing empty) * 10.
static size_t ev_fill_lines(char *buf, size_t cap, size_t n) {
    size_t off = 0;
    for (size_t i = 0; i < n && off + 4 < cap; i++) {
        buf[off++] = 'l';
        buf[off++] = (char)('0' + (i / 10) % 10);
        buf[off++] = (char)('0' + i % 10);
        buf[off++] = '\n';
    }
    buf[off] = '\0';
    return off;
}

// ============================================================================
// Draw-text capture (records replay through the mock backend at wlx_end)
// ============================================================================

#define EV_MAX_CAPTURES_ 32

static struct { char text[64]; float x; float y; } _ev_captures[EV_MAX_CAPTURES_];
static int _ev_capture_count = 0;

static void _ev_capture_draw_text(const char *text, size_t text_len, float x, float y, WLX_Text_Style style, void *user) {
    (void)user;
    (void)style;
    if (_ev_capture_count < EV_MAX_CAPTURES_) {
        const char *src = text ? text : "";
        size_t len = text_len;
        if (len >= sizeof(_ev_captures[0].text)) len = sizeof(_ev_captures[0].text) - 1;
        memcpy(_ev_captures[_ev_capture_count].text, src, len);
        _ev_captures[_ev_capture_count].text[len] = '\0';
        _ev_captures[_ev_capture_count].x = x;
        _ev_captures[_ev_capture_count].y = y;
        _ev_capture_count++;
    }
}

static void _ev_reset_captures(void) {
    memset(_ev_captures, 0, sizeof(_ev_captures));
    _ev_capture_count = 0;
}

// Rect capture for the scrollbar thumb assertions.
#define EV_MAX_RECTS_ 128

static struct { WLX_Rect r; } _ev_rects[EV_MAX_RECTS_];
static int _ev_rect_count = 0;

static void _ev_capture_draw_rect(WLX_Rect r, WLX_Color c, void *user) {
    (void)user;
    (void)c;
    if (_ev_rect_count < EV_MAX_RECTS_) _ev_rects[_ev_rect_count++].r = r;
}

static void _ev_reset_rects(void) {
    memset(_ev_rects, 0, sizeof(_ev_rects));
    _ev_rect_count = 0;
}

static bool _ev_rect_captured(WLX_Rect want, float eps) {
    for (int i = 0; i < _ev_rect_count; i++) {
        WLX_Rect g = _ev_rects[i].r;
        if (fabsf(g.x - want.x) <= eps && fabsf(g.y - want.y) <= eps
            && fabsf(g.w - want.w) <= eps && fabsf(g.h - want.h) <= eps) return true;
    }
    return false;
}

// ============================================================================
// gc_: test_editor_geom_cache.c
// ============================================================================

static unsigned long long gc_calls;

static void gc_counting_measure(const char *text, size_t len, WLX_Text_Style style,
                                float *out_w, float *out_h, void *user) {
    (void)user;
    (void)text;
    gc_calls++;
    int fs = style.font_size > 0 ? style.font_size : 10;
    if (out_w) *out_w = (float)len * (float)fs * 0.5f;
    if (out_h) *out_h = (float)fs;
}

static void gc_ctx_init(WLX_Context *ctx, float w, float h) {
    test_ctx_init(ctx, w, h);
    ctx->backend.measure_text = gc_counting_measure;
    gc_calls = 0;
}

// One editor frame with full input control; returns this frame's measure
// call count. font_size parametrized for the environment-epoch tests.
static unsigned long long gc_frame_opt(WLX_Context *ctx, char *buf, size_t cap,
    size_t *len, uint32_t rev, bool wrap, int font_size,
    int mx, int my, bool clicked, float wheel, uint32_t mods,
    const bool *keys_pressed, const char *text)
{
    gc_calls = 0;
    test_frame_begin_full(ctx, mx, my, clicked, clicked, wheel,
        NULL, keys_pressed, NULL, mods, text);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    (void)wlx_editor_impl(ctx, NULL, buf, cap, len,
        wlx_default_editor_opt(.content_padding = 4, .font_size = font_size,
            .border_width = 0, .revision = rev, .wrap = wrap),
        "gc_editor", 1);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return gc_calls;
}

static unsigned long long gc_frame(WLX_Context *ctx, char *buf, size_t cap,
    size_t *len, uint32_t rev, bool wrap)
{
    return gc_frame_opt(ctx, buf, cap, len, rev, wrap, 10, 0, 0, false, 0.0f, 0, NULL, NULL);
}

static unsigned long long gc_frame_click(WLX_Context *ctx, char *buf, size_t cap,
    size_t *len, uint32_t rev, bool wrap, int mx, int my)
{
    return gc_frame_opt(ctx, buf, cap, len, rev, wrap, 10, mx, my, true, 0.0f, 0, NULL, NULL);
}

static unsigned long long gc_frame_text(WLX_Context *ctx, char *buf, size_t cap,
    size_t *len, uint32_t rev, bool wrap, const char *text)
{
    return gc_frame_opt(ctx, buf, cap, len, rev, wrap, 10, 0, 0, false, 0.0f, 0, NULL, text);
}

static unsigned long long gc_frame_key(WLX_Context *ctx, char *buf, size_t cap,
    size_t *len, uint32_t rev, bool wrap, WLX_Key_Code key, uint32_t mods)
{
    bool keys[WLX_KEY_COUNT] = {0};
    keys[key] = true;
    return gc_frame_opt(ctx, buf, cap, len, rev, wrap, 10, 0, 0, false, 0.0f, mods, keys, NULL);
}

static WLX_Line_Index *gc_index(WLX_Context *ctx) {
    return ctx->editor_indices.count > 0 ? &ctx->editor_indices.items[0] : NULL;
}

static WLX_Editor_State *gc_state(WLX_Context *ctx) {
    for (size_t i = 0; i < ctx->states.capacity; i++) {
        WLX_State_Map_Slot *slot = &ctx->states.slots[i];
        if (slot->id != 0 && slot->data_size == sizeof(WLX_Editor_State))
            return (WLX_Editor_State *)slot->data;
    }
    return NULL;
}

// Every used entry must key a real line of the current index: line_start an
// indexed hard line start and line_next that line's following offset. This
// is the store's core safety invariant after any invalidation path.
static void gc_assert_store_keys_valid(WLX_Context *ctx, size_t doc_len) {
    WLX_Line_Index *idx = gc_index(ctx);
    ASSERT_TRUE(idx != NULL);
    WLX_Text_Geom_Store *s = &idx->geom;
    for (size_t i = 0; i < s->count; i++) {
        WLX_Text_Geom_Entry *e = &s->entries[i];
        if (!e->used) continue;
        size_t line = wlx_line_index_line_of(idx, e->line_start);
        ASSERT_EQ_INT((long)idx->offsets[line], (long)e->line_start);
        size_t next = line + 1 < idx->count ? idx->offsets[line + 1] : doc_len;
        ASSERT_EQ_INT((long)next, (long)e->line_next);
    }
}

// Fill buf with n 4-byte lines "l00\n".."lNN\n", returning the length.
static size_t gc_fill_lines(char *buf, size_t cap, size_t n) {
    size_t off = 0;
    for (size_t i = 0; i < n && off + 4 < cap; i++) {
        buf[off++] = 'l';
        buf[off++] = (char)('0' + (i / 10) % 10);
        buf[off++] = (char)('0' + i % 10);
        buf[off++] = '\n';
    }
    buf[off] = '\0';
    return off;
}

// ============================================================================
// wo_: test_editor_windowed_origin.c
// ============================================================================

enum { WO_BAND_X_ = 9, WO_BAND_W_ = 383 };
#define WO_UNIT_W_ 5.0f

static unsigned long long wo_calls;

static void wo_counting_measure(const char *text, size_t len, WLX_Text_Style style,
                                float *out_w, float *out_h, void *user) {
    (void)user;
    (void)text;
    wo_calls++;
    int fs = style.font_size > 0 ? style.font_size : 10;
    if (out_w) *out_w = (float)len * (float)fs * 0.5f;
    if (out_h) *out_h = (float)fs;
}

#define WO_MAX_TEXTS_ 32
static struct { char text[80]; float x; float y; size_t len; } wo_texts[WO_MAX_TEXTS_];
static int wo_text_count;

static void wo_capture_draw_text(const char *text, size_t text_len, float x, float y, WLX_Text_Style style, void *user) {
    (void)user;
    (void)style;
    if (wo_text_count < WO_MAX_TEXTS_) {
        const char *src = text ? text : "";
        size_t len = text_len;
        wo_texts[wo_text_count].len = len;
        if (len >= sizeof(wo_texts[0].text)) len = sizeof(wo_texts[0].text) - 1;
        memcpy(wo_texts[wo_text_count].text, src, len);
        wo_texts[wo_text_count].text[len] = '\0';
        wo_texts[wo_text_count].x = x;
        wo_texts[wo_text_count].y = y;
        wo_text_count++;
    }
}

#define WO_MAX_RECTS_ 64
static WLX_Rect wo_rects[WO_MAX_RECTS_];
static int wo_rect_count;

static void wo_capture_draw_rect(WLX_Rect r, WLX_Color c, void *user) {
    (void)user;
    (void)c;
    if (wo_rect_count < WO_MAX_RECTS_) wo_rects[wo_rect_count++] = r;
}

static void wo_reset_captures(void) {
    memset(wo_texts, 0, sizeof(wo_texts));
    wo_text_count = 0;
    memset(wo_rects, 0, sizeof(wo_rects));
    wo_rect_count = 0;
}

// advances true installs the batched measure callback; both measurement
// paths must produce identical origin geometry on the shared mock model.
static void wo_ctx_init_w(WLX_Context *ctx, bool advances, float ctx_w) {
    test_ctx_init(ctx, ctx_w, 100);
    ctx->backend.measure_text = wo_counting_measure;
    ctx->backend.draw_text = wo_capture_draw_text;
    if (advances) test_install_mock_advances(ctx);
    wo_calls = 0;
    wo_reset_captures();
}

static void wo_ctx_init(WLX_Context *ctx, bool advances) {
    wo_ctx_init_w(ctx, advances, 400);
}

static unsigned long long wo_frame_full(WLX_Context *ctx, char *buf, size_t cap,
    size_t *len, int mx, int my, bool clicked, float wheel, uint32_t mods,
    const bool *keys_pressed, const char *text)
{
    wo_calls = 0;
    wo_reset_captures();
    test_frame_begin_full(ctx, mx, my, clicked, clicked, wheel,
        NULL, keys_pressed, NULL, mods, text);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    (void)wlx_editor_impl(ctx, NULL, buf, cap, len,
        wlx_default_editor_opt(.content_padding = 4, .font_size = 10,
            .border_width = 0),
        "wo_editor", 1);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return wo_calls;
}

static unsigned long long wo_frame(WLX_Context *ctx, char *buf, size_t cap, size_t *len) {
    return wo_frame_full(ctx, buf, cap, len, 0, 0, false, 0.0f, 0, NULL, NULL);
}

static unsigned long long wo_frame_key(WLX_Context *ctx, char *buf, size_t cap,
    size_t *len, WLX_Key_Code key, uint32_t mods)
{
    bool keys[WLX_KEY_COUNT] = {0};
    keys[key] = true;
    return wo_frame_full(ctx, buf, cap, len, 200, 50, false, 0.0f, mods, keys, NULL);
}

static WLX_Editor_State *wo_state(WLX_Context *ctx) {
    for (size_t i = 0; i < ctx->states.capacity; i++) {
        WLX_State_Map_Slot *slot = &ctx->states.slots[i];
        if (slot->id != 0 && slot->data_size == sizeof(WLX_Editor_State))
            return (WLX_Editor_State *)slot->data;
    }
    return NULL;
}

static WLX_Line_Index *wo_index(WLX_Context *ctx) {
    return ctx->editor_indices.count > 0 ? &ctx->editor_indices.items[0] : NULL;
}

static WLX_Text_Geom_Entry *wo_entry(WLX_Context *ctx, size_t line_start) {
    WLX_Line_Index *idx = wo_index(ctx);
    if (idx == NULL) return NULL;
    for (size_t i = 0; i < idx->geom.count; i++) {
        WLX_Text_Geom_Entry *e = &idx->geom.entries[i];
        if (e->used && e->line_start == line_start) return e;
    }
    return NULL;
}

static float wo_caret_x(WLX_Context *ctx, char *buf, size_t len, size_t caret) {
    WLX_Line_Index *idx = wo_index(ctx);
    WLX_Text_Style ts = { .font_size = 10 };
    return wlx_editor_caret_x(&(WLX_Text_Measure_Args){ ctx, buf, len, ts, 20.0f, 0.0f }, &idx->geom, len, 0, caret, WLX_TEXT_X_ANCHORED);
}

static size_t wo_offset_at_x(WLX_Context *ctx, char *buf, size_t len,
    float scroll_x, float content_x)
{
    WLX_Line_Index *idx = wo_index(ctx);
    WLX_Text_Style ts = { .font_size = 10 };
    return wlx_editor_offset_at_x(&(WLX_Text_Measure_Args){ ctx, buf, len, ts, 20.0f, 0.0f }, 10.0f, idx,
        &idx->geom, 0, scroll_x + (float)WO_BAND_W_, (float)WO_BAND_W_, content_x);
}

// One giant hard line of 'a' (no newline): 8000 units = 40000px, nearly
// eight budget windows wide.
enum { WO_GIANT_ = 8000 };

static size_t wo_fill_giant(char *buf, size_t cap) {
    size_t n = WO_GIANT_ < cap - 1 ? WO_GIANT_ : cap - 1;
    memset(buf, 'a', n);
    buf[n] = '\0';
    return n;
}

// The additive-mock exactness invariant for tab-free content: an origin's
// frozen x always equals 5px times its byte offset, whether it was set at
// the line start, stitched, or estimated across a far jump.
static void wo_assert_origin_exact(WLX_Context *ctx, size_t line_start) {
    WLX_Text_Geom_Entry *e = wo_entry(ctx, line_start);
    ASSERT_TRUE(e != NULL);
    ASSERT_EQ_F(WO_UNIT_W_ * (float)e->origin_rel, e->origin_x, 0.01f);
}

// ============================================================================
// ew_: test_editor_wrap.c
// ============================================================================

// Editor call with wrap controls; same fixture geometry as ev_editor.
static bool ew_editor(WLX_Context *ctx, char *buf, size_t cap, size_t *len, uint32_t revision,
                      bool wrap, bool line_numbers) {
    bool focused = false;
    (void)wlx_editor_impl(ctx, NULL, buf, cap, len,
        wlx_default_editor_opt(.content_padding = 4, .font_size = 10,
            .border_width = 0, .revision = revision, .out_focused = &focused,
            .wrap = wrap, .line_numbers = line_numbers),
        __FILE__, __LINE__);
    return focused;
}

static bool ew_frame_full(WLX_Context *ctx, char *buf, size_t cap, size_t *len, uint32_t rev,
                          bool wrap, bool line_numbers,
                          int mx, int my, bool down, bool clicked, float wheel) {
    test_frame_begin_full(ctx, mx, my, down, clicked, wheel, NULL, NULL, NULL, 0, NULL);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    bool focused = ew_editor(ctx, buf, cap, len, rev, wrap, line_numbers);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return focused;
}

static bool ew_frame(WLX_Context *ctx, char *buf, size_t cap, size_t *len, uint32_t rev) {
    return ew_frame_full(ctx, buf, cap, len, rev, true, false, 200, 50, false, false, 0.0f);
}

// ============================================================================
// tue_: test_text_undo.c
// ============================================================================

// Index parity: the editor's hard-line index equals a fresh scan of the
// document, and every retained geometry entry is keyed by a live line.
static bool tue_index_consistent(WLX_Context *ctx, const char *doc, size_t len) {
    WLX_Line_Index *idx = ev_index(ctx);
    if (idx == NULL || idx->count == 0 || idx->offsets[0] != 0) return false;
    size_t line = 0;
    for (size_t i = 0; i < len; i++) {
        if (doc[i] != '\n') continue;
        line++;
        if (line >= idx->count || idx->offsets[line] != i + 1) return false;
    }
    if (line + 1 != idx->count) return false;
    const WLX_Text_Geom_Store *g = &idx->geom;
    for (size_t i = 0; i < g->count; i++) {
        const WLX_Text_Geom_Entry *e = &g->entries[i];
        if (!e->used) continue;
        size_t ln = wlx_line_index_line_of(idx, e->line_start);
        if (ln >= idx->count || idx->offsets[ln] != e->line_start) return false;
        size_t next = ln + 1 < idx->count ? idx->offsets[ln + 1] : len;
        if (e->line_next != next) return false;
    }
    return true;
}

#endif // TESTS_FIXTURES_EDITOR_H_
