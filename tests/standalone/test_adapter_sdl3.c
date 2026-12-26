// test_adapter_sdl3.c - the SDL3 adapter driven headless, on SDL's
// offscreen video driver and software renderer (set through SDL hints, so
// the binary needs no environment): what it draws, read back from the
// render target, how it keeps its session and its composition state, and
// its SDL_ttf text path. Its own binary (`make test-sdl3`), since SDL3 is an
// optional dependency. Built with SDL_ttf, as every SDL3 target is: the
// default font still takes the adapter's debug-font path, and the SDL_ttf
// section opens demos/assets/DejaVuSans.ttf (run from the repository root).
// Built with WLX_PERF, so the text cache tests can read the adapter's
// counters.

#define WLX_PERF
#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#include <SDL3_ttf/SDL_ttf.h>
#include "wollix_sdl3.h"
// The adapter keeps its timing macros to itself.
#if defined(WLX_SDL3_SCOPE_BEGIN) || defined(WLX_SDL3_SCOPE_END) || defined(WLX_SDL3_PERF_INC)
#error "the adapter header leaks its timing macros"
#endif
#include "tests.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// ============================================================================
// Fixture
// ============================================================================

static float sa_scale;        // > 0 forces the adapter's device scale for the frame
static int   sa_click = -1;   // >= 0 puts the mouse at (sa_mouse_x, 30), pressed when 1
static int   sa_mouse_x = 100;

static void sa_input(WLX_Context *ctx) {
    wlx_process_sdl3_input(ctx);
    if (sa_scale > 0.0f) g_wlx_sdl3.scale = sa_scale;
    if (sa_click >= 0) {
        ctx->input.mouse_x = sa_mouse_x;
        ctx->input.mouse_y = 30;
        ctx->input.mouse_down = ctx->input.mouse_clicked = sa_click != 0;
    }
}

// The hints go before every SDL_Init: SDL_Quit resets them.
static bool sa_init(void) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    return SDL_Init(SDL_INIT_VIDEO);
}

static SDL_Window *sa_open(int w, int h) {
    SDL_Window *win = SDL_CreateWindow("wollix adapter test", w, h, 0);
    if (win != NULL && SDL_CreateRenderer(win, NULL) == NULL) {
        SDL_DestroyWindow(win);
        return NULL;
    }
    return win;
}

static void sa_close(SDL_Window *win) {
    SDL_DestroyRenderer(SDL_GetRenderer(win));
    SDL_DestroyWindow(win);
}

static void sa_clear(SDL_Window *win) {
    SDL_Renderer *r = SDL_GetRenderer(win);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
}

// Device pixels of a pure red run along one row, from x0, of the render
// target.
static int sa_red_run(SDL_Window *win, int x0, int y, int max) {
    SDL_Rect row = { x0, y, max, 1 };
    SDL_Surface *s = SDL_RenderReadPixels(SDL_GetRenderer(win), &row);
    if (s == NULL) return -1;
    SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (c == NULL) return -1;
    const Uint8 *p = (const Uint8 *)c->pixels;
    int n = 0;
    while (n < max && p[n * 4] > 200 && p[n * 4 + 1] < 60 && p[n * 4 + 2] < 60) n++;
    SDL_DestroySurface(c);
    return n;
}

// Red pixels anywhere on one row of the render target.
static int sa_red_count(SDL_Window *win, int y, int width) {
    SDL_Rect row = { 0, y, width, 1 };
    SDL_Surface *s = SDL_RenderReadPixels(SDL_GetRenderer(win), &row);
    if (s == NULL) return -1;
    SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (c == NULL) return -1;
    const Uint8 *p = (const Uint8 *)c->pixels;
    int n = 0;
    for (int i = 0; i < width; i++)
        if (p[i * 4] > 200 && p[i * 4 + 1] < 60 && p[i * 4 + 2] < 60) n++;
    SDL_DestroySurface(c);
    return n;
}

// A region of the render target as RGBA32 bytes, into out (w * h * 4).
static bool sa_read(SDL_Window *win, SDL_Rect r, Uint8 *out) {
    SDL_Surface *s = SDL_RenderReadPixels(SDL_GetRenderer(win), &r);
    if (s == NULL) return false;
    SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (c == NULL) return false;
    for (int y = 0; y < r.h; y++)
        memcpy(out + (size_t)y * (size_t)r.w * 4, (const Uint8 *)c->pixels + (size_t)y * (size_t)c->pitch,
               (size_t)r.w * 4);
    SDL_DestroySurface(c);
    return true;
}

// The left border, in device pixels, of a label filling the window's top
// 60 units with a 4-unit red border at `roundness`, drawn at `scale`.
static int sa_border_px(SDL_Window *win, WLX_Context *ctx, float roundness, float scale) {
    sa_scale = scale;
    sa_clear(win);
    wlx_begin(ctx, wlx_sdl3_root_rect(), sa_input);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    wlx_label(ctx, "", .height = 60, .border_width = 4, .border_color = { 255, 0, 0, 255 },
              .back_color = { 0, 0, 1, 255 }, .roundness = roundness);
    wlx_layout_end(ctx);
    wlx_end(ctx);
    int px = sa_red_run(win, 0, (int)(30.0f * scale), 40);
    sa_scale = 0.0f;
    return px;
}

// ============================================================================
// Drawing
// ============================================================================

// A sharp border keeps the width a rounded one has: 4 units are 4 device
// pixels at scale 1 and 8 at scale 2, whatever the roundness.
TEST(sdl3_outline_honours_thickness) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    ASSERT_EQ_INT(4, sa_border_px(win, ctx, 0.0f, 1.0f));
    ASSERT_EQ_INT(8, sa_border_px(win, ctx, 0.0f, 2.0f));
    ASSERT_EQ_INT(4, sa_border_px(win, ctx, 0.3f, 1.0f));
    ASSERT_EQ_INT(8, sa_border_px(win, ctx, 0.3f, 2.0f));
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// A thick diagonal line (a check mark's stroke) is as thick as asked: a
// 6-unit 45-degree line crosses a row over about 6 * sqrt(2) pixels.
TEST(sdl3_diagonal_line_honours_thickness) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    sa_clear(win);
    ctx->backend.draw_line(20.0f, 10.0f, 80.0f, 70.0f, 6.0f, (WLX_Color){ 255, 0, 0, 255 },
        ctx->backend.user);
    int across = sa_red_count(win, 40, 200);
    ASSERT_TRUE(across >= 7 && across <= 10);
    // A thin diagonal stays one pixel.
    sa_clear(win);
    ctx->backend.draw_line(20.0f, 10.0f, 80.0f, 70.0f, 1.0f, (WLX_Color){ 255, 0, 0, 255 },
        ctx->backend.user);
    ASSERT_TRUE(sa_red_count(win, 40, 200) <= 2);
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// What one white stroke leaves in a 160 px square of the render target: the
// pixels it lit, the brightest, those outside its 40-unit box at 12,12, and the
// value at the box's centre.
typedef struct { int lit, top, outside, centre; } SA_Mark;
typedef enum { SA_SQUARE, SA_ROUNDED, SA_CIRCLE, SA_LINE } SA_Shape;

static SA_Mark sa_mark(SDL_Window *win, WLX_Context *ctx, SA_Shape shape, float thick, float scale) {
    enum { N = 160 };
    static Uint8 px[N * N * 4];
    WLX_Rect box = { 12, 12, 40, 40 };
    WLX_Color white = { 255, 255, 255, 255 };
    SA_Mark m = { 0, 0, 0, 0 };
    sa_scale = scale;
    sa_clear(win);
    wlx_begin(ctx, wlx_sdl3_root_rect(), sa_input);
    if (shape == SA_SQUARE)  wlx_draw_rect_lines(ctx, box, thick, white);
    if (shape == SA_ROUNDED) wlx_draw_rect_rounded_lines(ctx, box, 0.5f, 32, thick, white);
    if (shape == SA_CIRCLE)  wlx_draw_rect_rounded_lines(ctx, box, 1.0f, 32, thick, white);
    if (shape == SA_LINE)    wlx_draw_line(ctx, 12, 32, 52, 32, thick, white);
    wlx_end(ctx);
    sa_scale = 0.0f;
    if (!sa_read(win, (SDL_Rect){ 0, 0, N, N }, px)) return (SA_Mark){ -1, -1, -1, -1 };
    float lo = box.x * scale, hi = (box.x + box.w) * scale;
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        int v = px[(y * N + x) * 4];
        if (v == 0) continue;
        m.lit++;
        if (v > m.top) m.top = v;
        if ((float)x < lo || (float)x >= hi || (float)y < lo || (float)y >= hi) m.outside++;
    }
    int c = (int)(32.0f * scale);
    m.centre = px[(c * N + c) * 4];
    return m;
}

