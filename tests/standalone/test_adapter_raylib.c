// test_adapter_raylib.c - the Raylib adapter's input path,
// wlx_raylib_wait_frame, the gamepad as keys, its text draw, its rounded
// outline and its clipboard cap against a Raylib stand-in.
//
// Raylib's PollInputEvents erases what the poll before it brought: press
// edges, repeat flags, the wheel, the character queue, a close request, a
// resize. A helper that polls while it waits therefore has to stop at the
// first sign of input, and that cannot be watched from outside a real
// window. This TU compiles the adapter against the real raylib.h but links
// no Raylib: it defines the Raylib functions the input path calls, over a
// scripted event list and a clock it owns, with the real poll's erasing
// behaviour. No window and no display.
//
// Build: make test-raylib (needs raylib.h on the include path, no library).
//
// Never reference wlx_backend_raylib() or wlx_context_init_raylib() here:
// they take the address of every draw callback and would pull the rest of
// Raylib into the link.

#include <raylib.h>
// A small clipboard cap, so the cap test needs no 16 MiB string.
#define WLX_RAYLIB_CLIPBOARD_MAX 16u
#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#include "wollix_raylib.h"
// The adapter keeps its timing macros to itself.
#if defined(WLX_RAYLIB_SCOPE_BEGIN) || defined(WLX_RAYLIB_SCOPE_END) || defined(WLX_RAYLIB_PERF_INC)
#error "the adapter header leaks its timing macros"
#endif
#include "tests.h"
#include "test_mock_backend.h"

#include <string.h>

// ============================================================================
// Raylib stand-in
// ============================================================================

enum {
    EV_KEY_DOWN, EV_KEY_UP, EV_KEY_REPEAT, EV_CHAR, EV_BUTTON_DOWN, EV_BUTTON_UP,
    EV_MOVE, EV_WHEEL, EV_CLOSE, EV_RESIZE, EV_FOCUS, EV_SCALE,
    EV_OTHER,   // a window event Wollix has no use for (an expose, a move)
    EV_PAD_DOWN, EV_PAD_UP, EV_STICK, EV_PAD_THERE,   // gamepad 0's; they do not end a blocking poll
    EV_NONE,    // delivered already
};

typedef struct {
    double at;      // seconds on the stand-in's clock
    int    kind;
    int    a;       // key, button, codepoint or flag
    float  x, y;
} RL_Event;

#define RL_KEYS    512
#define RL_BUTTONS 8
#define RL_EVENTS  96
#define RL_FRAME   (1.0 / 60.0)

static struct {
    double   clock;
    RL_Event events[RL_EVENTS];
    int      event_count, event_next;
    bool     key_down[RL_KEYS], key_prev[RL_KEYS], key_repeat[RL_KEYS];
    bool     button_down[RL_BUTTONS], button_prev[RL_BUTTONS];
    Vector2  mouse, mouse_prev, wheel;
    int      chars[16];
    int      char_count, char_read;
    int      keyq[16];        // Raylib's key queue: every key press, in order
    int      keyq_count, keyq_read;
    bool     should_close, resized, focused, high_dpi, event_waiting;
    float    dpi;
    float    frame_time;      // GetFrameTime's answer; fixed unless frame_time_live
    bool     frame_time_live; // GetFrameTime follows EndDrawing, as Raylib's does
    double   last_end;        // the clock at the previous EndDrawing
    int      polls, blocking_polls;
    bool     stuck;           // a blocking poll with nothing left to wake it
    double   longest_sleep;
    struct { bool there, down[32]; float x, y; } pads[2];       // the gamepads themselves
    struct { bool down[32], prev[32]; float x, y; } pads_read[2];   // as the last poll read them
    int      pad_calls;       // calls of any gamepad function
} rl;

static void rl_reset(void) {
    memset(&rl, 0, sizeof rl);
    rl.focused = true;
    rl.dpi = 1.0f;
    rl.frame_time = (float)RL_FRAME;
    memset(&g_wlx_raylib_frame, 0, sizeof g_wlx_raylib_frame);
}

static void rl_push(double at, int kind, int a, float x, float y) {
    if (rl.event_count >= RL_EVENTS) { fprintf(stderr, "RL_EVENTS too small\n"); exit(2); }
    // The script is written in time order; the poll delivers from the front.
    if (rl.event_count > 0 && at < rl.events[rl.event_count - 1].at) {
        fprintf(stderr, "stand-in events out of order\n"); exit(2);
    }
    rl.events[rl.event_count++] = (RL_Event){ at, kind, a, x, y };
}

static void rl_deliver(const RL_Event *e) {
    switch (e->kind) {
        case EV_KEY_DOWN:    rl.key_down[e->a] = true;
                             if (rl.keyq_count < 16) rl.keyq[rl.keyq_count++] = e->a;
                             break;
        case EV_KEY_UP:      rl.key_down[e->a] = false; break;
        case EV_KEY_REPEAT:  rl.key_repeat[e->a] = true; break;
        case EV_CHAR:        if (rl.char_count < 16) rl.chars[rl.char_count++] = e->a; break;
        case EV_BUTTON_DOWN: rl.button_down[e->a] = true; break;
        case EV_BUTTON_UP:   rl.button_down[e->a] = false; break;
        case EV_MOVE:        rl.mouse = (Vector2){ e->x, e->y }; break;
        case EV_WHEEL:       rl.wheel = (Vector2){ e->x, e->y }; break;   // Raylib keeps the last one
        case EV_CLOSE:       rl.should_close = true; break;
        case EV_RESIZE:      rl.resized = true; break;
        case EV_FOCUS:       rl.focused = e->a != 0; break;
        case EV_SCALE:       rl.dpi = e->x; break;
        case EV_PAD_DOWN:    rl.pads[0].down[e->a] = true; break;
        case EV_PAD_UP:      rl.pads[0].down[e->a] = false; break;
        case EV_STICK:       rl.pads[0].x = e->x; rl.pads[0].y = e->y; break;
        case EV_PAD_THERE:   rl.pads[0].there = e->a != 0; break;
        default: break;
    }
}

// Gamepads as Raylib reads them: at the start of a poll, before it waits for
// the window's events. What a gamepad does during that wait shows only in the
// next poll.
static void rl_read_pads(void) {
    for (int i = rl.event_next; i < rl.event_count && rl.events[i].at <= rl.clock; i++) {
        if (rl.events[i].kind < EV_PAD_DOWN) continue;
        rl_deliver(&rl.events[i]);
        rl.events[i].kind = EV_NONE;
    }
    for (int g = 0; g < 2; g++) {
        memcpy(rl.pads_read[g].prev, rl.pads_read[g].down, sizeof rl.pads_read[g].prev);
        memcpy(rl.pads_read[g].down, rl.pads[g].down, sizeof rl.pads_read[g].down);
        rl.pads_read[g].x = rl.pads[g].x;
        rl.pads_read[g].y = rl.pads[g].y;
    }
}

// What the real poll does first: everything the previous poll brought goes.
void PollInputEvents(void) {
    rl.polls++;
    if (rl.clock > 600.0) { fprintf(stderr, "a wait that nothing ends\n"); exit(2); }
    memcpy(rl.key_prev, rl.key_down, sizeof rl.key_prev);
    memset(rl.key_repeat, 0, sizeof rl.key_repeat);
    memcpy(rl.button_prev, rl.button_down, sizeof rl.button_prev);
    rl.mouse_prev = rl.mouse;
    rl.wheel = (Vector2){ 0.0f, 0.0f };
    rl.char_count = rl.char_read = 0;
    rl.keyq_count = rl.keyq_read = 0;
    rl.resized = false;
    rl.should_close = false;
    rl_read_pads();

    if (rl.event_waiting) {
        rl.blocking_polls++;
        int wakes = rl.event_next;
        while (wakes < rl.event_count && rl.events[wakes].kind >= EV_PAD_DOWN) wakes++;
        if (wakes >= rl.event_count) { rl.stuck = true; return; }
        if (rl.events[wakes].at > rl.clock) rl.clock = rl.events[wakes].at;
    }
    while (rl.event_next < rl.event_count && rl.events[rl.event_next].at <= rl.clock) {
        rl_deliver(&rl.events[rl.event_next++]);
    }
}

static bool rl_key_ok(int key) { return key > 0 && key < RL_KEYS; }
static bool rl_button_ok(int b) { return b >= 0 && b < RL_BUTTONS; }

bool IsKeyDown(int key)          { return rl_key_ok(key) && rl.key_down[key]; }
bool IsKeyPressed(int key)       { return rl_key_ok(key) && rl.key_down[key] && !rl.key_prev[key]; }
bool IsKeyReleased(int key)      { return rl_key_ok(key) && !rl.key_down[key] && rl.key_prev[key]; }
bool IsKeyPressedRepeat(int key) { return rl_key_ok(key) && rl.key_repeat[key]; }
int  GetCharPressed(void)        { return rl.char_read < rl.char_count ? rl.chars[rl.char_read++] : 0; }
int  GetKeyPressed(void)         { return rl.keyq_read < rl.keyq_count ? rl.keyq[rl.keyq_read++] : 0; }

bool IsMouseButtonDown(int b)     { return rl_button_ok(b) && rl.button_down[b]; }
bool IsMouseButtonPressed(int b)  { return rl_button_ok(b) && rl.button_down[b] && !rl.button_prev[b]; }
bool IsMouseButtonReleased(int b) { return rl_button_ok(b) && !rl.button_down[b] && rl.button_prev[b]; }
Vector2 GetMousePosition(void)    { return rl.mouse; }
Vector2 GetMouseDelta(void) {
    return (Vector2){ rl.mouse.x - rl.mouse_prev.x, rl.mouse.y - rl.mouse_prev.y };
}
Vector2 GetMouseWheelMoveV(void)  { return rl.wheel; }

// Raylib answers for a gamepad that is connected, whatever window is in front.
bool IsGamepadAvailable(int g) {
    rl.pad_calls++;
    return g >= 0 && g < 2 && rl.pads[g].there;
}
bool IsGamepadButtonDown(int g, int button) {
    return IsGamepadAvailable(g) && button >= 0 && button < 32 && rl.pads_read[g].down[button];
}
bool IsGamepadButtonPressed(int g, int button) {
    return IsGamepadButtonDown(g, button) && !rl.pads_read[g].prev[button];
}
float GetGamepadAxisMovement(int g, int axis) {
    if (!IsGamepadAvailable(g)) return 0.0f;
    return axis == GAMEPAD_AXIS_LEFT_X ? rl.pads_read[g].x : axis == GAMEPAD_AXIS_LEFT_Y ? rl.pads_read[g].y : 0.0f;
}

// EndDrawing: the frame's work and its pacing, Raylib's frame time, then
// Raylib's own poll. Raylib measures its frame time here, from one
// EndDrawing to the next, so a wait made after EndDrawing reaches it only at
// the following one.
static void rl_end_drawing(void) {
    rl.clock += RL_FRAME;
    if (rl.frame_time_live) {
        if (rl.last_end > 0.0) rl.frame_time = (float)(rl.clock - rl.last_end);
        rl.last_end = rl.clock;
    }
    PollInputEvents();
}

bool WindowShouldClose(void)           { return rl.should_close; }
bool IsWindowResized(void)             { return rl.resized; }
bool IsWindowFocused(void)             { return rl.focused; }
bool IsWindowState(unsigned int flag)  { return flag == FLAG_WINDOW_HIGHDPI && rl.high_dpi; }
Vector2 GetWindowScaleDPI(void)        { return (Vector2){ rl.dpi, rl.dpi }; }

double GetTime(void)             { return rl.clock; }
float  GetFrameTime(void)        { return rl.frame_time; }
void   EnableEventWaiting(void)  { rl.event_waiting = true; }
void   DisableEventWaiting(void) { rl.event_waiting = false; }
void   WaitTime(double seconds) {
    if (seconds > rl.longest_sleep) rl.longest_sleep = seconds;
    rl.clock += seconds;
}

// ----------------------------------------------------------------------------
// Text: what the adapter's text path calls. The glyph search counts its
// calls, and the two draw calls record what they were asked to draw.
// ----------------------------------------------------------------------------

#define RT_QUADS 64

typedef struct {
    Rectangle    src, dst;
    Color        tint;
    unsigned int texture;
} RT_Quad;

static struct {
    Font    default_font;
    RT_Quad quads[RT_QUADS];
    int     quad_count;
    int     lookups;            // GetGlyphIndex calls
    int     draw_text_ex;       // DrawTextEx calls
    char    draw_text_ex_text[64];
    Vector2 draw_text_ex_at;
    int     measure_text_ex;    // MeasureTextEx calls: measurement-cache misses
} rt;

Font GetFontDefault(void) { return rt.default_font; }

// Raylib's search: the first glyph of that codepoint, else its '?', else 0.
int GetGlyphIndex(Font font, int codepoint) {
    int index = 0, fallback = 0;
    rt.lookups++;
    if (font.baseSize <= 0 || font.glyphCount <= 0 || font.recs == NULL || font.glyphs == NULL) return 0;
    for (int i = 0; i < font.glyphCount; i++) {
        if (font.glyphs[i].value == 63) fallback = i;
        if (font.glyphs[i].value == codepoint) { index = i; break; }
    }
    if (index == 0 && font.glyphs[0].value != codepoint) index = fallback;
    return index;
}

// Raylib's decoder: '?' and one byte for a sequence it cannot read.
int GetCodepointNext(const char *text, int *codepointSize) {
    const unsigned char *p = (const unsigned char *)text;
    *codepointSize = 1;
    if ((p[0] & 0xf8) == 0xf0) {
        if ((p[1] & 0xc0) != 0x80 || (p[2] & 0xc0) != 0x80 || (p[3] & 0xc0) != 0x80) return 0x3f;
        *codepointSize = 4;
        return ((p[0] & 0x07) << 18) | ((p[1] & 0x3f) << 12) | ((p[2] & 0x3f) << 6) | (p[3] & 0x3f);
    }
    if ((p[0] & 0xf0) == 0xe0) {
        if ((p[1] & 0xc0) != 0x80 || (p[2] & 0xc0) != 0x80) return 0x3f;
        *codepointSize = 3;
        return ((p[0] & 0x0f) << 12) | ((p[1] & 0x3f) << 6) | (p[2] & 0x3f);
    }
    if ((p[0] & 0xe0) == 0xc0) {
        if ((p[1] & 0xc0) != 0x80) return 0x3f;
        *codepointSize = 2;
        return ((p[0] & 0x1f) << 6) | (p[1] & 0x3f);
    }
    return (p[0] & 0x80) == 0 ? p[0] : 0x3f;
}

// A width that tells strings apart by length and last byte; the cache tests
// count the calls.
Vector2 MeasureTextEx(Font font, const char *text, float fontSize, float spacing) {
    (void)font; (void)spacing;
    rt.measure_text_ex++;
    size_t n = text != NULL ? strlen(text) : 0;
    float last = n > 0 ? (float)(unsigned char)text[n - 1] / 256.0f : 0.0f;
    return (Vector2){ (float)n * fontSize * 0.5f + last, fontSize };
}

void DrawTextEx(Font font, const char *text, Vector2 position, float fontSize, float spacing, Color tint) {
    (void)font; (void)fontSize; (void)spacing; (void)tint;
    rt.draw_text_ex++;
    rt.draw_text_ex_at = position;
    snprintf(rt.draw_text_ex_text, sizeof rt.draw_text_ex_text, "%s", text != NULL ? text : "");
}

void DrawTexturePro(Texture2D texture, Rectangle source, Rectangle dest, Vector2 origin, float rotation, Color tint) {
    (void)origin; (void)rotation;
    if (rt.quad_count < RT_QUADS) rt.quads[rt.quad_count] = (RT_Quad){ source, dest, tint, texture.id };
    rt.quad_count++;
}

// A font whose numbers place by hand: base size 10, padding 1, texture 7.
// Glyph k is codepoint cps[k], with atlas rect {10k, 0, 4+k, 8}, offset
// (k, 2) and advance 6+k.
#define RT_GLYPHS 8

typedef struct {
    Font      font;
    GlyphInfo glyphs[RT_GLYPHS];
    Rectangle recs[RT_GLYPHS];
} RT_Font;

static void rt_font_set(RT_Font *f, const int *cps, int count) {
    memset(f->glyphs, 0, sizeof f->glyphs);
    for (int k = 0; k < count; k++) {
        f->glyphs[k] = (GlyphInfo){ .value = cps[k], .offsetX = k, .offsetY = 2, .advanceX = 6 + k };
        f->recs[k] = (Rectangle){ 10.0f * (float)k, 0.0f, 4.0f + (float)k, 8.0f };
    }
    f->font = (Font){ .baseSize = 10, .glyphCount = count, .glyphPadding = 1,
                      .texture = { .id = 7, .width = 256, .height = 16 },
                      .recs = f->recs, .glyphs = f->glyphs };
}

// Loading: a font of eight letters, their widths in thousandths of the size. As
// Raylib's, a load cuts each width down to a whole pixel.
static const int rf_widths[RT_GLYPHS] = { 250, 333, 455, 500, 523, 601, 722, 999 };

static struct {
    RT_Font fonts[2];
    int     loads, unloads;
    int     filter;             // the last SetTextureFilter
    unsigned int filtered;      // ... and its texture
} rf;

