// test_frame_demand.c - wlx_frame_delay, wlx_request_frame and
// wlx_request_frame_after: when the library says the next frame is needed.
//
// After wlx_end the delay is 0 when the frame's input differs from the
// previous frame's or carries an event, when the frame's backend draw calls
// differ from the previous frame's, or when a frame was requested for now;
// a positive number of seconds when the earliest request is a timed one;
// negative when nothing is scheduled. The draw calls are compared through a
// digest folded at the replay with resolved offsets, so these tests read
// ctx.frame_digest directly where the comparison itself is the subject.
//
// Mock backend: char width = font_size/2, line height = font_size, frame
// time 1/60 s unless a test installs its own.

// ============================================================================
// Fixtures
// ============================================================================

static float _fd_dt = 1.0f / 60.0f;
static float _fd_get_frame_time(void *user) {
    (void)user; return _fd_dt; }

static const char *_fd_label_text = "static";
static WLX_Color   _fd_button_color = { 40, 60, 90, 255 };
static float       _fd_request = -1.0f;    // >= 0: the UI asks for a frame after this long

// The UI of one frame: a label and a button, 40 px each, at the top of a
// 400x300 root.
static void _fd_ui(WLX_Context *ctx) {
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(40), WLX_SLOT_PX(40)), .padding = 0);
    wlx_label(ctx, _fd_label_text, .height = 40);
    (void)wlx_button(ctx, "press", .height = 40, .back_color = _fd_button_color);
    if (_fd_request >= 0.0f) wlx_request_frame_after(ctx, _fd_request);
    wlx_layout_end(ctx);
}

static void _fd_frame(WLX_Context *ctx, int mx, int my, bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    _fd_ui(ctx);
    test_frame_end(ctx);
}

static void _fd_reset(WLX_Context *ctx) {
    _fd_label_text = "static";
    _fd_button_color = (WLX_Color){ 40, 60, 90, 255 };
    _fd_request = -1.0f;
    _fd_dt = 1.0f / 60.0f;
    test_ctx_init(ctx, 400, 300);
    ctx->backend.get_frame_time = _fd_get_frame_time;
}

// Run untouched frames with the pointer parked at (mx, my) until the delay
// is no longer 0; returns how many frames that took (limit + 1 = never).
static int _fd_settle(WLX_Context *ctx, int mx, int my, int limit) {
    for (int i = 1; i <= limit; i++) {
        _fd_frame(ctx, mx, my, false, false);
        if (wlx_frame_delay(ctx) != 0.0f) return i;
    }
    return limit + 1;
}

// ============================================================================
// The signal
// ============================================================================

TEST(frame_delay_reads_zero_before_the_first_end) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    wlx_context_destroy(&ctx);
}

TEST(frame_delay_static_ui_settles_to_unset) {
    WLX_Context ctx;
    _fd_reset(&ctx);

    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);          // the first frame
    ASSERT_TRUE(_fd_settle(&ctx, 300, 250, 3) <= 3);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);               // nothing scheduled

    // A pointer move over nothing is input: one frame now, then rest again.
    _fd_frame(&ctx, 310, 255, false, false);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    ASSERT_TRUE(_fd_settle(&ctx, 310, 255, 3) <= 3);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

    wlx_context_destroy(&ctx);
}

TEST(frame_digest_equal_for_identical_frames) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    test_stream_install(&ctx);
    _fd_frame(&ctx, 300, 250, false, false);
    _fd_frame(&ctx, 300, 250, false, false);

    test_stream_reset();
    _fd_frame(&ctx, 300, 250, false, false);
    uint64_t a = ctx.frame_digest;
    Test_Stream sa = test_stream_take();
    _fd_frame(&ctx, 300, 250, false, false);
    uint64_t b = ctx.frame_digest;
    Test_Stream sb = test_stream_take();

    ASSERT_TRUE(sa.count > 0);
    ASSERT_TRUE(test_stream_equal(&sa, &sb));     // the backend saw the same calls
    ASSERT_TRUE(a == b);                          // and the digest says so
    wlx_context_destroy(&ctx);
}

// A command the replay moves by its range offset is a different draw call,
// though the recorded command is the same.
TEST(frame_digest_follows_the_range_offset) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    WLX_Cmd c = { .type = WLX_CMD_RECT,
                  .data.rect = { { 10, 20, 100, 30 }, { 200, 10, 10, 255 } } };

    // The replay digests the command translated by its range offset.
    WLX_Cmd at[4] = { wlx_cmd_translated(&c, 0.0f, 0.0f), wlx_cmd_translated(&c, 0.0f, 5.0f),
                      wlx_cmd_translated(&c, 5.0f, 0.0f), wlx_cmd_translated(&c, 0.0f, 0.0f) };
    ctx.frame_digest = WLX_FRAME_DIGEST_SEED;
    wlx_frame_digest_cmd(&ctx, &at[0]);
    uint64_t at_rest = ctx.frame_digest;
    ctx.frame_digest = WLX_FRAME_DIGEST_SEED;
    wlx_frame_digest_cmd(&ctx, &at[1]);
    uint64_t moved_y = ctx.frame_digest;
    ctx.frame_digest = WLX_FRAME_DIGEST_SEED;
    wlx_frame_digest_cmd(&ctx, &at[2]);
    uint64_t moved_x = ctx.frame_digest;
    ctx.frame_digest = WLX_FRAME_DIGEST_SEED;
    wlx_frame_digest_cmd(&ctx, &at[3]);

    ASSERT_TRUE(ctx.frame_digest == at_rest);     // the fold is a function of its input
    ASSERT_TRUE(moved_y != at_rest);
    ASSERT_TRUE(moved_x != at_rest);
    ASSERT_TRUE(moved_x != moved_y);
    wlx_context_destroy(&ctx);
}

// A command of `type` with every payload byte set from a float pattern
// (1, 2, 3, ...), so each field holds a distinct value.
static WLX_Cmd _fd_cmd_pattern(WLX_Cmd_Type type) {
    WLX_Cmd c;
    float f[sizeof c.data / sizeof(float)];
    for (size_t i = 0; i < sizeof f / sizeof f[0]; i++) f[i] = (float)(i + 1);
    memset(&c, 0, sizeof c);
    c.type = type;
    memcpy(&c.data, f, sizeof f);
    return c;
}

// Every position a replayed command draws at moves by its range offset, and
// nothing else does: sizes, radii, thicknesses, the texture's source rect,
// the shadow's own offsets, colours and the text's bytes come through as
// recorded. The digest, the backend dispatch and the frame check all read
// this one translated copy, so a position it missed would agree everywhere
// and be wrong everywhere; this table is what states it.
TEST(replay_translates_every_position_and_nothing_else) {
    const float dx = 3.0f, dy = 7.0f;
    for (int ty = 0; ty < WLX_CMD_TYPE_COUNT; ty++) {
        WLX_Cmd c = _fd_cmd_pattern((WLX_Cmd_Type)ty);
        WLX_Cmd want = c;
        switch ((WLX_Cmd_Type)ty) {
            case WLX_CMD_RECT: want.data.rect.rect.x += dx; want.data.rect.rect.y += dy; break;
            case WLX_CMD_RECT_LINES: want.data.rect_lines.rect.x += dx; want.data.rect_lines.rect.y += dy; break;
            case WLX_CMD_RECT_ROUNDED: want.data.rect_rounded.rect.x += dx; want.data.rect_rounded.rect.y += dy; break;
            case WLX_CMD_RECT_ROUNDED_LINES:
                want.data.rect_rounded_lines.rect.x += dx; want.data.rect_rounded_lines.rect.y += dy; break;
            case WLX_CMD_CIRCLE: want.data.circle.cx += dx; want.data.circle.cy += dy; break;
            case WLX_CMD_RING: want.data.ring.cx += dx; want.data.ring.cy += dy; break;
            case WLX_CMD_LINE:
                want.data.line.x1 += dx; want.data.line.y1 += dy;
                want.data.line.x2 += dx; want.data.line.y2 += dy; break;
            case WLX_CMD_TEXT: want.data.text.x += dx; want.data.text.y += dy; break;
            case WLX_CMD_TEXTURE: want.data.texture.dst.x += dx; want.data.texture.dst.y += dy; break;
            case WLX_CMD_SCISSOR_BEGIN: want.data.scissor_begin.rect.x += dx; want.data.scissor_begin.rect.y += dy; break;
            case WLX_CMD_SCISSOR_END: break;
            case WLX_CMD_SHADOW: want.data.shadow.rect.x += dx; want.data.shadow.rect.y += dy; break;
            case WLX_CMD_GLOW: want.data.glow.rect.x += dx; want.data.glow.rect.y += dy; break;
            case WLX_CMD_GRADIENT_V: want.data.gradient_v.rect.x += dx; want.data.gradient_v.rect.y += dy; break;
            case WLX_CMD_TYPE_COUNT: break;
        }
        WLX_Cmd got = wlx_cmd_translated(&c, dx, dy);
        if (memcmp(&got, &want, sizeof got) != 0) printf("    command type %d\n", ty);
        ASSERT_TRUE(memcmp(&got, &want, sizeof got) == 0);
    }
}

