// test_mock_backend.h - no-op WLX_Backend stubs and frame simulation helpers
// Include after wollix.h (with WOLLIX_IMPLEMENTATION), and after tests.h where
// a program uses it.
//
// Provides:
//   mock_backend()                 - fully populated WLX_Backend with no-op draws
//   test_ctx_init(ctx, w, h)      - zero-init a WLX_Context with mock backend
//   test_frame_begin(ctx, ...)    - begin a frame with mouse state
//   test_frame_begin_ex(ctx, ...) - begin a frame with mouse + keyboard state
//   test_frame_end(ctx)           - end a frame

#ifndef TEST_MOCK_BACKEND_H_
#define TEST_MOCK_BACKEND_H_

#include <stdio.h>
#include <stdlib.h>

// ============================================================================
// What no backend is handed
// ============================================================================
//
// An outline or a line below 1 px, or a ring with a negative inner radius: the
// core turns those into what every backend can draw. Whatever a test draws is
// checked, in the stubs below and, for a test with callbacks of its own, in the
// frame's commands (test_frame_end). It fails the test, or stops a standalone
// program that does without tests.h.

#ifdef TESTS_H_
#define MOCK_CHECK_FAIL() (_test_current_failed = 1)
#else
#define MOCK_CHECK_FAIL() abort()
#endif

static void mock_check_stroke(const char *what, float thick) {
    if (thick >= 1.0f) return;
    fprintf(stderr, "    the backend is handed %s %g px thick\n", what, (double)thick);
    MOCK_CHECK_FAIL();
}

static void mock_check_ring(float inner_r, float outer_r) {
    if (inner_r >= 0.0f && (inner_r == 0.0f || outer_r - inner_r >= 0.999f)) return;
    fprintf(stderr, "    the backend is handed a ring from %g to %g\n", (double)inner_r, (double)outer_r);
    MOCK_CHECK_FAIL();
}

static void mock_check_commands(const WLX_Context *ctx) {
    const WLX_Cmd *cmds = wlx_pool_commands(ctx);
    for (size_t i = 0; i < ctx->arena.commands.count; i++) {
        const WLX_Cmd *c = &cmds[i];
        if (c->type == WLX_CMD_RECT_LINES) mock_check_stroke("an outline", c->data.rect_lines.thick);
        if (c->type == WLX_CMD_RECT_ROUNDED_LINES)
            mock_check_stroke("a rounded outline", c->data.rect_rounded_lines.thick);
        if (c->type == WLX_CMD_LINE) mock_check_stroke("a line", c->data.line.thick);
        if (c->type == WLX_CMD_RING) mock_check_ring(c->data.ring.inner_r, c->data.ring.outer_r);
    }
}

// ============================================================================
// No-op draw stubs
// ============================================================================

static void noop_draw_rect(WLX_Rect r, WLX_Color c, void *user) {
    (void)user;
    (void)r; (void)c;
}

static float _mock_last_border_thick = 0.0f;
static WLX_Color _mock_last_border_color = {0};
static void noop_draw_rect_lines(WLX_Rect r, float thick, WLX_Color c, void *user) {
    (void)user;
    mock_check_stroke("an outline", thick);
    _mock_last_border_thick = thick;
    _mock_last_border_color = c;
    (void)r;
}

static void noop_draw_rect_rounded(WLX_Rect r, float roundness, int segments, WLX_Color c, void *user) {
    (void)user;
    (void)r; (void)roundness; (void)segments; (void)c;
}

static void noop_draw_rect_rounded_lines(WLX_Rect r, float roundness, int segments, float thick, WLX_Color c, void *user) {
    (void)user;
    mock_check_stroke("a rounded outline", thick);
    (void)r; (void)roundness; (void)segments; (void)c;
}

static int _mock_circle_call_count = 0;
static float _mock_last_circle_cx = 0;
static float _mock_last_circle_cy = 0;
static float _mock_last_circle_radius = 0;
static void noop_draw_circle(float cx, float cy, float radius, int segments, WLX_Color c, void *user) {
    (void)user;
    _mock_circle_call_count++;
    _mock_last_circle_cx = cx;
    _mock_last_circle_cy = cy;
    _mock_last_circle_radius = radius;
    (void)segments; (void)c;
}