static Font rf_load(const char *fileName, int fontSize, const int *codepoints, int codepointCount) {
    (void)fileName; (void)codepoints; (void)codepointCount;
    RT_Font *f = &rf.fonts[rf.loads++ % 2];
    rt_font_set(f, (int[]){ 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h' }, RT_GLYPHS);
    for (int k = 0; k < RT_GLYPHS; k++) f->glyphs[k].advanceX = rf_widths[k] * fontSize / 1000;
    f->font.baseSize = fontSize;
    f->font.texture.id = (unsigned int)(100 + rf.loads);
    return f->font;
}

void UnloadFont(Font font) { (void)font; rf.unloads++; }

void SetTextureFilter(Texture2D texture, int filter) { rf.filtered = texture.id; rf.filter = filter; }

// By name, not by definition: Raylib 5.5 and 5.6 declare LoadFontEx differently.
#define LoadFontEx rf_load
#include "fixtures/example_raylib_font.h"
#undef LoadFontEx

static void rt_reset(void) {
    memset(&rt, 0, sizeof rt);
    wlx_raylib_text_cache_clear();
}

static WLX_Text_Style rt_style(RT_Font *f) {
    return (WLX_Text_Style){ .font = wlx_font_from_raylib(&f->font), .font_size = 20,
                             .color = { 10, 20, 30, 255 }, .spacing = 3 };
}

// Draws at size 20 (scale 2) with 3 px of spacing.
static void rt_draw_at(RT_Font *f, const char *text, float x, float y) {
    wlx_raylib_draw_text_slice(text, strlen(text), x, y, rt_style(f), NULL);
}

static void rt_draw(RT_Font *f, const char *text) {
    rt_draw_at(f, text, 100.0f, 50.0f);
}

// The atlas rect a quad was cut from names its glyph: src.x is 10k - 1.
static int rt_quad_glyph(int quad) {
    return (int)((rt.quads[quad].src.x + 1.0f) / 10.0f + 0.5f);
}

// ============================================================================
// The application: one loop iteration the way a Raylib program runs it
// ============================================================================

#define RA_FRAMES 512

typedef struct {
    bool   call_helper;
    float  request;          // > 0: every frame asks for one this far ahead, like a caret
    int    own_key;          // a key the application reads with IsKeyPressed itself

    int    frames;
    double frame_clock[RA_FRAMES];
    float  frame_dt[RA_FRAMES];
    char   text[256];
    size_t text_len;
    double text_clock;       // when the first typed text reached a frame
    int    presses[WLX_KEY_COUNT];
    int    repeats, clicks, right_clicks, middle_clicks, own_key_presses, resizes;
    float  wheel;
    bool   closed;
    int    helper_polls;     // polls made inside the helper
} RA_App;

static void ra_loop_once(WLX_Context *ctx, RA_App *app) {
    // The loop top, where a Raylib application looks for itself. A close
    // request ends the loop there, as while (!WindowShouldClose()) does.
    if (WindowShouldClose()) { app->closed = true; return; }
    if (IsWindowResized()) app->resizes++;
    if (app->own_key != 0 && IsKeyPressed(app->own_key)) app->own_key_presses++;

    wlx_begin(ctx, (WLX_Rect){ 0, 0, 400, 300 }, wlx_process_raylib_input);
    if (app->frames < RA_FRAMES) {
        app->frame_clock[app->frames] = rl.clock;
        app->frame_dt[app->frames] = wlx_frame_time(ctx);
    }
    app->frames++;

    size_t n = strlen(ctx->input.text_input);
    if (n > 0 && app->text_len + n < sizeof app->text) {
        if (app->text_len == 0) app->text_clock = rl.clock;
        memcpy(app->text + app->text_len, ctx->input.text_input, n);
        app->text_len += n;
    }
    for (int k = 1; k < WLX_KEY_COUNT; k++) {
        if (ctx->input.keys_pressed[k]) app->presses[k]++;
        if (ctx->input.keys_repeated[k]) app->repeats++;
    }
    if (ctx->input.mouse_clicked) app->clicks++;
    if (ctx->input.mouse_right_clicked) app->right_clicks++;
    if (ctx->input.mouse_middle_clicked) app->middle_clicks++;
    app->wheel += ctx->input.wheel_delta;

    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(40)), .padding = 0);
    wlx_label(ctx, "idle", .height = 40);
    wlx_layout_end(ctx);
    wlx_end(ctx);
    if (app->request > 0.0f) wlx_request_frame_after(ctx, app->request);

    rl_end_drawing();

    if (app->call_helper) {
        int before = rl.polls;
        wlx_raylib_wait_frame(ctx);
        app->helper_polls += rl.polls - before;
    }
}

// Runs the loop until the clock reaches `until`, the window closes or the
// frame budget runs out. A script ends with an event at `until`, so a
// blocking wait has something to wake it.
static void ra_run(WLX_Context *ctx, RA_App *app, double until, int max_frames) {
    while (rl.clock < until && !app->closed && app->frames < max_frames) ra_loop_once(ctx, app);
}

static void ra_ctx_init(WLX_Context *ctx) {
    test_ctx_init(ctx, 400, 300);
    ctx->backend.get_frame_time = wlx_raylib_get_frame_time;
}

// A frame began within two frame times after `at`.
static bool ra_frame_soon_after(const RA_App *app, double at) {
    for (int i = 0; i < app->frames && i < RA_FRAMES; i++) {
        if (app->frame_clock[i] >= at && app->frame_clock[i] <= at + 2.0 * RL_FRAME + 1e-9) return true;
    }
    return false;
}

// ============================================================================
// Tests
// ============================================================================

// An untouched UI stops producing frames: the helper blocks in one poll
// under event waiting, returns when an event ends that, and leaves event
// waiting switched off for EndDrawing's own poll.
TEST(raylib_wait_blocks_until_an_event) {
    WLX_Context ctx;
    RA_App app = { .call_helper = true };
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(5.0, EV_OTHER, 0, 0, 0);

    ra_run(&ctx, &app, 5.0, 50);

    ASSERT_TRUE(app.frames <= 3);            // the first frame and its confirmation
    ASSERT_EQ_INT(1, rl.blocking_polls);
    ASSERT_EQ_INT(1, app.helper_polls);
    ASSERT_TRUE(!rl.stuck);
    ASSERT_TRUE(!rl.event_waiting);
    ASSERT_TRUE(rl.clock >= 5.0);
    wlx_context_destroy(&ctx);
}

// Typed text with no key edge beside it (committed input-method text, a key
// Wollix does not map) arrives whole and in order through a timed wait: two
// characters in one poll, one in the next slice, a multi-byte one, and a
// burst that fills Raylib's queue.
TEST(raylib_wait_keeps_typed_text) {
    WLX_Context ctx;
    RA_App app = { .call_helper = true, .request = 0.5f };
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(1.000, EV_CHAR, 'a', 0, 0);
    rl_push(1.000, EV_CHAR, 'b', 0, 0);   // the same poll as 'a', whatever the slice
    rl_push(1.030, EV_CHAR, 'c', 0, 0);
    rl_push(2.000, EV_CHAR, 0x4E2D, 0, 0);
    for (int i = 0; i < 16; i++) rl_push(3.0, EV_CHAR, 'A' + i, 0, 0);
    rl_push(4.0, EV_OTHER, 0, 0, 0);

    ra_run(&ctx, &app, 4.0, RA_FRAMES);

    app.text[app.text_len] = '\0';
    ASSERT_EQ_STR("abc\xE4\xB8\xAD" "ABCDEFGHIJKLMNOP", app.text);
    // The first character reached a frame within one slice of being typed.
    ASSERT_TRUE(app.text_clock >= 1.0 && app.text_clock <= 1.0 + WLX_RAYLIB_WAIT_SLICE + 1e-9);
    ASSERT_EQ_INT(0, rl.blocking_polls);
    wlx_context_destroy(&ctx);
}

// Edges survive a timed wait: a mapped key, a key only the application
// reads, a mouse click, key repeats and wheel notches. Each would be erased
// by the poll after the one that brought it.
TEST(raylib_wait_keeps_edges) {
    WLX_Context ctx;
    RA_App app = { .call_helper = true, .request = 0.5f, .own_key = KEY_GRAVE };
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(1.00, EV_KEY_DOWN, KEY_A, 0, 0);
    rl_push(1.05, EV_KEY_UP, KEY_A, 0, 0);
    rl_push(1.50, EV_KEY_DOWN, KEY_GRAVE, 0, 0);
    rl_push(1.55, EV_KEY_UP, KEY_GRAVE, 0, 0);
    rl_push(2.00, EV_BUTTON_DOWN, MOUSE_BUTTON_LEFT, 0, 0);
    rl_push(2.05, EV_BUTTON_UP, MOUSE_BUTTON_LEFT, 0, 0);
    rl_push(2.50, EV_KEY_DOWN, KEY_X, 0, 0);
    rl_push(3.00, EV_KEY_REPEAT, KEY_X, 0, 0);
    rl_push(3.05, EV_KEY_REPEAT, KEY_X, 0, 0);
    rl_push(3.10, EV_KEY_REPEAT, KEY_X, 0, 0);
    rl_push(3.15, EV_KEY_UP, KEY_X, 0, 0);
    rl_push(3.50, EV_WHEEL, 0, 0, -1.0f);
    rl_push(3.55, EV_WHEEL, 0, 0, -1.0f);
    rl_push(3.60, EV_WHEEL, 0, 0, -1.0f);
    rl_push(4.00, EV_OTHER, 0, 0, 0);

    ra_run(&ctx, &app, 4.0, RA_FRAMES);

    ASSERT_EQ_INT(1, app.presses[WLX_KEY_A]);
    ASSERT_EQ_INT(1, app.presses[WLX_KEY_X]);
    ASSERT_EQ_INT(1, app.own_key_presses);
    ASSERT_EQ_INT(1, app.clicks);
    ASSERT_EQ_INT(3, app.repeats);
    ASSERT_EQ_F(-3.0f, app.wheel, 0.0f);
    wlx_context_destroy(&ctx);
}

// A resize flag and a close request live for one poll. The application
// still finds them at the top of its loop, after a timed wait and after a
// blocking one.
TEST(raylib_wait_keeps_resize_and_close) {
    WLX_Context ctx;
    RA_App timed = { .call_helper = true, .request = 0.5f };
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(1.0, EV_RESIZE, 0, 0, 0);
    rl_push(2.0, EV_CLOSE, 0, 0, 0);
    ra_run(&ctx, &timed, 10.0, RA_FRAMES);
    ASSERT_EQ_INT(1, timed.resizes);
    ASSERT_TRUE(timed.closed);
    ASSERT_TRUE(rl.clock < 2.0 + 2.0 * RL_FRAME);
    wlx_context_destroy(&ctx);

    RA_App blocking = { .call_helper = true };
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(1.0, EV_RESIZE, 0, 0, 0);
    rl_push(2.0, EV_CLOSE, 0, 0, 0);
    ra_run(&ctx, &blocking, 10.0, RA_FRAMES);
    ASSERT_EQ_INT(1, blocking.resizes);
    ASSERT_TRUE(blocking.closed);
    ASSERT_TRUE(!rl.stuck);
    wlx_context_destroy(&ctx);
}

// A focus change and a content-scale change end a timed wait, long before
// its delay runs out.
TEST(raylib_wait_ends_on_focus_and_scale) {
    WLX_Context ctx;
    RA_App app = { .call_helper = true, .request = 10.0f };
    rl_reset();
    rl.high_dpi = true;
    ra_ctx_init(&ctx);
    rl_push(1.0, EV_FOCUS, 0, 0, 0);
    rl_push(2.0, EV_SCALE, 0, 2.0f, 0);
    rl_push(3.0, EV_MOVE, 0, 40.0f, 50.0f);
    rl_push(4.0, EV_CLOSE, 0, 0, 0);

    ra_run(&ctx, &app, 10.0, RA_FRAMES);

    ASSERT_TRUE(ra_frame_soon_after(&app, 1.0));
    ASSERT_TRUE(ra_frame_soon_after(&app, 2.0));
    ASSERT_TRUE(ra_frame_soon_after(&app, 3.0));
    ASSERT_TRUE(app.closed);
    ASSERT_TRUE(app.frames < 30);            // it rested between them
    wlx_context_destroy(&ctx);
}

// With a frame scheduled and nothing arriving, the helper returns once the
// delay has passed: not before it, and no later than one slice after. It
// sleeps in slices of at most WLX_RAYLIB_WAIT_SLICE and never blocks.
TEST(raylib_wait_returns_when_the_delay_passes) {
    WLX_Context ctx;
    RA_App app = { .call_helper = true, .request = 0.25f };
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(3.0, EV_CLOSE, 0, 0, 0);

    ra_run(&ctx, &app, 10.0, RA_FRAMES);

    ASSERT_TRUE(app.frames >= 8 && app.frames <= 16);
    for (int i = 3; i < app.frames - 1; i++) {
        double gap = app.frame_clock[i] - app.frame_clock[i - 1];
        ASSERT_TRUE(gap >= 0.25 + RL_FRAME - 1e-9);
        ASSERT_TRUE(gap <= 0.25 + RL_FRAME + WLX_RAYLIB_WAIT_SLICE + 1e-9);
    }
    ASSERT_TRUE(rl.longest_sleep <= WLX_RAYLIB_WAIT_SLICE + 1e-9);
    ASSERT_EQ_INT(0, rl.blocking_polls);
    wlx_context_destroy(&ctx);
}

// Input that EndDrawing's own poll brought belongs to the next frame: the
// helper returns without a poll of its own, even with nothing scheduled.
TEST(raylib_wait_leaves_the_frame_poll_alone) {
    WLX_Context ctx;
    RA_App app = { .call_helper = true };
    rl_reset();
    ra_ctx_init(&ctx);
    // Frame 2 begins at one frame time and ends with nothing scheduled; its
    // EndDrawing poll, at two frame times, delivers this character.
    rl_push(1.5 * RL_FRAME, EV_CHAR, 'q', 0, 0);
    rl_push(1.0, EV_OTHER, 0, 0, 0);

    ra_run(&ctx, &app, 1.0, 50);

    app.text[app.text_len] = '\0';
    ASSERT_EQ_STR("q", app.text);
    ASSERT_TRUE(app.text_clock <= 2.0 * RL_FRAME + 1e-9);
    ASSERT_EQ_INT(1, app.helper_polls);      // only the block that followed
    ASSERT_TRUE(!rl.stuck);
    wlx_context_destroy(&ctx);
}

// In a loop that calls the helper the frame time is real time, the wait
// included, whatever GetFrameTime says: the stand-in's never moves from a
// sixtieth of a second. The sum of the frame times is the run's length.
TEST(raylib_frame_time_covers_the_wait) {
    WLX_Context ctx;
    RA_App app = { .call_helper = true, .request = 0.3f };
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(1.0, EV_KEY_DOWN, KEY_A, 0, 0);
    rl_push(1.2, EV_KEY_UP, KEY_A, 0, 0);
    rl_push(2.0, EV_OTHER, 0, 0, 0);
    ra_run(&ctx, &app, 2.0, RA_FRAMES);
    app.request = 0.0f;                      // from here it blocks
    rl_push(5.0, EV_MOVE, 0, 10.0f, 10.0f);
    rl_push(9.0, EV_CLOSE, 0, 0, 0);
    ra_run(&ctx, &app, 10.0, RA_FRAMES);

    ASSERT_TRUE(app.closed);
    ASSERT_TRUE(app.frames > 8 && app.frames < RA_FRAMES);
    double sum = 0.0;
    float longest = 0.0f;
    for (int i = 2; i < app.frames; i++) {
        ASSERT_EQ_F((float)(app.frame_clock[i] - app.frame_clock[i - 1]), app.frame_dt[i], 1e-4f);
        sum += (double)app.frame_dt[i];
        if (app.frame_dt[i] > longest) longest = app.frame_dt[i];
    }
    ASSERT_EQ_F((float)(app.frame_clock[app.frames - 1] - app.frame_clock[1]), (float)sum, 1e-3f);
    ASSERT_TRUE(longest > 2.5f);             // the blocks of about three and four seconds
    wlx_context_destroy(&ctx);
}

// Every kind of edge ends a timed wait at once: a button's release as well
// as its press, every mouse button, not only the left, and keys from 256
// up (Enter, Backspace, the arrows, the function keys), each of which a
// later poll would erase. With ten seconds scheduled, only the watch can
// end the wait early.
TEST(raylib_wait_ends_on_every_edge) {
    WLX_Context ctx;
    RA_App app = { .call_helper = true, .request = 10.0f };
    rl_reset();
    ra_ctx_init(&ctx);
    static const double at[] = { 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0, 4.5,
                                 5.0, 5.5, 6.0, 6.5, 7.0, 7.5, 8.0, 8.5 };
    rl_push(at[0],  EV_BUTTON_DOWN, MOUSE_BUTTON_LEFT, 0, 0);
    rl_push(at[1],  EV_BUTTON_UP,   MOUSE_BUTTON_LEFT, 0, 0);
    rl_push(at[2],  EV_BUTTON_DOWN, MOUSE_BUTTON_RIGHT, 0, 0);
    rl_push(at[3],  EV_BUTTON_UP,   MOUSE_BUTTON_RIGHT, 0, 0);
    rl_push(at[4],  EV_BUTTON_DOWN, MOUSE_BUTTON_MIDDLE, 0, 0);
    rl_push(at[5],  EV_BUTTON_UP,   MOUSE_BUTTON_MIDDLE, 0, 0);
    rl_push(at[6],  EV_BUTTON_DOWN, MOUSE_BUTTON_SIDE, 0, 0);
    rl_push(at[7],  EV_BUTTON_UP,   MOUSE_BUTTON_SIDE, 0, 0);
    rl_push(at[8],  EV_KEY_DOWN, KEY_ENTER, 0, 0);
    rl_push(at[9],  EV_KEY_UP,   KEY_ENTER, 0, 0);
    rl_push(at[10], EV_KEY_DOWN, KEY_BACKSPACE, 0, 0);
    rl_push(at[11], EV_KEY_UP,   KEY_BACKSPACE, 0, 0);
    rl_push(at[12], EV_KEY_DOWN, KEY_RIGHT, 0, 0);
    rl_push(at[13], EV_KEY_UP,   KEY_RIGHT, 0, 0);
    rl_push(at[14], EV_KEY_DOWN, KEY_F1, 0, 0);
    rl_push(at[15], EV_KEY_UP,   KEY_F1, 0, 0);
    rl_push(9.0, EV_CLOSE, 0, 0, 0);

    ra_run(&ctx, &app, 20.0, RA_FRAMES);

    for (size_t i = 0; i < sizeof at / sizeof at[0]; i++) ASSERT_TRUE(ra_frame_soon_after(&app, at[i]));
    ASSERT_EQ_INT(1, app.clicks);
    ASSERT_EQ_INT(1, app.right_clicks);
    ASSERT_EQ_INT(1, app.middle_clicks);
    ASSERT_EQ_INT(1, app.presses[WLX_KEY_ENTER]);
    ASSERT_EQ_INT(1, app.presses[WLX_KEY_BACKSPACE]);
    ASSERT_EQ_INT(1, app.presses[WLX_KEY_RIGHT]);
    ASSERT_EQ_INT(1, app.presses[WLX_KEY_F1]);
    ASSERT_TRUE(app.closed);
    ASSERT_TRUE(app.frames < 80);            // it rested between them
    wlx_context_destroy(&ctx);
}

// The watch covers the far ends of what it watches as well: a wheel step
// that is horizontal only, the last mouse button (BACK) and the last key
// (KB_MENU), and a function key past F1. Each ends a ten-second wait at
// once; a watch narrowed to the vertical wheel, the first buttons or the
// keys up to F1 would sleep through them.
TEST(raylib_wait_ends_on_the_watch_edges) {
    WLX_Context ctx;
    RA_App app = { .call_helper = true, .request = 10.0f };
    rl_reset();
    ra_ctx_init(&ctx);
    static const double at[] = { 1.0, 1.5, 2.0, 2.5, 3.0, 3.5 };
    rl_push(at[0], EV_WHEEL, 0, 1.0f, 0.0f);
    rl_push(at[1], EV_BUTTON_DOWN, MOUSE_BUTTON_BACK, 0, 0);
    rl_push(at[2], EV_BUTTON_UP,   MOUSE_BUTTON_BACK, 0, 0);
    rl_push(at[3], EV_KEY_DOWN, KEY_KB_MENU, 0, 0);
    rl_push(at[4], EV_KEY_UP,   KEY_KB_MENU, 0, 0);
    rl_push(at[5], EV_KEY_DOWN, KEY_F12, 0, 0);
    rl_push(5.0, EV_CLOSE, 0, 0, 0);

    ra_run(&ctx, &app, 20.0, RA_FRAMES);

    for (size_t i = 0; i < sizeof at / sizeof at[0]; i++) ASSERT_TRUE(ra_frame_soon_after(&app, at[i]));
    ASSERT_TRUE(app.closed);
    ASSERT_TRUE(app.frames < 40);            // it rested between them
    wlx_context_destroy(&ctx);
}