TEST(frame_digest_sees_text_bytes_and_colour) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(_fd_settle(&ctx, 300, 250, 3) <= 3);
    uint64_t base = ctx.frame_digest;

    // Same length, one byte different: the same number of commands at the
    // same places, a different draw.
    _fd_label_text = "statid";
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(ctx.frame_digest != base);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    ASSERT_TRUE(_fd_settle(&ctx, 300, 250, 3) <= 3);
    uint64_t text_changed = ctx.frame_digest;

    _fd_button_color = (WLX_Color){ 40, 60, 91, 255 };
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(ctx.frame_digest != text_changed);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);

    wlx_context_destroy(&ctx);
}

// Every argument the backend receives is in the digest. A recording
// backend folds each call's arguments as bytes; every bit of every command
// payload is flipped in turn and the command replayed, and wherever the
// recording changes the digest must change too. A fold left out of
// wlx_frame_digest_cmd (a colour, a thickness, the text style) fails here:
// a change of that argument alone would ask for no frame. Run once with the
// backend's shadow, glow and gradient callbacks and once without, where the
// core draws them through plain rects; that pass flips only the low three
// bits of each byte, since a flipped high bit in a layer count or a height
// asks the fallback for billions of rects. In the shadow's layer count and
// the glow's ring count it flips only the least significant byte: a low bit
// of an upper byte still asks for thousands to millions of rects a flip.
// The replay offsets are varied too.
static uint64_t _fd_rec_h;
static size_t   _fd_rec_n;
static void _fd_rec(const void *p, size_t n) {
    const uint8_t *b = (const uint8_t *)p;
    for (size_t i = 0; i < n; i++) { _fd_rec_h ^= b[i]; _fd_rec_h *= 1099511628211ull; }
    _fd_rec_n += n;
}
#define _FD_REC(v) _fd_rec(&(v), sizeof(v))
static void _fd_rec_tag(int t) { _FD_REC(t); }
static void _fd_r_rect(WLX_Rect r, WLX_Color c, void *u) {
    (void)u; _fd_rec_tag(1); _FD_REC(r); _FD_REC(c); }
static void _fd_r_rect_lines(WLX_Rect r, float t, WLX_Color c, void *u) {
    (void)u; _fd_rec_tag(2); _FD_REC(r); _FD_REC(t); _FD_REC(c); }
static void _fd_r_rounded(WLX_Rect r, float ro, int sg, WLX_Color c, void *u) {
    (void)u; _fd_rec_tag(3); _FD_REC(r); _FD_REC(ro); _FD_REC(sg); _FD_REC(c); }
static void _fd_r_rounded_lines(WLX_Rect r, float ro, int sg, float t, WLX_Color c, void *u) {
    (void)u; _fd_rec_tag(4); _FD_REC(r); _FD_REC(ro); _FD_REC(sg); _FD_REC(t); _FD_REC(c); }
static void _fd_r_circle(float x, float y, float rad, int sg, WLX_Color c, void *u) {
    (void)u; _fd_rec_tag(5); _FD_REC(x); _FD_REC(y); _FD_REC(rad); _FD_REC(sg); _FD_REC(c); }
static void _fd_r_ring(float x, float y, float a, float b, int sg, WLX_Color c, void *u) {
    (void)u; _fd_rec_tag(6); _FD_REC(x); _FD_REC(y); _FD_REC(a); _FD_REC(b); _FD_REC(sg); _FD_REC(c); }
static void _fd_r_line(float x1, float y1, float x2, float y2, float t, WLX_Color c, void *u) {
    (void)u; _fd_rec_tag(7); _FD_REC(x1); _FD_REC(y1); _FD_REC(x2); _FD_REC(y2); _FD_REC(t); _FD_REC(c); }
static void _fd_r_text(const char *txt, size_t len, float x, float y, WLX_Text_Style st, void *u) {
    (void)u; _fd_rec_tag(8); _FD_REC(len); _fd_rec(txt, len); _FD_REC(x); _FD_REC(y);
    _FD_REC(st.font); _FD_REC(st.font_size); _FD_REC(st.color); _FD_REC(st.spacing); }
static void _fd_r_texture(WLX_Texture t, WLX_Rect src, WLX_Rect dst, WLX_Color c, void *u) {
    (void)u; _fd_rec_tag(9); _FD_REC(t); _FD_REC(src); _FD_REC(dst); _FD_REC(c); }
static void _fd_r_sc_begin(WLX_Rect r, void *u) { (void)u; _fd_rec_tag(10); _FD_REC(r); }
static void _fd_r_sc_end(void *u) { (void)u; _fd_rec_tag(11); }
static void _fd_r_shadow(WLX_Rect r, WLX_Color c, float ox, float oy, float blur, int layers,
                         float ro, int sg, void *u) {
    (void)u; _fd_rec_tag(12); _FD_REC(r); _FD_REC(c); _FD_REC(ox); _FD_REC(oy); _FD_REC(blur);
    _FD_REC(layers); _FD_REC(ro); _FD_REC(sg); }
static void _fd_r_glow(WLX_Rect r, WLX_Color c, float spread, int rings, float ro, int sg, void *u) {
    (void)u; _fd_rec_tag(13); _FD_REC(r); _FD_REC(c); _FD_REC(spread); _FD_REC(rings);
    _FD_REC(ro); _FD_REC(sg); }
static void _fd_r_grad(WLX_Rect r, WLX_Color top, WLX_Color bot, float ro, int sg, void *u) {
    (void)u; _fd_rec_tag(14); _FD_REC(r); _FD_REC(top); _FD_REC(bot); _FD_REC(ro); _FD_REC(sg); }

// Replay one command through the recording backend; the recording is left
// in _fd_rec_h / _fd_rec_n and the command's digest is returned.
static uint64_t _fd_replay(WLX_Context *ctx, WLX_Cmd *c, float dx, float dy) {
    _fd_rec_n = 0;
    _fd_rec_h = 14695981039346656037ull;
    ctx->frame_digest = WLX_FRAME_DIGEST_SEED;
    wlx_replay_dispatch_cmd(ctx, c, dx, dy);
    return ctx->frame_digest;
}

typedef struct { int flips, effective, misses; } _Fd_Sweep;

// A count field whose upper bytes stay put: only its least significant byte
// is flipped. A zero size names no field.
typedef struct { size_t off, size; } _Fd_Count;

