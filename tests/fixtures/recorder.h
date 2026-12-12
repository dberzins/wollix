// recorder.h - a backend that records every draw call, for the tests that
// check what a frame drew. Include after test_mock_backend.h.
//
//   ctx->backend = rec_backend();   the mock backend, every draw recorded
//   rec_reset();                    empty the log
//   rec_count(WLX_CMD_RECT)         how many calls of one kind
//   rec_count_color(WLX_CMD_RECT, c) how many of one kind in one color
//   rec_has(WLX_CMD_RECT, c, r, eps) whether one of a kind drew in c at r
//   rec_nth(WLX_CMD_TEXTURE, i)     the i-th call of one kind
//   rec_last(WLX_CMD_RECT)          the last call of one kind
//   rec_log[0 .. rec_len)           every call, in call order
//   rec_find, rec_find_color, rec_find_text   an index into the log, or -1
//   rec_ctx_init, rec_frame_begin, rec_frame_end, rec_marker   frames over it
//
// rec_nth and rec_last return a zeroed call (type WLX_CMD_TYPE_COUNT) when
// there is no such call, so a test reads zeros instead of crashing; assert
// the count first where it matters. Text measuring stays the mock's.

#ifndef TESTS_FIXTURES_RECORDER_H_
#define TESTS_FIXTURES_RECORDER_H_

#define REC_CAP 16384
#define REC_TEXT_CAP 128

typedef struct {
    WLX_Cmd_Type type;
    // The call's bounds: a circle's or ring's box, a line's
    // (x1, y1, x2 - x1, y2 - y1), a text's (x, y, 0, 0), a texture's
    // destination, a scissor's rect.
    WLX_Rect rect;
    WLX_Color color;              // a texture's tint; a text's style color
    float thick;                  // outlines and lines
    float roundness;
    int segments;
    float radius;                 // a circle's radius; a ring's outer radius
    float inner_r;                // a ring's inner radius
    float x1, y1, x2, y2;         // a line's end points
    WLX_Texture texture;
    WLX_Rect src;                 // a texture's source rect
    WLX_Text_Style style;
    char text[REC_TEXT_CAP];      // a NUL-terminated copy, cut at the cap
    size_t text_len;              // the length the core passed
} Rec_Call;

static Rec_Call rec_log[REC_CAP];
static size_t rec_len = 0;
static const Rec_Call rec_none = { .type = WLX_CMD_TYPE_COUNT };

static inline void rec_reset(void) { rec_len = 0; }

// The next free entry, zeroed, or NULL once the log is full.
static inline Rec_Call *rec_push(WLX_Cmd_Type type) {
    if (rec_len >= REC_CAP) return NULL;
    Rec_Call *c = &rec_log[rec_len++];
    memset(c, 0, sizeof(*c));
    c->type = type;
    return c;
}

static inline size_t rec_count(WLX_Cmd_Type type) {
    size_t n = 0;
    for (size_t i = 0; i < rec_len; i++) n += rec_log[i].type == type;
    return n;
}

// How many calls of one kind drew in one color.
static inline size_t rec_count_color(WLX_Cmd_Type type, WLX_Color color) {
    size_t n = 0;
    for (size_t i = 0; i < rec_len; i++) {
        n += rec_log[i].type == type && wlx_color_eq(rec_log[i].color, color);
    }
    return n;
}

// Whether a call of one kind drew in one color at a rect, each edge within eps.
static inline bool rec_has(WLX_Cmd_Type type, WLX_Color color, WLX_Rect r, float eps) {
    for (size_t i = 0; i < rec_len; i++) {
        const Rec_Call *c = &rec_log[i];
        if (c->type != type || !wlx_color_eq(c->color, color)) continue;
        if (fabsf(c->rect.x - r.x) <= eps && fabsf(c->rect.y - r.y) <= eps &&
            fabsf(c->rect.w - r.w) <= eps && fabsf(c->rect.h - r.h) <= eps) return true;
    }
    return false;
}