// An outline of any thickness on the device: nothing at 0, 1 px and half as
// bright at 0.5, and at half its box or more the box filled to the edge and no
// further. In between a rounded one is as thick as asked, thicker than its
// corner's radius (10 units here) included.
TEST(sdl3_outline_of_any_thickness) {
    SDL_Window *win = sa_open(200, 200);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    const float pi = 3.14159265f;
    for (int s = 1; s <= 2; s++) {
        float scale = (float)s, area = scale * scale;
        for (SA_Shape shape = SA_SQUARE; shape <= SA_CIRCLE; shape++) {
            float r = shape == SA_SQUARE ? 0.0f : shape == SA_ROUNDED ? 10.0f : 20.0f;
            float whole = 1600.0f - (4.0f - pi) * r * r;
            static const float thick[] = { 2.0f, 8.0f, 12.0f, 15.0f, 18.0f, 20.0f, 30.0f, 50.0f };
            for (int i = 0; i < 8; i++) {
                float t = thick[i], in = t < 20.0f ? 40.0f - 2.0f * t : 0.0f, ri = r > t ? r - t : 0.0f;
                float hole = in * in - (4.0f - pi) * ri * ri;
                SA_Mark m = sa_mark(win, ctx, shape, t, scale);
                float off = fabsf((float)m.lit / area - (whole - hole)) / whole;
                if (off > 0.03f) printf("    shape %d, %g thick, scale %d: %d px\n", shape, (double)t, s, m.lit);
                ASSERT_TRUE(off <= 0.03f);
                ASSERT_EQ_INT(0, m.outside);
                ASSERT_EQ_INT(255, m.top);
                ASSERT_EQ_INT(t >= 20.0f ? 255 : 0, m.centre);
            }
            SA_Mark one = sa_mark(win, ctx, shape, 1.0f, scale), half = sa_mark(win, ctx, shape, 0.5f, scale);
            ASSERT_EQ_INT(one.lit, half.lit);
            ASSERT_EQ_INT(255, one.top);
            ASSERT_TRUE(half.top >= 126 && half.top <= 130);
            ASSERT_EQ_INT(0, sa_mark(win, ctx, shape, 0.0f, scale).lit);
            ASSERT_EQ_INT(0, sa_mark(win, ctx, shape, -3.0f, scale).lit);
        }
        SA_Mark one = sa_mark(win, ctx, SA_LINE, 1.0f, scale), half = sa_mark(win, ctx, SA_LINE, 0.5f, scale);
        ASSERT_TRUE(one.lit > 0);
        ASSERT_EQ_INT(one.lit, half.lit);
        ASSERT_TRUE(half.top >= 126 && half.top <= 130);
        ASSERT_EQ_INT(0, sa_mark(win, ctx, SA_LINE, 0.0f, scale).lit);
    }
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// A negative source height draws the rows bottom up, of the whole texture, of a
// part of it, and tinted; the next upright one is upright again.
TEST(sdl3_texture_flips_with_a_negative_source_height) {
    SDL_Window *win = sa_open(200, 200);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    static const Uint8 band[4][3] = { { 200, 40, 40 }, { 40, 200, 40 }, { 40, 40, 200 }, { 200, 200, 40 } };
    Uint8 texels[8 * 8 * 4];
    for (int i = 0; i < 64; i++) {
        memcpy(&texels[i * 4], band[i / 16], 3);
        texels[i * 4 + 3] = 255;
    }
    SDL_Texture *tex = SDL_CreateTexture(SDL_GetRenderer(win), SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 8, 8);
    ASSERT_TRUE(tex != NULL);
    SDL_UpdateTexture(tex, NULL, texels, 8 * 4);
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
    WLX_Texture texture = { .handle = (uintptr_t)tex, .width = 8, .height = 8 };
    static const struct { WLX_Rect src; WLX_Color tint; int bands[4]; } t[] = {
        { { 0, 0, 8, -8 }, { 255, 255, 255, 255 }, { 3, 2, 1, 0 } },
        { { 0, 2, 8, -4 }, { 255, 255, 255, 255 }, { 2, 2, 1, 1 } },
        { { 0, 0, 8, -8 }, { 128, 255, 64, 255 },  { 3, 2, 1, 0 } },
        { { 0, 0, 8, 8 },  { 255, 255, 255, 255 }, { 0, 1, 2, 3 } },
    };
    static const float scales[] = { 1.0f, 1.5f, 2.0f };
    for (int s = 0; s < 3; s++) {
        sa_scale = scales[s];
        sa_clear(win);
        wlx_begin(ctx, wlx_sdl3_root_rect(), sa_input);
        for (int i = 0; i < 4; i++)
            wlx_draw_texture(ctx, texture, t[i].src, (WLX_Rect){ 4.0f + 24.0f * (float)i, 12, 20, 40 }, t[i].tint);
        wlx_end(ctx);
        for (int i = 0; i < 4; i++) for (int b = 0; b < 4; b++) {
            Uint8 px[4];
            SDL_Rect at = { (int)((14.0f + 24.0f * (float)i) * scales[s]), (int)((17.0f + 10.0f * (float)b) * scales[s]), 1, 1 };
            ASSERT_TRUE(sa_read(win, at, px));
            const Uint8 *c = band[t[i].bands[b]];
            ASSERT_TRUE(abs(px[0] - c[0] * t[i].tint.r / 255) <= 2);
            ASSERT_TRUE(abs(px[1] - c[1] * t[i].tint.g / 255) <= 2);
            ASSERT_TRUE(abs(px[2] - c[2] * t[i].tint.b / 255) <= 2);
        }
    }
    sa_scale = 0.0f;
    SDL_DestroyTexture(tex);
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// A span cut out of a longer string measures and draws exactly as the
// whole short string does: the adapter reads len bytes, never past them.
// (No SDL_ttf here: the debug-font path.)
TEST(sdl3_text_span_matches_the_whole_string) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    WLX_Backend *b = &ctx->backend;
    WLX_Text_Style style = { .font = WLX_FONT_DEFAULT, .font_size = 16,
                             .color = { 255, 255, 255, 255 } };
    float lw = 0, lh = 0, sw = 0, sh = 0;
    b->measure_text("Hello", 5, style, &lw, &lh, b->user);
    b->measure_text("Hello, world", 5, style, &sw, &sh, b->user);
    ASSERT_EQ_F(lw, sw, 0.0f);
    ASSERT_EQ_F(lh, sh, 0.0f);
    ASSERT_TRUE(lw > 0.0f);
    b->measure_text("", 0, style, &lw, &lh, b->user);
    b->measure_text("x", 0, style, &sw, &sh, b->user);
    ASSERT_EQ_F(lw, sw, 0.0f);
    ASSERT_EQ_F(lh, sh, 0.0f);

    enum { W = 120, H = 24 };
    static Uint8 whole[W * H * 4], slice[W * H * 4];
    SDL_Rect r = { 0, 0, W, H };
    sa_clear(win);
    b->draw_text("Hello", 5, 4.0f, 4.0f, style, b->user);
    ASSERT_TRUE(sa_read(win, r, whole));
    sa_clear(win);
    b->draw_text("Hello, world", 5, 4.0f, 4.0f, style, b->user);
    ASSERT_TRUE(sa_read(win, r, slice));
    ASSERT_TRUE(memcmp(whole, slice, sizeof whole) == 0);
    int lit = 0;
    for (int i = 0; i < W * H; i++) lit += whole[i * 4] > 128;
    ASSERT_TRUE(lit > 0);
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// ============================================================================
// Session
// ============================================================================

// One frame of a window-high inputbox under the mouse.
static void sa_field_frame(WLX_Context *ctx, char *buf, size_t cap) {
    wlx_begin(ctx, wlx_sdl3_root_rect(), sa_input);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    wlx_inputbox(ctx, NULL, buf, cap, .height = 60);
    wlx_layout_end(ctx);
    wlx_end(ctx);
}

// A context re-bound to a replacement window keeps its focused field's
// text input: the adapter forgets the old window, and the core hands the
// unchanged anchor to the new one.
TEST(sdl3_rebound_context_restarts_text_input) {
    SDL_Window *a = sa_open(200, 100);
    ASSERT_TRUE(a != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, a, SDL_GetRenderer(a));
    char buf[64] = "";
    sa_click = 0; sa_field_frame(ctx, buf, sizeof buf);
    sa_click = 1; sa_field_frame(ctx, buf, sizeof buf);
    sa_click = 0; sa_field_frame(ctx, buf, sizeof buf);
    sa_field_frame(ctx, buf, sizeof buf);
    ASSERT_TRUE(SDL_TextInputActive(a));
    sa_close(a);

    SDL_Window *b = sa_open(200, 100);
    ASSERT_TRUE(b != NULL);
    wlx_context_init_sdl3(ctx, b, SDL_GetRenderer(b));
    for (int i = 0; i < 3; i++) sa_field_frame(ctx, buf, sizeof buf);
    ASSERT_TRUE(SDL_TextInputActive(b));
    sa_click = -1;
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(b);
}

// The event watch is SDL's, and SDL_Quit drops it: a context initialised
// after a re-init still hears the events the watch collects (the wheel).
TEST(sdl3_event_watch_survives_sdl_reinit) {
    SDL_Quit();
    ASSERT_TRUE(sa_init());
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_MOUSE_WHEEL;
    e.wheel.windowID = SDL_GetWindowID(win);
    e.wheel.y = 1.0f;
    ASSERT_TRUE(SDL_PushEvent(&e));
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_F(ctx->input.wheel_delta, 1.0f, 1e-6f);
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// SDL_Quit destroys every cursor: a context initialised after a re-init
// holds none it would hand SDL again, and no button edge from the session
// before.
TEST(sdl3_reinit_forgets_cursors_and_button_edges) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    ctx->backend.set_cursor(WLX_CURSOR_IBEAM, ctx->backend.user);
    // A driver without system cursors creates none: stand one in, so the
    // re-init has a slot to forget. SDL is never handed it.
    if (g_wlx_sdl3.cursors[WLX_CURSOR_IBEAM] == NULL)
        g_wlx_sdl3.cursors[WLX_CURSOR_IBEAM] = (SDL_Cursor *)ctx;
    g_wlx_sdl3.prev_mouse_down = true;   // a button held when SDL quits
    sa_close(win);
    SDL_Quit();

    ASSERT_TRUE(sa_init());
    win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    for (int i = 0; i < WLX_CURSOR_COUNT; i++)
        ASSERT_TRUE(g_wlx_sdl3.cursors[i] == NULL);
    ASSERT_FALSE(g_wlx_sdl3.prev_mouse_down);
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// ============================================================================
// Committed text
// ============================================================================

static void sa_push_text(SDL_Window *win, const char *text) {
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_TEXT_INPUT;
    e.text.windowID = SDL_GetWindowID(win);
    e.text.text = text;
    SDL_PushEvent(&e);
}

// The commit-stream rule: the first codepoint that does not fit ends the
// frame's burst. The overflowing event keeps its prefix that fits, and a
// later short event of the same frame, which would fit, is dropped too;
// the next frame starts empty.
TEST(sdl3_text_burst_ends_at_the_first_overflow) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    // WLX_INPUT_TEXT_BYTES - 3 ASCII bytes leave room for 2 more.
    static char fill[WLX_INPUT_TEXT_BYTES];
    memset(fill, 'a', WLX_INPUT_TEXT_BYTES - 3);
    fill[WLX_INPUT_TEXT_BYTES - 3] = '\0';
    sa_push_text(win, fill);
    sa_push_text(win, "b\xE2\x82\xAC");  // "b" fits, the euro sign (3 bytes) does not
    sa_push_text(win, "c");                // fits, but the burst is over
    wlx_process_sdl3_input(ctx);
    size_t n = strlen(ctx->input.text_input);
    ASSERT_EQ_INT(WLX_INPUT_TEXT_BYTES - 2, (int)n);
    ASSERT_TRUE(ctx->input.text_input[n - 1] == 'b');
    sa_push_text(win, "d");
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR("d", ctx->input.text_input);
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// ============================================================================
// Composition state
// ============================================================================

static void sa_push_editing(SDL_Window *win, const char *text, int start, int length) {
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_TEXT_EDITING;
    e.edit.windowID = SDL_GetWindowID(win);
    e.edit.text = text;
    e.edit.start = start;
    e.edit.length = length;
    SDL_PushEvent(&e);
}

static void sa_push_window(SDL_Window *win, SDL_EventType type) {
    SDL_Event e;
    SDL_zero(e);
    e.type = type;
    e.window.windowID = SDL_GetWindowID(win);
    SDL_PushEvent(&e);
}

// Focus a window-high inputbox and run frames until text input is on.
static void sa_focus_field(WLX_Context *ctx, char *buf, size_t cap) {
    sa_click = 0; sa_field_frame(ctx, buf, cap);
    sa_click = 1; sa_field_frame(ctx, buf, cap);
    sa_click = 0; sa_field_frame(ctx, buf, cap);
    sa_field_frame(ctx, buf, cap);
}

// The composition string is state: an editing event sets the string, its
// cursor and its selection, and they persist across frames until the input
// method replaces them; an empty editing event (the input method's commit)
// and a window focus loss clear them. While text input is off an editing
// event is ignored.
TEST(sdl3_preedit_state_machine) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    char buf[64] = "";

    // Text input off: ignored.
    sa_push_editing(win, "\xE3\x81\x8B", 1, 0);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR("", ctx->input.preedit);

    sa_focus_field(ctx, buf, sizeof buf);
    ASSERT_TRUE(SDL_TextInputActive(win));
    sa_push_editing(win, "\xE3\x81\x8B\xE3\x81\xAA", 1, 1);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR("\xE3\x81\x8B\xE3\x81\xAA", ctx->input.preedit);
    ASSERT_EQ_INT(1, ctx->input.preedit_cursor);
    ASSERT_EQ_INT(1, ctx->input.preedit_sel_len);
    wlx_process_sdl3_input(ctx);                       // held: no event, same state
    ASSERT_EQ_STR("\xE3\x81\x8B\xE3\x81\xAA", ctx->input.preedit);
    ASSERT_EQ_INT(1, ctx->input.preedit_cursor);

    // The commit: an empty editing event, then the committed text.
    sa_push_editing(win, "", 0, 0);
    sa_push_text(win, "\xE4\xBB\xAE");
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR("", ctx->input.preedit);
    ASSERT_EQ_STR("\xE4\xBB\xAE", ctx->input.text_input);

    // A focus loss clears a held string.
    sa_push_editing(win, "k", 1, 0);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR("k", ctx->input.preedit);
    sa_push_window(win, SDL_EVENT_WINDOW_FOCUS_LOST);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR("", ctx->input.preedit);
    ASSERT_EQ_INT(-1, ctx->input.preedit_cursor);
    ASSERT_EQ_INT(-1, ctx->input.preedit_sel_len);

    sa_click = -1;
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// Two fields side by side: the left half and the right half of the window.
static void sa_two_fields_frame(WLX_Context *ctx, char *a, char *b, size_t cap) {
    wlx_begin(ctx, wlx_sdl3_root_rect(), sa_input);
    wlx_layout_begin(ctx, 2, WLX_HORZ, .padding = 0, .gap = 0);
    wlx_inputbox(ctx, NULL, a, cap, .height = 60);
    wlx_inputbox(ctx, NULL, b, cap, .height = 60);
    wlx_layout_end(ctx);
    wlx_end(ctx);
}

// A field-to-field move ends the composition: the core pushes the move as
// one inactive frame, the adapter stops text input and clears the string
// with the session, and the next frame starts text input for the new field.
TEST(sdl3_field_move_clears_preedit) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    char a[64] = "", b[64] = "";
    sa_mouse_x = 50;                                   // the left field
    sa_click = 0; sa_two_fields_frame(ctx, a, b, sizeof a);
    sa_click = 1; sa_two_fields_frame(ctx, a, b, sizeof a);
    sa_click = 0; sa_two_fields_frame(ctx, a, b, sizeof a);
    sa_two_fields_frame(ctx, a, b, sizeof a);
    ASSERT_TRUE(SDL_TextInputActive(win));
    sa_push_editing(win, "\xE3\x81\x8B", 1, 0);
    sa_two_fields_frame(ctx, a, b, sizeof a);
    ASSERT_EQ_STR("\xE3\x81\x8B", ctx->input.preedit);
    ASSERT_TRUE(wlx_text_composing(ctx));

    sa_mouse_x = 150;                                  // press the right field
    sa_click = 1; sa_two_fields_frame(ctx, a, b, sizeof a);
    ASSERT_FALSE(SDL_TextInputActive(win));            // the inactive push
    ASSERT_EQ_STR("", g_wlx_sdl3.preedit);
    sa_click = 0; sa_two_fields_frame(ctx, a, b, sizeof a);
    ASSERT_EQ_STR("", ctx->input.preedit);
    ASSERT_FALSE(wlx_text_composing(ctx));
    ASSERT_TRUE(SDL_TextInputActive(win));             // restarted for the right field

    sa_click = -1;
    sa_mouse_x = 100;
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// The composition string keeps whole codepoints within its 127 bytes: an
// over-long editing event is cut at the last codepoint that fits.
TEST(sdl3_preedit_keeps_whole_codepoints) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    char buf[64] = "";
    sa_focus_field(ctx, buf, sizeof buf);
    ASSERT_TRUE(SDL_TextInputActive(win));
    // 50 three-byte codepoints (150 bytes): 42 fit (126 bytes), the 43rd
    // would end at 129.
    static char longer[151];
    for (int i = 0; i < 50; i++) memcpy(longer + i * 3, "\xE3\x81\x8B", 3);
    longer[150] = '\0';
    sa_push_editing(win, longer, 0, 0);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_INT(WLX_INPUT_PREEDIT_BYTES - 1, 127);
    ASSERT_EQ_INT(126, (int)strlen(ctx->input.preedit));
    ASSERT_TRUE(memcmp(ctx->input.preedit, longer, 126) == 0);
    // A string of four-byte codepoints: 31 fit (124 bytes).
    static char emoji[161];
    for (int i = 0; i < 40; i++) memcpy(emoji + i * 4, "\xF0\x9F\x98\x80", 4);
    emoji[160] = '\0';
    sa_push_editing(win, emoji, 0, 0);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_INT(124, (int)strlen(ctx->input.preedit));

    sa_click = -1;
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// ============================================================================
// Scissor edges at a fractional scale
// ============================================================================

// The red span of row y, as [first, end) device pixels (first = -1: none).
static void sa_red_span(SDL_Window *win, int y, int width, int *first, int *end) {
    SDL_Rect row = { 0, y, width, 1 };
    *first = -1;
    *end = -1;
    SDL_Surface *s = SDL_RenderReadPixels(SDL_GetRenderer(win), &row);
    if (s == NULL) return;
    SDL_Surface *c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (c == NULL) return;
    const Uint8 *p = (const Uint8 *)c->pixels;
    for (int i = 0; i < width; i++) {
        bool red = p[i * 4] > 200 && p[i * 4 + 1] < 60 && p[i * 4 + 2] < 60;
        if (red && *first < 0) *first = i;
        if (red) *end = i + 1;
    }
    SDL_DestroySurface(c);
}

// At scale 1.5 a scissor's unit edges land between device pixels; each
// edge rounds to the nearest pixel boundary (x.5 rounds up), read back
// from the render target. Two clips that share a unit edge share the
// pixel edge: no gap, no overlap.
TEST(sdl3_scissor_edges_at_scale_one_and_a_half) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    WLX_Backend *b = &ctx->backend;
    WLX_Color red = { 255, 0, 0, 255 };
    WLX_Rect all = { 0, 0, 200, 100 };
    g_wlx_sdl3.scale = 1.5f;
    int first, end;

    // Units [3, 14) are device [4.5, 21): pixels [5, 21).
    sa_clear(win);
    b->begin_scissor((WLX_Rect){ 3.0f, 3.0f, 11.0f, 11.0f }, b->user);
    b->draw_rect(all, red, b->user);
    b->end_scissor(b->user);
    sa_red_span(win, 10, 200, &first, &end);
    ASSERT_EQ_INT(5, first);
    ASSERT_EQ_INT(21, end);
    ASSERT_EQ_INT(0, sa_red_count(win, 4, 200));      // the top edge rounds the same way
    ASSERT_TRUE(sa_red_count(win, 5, 200) > 0);
    ASSERT_TRUE(sa_red_count(win, 20, 200) > 0);
    ASSERT_EQ_INT(0, sa_red_count(win, 21, 200));

    // Units [1, 7) are device [1.5, 10.5): pixels [2, 11).
    sa_clear(win);
    b->begin_scissor((WLX_Rect){ 1.0f, 1.0f, 6.0f, 6.0f }, b->user);
    b->draw_rect(all, red, b->user);
    b->end_scissor(b->user);
    sa_red_span(win, 5, 200, &first, &end);
    ASSERT_EQ_INT(2, first);
    ASSERT_EQ_INT(11, end);

    // Abutting clips [0, 5) and [5, 10) units: [0, 8) and [8, 15) pixels,
    // each filled once, so a translucent fill shows no doubled column.
    sa_clear(win);
    WLX_Color half = { 255, 0, 0, 128 };
    b->begin_scissor((WLX_Rect){ 0.0f, 0.0f, 5.0f, 10.0f }, b->user);
    b->draw_rect(all, half, b->user);
    b->begin_scissor((WLX_Rect){ 5.0f, 0.0f, 5.0f, 10.0f }, b->user);
    b->draw_rect(all, half, b->user);
    b->end_scissor(b->user);
    static Uint8 px[16 * 4];
    ASSERT_TRUE(sa_read(win, (SDL_Rect){ 0, 3, 16, 1 }, px));
    for (int i = 0; i < 15; i++) ASSERT_EQ_INT(px[0], px[i * 4]);   // one level across both
    ASSERT_TRUE(px[0] > 100 && px[0] < 160);
    ASSERT_EQ_INT(0, px[15 * 4]);

    g_wlx_sdl3.scale = 1.0f;
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// ============================================================================
// SDL_ttf text
// ============================================================================

#define SA_FONT_PATH "demos/assets/DejaVuSans.ttf"

enum { SA_TEXT_W = 400, SA_TEXT_H = 80 };

// The first column and row with ink of an "H" drawn at (x, y) units.
static SDL_Point sa_text_corner(SDL_Window *win, WLX_Context *ctx, WLX_Font font, float x, float y) {
    static Uint8 px[SA_TEXT_W * SA_TEXT_H * 4];
    WLX_Text_Style style = { .font = font, .font_size = 16, .color = { 255, 255, 255, 255 } };
    SDL_Point corner = { -1, -1 };
    sa_clear(win);
    ctx->backend.draw_text("H", 1, x, y, style, ctx->backend.user);
    if (!sa_read(win, (SDL_Rect){ 0, 0, SA_TEXT_W, SA_TEXT_H }, px)) return corner;
    for (int row = 0; row < SA_TEXT_H; row++) {
        for (int col = 0; col < SA_TEXT_W; col++) {
            if (px[(row * SA_TEXT_W + col) * 4] == 0) continue;
            if (corner.y < 0) corner.y = row;
            if (corner.x < 0 || col < corner.x) corner.x = col;
        }
    }
    return corner;
}

// Text starts on the device pixel its position lies in, and a position on
// the device grid already stays there: at 1.75 pixel 31 is 17.714285 units,
// whose product with the scale comes back just under 31. Over SDL_ttf and
// over the debug font.
TEST(sdl3_text_starts_on_a_device_pixel) {
    ASSERT_TRUE(TTF_Init());
    TTF_Font *ttf = TTF_OpenFont(SA_FONT_PATH, 16.0f);
    ASSERT_TRUE(ttf != NULL);
    SDL_Window *win = sa_open(SA_TEXT_W, SA_TEXT_H);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    const WLX_Font fonts[] = { wlx_font_from_sdl3(ttf), WLX_FONT_DEFAULT };
    static const float scales[] = { 1.0f, 1.5f, 1.75f, 2.0f };
    for (size_t i = 0; i < 2; i++) {
        for (size_t k = 0; k < 4; k++) {
            float s = scales[k];
            g_wlx_sdl3.scale = s;
            SDL_Point ink = sa_text_corner(win, ctx, fonts[i], 0.0f, 0.0f);   // the glyph's own bearing
            ASSERT_TRUE(ink.x >= 0 && ink.y >= 0);
            int moved = 0;
            for (int n = 1; n <= 130; n++) {
                SDL_Point at = sa_text_corner(win, ctx, fonts[i], (float)n / s, (float)(n % 40) / s);
                if (at.x != n + ink.x || at.y != n % 40 + ink.y) moved++;
            }
            ASSERT_EQ_INT(0, moved);
            // Between pixels: the one it lies in.
            SDL_Point at = sa_text_corner(win, ctx, fonts[i], 20.5f / s, 12.75f / s);
            ASSERT_EQ_INT(20 + ink.x, at.x);
            ASSERT_EQ_INT(12 + ink.y, at.y);
        }
    }
    g_wlx_sdl3.scale = 1.0f;
    wlx_sdl3_text_cache_clear();
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
    TTF_CloseFont(ttf);
    TTF_Quit();
}

// The unit ends of a string, as the core derives them.
static size_t sa_unit_ends(const char *s, size_t *ends, size_t cap) {
    size_t len = strlen(s), n = 0, pos = 0;
    while (pos < len && n < cap) {
        pos = wlx_text_unit_next(s, len, pos);
        ends[n++] = pos;
    }
    return n;
}

// The advances callback is registered exactly where it can fill: with
// SDL_ttf it needs the font-variant machinery (SDL_ttf 3.3.0 and later).
TEST(sdl3_ttf_advances_registered_with_font_variants) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    ASSERT_EQ_INT(WLX_SDL3_HAS_FONT_VARIANTS ? 1 : 0, ctx->backend.measure_text_advances != NULL);
    printf("    (SDL_ttf %d.%d.%d, font variants %s)\n", SDL_TTF_MAJOR_VERSION, SDL_TTF_MINOR_VERSION,
           SDL_TTF_MICRO_VERSION, WLX_SDL3_HAS_FONT_VARIANTS ? "on" : "off");
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// Where it is registered, the fill over a TrueType font is non-decreasing
// and ends where the slice measure ends, over ASCII and over a
// combining-mark cluster.
TEST(sdl3_ttf_advances_end_at_the_measure) {
    if (!WLX_SDL3_HAS_FONT_VARIANTS) return;
    ASSERT_TRUE(TTF_Init());
    TTF_Font *font = TTF_OpenFont(SA_FONT_PATH, 16.0f);
    ASSERT_TRUE(font != NULL);
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    WLX_Backend *b = &ctx->backend;
    ASSERT_TRUE(b->measure_text_advances != NULL);
    WLX_Text_Style style = { .font = wlx_font_from_sdl3(font), .font_size = 16,
                             .color = { 255, 255, 255, 255 } };
    static const char *const samples[] = { "Hello, world", "cafe\xCC\x81 ole\xCC\x81" };
    for (size_t k = 0; k < 2; k++) {
        const char *s = samples[k];
        size_t ends[32];
        float adv[32];
        size_t n = sa_unit_ends(s, ends, 32);
        size_t filled = b->measure_text_advances(s, strlen(s), style, ends, n, adv, b->user);
        ASSERT_EQ_INT((int)n, (int)filled);
        for (size_t i = 1; i < n; i++) ASSERT_TRUE(adv[i] >= adv[i - 1]);
        ASSERT_TRUE(adv[0] > 0.0f);
        float w = 0, h = 0;
        b->measure_text(s, strlen(s), style, &w, &h, b->user);
        ASSERT_EQ_F(adv[n - 1], w, 0.001f);
    }
    wlx_sdl3_text_cache_clear();
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
    TTF_CloseFont(font);
    TTF_Quit();
}

// A slot sized to its text holds it: no ellipsis, no lost letter and no second line,
// whatever a real font's advances add up to, at whole and fractional display scales,
// with a gap beside it that is no whole number of device pixels there.
TEST(sdl3_ttf_a_content_slot_holds_its_text) {
    ASSERT_TRUE(TTF_Init());
    TTF_Font *font = TTF_OpenFont(SA_FONT_PATH, 16.0f);
    ASSERT_TRUE(font != NULL);
    SDL_Window *win = sa_open(800, 60);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    static const char *const labels[] = { "Mute", "Snap to pixels", "Wrap long lines", "Left handed", "AVAWA fi ffl" };
    static const float scales[] = { 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
    int drawn = 0;
    for (int s = 0; s < 5; s++) for (int size = 10; size <= 24; size++) for (size_t l = 0; l < 5; l++) for (int k = 0; k < 8; k++) {
        const char *t = labels[l];
        const int gap = size % 4;   // 0 to 3
        const WLX_Text_Overflow over = k < 4 ? WLX_TEXT_OVERFLOW_ELLIPSIS : WLX_TEXT_OVERFLOW_CUT;
        bool on = false;
        sa_scale = scales[s];
        WLX_Font f = wlx_font_from_sdl3(font);
        for (int frame = 0; frame < 3; frame++) {
            wlx_begin(ctx, wlx_sdl3_root_rect(), sa_input);
            wlx_layout_begin_s(ctx, WLX_HORZ, WLX_SIZES(WLX_SLOT_PX(3.3f), WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1)), .gap = (float)gap);
            wlx_slot_rect(ctx);
            if (k % 4 == 0) wlx_label(ctx, t, .font = f, .font_size = size, .text_overflow = over);
            if (k % 4 == 1) wlx_button(ctx, t, .font = f, .font_size = size, .text_overflow = over);
            if (k % 4 == 2) wlx_checkbox(ctx, t, &on, .font = f, .font_size = size, .text_overflow = over);
            if (k % 4 == 3) wlx_toggle(ctx, t, &on, .font = f, .font_size = size, .text_overflow = over);
            wlx_slot_rect(ctx);
            wlx_layout_end(ctx);
            if (frame == 2) for (size_t i = 0; i < ctx->arena.commands.count; i++) {
                const WLX_Cmd *c = &wlx_pool_commands(ctx)[i];
                if (c->type != WLX_CMD_TEXT) continue;
                drawn++;
                ASSERT_EQ_INT((int)strlen(t), (int)c->data.text.text_len);
            }
            wlx_end(ctx);
        }
    }
    ASSERT_EQ_INT(5 * 15 * 5 * 8, drawn);
    sa_scale = 1.0f;
    wlx_sdl3_text_cache_clear();
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
    TTF_CloseFont(font);
    TTF_Quit();
}

// The content scale keys the font size: at scale 2 the text is set at
// twice the pixel size, and its measure in units matches scale 1 up to the
// hinting error, half a unit per cluster (each size rounds every advance to
// its own pixel grid: ten "i" are 40 units at 16 px and 45 at 32 px). A
// variant not sized by the scale, or a measure left in device pixels,
// halves or doubles the width.
TEST(sdl3_ttf_measure_holds_across_scale) {
    ASSERT_TRUE(TTF_Init());
    TTF_Font *font = TTF_OpenFont(SA_FONT_PATH, 16.0f);
    ASSERT_TRUE(font != NULL);
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    WLX_Backend *b = &ctx->backend;
    WLX_Text_Style style = { .font = wlx_font_from_sdl3(font), .font_size = 16,
                             .color = { 255, 255, 255, 255 } };
    static const char *const samples[] = { "Hello", "Wollix 0.9", "cafe\xCC\x81", "iiiiiiiiii" };
    for (size_t k = 0; k < 4; k++) {
        const char *s = samples[k];
        float w1 = 0, h1 = 0, w2 = 0, h2 = 0;
        g_wlx_sdl3.scale = 1.0f;
        b->measure_text(s, strlen(s), style, &w1, &h1, b->user);
        g_wlx_sdl3.scale = 2.0f;
        b->measure_text(s, strlen(s), style, &w2, &h2, b->user);
        g_wlx_sdl3.scale = 1.0f;
        size_t ends[16];
        size_t clusters = sa_unit_ends(s, ends, 16);
        ASSERT_TRUE(w1 > 0.0f && h1 > 0.0f);
        ASSERT_EQ_F(w1, w2, 0.5f * (float)clusters + 1.0f);
        ASSERT_EQ_F(h1, h2, 1.0f);
    }
    wlx_sdl3_text_cache_clear();
    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
    TTF_CloseFont(font);
    TTF_Quit();
}

// ============================================================================
// SDL_ttf retained-text cache
// ============================================================================

#if WLX_SDL3_HAS_TEXT_CACHE
// The cache through the backend's measure callback: one font at one size is
// one variant, so each distinct string is one entry.
typedef struct {
    SDL_Window  *win;
    WLX_Context *ctx;
    TTF_Font    *font;
} SA_Cache;

static bool sa_cache_open(SA_Cache *c) {
    if (!TTF_Init()) return false;
    c->font = TTF_OpenFont(SA_FONT_PATH, 16.0f);
    c->win = sa_open(200, 100);
    if (c->font == NULL || c->win == NULL) return false;
    c->ctx = calloc(1, sizeof *c->ctx);
    wlx_context_init_sdl3(c->ctx, c->win, SDL_GetRenderer(c->win));
    g_wlx_sdl3.scale = 1.0f;
    wlx_sdl3_text_cache_clear();
    return true;
}

static void sa_cache_close(SA_Cache *c) {
    wlx_sdl3_text_cache_clear();
    wlx_context_destroy(c->ctx);
    free(c->ctx);
    sa_close(c->win);
    TTF_CloseFont(c->font);
    TTF_Quit();
}

// Measure "label <i>" for i in [from, to) at one size, inside one perf
// frame, and return what the adapter counted.
static WLX_Perf_SDL3_Frame sa_cache_measure(SA_Cache *c, int size, int from, int to) {
    WLX_Text_Style style = { .font = wlx_font_from_sdl3(c->font), .font_size = size,
                             .color = { 255, 255, 255, 255 } };
    WLX_Backend *b = &c->ctx->backend;
    wlx_perf_sdl3_begin_frame(1);
    for (int i = from; i < to; i++) {
        char label[32];
        int len = snprintf(label, sizeof label, "label %05d", i);
        float w = 0, h = 0;
        b->measure_text(label, (size_t)len, style, &w, &h, b->user);
    }
    wlx_perf_sdl3_end_frame(1);
    return *wlx_perf_sdl3_get_last_frame();
}

static int sa_cache_live(void) {
    int n = 0;
    for (int i = 0; i < (int)WLX_SDL3_TEXT_CACHE_SLOTS; i++) n += g_wlx_sdl3_text_cache[i].text != NULL;
    return n;
}

// One frame, as the core counts it: the adapter's frame-time callback.
static void sa_cache_next_frame(void) {
    (void)wlx_sdl3_get_frame_time(NULL);
}

// The index and the entries agree: a slot is live exactly while its entry
// holds a TTF_Text, and every live key sits inside the probe window from its
// home, where a lookup reads.
static bool sa_cache_index_consistent(void) {
    const WLX_Cache_Index *ix = &g_wlx_sdl3_text_index;
    uint32_t mask = ix->slot_count - 1u;
    for (uint32_t i = 0; i < ix->slot_count; i++) {
        bool live = g_wlx_sdl3_text_slots[i].generation == ix->generation;
        if (live != (g_wlx_sdl3_text_cache[i].text != NULL)) return false;
        if (!live) continue;
        uint32_t home = wlx_cache_home(ix, &g_wlx_sdl3_text_slots[i].key);
        if (((i - home) & mask) >= ix->probe_limit) return false;
    }
    return true;
}

// Live entries of one font variant.
static int sa_cache_live_for(TTF_Font *variant) {
    int n = 0;
    for (int i = 0; i < (int)WLX_SDL3_TEXT_CACHE_SLOTS; i++) {
        n += g_wlx_sdl3_text_cache[i].text != NULL
            && g_wlx_sdl3_text_slots[i].key.font == (uintptr_t)variant;
    }
    return n;
}
#endif

// A lookup reads at most one probe window however full the table is: nearly
// a capacity of strings goes in, then every one is looked up again, then
// the same after a clear. Below the capacity a full window, the only cause
// of an eviction, stays rare. Before the core index, a table walked from its
// first entry read about half the entries per hit, and a miss that searched
// for a free entry read every used one.
TEST(sdl3_text_cache_lookup_cost_holds_at_any_fill) {
#if WLX_SDL3_HAS_TEXT_CACHE
    SA_Cache c;
    ASSERT_TRUE(sa_cache_open(&c));
    const int n = WLX_SDL3_TEXT_CACHE_CAP * 31 / 32;
    const uint64_t window = WLX_SDL3_TEXT_CACHE_PROBE_LIMIT;
    for (int round = 0; round < 2; round++) {
        sa_cache_next_frame();
        WLX_Perf_SDL3_Frame f = sa_cache_measure(&c, 16, 0, n);
        ASSERT_EQ_INT(n, f.text_cache_misses);
        ASSERT_EQ_INT(n, f.text_cache_creates);
        ASSERT_TRUE(f.text_cache_evictions * 100 <= (uint64_t)n);
        ASSERT_TRUE(f.text_cache_probe_steps <= window * (uint64_t)n);
        uint64_t evicted = f.text_cache_evictions;
        sa_cache_next_frame();
        f = sa_cache_measure(&c, 16, 0, n);
        ASSERT_EQ_INT(n, f.text_cache_hits + f.text_cache_misses);
        ASSERT_TRUE(f.text_cache_misses <= 2 * evicted);
        ASSERT_TRUE(f.text_cache_probe_steps <= window * (uint64_t)n);
        ASSERT_TRUE(sa_cache_index_consistent());
        wlx_sdl3_text_cache_clear();
    }
    sa_cache_close(&c);
#endif
}

// A table filled well past its slots by earlier frames still keeps the
// strings the current frames repeat: a full window evicts the entry used
// longest ago, counted in frames by the adapter's frame-time callback, never
// one this frame used, and each eviction destroys its TTF_Text.
TEST(sdl3_text_cache_full_window_evicts_least_recently_used) {
#if WLX_SDL3_HAS_TEXT_CACHE
    SA_Cache c;
    ASSERT_TRUE(sa_cache_open(&c));
    const int filler = 2 * (int)WLX_SDL3_TEXT_CACHE_SLOTS;
    uint64_t evictions = 0, destroys = 0;
    for (int i = 0; i < filler; i += 64) {
        sa_cache_next_frame();
        WLX_Perf_SDL3_Frame f = sa_cache_measure(&c, 16, i, i + 64);
        evictions += f.text_cache_evictions;
        destroys += f.text_cache_destroys;
    }
    ASSERT_TRUE(evictions > 0);
    ASSERT_EQ_INT((int)evictions, (int)destroys);
    for (int frame = 0; frame < 4; frame++) {
        sa_cache_next_frame();
        WLX_Perf_SDL3_Frame f = sa_cache_measure(&c, 16, 90000, 90080);
        ASSERT_EQ_INT(frame == 0 ? 80 : 0, f.text_cache_misses);
    }
    ASSERT_TRUE(sa_cache_index_consistent());
    sa_cache_close(&c);
#endif
}

// The frame-time callback is the adapter's frame hook: the core calls it
// exactly once per frame, whatever input handler runs, and each call counts
// one frame for the retained-text cache's eviction order (the core suite
// covers the order itself). Three frames through wlx_begin, three counted.
TEST(sdl3_frame_hook_counts_each_frame_for_the_cache) {
#if WLX_SDL3_HAS_TEXT_CACHE
    SA_Cache c;
    ASSERT_TRUE(sa_cache_open(&c));
    uint32_t before = g_wlx_sdl3_text_index.frame;
    for (int i = 0; i < 3; i++) {
        wlx_begin(c.ctx, wlx_sdl3_root_rect(), wlx_process_sdl3_input);
        wlx_end(c.ctx);
    }
    ASSERT_EQ_INT(3, (int)(g_wlx_sdl3_text_index.frame - before));
    sa_cache_close(&c);
#endif
}

// Removing entries keeps the others findable: two sizes are measured in
// turn, so their entries sit mixed in the table, then every entry of one
// size is evicted (as closing its font variant does) and the other size is
// all hits.
TEST(sdl3_text_cache_index_holds_through_removals) {
#if WLX_SDL3_HAS_TEXT_CACHE
    SA_Cache c;
    ASSERT_TRUE(sa_cache_open(&c));
    const int m = WLX_SDL3_TEXT_CACHE_CAP * 3 / 8;
    sa_cache_next_frame();
    for (int i = 0; i < m; i++) {
        sa_cache_measure(&c, 16, i, i + 1);
        sa_cache_measure(&c, 17, i, i + 1);
    }
    TTF_Font *v16 = wlx_sdl3_get_font_variant(c.font, 16, 0, 1.0f);
    TTF_Font *v17 = wlx_sdl3_get_font_variant(c.font, 17, 0, 1.0f);
    ASSERT_TRUE(v16 != NULL && v17 != NULL);
    int live16 = sa_cache_live_for(v16);
    ASSERT_TRUE(live16 * 50 >= m * 49);              // a full window is rare
    ASSERT_EQ_INT(live16 + sa_cache_live_for(v17), sa_cache_live());
    wlx_sdl3_evict_text_cache_for_variant(v17);
    ASSERT_EQ_INT(live16, sa_cache_live());
    ASSERT_TRUE(sa_cache_index_consistent());
    sa_cache_next_frame();
    WLX_Perf_SDL3_Frame f = sa_cache_measure(&c, 16, 0, m);
    ASSERT_EQ_INT(live16, f.text_cache_hits);
    ASSERT_EQ_INT(m - live16, f.text_cache_misses);
    f = sa_cache_measure(&c, 17, 0, m);
    ASSERT_EQ_INT(m, f.text_cache_misses);
    ASSERT_TRUE(sa_cache_index_consistent());
    sa_cache_close(&c);
#endif
}

// A hash match whose bytes differ, or whose font generation moved on, is
// replaced by a new entry for the same string, measured the same, and the
// next lookup finds the new one.
TEST(sdl3_text_cache_stale_match_is_replaced) {
#if WLX_SDL3_HAS_TEXT_CACHE
    SA_Cache c;
    ASSERT_TRUE(sa_cache_open(&c));
    for (int k = 0; k < 2; k++) {
        sa_cache_measure(&c, 16, 0, 64);
        WLX_SDL3_Text_Cache_Entry *e = NULL;
        for (int i = 0; i < (int)WLX_SDL3_TEXT_CACHE_SLOTS && e == NULL; i++) {
            if (g_wlx_sdl3_text_cache[i].text != NULL
                    && memcmp(g_wlx_sdl3_text_cache[i].inline_bytes, "label 00007", 11) == 0) {
                e = &g_wlx_sdl3_text_cache[i];
            }
        }
        ASSERT_TRUE(e != NULL);
        float w_before = e->cached_w;
        if (k == 0) e->inline_bytes[0] = 'L';   // same hash and length, other bytes
        else e->font_generation ^= 1u;
        WLX_Perf_SDL3_Frame f = sa_cache_measure(&c, 16, 7, 8);
        ASSERT_EQ_INT(k == 0 ? 1 : 0, f.text_cache_collision_rejections);
        ASSERT_EQ_INT(1, f.text_cache_misses);
        ASSERT_EQ_INT(1, f.text_cache_creates);
        ASSERT_EQ_INT(64, sa_cache_live());
        ASSERT_TRUE(sa_cache_index_consistent());
        f = sa_cache_measure(&c, 16, 0, 64);
        ASSERT_EQ_INT(64, f.text_cache_hits);
        for (int i = 0; i < (int)WLX_SDL3_TEXT_CACHE_SLOTS; i++) {
            if (g_wlx_sdl3_text_cache[i].text != NULL
                    && memcmp(g_wlx_sdl3_text_cache[i].inline_bytes, "label 00007", 11) == 0) {
                ASSERT_EQ_F(w_before, g_wlx_sdl3_text_cache[i].cached_w, 0.0f);
            }
        }
        wlx_sdl3_text_cache_clear();
    }
    sa_cache_close(&c);
#endif
}

// A context re-bound to a replacement window keeps no retained text: each
// entry was made for the renderer before.
TEST(sdl3_rebind_drops_retained_text) {
#if WLX_SDL3_HAS_TEXT_CACHE
    SA_Cache c;
    ASSERT_TRUE(sa_cache_open(&c));
    sa_cache_measure(&c, 16, 0, 8);
    ASSERT_EQ_INT(8, sa_cache_live());
    sa_close(c.win);
    c.win = sa_open(200, 100);
    ASSERT_TRUE(c.win != NULL);
    wlx_context_init_sdl3(c.ctx, c.win, SDL_GetRenderer(c.win));
    ASSERT_EQ_INT(0, sa_cache_live());
    ASSERT_TRUE(sa_cache_index_consistent());
    sa_cache_close(&c);
#endif
}

// ============================================================================
// Waiting for the next frame
// ============================================================================

// Whatever opening the window queued is dropped, so a wait sees only what
// the test pushes.
static void sa_drain_events(void) {
    SDL_PumpEvents();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
}

static void sa_push_user(Sint32 code) {
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_USER;
    e.user.code = code;
    SDL_PushEvent(&e);
}

// True when the queue still holds the user event with this code.
static bool sa_poll_user(Sint32 code) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_USER && e.user.code == code) return true;
    }
    return false;
}