static bool _fd_count_upper_byte(size_t b, _Fd_Count count) {
    if (count.size == 0 || b < count.off || b >= count.off + count.size) return false;
    const uint16_t one = 1;
    size_t lsb = (*(const uint8_t *)&one == 1) ? count.off : count.off + count.size - 1;
    return b != lsb;
}

// Flip the low `bits` bits of every byte in [lo, hi) of the command, except
// the upper bytes of `count`, and each replay offset; count the flips that
// change the recording without changing the digest.
static void _fd_sweep(WLX_Context *ctx, const char *name, WLX_Cmd base,
                      size_t lo, size_t hi, int bits, _Fd_Count count, _Fd_Sweep *sw) {
    uint64_t d0 = _fd_replay(ctx, &base, 3.0f, 5.0f);
    uint64_t h0 = _fd_rec_h;
    size_t   n0 = _fd_rec_n;
    for (size_t b = lo; b < hi; b++) {
        if (_fd_count_upper_byte(b, count)) continue;
        for (int bit = 0; bit < bits; bit++) {
            WLX_Cmd m = base;
            ((uint8_t *)&m)[b] ^= (uint8_t)(1u << bit);
            uint64_t d = _fd_replay(ctx, &m, 3.0f, 5.0f);
            bool differs = _fd_rec_n != n0 || _fd_rec_h != h0;
            sw->flips++;
            if (!differs) continue;
            sw->effective++;
            if (d == d0) {
                sw->misses++;
                fprintf(stderr, "    digest misses %s: payload byte %zu bit %d\n",
                    name, b - offsetof(WLX_Cmd, data), bit);
            }
        }
    }
    float offsets[2][2] = { { 4.0f, 5.0f }, { 3.0f, 6.0f } };
    for (int k = 0; k < 2; k++) {
        uint64_t d = _fd_replay(ctx, &base, offsets[k][0], offsets[k][1]);
        bool differs = _fd_rec_n != n0 || _fd_rec_h != h0;
        if (differs && d == d0) {
            sw->misses++;
            fprintf(stderr, "    digest misses %s: the replay offset on %s\n", name, k ? "y" : "x");
        }
    }
}
#define _FD_SWEEP(ctx, name, cmd, member, sw) \
    _FD_SWEEP_COUNT(ctx, name, cmd, member, ((_Fd_Count){ 0, 0 }), sw)
#define _FD_SWEEP_COUNT(ctx, name, cmd, member, count, sw) \
    _fd_sweep((ctx), (name), (cmd), offsetof(WLX_Cmd, data), \
        offsetof(WLX_Cmd, data) + sizeof(((WLX_Cmd *)0)->data.member), bits, (count), (sw))

TEST(frame_digest_folds_every_backend_argument) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    _Fd_Sweep sw = {0};
    for (int fallback = 0; fallback < 2; fallback++) {
        int bits = fallback ? 3 : 8;
        // The core's fallback draws one rect per layer and per ring.
        _Fd_Count layers = { offsetof(WLX_Cmd, data.shadow.layers),
                             fallback ? sizeof(((WLX_Cmd *)0)->data.shadow.layers) : 0 };
        _Fd_Count rings  = { offsetof(WLX_Cmd, data.glow.rings),
                             fallback ? sizeof(((WLX_Cmd *)0)->data.glow.rings) : 0 };
        ctx.backend.draw_rect = _fd_r_rect;
        ctx.backend.draw_rect_lines = _fd_r_rect_lines;
        ctx.backend.draw_rect_rounded = _fd_r_rounded;
        ctx.backend.draw_rect_rounded_lines = _fd_r_rounded_lines;
        ctx.backend.draw_circle = _fd_r_circle;
        ctx.backend.draw_ring = _fd_r_ring;
        ctx.backend.draw_line = _fd_r_line;
        ctx.backend.draw_text = _fd_r_text;
        ctx.backend.draw_texture = _fd_r_texture;
        ctx.backend.begin_scissor = _fd_r_sc_begin;
        ctx.backend.end_scissor = _fd_r_sc_end;
        ctx.backend.draw_shadow = fallback ? NULL : _fd_r_shadow;
        ctx.backend.draw_glow = fallback ? NULL : _fd_r_glow;
        ctx.backend.draw_gradient_v = fallback ? NULL : _fd_r_grad;

        WLX_Rect r = { 10, 20, 100, 30 };
        WLX_Color c1 = { 200, 10, 30, 255 }, c2 = { 1, 2, 3, 200 };
        WLX_Cmd c;
        memset(&c, 0, sizeof c); c.type = WLX_CMD_RECT;
        c.data.rect.rect = r; c.data.rect.color = c1;
        _FD_SWEEP(&ctx, "rect", c, rect, &sw);
        memset(&c, 0, sizeof c); c.type = WLX_CMD_RECT_LINES;
        c.data.rect_lines.rect = r; c.data.rect_lines.thick = 2; c.data.rect_lines.color = c1;
        _FD_SWEEP(&ctx, "rect_lines", c, rect_lines, &sw);
        memset(&c, 0, sizeof c); c.type = WLX_CMD_RECT_ROUNDED;
        c.data.rect_rounded.rect = r; c.data.rect_rounded.roundness = 0.3f;
        c.data.rect_rounded.segments = 8; c.data.rect_rounded.color = c1;
        _FD_SWEEP(&ctx, "rect_rounded", c, rect_rounded, &sw);
        memset(&c, 0, sizeof c); c.type = WLX_CMD_RECT_ROUNDED_LINES;
        c.data.rect_rounded_lines.rect = r; c.data.rect_rounded_lines.roundness = 0.3f;
        c.data.rect_rounded_lines.segments = 8; c.data.rect_rounded_lines.thick = 2;
        c.data.rect_rounded_lines.color = c1;
        _FD_SWEEP(&ctx, "rect_rounded_lines", c, rect_rounded_lines, &sw);
        memset(&c, 0, sizeof c); c.type = WLX_CMD_CIRCLE;
        c.data.circle.cx = 50; c.data.circle.cy = 60; c.data.circle.radius = 9;
        c.data.circle.segments = 12; c.data.circle.color = c1;
        _FD_SWEEP(&ctx, "circle", c, circle, &sw);
        memset(&c, 0, sizeof c); c.type = WLX_CMD_RING;
        c.data.ring.cx = 50; c.data.ring.cy = 60; c.data.ring.inner_r = 7; c.data.ring.outer_r = 9;
        c.data.ring.segments = 12; c.data.ring.color = c1;
        _FD_SWEEP(&ctx, "ring", c, ring, &sw);
        memset(&c, 0, sizeof c); c.type = WLX_CMD_LINE;
        c.data.line.x1 = 1; c.data.line.y1 = 2; c.data.line.x2 = 30; c.data.line.y2 = 40;
        c.data.line.thick = 2; c.data.line.color = c1;
        _FD_SWEEP(&ctx, "line", c, line, &sw);
        memset(&c, 0, sizeof c); c.type = WLX_CMD_TEXTURE;
        c.data.texture.texture.width = 64; c.data.texture.texture.height = 32;
        c.data.texture.src = (WLX_Rect){ 1, 2, 30, 20 }; c.data.texture.dst = r;
        c.data.texture.tint = c1;
        _FD_SWEEP(&ctx, "texture", c, texture, &sw);
        memset(&c, 0, sizeof c); c.type = WLX_CMD_SCISSOR_BEGIN;
        c.data.scissor_begin.rect = r;
        _FD_SWEEP(&ctx, "scissor_begin", c, scissor_begin, &sw);
        memset(&c, 0, sizeof c); c.type = WLX_CMD_SHADOW;
        c.data.shadow.rect = r; c.data.shadow.color = c1; c.data.shadow.offset_x = 3;
        c.data.shadow.offset_y = 4; c.data.shadow.blur = 6; c.data.shadow.layers = 4;
        c.data.shadow.roundness = 0.2f; c.data.shadow.rounded_segs = 6;
        _FD_SWEEP_COUNT(&ctx, "shadow", c, shadow, layers, &sw);
        memset(&c, 0, sizeof c); c.type = WLX_CMD_GLOW;
        c.data.glow.rect = r; c.data.glow.color = c1; c.data.glow.spread = 6; c.data.glow.rings = 4;
        c.data.glow.roundness = 0.2f; c.data.glow.rounded_segs = 6;
        _FD_SWEEP_COUNT(&ctx, "glow", c, glow, rings, &sw);
        memset(&c, 0, sizeof c); c.type = WLX_CMD_GRADIENT_V;
        c.data.gradient_v.rect = r; c.data.gradient_v.top = c1; c.data.gradient_v.bottom = c2;
        c.data.gradient_v.roundness = 0.2f; c.data.gradient_v.rounded_segs = 6;
        _FD_SWEEP(&ctx, "gradient_v", c, gradient_v, &sw);

        // Text: a recorded command, so its bytes live in the frame's
        // scratch. Every payload bit past the scratch span, then the bytes,
        // the length and the span's start.
        test_frame_begin(&ctx, 0, 0, false, false);
        WLX_Text_Style ts = { (WLX_Font)0x1234, 14, c1, 1 };
        wlx_draw_text(&ctx, "hello, digest", 10, 20, ts);
        WLX_Cmd t = wlx_pool_commands(&ctx)[ctx.arena.commands.count - 1];
        ASSERT_TRUE(t.type == WLX_CMD_TEXT);
        _fd_sweep(&ctx, "text", t, offsetof(WLX_Cmd, data.text.x),
                  offsetof(WLX_Cmd, data) + sizeof(t.data.text), bits,
                  (_Fd_Count){ 0, 0 }, &sw);
        uint64_t d0 = _fd_replay(&ctx, &t, 0, 0);
        wlx_pool_scratch(&ctx)[t.data.text.text_off + 3] ^= 0x20;
        ASSERT_TRUE(_fd_replay(&ctx, &t, 0, 0) != d0);
        wlx_pool_scratch(&ctx)[t.data.text.text_off + 3] ^= 0x20;
        WLX_Cmd t2 = t;
        t2.data.text.text_len--;
        ASSERT_TRUE(_fd_replay(&ctx, &t2, 0, 0) != d0);
        t2 = t;
        t2.data.text.text_off++;
        t2.data.text.text_len--;
        ASSERT_TRUE(_fd_replay(&ctx, &t2, 0, 0) != d0);
        test_frame_end(&ctx);
    }
    ASSERT_EQ_INT(0, sw.misses);
    ASSERT_TRUE(sw.effective > 4000);                // the sweep reached every payload
    wlx_context_destroy(&ctx);
}