static int _mock_ring_call_count = 0;
static float _mock_last_ring_cx = 0;
static float _mock_last_ring_cy = 0;
static float _mock_last_ring_inner_r = 0;
static float _mock_last_ring_outer_r = 0;
static void noop_draw_ring(float cx, float cy, float inner_r, float outer_r, int segments, WLX_Color c, void *user) {
    (void)user;
    mock_check_ring(inner_r, outer_r);
    _mock_ring_call_count++;
    _mock_last_ring_cx = cx;
    _mock_last_ring_cy = cy;
    _mock_last_ring_inner_r = inner_r;
    _mock_last_ring_outer_r = outer_r;
    (void)segments; (void)c;
}

static void noop_draw_line(float x1, float y1, float x2, float y2, float thick, WLX_Color c, void *user) {
    (void)user;
    mock_check_stroke("a line", thick);
    (void)x1; (void)y1; (void)x2; (void)y2; (void)c;
}

static void noop_draw_text(const char *text, size_t text_len, float x, float y, WLX_Text_Style style, void *user) {
    (void)text_len;
    (void)user;
    (void)text; (void)x; (void)y; (void)style;
}

static void noop_draw_texture(WLX_Texture tex, WLX_Rect src, WLX_Rect dst, WLX_Color tint, void *user) {
    (void)user;
    (void)tex; (void)src; (void)dst; (void)tint;
}

static void noop_begin_scissor(WLX_Rect r, void *user) {
    (void)user;
    (void)r;
}

static void noop_end_scissor(void *user) {
    (void)user;
}

static float noop_get_frame_time(void *user) {
    (void)user;
    return 1.0f / 60.0f;  // fixed 60 fps
}

// ----------------------------------------------------------------------------
// Clipboard stub: a growable heap buffer standing in for the system clipboard
// so copy/cut/paste round-trips of any size are testable without a real
// backend (mirrors the adapters' grow-and-reuse transports). Never freed
// (test-process lifetime).
// ----------------------------------------------------------------------------
static char  *_mock_clipboard = NULL;
static size_t _mock_clipboard_cap = 0;

static const char *mock_clipboard_get(void *user) {
    (void)user;
    return _mock_clipboard != NULL ? _mock_clipboard : "";
}

static void mock_clipboard_set(const char *text, size_t len, void *user) {
    (void)user;
    if (!wlx_buf_reserve(&_mock_clipboard, &_mock_clipboard_cap, len + 1)) return;
    if (len > 0) memcpy(_mock_clipboard, text, len);
    _mock_clipboard[len] = '\0';
}

// Seed/inspect the stub clipboard from tests.
static inline void test_set_clipboard(const char *text) {
    mock_clipboard_set(text, text ? strlen(text) : 0, NULL);
}

static inline const char *test_get_clipboard(void) {
    return _mock_clipboard;
}

// ============================================================================
// Deterministic text measurement
// ============================================================================

// Simple proportional model: each character is (font_size * 0.5) wide,
// height equals font_size. Defaults to font_size=10 when style has 0.
static void mock_measure_text(const char *text, size_t text_len, WLX_Text_Style style, float *out_w, float *out_h, void *user) {
    (void)text;
    (void)user;
    int fs = style.font_size > 0 ? style.font_size : 10;
    size_t len = text_len;
    if (out_w) *out_w = (float)len * (float)fs * 0.5f;
    if (out_h) *out_h = (float)fs;
}

// Content-dependent-height variant: width as above, height equals
// font_size plus the measured byte count, so the height of a measured
// prefix differs from any fixed reference line height. Installed by
// suites that pin which measurement path filled a record's height (the
// per-unit path stores this measured height; the batched advances path
// substitutes the build's uniform line_h).
static void mock_measure_text_tall(const char *text, size_t text_len, WLX_Text_Style style, float *out_w, float *out_h, void *user) {
    (void)text;
    (void)user;
    int fs = style.font_size > 0 ? style.font_size : 10;
    size_t len = text_len;
    if (out_w) *out_w = (float)len * (float)fs * 0.5f;
    if (out_h) *out_h = (float)fs + (float)len;
}

static inline void test_install_mock_tall_measure(WLX_Context *ctx) {
    ctx->backend.measure_text = mock_measure_text_tall;
}