static inline const Rec_Call *rec_nth(WLX_Cmd_Type type, size_t index) {
    for (size_t i = 0; i < rec_len; i++) {
        if (rec_log[i].type != type) continue;
        if (index == 0) return &rec_log[i];
        index--;
    }
    return &rec_none;
}

static inline const Rec_Call *rec_last(WLX_Cmd_Type type) {
    for (size_t i = rec_len; i > 0; i--) {
        if (rec_log[i - 1].type == type) return &rec_log[i - 1];
    }
    return &rec_none;
}

static void rec_draw_rect(WLX_Rect r, WLX_Color c, void *user) {
    (void)user;
    Rec_Call *e = rec_push(WLX_CMD_RECT);
    if (e) { e->rect = r; e->color = c; }
}

static void rec_draw_rect_lines(WLX_Rect r, float thick, WLX_Color c, void *user) {
    (void)user;
    Rec_Call *e = rec_push(WLX_CMD_RECT_LINES);
    if (e) { e->rect = r; e->thick = thick; e->color = c; }
}

static void rec_draw_rect_rounded(WLX_Rect r, float roundness, int segments, WLX_Color c, void *user) {
    (void)user;
    Rec_Call *e = rec_push(WLX_CMD_RECT_ROUNDED);
    if (e) { e->rect = r; e->roundness = roundness; e->segments = segments; e->color = c; }
}

static void rec_draw_rect_rounded_lines(WLX_Rect r, float roundness, int segments, float thick,
                                        WLX_Color c, void *user) {
    (void)user;
    Rec_Call *e = rec_push(WLX_CMD_RECT_ROUNDED_LINES);
    if (e) {
        e->rect = r; e->roundness = roundness; e->segments = segments;
        e->thick = thick; e->color = c;
    }
}

static void rec_draw_circle(float cx, float cy, float radius, int segments, WLX_Color c, void *user) {
    (void)user;
    Rec_Call *e = rec_push(WLX_CMD_CIRCLE);
    if (e) {
        e->rect = (WLX_Rect){ cx - radius, cy - radius, radius * 2, radius * 2 };
        e->radius = radius; e->segments = segments; e->color = c;
    }
}

static void rec_draw_ring(float cx, float cy, float inner_r, float outer_r, int segments,
                          WLX_Color c, void *user) {
    (void)user;
    Rec_Call *e = rec_push(WLX_CMD_RING);
    if (e) {
        e->rect = (WLX_Rect){ cx - outer_r, cy - outer_r, outer_r * 2, outer_r * 2 };
        e->radius = outer_r; e->inner_r = inner_r; e->segments = segments; e->color = c;
    }
}

static void rec_draw_line(float x1, float y1, float x2, float y2, float thick, WLX_Color c, void *user) {
    (void)user;
    Rec_Call *e = rec_push(WLX_CMD_LINE);
    if (e) {
        e->rect = (WLX_Rect){ x1, y1, x2 - x1, y2 - y1 };
        e->x1 = x1; e->y1 = y1; e->x2 = x2; e->y2 = y2;
        e->thick = thick; e->color = c;
    }
}

static void rec_draw_text(const char *text, size_t text_len, float x, float y, WLX_Text_Style style,
                          void *user) {
    (void)user;
    Rec_Call *e = rec_push(WLX_CMD_TEXT);
    if (!e) return;
    e->rect = (WLX_Rect){ x, y, 0, 0 };
    e->style = style;
    e->color = style.color;
    e->text_len = text_len;
    size_t n = 0;
    if (text != NULL) {
        for (; n < REC_TEXT_CAP - 1 && n < text_len; n++) e->text[n] = text[n];
    }
    e->text[n] = '\0';
}

static void rec_draw_texture(WLX_Texture tex, WLX_Rect src, WLX_Rect dst, WLX_Color tint, void *user) {
    (void)user;
    Rec_Call *e = rec_push(WLX_CMD_TEXTURE);
    if (e) { e->rect = dst; e->src = src; e->texture = tex; e->color = tint; }
}