// An input can change what the next frame draws without changing this one:
// the application acts on a key after the widgets that show the result were
// built. The frame that carries the key draws what the frame before drew,
// so the input alone has to ask for the frame that follows.
TEST(frame_delay_input_asks_for_the_following_frame) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(_fd_settle(&ctx, 300, 250, 3) <= 3);
    uint64_t before = ctx.frame_digest;

    bool keys[WLX_KEY_COUNT] = {0};
    keys[WLX_KEY_A] = true;
    test_frame_begin_full(&ctx, 300, 250, false, false, 0.0f, keys, keys, NULL, 0, NULL);
    _fd_ui(&ctx);
    test_frame_end(&ctx);
    ASSERT_TRUE(ctx.frame_digest == before);         // drawn as before
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);  // yet the next frame is due

    _fd_label_text = "statid";                       // what the key did
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(ctx.frame_digest != before);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    ASSERT_TRUE(_fd_settle(&ctx, 300, 250, 3) <= 3);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

    // Hover over static geometry needs no such help: the arrival frame
    // already draws it, and the comparison sees the change.
    uint64_t away = ctx.frame_digest;
    _fd_frame(&ctx, 50, 60, false, false);           // onto the button
    ASSERT_TRUE(ctx.frame_digest != away);
    ASSERT_TRUE(_fd_settle(&ctx, 50, 60, 3) <= 3);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);
    wlx_context_destroy(&ctx);
}

// An input event on two frames in a row, a key that auto-repeats, gives the
// two frames identical input. The event itself asks for the next frame on
// each: the application may act on every repeat.
TEST(frame_delay_repeated_input_event_asks_each_time) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(_fd_settle(&ctx, 300, 250, 3) <= 3);

    bool keys[WLX_KEY_COUNT] = {0};
    keys[WLX_KEY_A] = true;
    for (int i = 0; i < 2; i++) {
        test_frame_begin_full(&ctx, 300, 250, false, false, 0.0f, keys, keys, NULL, 0, NULL);
        _fd_ui(&ctx);
        test_frame_end(&ctx);
        ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    }
    ASSERT_TRUE(_fd_settle(&ctx, 300, 250, 3) <= 3);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);
    wlx_context_destroy(&ctx);
}

TEST(frame_delay_held_unmoving_button_settles) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    _fd_frame(&ctx, 50, 60, false, false);
    ASSERT_TRUE(_fd_settle(&ctx, 50, 60, 4) <= 4);

    _fd_frame(&ctx, 50, 60, true, true);             // the press is an event
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    int n = 0;
    for (; n < 4; n++) {                             // held, not moving
        _fd_frame(&ctx, 50, 60, true, false);
        if (wlx_frame_delay(&ctx) < 0.0f) break;
    }
    ASSERT_EQ_INT(0, n);                             // the first held frame rests
    wlx_context_destroy(&ctx);
}

// One frame of _fd_ui with the pointer resting at 300,250, over nothing
// that reacts, carrying the given buttons, wheel, keys and text.
static void _fd_input_frame(WLX_Context *ctx, bool down, bool clicked, float wheel,
                            const bool keys_down[WLX_KEY_COUNT],
                            const bool keys_pressed[WLX_KEY_COUNT], const char *text) {
    test_frame_begin_full(ctx, 300, 250, down, clicked, wheel, keys_down, keys_pressed,
                          NULL, 0, text);
    _fd_ui(ctx);
    test_frame_end(ctx);
}

// An event that changes nothing drawn asks for exactly one frame: its own
// frame asks for the next, and that next frame, with the event gone and
// the held input as it was, rests. Releasing a held key or button is a
// change of held state, which asks for one frame the same way.
TEST(frame_delay_event_that_changes_nothing_settles_after_one_frame) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(_fd_settle(&ctx, 300, 250, 3) <= 3);
    uint64_t rest = ctx.frame_digest;
    bool none[WLX_KEY_COUNT] = {0};
    bool key_a[WLX_KEY_COUNT] = {0};
    key_a[WLX_KEY_A] = true;

    // A wheel step over nothing that scrolls.
    _fd_input_frame(&ctx, false, false, 1.0f, none, none, NULL);
    ASSERT_TRUE(ctx.frame_digest == rest);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    _fd_input_frame(&ctx, false, false, 0.0f, none, none, NULL);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

    // Committed text with no field focused.
    _fd_input_frame(&ctx, false, false, 0.0f, none, none, "x");
    ASSERT_TRUE(ctx.frame_digest == rest);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    _fd_input_frame(&ctx, false, false, 0.0f, none, none, NULL);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

    // A key press, the key still held on the next frame; then its release.
    _fd_input_frame(&ctx, false, false, 0.0f, key_a, key_a, NULL);
    ASSERT_TRUE(ctx.frame_digest == rest);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    _fd_input_frame(&ctx, false, false, 0.0f, key_a, none, NULL);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);
    _fd_input_frame(&ctx, false, false, 0.0f, none, none, NULL);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    _fd_input_frame(&ctx, false, false, 0.0f, none, none, NULL);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

    // A click on nothing, the button still held on the next frame; then
    // its release.
    _fd_input_frame(&ctx, true, true, 0.0f, none, none, NULL);
    ASSERT_TRUE(ctx.frame_digest == rest);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    _fd_input_frame(&ctx, true, false, 0.0f, none, none, NULL);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);
    _fd_input_frame(&ctx, false, false, 0.0f, none, none, NULL);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    _fd_input_frame(&ctx, false, false, 0.0f, none, none, NULL);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// The core's own timers