// One frame of a static label through the adapter's own input handler.
static void sa_static_frame(WLX_Context *ctx) {
    wlx_begin(ctx, wlx_sdl3_root_rect(), wlx_process_sdl3_input);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    wlx_label(ctx, "idle", .height = 40);
    wlx_layout_end(ctx);
    wlx_end(ctx);
}

// With nothing scheduled the helper waits for an event. The event that ends
// the wait stays in the queue: the application's own poll loop still gets it.
TEST(sdl3_wait_frame_ends_on_an_event_and_leaves_it_queued) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));

    // The untouched UI settles through the adapter's input path: the delay
    // goes to "nothing scheduled", which is what makes the helper block.
    for (int i = 0; i < 4; i++) { sa_drain_events(); sa_static_frame(ctx); }
    ASSERT_TRUE(wlx_frame_delay(ctx) < 0.0f);

    sa_drain_events();
    sa_push_user(4242);
    Uint64 t0 = SDL_GetTicks();
    wlx_sdl3_wait_frame(ctx);
    ASSERT_TRUE(SDL_GetTicks() - t0 < 1000);
    ASSERT_TRUE(sa_poll_user(4242));

    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// A timed request is a timeout: with no event the helper comes back when
// the delay has passed, and an event still ends it early.
TEST(sdl3_wait_frame_waits_out_a_timed_request) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    for (int i = 0; i < 4; i++) { sa_drain_events(); sa_static_frame(ctx); }
    ASSERT_TRUE(wlx_frame_delay(ctx) < 0.0f);

    sa_drain_events();
    wlx_request_frame_after(ctx, 0.05f);
    Uint64 t0 = SDL_GetTicks();
    wlx_sdl3_wait_frame(ctx);
    Uint64 waited = SDL_GetTicks() - t0;
    ASSERT_TRUE(waited >= 40);        // the 50 ms asked for, less timer slop
    ASSERT_TRUE(waited < 2000);       // and no blocking wait

    sa_static_frame(ctx);
    sa_drain_events();
    wlx_request_frame_after(ctx, 5.0f);
    sa_push_user(7);
    t0 = SDL_GetTicks();
    wlx_sdl3_wait_frame(ctx);
    ASSERT_TRUE(SDL_GetTicks() - t0 < 1000);   // the event, not the five seconds
    ASSERT_TRUE(sa_poll_user(7));

    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// The median time wlx_sdl3_wait_frame takes over 21 calls with the queue