// Cumulative advances of the same per-byte model: the advance at unit end
// k equals the mock measure of the k-byte prefix, so geometry built through
// the callback is bit-identical to per-unit prefix measuring. Opt-in via
// test_install_mock_advances so existing suites keep exercising the
// per-unit fallback path. Calls are counted so suites can assert which
// builds batched and which stayed per-unit.
static int _mock_advances_calls = 0;

static size_t mock_measure_text_advances(const char *text, size_t len,
        WLX_Text_Style style, const size_t *unit_ends, size_t unit_count,
        float *out_advances, void *user) {
    (void)user;
    (void)text; (void)len;
    _mock_advances_calls++;
    int fs = style.font_size > 0 ? style.font_size : 10;
    for (size_t i = 0; i < unit_count; i++)
        out_advances[i] = (float)unit_ends[i] * (float)fs * 0.5f;
    return unit_count;
}

static inline void test_install_mock_advances(WLX_Context *ctx) {
    ctx->backend.measure_text_advances = mock_measure_text_advances;
}

static inline void test_reset_mock_advances_calls(void) {
    _mock_advances_calls = 0;
}

static inline int test_mock_advances_calls(void) {
    return _mock_advances_calls;
}

// ============================================================================
// Cursor-shape recording stub
// ============================================================================

static WLX_Cursor_Shape _mock_last_cursor = WLX_CURSOR_ARROW;
static int _mock_cursor_calls = 0;

static void mock_set_cursor(WLX_Cursor_Shape shape, void *user) {
    (void)user;
    _mock_last_cursor = shape;
    _mock_cursor_calls++;
}

// Last shape the core pushed through set_cursor (ARROW before any push).
static inline WLX_Cursor_Shape mock_last_cursor(void) {
    return _mock_last_cursor;
}

static inline int mock_cursor_calls(void) {
    return _mock_cursor_calls;
}

static inline void test_reset_mock_cursor(void) {
    _mock_last_cursor = WLX_CURSOR_ARROW;
    _mock_cursor_calls = 0;
}

// Composition anchor log: every value the core pushed through
// set_text_input_area, in order, so a test can assert the edge sequence
// (inactive -> active -> moved -> inactive) and the pushed geometry.
#define MOCK_TIA_LOG_CAP 32
static WLX_Text_Input_Area _mock_tia_log[MOCK_TIA_LOG_CAP];
static int _mock_tia_count = 0;

static void mock_set_text_input_area(const WLX_Text_Input_Area *area, void *user) {
    (void)user;
    if (_mock_tia_count < MOCK_TIA_LOG_CAP) _mock_tia_log[_mock_tia_count] = *area;
    _mock_tia_count++;
}

static inline int mock_tia_calls(void) { return _mock_tia_count; }

// The i-th pushed anchor (0-based); a zero anchor past the log.
static inline WLX_Text_Input_Area mock_tia_at(int i) {
    WLX_Text_Input_Area zero;
    memset(&zero, 0, sizeof(zero));
    return (i >= 0 && i < _mock_tia_count && i < MOCK_TIA_LOG_CAP) ? _mock_tia_log[i] : zero;
}

static inline WLX_Text_Input_Area mock_tia_last(void) {
    return mock_tia_at(_mock_tia_count - 1);
}

static inline void test_reset_mock_tia(void) {
    memset(_mock_tia_log, 0, sizeof(_mock_tia_log));
    _mock_tia_count = 0;
}

// Input claims: how many times the core pushed through set_input_claims, and
// the last value it pushed. Installed in the default mock table, so every
// test also runs the claims at each wlx_end; a test that needs the callback
// absent clears it.
static WLX_Input_Claims _mock_claims_last;
static int _mock_claims_count = 0;

static void mock_set_input_claims(const WLX_Input_Claims *claims, void *user) {
    (void)user;
    _mock_claims_last = *claims;
    _mock_claims_count++;
}

static inline int mock_claims_calls(void) { return _mock_claims_count; }

// The last pushed claims; zero claims (nothing claimed) before any push,
// which is where a platform starts.
static inline WLX_Input_Claims mock_claims_last(void) { return _mock_claims_last; }