// ============================================================================

static void _fd_field_frame(WLX_Context *ctx, char *buf, size_t cap,
                            int mx, int my, bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(40)), .padding = 0);
    (void)wlx_inputbox(ctx, NULL, buf, cap, .height = 40);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

TEST(frame_delay_focused_field_waits_for_the_blink_edge) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    char buf[32] = "abc";
    _fd_dt = 0.0f;                                   // the blink clock stands still

    _fd_field_frame(&ctx, buf, sizeof buf, 100, 20, false, false);
    _fd_field_frame(&ctx, buf, sizeof buf, 100, 20, true, true);    // focus
    _fd_field_frame(&ctx, buf, sizeof buf, 100, 20, false, false);  // release
    for (int i = 0; i < 4; i++) _fd_field_frame(&ctx, buf, sizeof buf, 100, 20, false, false);

    // Nothing but the caret is pending: half a period to its next edge.
    ASSERT_EQ_F(0.5f, wlx_frame_delay(&ctx), 1e-5f);

    // With the clock running the wait shrinks, and stays inside (0, 0.5].
    _fd_dt = 0.1f;
    _fd_field_frame(&ctx, buf, sizeof buf, 100, 20, false, false);
    float d = wlx_frame_delay(&ctx);
    ASSERT_TRUE(d > 0.0f && d <= 0.5f);
    ASSERT_EQ_F(0.4f, d, 1e-4f);

    wlx_context_destroy(&ctx);
}

// A focused text widget whose focus, or a keystroke, arrives on the frame
// that ends a rest: that frame's time is the whole rest. The blink must
// still start at its visible edge, with a full half period ahead, as it
// does in a loop that draws every frame. Run on the inputbox and on the
// editor, which share the clock.
static char   _fd_ed_buf[64];
static size_t _fd_ed_len;
static void _fd_caret_frame(WLX_Context *ctx, int which, char *buf, size_t cap,
                            const WLX_Input_State *in) {
    test_frame_begin_input(ctx, in);
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(60)), .padding = 0);
    if (which == 0) (void)wlx_inputbox(ctx, NULL, buf, cap, .height = 60);
    else (void)wlx_editor(ctx, NULL, _fd_ed_buf, sizeof _fd_ed_buf, &_fd_ed_len, .height = 60);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

TEST(frame_delay_caret_starts_visible_after_a_rest) {
    static const float rests[] = { 0.7f, 7.7f, 0.45f };
    for (int which = 0; which < 2; which++) {
        for (int r = 0; r < 3; r++) {
            WLX_Context ctx;
            _fd_reset(&ctx);
            char buf[32] = "abc";
            strcpy(_fd_ed_buf, "abc");
            _fd_ed_len = 3;
            WLX_Input_State in = {0};
            in.mouse_x = 100; in.mouse_y = 20;
            for (int i = 0; i < 3; i++) _fd_caret_frame(&ctx, which, buf, sizeof buf, &in);

            // Focus by a press that ends a rest.
            _fd_dt = rests[r];
            in.mouse_down = in.mouse_clicked = true;
            _fd_caret_frame(&ctx, which, buf, sizeof buf, &in);
            _fd_dt = 0.0f;                           // from here the clock stands still
            in.mouse_down = in.mouse_clicked = false;
            for (int i = 0; i < 3; i++) _fd_caret_frame(&ctx, which, buf, sizeof buf, &in);
            ASSERT_EQ_F(0.5f, wlx_frame_delay(&ctx), 1e-5f);

            // A character typed after a pause.
            _fd_dt = rests[r];
            WLX_Input_State key = in;
            strcpy(key.text_input, "x");
            _fd_caret_frame(&ctx, which, buf, sizeof buf, &key);
            _fd_dt = 0.0f;
            for (int i = 0; i < 3; i++) _fd_caret_frame(&ctx, which, buf, sizeof buf, &in);
            ASSERT_TRUE(which == 0 ? strcmp(buf, "abcx") == 0 : _fd_ed_len == 4);
            ASSERT_EQ_F(0.5f, wlx_frame_delay(&ctx), 1e-5f);
            wlx_context_destroy(&ctx);
        }
    }
}

static bool _fd_tip_frame(WLX_Context *ctx, int mx, int my) {
    test_frame_begin(ctx, mx, my, false, false);
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(40)), .padding = 0);
    wlx_label(ctx, "anchor", .height = 40);
    bool vis = wlx_tooltip_for(ctx, ((WLX_Rect){ 0, 0, 400, 40 }), "hint", .delay = 0.5f);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return vis;
}

// The tip shows once the pointer has rested on the anchor for the delay.
// The frame it arrives on adds nothing: in a loop that waits, that frame
// ends a rest and its frame time is the whole rest, none of it spent over
// the anchor.
TEST(frame_delay_tooltip_waits_for_its_delay) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    _fd_dt = 0.2f;
    for (int i = 0; i < 3; i++) (void)_fd_tip_frame(&ctx, 300, 200);   // off the anchor
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

    _fd_dt = 30.0f;                                  // the arrival ends a 30 s rest
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 50, 20));       // arrives: no hover yet
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);  // the move itself
    _fd_dt = 0.2f;
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 50, 20));       // 0.2 s: 0.3 s to go
    ASSERT_EQ_F(0.3f, wlx_frame_delay(&ctx), 1e-4f);
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 50, 20));       // 0.4 s: 0.1 s to go
    ASSERT_EQ_F(0.1f, wlx_frame_delay(&ctx), 1e-4f);
    ASSERT_TRUE(_fd_tip_frame(&ctx, 50, 20));        // 0.6 s: the tip draws
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);  // a change
    ASSERT_TRUE(_fd_tip_frame(&ctx, 50, 20));        // shown and resting
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);
    wlx_context_destroy(&ctx);
}

// The pointer rests on the anchor, leaves, and comes back in the frame that
// ends a long rest. That frame is an arrival like the first: it adds
// nothing, and the tip waits out its delay again.
TEST(frame_delay_tooltip_restarts_after_the_pointer_leaves) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    _fd_dt = 0.2f;
    (void)_fd_tip_frame(&ctx, 300, 200);             // off the anchor
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 50, 20));       // arrives
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 50, 20));       // 0.2 s over it
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 300, 200));     // leaves

    _fd_dt = 30.0f;                                  // back after a 30 s rest
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 50, 20));
    _fd_dt = 0.2f;
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 50, 20));       // 0.2 s: 0.3 s to go
    ASSERT_EQ_F(0.3f, wlx_frame_delay(&ctx), 1e-4f);
    wlx_context_destroy(&ctx);
}

// The anchor's view is replaced while the pointer rests on it, and comes
// back long after: the frames between built no anchor, so the first frame
// back is an arrival, whatever its frame time.
TEST(frame_delay_tooltip_restarts_when_its_anchor_returns) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    _fd_dt = 0.05f;
    (void)_fd_tip_frame(&ctx, 300, 200);
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 50, 20));       // arrives
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 50, 20));       // 0.05 s over it
    _fd_frame(&ctx, 50, 20, false, false);           // another view: no anchor

    _fd_dt = 8.0f;                                   // the anchor's view, 8 s on
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 50, 20));
    _fd_dt = 0.2f;
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 50, 20));
    ASSERT_EQ_F(0.3f, wlx_frame_delay(&ctx), 1e-4f);
    ASSERT_TRUE(!_fd_tip_frame(&ctx, 50, 20));
    ASSERT_TRUE(_fd_tip_frame(&ctx, 50, 20));        // 0.6 s: the tip draws
    wlx_context_destroy(&ctx);
}