// empty. A call that does not wait returns in microseconds; the shortest
// wait it can make is a 1 ms timeout. The median keeps a one-off
// preemption on a loaded machine from deciding.
static Uint64 sa_median_wait_ns(WLX_Context *ctx) {
    Uint64 t[21];
    for (int i = 0; i < 21; i++) {
        sa_drain_events();
        Uint64 t0 = SDL_GetTicksNS();
        wlx_sdl3_wait_frame(ctx);
        t[i] = SDL_GetTicksNS() - t0;
    }
    for (int i = 1; i < 21; i++) {
        for (int j = i; j > 0 && t[j - 1] > t[j]; j--) {
            Uint64 x = t[j]; t[j] = t[j - 1]; t[j - 1] = x;
        }
    }
    return t[10];
}

// A frame that is due now is not waited for at all, not even for the
// shortest timeout: the call returns without blocking.
TEST(sdl3_wait_frame_returns_at_once_when_a_frame_is_due) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));

    sa_drain_events();
    sa_static_frame(ctx);                      // a context's first frame asks for the next
    ASSERT_EQ_F(0.0f, wlx_frame_delay(ctx), 0.0f);
    ASSERT_TRUE(sa_median_wait_ns(ctx) < 500000);

    for (int i = 0; i < 4; i++) { sa_drain_events(); sa_static_frame(ctx); }
    wlx_request_frame(ctx);                    // asked for after wlx_end
    ASSERT_EQ_F(0.0f, wlx_frame_delay(ctx), 0.0f);
    ASSERT_TRUE(sa_median_wait_ns(ctx) < 500000);

    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// Pushes the user event whose code is the timer's userdata, once. SDL runs