// A loop that calls the helper while idle and skips it while it animates
// (if (!animating) wlx_raylib_wait_frame(ctx);). Raylib's GetFrameTime
// takes a wait in at the EndDrawing after it, so a frame that fell back to
// it after the switch would report the rest a second time. From the first
// call on the frame time is the adapter's own, in every iteration: each
// frame's time is the time since the frame before, once.
TEST(raylib_frame_time_stays_real_when_the_helper_is_skipped) {
    WLX_Context ctx;
    RA_App app = { .call_helper = true };
    rl_reset();
    rl.frame_time_live = true;
    ra_ctx_init(&ctx);
    rl_push(3.0, EV_BUTTON_DOWN, MOUSE_BUTTON_LEFT, 0, 0);   // ends a rest of about 3 s
    ra_run(&ctx, &app, 3.0, 50);
    ASSERT_TRUE(rl.blocking_polls == 1);

    app.call_helper = false;                  // the click starts an animation
    ra_run(&ctx, &app, 3.5, RA_FRAMES);

    ASSERT_TRUE(app.frames > 20 && app.frames < RA_FRAMES);
    double sum = 0.0;
    for (int i = 1; i < app.frames; i++) {
        ASSERT_EQ_F((float)(app.frame_clock[i] - app.frame_clock[i - 1]), app.frame_dt[i], 1e-4f);
        sum += (double)app.frame_dt[i];
    }
    ASSERT_EQ_F((float)(app.frame_clock[app.frames - 1] - app.frame_clock[0]), (float)sum, 1e-3f);
    wlx_context_destroy(&ctx);
}

// A loop that never calls the helper gets GetFrameTime, exactly.
TEST(raylib_frame_time_is_raylibs_without_the_helper) {
    WLX_Context ctx;
    RA_App app = { .call_helper = false };
    rl_reset();
    rl.frame_time = 0.0421f;
    ra_ctx_init(&ctx);

    ra_run(&ctx, &app, 0.5, 20);

    ASSERT_EQ_INT(20, app.frames);
    for (int i = 0; i < app.frames; i++) ASSERT_EQ_F(0.0421f, app.frame_dt[i], 0.0f);
    ASSERT_EQ_INT(0, app.helper_polls);
    wlx_context_destroy(&ctx);
}

// ----------------------------------------------------------------------------
// Text draw: Raylib's DrawTextEx placement, one glyph lookup per codepoint
// ----------------------------------------------------------------------------

#define RT_ASSERT_RECT(r, ex, ey, ew, eh) do {                                 \
    ASSERT_EQ_F((r).x, (ex), 0.0f); ASSERT_EQ_F((r).y, (ey), 0.0f);            \
    ASSERT_EQ_F((r).width, (ew), 0.0f); ASSERT_EQ_F((r).height, (eh), 0.0f);   \
} while (0)

// Every quad where DrawTextEx and DrawTextCodepoint put it, worked out by
// hand: the padding widens the atlas rect by one on each side, the offset
// and the padding scale with the size, a space advances without a quad, and
// a glyph with no advance of its own advances by its atlas width.

// ============================================================================
// Key presses and the modifiers they were made with
// ============================================================================

// Each frame that reports F or G: the keys ("F", "G" or "FG") and the frame's
// modifiers, as "F2" (F with Ctrl), joined by spaces.
typedef struct {
    char   seen[256];
    int    frames;
} RK_Log;

static void rk_frame(WLX_Context *ctx, RK_Log *log, bool helper, float request) {
    wlx_begin(ctx, (WLX_Rect){ 0, 0, 400, 300 }, wlx_process_raylib_input);
    bool f = ctx->input.keys_pressed[WLX_KEY_F], g = ctx->input.keys_pressed[WLX_KEY_G];
    if (f || g) {
        char one[16];
        snprintf(one, sizeof one, "%s%s%s%u", log->seen[0] ? " " : "", f ? "F" : "", g ? "G" : "",
                 (unsigned)ctx->input.modifiers);
        strncat(log->seen, one, sizeof log->seen - strlen(log->seen) - 1);
    }
    log->frames++;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(40)), .padding = 0);
    wlx_label(ctx, "idle", .height = 40);
    wlx_layout_end(ctx);
    wlx_end(ctx);
    if (request > 0.0f) wlx_request_frame_after(ctx, request);
    rl_end_drawing();
    if (helper) wlx_raylib_wait_frame(ctx);
}

static void rk_run(WLX_Context *ctx, RK_Log *log, double until, bool helper, float request) {
    while (rl.clock < until && log->frames < 2000) rk_frame(ctx, log, helper, request);
}

static void rk_chord(double at, int key, bool ctrl_up_before) {
    if (!ctrl_up_before) rl_push(at, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0);
    rl_push(at, EV_KEY_DOWN, key, 0, 0);
    rl_push(at, EV_KEY_UP, key, 0, 0);
    rl_push(at, EV_KEY_UP, KEY_LEFT_CONTROL, 0, 0);
}

// Drawing every frame, events with one time land in one poll: the cases of a
// chord against the frame that reads it.
TEST(raylib_presses_keep_the_modifiers_they_were_made_with) {
    WLX_Context ctx;
    RK_Log log = {0};
    rl_reset();
    ra_ctx_init(&ctx);
    rk_chord(0.10, KEY_F, false);                       // Ctrl+F inside one poll
    rl_push(0.30, EV_KEY_DOWN, KEY_F, 0, 0);            // a tap inside one poll
    rl_push(0.30, EV_KEY_UP, KEY_F, 0, 0);
    rl_push(0.50, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0); // Ctrl held, then F down and
    rl_push(0.60, EV_KEY_DOWN, KEY_F, 0, 0);            // Ctrl up in one poll
    rl_push(0.60, EV_KEY_UP, KEY_LEFT_CONTROL, 0, 0);
    rl_push(0.70, EV_KEY_UP, KEY_F, 0, 0);
    rl_push(0.90, EV_KEY_DOWN, KEY_F, 0, 0);            // F, then Ctrl, in one poll
    rl_push(0.90, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0);
    rl_push(1.00, EV_KEY_UP, KEY_F, 0, 0);
    rl_push(1.00, EV_KEY_UP, KEY_LEFT_CONTROL, 0, 0);
    rl_push(1.20, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0); // a person's pace
    rl_push(1.30, EV_KEY_DOWN, KEY_F, 0, 0);
    rl_push(1.40, EV_KEY_UP, KEY_F, 0, 0);
    rl_push(1.50, EV_KEY_UP, KEY_LEFT_CONTROL, 0, 0);
    rl_push(1.70, EV_KEY_DOWN, KEY_F, 0, 0);            // F twice in one poll
    rl_push(1.70, EV_KEY_UP, KEY_F, 0, 0);
    rl_push(1.70, EV_KEY_DOWN, KEY_F, 0, 0);
    rl_push(1.70, EV_KEY_UP, KEY_F, 0, 0);
    rl_push(2.00, EV_OTHER, 0, 0, 0);
    rk_run(&ctx, &log, 2.0, false, 0.0f);
    ASSERT_EQ_STR(log.seen, "F2 F0 F2 F0 F2 F0 F0");
    wlx_context_destroy(&ctx);
}

// What Raylib cannot tell: its queue holds no releases, so a modifier let go
// within the poll that also holds a later press counts for that press. Ctrl+F
// and the G read with Ctrl type no text, so each has a frame of its own.
TEST(raylib_modifier_let_go_in_the_poll_of_a_later_press_counts) {
    WLX_Context ctx;
    RK_Log log = {0};
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(0.10, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0);   // Ctrl held from a frame before,
    rl_push(0.20, EV_KEY_UP, KEY_LEFT_CONTROL, 0, 0);     // let go, then F, in one poll
    rl_push(0.20, EV_KEY_DOWN, KEY_F, 0, 0);
    rl_push(0.25, EV_KEY_UP, KEY_F, 0, 0);
    rk_chord(0.40, KEY_F, false);                         // Ctrl+F, Ctrl up, G: one poll
    rl_push(0.40, EV_KEY_DOWN, KEY_G, 0, 0);
    rl_push(0.40, EV_KEY_UP, KEY_G, 0, 0);
    rl_push(0.60, EV_OTHER, 0, 0, 0);
    rk_run(&ctx, &log, 0.6, false, 0.0f);
    ASSERT_EQ_STR(log.seen, "F2 F2 G2");
    wlx_context_destroy(&ctx);
}

// The wait helper polls in slices; every poll empties Raylib's key queue, so
// the helper takes the presses each poll brings, and a press made with other
// modifiers than the one before waits for the next frame, which the helper
// does not hold up.
TEST(raylib_wait_keeps_presses_and_returns_for_a_carried_one) {
    WLX_Context ctx;
    RK_Log log = {0};
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(1.00, EV_KEY_DOWN, KEY_F, 0, 0);              // a tap inside one slice
    rl_push(1.00, EV_KEY_UP, KEY_F, 0, 0);
    rk_chord(2.00, KEY_F, false);                         // Ctrl+F inside one slice
    rl_push(3.00, EV_KEY_DOWN, KEY_F, 0, 0);              // F, then Ctrl and G: two batches,
    rl_push(3.00, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0);   // held past the run, so only the
    rl_push(3.00, EV_KEY_DOWN, KEY_G, 0, 0);              // carried G can end the wait
    rl_push(9.00, EV_KEY_UP, KEY_F, 0, 0);
    rl_push(9.00, EV_KEY_UP, KEY_G, 0, 0);
    rl_push(9.00, EV_KEY_UP, KEY_LEFT_CONTROL, 0, 0);
    rl_push(9.50, EV_OTHER, 0, 0, 0);
    rk_run(&ctx, &log, 4.0, true, 5.0f);                  // a five-second timed wait
    ASSERT_EQ_STR(log.seen, "F0 F2 F0 G2");
    ASSERT_TRUE(log.frames < 40);                         // waits, not a frame per tick
    wlx_context_destroy(&ctx);
}

// The helper itself does not wait while a press is carried, whatever the
// delay says. (In a loop, the frame that took the batch before it carried a
// press, so it asked for the next frame anyway.)
TEST(raylib_wait_returns_at_once_while_a_press_is_carried) {
    WLX_Context ctx;
    RK_Log log = {0};
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(0.50, EV_KEY_DOWN, KEY_F, 0, 0);              // F, then Ctrl and G, in one poll
    rl_push(0.50, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0);
    rl_push(0.50, EV_KEY_DOWN, KEY_G, 0, 0);
    rl_push(9.00, EV_OTHER, 0, 0, 0);
    rk_run(&ctx, &log, 0.4, false, 0.0f);                 // settled, at rest
    while (rl.clock < 0.5) { rl.clock += RL_FRAME; PollInputEvents(); }
    (void)wlx_raylib_take_queues();
    wlx_process_raylib_input(&ctx);                       // takes F; G is carried
    ASSERT_TRUE(ctx.input.keys_pressed[WLX_KEY_F]);
    ASSERT_EQ_INT(1, g_wlx_raylib_frame.keys.press_count);
    rl.clock += RL_FRAME;                                 // EndDrawing's poll: keys held,
    PollInputEvents();                                    // no edge, nothing queued
    wlx_request_frame_after(&ctx, 5.0f);
    double before = rl.clock;
    wlx_raylib_wait_frame(&ctx);
    ASSERT_TRUE(rl.clock - before < 0.1);                 // not the five seconds
    wlx_context_destroy(&ctx);
}

// Nor while text waits for its frame: Backspace, then a comma, in one poll.
// Backspace's frame takes no text, and the comma is due at once.
TEST(raylib_wait_returns_at_once_while_text_is_held_back) {
    WLX_Context ctx;
    RK_Log log = {0};
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(0.50, EV_KEY_DOWN, KEY_BACKSPACE, 0, 0);
    rl_push(0.50, EV_KEY_UP, KEY_BACKSPACE, 0, 0);
    rl_push(0.50, EV_KEY_DOWN, KEY_COMMA, 0, 0);
    rl_push(0.50, EV_CHAR, ',', 0, 0);
    rl_push(0.50, EV_KEY_UP, KEY_COMMA, 0, 0);
    rl_push(9.00, EV_OTHER, 0, 0, 0);
    rk_run(&ctx, &log, 0.4, false, 0.0f);                 // settled, at rest
    while (rl.clock < 0.5) { rl.clock += RL_FRAME; PollInputEvents(); }
    (void)wlx_raylib_take_queues();
    wlx_process_raylib_input(&ctx);
    ASSERT_TRUE(ctx.input.keys_pressed[WLX_KEY_BACKSPACE]);
    ASSERT_EQ_STR("", ctx.input.text_input);
    ASSERT_EQ_INT(0, g_wlx_raylib_frame.keys.press_count);
    ASSERT_EQ_INT(1, (int)g_wlx_raylib_frame.keys.text_len);
    rl.clock += RL_FRAME;                                 // EndDrawing's poll: nothing new
    PollInputEvents();
    wlx_request_frame_after(&ctx, 5.0f);
    double before = rl.clock;
    wlx_raylib_wait_frame(&ctx);
    ASSERT_TRUE(rl.clock - before < 0.1);                 // not the five seconds
    wlx_process_raylib_input(&ctx);
    ASSERT_FALSE(ctx.input.keys_pressed[WLX_KEY_BACKSPACE]);
    ASSERT_EQ_STR(",", ctx.input.text_input);
    wlx_context_destroy(&ctx);
}

// A press the queue has no room for is read from its polled edge on the
// frame that finds the queue full, as on SDL3: 64 presses over four polls
// fill the queue, and Z, still held in the fifth, is the 65th.
TEST(raylib_a_press_past_the_queue_is_read_from_its_edge) {
    WLX_Context ctx;
    rl_reset();
    ra_ctx_init(&ctx);
    static const int sixteen[16] = { KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H,
                                     KEY_I, KEY_J, KEY_K, KEY_L, KEY_M, KEY_N, KEY_O, KEY_P };
    for (int poll = 0; poll < 4; poll++)
        for (int i = 0; i < 16; i++) rl_push(0.10 + 0.01 * poll, EV_KEY_DOWN, sixteen[i], 0, 0);
    rl_push(0.14, EV_KEY_DOWN, KEY_Z, 0, 0);
    rl_push(9.00, EV_OTHER, 0, 0, 0);
    for (int poll = 0; poll < 5; poll++) {
        rl.clock = 0.10 + 0.01 * poll;          // a wait helper's slices, no frame
        PollInputEvents();
        (void)wlx_raylib_take_queues();
    }
    wlx_process_raylib_input(&ctx);
    ASSERT_TRUE(ctx.input.keys_pressed[WLX_KEY_Z]);
    ASSERT_TRUE(ctx.input.keys_pressed[WLX_KEY_A]);
    wlx_context_destroy(&ctx);
}

// Text typed over several polls before a frame waits for it up to what one
// frame's text holds (127 bytes), as on SDL3: 80 characters, 16 a poll.
TEST(raylib_text_over_several_polls_waits_up_to_a_frames_text) {
    WLX_Context ctx;
    rl_reset();
    ra_ctx_init(&ctx);
    for (int poll = 0; poll < 5; poll++)
        for (int i = 0; i < 16; i++) rl_push(0.10 + 0.01 * poll, EV_CHAR, 'x', 0, 0);
    rl_push(9.00, EV_OTHER, 0, 0, 0);
    for (int poll = 0; poll < 5; poll++) {
        rl.clock = 0.10 + 0.01 * poll;
        PollInputEvents();
        (void)wlx_raylib_take_queues();
    }
    wlx_process_raylib_input(&ctx);
    ASSERT_EQ_INT(80, (long)strlen(ctx.input.text_input));
    wlx_context_destroy(&ctx);
}

// A context bound again does not get the presses and text taken for the one
// before, and starts from the modifiers held.
TEST(raylib_rebind_forgets_taken_presses) {
    WLX_Context ctx;
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(0.0, EV_KEY_DOWN, KEY_F, 0, 0);
    rl_push(0.0, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0);
    rl_push(0.0, EV_KEY_DOWN, KEY_G, 0, 0);
    rl_push(0.0, EV_CHAR, 'f', 0, 0);
    PollInputEvents();
    (void)wlx_raylib_take_queues();
    ASSERT_EQ_INT(2, g_wlx_raylib_frame.keys.press_count);
    ASSERT_EQ_INT(1, (int)g_wlx_raylib_frame.keys.text_len);
    wlx_context_init_raylib(&ctx);
    ASSERT_EQ_INT(0, g_wlx_raylib_frame.keys.press_count);
    ASSERT_EQ_INT(0, (int)g_wlx_raylib_frame.keys.text_len);
    ASSERT_EQ_INT(WLX_MOD_CTRL, (int)g_wlx_raylib_frame.held_last);   // Ctrl is still down
    wlx_context_destroy(&ctx);
}

// The text typed after a press that waits waits with it. Here f typed, then
// Ctrl+G, then z in a later poll: Ctrl+G types no text, so its frame takes
// none, and the z has the frame after it.
TEST(raylib_text_typed_in_a_later_poll_waits_with_a_waiting_press) {
    WLX_Context ctx;
    RK_Log log = {0};
    rl_reset();
    ra_ctx_init(&ctx);
    rl_push(0.50, EV_KEY_DOWN, KEY_F, 0, 0);              // f typed, then Ctrl+G, in one poll
    rl_push(0.50, EV_CHAR, 'f', 0, 0);
    rl_push(0.50, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0);
    rl_push(0.50, EV_KEY_DOWN, KEY_G, 0, 0);
    rl_push(0.52, EV_CHAR, 'z', 0, 0);                    // the next poll: z
    rl_push(9.00, EV_OTHER, 0, 0, 0);
    rk_run(&ctx, &log, 0.4, false, 0.0f);                 // settled, at rest
    while (rl.clock < 0.5) { rl.clock += RL_FRAME; PollInputEvents(); }
    (void)wlx_raylib_take_queues();
    rl.clock = 0.53; PollInputEvents();                   // a wait slice later
    (void)wlx_raylib_take_queues();

    wlx_process_raylib_input(&ctx);
    ASSERT_TRUE(ctx.input.keys_pressed[WLX_KEY_F]);
    ASSERT_FALSE(ctx.input.keys_pressed[WLX_KEY_G]);
    ASSERT_EQ_INT(0, (int)ctx.input.modifiers);
    ASSERT_EQ_STR("f", ctx.input.text_input);
    wlx_process_raylib_input(&ctx);
    ASSERT_TRUE(ctx.input.keys_pressed[WLX_KEY_G]);
    ASSERT_EQ_INT(WLX_MOD_CTRL, (int)ctx.input.modifiers);
    ASSERT_EQ_STR("", ctx.input.text_input);
    wlx_process_raylib_input(&ctx);
    ASSERT_FALSE(ctx.input.keys_pressed[WLX_KEY_G]);
    ASSERT_EQ_STR("z", ctx.input.text_input);
    wlx_process_raylib_input(&ctx);
    ASSERT_EQ_STR("", ctx.input.text_input);
    ASSERT_EQ_INT(0, (int)g_wlx_raylib_frame.keys.text_len);
    wlx_context_destroy(&ctx);
}