static void _fd_area_frame(WLX_Context *ctx, char *buf, size_t cap,
                           int mx, int my, bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    (void)wlx_inputbox_impl(ctx, NULL, buf, cap,
        wlx_default_inputbox_opt(.content_padding = 4, .font_size = 10,
            .border_width = 0, .multiline = true),
        __FILE__, __LINE__);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

// A drag held below the band keeps scrolling with no pointer motion while
// the view can still move: every such frame needs the next. Once the view
// is at the end of the text the frames ask for nothing more. The first
// frame past the edge steps nothing, so a long frame time there (the frame
// that ends a rest) is no jump: the scroll still takes many frames.
TEST(frame_delay_drag_autoscroll_runs_to_the_end) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    test_ctx_init(&ctx, 400, 60);
    ctx.backend.get_frame_time = _fd_get_frame_time;
    char buf[256] = "l0\nl1\nl2\nl3\nl4\nl5\nl6\nl7\nl8\nl9\n"
                    "m0\nm1\nm2\nm3\nm4\nm5\nm6\nm7\nm8\nm9\n"
                    "n0\nn1\nn2\nn3\nn4\nn5\nn6\nn7\nn8\nn9";

    _fd_area_frame(&ctx, buf, sizeof buf, 200, 30, true, true);      // press on line 2
    _fd_dt = 5.0f;                                   // past the edge after a 5 s rest
    _fd_area_frame(&ctx, buf, sizeof buf, 200, 100, true, false);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);

    _fd_dt = 1.0f / 60.0f;
    int asking = 0;
    for (int i = 0; i < 200; i++) {
        _fd_area_frame(&ctx, buf, sizeof buf, 200, 100, true, false);
        if (wlx_frame_delay(&ctx) != 0.0f) break;
        asking++;
    }
    ASSERT_TRUE(asking >= 5);                        // it scrolled, frame by frame
    ASSERT_TRUE(asking < 200);                       // and stopped at the end

    // At the end: held still, nothing is asked for and nothing changes.
    _fd_dt = 0.0f;                                   // the caret's blink stands still
    uint64_t at_end = ctx.frame_digest;
    for (int i = 0; i < 30; i++) {
        _fd_area_frame(&ctx, buf, sizeof buf, 200, 100, true, false);
        ASSERT_TRUE(wlx_frame_delay(&ctx) != 0.0f);
        ASSERT_TRUE(ctx.frame_digest == at_end);
    }
    _fd_area_frame(&ctx, buf, sizeof buf, 200, 100, false, false);   // release
    wlx_context_destroy(&ctx);
}

// A drag step can leave the picture as it was while the view can still
// move: a step too small to show, or a widget that moves only on whole
// rows. Driven here through the shared drag handler with a view that draws
// nothing and has room for a fixed number of steps: every held frame draws
// what the last drew, and each still asks for the next step until the view
// has no room left.
static int _fd_steps_left;
static size_t _fd_stub_hit(void *user, float x, float y) {
    (void)user; (void)x; (void)y; return 0; }
static void _fd_stub_words(void *user, size_t hit, size_t *start, size_t *end) {
    (void)user; *start = *end = hit; }
static bool _fd_stub_scroll(void *user, float over_x, float over_y, float dt) {
    (void)user; (void)over_x; (void)over_y; (void)dt;
    return _fd_steps_left-- > 0;
}

static void _fd_stub_drag_frame(WLX_Context *ctx, WLX_Text_Edit_State *st,
                                int my, bool down, bool press) {
    test_frame_begin(ctx, 200, my, down, press);
    _fd_ui(ctx);
    WLX_Text_Mouse_Ops ops = {
        .hit = _fd_stub_hit, .word_bounds = _fd_stub_words, .auto_scroll = _fd_stub_scroll,
    };
    (void)wlx_text_edit_handle_mouse(ctx, st, (WLX_Rect){ 0, 0, 400, 80 }, 0, false, press, &ops);
    test_frame_end(ctx);
}

TEST(frame_delay_drag_autoscroll_asks_through_an_unchanged_step) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    WLX_Text_Edit_State st;
    memset(&st, 0, sizeof st);
    _fd_steps_left = 6;

    _fd_stub_drag_frame(&ctx, &st, 40, true, true);        // press in the band
    _fd_stub_drag_frame(&ctx, &st, 200, true, false);      // dragged below it
    uint64_t held = ctx.frame_digest;
    int asking = 0;
    for (int i = 0; i < 12; i++) {                         // held still
        _fd_stub_drag_frame(&ctx, &st, 200, true, false);
        ASSERT_TRUE(ctx.frame_digest == held);             // nothing moves on screen
        if (wlx_frame_delay(&ctx) != 0.0f) break;
        asking++;
    }
    ASSERT_EQ_INT(5, asking);                    // a step for each step of room
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);   // then at rest
    _fd_stub_drag_frame(&ctx, &st, 200, false, false);     // release
    wlx_context_destroy(&ctx);
}

// A press below a field that cannot scroll, dragged and held: the frames
// ask for nothing, though the pointer stays past the edge.
TEST(frame_delay_drag_past_an_unscrollable_field_rests) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    char buf[32] = "short";
    _fd_dt = 0.0f;                                   // the caret's blink stands still

    _fd_field_frame(&ctx, buf, sizeof buf, 100, 20, false, false);
    _fd_field_frame(&ctx, buf, sizeof buf, 100, 20, true, true);      // press in the text
    _fd_field_frame(&ctx, buf, sizeof buf, 120, 250, true, false);    // drag well below
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);  // the move itself
    for (int i = 0; i < 20; i++) {
        _fd_field_frame(&ctx, buf, sizeof buf, 120, 250, true, false);
        if (i > 0) ASSERT_TRUE(wlx_frame_delay(&ctx) > 0.0f);   // the caret's edge only
    }
    _fd_field_frame(&ctx, buf, sizeof buf, 120, 250, false, false);   // release
    wlx_context_destroy(&ctx);
}

TEST(frame_request_earliest_wins) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(_fd_settle(&ctx, 300, 250, 3) <= 3);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

    wlx_request_frame_after(&ctx, 2.0f);             // after wlx_end: lowers the value
    ASSERT_EQ_F(2.0f, wlx_frame_delay(&ctx), 0.0f);
    wlx_request_frame_after(&ctx, 1.0f);
    ASSERT_EQ_F(1.0f, wlx_frame_delay(&ctx), 0.0f);
    wlx_request_frame_after(&ctx, 3.0f);             // a later one never raises it
    ASSERT_EQ_F(1.0f, wlx_frame_delay(&ctx), 0.0f);
    wlx_request_frame(&ctx);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    wlx_request_frame_after(&ctx, 5.0f);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    wlx_context_destroy(&ctx);
}

TEST(frame_request_bounds_and_lifetime) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(_fd_settle(&ctx, 300, 250, 3) <= 3);

    wlx_request_frame_after(&ctx, -4.0f);            // non-positive means now
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);

    // wlx_begin drops the request: an unchanged frame rests again.
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

    volatile float zero = 0.0f;
    wlx_request_frame_after(&ctx, zero / zero);      // not a number means now
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

    // A request that never comes due is no request: nothing is scheduled,
    // and a timed request already made stands.
    wlx_request_frame_after(&ctx, INFINITY);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);
    wlx_request_frame_after(&ctx, 2.0f);
    wlx_request_frame_after(&ctx, INFINITY);
    ASSERT_EQ_F(2.0f, wlx_frame_delay(&ctx), 0.0f);
    wlx_request_frame_after(&ctx, -INFINITY);        // non-positive: now
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

    // A request made during the frame is the frame's answer when nothing
    // else asks for one sooner, and it is renewed only by asking again.
    _fd_request = 0.75f;
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_EQ_F(0.75f, wlx_frame_delay(&ctx), 0.0f);
    _fd_request = -1.0f;
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

    // Input beats a timed request.
    _fd_request = 0.75f;
    _fd_frame(&ctx, 320, 250, false, false);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// The input digest