// it on its timer thread, as an application's worker would push.
static Uint32 SDLCALL sa_timer_push(void *userdata, SDL_TimerID id, Uint32 interval) {
    (void)id;
    (void)interval;
    sa_push_user((Sint32)(intptr_t)userdata);
    return 0;
}

// Pushes a quit from the timer thread, as a signal's would arrive while the
// loop is idle in the wait.
static Uint32 SDLCALL sa_timer_push_quit(void *userdata, SDL_TimerID id, Uint32 interval) {
    (void)userdata;
    (void)id;
    (void)interval;
    SDL_Event q;
    SDL_zero(q);
    q.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&q);
    return 0;
}

// Milliseconds one wait takes while a timer pushes the user event `code`
// after `after_ms`; the timer is gone when it returns.
static Uint64 sa_timed_wait(WLX_Context *ctx, Uint32 after_ms, Sint32 code) {
    SDL_TimerID timer = SDL_AddTimer(after_ms, sa_timer_push, (void *)(intptr_t)code);
    Uint64 t0 = SDL_GetTicks();
    wlx_sdl3_wait_frame(ctx);
    Uint64 waited = SDL_GetTicks() - t0;
    SDL_RemoveTimer(timer);
    return waited;
}

// The application's loop as the setup pattern writes it, on the frame a
// close arrives: its poll takes the event, and the frame it then draws is
// the same picture, so nothing is scheduled.
static void sa_close_arrives_polled(WLX_Context *ctx) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {}
    sa_static_frame(ctx);
}