static inline void test_reset_mock_claims(void) {
    memset(&_mock_claims_last, 0, sizeof(_mock_claims_last));
    _mock_claims_count = 0;
}

// ============================================================================
// Mock backend constructor
// ============================================================================

// Built by assignment rather than as a designated compound literal so the
// header also compiles as C++ (the C++ caller gate includes it).
static inline WLX_Backend mock_backend(void) {
    WLX_Backend b;
    memset(&b, 0, sizeof(b));
    b.contract_version        = WLX_BACKEND_CONTRACT_VERSION;
    b.user                    = NULL;
    b.draw_rect               = noop_draw_rect;
    b.draw_rect_lines         = noop_draw_rect_lines;
    b.draw_rect_rounded       = noop_draw_rect_rounded;
    b.draw_rect_rounded_lines = noop_draw_rect_rounded_lines;
    b.draw_circle             = noop_draw_circle;
    b.draw_ring               = noop_draw_ring;
    b.draw_line               = noop_draw_line;
    b.draw_text               = noop_draw_text;
    b.measure_text            = mock_measure_text;
    b.draw_texture            = noop_draw_texture;
    b.begin_scissor           = noop_begin_scissor;
    b.end_scissor             = noop_end_scissor;
    b.get_frame_time          = noop_get_frame_time;
    b.clipboard_get           = mock_clipboard_get;
    b.clipboard_set           = mock_clipboard_set;
    b.set_cursor              = mock_set_cursor;
    b.set_text_input_area     = mock_set_text_input_area;
    b.set_input_claims        = mock_set_input_claims;
    return b;
}

// ============================================================================
// Draw-stream recorder
// ============================================================================
//
// Records the shape of what a frame draws (rect-bounded primitives and text)
// so two widgets can be compared call-for-call. Install with
// test_stream_install(ctx), reset per frame with test_stream_reset(), and
// compare two recordings with test_stream_equal(). Colors are recorded too,
// so a hover/disabled tint difference shows up.

typedef struct {
    int       kind;     // 1 rect, 2 rect_lines, 3 rounded, 4 rounded_lines, 5 text
    WLX_Rect  rect;     // text: x, y in rect.x/rect.y, len in rect.w
    float     a, b;     // thickness / roundness extras
    WLX_Color color;
} Test_Stream_Cmd;

#define TEST_STREAM_MAX 128
typedef struct {
    Test_Stream_Cmd cmds[TEST_STREAM_MAX];
    int count;
} Test_Stream;

static Test_Stream _test_stream;

static void _test_stream_push(int kind, WLX_Rect r, float a, float b, WLX_Color c) {
    if (_test_stream.count >= TEST_STREAM_MAX) return;
    Test_Stream_Cmd cmd = { kind, r, a, b, c };
    _test_stream.cmds[_test_stream.count++] = cmd;
}
static void _ts_rect(WLX_Rect r, WLX_Color c, void *user) {
    (void)user; _test_stream_push(1, r, 0, 0, c); }
static void _ts_rect_lines(WLX_Rect r, float t, WLX_Color c, void *user) {
    (void)user; _test_stream_push(2, r, t, 0, c); }
static void _ts_rounded(WLX_Rect r, float ro, int seg, WLX_Color c, void *user) {
    (void)user; _test_stream_push(3, r, ro, (float)seg, c); }
static void _ts_rounded_lines(WLX_Rect r, float ro, int seg, float t, WLX_Color c, void *user) {
    (void)user; (void)seg; _test_stream_push(4, r, ro, t, c); }
static void _ts_text(const char *text, size_t text_len, float x, float y, WLX_Text_Style st, void *user) {
    (void)user;
    (void)text;
    _test_stream_push(5, wlx_rect(x, y, (float)(text_len), (float)st.font_size), 0, 0, st.color);
}