// ============================================================================

// The input at rest that the two tests below change one field of.
static WLX_Input_State _fd_input_at_rest(void) {
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.preedit_cursor = -1;
    in.preedit_sel_len = -1;
    return in;
}

// Every field of WLX_Input_State sits on one side of the input digest. The
// held fields move the digest and raise no event. The size pin is the
// reminder: a field added to the struct changes it, and belongs on one side
// of wlx_frame_input_digest and in one of these two lists.
TEST(frame_input_digest_folds_every_held_field) {
    ASSERT_EQ_INT(484, (int)sizeof(WLX_Input_State));

    WLX_Input_State base = _fd_input_at_rest();
    bool event = true;
    uint64_t h0 = wlx_frame_input_digest(&base, &event);
    ASSERT_TRUE(!event);                             // an input at rest carries none

#define FD_HELD(mutation) do {                                         \
        WLX_Input_State in = base;                                     \
        mutation;                                                      \
        bool ev = true;                                                \
        ASSERT_TRUE(wlx_frame_input_digest(&in, &ev) != h0);           \
        ASSERT_TRUE(!ev);                                              \
    } while (0)

    FD_HELD(in.mouse_x = 7);
    FD_HELD(in.mouse_y = 7);
    FD_HELD(in.mouse_down = true);
    FD_HELD(in.mouse_right_down = true);
    FD_HELD(in.mouse_middle_down = true);
    FD_HELD(in.keys_down[WLX_KEY_A] = true);
    FD_HELD(in.modifiers = WLX_MOD_SHIFT);
    FD_HELD(in.command_is_super = true);
    FD_HELD(in.keyboard_away = true);
    FD_HELD(in.preedit[0] = 'k');
    FD_HELD(in.preedit_cursor = 1);
    FD_HELD(in.preedit_sel_len = 1);
#undef FD_HELD

    // Which key is down matters, not only how many.
    WLX_Input_State a = base, b = base;
    a.keys_down[WLX_KEY_A] = true;
    b.keys_down[WLX_KEY_Z] = true;
    bool ev = false;
    ASSERT_TRUE(wlx_frame_input_digest(&a, &ev) != wlx_frame_input_digest(&b, &ev));
    // The two platform facts in one byte each do not fold alike.
    WLX_Input_State c = base, d = base;
    c.command_is_super = true;
    d.keyboard_away = true;
    ASSERT_TRUE(wlx_frame_input_digest(&c, &ev) != wlx_frame_input_digest(&d, &ev));
}

// The one-frame fields raise the event and leave the digest as it was, so
// the frame after an event does not read as changed because it is gone.
TEST(frame_input_digest_one_frame_fields_raise_the_event_only) {
    WLX_Input_State base = _fd_input_at_rest();
    bool event = true;
    uint64_t h0 = wlx_frame_input_digest(&base, &event);
    ASSERT_TRUE(!event);

#define FD_EVENT(mutation) do {                                        \
        WLX_Input_State in = base;                                     \
        mutation;                                                      \
        bool ev = false;                                               \
        ASSERT_TRUE(wlx_frame_input_digest(&in, &ev) == h0);           \
        ASSERT_TRUE(ev);                                               \
    } while (0)

    FD_EVENT(in.mouse_clicked = true);
    FD_EVENT(in.mouse_right_clicked = true);
    FD_EVENT(in.mouse_middle_clicked = true);
    FD_EVENT(in.wheel_delta = 0.5f);
    FD_EVENT(in.wheel_delta_x = -0.5f);
    FD_EVENT(in.keys_pressed[WLX_KEY_A] = true);
    FD_EVENT(in.keys_pressed[WLX_KEY_COUNT - 1] = true);
    FD_EVENT(in.keys_repeated[WLX_KEY_A] = true);
    FD_EVENT(in.keys_repeated[WLX_KEY_COUNT - 1] = true);
    FD_EVENT(in.text_input[0] = 'x');
#undef FD_EVENT
}

// ============================================================================
// Where there is nothing to compare, and what bypasses the replay
// ============================================================================

// The focus ring is drawn by a direct backend call after the replay; it
// folds itself into the digest, so a ring that moves is a change.
TEST(frame_digest_includes_the_focus_ring) {
    WLX_Context ctx;
    _fd_reset(&ctx);

    ctx.frame_digest = WLX_FRAME_DIGEST_SEED;
    wlx_focus_ring_draw(&ctx);                       // no ring held
    ASSERT_TRUE(ctx.frame_digest == WLX_FRAME_DIGEST_SEED);

    ctx.interaction.focus_id = 7;
    ctx.interaction.focus_clip_active = false;
    ctx.interaction.focus_rect = (WLX_Rect){ 10, 10, 50, 20 };
    ctx.frame_digest = WLX_FRAME_DIGEST_SEED;
    wlx_focus_ring_draw(&ctx);
    uint64_t first = ctx.frame_digest;
    ASSERT_TRUE(first != WLX_FRAME_DIGEST_SEED);

    ctx.interaction.focus_rect = (WLX_Rect){ 80, 10, 50, 20 };
    ctx.frame_digest = WLX_FRAME_DIGEST_SEED;
    wlx_focus_ring_draw(&ctx);
    ASSERT_TRUE(ctx.frame_digest != first);

    ctx.interaction.focus_id = 0;
    wlx_context_destroy(&ctx);
}

// The focus moves to a button scrolled out of view: nothing drawn changes, and
// a line at the top that names it was drawn before the button reported. The
// next frame is asked for, and once more nothing after it.
TEST(frame_delay_focus_moved_out_of_view_asks_for_the_next_frame) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    bool focused = false, named = false;
    for (int step = 0; step < 3; step++) {           // no focus, on the last button, on the one before it
        int frames = 0;
        do {
            test_frame_begin(&ctx, -5, -5, false, false);
            wlx_layout_begin_s(&ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(40), WLX_SLOT_PX(100)));
            named = focused;
            wlx_label(&ctx, named ? "the last" : "none", .height = 40);
            wlx_scroll_panel_begin(&ctx, 400.0f);
            wlx_layout_begin_auto(&ctx, WLX_VERT, 40);
            for (int i = 0; i < 10; i++) {
                wlx_push_id(&ctx, (WLX_Id)i);
                (void)wlx_button(&ctx, "b", .height = 40, .take_focus = step > 0 && i == 10 - step,
                    .out_focused = i == 9 ? &focused : NULL);
                wlx_pop_id(&ctx);
            }
            wlx_layout_end(&ctx);
            wlx_scroll_panel_end(&ctx);
            wlx_layout_end(&ctx);
            test_frame_end(&ctx);
        } while (wlx_frame_delay(&ctx) == 0.0f && ++frames < 10);
        ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);   // at rest
        ASSERT_EQ_INT(step == 1, focused);
        ASSERT_EQ_INT(focused, named);               // and what is on screen is right
    }
    wlx_context_destroy(&ctx);
}

static WLX_Text_Style _fd_tinted(WLX_Text_Style style, void *user) {
    (void)user;
    style.color = (WLX_Color){ 250, 20, 20, 255 };
    return style;
}