static void sa_close_arrives(WLX_Context *ctx, SDL_Window *win, Uint32 type) {
    sa_drain_events();
    SDL_Event q;
    SDL_zero(q);
    q.type = type;
    if (type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) q.window.windowID = SDL_GetWindowID(win);
    SDL_PushEvent(&q);
    sa_close_arrives_polled(ctx);
}

// With nothing scheduled the wait lasts until an event arrives, here one
// pushed from another thread 150 ms in.
TEST(sdl3_wait_frame_blocks_until_an_event_arrives) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    for (int i = 0; i < 4; i++) { sa_drain_events(); sa_static_frame(ctx); }
    ASSERT_TRUE(wlx_frame_delay(ctx) < 0.0f);

    sa_drain_events();
    Uint64 waited = sa_timed_wait(ctx, 150, 515);
    ASSERT_TRUE(waited >= 120);       // the event ended it, less timer slop
    ASSERT_TRUE(waited < 2000);
    ASSERT_TRUE(sa_poll_user(515));

    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// A quit, or a window's close request, that the loop's poll took before it
// drew an unchanged frame ends the wait that follows at once: otherwise an
// idle application would sit in that wait, with its loop already told to
// stop, until some other event arrived. A guard timer bounds the test.
TEST(sdl3_wait_frame_returns_at_once_after_a_quit) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    for (int i = 0; i < 4; i++) { sa_drain_events(); sa_static_frame(ctx); }

    const Uint32 types[2] = { SDL_EVENT_QUIT, SDL_EVENT_WINDOW_CLOSE_REQUESTED };
    for (int k = 0; k < 2; k++) {
        sa_close_arrives(ctx, win, types[k]);
        ASSERT_TRUE(wlx_frame_delay(ctx) < 0.0f);
        ASSERT_TRUE(sa_timed_wait(ctx, 2000, 516) < 200);
        sa_drain_events();
    }

    // The quit arrives while the loop is idle in the wait. That wait
    // returns for the event; the one after the loop's last frame returns at
    // once as well.
    sa_static_frame(ctx);
    ASSERT_TRUE(wlx_frame_delay(ctx) < 0.0f);
    sa_drain_events();
    SDL_TimerID quit = SDL_AddTimer(100, sa_timer_push_quit, NULL);
    ASSERT_TRUE(sa_timed_wait(ctx, 2000, 519) < 1000);
    SDL_RemoveTimer(quit);
    sa_close_arrives_polled(ctx);
    ASSERT_TRUE(wlx_frame_delay(ctx) < 0.0f);
    ASSERT_TRUE(sa_timed_wait(ctx, 2000, 520) < 200);

    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// An application may cancel the quit ("save changes?"). The wait that
// returned for it has used it up: the one after waits for an event again.
TEST(sdl3_wait_frame_waits_again_after_a_cancelled_quit) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    for (int i = 0; i < 4; i++) { sa_drain_events(); sa_static_frame(ctx); }

    sa_close_arrives(ctx, win, SDL_EVENT_QUIT);
    (void)sa_timed_wait(ctx, 2000, 517);
    sa_drain_events();
    sa_static_frame(ctx);
    ASSERT_TRUE(wlx_frame_delay(ctx) < 0.0f);
    sa_drain_events();
    Uint64 waited = sa_timed_wait(ctx, 150, 518);
    ASSERT_TRUE(waited >= 120);
    ASSERT_TRUE(sa_poll_user(518));

    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}