static inline void test_stream_install(WLX_Context *ctx) {
    ctx->backend.draw_rect               = _ts_rect;
    ctx->backend.draw_rect_lines         = _ts_rect_lines;
    ctx->backend.draw_rect_rounded       = _ts_rounded;
    ctx->backend.draw_rect_rounded_lines = _ts_rounded_lines;
    ctx->backend.draw_text               = _ts_text;
}
static inline void test_stream_reset(void) { _test_stream.count = 0; }
static inline Test_Stream test_stream_take(void) {
    Test_Stream s = _test_stream;
    _test_stream.count = 0;
    return s;
}
static inline bool test_stream_equal(const Test_Stream *a, const Test_Stream *b) {
    if (a->count != b->count) return false;
    for (int i = 0; i < a->count; i++) {
        const Test_Stream_Cmd *x = &a->cmds[i], *y = &b->cmds[i];
        if (x->kind != y->kind) return false;
        if (x->rect.x != y->rect.x || x->rect.y != y->rect.y
                || x->rect.w != y->rect.w || x->rect.h != y->rect.h) return false;
        if (x->a != y->a || x->b != y->b) return false;
        if (x->color.r != y->color.r || x->color.g != y->color.g
                || x->color.b != y->color.b || x->color.a != y->color.a) return false;
    }
    return true;
}

// ============================================================================
// Context initialization
// ============================================================================

// The editing command modifier for the platform under test, as
// wlx_mod_command_down resolves it: Cmd on Apple platforms, Ctrl elsewhere.
// Every chord a suite stages goes through this so a platform is never
// hard-coded at a call site.
static inline uint32_t test_command_mod(void) {
#if defined(__APPLE__)
    return WLX_MOD_SUPER;
#else
    return WLX_MOD_CTRL;
#endif
}

// Zero-initialize a WLX_Context, attach mock backend, and set the root rect.
// Call once before a sequence of test_frame_begin/end pairs.
static inline void test_ctx_init(WLX_Context *ctx, float w, float h) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->backend = mock_backend();
    ctx->rect = wlx_rect(0, 0, w, h);
}

// ============================================================================
// Frame simulation - staged input
// ============================================================================

// Internal: cached input state set before wlx_begin's input handler callback.
static WLX_Input_State _test_staged_input = {0};

static void _test_input_handler(WLX_Context *ctx) {
    ctx->input = _test_staged_input;
}

// Begin a frame with the given mouse state.
// mouse_down  = button is currently held this frame
// mouse_clicked = button transitioned to down this frame (one-shot)
static inline void test_frame_begin(WLX_Context *ctx, int mx, int my,
                                     bool mouse_down, bool mouse_clicked) {
    memset(&_test_staged_input, 0, sizeof(_test_staged_input));
    _test_staged_input.mouse_x       = mx;
    _test_staged_input.mouse_y       = my;
    _test_staged_input.mouse_down    = mouse_down;
    _test_staged_input.mouse_clicked = mouse_clicked;
    wlx_begin(ctx, ctx->rect, _test_input_handler);
}

// Begin a frame with full mouse + keyboard state.
static inline void test_frame_begin_ex(WLX_Context *ctx, int mx, int my,
                                        bool mouse_down, bool mouse_clicked,
                                        float wheel_delta,
                                        const bool keys_down[WLX_KEY_COUNT],
                                        const bool keys_pressed[WLX_KEY_COUNT],
                                        const char *text_input) {
    memset(&_test_staged_input, 0, sizeof(_test_staged_input));
    _test_staged_input.mouse_x       = mx;
    _test_staged_input.mouse_y       = my;
    _test_staged_input.mouse_down    = mouse_down;
    _test_staged_input.mouse_clicked = mouse_clicked;
    _test_staged_input.wheel_delta   = wheel_delta;
    if (keys_down) {
        memcpy(_test_staged_input.keys_down, keys_down, sizeof(_test_staged_input.keys_down));
    }
    if (keys_pressed) {
        memcpy(_test_staged_input.keys_pressed, keys_pressed, sizeof(_test_staged_input.keys_pressed));
    }
    if (text_input) {
        size_t len = strlen(text_input);
        if (len >= sizeof(_test_staged_input.text_input))
            len = sizeof(_test_staged_input.text_input) - 1;
        memcpy(_test_staged_input.text_input, text_input, len);
        _test_staged_input.text_input[len] = '\0';
    }
    wlx_begin(ctx, ctx->rect, _test_input_handler);
}