// Text leaves through the style transform: installing one changes what is
// drawn although no command changed. A colour-only transform leaves every
// measurement and so every recorded command as it was; only the text
// environment the digest starts from tells the frames apart.
TEST(frame_digest_follows_the_style_transform) {
    WLX_Context ctx;
    _fd_reset(&ctx);
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(_fd_settle(&ctx, 300, 250, 3) <= 3);
    uint64_t plain = ctx.frame_digest;

    wlx_set_style_transform(&ctx, _fd_tinted, NULL);
    _fd_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(ctx.frame_digest != plain);
    ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
    ASSERT_TRUE(_fd_settle(&ctx, 300, 250, 3) <= 3);
    ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

    wlx_set_style_transform(&ctx, NULL, NULL);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Measurements that settle a frame late
// ============================================================================

static float _fd_spacer = 10.0f;
static int   _fd_extra_rows = 4;

// An auto-height scroll panel of twelve 30 px rows in a 400x300 root, then
// either a blank spacer (mode 0) or colour rows past the viewport, culled
// (mode 1): growth that draws nothing in the frame that measures it.
static void _fd_panel_frame(WLX_Context *ctx, int mode) {
    test_frame_begin(ctx, 300, 250, false, false);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    wlx_scroll_panel_begin(ctx, WLX_SCROLL_AUTO_HEIGHT);
    wlx_layout_begin_auto(ctx, WLX_VERT, 0);
    for (int i = 0; i < 12; i++) {
        wlx_push_id(ctx, (WLX_Id)(i + 1));
        wlx_layout_auto_slot_px(ctx, 30);
        wlx_label(ctx, "row", .height = 30);
        wlx_pop_id(ctx);
    }
    if (mode == 0) {
        wlx_layout_auto_slot_px(ctx, _fd_spacer);
        wlx_widget(ctx, .height = _fd_spacer);
    } else {
        for (int i = 0; i < _fd_extra_rows; i++) {
            wlx_push_id(ctx, (WLX_Id)(100 + i));
            wlx_layout_auto_slot_px(ctx, 30);
            wlx_widget(ctx, .height = 30, .back_color = (WLX_Color){ 90, 40, 40, 255 });
            wlx_pop_id(ctx);
        }
    }
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

// The panel draws its scrollbar from the height the frame before measured.
// When the frame that measures a new height draws nothing new, it asks for
// the frame that draws the scrollbar for it.
TEST(frame_delay_scroll_panel_growth_asks_for_its_scrollbar) {
    for (int mode = 0; mode < 2; mode++) {
        WLX_Context ctx;
        _fd_reset(&ctx);
        wlx_set_cull_offscreen(&ctx, mode == 1);
        _fd_spacer = 10.0f;
        _fd_extra_rows = 4;
        int n = 0;
        do { _fd_panel_frame(&ctx, mode); } while (wlx_frame_delay(&ctx) == 0.0f && ++n < 6);
        ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

        _fd_spacer += 600.0f;                        // the application's data grew
        _fd_extra_rows += 20;
        uint64_t before = ctx.frame_digest;
        _fd_panel_frame(&ctx, mode);                 // measures the new height
        ASSERT_TRUE(ctx.frame_digest == before);     // and draws nothing new
        ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
        _fd_panel_frame(&ctx, mode);
        ASSERT_TRUE(ctx.frame_digest != before);     // the thumb for the new height
        n = 0;
        do { _fd_panel_frame(&ctx, mode); } while (wlx_frame_delay(&ctx) == 0.0f && ++n < 6);
        ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);
        wlx_context_destroy(&ctx);
    }
}

// A grid CONTENT column (variant 0) or row (variant 1) holding a label whose
// explicit size the application grows: the label is clamped to last
// frame's track, so the frame draws what the last drew, and its neighbour
// moves only in the next.
static void _fd_grid_frame(WLX_Context *ctx, int variant, float size) {
    test_frame_begin(ctx, 5, 5, false, false);
    if (variant == 0) {
        WLX_Slot_Size cs[] = { WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) };
        wlx_grid_begin(ctx, 1, 2, .col_sizes = cs);
        wlx_label(ctx, "key", .font_size = 20, .width = size);
        wlx_label(ctx, "value", .font_size = 20);
        wlx_grid_end(ctx);
    } else {
        WLX_Slot_Size rs[] = { WLX_SLOT_CONTENT, WLX_SLOT_PX(40) };
        wlx_grid_begin(ctx, 2, 1, .row_sizes = rs);
        wlx_label(ctx, "key", .font_size = 20, .height = size, .content_align = WLX_TOP_LEFT);
        wlx_label(ctx, "value", .font_size = 20, .content_align = WLX_TOP_LEFT);
        wlx_grid_end(ctx);
    }
    test_frame_end(ctx);
}

TEST(frame_delay_grid_content_track_growth_asks_to_settle) {
    for (int variant = 0; variant < 2; variant++) {
        WLX_Context ctx;
        _fd_reset(&ctx);
        float from = variant == 0 ? 100.0f : 30.0f, to = variant == 0 ? 150.0f : 60.0f;
        for (int i = 0; i < 6; i++) _fd_grid_frame(&ctx, variant, from);
        ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);

        uint64_t before = ctx.frame_digest;
        _fd_grid_frame(&ctx, variant, to);           // measures the larger track
        ASSERT_TRUE(ctx.frame_digest == before);
        ASSERT_EQ_F(0.0f, wlx_frame_delay(&ctx), 0.0f);
        _fd_grid_frame(&ctx, variant, to);
        ASSERT_TRUE(ctx.frame_digest != before);     // the neighbour moved
        int n = 0;
        do { _fd_grid_frame(&ctx, variant, to); } while (wlx_frame_delay(&ctx) == 0.0f && ++n < 6);
        ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);
        wlx_context_destroy(&ctx);
    }
}

SUITE(frame_demand) {
    RUN_TEST(frame_delay_reads_zero_before_the_first_end);
    RUN_TEST(frame_delay_static_ui_settles_to_unset);
    RUN_TEST(frame_digest_equal_for_identical_frames);
    RUN_TEST(frame_digest_follows_the_range_offset);
    RUN_TEST(replay_translates_every_position_and_nothing_else);
    RUN_TEST(frame_digest_sees_text_bytes_and_colour);
    RUN_TEST(frame_digest_folds_every_backend_argument);
    RUN_TEST(frame_delay_input_asks_for_the_following_frame);
    RUN_TEST(frame_delay_repeated_input_event_asks_each_time);
    RUN_TEST(frame_delay_held_unmoving_button_settles);
    RUN_TEST(frame_delay_event_that_changes_nothing_settles_after_one_frame);
    RUN_TEST(frame_delay_focused_field_waits_for_the_blink_edge);
    RUN_TEST(frame_delay_caret_starts_visible_after_a_rest);
    RUN_TEST(frame_delay_tooltip_waits_for_its_delay);
    RUN_TEST(frame_delay_tooltip_restarts_after_the_pointer_leaves);
    RUN_TEST(frame_delay_tooltip_restarts_when_its_anchor_returns);
    RUN_TEST(frame_delay_drag_autoscroll_runs_to_the_end);
    RUN_TEST(frame_delay_drag_autoscroll_asks_through_an_unchanged_step);
    RUN_TEST(frame_delay_drag_past_an_unscrollable_field_rests);
    RUN_TEST(frame_request_earliest_wins);
    RUN_TEST(frame_request_bounds_and_lifetime);
    RUN_TEST(frame_input_digest_folds_every_held_field);
    RUN_TEST(frame_input_digest_one_frame_fields_raise_the_event_only);
    RUN_TEST(frame_digest_includes_the_focus_ring);
    RUN_TEST(frame_delay_focus_moved_out_of_view_asks_for_the_next_frame);
    RUN_TEST(frame_digest_follows_the_style_transform);
    RUN_TEST(frame_delay_scroll_panel_growth_asks_for_its_scrollbar);
    RUN_TEST(frame_delay_grid_content_track_growth_asks_to_settle);
}