// ============================================================================
// Key presses and the modifiers they were made with
// ============================================================================

// A key event as SDL queues it. Pushed events reach the adapter's event watch
// but not SDL's keyboard state, so keys_down stays false here and a frame
// with no press reads no held modifier.
static void sa_push_key(SDL_Window *win, SDL_Scancode sc, bool down, SDL_Keymod mod, bool repeat) {
    SDL_Event e;
    SDL_zero(e);
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.windowID = SDL_GetWindowID(win);
    e.key.scancode = sc;
    e.key.mod = mod;
    e.key.down = down;
    e.key.repeat = repeat;
    SDL_PushEvent(&e);
}

static WLX_Context *sa_key_ctx(SDL_Window *win) {
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    sa_drain_events();
    wlx_process_sdl3_input(ctx);
    return ctx;
}

// The keys a frame reports pressed among F and G, as "F", "G", "FG" or "".
static const char *sa_pressed(WLX_Context *ctx) {
    bool f = ctx->input.keys_pressed[WLX_KEY_F], g = ctx->input.keys_pressed[WLX_KEY_G];
    return f && g ? "FG" : f ? "F" : g ? "G" : "";
}

#define SA_CTRL_DOWN(win)  sa_push_key(win, SDL_SCANCODE_LCTRL, true, SDL_KMOD_LCTRL, false)
#define SA_CTRL_UP(win)    sa_push_key(win, SDL_SCANCODE_LCTRL, false, SDL_KMOD_NONE, false)

TEST(sdl3_presses_keep_the_modifiers_they_were_made_with) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = sa_key_ctx(win);

    // At a person's pace: every event has a frame of its own.
    SA_CTRL_DOWN(win); wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "");
    sa_push_key(win, SDL_SCANCODE_F, true, SDL_KMOD_LCTRL, false); wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "F");
    ASSERT_EQ_INT((int)ctx->input.modifiers, WLX_MOD_CTRL);
    sa_push_key(win, SDL_SCANCODE_F, false, SDL_KMOD_LCTRL, false); SA_CTRL_UP(win);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "");

    // The whole chord before one frame: F still carries its Ctrl, and is
    // reported though it is already up.
    SA_CTRL_DOWN(win);
    sa_push_key(win, SDL_SCANCODE_F, true, SDL_KMOD_LCTRL, false);
    sa_push_key(win, SDL_SCANCODE_F, false, SDL_KMOD_LCTRL, false);
    SA_CTRL_UP(win);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "F");
    ASSERT_EQ_INT((int)ctx->input.modifiers, WLX_MOD_CTRL);
    ASSERT_FALSE(ctx->input.keys_down[WLX_KEY_F]);

    // A tap with no modifier.
    sa_push_key(win, SDL_SCANCODE_F, true, SDL_KMOD_NONE, false);
    sa_push_key(win, SDL_SCANCODE_F, false, SDL_KMOD_NONE, false);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "F");
    ASSERT_EQ_INT((int)ctx->input.modifiers, 0);

    // Ctrl let go just after F went down, before the frame.
    sa_push_key(win, SDL_SCANCODE_F, true, SDL_KMOD_LCTRL, false);
    SA_CTRL_UP(win);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "F");
    ASSERT_EQ_INT((int)ctx->input.modifiers, WLX_MOD_CTRL);

    // Ctrl pressed just after F: not F's.
    sa_push_key(win, SDL_SCANCODE_F, true, SDL_KMOD_NONE, false);
    SA_CTRL_DOWN(win);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "F");
    ASSERT_EQ_INT((int)ctx->input.modifiers, 0);

    wlx_context_destroy(ctx);
    free(ctx);
    sa_drain_events();
    sa_close(win);
}

// Presses with other modifiers, or the same key again, wait for frames of
// their own, and the wait helper does not block while they wait.
TEST(sdl3_presses_with_other_modifiers_wait_for_the_next_frame) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = sa_key_ctx(win);
    for (int i = 0; i < 4; i++) { sa_drain_events(); sa_static_frame(ctx); }
    ASSERT_TRUE(wlx_frame_delay(ctx) < 0.0f);   // at rest

    sa_push_key(win, SDL_SCANCODE_F, true, SDL_KMOD_LCTRL, false);   // Ctrl+F
    sa_push_key(win, SDL_SCANCODE_G, true, SDL_KMOD_NONE, false);    // then G, Ctrl up
    sa_push_key(win, SDL_SCANCODE_G, true, SDL_KMOD_NONE, false);    // and G again
    sa_drain_events();               // the watch has them; SDL's queue is empty
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "F");
    ASSERT_EQ_INT((int)ctx->input.modifiers, WLX_MOD_CTRL);

    // The rest is due: the helper returns at once, not after five seconds.
    wlx_request_frame_after(ctx, 5.0f);
    Uint64 t0 = SDL_GetTicks();
    wlx_sdl3_wait_frame(ctx);
    ASSERT_TRUE(SDL_GetTicks() - t0 < 1000);

    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "G");
    ASSERT_EQ_INT((int)ctx->input.modifiers, 0);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "G");    // the second G, a frame of its own
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "");

    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// A repeat is no press; a full queue falls back on the polled state; a
// re-bind forgets the presses of the window before.
TEST(sdl3_press_queue_repeat_overflow_and_rebind) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = sa_key_ctx(win);

    sa_push_key(win, SDL_SCANCODE_F, true, SDL_KMOD_NONE, true);
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "");
    ASSERT_TRUE(ctx->input.keys_repeated[WLX_KEY_F]);

    for (int i = 0; i < WLX_KEY_QUEUE_PRESSES + 6; i++)
        sa_push_key(win, (i & 1) ? SDL_SCANCODE_G : SDL_SCANCODE_F, true, SDL_KMOD_NONE, false);
    sa_drain_events();
    ASSERT_EQ_INT(g_wlx_sdl3.keys.press_count, WLX_KEY_QUEUE_PRESSES);
    ASSERT_TRUE(g_wlx_sdl3.keys.press_overflow);
    wlx_process_sdl3_input(ctx);
    ASSERT_FALSE(g_wlx_sdl3.keys.press_overflow);
    ASSERT_EQ_STR(sa_pressed(ctx), "FG");
    ASSERT_EQ_INT(g_wlx_sdl3.keys.press_count, WLX_KEY_QUEUE_PRESSES - 2);

    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    ASSERT_EQ_INT(g_wlx_sdl3.keys.press_count, 0);

    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

static void sa_tap(SDL_Window *win, SDL_Scancode sc, SDL_Keymod mod) {
    sa_push_key(win, sc, true, mod, false);
    sa_push_key(win, sc, false, mod, false);
}

// The text typed after a press that waits for the next frame waits with it.
// Here four frames' worth: a committed "a" with no key, then Ctrl+F, which
// types no text, so the "a" has a frame of its own first; then G typing "g",
// then Shift+G typing "G".
TEST(sdl3_text_typed_after_a_waiting_press_waits_with_it) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = sa_key_ctx(win);

    sa_push_text(win, "a");
    sa_tap(win, SDL_SCANCODE_F, SDL_KMOD_LCTRL);
    sa_tap(win, SDL_SCANCODE_G, SDL_KMOD_NONE);
    sa_push_text(win, "g");
    sa_tap(win, SDL_SCANCODE_G, SDL_KMOD_LSHIFT);
    sa_push_text(win, "G");
    sa_drain_events();

    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "");
    ASSERT_EQ_STR(ctx->input.text_input, "a");
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "F");
    ASSERT_EQ_INT((int)ctx->input.modifiers, WLX_MOD_CTRL);
    ASSERT_EQ_STR(ctx->input.text_input, "");
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "G");
    ASSERT_EQ_INT((int)ctx->input.modifiers, 0);
    ASSERT_EQ_STR(ctx->input.text_input, "g");
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "G");
    ASSERT_EQ_INT((int)ctx->input.modifiers, WLX_MOD_SHIFT);
    ASSERT_EQ_STR(ctx->input.text_input, "G");
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_STR(sa_pressed(ctx), "");
    ASSERT_EQ_STR(ctx->input.text_input, "");
    ASSERT_EQ_INT((int)g_wlx_sdl3.keys.text_len, 0);

    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// A press that types no text has a frame of its own, and presses that type
// text share one with the text they typed: a, b, Left, c inside one frame
// reads as three frames. Two chords never share a frame either.
TEST(sdl3_a_press_that_types_no_text_has_a_frame_of_its_own) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = sa_key_ctx(win);

    sa_tap(win, SDL_SCANCODE_A, SDL_KMOD_NONE); sa_push_text(win, "a");
    sa_tap(win, SDL_SCANCODE_B, SDL_KMOD_NONE); sa_push_text(win, "b");
    sa_tap(win, SDL_SCANCODE_LEFT, SDL_KMOD_NONE);
    sa_tap(win, SDL_SCANCODE_C, SDL_KMOD_NONE); sa_push_text(win, "c");
    sa_tap(win, SDL_SCANCODE_A, SDL_KMOD_LCTRL);
    sa_tap(win, SDL_SCANCODE_X, SDL_KMOD_LCTRL);
    sa_drain_events();

    wlx_process_sdl3_input(ctx);
    ASSERT_TRUE(ctx->input.keys_pressed[WLX_KEY_A] && ctx->input.keys_pressed[WLX_KEY_B]);
    ASSERT_FALSE(ctx->input.keys_pressed[WLX_KEY_LEFT]);
    ASSERT_EQ_STR(ctx->input.text_input, "ab");
    wlx_process_sdl3_input(ctx);
    ASSERT_TRUE(ctx->input.keys_pressed[WLX_KEY_LEFT]);
    ASSERT_FALSE(ctx->input.keys_pressed[WLX_KEY_C]);
    ASSERT_EQ_STR(ctx->input.text_input, "");
    wlx_process_sdl3_input(ctx);
    ASSERT_TRUE(ctx->input.keys_pressed[WLX_KEY_C]);
    ASSERT_FALSE(ctx->input.keys_pressed[WLX_KEY_A]);
    ASSERT_EQ_STR(ctx->input.text_input, "c");
    wlx_process_sdl3_input(ctx);
    ASSERT_TRUE(ctx->input.keys_pressed[WLX_KEY_A]);
    ASSERT_FALSE(ctx->input.keys_pressed[WLX_KEY_X]);
    ASSERT_EQ_INT((int)ctx->input.modifiers, WLX_MOD_CTRL);
    wlx_process_sdl3_input(ctx);
    ASSERT_TRUE(ctx->input.keys_pressed[WLX_KEY_X]);
    ASSERT_EQ_INT((int)ctx->input.modifiers, WLX_MOD_CTRL);
    wlx_process_sdl3_input(ctx);
    ASSERT_FALSE(ctx->input.keys_pressed[WLX_KEY_X]);
    ASSERT_EQ_INT(g_wlx_sdl3.keys.press_count, 0);

    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// Text with no press of its own (a key with no Wollix code, such as the