static void rec_begin_scissor(WLX_Rect r, void *user) {
    (void)user;
    Rec_Call *e = rec_push(WLX_CMD_SCISSOR_BEGIN);
    if (e) e->rect = r;
}

static void rec_end_scissor(void *user) {
    (void)user;
    (void)rec_push(WLX_CMD_SCISSOR_END);
}

// A texture of a size, with no pixels behind it: the recorder keeps the
// call, nothing draws.
static inline WLX_Texture rec_texture(int w, int h) {
    return (WLX_Texture){ .handle = 0, .width = w, .height = h };
}

static inline WLX_Backend rec_backend(void) {
    WLX_Backend b = mock_backend();
    b.draw_rect               = rec_draw_rect;
    b.draw_rect_lines         = rec_draw_rect_lines;
    b.draw_rect_rounded       = rec_draw_rect_rounded;
    b.draw_rect_rounded_lines = rec_draw_rect_rounded_lines;
    b.draw_circle             = rec_draw_circle;
    b.draw_ring               = rec_draw_ring;
    b.draw_line               = rec_draw_line;
    b.draw_text               = rec_draw_text;
    b.draw_texture            = rec_draw_texture;
    b.begin_scissor           = rec_begin_scissor;
    b.end_scissor             = rec_end_scissor;
    return b;
}

// ============================================================================
// Frames over the recorder, and lookups by position in the log
// ============================================================================

// A context with the recording backend and no theme, root rect w x h.
static inline void rec_ctx_init(WLX_Context *ctx, float w, float h) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->backend = rec_backend();
    ctx->rect = wlx_rect(0, 0, w, h);
}

// test_frame_begin on an empty log.
static inline void rec_frame_begin(WLX_Context *ctx, int mx, int my,
                                   bool mouse_down, bool mouse_clicked) {
    rec_reset();
    test_frame_begin(ctx, mx, my, mouse_down, mouse_clicked);
}

// Ends every open layout, then the frame; the replay fills the log.
static inline void rec_frame_end(WLX_Context *ctx) {
    while (ctx->arena.layouts.count > 0) {
        wlx_layout_end(ctx);
    }
    wlx_end(ctx);
}

// The index of the first call of a kind at or after start, or -1.
static inline int rec_find(WLX_Cmd_Type type, size_t start) {
    for (size_t i = start; i < rec_len; i++) {
        if (rec_log[i].type == type) return (int)i;
    }
    return -1;
}

// The index of the first rect in exactly color c at or after start, or -1.
static inline int rec_find_color(WLX_Color c, size_t start) {
    for (size_t i = start; i < rec_len; i++) {
        if (rec_log[i].type == WLX_CMD_RECT && wlx_color_eq(rec_log[i].color, c)) return (int)i;
    }
    return -1;
}

// The index of the first text containing substr at or after start, or -1.
static inline int rec_find_text(const char *substr, size_t start) {
    for (size_t i = start; i < rec_len; i++) {
        if (rec_log[i].type == WLX_CMD_TEXT && strstr(rec_log[i].text, substr) != NULL) return (int)i;
    }
    return -1;
}

// Marker colors, one per slot, so a test finds each slot's rect by color.
static const WLX_Color MARK_A = {250, 1, 1, 255};
static const WLX_Color MARK_B = {1, 250, 1, 255};
static const WLX_Color MARK_C = {1, 1, 250, 255};
static const WLX_Color MARK_D = {250, 250, 1, 255};

// Takes the next slot and fills its rect in color c.
static inline void rec_marker(WLX_Context *ctx, WLX_Color c, float h) {
    WLX_Widget_Rect wg = wlx_widget_begin(ctx, (WLX_Widget_Layout){.pos = -1, .span = 1, .height = h},
                                          __FILE__, __LINE__);
    wlx_draw_rect(ctx, wg.rect, c);
}

#endif // TESTS_FIXTURES_RECORDER_H_