// Begin a frame with full mouse + keyboard state plus modifier bits and OS
// auto-repeat ticks. keys_repeated and modifiers default to none in the simpler
// helpers above (the staged input is zeroed each frame).
static inline void test_frame_begin_full(WLX_Context *ctx, int mx, int my,
                                         bool mouse_down, bool mouse_clicked,
                                         float wheel_delta,
                                         const bool keys_down[WLX_KEY_COUNT],
                                         const bool keys_pressed[WLX_KEY_COUNT],
                                         const bool keys_repeated[WLX_KEY_COUNT],
                                         uint32_t modifiers,
                                         const char *text_input) {
    memset(&_test_staged_input, 0, sizeof(_test_staged_input));
    _test_staged_input.mouse_x       = mx;
    _test_staged_input.mouse_y       = my;
    _test_staged_input.mouse_down    = mouse_down;
    _test_staged_input.mouse_clicked = mouse_clicked;
    _test_staged_input.wheel_delta   = wheel_delta;
    _test_staged_input.modifiers     = modifiers;
    if (keys_down) {
        memcpy(_test_staged_input.keys_down, keys_down, sizeof(_test_staged_input.keys_down));
    }
    if (keys_pressed) {
        memcpy(_test_staged_input.keys_pressed, keys_pressed, sizeof(_test_staged_input.keys_pressed));
    }
    if (keys_repeated) {
        memcpy(_test_staged_input.keys_repeated, keys_repeated, sizeof(_test_staged_input.keys_repeated));
    }
    if (text_input) {
        size_t len = strlen(text_input);
        if (len >= sizeof(_test_staged_input.text_input))
            len = sizeof(_test_staged_input.text_input) - 1;
        memcpy(_test_staged_input.text_input, text_input, len);
        _test_staged_input.text_input[len] = '\0';
    }
    wlx_begin(ctx, ctx->rect, _test_input_handler);
}

// Begin a frame from a fully caller-populated input state. Widest tier:
// stages the whole struct verbatim, so tests reach every contract field
// (buttons, wheel axes) without another parameter-list helper.
static inline void test_frame_begin_input(WLX_Context *ctx, const WLX_Input_State *input) {
    _test_staged_input = *input;
    wlx_begin(ctx, ctx->rect, _test_input_handler);
}

// Begin a frame carrying committed text and a composition string with its
// codepoint cursor and selected-clause length (-1 = unknown), mouse at
// rest and no keys. NULL stages an empty channel. Both strings are copied
// whole up to their field capacity minus the NUL.
static inline void test_frame_begin_ime(WLX_Context *ctx, const char *text_input,
                                        const char *preedit, int32_t preedit_cursor,
                                        int32_t preedit_sel_len) {
    memset(&_test_staged_input, 0, sizeof(_test_staged_input));
    _test_staged_input.mouse_x = 200;
    _test_staged_input.mouse_y = 50;
    if (text_input) {
        size_t len = strlen(text_input);
        if (len >= sizeof(_test_staged_input.text_input))
            len = sizeof(_test_staged_input.text_input) - 1;
        memcpy(_test_staged_input.text_input, text_input, len);
        _test_staged_input.text_input[len] = '\0';
    }
    if (preedit) {
        size_t len = strlen(preedit);
        if (len >= sizeof(_test_staged_input.preedit))
            len = sizeof(_test_staged_input.preedit) - 1;
        memcpy(_test_staged_input.preedit, preedit, len);
        _test_staged_input.preedit[len] = '\0';
    }
    _test_staged_input.preedit_cursor = preedit_cursor;
    _test_staged_input.preedit_sel_len = preedit_sel_len;
    wlx_begin(ctx, ctx->rect, _test_input_handler);
}

// End the current frame.
static inline void test_frame_end(WLX_Context *ctx) {
    // Drain any open containers so wlx_end doesn't report, each with the end
    // that closes it.
    while (ctx->arena.layouts.count > 0) {
        const WLX_Layout *top = &wlx_pool_layouts(ctx)[ctx->arena.layouts.count - 1];
        if (top->owner == WLX_OWNER_SCROLL_PANEL)  wlx_scroll_panel_end(ctx);
        else if (top->owner == WLX_OWNER_OVERLAY)  wlx_overlay_end(ctx);
        else                                       wlx_layout_end(ctx);
    }
    wlx_end(ctx);
    mock_check_commands(ctx);
}

#endif // TEST_MOCK_BACKEND_H_