// comma, or an input method's commit) never shares a frame with a press that
// types no text: the core applies the command chords before a frame's text
// and the text before Backspace. The text after such a press has the next
// frame, and the wait helper does not block while it waits; the text before
// it has a frame of its own first.
// The one key a frame reports pressed; WLX_KEY_NONE for none, -1 for more.
static int sa_only_pressed(WLX_Context *ctx) {
    int found = WLX_KEY_NONE;
    for (int k = 1; k < WLX_KEY_COUNT; k++) {
        if (!ctx->input.keys_pressed[k]) continue;
        if (found != WLX_KEY_NONE) return -1;
        found = k;
    }
    return found;
}

TEST(sdl3_text_beside_a_press_that_types_no_text_has_a_frame_of_its_own) {
    SDL_Window *win = sa_open(200, 100);
    ASSERT_TRUE(win != NULL);
    WLX_Context *ctx = sa_key_ctx(win);
    for (int i = 0; i < 4; i++) { sa_drain_events(); sa_static_frame(ctx); }

    sa_tap(win, SDL_SCANCODE_BACKSPACE, SDL_KMOD_NONE);
    sa_tap(win, SDL_SCANCODE_COMMA, SDL_KMOD_NONE); sa_push_text(win, ",");
    sa_drain_events();
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_INT(sa_only_pressed(ctx), WLX_KEY_BACKSPACE);
    ASSERT_EQ_STR(ctx->input.text_input, "");
    ASSERT_EQ_INT((int)g_wlx_sdl3.keys.text_len, 1);

    wlx_request_frame_after(ctx, 5.0f);
    Uint64 t0 = SDL_GetTicks();
    wlx_sdl3_wait_frame(ctx);
    ASSERT_TRUE(SDL_GetTicks() - t0 < 1000);    // the comma is due, not in five seconds

    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_INT(sa_only_pressed(ctx), WLX_KEY_NONE);
    ASSERT_EQ_STR(ctx->input.text_input, ",");

    // A comma, then Ctrl+A, then x: the comma, Ctrl+A, x, in that order.
    sa_tap(win, SDL_SCANCODE_COMMA, SDL_KMOD_NONE); sa_push_text(win, ",");
    sa_tap(win, SDL_SCANCODE_A, SDL_KMOD_LCTRL);
    sa_tap(win, SDL_SCANCODE_X, SDL_KMOD_NONE); sa_push_text(win, "x");
    sa_drain_events();
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_INT(sa_only_pressed(ctx), WLX_KEY_NONE);
    ASSERT_EQ_STR(ctx->input.text_input, ",");
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_INT(sa_only_pressed(ctx), WLX_KEY_A);
    ASSERT_EQ_INT((int)ctx->input.modifiers, WLX_MOD_CTRL);
    ASSERT_EQ_STR(ctx->input.text_input, "");
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_INT(sa_only_pressed(ctx), WLX_KEY_X);
    ASSERT_EQ_STR(ctx->input.text_input, "x");
    wlx_process_sdl3_input(ctx);
    ASSERT_EQ_INT(sa_only_pressed(ctx), WLX_KEY_NONE);
    ASSERT_EQ_STR(ctx->input.text_input, "");
    ASSERT_EQ_INT((int)g_wlx_sdl3.keys.text_len, 0);

    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

// Three edits through a real field read the same a press per frame and
// inside one frame: the event watch hands SDL's presses and text to the
// core's key queue in the order they came, where the rule's cases are tested
// (test_key_queue.c). "hello world", the caret at the end. A comma has no
// Wollix code: its text comes with no press.
typedef struct { SDL_Scancode sc; SDL_Keymod mod; const char *text; } SA_Press;

static void sa_order_run(const SA_Press *p, bool each, char *out, size_t out_cap) {
    SDL_Window *win = sa_open(300, 100);
    WLX_Context *ctx = calloc(1, sizeof *ctx);
    wlx_context_init_sdl3(ctx, win, SDL_GetRenderer(win));
    char buf[64] = "hello world";
    sa_click = 0; sa_field_frame(ctx, buf, sizeof buf);
    sa_click = 1; sa_field_frame(ctx, buf, sizeof buf);
    sa_click = 0; sa_field_frame(ctx, buf, sizeof buf);
    sa_click = -1;
    sa_tap(win, SDL_SCANCODE_END, SDL_KMOD_NONE);
    sa_field_frame(ctx, buf, sizeof buf);
    sa_field_frame(ctx, buf, sizeof buf);
    for (; p->sc != SDL_SCANCODE_UNKNOWN; p++) {
        sa_tap(win, p->sc, p->mod);
        if (p->text) sa_push_text(win, p->text);
        if (each) sa_field_frame(ctx, buf, sizeof buf);
    }
    for (int i = 0; i < 4; i++) sa_field_frame(ctx, buf, sizeof buf);
    snprintf(out, out_cap, "%s", buf);

    wlx_context_destroy(ctx);
    free(ctx);
    sa_close(win);
}

TEST(sdl3_presses_inside_one_frame_keep_their_order) {
    enum { NONE = SDL_KMOD_NONE };
#ifdef __APPLE__
    enum { COMMAND = SDL_KMOD_LGUI };   // select-all and cut take Cmd on Apple
#else
    enum { COMMAND = SDL_KMOD_LCTRL };
#endif
    // Up to four presses; a zero entry ends them.
    static const struct { const char *name; SA_Press p[5]; const char *want; } rows[] = {
        { "a, b, Left, c",
          { { SDL_SCANCODE_A, NONE, "a" }, { SDL_SCANCODE_B, NONE, "b" },
            { SDL_SCANCODE_LEFT, NONE, NULL }, { SDL_SCANCODE_C, NONE, "c" } }, "hello worldacb" },
        { "Backspace, comma, x",
          { { SDL_SCANCODE_BACKSPACE, NONE, NULL }, { SDL_SCANCODE_COMMA, NONE, "," },
            { SDL_SCANCODE_X, NONE, "x" } }, "hello worl,x" },
        { "Command+A, Command+X",
          { { SDL_SCANCODE_A, COMMAND, NULL }, { SDL_SCANCODE_X, COMMAND, NULL } }, "" },
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        char each[64], one[64], got[160], want[160];
        sa_order_run(rows[i].p, true, each, sizeof each);
        sa_order_run(rows[i].p, false, one, sizeof one);
        snprintf(got, sizeof got, "%s: %s | %s", rows[i].name, each, one);
        snprintf(want, sizeof want, "%s: %s | %s", rows[i].name, rows[i].want, rows[i].want);
        ASSERT_EQ_STR(got, want);
    }
}

// ============================================================================
// Suite
// ============================================================================

SUITE(adapter_sdl3) {
    RUN_TEST(sdl3_outline_honours_thickness);
    RUN_TEST(sdl3_diagonal_line_honours_thickness);
    RUN_TEST(sdl3_outline_of_any_thickness);
    RUN_TEST(sdl3_texture_flips_with_a_negative_source_height);
    RUN_TEST(sdl3_text_span_matches_the_whole_string);
    RUN_TEST(sdl3_rebound_context_restarts_text_input);
    RUN_TEST(sdl3_event_watch_survives_sdl_reinit);
    RUN_TEST(sdl3_reinit_forgets_cursors_and_button_edges);
    RUN_TEST(sdl3_text_burst_ends_at_the_first_overflow);
    RUN_TEST(sdl3_preedit_state_machine);
    RUN_TEST(sdl3_field_move_clears_preedit);
    RUN_TEST(sdl3_preedit_keeps_whole_codepoints);
    RUN_TEST(sdl3_scissor_edges_at_scale_one_and_a_half);
    RUN_TEST(sdl3_text_starts_on_a_device_pixel);
    RUN_TEST(sdl3_ttf_advances_registered_with_font_variants);
    RUN_TEST(sdl3_ttf_advances_end_at_the_measure);
    RUN_TEST(sdl3_ttf_a_content_slot_holds_its_text);
    RUN_TEST(sdl3_ttf_measure_holds_across_scale);
    RUN_TEST(sdl3_text_cache_lookup_cost_holds_at_any_fill);
    RUN_TEST(sdl3_text_cache_full_window_evicts_least_recently_used);
    RUN_TEST(sdl3_frame_hook_counts_each_frame_for_the_cache);
    RUN_TEST(sdl3_text_cache_index_holds_through_removals);
    RUN_TEST(sdl3_text_cache_stale_match_is_replaced);
    RUN_TEST(sdl3_rebind_drops_retained_text);
    RUN_TEST(sdl3_wait_frame_ends_on_an_event_and_leaves_it_queued);
    RUN_TEST(sdl3_wait_frame_waits_out_a_timed_request);
    RUN_TEST(sdl3_wait_frame_returns_at_once_when_a_frame_is_due);
    RUN_TEST(sdl3_wait_frame_blocks_until_an_event_arrives);
    RUN_TEST(sdl3_wait_frame_returns_at_once_after_a_quit);
    RUN_TEST(sdl3_wait_frame_waits_again_after_a_cancelled_quit);
    RUN_TEST(sdl3_presses_keep_the_modifiers_they_were_made_with);
    RUN_TEST(sdl3_presses_with_other_modifiers_wait_for_the_next_frame);
    RUN_TEST(sdl3_press_queue_repeat_overflow_and_rebind);
    RUN_TEST(sdl3_text_typed_after_a_waiting_press_waits_with_it);
    RUN_TEST(sdl3_a_press_that_types_no_text_has_a_frame_of_its_own);
    RUN_TEST(sdl3_text_beside_a_press_that_types_no_text_has_a_frame_of_its_own);
    RUN_TEST(sdl3_presses_inside_one_frame_keep_their_order);
}

int main(void) {
    if (!sa_init()) {
        fprintf(stderr, "test_adapter_sdl3: SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    RUN_SUITE(adapter_sdl3);
    SDL_Quit();
    return test_summary();
}