// The frames one poll's presses make: each frame's keys among A, B, F, G and
// Left, its modifiers and its text, as "AB0:ab", joined by spaces, each frame
// followed by a poll that brings nothing new.
static void rk_poll_frames(WLX_Context *ctx, double at, char *out, size_t cap) {
    while (rl.clock < at) { rl.clock += RL_FRAME; PollInputEvents(); }
    (void)wlx_raylib_take_queues();
    out[0] = 0;
    for (int frame = 0; frame < 8; frame++) {
        wlx_process_raylib_input(ctx);
        static const struct { WLX_Key_Code k; const char *name; } keys[] = {
            { WLX_KEY_A, "A" }, { WLX_KEY_B, "B" }, { WLX_KEY_F, "F" }, { WLX_KEY_G, "G" },
            { WLX_KEY_LEFT, "Left" },
        };
        char one[64] = "";
        for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
            if (ctx->input.keys_pressed[keys[i].k]) strncat(one, keys[i].name, sizeof one - strlen(one) - 1);
        }
        if (one[0] == 0 && ctx->input.text_input[0] == 0) break;
        char entry[1 + sizeof one + 12 + sizeof ctx->input.text_input];
        snprintf(entry, sizeof entry, "%s%s%u:%s", out[0] ? " " : "", one,
                 (unsigned)ctx->input.modifiers, ctx->input.text_input);
        strncat(out, entry, cap - strlen(out) - 1);
        // A frame ends in a poll; at the same moment it brings nothing new.
        PollInputEvents();
        (void)wlx_raylib_take_queues();
    }
}

// Raylib's character queue does not interleave with its key queue, so a
// press's text is found by counting the keys ahead of it in the poll that type
// a character. A press that types no text has a frame of its own, with no
// text: the text typed before it has a frame first, the text after it the
// frame after it.
TEST(raylib_a_polls_text_is_cut_by_the_keys_that_typed_it) {
    WLX_Context ctx;
    char got[256];
    rl_reset();
    ra_ctx_init(&ctx);
    // a, then a comma (a key Wollix does not map, which types), Left, b.
    rl_push(0.10, EV_KEY_DOWN, KEY_A, 0, 0);
    rl_push(0.10, EV_CHAR, 'a', 0, 0);
    rl_push(0.10, EV_KEY_DOWN, KEY_COMMA, 0, 0);
    rl_push(0.10, EV_CHAR, ',', 0, 0);
    rl_push(0.10, EV_KEY_DOWN, KEY_LEFT, 0, 0);
    rl_push(0.10, EV_KEY_DOWN, KEY_B, 0, 0);
    rl_push(0.10, EV_CHAR, 'b', 0, 0);
    rl_push(0.20, EV_KEY_UP, KEY_A, 0, 0);
    rl_push(0.20, EV_KEY_UP, KEY_COMMA, 0, 0);
    rl_push(0.20, EV_KEY_UP, KEY_LEFT, 0, 0);
    rl_push(0.20, EV_KEY_UP, KEY_B, 0, 0);
    rk_poll_frames(&ctx, 0.10, got, sizeof got);
    ASSERT_EQ_STR(got, "A0:a, Left0: B0:b");
    rk_poll_frames(&ctx, 0.20, got, sizeof got);
    ASSERT_EQ_STR(got, "");

    // a, then F with a key held that stops its character (Cmd on Apple, the
    // left Alt elsewhere), Left, then g once it is let go: no character is
    // counted for F, so the g stays with the G. The G reads the key as held:
    // Raylib does not tell when it went up.
#ifdef __APPLE__
    int silencing = KEY_LEFT_SUPER;
    unsigned held = WLX_MOD_SUPER;
#else
    int silencing = KEY_LEFT_ALT;
    unsigned held = WLX_MOD_ALT;
#endif
    rl_push(0.30, EV_KEY_DOWN, KEY_A, 0, 0);
    rl_push(0.30, EV_CHAR, 'a', 0, 0);
    rl_push(0.30, EV_KEY_UP, KEY_A, 0, 0);
    rl_push(0.30, EV_KEY_DOWN, silencing, 0, 0);
    rl_push(0.30, EV_KEY_DOWN, KEY_F, 0, 0);
    rl_push(0.30, EV_KEY_UP, KEY_F, 0, 0);
    rl_push(0.30, EV_KEY_UP, silencing, 0, 0);
    rl_push(0.30, EV_KEY_DOWN, KEY_LEFT, 0, 0);
    rl_push(0.30, EV_KEY_UP, KEY_LEFT, 0, 0);
    rl_push(0.30, EV_KEY_DOWN, KEY_G, 0, 0);
    rl_push(0.30, EV_CHAR, 'g', 0, 0);
    rl_push(0.30, EV_KEY_UP, KEY_G, 0, 0);
    rk_poll_frames(&ctx, 0.30, got, sizeof got);
    char want[96];
#ifdef __APPLE__
    // With Cmd read as held the G is a command, which types no text, so its
    // g has the frame after it.
    snprintf(want, sizeof want, "A0:a F%u: Left%u: G%u: 0:g", held, held, held);
#else
    snprintf(want, sizeof want, "A0:a F%u: Left%u: G%u:g", held, held, held);
#endif
    ASSERT_EQ_STR(got, want);

    // AltGr (the right Alt) types: a, then AltGr+a typing "@", Left, b.
    rl_push(0.40, EV_KEY_DOWN, KEY_A, 0, 0);
    rl_push(0.40, EV_CHAR, 'a', 0, 0);
    rl_push(0.40, EV_KEY_UP, KEY_A, 0, 0);
    rl_push(0.40, EV_KEY_DOWN, KEY_RIGHT_ALT, 0, 0);
    rl_push(0.40, EV_KEY_DOWN, KEY_A, 0, 0);
    rl_push(0.40, EV_CHAR, '@', 0, 0);
    rl_push(0.40, EV_KEY_UP, KEY_A, 0, 0);
    rl_push(0.40, EV_KEY_UP, KEY_RIGHT_ALT, 0, 0);
    rl_push(0.40, EV_KEY_DOWN, KEY_LEFT, 0, 0);
    rl_push(0.40, EV_KEY_UP, KEY_LEFT, 0, 0);
    rl_push(0.40, EV_KEY_DOWN, KEY_B, 0, 0);
    rl_push(0.40, EV_CHAR, 'b', 0, 0);
    rl_push(0.40, EV_KEY_UP, KEY_B, 0, 0);
    rk_poll_frames(&ctx, 0.40, got, sizeof got);
    ASSERT_EQ_STR(got, "A0:a A4:@ Left4: B4:b");

    // The stated limit: a character no key press in the poll typed (here an
    // auto-repeat tick of a held a) is counted with nothing, so it goes with
    // the poll's last frame rather than before the Left.
    rl_push(0.50, EV_KEY_REPEAT, KEY_A, 0, 0);
    rl_push(0.50, EV_CHAR, 'a', 0, 0);
    rl_push(0.50, EV_KEY_DOWN, KEY_LEFT, 0, 0);
    rl_push(0.50, EV_KEY_UP, KEY_LEFT, 0, 0);
    rl_push(0.50, EV_KEY_DOWN, KEY_B, 0, 0);
    rl_push(0.50, EV_CHAR, 'b', 0, 0);
    rl_push(0.50, EV_KEY_UP, KEY_B, 0, 0);
    rk_poll_frames(&ctx, 0.50, got, sizeof got);
    ASSERT_EQ_STR(got, "Left0: B0:ab");

    // A comma before Left and one after it, then b.
    rl_push(0.60, EV_KEY_DOWN, KEY_COMMA, 0, 0);
    rl_push(0.60, EV_CHAR, ',', 0, 0);
    rl_push(0.60, EV_KEY_UP, KEY_COMMA, 0, 0);
    rl_push(0.60, EV_KEY_DOWN, KEY_LEFT, 0, 0);
    rl_push(0.60, EV_KEY_UP, KEY_LEFT, 0, 0);
    rl_push(0.60, EV_KEY_DOWN, KEY_COMMA, 0, 0);
    rl_push(0.60, EV_CHAR, ';', 0, 0);
    rl_push(0.60, EV_KEY_UP, KEY_COMMA, 0, 0);
    rl_push(0.60, EV_KEY_DOWN, KEY_B, 0, 0);
    rl_push(0.60, EV_CHAR, 'b', 0, 0);
    rl_push(0.60, EV_KEY_UP, KEY_B, 0, 0);
    rk_poll_frames(&ctx, 0.60, got, sizeof got);
    ASSERT_EQ_STR(got, "0:, Left0: B0:;b");

    // Left, then a comma with no press after it: the comma has a frame alone.
    rl_push(0.70, EV_KEY_DOWN, KEY_LEFT, 0, 0);
    rl_push(0.70, EV_KEY_UP, KEY_LEFT, 0, 0);
    rl_push(0.70, EV_KEY_DOWN, KEY_COMMA, 0, 0);
    rl_push(0.70, EV_CHAR, ',', 0, 0);
    rl_push(0.70, EV_KEY_UP, KEY_COMMA, 0, 0);
    rk_poll_frames(&ctx, 0.70, got, sizeof got);
    ASSERT_EQ_STR(got, "Left0: 0:,");
    wlx_context_destroy(&ctx);
}

// Three edits through a real field read the same a poll per press and inside
// one poll: the drain puts Raylib's presses and characters into the core's
// key queue in the order they came, where the rule's cases are tested
// (test_key_queue.c). "hello world", the caret at the end. A press may be
// made with a modifier key held around it. A comma has no Wollix code: its
// text comes with no press.
typedef struct { int key; int mod; int ch; } RK_Press;
#ifdef __APPLE__
#define RK_COMMAND KEY_LEFT_SUPER       // select-all and cut take Cmd on Apple
#else
#define RK_COMMAND KEY_LEFT_CONTROL
#endif

static void rk_field_frame(WLX_Context *ctx, char *buf, size_t cap) {
    wlx_begin(ctx, (WLX_Rect){ 0, 0, 400, 300 }, wlx_process_raylib_input);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    wlx_inputbox(ctx, NULL, buf, cap, .height = 60);
    wlx_layout_end(ctx);
    wlx_end(ctx);
    rl_end_drawing();
}

static void rk_edit(const RK_Press *p, bool each, char *out, size_t out_cap) {
    WLX_Context ctx;
    rl_reset();
    ra_ctx_init(&ctx);
    char buf[64] = "hello world";
    rl_push(0.05, EV_MOVE, 0, 100.0f, 150.0f);   // the field, in the middle of its slot
    rl_push(0.05, EV_BUTTON_DOWN, MOUSE_BUTTON_LEFT, 0, 0);
    rl_push(0.10, EV_BUTTON_UP, MOUSE_BUTTON_LEFT, 0, 0);
    rl_push(0.15, EV_KEY_DOWN, KEY_END, 0, 0);
    rl_push(0.20, EV_KEY_UP, KEY_END, 0, 0);
    double t = 0.30;
    for (; p->key != 0; p++) {
        if (p->mod) rl_push(t, EV_KEY_DOWN, p->mod, 0, 0);
        rl_push(t, EV_KEY_DOWN, p->key, 0, 0);
        if (p->ch) rl_push(t, EV_CHAR, p->ch, 0, 0);
        rl_push(t, EV_KEY_UP, p->key, 0, 0);
        if (p->mod) rl_push(t, EV_KEY_UP, p->mod, 0, 0);
        if (each) t += 0.05;
    }
    rl_push(t + 0.10, EV_OTHER, 0, 0, 0);
    while (rl.clock < t + 0.20) rk_field_frame(&ctx, buf, sizeof buf);
    snprintf(out, out_cap, "%s", buf);
    wlx_context_destroy(&ctx);
}

TEST(raylib_presses_inside_one_poll_keep_their_order) {
    // Up to four presses; a zero entry ends them.
    static const struct { const char *name; RK_Press p[5]; const char *want; } rows[] = {
        { "a, b, Left, c",
          { { KEY_A, 0, 'a' }, { KEY_B, 0, 'b' }, { KEY_LEFT, 0, 0 }, { KEY_C, 0, 'c' } }, "hello worldacb" },
        { "Backspace, comma, x",
          { { KEY_BACKSPACE, 0, 0 }, { KEY_COMMA, 0, ',' }, { KEY_X, 0, 'x' } }, "hello worl,x" },
        { "Command+A, Command+X",
          { { KEY_A, RK_COMMAND, 0 }, { KEY_X, RK_COMMAND, 0 } }, "" },
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        char each[64], one[64], got[160], want[160];
        rk_edit(rows[i].p, true, each, sizeof each);
        rk_edit(rows[i].p, false, one, sizeof one);
        snprintf(got, sizeof got, "%s: %s | %s", rows[i].name, each, one);
        snprintf(want, sizeof want, "%s: %s | %s", rows[i].name, rows[i].want, rows[i].want);
        ASSERT_EQ_STR(got, want);
    }
}

// An application that reads Raylib's key queue before its frame takes the
// presses from it; the frame still reads them from Raylib's key state, with
// the modifiers held, as the adapter did before it read the queue.
static int rk_app_enters;
static void rk_app_reads_queue(void) {
    for (int k = GetKeyPressed(); k > 0; k = GetKeyPressed()) if (k == KEY_ENTER) rk_app_enters++;
}

TEST(raylib_presses_the_application_took_are_read_from_the_key_state) {
    WLX_Context ctx;
    int enters = 0;
    uint32_t enter_mods = 0;
    rl_reset();
    ra_ctx_init(&ctx);
    rk_app_enters = 0;
    rl_push(0.10, EV_KEY_DOWN, KEY_ENTER, 0, 0);          // an ordinary press
    rl_push(0.30, EV_KEY_UP, KEY_ENTER, 0, 0);
    rl_push(0.50, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0);   // and Ctrl+Enter
    rl_push(0.60, EV_KEY_DOWN, KEY_ENTER, 0, 0);
    rl_push(0.70, EV_KEY_UP, KEY_ENTER, 0, 0);
    rl_push(0.70, EV_KEY_UP, KEY_LEFT_CONTROL, 0, 0);
    rl_push(1.00, EV_OTHER, 0, 0, 0);
    for (int i = 0; i < 200 && rl.clock < 1.0; i++) {
        rk_app_reads_queue();
        wlx_begin(&ctx, (WLX_Rect){ 0, 0, 400, 300 }, wlx_process_raylib_input);
        if (ctx.input.keys_pressed[WLX_KEY_ENTER]) { enters++; enter_mods |= ctx.input.modifiers << (enters * 4); }
        wlx_layout_begin_s(&ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(40)), .padding = 0);
        wlx_label(&ctx, "idle", .height = 40);
        wlx_layout_end(&ctx);
        wlx_end(&ctx);
        rl_end_drawing();
    }
    ASSERT_EQ_INT(2, rk_app_enters);                      // the application had them
    ASSERT_EQ_INT(2, enters);                             // and so did Wollix, once each
    ASSERT_EQ_INT((int)((0u << 4) | ((uint32_t)WLX_MOD_CTRL << 8)), (int)enter_mods);
    wlx_context_destroy(&ctx);
}

// The documentation's load_font: an atlas of the size the text has on this display,
// every width the nearest whole pixel, and the second load gone again.
TEST(raylib_font_example_loads_one_size_with_rounded_widths) {
    static const float scales[] = { 1.0f, 1.25f, 1.5f, 2.0f };
    rl_reset();
    rl.high_dpi = true;
    for (int s = 0; s < 4; s++) for (int size = 8; size <= 60; size++) {
        memset(&rf, 0, sizeof rf);
        rl.dpi = scales[s];
        int px = (int)((float)size * scales[s] + 0.5f);
        Font f = load_font("any.ttf", size);
        ASSERT_EQ_INT(px, f.baseSize);
        for (int k = 0; k < RT_GLYPHS; k++) {
            ASSERT_EQ_INT((rf_widths[k] * px + 500) / 1000, f.glyphs[k].advanceX);
        }
        ASSERT_EQ_INT(2, rf.loads);
        ASSERT_EQ_INT(1, rf.unloads);
        ASSERT_EQ_INT(TEXTURE_FILTER_BILINEAR, rf.filter);
        ASSERT_EQ_INT((int)f.texture.id, (int)rf.filtered);
    }
    // Without the flag Raylib does not scale the drawing.
    rl.high_dpi = false;
    ASSERT_EQ_INT(18, load_font("any.ttf", 18).baseSize);
}

// Drawn at the size it was loaded at, every letter is copied pixel for pixel:
// on whole pixels, at the atlas's own size.
TEST(raylib_font_example_draws_every_letter_on_whole_pixels) {
    rl_reset();
    for (int size = 8; size <= 60; size++) {
        rt_reset();
        Font f = load_font("any.ttf", size);
        WLX_Text_Style st = { .font = wlx_font_from_raylib(&f), .font_size = size, .color = { 1, 2, 3, 255 } };
        wlx_raylib_draw_text_slice("hgfedcbaabcdefgh", 16, 3.4f, 7.7f, st, NULL);
        ASSERT_EQ_INT(16, rt.quad_count);
        for (int q = 0; q < rt.quad_count; q++) {
            ASSERT_EQ_F(floorf(rt.quads[q].dst.x), rt.quads[q].dst.x, 0.0f);
            ASSERT_EQ_F(floorf(rt.quads[q].dst.y), rt.quads[q].dst.y, 0.0f);
            ASSERT_EQ_F(rt.quads[q].src.width, rt.quads[q].dst.width, 0.0f);
            ASSERT_EQ_F(rt.quads[q].src.height, rt.quads[q].dst.height, 0.0f);
        }
    }
}

TEST(raylib_text_places_glyphs_like_draw_text_ex) {
    RT_Font f;
    rt_reset();
    rt_font_set(&f, (int[]){ 'A', 'b', ' ', '?', 'x' }, 5);
    f.glyphs[4].advanceX = 0;

    rt_draw(&f, "Ab xA");

    ASSERT_EQ_INT(0, rt.draw_text_ex);
    ASSERT_EQ_INT(4, rt.quad_count);
    // 'A', glyph 0, at pen 0.
    RT_ASSERT_RECT(rt.quads[0].src, -1.0f, -1.0f, 6.0f, 10.0f);
    RT_ASSERT_RECT(rt.quads[0].dst, 98.0f, 52.0f, 12.0f, 20.0f);
    // 'b', glyph 1, at pen 6*2 + 3 = 15.
    RT_ASSERT_RECT(rt.quads[1].src, 9.0f, -1.0f, 7.0f, 10.0f);
    RT_ASSERT_RECT(rt.quads[1].dst, 115.0f, 52.0f, 14.0f, 20.0f);
    // The space moved the pen from 32 to 51. 'x', glyph 4.
    RT_ASSERT_RECT(rt.quads[2].src, 39.0f, -1.0f, 10.0f, 10.0f);
    RT_ASSERT_RECT(rt.quads[2].dst, 157.0f, 52.0f, 20.0f, 20.0f);
    // 'x' advanced by its atlas width: 8*2 + 3, so the pen is at 70.
    RT_ASSERT_RECT(rt.quads[3].dst, 168.0f, 52.0f, 12.0f, 20.0f);

    ASSERT_EQ_INT(7, (int)rt.quads[0].texture);
    ASSERT_EQ_INT(10, rt.quads[0].tint.r);
    ASSERT_EQ_INT(20, rt.quads[0].tint.g);
    ASSERT_EQ_INT(30, rt.quads[0].tint.b);
    ASSERT_EQ_INT(255, rt.quads[0].tint.a);
}

// The search runs once for a codepoint, however often it is drawn.
// DrawTextEx ran it twice for every drawn glyph.
TEST(raylib_text_looks_a_codepoint_up_once) {
    RT_Font f;
    rt_reset();
    rt_font_set(&f, (int[]){ 'A', 'b', ' ' }, 3);

    rt_draw(&f, "AAAA");
    ASSERT_EQ_INT(1, rt.lookups);
    ASSERT_EQ_INT(4, rt.quad_count);

    rt_draw(&f, "Ab bA");
    ASSERT_EQ_INT(3, rt.lookups);

    for (int i = 0; i < 10; i++) rt_draw(&f, "Ab bA");
    ASSERT_EQ_INT(3, rt.lookups);
}

// A font replaced in place, its glyph array at the same address in another
// order, never draws from the old order, and no flush is needed for that.
TEST(raylib_text_table_follows_a_font_changed_in_place) {
    RT_Font f;
    rt_reset();
    rt_font_set(&f, (int[]){ 'A', 'B', 'C' }, 3);
    rt_draw(&f, "B");
    ASSERT_EQ_INT(1, rt_quad_glyph(0));

    rt_font_set(&f, (int[]){ 'C', 'A', 'B' }, 3);
    rt_draw(&f, "B");
    ASSERT_EQ_INT(2, rt_quad_glyph(1));
    rt_draw(&f, "A");
    ASSERT_EQ_INT(1, rt_quad_glyph(2));

    // The font shrunk in place to one glyph, 'B' now first, with the old
    // glyphs still in the array past the new count: 'B' is still at the
    // remembered index 2 there, but past glyphCount it is not read.
    f.glyphs[0].value = 'B';
    f.font.glyphCount = 1;
    ASSERT_EQ_INT('B', f.glyphs[2].value);
    rt_draw(&f, "B");
    ASSERT_EQ_INT(0, rt_quad_glyph(3));
}

// A codepoint the font lacks draws Raylib's '?' and is searched for again
// the next time, so a glyph that appears later is found.
TEST(raylib_text_missing_codepoint_is_not_remembered) {
    RT_Font f;
    rt_reset();
    rt_font_set(&f, (int[]){ 'A', '?' }, 2);

    rt_draw(&f, "Z");
    ASSERT_EQ_INT(1, rt_quad_glyph(0));
    ASSERT_EQ_INT(1, rt.lookups);
    rt_draw(&f, "Z");
    ASSERT_EQ_INT(2, rt.lookups);

    rt_font_set(&f, (int[]){ 'A', '?', 'Z' }, 3);
    rt_draw(&f, "Z");
    ASSERT_EQ_INT(2, rt_quad_glyph(2));
}

// A codepoint past the table's range still draws, through the search.
TEST(raylib_text_codepoint_above_the_table_is_searched) {
    RT_Font f;
    rt_reset();
    ASSERT_TRUE(0x416 >= WLX_RAYLIB_GLYPH_TABLE_CODEPOINTS);
    rt_font_set(&f, (int[]){ 'A', 0x416 }, 2);

    rt_draw(&f, "\xD0\x96");            // U+0416
    ASSERT_EQ_INT(1, rt.quad_count);
    ASSERT_EQ_INT(1, rt_quad_glyph(0));
    ASSERT_EQ_INT(1, rt.lookups);
    rt_draw(&f, "\xD0\x96");
    ASSERT_EQ_INT(2, rt.lookups);
}

// What the loop does not reproduce goes to DrawTextEx whole: a line break
// (Raylib keeps its line spacing private) and a font Raylib cannot index.
TEST(raylib_text_hands_line_breaks_and_bad_fonts_to_raylib) {
    RT_Font f;
    rt_reset();
    rt_font_set(&f, (int[]){ 'A', 'b' }, 2);

    rt_draw(&f, "A\nb");
    ASSERT_EQ_INT(1, rt.draw_text_ex);
    ASSERT_EQ_STR(rt.draw_text_ex_text, "A\nb");
    ASSERT_EQ_INT(0, rt.quad_count);

    f.font.recs = NULL;
    rt_draw(&f, "Ab");
    ASSERT_EQ_INT(2, rt.draw_text_ex);
    ASSERT_EQ_INT(0, rt.quad_count);
}

// Where a run drawn at (x, y) started, in device pixels: glyph 0's quad lies
// (-2, +2) units from the pen.
static Vector2 rt_start_px(RT_Font *f, float x, float y, float scale) {
    rt.quad_count = 0;
    rt_draw_at(f, "A", x, y);
    return (Vector2){ (rt.quads[0].dst.x + 2.0f) * scale, (rt.quads[0].dst.y - 2.0f) * scale };
}

// Centring and scrolling leave text between pixels; the run starts on the
// device pixel it lies in.
TEST(raylib_text_starts_on_a_device_pixel) {
    RT_Font f;
    rl_reset();
    rt_reset();
    rt_font_set(&f, (int[]){ 'A', 'b' }, 2);

    Vector2 at = rt_start_px(&f, 36.5f, 10.5f, 1.0f);
    ASSERT_EQ_F(36.0f, at.x, 0.0f);
    ASSERT_EQ_F(10.0f, at.y, 0.0f);
    at = rt_start_px(&f, -0.25f, 7.75f, 1.0f);
    ASSERT_EQ_F(-1.0f, at.x, 0.0f);
    ASSERT_EQ_F(7.0f, at.y, 0.0f);

    // Text that goes to DrawTextEx starts there too.
    rt_draw_at(&f, "A\nb", 36.5f, 10.5f);
    ASSERT_EQ_INT(1, rt.draw_text_ex);
    ASSERT_EQ_F(36.0f, rt.draw_text_ex_at.x, 0.0f);
    ASSERT_EQ_F(10.0f, rt.draw_text_ex_at.y, 0.0f);

    // The pixel is the display's, not the unit's: 7 units are 10.5 pixels at
    // 1.5, and 7.5 units are 15 at 2.
    rl.high_dpi = true;
    rl.dpi = 1.5f;
    at = rt_start_px(&f, 7.0f, 4.0f, 1.5f);
    ASSERT_EQ_F(10.0f, at.x, 0.001f);
    ASSERT_EQ_F(6.0f, at.y, 0.001f);
    rl.dpi = 2.0f;
    at = rt_start_px(&f, 7.5f, 7.75f, 2.0f);
    ASSERT_EQ_F(15.0f, at.x, 0.001f);
    ASSERT_EQ_F(15.0f, at.y, 0.001f);
    rl_reset();
}

// A start that is on the device grid already stays there: a slot boundary is
// a whole number of pixels, and its product with the scale can come back just
// under it.
TEST(raylib_text_on_the_device_grid_stays) {
    static const float scales[] = { 1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 2.25f };
    RT_Font f;
    rl_reset();
    rt_reset();
    rt_font_set(&f, (int[]){ 'A', 'b' }, 2);
    int moved = 0;
    for (size_t k = 0; k < sizeof scales / sizeof scales[0]; k++) {
        float s = scales[k];
        rl.high_dpi = s != 1.0f;
        rl.dpi = s;
        for (int n = 20; n < 1500; n++) {
            Vector2 at = rt_start_px(&f, (float)n / s, 17.0f / s + (float)(n - 17) / s, s);
            if (fabsf(at.x - (float)n) > 0.01f || fabsf(at.y - (float)n) > 0.01f) moved++;
        }
    }
    ASSERT_EQ_INT(0, moved);
    rl_reset();
}

// A font without a texture draws from Raylib's default font, as DrawTextEx
// has it.
TEST(raylib_text_without_a_texture_uses_the_default_font) {
    RT_Font f, def;
    rt_reset();
    rt_font_set(&def, (int[]){ 'b', 'A' }, 2);
    def.font.texture.id = 9;
    rt.default_font = def.font;
    rt_font_set(&f, (int[]){ 'A', 'b' }, 2);
    f.font.texture.id = 0;

    rt_draw(&f, "A");
    ASSERT_EQ_INT(1, rt.quad_count);
    ASSERT_EQ_INT(9, (int)rt.quads[0].texture);
    ASSERT_EQ_INT(1, rt_quad_glyph(0));
}

// More fonts than table slots: each still draws its own glyphs, round after
// round, while the slots change hands.
TEST(raylib_text_more_fonts_than_tables) {
    enum { FONTS = WLX_RAYLIB_GLYPH_TABLE_FONTS + 3 };
    static RT_Font fonts[FONTS];
    static const int orders[3][3] = { { 'A', 'B', 'C' }, { 'C', 'A', 'B' }, { 'B', 'C', 'A' } };
    rt_reset();
    for (int i = 0; i < FONTS; i++) rt_font_set(&fonts[i], orders[i % 3], 3);

    for (int round = 0; round < 3; round++) {
        for (int i = 0; i < FONTS; i++) {
            rt.quad_count = 0;
            rt_draw(&fonts[i], "AB");
            ASSERT_EQ_INT(2, rt.quad_count);
            ASSERT_EQ_INT(i % 3, rt_quad_glyph(0));            // 'A' is glyph 0, 1, 2
            ASSERT_EQ_INT((i % 3 + 1) % 3, rt_quad_glyph(1));  // 'B' is glyph 1, 2, 0
        }
    }
}

// wlx_raylib_text_cache_clear releases the tables with the measurements.
TEST(raylib_text_cache_clear_releases_the_tables) {
    RT_Font f;
    rt_reset();
    rt_font_set(&f, (int[]){ 'A' }, 1);

    rt_draw(&f, "A");
    rt_draw(&f, "A");
    ASSERT_EQ_INT(1, rt.lookups);
    wlx_raylib_text_cache_clear();
    rt_draw(&f, "A");
    ASSERT_EQ_INT(2, rt.lookups);
}

// The advances callback reads the same table and keeps MeasureTextEx's sum:
// the glyph advances at base size, scaled once, plus the spacing between
// codepoints.
TEST(raylib_text_advances_share_the_table) {
    RT_Font f;
    float advances[2] = { 0 };
    rt_reset();
    rt_font_set(&f, (int[]){ 'A', 'b' }, 2);
    rt_draw(&f, "Ab");
    ASSERT_EQ_INT(2, rt.lookups);

    size_t filled = wlx_raylib_measure_text_advances("Ab", 2, rt_style(&f),
            (size_t[]){ 1, 2 }, 2, advances, NULL);

    ASSERT_EQ_INT(2, (int)filled);
    ASSERT_EQ_F(advances[0], 12.0f, 0.0f);      // 6 * 2
    ASSERT_EQ_F(advances[1], 29.0f, 0.0f);      // (6 + 7) * 2 + 3
    ASSERT_EQ_INT(2, rt.lookups);
}

// The frame-time callback is the adapter's frame hook: the core calls it
// exactly once per frame, whatever input handler runs, and each call counts
// one frame for the measurement cache's eviction order (the core suite
// covers the order itself). Three frames through wlx_begin, three counted.
TEST(raylib_frame_hook_counts_each_frame_for_the_cache) {
    WLX_Context ctx;
    ra_ctx_init(&ctx);
    uint32_t before = g_wlx_raylib_text_cache.frame;
    for (int i = 0; i < 3; i++) {
        wlx_begin(&ctx, (WLX_Rect){ 0, 0, 400, 300 }, wlx_process_raylib_input);
        wlx_end(&ctx);
    }
    ASSERT_EQ_INT(3, (int)(g_wlx_raylib_text_cache.frame - before));
    wlx_context_destroy(&ctx);
}

// The measurement half of wlx_raylib_text_cache_clear: a measure kept in
// the table is taken from MeasureTextEx again after a clear.
TEST(raylib_text_cache_clear_drops_the_measurements) {
    RT_Font f;
    float w, h;
    rt_reset();
    rt_font_set(&f, (int[]){ 'A' }, 1);
    WLX_Text_Style s = rt_style(&f);
    wlx_raylib_measure_text_slice("abc", 3, s, &w, &h, NULL);
    wlx_raylib_measure_text_slice("abc", 3, s, &w, &h, NULL);
    ASSERT_EQ_INT(1, rt.measure_text_ex);
    wlx_raylib_text_cache_clear();
    wlx_raylib_measure_text_slice("abc", 3, s, &w, &h, NULL);
    ASSERT_EQ_INT(2, rt.measure_text_ex);
}

// The font, the size and the spacing are each in the measurement key: the
// same text in another of any of them is measured on its own, and each is
// then kept.
TEST(raylib_text_cache_key_tells_font_size_and_spacing_apart) {
    RT_Font f, g;
    float w, h;
    rt_reset();
    rt_font_set(&f, (int[]){ 'A' }, 1);
    rt_font_set(&g, (int[]){ 'A' }, 1);
    WLX_Text_Style styles[4];
    styles[0] = rt_style(&f);
    styles[1] = rt_style(&g);                      // font
    styles[2] = rt_style(&f);
    styles[2].font_size = 30;                      // size
    styles[3] = rt_style(&f);
    styles[3].spacing = 0;                         // spacing
    for (int i = 0; i < 4; i++) {
        wlx_raylib_measure_text_slice("abc", 3, styles[i], &w, &h, NULL);
        ASSERT_EQ_INT(i + 1, rt.measure_text_ex);
    }
    for (int i = 0; i < 4; i++) wlx_raylib_measure_text_slice("abc", 3, styles[i], &w, &h, NULL);
    ASSERT_EQ_INT(4, rt.measure_text_ex);
}

// A space measured at ten sizes every frame, as the core's line-height probe
// does in a page of ten text styles, reaches MeasureTextEx once per size:
// its entries do not share one probe window. When they did, three of them
// were measured again every frame.
TEST(raylib_text_cache_keeps_a_space_in_many_sizes) {
    float w, h;
    rt_reset();
    for (int frame = 0; frame < 5; frame++) {
        (void)wlx_raylib_get_frame_time(NULL);
        rt.measure_text_ex = 0;
        for (int size = 10; size < 20; size++) {
            WLX_Text_Style s = { .font = WLX_FONT_DEFAULT, .font_size = size };
            wlx_raylib_measure_text_slice(" ", 1, s, &w, &h, NULL);
        }
        ASSERT_EQ_INT(frame == 0 ? 10 : 0, rt.measure_text_ex);
    }
}

// A change of the context's text environment (a style transform, a content
// scale) drops the measurements at the next input step, as on the web; a
// steady one keeps them.
TEST(raylib_text_cache_clears_when_the_text_environment_changes) {
    WLX_Context ctx;
    RT_Font f;
    float w, h;
    test_ctx_init(&ctx, 400, 300);
    rt_reset();
    rt_font_set(&f, (int[]){ 'A' }, 1);
    WLX_Text_Style s = rt_style(&f);
    wlx_process_raylib_input(&ctx);              // adopt this context's environment
    wlx_raylib_measure_text_slice("abc", 3, s, &w, &h, NULL);
    wlx_process_raylib_input(&ctx);
    wlx_raylib_measure_text_slice("abc", 3, s, &w, &h, NULL);
    ASSERT_EQ_INT(1, rt.measure_text_ex);

    ctx.text_env_generation++;
    wlx_process_raylib_input(&ctx);
    wlx_raylib_measure_text_slice("abc", 3, s, &w, &h, NULL);
    ASSERT_EQ_INT(2, rt.measure_text_ex);
    wlx_raylib_measure_text_slice("abc", 3, s, &w, &h, NULL);
    ASSERT_EQ_INT(2, rt.measure_text_ex);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Outlines
// ============================================================================

// The rounded fill and outline calls the adapter hands Raylib, recorded.
// A rounded outline is rings and rects whose geometry the adapter states
// itself; DrawRectangleRoundedLinesEx, whose placement differs between
// Raylib versions, must not be called.
typedef struct {
    Vector2 center;
    float   inner, outer, start, end;
    int     segments;
} RO_Ring;

static struct {
    int       rounded_lines, fills, square_lines, ring_count, rect_count, sector_count;
    Rectangle fill_rec;          // the last DrawRectangleRounded
    float     fill_roundness;
    int       fill_segments;
    Rectangle square_rec;        // the last DrawRectangleLinesEx
    float     square_thick;
    RO_Ring   rings[8];
    RO_Ring   sectors[8];        // inner is 0
    Rectangle rects[8];
} ro;

void DrawRectangleRoundedLinesEx(Rectangle rec, float roundness, int segments, float lineThick, Color color) {
    (void)rec; (void)roundness; (void)segments; (void)lineThick; (void)color;
    ro.rounded_lines++;
}

void DrawRectangleRounded(Rectangle rec, float roundness, int segments, Color color) {
    (void)color;
    ro.fills++;
    ro.fill_rec = rec;
    ro.fill_roundness = roundness;
    ro.fill_segments = segments;
}

void DrawRectangleLinesEx(Rectangle rec, float lineThick, Color color) {
    (void)color;
    ro.square_lines++;
    ro.square_rec = rec;
    ro.square_thick = lineThick;
}

void DrawRing(Vector2 center, float innerRadius, float outerRadius, float startAngle, float endAngle, int segments, Color color) {
    (void)color;
    if (ro.ring_count < 8) {
        ro.rings[ro.ring_count] = (RO_Ring){ center, innerRadius, outerRadius, startAngle, endAngle, segments };
    }
    ro.ring_count++;
}

// The rest of the backend table, which wlx_context_init_raylib installs:
// nothing here draws through them.
void BeginScissorMode(int x, int y, int width, int height) { (void)x; (void)y; (void)width; (void)height; }
void EndScissorMode(void) {}
void DrawLineEx(Vector2 startPos, Vector2 endPos, float thick, Color color) {
    (void)startPos; (void)endPos; (void)thick; (void)color;
}
void DrawCircleSector(Vector2 center, float radius, float startAngle, float endAngle, int segments, Color color) {
    (void)color;
    if (ro.sector_count < 8) ro.sectors[ro.sector_count] = (RO_Ring){ center, 0.0f, radius, startAngle, endAngle, segments };
    ro.sector_count++;
}
void DrawRectangleGradientEx(Rectangle rec, Color topLeft, Color bottomLeft, Color bottomRight, Color topRight) {
    (void)rec; (void)topLeft; (void)bottomLeft; (void)bottomRight; (void)topRight;
}
void SetClipboardText(const char *text) { (void)text; }
void SetMouseCursor(int cursor) { (void)cursor; }

void DrawRectangleRec(Rectangle rec, Color color) {
    (void)color;
    if (ro.rect_count < 8) ro.rects[ro.rect_count] = rec;
    ro.rect_count++;
}

static void ro_outline(WLX_Rect r, float roundness, int segments, float thick) {
    memset(&ro, 0, sizeof ro);
    wlx_raylib_draw_rect_rounded_lines(r, roundness, segments, thick, (WLX_Color){ 1, 2, 3, 255 }, NULL);
}

// The corner geometry DrawRectangleRounded draws for a rect: its radius is
// roundness (at most 1) times the shorter side / 2, and its corner centres
// sit that radius in from each side.
static float ro_fill_radius(Rectangle rec, float roundness) {
    if (roundness > 1.0f) roundness = 1.0f;
    return rec.width > rec.height ? (rec.height * roundness) / 2 : (rec.width * roundness) / 2;
}

// Each ring is a quarter on one of the fill's corner centres, from the
// fill's radius in by the stroke; the sides lie inside the rect, between
// the corners, `thick` wide.
static void ro_check_outline(WLX_Rect r, float roundness, float thick) {
    Rectangle rec = { r.x, r.y, r.w, r.h };
    float radius = ro_fill_radius(rec, roundness);
    float left = rec.x + radius, right = (rec.x + rec.width) - radius;
    float top = rec.y + radius, bottom = (rec.y + rec.height) - radius;
    const RO_Ring want[4] = {
        { { left,  top },    radius - thick, radius, 180.0f, 270.0f, 0 },
        { { right, top },    radius - thick, radius, 270.0f, 360.0f, 0 },
        { { right, bottom }, radius - thick, radius,   0.0f,  90.0f, 0 },
        { { left,  bottom }, radius - thick, radius,  90.0f, 180.0f, 0 },
    };
    ASSERT_EQ_INT(0, ro.rounded_lines);
    ASSERT_EQ_INT(4, ro.ring_count);
    for (int k = 0; k < 4; k++) {
        ASSERT_EQ_F(want[k].center.x, ro.rings[k].center.x, 0.0f);
        ASSERT_EQ_F(want[k].center.y, ro.rings[k].center.y, 0.0f);
        ASSERT_EQ_F(want[k].inner, ro.rings[k].inner, 0.0f);
        ASSERT_EQ_F(want[k].outer, ro.rings[k].outer, 0.0f);
        ASSERT_EQ_F(want[k].start, ro.rings[k].start, 0.0f);
        ASSERT_EQ_F(want[k].end, ro.rings[k].end, 0.0f);
    }
    for (int k = 0; k < ro.rect_count && k < 8; k++) {
        Rectangle q = ro.rects[k];
        ASSERT_TRUE(q.x >= rec.x && q.y >= rec.y);
        ASSERT_TRUE(q.x + q.width <= rec.x + rec.width && q.y + q.height <= rec.y + rec.height);
        bool horizontal = q.height == thick && q.x == left && q.width == right - left;
        bool vertical = q.width == thick && q.y == top && q.height == bottom - top;
        ASSERT_TRUE(horizontal || vertical);
    }
}

// Outlines lie inside the rect, on the fill's own corners.
TEST(raylib_rounded_outline_lies_inside_the_rect) {
    // 100x40 at roundness 0.5: corner radius 10. A 4 px stroke: rings from
    // 6 to 10 on centres 10 in from each side, sides 4 wide between them.
    ro_outline((WLX_Rect){ 10, 20, 100, 40 }, 0.5f, 8, 4.0f);
    ro_check_outline((WLX_Rect){ 10, 20, 100, 40 }, 0.5f, 4.0f);
    ASSERT_EQ_INT(4, ro.rect_count);
    ASSERT_EQ_F(20.0f, ro.rects[0].x, 0.0f);
    ASSERT_EQ_F(20.0f, ro.rects[0].y, 0.0f);
    ASSERT_EQ_F(80.0f, ro.rects[0].width, 0.0f);
    ASSERT_EQ_F(4.0f, ro.rects[0].height, 0.0f);

    // A 1 px stroke is drawn the same way, never as a line on the edge.
    ro_outline((WLX_Rect){ 10, 20, 100, 40 }, 0.5f, 8, 1.0f);
    ro_check_outline((WLX_Rect){ 10, 20, 100, 40 }, 0.5f, 1.0f);

    // A pill at a half-pixel position: no straight left and right sides.
    ro_outline((WLX_Rect){ 10.5f, 20.5f, 32, 18 }, 1.0f, 16, 1.0f);
    ro_check_outline((WLX_Rect){ 10.5f, 20.5f, 32, 18 }, 1.0f, 1.0f);
    ASSERT_EQ_INT(2, ro.rect_count);

    // A corner radius no larger than the stroke leaves no inner radius: quarter
    // discs on the fill's corner centres, in the fill's segments.
    ro_outline((WLX_Rect){ 0, 0, 100, 40 }, 0.1f, 8, 4.0f);
    ASSERT_EQ_INT(0, ro.rounded_lines);
    ASSERT_EQ_INT(0, ro.ring_count);
    ASSERT_EQ_INT(0, ro.square_lines);
    ASSERT_EQ_INT(4, ro.sector_count);
    for (int k = 0; k < 4; k++) {
        ASSERT_EQ_F(2.0f, ro.sectors[k].outer, 0.0f);
        ASSERT_EQ_INT(8, ro.sectors[k].segments);
    }

    // Without a radius it is Raylib's square one.
    ro_outline((WLX_Rect){ 0, 0, 100, 40 }, 0.0f, 8, 4.0f);
    ASSERT_EQ_INT(1, ro.square_lines);
    ASSERT_EQ_INT(0, ro.sector_count);
    ASSERT_EQ_F(0.0f, ro.square_rec.x, 0.0f);
    ASSERT_EQ_F(100.0f, ro.square_rec.width, 0.0f);
    ASSERT_EQ_F(4.0f, ro.square_thick, 0.0f);
}

static bool ro_in_rect(Rectangle q, float x, float y) {
    if (q.height < 0.0f) { q.y += q.height; q.height = -q.height; }   // drawn all the same
    if (q.width < 0.0f) { q.x += q.width; q.width = -q.width; }
    return x > q.x && x < q.x + q.width && y > q.y && y < q.y + q.height;
}

// The angle Raylib counts: clockwise from the right, y down.
static bool ro_in_ring(const RO_Ring *g, float x, float y) {
    float dx = x - g->center.x, dy = y - g->center.y, d = sqrtf(dx * dx + dy * dy);
    float a = atan2f(dy, dx) * 180.0f / PI;
    if (a < 0.0f) a += 360.0f;
    return d > g->inner && d < g->outer && a > g->start && a < g->end;
}

// How often the recorded calls draw over a point: DrawRectangleLinesEx's four
// sides as Raylib lays them, and a fill by its own corners.
static int ro_covered(float x, float y) {
    int n = 0;
    for (int k = 0; k < ro.rect_count && k < 8; k++) n += ro_in_rect(ro.rects[k], x, y);
    for (int k = 0; k < ro.ring_count && k < 8; k++) n += ro_in_ring(&ro.rings[k], x, y);
    for (int k = 0; k < ro.sector_count && k < 8; k++) n += ro_in_ring(&ro.sectors[k], x, y);
    if (ro.square_lines > 0) {
        Rectangle r = ro.square_rec;
        float t = ro.square_thick;
        if (t > r.width || t > r.height) t = (r.width < r.height ? r.width : r.height) / 2.0f;
        const Rectangle side[4] = {
            { r.x, r.y, r.width, t }, { r.x, r.y - t + r.height, r.width, t },
            { r.x, r.y + t, t, r.height - t * 2.0f }, { r.x - t + r.width, r.y + t, t, r.height - t * 2.0f },
        };
        for (int k = 0; k < 4; k++) n += ro_in_rect(side[k], x, y);
    }
    if (ro.fills > 0) {
        Rectangle r = ro.fill_rec;
        float c = ro_fill_radius(r, ro.fill_roundness);
        float cx = x < r.x + c ? r.x + c : x > r.x + r.width - c ? r.x + r.width - c : x;
        float cy = y < r.y + c ? r.y + c : y > r.y + r.height - c ? r.y + r.height - c : y;
        n += ro_in_rect(r, x, y) && (c <= 0.0f || (x - cx) * (x - cx) + (y - cy) * (y - cy) < c * c);
    }
    return n;
}

// Inside a rect whose corners have the radius c; `edge` is set near its edge,
// where a pixel may go either way.
static bool ro_inside(WLX_Rect r, float c, float x, float y, bool *edge) {
    if (r.w <= 0.0f || r.h <= 0.0f) return false;
    float cx = r.x + r.w / 2.0f, cy = r.y + r.h / 2.0f;
    float qx = fabsf(x - cx) - (r.w / 2.0f - c), qy = fabsf(y - cy) - (r.h / 2.0f - c);
    float ox = qx > 0.0f ? qx : 0.0f, oy = qy > 0.0f ? qy : 0.0f;
    float d = sqrtf(ox * ox + oy * oy) + (qx > qy ? (qx < 0.0f ? qx : 0.0f) : (qy < 0.0f ? qy : 0.0f)) - c;
    if (fabsf(d) < 0.02f) *edge = true;
    return d < 0.0f;
}

// Every outline covers the pixels between the rect and the one `thick` inside
// it, each once, whatever the corner's radius: a translucent one is even, and
// the outer corner keeps its radius.
TEST(raylib_outlines_cover_their_pixels_once) {
    const WLX_Rect boxes[] = { { 10, 10, 40, 40 }, { 5, 7, 60, 24 }, { 3, 4, 13, 50 } };
    const float roundness[] = { 0.0f, 0.1f, 0.25f, 0.5f, 0.8f, 1.0f };
    const float thick[] = { 1.0f, 2.0f, 3.5f, 5.0f, 8.0f, 11.9f, 12.0f, 15.0f, 19.9f, 20.0f, 30.0f, 50.0f };
    for (size_t b = 0; b < 3; b++) for (size_t k = 0; k < 6; k++) for (size_t i = 0; i < 12; i++) {
        WLX_Rect r = boxes[b];
        float t = thick[i], c = ro_fill_radius((Rectangle){ r.x, r.y, r.w, r.h }, roundness[k]);
        WLX_Rect hole = { r.x + t, r.y + t, r.w - 2.0f * t, r.h - 2.0f * t };
        for (int square = 0; square < 2; square++) {
            if (square && roundness[k] > 0.0f) continue;
            memset(&ro, 0, sizeof ro);
            if (square) wlx_raylib_draw_rect_lines(r, t, (WLX_Color){ 1, 2, 3, 128 }, NULL);
            else        wlx_raylib_draw_rect_rounded_lines(r, roundness[k], 8, t, (WLX_Color){ 1, 2, 3, 128 }, NULL);
            int wrong = 0;
            for (int py = 0; py < 70; py++) for (int px = 0; px < 80; px++) {
                // A hair off the centre: a seam between two pieces may run through
                // it, and which of them has it is the rasterizer's business.
                float x = (float)px + 0.503f, y = (float)py + 0.505f;
                bool edge = false;
                bool in = ro_inside(r, c, x, y, &edge) && !ro_inside(hole, c > t ? c - t : 0.0f, x, y, &edge);
                if (!edge && ro_covered(x, y) != (in ? 1 : 0)) wrong++;
            }
            ASSERT_EQ_INT(0, wrong);
        }
    }
}

// A fill and its outline draw one corner polygon: the same segment count,
// resolved by the adapter where Raylib would pick one itself (below 4).
TEST(raylib_rounded_fill_and_outline_share_the_segment_count) {
    WLX_Rect r = { 10, 20, 100, 40 };   // corner radius 10
    int counts[] = { 0, 8 };
    for (size_t k = 0; k < sizeof counts / sizeof counts[0]; k++) {
        memset(&ro, 0, sizeof ro);
        wlx_raylib_draw_rect_rounded(r, 0.5f, counts[k], (WLX_Color){ 1, 2, 3, 255 }, NULL);
        int fill_segments = ro.fill_segments;
        ro_outline(r, 0.5f, counts[k], 2.0f);
        ASSERT_EQ_INT(4, ro.ring_count);
        for (int i = 0; i < 4; i++) ASSERT_EQ_INT(fill_segments, ro.rings[i].segments);
        ASSERT_TRUE(fill_segments >= 1);
    }
    // Raylib's own count for a 10 px radius at its 0.5 px error rate.
    memset(&ro, 0, sizeof ro);
    wlx_raylib_draw_rect_rounded(r, 0.5f, 0, (WLX_Color){ 1, 2, 3, 255 }, NULL);
    ASSERT_EQ_INT(2, ro.fill_segments);
}

// A stroke too thick for its rect fills the rect, with its own roundness.
TEST(raylib_rounded_outline_too_thick_fills) {
    ro_outline((WLX_Rect){ 5, 6, 40, 8 }, 0.5f, 8, 4.0f);
    ASSERT_EQ_INT(0, ro.rounded_lines);
    ASSERT_EQ_INT(0, ro.ring_count);
    ASSERT_EQ_INT(1, ro.fills);
    ASSERT_EQ_F(5.0f, ro.fill_rec.x, 0.0f);
    ASSERT_EQ_F(6.0f, ro.fill_rec.y, 0.0f);
    ASSERT_EQ_F(40.0f, ro.fill_rec.width, 0.0f);
    ASSERT_EQ_F(8.0f, ro.fill_rec.height, 0.0f);
    ASSERT_EQ_F(0.5f, ro.fill_roundness, 0.0f);
}

// ============================================================================
// Clipboard
// ============================================================================

static const char *rc_clipboard;

const char *GetClipboardText(void) { return rc_clipboard; }

// A paste reaches the core capped, as on SDL3 and the web: under the TU's
// 16-byte cap, 15 bytes and a NUL, cut where a UTF-8 sequence would split.
TEST(raylib_clipboard_get_is_capped) {
    rc_clipboard = "abcdefghijklmn\xc3\xa9xyz";   // a 2-byte e-acute from byte 14
    ASSERT_EQ_STR(wlx_raylib_clipboard_get(NULL), "abcdefghijklmn");
    rc_clipboard = "short";
    ASSERT_EQ_STR(wlx_raylib_clipboard_get(NULL), "short");
    rc_clipboard = NULL;
    ASSERT_EQ_STR(wlx_raylib_clipboard_get(NULL), "");
}

// ============================================================================
// Gamepad as keys
// ============================================================================

// A loop over an .arrow_nav column of four custom widgets that notes every key
// a frame is told of: "Down", "Down~" for a repeat, "S-Tab" with Shift, "C-"
// with Ctrl; also typed text, "h", and a click or the wheel, "click", "wheel".
static struct {
    WLX_Context ctx;
    char   log[1024];
    double at[64];
    int    count, frames;
    int    ring, clicks;
    bool   by_key;           // of the last click
    bool   helper;
    bool   every;            // switched on again before every frame
    float  request;
    bool   steppers;         // two of them in the column's place
    int    values[2];
    int    moved, activated, changed;       // frames of wlx_feedback
} rg;

static void rg_note(const char *name, bool repeat) {
    uint32_t m = rg.ctx.input.modifiers;
    char one[40];
    snprintf(one, sizeof one, "%s%s%s%s%s", rg.log[0] ? " " : "", m & WLX_MOD_CTRL ? "C-" : "",
             m & WLX_MOD_SHIFT ? "S-" : "", name, repeat ? "~" : "");
    strncat(rg.log, one, sizeof rg.log - strlen(rg.log) - 1);
    if (rg.count < 64) rg.at[rg.count] = rl.clock;
    rg.count++;
}

static void rg_input(WLX_Context *ctx) {
    static const struct { WLX_Key_Code key; const char *name; } keys[] = {
        { WLX_KEY_UP, "Up" }, { WLX_KEY_DOWN, "Down" }, { WLX_KEY_LEFT, "Left" }, { WLX_KEY_RIGHT, "Right" },
        { WLX_KEY_ENTER, "Enter" }, { WLX_KEY_ESCAPE, "Escape" }, { WLX_KEY_TAB, "Tab" }, { WLX_KEY_F, "F" },
    };
    wlx_process_raylib_input(ctx);
    for (int i = 0; i < 8; i++) {
        if (ctx->input.keys_pressed[keys[i].key]) rg_note(keys[i].name, false);
        if (ctx->input.keys_repeated[keys[i].key]) rg_note(keys[i].name, true);
    }
    if (ctx->input.text_input[0]) rg_note(ctx->input.text_input, false);
    if (ctx->input.mouse_clicked || ctx->input.mouse_right_clicked || ctx->input.mouse_middle_clicked) rg_note("click", false);
    if (ctx->input.wheel_delta != 0.0f || ctx->input.wheel_delta_x != 0.0f) rg_note("wheel", false);
}

static void rg_frame(void) {
    WLX_Context *ctx = &rg.ctx;
    if (rg.every) wlx_raylib_set_gamepad_nav(0, (WLX_Gamepad_Nav_Opt){0});
    wlx_begin(ctx, (WLX_Rect){ 0, 0, 400, 300 }, rg_input);
    wlx_layout_begin(ctx, 1, WLX_VERT, .arrow_nav = true);
    rg.ring = -1;
    if (rg.steppers) {
        static const char *const names[] = { "one", "two", "three" };
        bool on[2];
        wlx_layout_begin(ctx, 2, WLX_VERT);
        wlx_stepper(ctx, "list", &rg.values[0], names, 3, .out_focused = &on[0]);
        wlx_stepper_int(ctx, "number", &rg.values[1], .step = 10, .out_focused = &on[1]);
        wlx_layout_end(ctx);
        rg.ring = on[0] ? 0 : on[1] ? 1 : -1;
    } else for (int i = 0; i < 4; i++) {
        WLX_Rect r = { 0, 30.0f * (float)i, 200, 30 };
        wlx_push_id(ctx, (size_t)i + 1);
        WLX_Interaction hit = wlx_get_interaction(ctx, r, WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD);
        wlx_pop_id(ctx);
        if (wlx_focused_id(ctx) == hit.id) rg.ring = i;
        if (hit.clicked) { rg.clicks++; rg.by_key = hit.by_key; }
    }
    wlx_layout_end(ctx);
    WLX_Feedback did = wlx_feedback(ctx);
    rg.moved += did.focus_moved;
    rg.activated += did.activated;
    rg.changed += did.changed;
    wlx_end(ctx);
    rg.frames++;
    if (rg.request > 0.0f) wlx_request_frame_after(ctx, rg.request);
    rl_end_drawing();
    if (rg.helper) wlx_raylib_wait_frame(ctx);
}

static void rg_frames(int n) { while (n-- > 0) rg_frame(); }

// Forgets what was noted; the time of the next note counts from here.
static double rg_clear(void) {
    rg.log[0] = '\0';
    rg.count = rg.frames = rg.clicks = 0;
    return rl.clock;
}

// Gamepad 0 connected and switched on, two quiet frames.
static void rg_init(void) {
    rl_reset();
    memset(&g_wlx_raylib_gamepad, 0, sizeof g_wlx_raylib_gamepad);
    memset(&rg, 0, sizeof rg);
    ra_ctx_init(&rg.ctx);
    rl.mouse = rl.mouse_prev = (Vector2){ -50, -50 };
    rl.pads[0].there = true;
    wlx_raylib_set_gamepad_nav(0, (WLX_Gamepad_Nav_Opt){0});
    rg_frames(2);
    (void)rg_clear();
}
static void rg_done(void) { wlx_context_destroy(&rg.ctx); }

// A button down for a frame and up again.
static void rg_tap(int button) {
    rl_push(rl.clock, EV_PAD_DOWN, button, 0, 0);
    PollInputEvents();
    rg_frame();
    rl_push(rl.clock, EV_PAD_UP, button, 0, 0);
    rg_frames(2);
}

enum {
    PAD_UP = GAMEPAD_BUTTON_LEFT_FACE_UP, PAD_DOWN = GAMEPAD_BUTTON_LEFT_FACE_DOWN,
    PAD_LEFT = GAMEPAD_BUTTON_LEFT_FACE_LEFT, PAD_RIGHT = GAMEPAD_BUTTON_LEFT_FACE_RIGHT,
    PAD_A = GAMEPAD_BUTTON_RIGHT_FACE_DOWN, PAD_B = GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
    PAD_L1 = GAMEPAD_BUTTON_LEFT_TRIGGER_1, PAD_R1 = GAMEPAD_BUTTON_RIGHT_TRIGGER_1,
    PAD_STICK = 32,     // no button: rg_hold leans the stick
};

TEST(raylib_gamepad_presses_keys) {
    static const struct { int button; const char *key; } map[] = {
        { PAD_UP, "Up" }, { PAD_DOWN, "Down" }, { PAD_LEFT, "Left" }, { PAD_RIGHT, "Right" },
        { PAD_A, "Enter" }, { PAD_B, "Escape" }, { PAD_L1, "S-Tab" }, { PAD_R1, "Tab" },
    };
    for (int button = 0; button <= GAMEPAD_BUTTON_RIGHT_THUMB; button++) {
        rg_init();
        const char *want = "";
        for (int i = 0; i < 8; i++) if (map[i].button == button) want = map[i].key;
        rl_push(rl.clock, EV_PAD_DOWN, button, 0, 0);
        rg_frames(20);                          // held for a third of a second: one press
        ASSERT_EQ_STR(want, rg.log);
        rg_done();
    }
    // It works the widgets: the first arrow shows the ring, the next move it,
    // and A clicks, which counts as a key.
    rg_init();
    rg_tap(PAD_DOWN);
    ASSERT_EQ_INT(0, rg.ring);
    rg_tap(PAD_DOWN);
    rg_tap(PAD_R1);
    ASSERT_EQ_INT(2, rg.ring);
    rg_tap(PAD_L1);
    ASSERT_EQ_INT(1, rg.ring);
    rg_tap(PAD_A);
    ASSERT_EQ_INT(1, rg.clicks);
    ASSERT_TRUE(rg.by_key);
    rg_tap(PAD_B);
    ASSERT_EQ_INT(-1, rg.ring);
    // The shoulder buttons switched off. Held while they are switched on
    // again, they still do nothing.
    (void)rg_clear();
    wlx_raylib_set_gamepad_nav(0, (WLX_Gamepad_Nav_Opt){ .no_shoulders = true });
    rg_tap(PAD_L1);
    rg_tap(PAD_R1);
    rg_tap(PAD_DOWN);
    rl_push(rl.clock, EV_PAD_DOWN, PAD_R1, 0, 0);
    rg_frames(2);
    wlx_raylib_set_gamepad_nav(0, (WLX_Gamepad_Nav_Opt){0});
    rg_frames(2);
    ASSERT_EQ_STR("Down", rg.log);
    rl_push(rl.clock, EV_PAD_UP, PAD_R1, 0, 0);
    rg_frames(2);
    rg_tap(PAD_R1);
    ASSERT_EQ_STR("Down Tab", rg.log);
    rg_done();
}

// A page of steppers: up and down choose the row, left and right step, a held
// direction goes on, A steps forward. Each press is one sound.
TEST(raylib_gamepad_works_a_stepper) {
    rg_init();
    rg.steppers = true;
    rg_frames(2);
    rg_tap(PAD_DOWN);
    ASSERT_EQ_INT(0, rg.ring);
    rg_tap(PAD_RIGHT);
    ASSERT_EQ_INT(1, rg.values[0]);
    rg_tap(PAD_A);
    ASSERT_EQ_INT(2, rg.values[0]);
    rg_tap(PAD_RIGHT);                      // a list goes around
    ASSERT_EQ_INT(0, rg.values[0]);
    rg_tap(PAD_DOWN);
    ASSERT_EQ_INT(1, rg.ring);
    rg_tap(PAD_LEFT);                       // the number is at its end
    ASSERT_EQ_INT(0, rg.values[1]);
    ASSERT_EQ_INT(2, rg.moved);
    ASSERT_EQ_INT(0, rg.activated);
    ASSERT_EQ_INT(3, rg.changed);
    rl_push(rl.clock, EV_PAD_DOWN, PAD_RIGHT, 0, 0);
    rg_frames(60);                          // held for a second
    rl_push(rl.clock, EV_PAD_UP, PAD_RIGHT, 0, 0);
    rg_frames(2);
    ASSERT_TRUE(rg.values[1] >= 50);
    ASSERT_EQ_INT(3 + rg.values[1] / 10, rg.changed);
    ASSERT_EQ_INT(1, rg.ring);
    rg_tap(PAD_UP);
    rg.changed = 0;
    rl_push(rl.clock, EV_PAD_DOWN, PAD_RIGHT, 0, 0);
    rg_frames(60);                          // a list stops at its end, too
    ASSERT_EQ_INT(2, rg.values[0]);
    ASSERT_EQ_INT(2, rg.changed);
    rl_push(rl.clock, EV_PAD_UP, PAD_RIGHT, 0, 0);
    rg_frames(2);
    rg_tap(PAD_RIGHT);
    ASSERT_EQ_INT(0, rg.values[0]);
    rg_done();
}

// Switched off, which is the default, Raylib is not asked about gamepads.
TEST(raylib_gamepad_off_is_not_looked_at) {
    for (int way = 0; way < 2; way++) {
        rg_init();
        if (way == 0) memset(&g_wlx_raylib_gamepad, 0, sizeof g_wlx_raylib_gamepad);
        else wlx_raylib_set_gamepad_nav(-1, (WLX_Gamepad_Nav_Opt){0});
        rl.pad_calls = 0;
        rg.helper = true;
        rl_push(rl.clock, EV_PAD_DOWN, PAD_DOWN, 0, 0);
        rl_push(rl.clock + 1.0, EV_STICK, 0, 0.0f, 1.0f);
        rl_push(rl.clock + 2.0, EV_KEY_DOWN, KEY_F, 0, 0);
        rl_push(rl.clock + 3.0, EV_OTHER, 0, 0, 0);
        double until = rl.clock + 3.0;
        while (rl.clock < until && rg.frames < 100) rg_frame();
        ASSERT_EQ_STR("F", rg.log);
        ASSERT_EQ_INT(0, rl.pad_calls);
        ASSERT_TRUE(rl.blocking_polls > 0);
        ASSERT_TRUE(rg.frames < 10);
        rg_done();
    }
}

// The times of the steps of a held direction, against a delay and an interval;
// a step comes with the first frame after its time.
static void rg_check_steps(double from, double delay, double interval, int steps) {
    ASSERT_EQ_INT(steps, rg.count);
    for (int i = 0; i < steps; i++) {
        double due = i == 0 ? 0.0 : delay + interval * (i - 1), at = rg.at[i] - from;
        ASSERT_TRUE(at >= due - 1e-6 && at <= due + 2.0 * RL_FRAME + 1e-6);
    }
}

TEST(raylib_gamepad_directions_repeat) {
    double from;
    for (int every = 0; every < 2; every++) {
        rg_init();
        rg.every = every != 0;
        from = rg_clear();
        rl_push(from, EV_PAD_DOWN, PAD_DOWN, 0, 0);
        rl_push(from + 0.93, EV_PAD_UP, PAD_DOWN, 0, 0);
        rg_frames(120);
        ASSERT_EQ_STR("Down Down~ Down~ Down~ Down~ Down~", rg.log);    // 0, .40, .52, .64, .76, .88
        rg_check_steps(from, 0.40, 0.12, 6);
        if (!every) rg_done();
    }
    rg.every = false;
    // The stick repeats as the D-pad does; other times.
    wlx_raylib_set_gamepad_nav(0, (WLX_Gamepad_Nav_Opt){ .repeat_delay = 0.2f, .repeat_interval = 0.05f });
    from = rg_clear();
    rl_push(from, EV_STICK, 0, -0.9f, 0.0f);
    rl_push(from + 0.45, EV_STICK, 0, 0.0f, 0.0f);
    rg_frames(60);
    ASSERT_EQ_STR("Left Left~ Left~ Left~ Left~ Left~", rg.log);
    rg_check_steps(from, 0.2, 0.05, 6);
    // A stall while it is held is one step, and the next is an interval away.
    wlx_raylib_set_gamepad_nav(0, (WLX_Gamepad_Nav_Opt){0});
    (void)rg_clear();
    rl_push(rl.clock, EV_PAD_DOWN, PAD_UP, 0, 0);
    rg_frames(2);
    ASSERT_EQ_STR("Up", rg.log);
    rl.clock += 2.0;
    from = rl.clock;
    rg_frames(6);
    ASSERT_EQ_STR("Up Up~", rg.log);
    rg_frames(4);
    ASSERT_EQ_STR("Up Up~ Up~", rg.log);
    ASSERT_TRUE(rg.at[2] - rg.at[1] >= 0.12 - 1e-6);
    // Two directions held: each repeats, one a frame.
    rl_push(rl.clock, EV_PAD_UP, PAD_UP, 0, 0);
    rg_frames(2);
    (void)rg_clear();
    rl_push(rl.clock, EV_PAD_DOWN, PAD_UP, 0, 0);
    rl_push(rl.clock, EV_PAD_DOWN, PAD_LEFT, 0, 0);
    rg_frames(28);
    ASSERT_EQ_STR("Up Left Up~ Left~", rg.log);
    ASSERT_TRUE(rg.at[3] > rg.at[2]);
    rg_done();
}

TEST(raylib_gamepad_presses_of_one_poll_are_frames) {
    rg_init();
    rl_push(rl.clock, EV_PAD_DOWN, PAD_A, 0, 0);
    rl_push(rl.clock, EV_PAD_DOWN, PAD_DOWN, 0, 0);
    PollInputEvents();
    rg_frame();
    ASSERT_EQ_STR("Down", rg.log);
    rg_frame();
    ASSERT_EQ_STR("Down Enter", rg.log);
    ASSERT_EQ_INT(1, rg.clicks);                // what the ring came to
    rg_done();
    // Beside typing: both arrive.
    rg_init();
    rl_push(rl.clock, EV_PAD_DOWN, PAD_DOWN, 0, 0);
    rl_push(rl.clock, EV_KEY_DOWN, KEY_F, 0, 0);
    rl_push(rl.clock, EV_CHAR, 'f', 0, 0);
    rg_frames(5);
    ASSERT_EQ_STR("F f Down", rg.log);
    rg_done();
}

TEST(raylib_gamepad_stick_is_one_direction) {
    // Turned from down to the right: one change, at or after the middle.
    rg_init();
    for (int deg = 0; deg <= 90; deg += 3) {
        float a = (float)deg * 3.14159265f / 180.0f;
        rl_push(rl.clock, EV_STICK, 0, 0.9f * sinf(a), 0.9f * cosf(a));
        rg_frame();
        if (deg == 45) ASSERT_EQ_STR("Down", rg.log);
    }
    rg_frame();
    ASSERT_EQ_STR("Down Right", rg.log);
    rg_done();
    // Held at the middle between two, trembling: the first one stays.
    rg_init();
    rl_push(rl.clock, EV_STICK, 0, 0.5f, -0.7f);
    rg_frame();
    for (int i = 0; i < 20; i++) {
        float d = (i & 1) ? 0.03f : -0.03f;
        rl_push(rl.clock, EV_STICK, 0, 0.6f + d, -0.6f + d);
        rg_frame();
    }
    ASSERT_EQ_STR("Up", rg.log);
    rg_done();
    // Trembling where a direction begins: one press. Back to the middle, it
    // can press again.
    static const float limits[] = { 0.0f, 0.8f };
    for (int i = 0; i < 2; i++) {
        float limit = i ? limits[i] : 0.5f;
        rg_init();
        wlx_raylib_set_gamepad_nav(0, (WLX_Gamepad_Nav_Opt){ .stick_threshold = limits[i] });
        rl_push(rl.clock, EV_STICK, 0, 0.0f, limit - 0.02f);
        rg_frames(3);
        ASSERT_EQ_STR("", rg.log);
        for (int j = 0; j < 20; j++) {
            rl_push(rl.clock, EV_STICK, 0, 0.0f, limit + ((j & 1) ? -0.02f : 0.02f));
            rg_frame();
        }
        ASSERT_EQ_STR("Down", rg.log);
        rl_push(rl.clock, EV_STICK, 0, 0.0f, limit * 0.7f);
        rg_frames(2);
        rl_push(rl.clock, EV_STICK, 0, 0.0f, -limit - 0.02f);
        rg_frames(2);
        ASSERT_EQ_STR("Down Up", rg.log);
        rg_done();
    }
}

// Modifiers held on the keyboard are not the gamepad's, and a repeat does not
// take them from a click, the wheel or a key: it waits for the frame after.
TEST(raylib_gamepad_and_modifiers) {
    rg_init();
    rl_push(rl.clock, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0);
    rl_push(rl.clock, EV_KEY_DOWN, KEY_LEFT_SHIFT, 0, 0);
    rg_frames(2);
    double from = rl.clock;
    rl_push(from, EV_PAD_DOWN, PAD_DOWN, 0, 0);
    rg_frames(30);
    ASSERT_EQ_STR("Down Down~", rg.log);
    rg_done();

    // What happens in the very frame the repeat is due in.
    static const struct { int kind, a; float x, y; const char *log; } with[] = {
        { EV_BUTTON_DOWN, MOUSE_BUTTON_LEFT, 0, 0, "Down C-click Down~" }, { EV_BUTTON_DOWN, MOUSE_BUTTON_RIGHT, 0, 0, "Down C-click Down~" },
        { EV_BUTTON_DOWN, MOUSE_BUTTON_MIDDLE, 0, 0, "Down C-click Down~" }, { EV_WHEEL, 0, 0, 1.0f, "Down C-wheel Down~" },
        { EV_WHEEL, 0, 1.0f, 0, "Down C-wheel Down~" }, { EV_KEY_DOWN, KEY_F, 0, 0, "Down C-F Down~" },
        { EV_CHAR, 'x', 0, 0, "Down C-x Down~" }, { EV_KEY_REPEAT, KEY_F, 0, 0, "Down C-F~ Down~" },
    };
    // And in the poll after it: nothing, the direction let go, the window sent
    // to the back.
    static const int then[] = { EV_OTHER, EV_PAD_UP, EV_FOCUS };
    for (int i = 0; i < 8; i++) {
        for (int next = 0; next < 3; next++) {
            rg_init();
            rl_push(rl.clock, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0);
            rg_frames(2);
            rl_push(rl.clock, EV_PAD_DOWN, PAD_DOWN, 0, 0);
            rg_frames(2);
            ASSERT_EQ_STR("Down", rg.log);
            double due = g_wlx_raylib_gamepad.next[WLX_RAYLIB_PAD_DOWN];
            while (rl.clock + RL_FRAME < due) rg_frame();
            // The poll at the end of this frame is the first after the time.
            rl_push(rl.clock + 0.5 * RL_FRAME, with[i].kind, with[i].a, with[i].x, with[i].y);
            rl_push(rl.clock + 1.5 * RL_FRAME, then[next], next == 1 ? PAD_DOWN : 0, 0, 0);
            rg_frames(5);
            // Let go or in the background, the step that waited does not come.
            char want[64];
            snprintf(want, sizeof want, "%s", with[i].log);
            if (next > 0) want[strlen(want) - strlen(" Down~")] = '\0';
            ASSERT_EQ_STR(want, rg.log);
            rg_done();
        }
    }
    // A key that repeats on the keyboard in every other frame does not stop it.
    rg_init();
    rl_push(rl.clock, EV_PAD_DOWN, PAD_DOWN, 0, 0);
    for (int i = 0; i < 44; i++) {
        if (i & 1) rl_push(rl.clock, EV_KEY_REPEAT, KEY_X, 0, 0);
        rg_frame();
    }
    ASSERT_EQ_STR("Down Down~ Down~ Down~", rg.log);
    rg_done();
}

// What is held as the gamepad comes into play does nothing until it is let go.
TEST(raylib_gamepad_held_from_before_does_nothing) {
    enum { ON, OTHER, PLUGGED, FRONT, REBOUND, WAYS };
    for (int way = 0; way < WAYS; way++) {
        for (int stick = 0; stick < 2; stick++) {
            rg_init();
            int pad = way == OTHER ? 1 : 0;
            if (way == ON) wlx_raylib_set_gamepad_nav(-1, (WLX_Gamepad_Nav_Opt){0});
            if (way == OTHER) rl.pads[1].there = true;
            if (way == PLUGGED) rl.pads[0].there = false;
            if (way == FRONT) rl_push(rl.clock, EV_FOCUS, 0, 0, 0);
            rg_frames(2);
            if (way == REBOUND) {
                // A press taken for the context bound before.
                rl.pads[0].down[PAD_DOWN] = true;
                PollInputEvents();
                (void)wlx_raylib_look_at_gamepad(false);
                ASSERT_EQ_INT(1, g_wlx_raylib_gamepad.press_count);
                WLX_Backend mock = rg.ctx.backend;
                wlx_context_init_raylib(&rg.ctx);
                rg.ctx.backend = mock;
            }
            if (stick) rl.pads[pad].y = 1.0f; else rl.pads[pad].down[PAD_DOWN] = true;
            rl.pads[pad].down[PAD_A] = true;
            if (way != REBOUND) rg_frames(2);
            if (way == ON) wlx_raylib_set_gamepad_nav(0, (WLX_Gamepad_Nav_Opt){0});
            if (way == OTHER) wlx_raylib_set_gamepad_nav(1, (WLX_Gamepad_Nav_Opt){0});
            if (way == PLUGGED) rl.pads[0].there = true;
            if (way == FRONT) rl_push(rl.clock, EV_FOCUS, 1, 0, 0);
            for (int i = 0; i < 60; i++) {
                rg_frame();
                wlx_raylib_set_gamepad_nav(pad, (WLX_Gamepad_Nav_Opt){0});      // in every frame: starts nothing over
            }
            ASSERT_EQ_STR("", rg.log);
            rl.pads[pad].y = 0.0f;
            rl.pads[pad].down[PAD_DOWN] = rl.pads[pad].down[PAD_A] = false;
            rg_frames(2);
            rl.pads[pad].down[PAD_A] = true;
            rg_frames(2);
            rl.pads[pad].down[PAD_DOWN] = true;
            rg_frames(2);
            ASSERT_EQ_STR("Enter Down", rg.log);
            rg_done();
        }
    }
    // A stick that rests short of the threshold is not held, whatever it did
    // before: past the threshold it presses.
    for (int way = 0; way < 2; way++) {
        rg_init();
        if (way == 0) {
            wlx_zero_struct(g_wlx_raylib_gamepad);      // as at start-up
        } else {
            rl.pads[0].y = 1.0f;
            rg_frames(2);
            rl_push(rl.clock, EV_FOCUS, 0, 0, 0);
            rg_frames(2);
        }
        rl.pads[0].y = 0.45f;
        rg_frames(2);
        wlx_raylib_set_gamepad_nav(0, (WLX_Gamepad_Nav_Opt){0});
        rl_push(rl.clock, EV_FOCUS, 1, 0, 0);
        rg_frames(3);
        ASSERT_EQ_STR(way == 0 ? "" : "Down", rg.log);
        rl.pads[0].y = 0.6f;
        rg_frames(3);
        ASSERT_EQ_STR(way == 0 ? "Down" : "Down Down", rg.log);
        rg_done();
    }
    // In the background nothing counts, a repeat that was due included.
    rg_init();
    rl_push(rl.clock, EV_PAD_DOWN, PAD_DOWN, 0, 0);
    rg_frames(2);
    rl_push(rl.clock, EV_FOCUS, 0, 0, 0);
    rg_frames(60);
    rg_tap(PAD_A);
    rl_push(rl.clock, EV_FOCUS, 1, 0, 0);
    rg_frames(60);
    ASSERT_EQ_STR("Down", rg.log);
    rg_done();
    // Unplugged for good, it is quiet, and so is a number no gamepad has.
    rg_init();
    rl_push(rl.clock, EV_PAD_DOWN, PAD_DOWN, 0, 0);
    rg_frames(2);
    rl.pads[0].there = false;
    rg_frames(60);
    wlx_raylib_set_gamepad_nav(7, (WLX_Gamepad_Nav_Opt){0});
    rl.pads[0].there = true;
    rg_frames(60);
    ASSERT_EQ_STR("Down", rg.log);
    rg_done();
}

// A button, a D-pad direction or the stick of gamepad 0, held or not.
static void rg_hold(int what, bool down) {
    if (what == PAD_STICK) rl.pads[0].y = down ? 1.0f : 0.0f;
    else rl.pads[0].down[what] = down;
}

// Raylib reads the gamepad at the start of a poll and may then wait in it for
// the window: a button that went down meanwhile looks as if it was up when the
// window came to the front, and pressed a poll later. As the program starts it
// has not read the gamepad at all.
TEST(raylib_gamepad_held_through_a_blocking_wait_does_nothing) {
    static const struct { int what; const char *key; } held[] = {
        { PAD_A, "Enter" }, { PAD_DOWN, "Down" }, { PAD_STICK, "Down" }, { PAD_L1, "S-Tab" },
    };
    enum { TO_FRONT, START_UP, WAYS };
    for (int i = 0; i < 4 * WAYS * 2; i++) {
        int way = i / 4 % WAYS, what = held[i % 4].what;
        rg_init();
        rg.helper = i >= 4 * WAYS || way == TO_FRONT;
        double from = rl.clock;
        if (way == TO_FRONT) {
            rl_push(from, EV_FOCUS, 0, 0, 0);
            if (what == PAD_STICK) rl_push(from + 1.0, EV_STICK, 0, 0.0f, 1.0f);
            else rl_push(from + 1.0, EV_PAD_DOWN, what, 0, 0);
            rl_push(from + 2.0, EV_FOCUS, 1, 0, 0);
            while (rl.clock < from + 1.5) rg_frame();
            ASSERT_TRUE(rl.blocking_polls > 0);
        } else {
            rl_reset();
            wlx_zero_struct(g_wlx_raylib_gamepad);
            rl.pads[0].there = true;
            rg_hold(what, true);
            wlx_raylib_set_gamepad_nav(0, (WLX_Gamepad_Nav_Opt){0});
        }
        rg_frames(12);
        ASSERT_EQ_STR("", rg.log);
        ASSERT_EQ_INT(0, rg.clicks);
        rg_hold(what, false);
        rg_frames(3);
        rg_hold(what, true);
        rg_frames(3);
        ASSERT_EQ_STR(held[i % 4].key, rg.log);
        rg_done();
    }
    // Nothing held, the first press after that counts, also while nothing is
    // drawn in between.
    rg_init();
    rl_push(rl.clock, EV_FOCUS, 0, 0, 0);
    rg_frames(3);
    rg.helper = true;
    double from = rl.clock;
    rl_push(from + 1.0, EV_FOCUS, 1, 0, 0);
    rl_push(from + 1.1, EV_PAD_DOWN, PAD_A, 0, 0);
    rl_push(from + 1.2, EV_PAD_UP, PAD_A, 0, 0);
    while (rl.clock < from + 1.4) rg_frame();
    ASSERT_EQ_STR("Enter", rg.log);
    rg_done();
}

// A program that polls without calling the adapter, a game with its menu shut:
// a button pressed meanwhile and still held is no press of the menu, as a key
// is none.
TEST(raylib_gamepad_held_while_nobody_looked_does_nothing) {
    static const int buttons[] = { PAD_A, PAD_B, PAD_DOWN, PAD_R1 };
    static const char *const keys[] = { "Enter", "Escape", "Down", "Tab" };
    for (int i = 0; i < 4; i++) {
        rg_init();
        rg_frames(2);
        for (int poll = 0; poll < 60; poll++) {
            if (poll == 20) { rl.pads[0].down[buttons[i]] = true; rl.key_down[KEY_F] = true; }
            PollInputEvents();
        }
        rg_frames(60);
        ASSERT_EQ_STR("", rg.log);
        rl.pads[0].down[buttons[i]] = false;
        rg_frames(2);
        rl.pads[0].down[buttons[i]] = true;
        rg_frames(2);
        ASSERT_EQ_STR(keys[i], rg.log);
        rg_done();
    }
    // A slow frame is no such time: what was pressed in it arrives.
    rg_init();
    rl_push(rl.clock + 1.0, EV_PAD_DOWN, PAD_A, 0, 0);
    rl.clock += 3.0;
    rg_frames(3);
    ASSERT_EQ_STR("Enter", rg.log);
    rg_done();
}

// A press waits for a frame in which no key, click or wheel turn could need the
// modifiers held on the keyboard.
TEST(raylib_gamepad_press_leaves_the_modifiers_to_a_click) {
    static const struct { int kind, a; float x, y; const char *log; } with[] = {
        { EV_BUTTON_DOWN, MOUSE_BUTTON_LEFT, 0, 0, "C-click" }, { EV_BUTTON_DOWN, MOUSE_BUTTON_RIGHT, 0, 0, "C-click" },
        { EV_BUTTON_DOWN, MOUSE_BUTTON_MIDDLE, 0, 0, "C-click" }, { EV_WHEEL, 0, 0, 1.0f, "C-wheel" },
        { EV_WHEEL, 0, 1.0f, 0, "C-wheel" }, { EV_KEY_DOWN, KEY_F, 0, 0, "C-F" }, { EV_KEY_REPEAT, KEY_F, 0, 0, "C-F~" },
    };
    for (int i = 0; i < 7; i++) {
        for (int helper = 0; helper < 2; helper++) {
            rg_init();
            rg.helper = helper != 0;
            rl_push(rl.clock, EV_KEY_DOWN, KEY_LEFT_CONTROL, 0, 0);
            rg_frame();
            double at = rl.clock;
            rl_push(at, EV_PAD_DOWN, PAD_L1, 0, 0);
            rl_push(at, EV_PAD_DOWN, PAD_A, 0, 0);
            rl_push(at, with[i].kind, with[i].a, with[i].x, with[i].y);
            rl_push(at + 1.0, EV_OTHER, 0, 0, 0);
            rg_frames(5);
            char want[64];
            snprintf(want, sizeof want, "%s Enter S-Tab", with[i].log);
            ASSERT_EQ_STR(want, rg.log);
            // Each in the frame after the one before, the wait included.
            ASSERT_TRUE(rg.at[2] - rg.at[0] < 2.5 * RL_FRAME);
            rg_done();
        }
    }
    // What still waits as the gamepad is switched off, or the window goes to
    // the back, does not come.
    for (int way = 0; way < 2; way++) {
        rg_init();
        rl_push(rl.clock, EV_PAD_DOWN, PAD_DOWN, 0, 0);
        rl_push(rl.clock, EV_PAD_DOWN, PAD_A, 0, 0);
        PollInputEvents();
        rg_frame();
        if (way == 0) wlx_raylib_set_gamepad_nav(-1, (WLX_Gamepad_Nav_Opt){0});
        else rl.focused = false;
        rg_frames(4);
        ASSERT_EQ_STR("Down", rg.log);
        rg_done();
    }
}

// The threshold goes up to 1, which the stick reaches; more counts as 1.
TEST(raylib_gamepad_stick_threshold_of_one) {
    const float limits[] = { 1.0f, 3.0f, INFINITY };
    for (int i = 0; i < 3; i++) {
        rg_init();
        wlx_raylib_set_gamepad_nav(0, (WLX_Gamepad_Nav_Opt){ .stick_threshold = limits[i] });
        rl_push(rl.clock, EV_STICK, 0, 0.0f, 0.97f);
        rg_frames(3);
        ASSERT_EQ_STR("", rg.log);
        rl_push(rl.clock, EV_STICK, 0, 0.0f, 1.0f);
        rg_frames(3);
        ASSERT_EQ_STR("Down", rg.log);
        rg_done();
    }
}

// The wait looks at the gamepad while there is one to look at, and blocks, as
// it always did, while there is none.
TEST(raylib_wait_watches_the_gamepad) {
    enum { WATCHED, SCHEDULED, OFF, AWAY, BACK, UNPLUGGED, CASES };
    for (int c = 0; c < CASES; c++) {
        rg_init();
        if (c == SCHEDULED) rg.request = 2.0f;
        if (c == OFF) wlx_raylib_set_gamepad_nav(-1, (WLX_Gamepad_Nav_Opt){0});
        if (c == AWAY) rl.pads[0].there = false;
        if (c == BACK) rl.focused = false;
        rg_frames(6);
        ASSERT_TRUE(wlx_frame_delay(&rg.ctx) != 0.0f);
        rg.helper = true;
        double from = rg_clear();
        rl.blocking_polls = 0;
        int polls = rl.polls;
        if (c == UNPLUGGED) rl_push(from + 0.5, EV_PAD_THERE, 0, 0, 0);
        rl_push(from + 1.0, EV_PAD_DOWN, PAD_DOWN, 0, 0);
        rl_push(from + 1.5, EV_PAD_UP, PAD_DOWN, 0, 0);
        rl_push(from + 3.0, EV_KEY_DOWN, KEY_F, 0, 0);          // ends the last wait
        while (rl.clock < from + 1.9 && rg.frames < 100) rg_frame();
        ASSERT_FALSE(rl.event_waiting);
        ASSERT_TRUE(rg.frames < 12);
        if (c <= SCHEDULED) {
            // A press and one repeat, each within a slice of its time.
            ASSERT_EQ_STR("Down Down~", rg.log);
            ASSERT_TRUE(rg.at[0] - from >= 1.0 && rg.at[0] - from < 1.0 + 1.5 / 240.0);
            ASSERT_TRUE(rg.at[1] - rg.at[0] >= 0.4 - 1e-6 && rg.at[1] - rg.at[0] < 0.4 + 1.5 / 240.0);
            ASSERT_EQ_INT(0, rl.blocking_polls);
        } else {
            ASSERT_EQ_STR("", rg.log);
            ASSERT_TRUE(rl.blocking_polls > 0);
            if (c != UNPLUGGED) ASSERT_TRUE(rl.polls - polls < 10);
        }
        rg_done();
    }
    // With nothing scheduled it comes back once a second all the same: Raylib
    // does not tell that the window was uncovered. The blocking wait ends then.
    for (int there = 0; there < 2; there++) {
        rg_init();
        rl.pads[0].there = there != 0;
        rg_frames(6);
        rg.helper = true;
        double from = rg_clear();
        rl_push(from + 3.5, EV_OTHER, 0, 0, 0);
        rl_push(from + 10.0, EV_OTHER, 0, 0, 0);
        while (rl.clock < from + 3.4) rg_frame();
        ASSERT_TRUE(there ? rg.frames >= 3 && rg.frames <= 5 : rg.frames <= 2);
        rg_done();
    }
    // A repeat that has to wait for a frame does not find the loop asleep.
    rg_init();
    rg.helper = true;
    rl_push(rl.clock, EV_PAD_DOWN, PAD_DOWN, 0, 0);
    PollInputEvents();
    rg_frame();
    double due = g_wlx_raylib_gamepad.next[WLX_RAYLIB_PAD_DOWN];
    rl_push(due + 0.001, EV_WHEEL, 0, 0, 1.0f);
    rl_push(due + 0.2, EV_KEY_DOWN, KEY_F, 0, 0);               // ends the last wait
    while (rl.clock < due + 0.1 && rg.frames < 100) rg_frame();
    ASSERT_EQ_STR("Down wheel Down~", rg.log);
    ASSERT_TRUE(rg.at[2] - rg.at[1] < 1.5 * RL_FRAME);
    rg_done();
}

SUITE(adapter_raylib) {
    RUN_TEST(raylib_clipboard_get_is_capped);
    RUN_TEST(raylib_presses_keep_the_modifiers_they_were_made_with);
    RUN_TEST(raylib_modifier_let_go_in_the_poll_of_a_later_press_counts);
    RUN_TEST(raylib_wait_keeps_presses_and_returns_for_a_carried_one);
    RUN_TEST(raylib_wait_returns_at_once_while_a_press_is_carried);
    RUN_TEST(raylib_wait_returns_at_once_while_text_is_held_back);
    RUN_TEST(raylib_a_press_past_the_queue_is_read_from_its_edge);
    RUN_TEST(raylib_text_over_several_polls_waits_up_to_a_frames_text);
    RUN_TEST(raylib_rebind_forgets_taken_presses);
    RUN_TEST(raylib_text_typed_in_a_later_poll_waits_with_a_waiting_press);
    RUN_TEST(raylib_presses_the_application_took_are_read_from_the_key_state);
    RUN_TEST(raylib_a_polls_text_is_cut_by_the_keys_that_typed_it);
    RUN_TEST(raylib_presses_inside_one_poll_keep_their_order);
    RUN_TEST(raylib_rounded_outline_lies_inside_the_rect);
    RUN_TEST(raylib_rounded_outline_too_thick_fills);
    RUN_TEST(raylib_outlines_cover_their_pixels_once);
    RUN_TEST(raylib_rounded_fill_and_outline_share_the_segment_count);
    RUN_TEST(raylib_font_example_loads_one_size_with_rounded_widths);
    RUN_TEST(raylib_font_example_draws_every_letter_on_whole_pixels);
    RUN_TEST(raylib_text_places_glyphs_like_draw_text_ex);
    RUN_TEST(raylib_text_looks_a_codepoint_up_once);
    RUN_TEST(raylib_text_table_follows_a_font_changed_in_place);
    RUN_TEST(raylib_text_missing_codepoint_is_not_remembered);
    RUN_TEST(raylib_text_codepoint_above_the_table_is_searched);
    RUN_TEST(raylib_text_hands_line_breaks_and_bad_fonts_to_raylib);
    RUN_TEST(raylib_text_starts_on_a_device_pixel);
    RUN_TEST(raylib_text_on_the_device_grid_stays);
    RUN_TEST(raylib_text_without_a_texture_uses_the_default_font);
    RUN_TEST(raylib_text_more_fonts_than_tables);
    RUN_TEST(raylib_text_cache_clear_releases_the_tables);
    RUN_TEST(raylib_text_advances_share_the_table);
    RUN_TEST(raylib_frame_hook_counts_each_frame_for_the_cache);
    RUN_TEST(raylib_text_cache_clear_drops_the_measurements);
    RUN_TEST(raylib_text_cache_key_tells_font_size_and_spacing_apart);
    RUN_TEST(raylib_text_cache_clears_when_the_text_environment_changes);
    RUN_TEST(raylib_text_cache_keeps_a_space_in_many_sizes);
    RUN_TEST(raylib_wait_blocks_until_an_event);
    RUN_TEST(raylib_wait_keeps_typed_text);
    RUN_TEST(raylib_wait_keeps_edges);
    RUN_TEST(raylib_wait_ends_on_every_edge);
    RUN_TEST(raylib_wait_ends_on_the_watch_edges);
    RUN_TEST(raylib_wait_keeps_resize_and_close);
    RUN_TEST(raylib_wait_ends_on_focus_and_scale);
    RUN_TEST(raylib_wait_returns_when_the_delay_passes);
    RUN_TEST(raylib_wait_leaves_the_frame_poll_alone);
    RUN_TEST(raylib_frame_time_covers_the_wait);
    RUN_TEST(raylib_frame_time_stays_real_when_the_helper_is_skipped);
    RUN_TEST(raylib_frame_time_is_raylibs_without_the_helper);
    RUN_TEST(raylib_gamepad_presses_keys);
    RUN_TEST(raylib_gamepad_works_a_stepper);
    RUN_TEST(raylib_gamepad_off_is_not_looked_at);
    RUN_TEST(raylib_gamepad_directions_repeat);
    RUN_TEST(raylib_gamepad_presses_of_one_poll_are_frames);
    RUN_TEST(raylib_gamepad_stick_is_one_direction);
    RUN_TEST(raylib_gamepad_and_modifiers);
    RUN_TEST(raylib_gamepad_held_from_before_does_nothing);
    RUN_TEST(raylib_gamepad_held_through_a_blocking_wait_does_nothing);
    RUN_TEST(raylib_gamepad_held_while_nobody_looked_does_nothing);
    RUN_TEST(raylib_gamepad_press_leaves_the_modifiers_to_a_click);
    RUN_TEST(raylib_gamepad_stick_threshold_of_one);
    RUN_TEST(raylib_wait_watches_the_gamepad);
}

int main(void) {
    RUN_SUITE(adapter_raylib);
    return test_summary();
}
