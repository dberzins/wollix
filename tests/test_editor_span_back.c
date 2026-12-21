// test_editor_span_back.c - per-span background on wlx_editor
// (.span_back_color): what is painted, where, under what, and that nothing
// else about the frame changes.
//
// A mark in the right line is not yet a mark behind the right text. The
// random test therefore lets the text colour hook name the clusters that
// touch a hit, one cluster at a time, and compares every glyph run it draws
// with the paint: a hit's run lies inside the paint, any other run outside.
//
// Geometry model: 10 px lines at font_size 10 and, unless a test asks for the
// proportional measure, 5 px a byte with tab stops every 20 px. Fixture:
// 400x100 context, content_padding 4, border 0 -> text area {9,4,..,92}, 74
// bytes a row when wrapped. Every frame of a test goes through sb_frame_input,
// since the editor's state is keyed by its call site. Reuses the recorder and
// the grapheme corpora of fixtures/.

#define SB_CAP 320000

static const WLX_Color SB_HIT = { 200, 160, 0, 110 };
static const WLX_Color SB_CUR = { 255, 120, 0, 200 };
static const WLX_Color SB_RED = { 255, 0, 0, 255 };

static char   sb_doc[SB_CAP];
static size_t sb_len;
static bool   sb_wrap, sb_disabled, sb_numbers, sb_editable, sb_focused;
static float  sb_opacity;          // < 0 = leave the default
static float  sb_width;            // the editor's own, -1 = the slot's
static WLX_Text_Span_Color_Fn sb_back, sb_text;
static void  *sb_back_user, *sb_text_user;
static WLX_Editor_View sb_view;
static WLX_Editor_Request sb_request;
static int    sb_measures;

static void sb_reset(bool wrap) {
    sb_wrap = wrap;
    sb_disabled = sb_numbers = sb_editable = sb_focused = false;
    sb_opacity = -1.0f;
    sb_width = -1.0f;
    sb_back = sb_text = NULL;
    sb_back_user = sb_text_user = NULL;
    memset(&sb_view, 0, sizeof(sb_view));
    memset(&sb_request, 0, sizeof(sb_request));
    sb_len = 0;
}

static void sb_set(const char *text) {
    sb_len = strlen(text);
    memcpy(sb_doc, text, sb_len + 1);
}

static void sb_frame_input(WLX_Context *ctx, const WLX_Input_State *in) {
    rec_reset();
    sb_measures = 0;
    test_frame_begin_input(ctx, in);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    WLX_Editor_Opt opt = wlx_default_editor_opt(.content_padding = 4, .font_size = 10,
        .border_width = 0, .width = sb_width, .wrap = sb_wrap, .disabled = sb_disabled,
        .read_only = !sb_editable,
        .line_numbers = sb_numbers, .out_focused = &sb_focused, .out_view = &sb_view,
        .request = &sb_request, .span_color = sb_text, .span_color_user = sb_text_user,
        .span_back_color = sb_back, .span_back_color_user = sb_back_user);
    if (sb_opacity >= 0.0f) opt.opacity = sb_opacity;
    (void)wlx_editor_impl(ctx, NULL, sb_doc, sizeof(sb_doc), &sb_len, opt, "sb_editor", 1);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

static void sb_idle(WLX_Context *ctx) {
    WLX_Input_State in = { .mouse_x = 900, .mouse_y = 900 };
    sb_frame_input(ctx, &in);
}

static void sb_click(WLX_Context *ctx, int x, int y) {
    WLX_Input_State in = { .mouse_x = x, .mouse_y = y, .mouse_clicked = true, .mouse_down = true };
    sb_frame_input(ctx, &in);
    sb_idle(ctx);
}

static void sb_select(WLX_Context *ctx, size_t anchor, size_t cursor) {
    sb_request.select = true;
    sb_request.anchor = anchor;
    sb_request.cursor = cursor;
    sb_idle(ctx);
}

static void sb_reveal(WLX_Context *ctx, WLX_Editor_Reveal how, size_t start, size_t end) {
    sb_request.reveal = how;
    sb_request.offset = start;
    sb_request.offset_end = end;
    sb_idle(ctx);
}

static void sb_init(WLX_Context *ctx) {
    test_ctx_init(ctx, 400, 100);
    ctx->backend = rec_backend();
}

// Run a test body unwrapped and wrapped.
static void sb_both(void (*body)(WLX_Context *ctx)) {
    for (int wrap = 0; wrap < 2; wrap++) {
        WLX_Context ctx;
        sb_init(&ctx);
        sb_reset(wrap == 1);
        body(&ctx);
        wlx_context_destroy(&ctx);
    }
}

// ============================================================================
// Callbacks
// ============================================================================

// The hit list and its callback, as docs/WIDGETS.md prints them.
typedef struct {
    const size_t *at;   // where each hit starts, in order
    size_t count;
    const char *needle; // what was searched for
    size_t length;      // of the needle, and so of every hit
    size_t current;     // the one the view is at
} SB_Hits;

static WLX_Color sb_hit_back(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    const SB_Hits *hits = (const SB_Hits *)user;
    // The first hit that ends after the offset. It can start before it: a row,
    // or the part of it in view, can begin in the middle of a hit.
    size_t lo = 0, hi = hits->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (hits->at[mid] + hits->length <= q->offset) lo = mid + 1;
        else hi = mid;
    }
    if (lo == hits->count || hits->at[lo] >= q->limit) return (WLX_Color){0};  // none in this row
    if (hits->at[lo] > q->offset) {   // the text before the hit
        *span_end = hits->at[lo];
        return (WLX_Color){0};
    }
    size_t end = hits->at[lo] + hits->length;
    if (end < q->limit) *span_end = end;
    // The text may have been edited since the search: mark what still matches.
    if (end > q->length || memcmp(q->text + hits->at[lo], hits->needle, hits->length) != 0) return (WLX_Color){0};
    return lo == hits->current ? SB_CUR : SB_HIT;
}

#define SB_MAX_HITS 4096
static size_t sb_at[SB_MAX_HITS];

static SB_Hits sb_find(const char *needle) {
    SB_Hits hits = { .at = sb_at, .needle = needle, .length = strlen(needle), .current = (size_t)-1 };
    for (size_t i = 0; i + hits.length <= sb_len && hits.count < SB_MAX_HITS; ) {
        if (memcmp(sb_doc + i, needle, hits.length) == 0) {
            sb_at[hits.count++] = i;
            i += hits.length;
        } else {
            i++;
        }
    }
    return hits;
}

// One hit of `length` bytes at `at`, the current one.
static SB_Hits sb_one(size_t at, size_t length) {
    sb_at[0] = at;
    return (SB_Hits){ .at = sb_at, .count = 1, .needle = sb_doc + at, .length = length, .current = 0 };
}

// Mark a list, kept here for the callbacks that point at it.
static SB_Hits sb_marked;

static void sb_mark(SB_Hits hits) {
    sb_marked = hits;
    sb_back = sb_hit_back;
    sb_back_user = &sb_marked;
}

// Red for every cluster that shares a byte with a hit, asked one cluster at a
// time by the text colour hook.
static WLX_Color sb_judge(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    const SB_Hits *hits = (const SB_Hits *)user;
    *span_end = wlx_text_unit_next(q->text, q->length, q->offset);
    for (size_t i = 0; i < hits->count; i++) {
        if (hits->at[i] < *span_end && hits->at[i] + hits->length > q->offset) return SB_RED;
    }
    return (WLX_Color){0};
}

static int sb_asked;

static WLX_Color sb_nothing(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    (void)q;
    (void)span_end;
    (void)user;
    sb_asked++;
    return (WLX_Color){0};
}

static WLX_Color sb_color;

static WLX_Color sb_constant(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    (void)q;
    (void)span_end;
    (void)user;
    return sb_color;
}

// ============================================================================
// The paint
// ============================================================================

#define SB_MAX_PAINT 2048
static WLX_Rect sb_paint[SB_MAX_PAINT];
static int sb_paint_count;

// Collect the frame's background rects, in draw order, cut sideways to the
// clip they draw under.
static void sb_collect(void) {
    sb_paint_count = 0;
    WLX_Rect clip = { 0, 0, 400, 100 };
    for (size_t i = 0; i < rec_len && sb_paint_count < SB_MAX_PAINT; i++) {
        if (rec_log[i].type == WLX_CMD_SCISSOR_BEGIN) clip = rec_log[i].rect;
        if (rec_log[i].type != WLX_CMD_RECT
            || (!wlx_color_eq(rec_log[i].color, SB_HIT) && !wlx_color_eq(rec_log[i].color, SB_CUR))) continue;
        WLX_Rect r = rec_log[i].rect;
        float end = r.x + r.w < clip.x + clip.w ? r.x + r.w : clip.x + clip.w;
        if (r.x < clip.x) r.x = clip.x;
        r.w = end - r.x;
        sb_paint[sb_paint_count++] = r;
    }
}

#define SB_EXPECT_PAINT(i, px, py, pw) do {                                        \
    ASSERT_TRUE((i) < sb_paint_count);                                             \
    ASSERT_EQ_RECT(sb_paint[(i)], ((WLX_Rect){ (px), (py), (pw), 10.0f }), 0.01f); \
} while (0)

// Byte-linear x of a document's column on an unscrolled, tab-free row.
static float sb_x(size_t column) { return 9.0f + 5.0f * (float)column; }

// A proportional measure, 2 to 9 px a byte at font_size 10; with sb_kern the
// pairs AV, VA and To close up, so a run is narrower than its parts.
static bool sb_kern;

static float sb_run_width(const char *t, size_t n) {
    float w = 0.0f;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)t[i];
        w += (c == 'i' || c == 'l' || c == ' ') ? 2.25f : (c == 'm' || c == 'W') ? 9.0f : 5.25f;
        if (sb_kern && i > 0) {
            char p = t[i - 1];
            if ((p == 'A' && c == 'V') || (p == 'V' && c == 'A') || (p == 'T' && c == 'o')) w -= 1.25f;
        }
    }
    return w;
}

static void sb_measure(const char *t, size_t n, WLX_Text_Style style, float *w, float *h, void *user) {
    (void)style;
    (void)user;
    sb_measures++;
    if (w != NULL) *w = sb_run_width(t, n);
    if (h != NULL) *h = 10.0f;
}

static size_t sb_advances(const char *t, size_t len, WLX_Text_Style style,
    const size_t *unit_ends, size_t unit_count, float *out, void *user)
{
    (void)len;
    (void)style;
    (void)user;
    for (size_t i = 0; i < unit_count; i++) out[i] = sb_run_width(t, unit_ends[i]);
    return unit_count;
}

// ============================================================================
// The right text is painted, and nothing else
// ============================================================================

static unsigned sb_seed;
static unsigned sb_rand(unsigned below) {
    sb_seed = sb_seed * 1103515245u + 12345u;
    return ((sb_seed >> 8) & 0xffffffu) % below;
}

// The same call, field by field (the structs have padding).
static bool sb_same_call(const Rec_Call *a, const Rec_Call *b) {
    return a->type == b->type && wlx_color_eq(a->color, b->color)
        && a->rect.x == b->rect.x && a->rect.y == b->rect.y
        && a->rect.w == b->rect.w && a->rect.h == b->rect.h
        && a->text_len == b->text_len && strcmp(a->text, b->text) == 0;
}

// How much of [x0, x1) on the row at y the paint covers, counting twice what
// is painted twice.
static float sb_covered(float x0, float x1, float y) {
    float sum = 0.0f;
    for (int i = 0; i < sb_paint_count; i++) {
        WLX_Rect r = sb_paint[i];
        if (y < r.y - 0.01f || y >= r.y + r.h - 0.01f) continue;
        float a = r.x > x0 ? r.x : x0;
        float b = r.x + r.w < x1 ? r.x + r.w : x1;
        if (b > a) sum += b - a;
    }
    return sum;
}

static bool sb_same_paint(const WLX_Rect *was, int count) {
    if (count != sb_paint_count) return false;
    for (int i = 0; i < count; i++) {
        if (fabsf(was[i].x - sb_paint[i].x) > 0.01f || fabsf(was[i].y - sb_paint[i].y) > 0.01f
            || fabsf(was[i].w - sb_paint[i].w) > 0.01f) return false;
    }
    return true;
}

// Compare the paint with the judge's glyph runs. Returns the hits' runs read,
// or -1 at the first run on the wrong side. Runs are read inside the clip they
// draw under; the line numbers have a clip of their own and are never red.
static int sb_check_judge(void) {
    int red = 0;
    WLX_Rect clip = { 0, 0, 400, 100 };
    for (size_t i = 0; i < rec_len; i++) {
        const Rec_Call *c = &rec_log[i];
        if (c->type == WLX_CMD_SCISSOR_BEGIN) clip = c->rect;
        if (c->type != WLX_CMD_TEXT || c->text_len >= REC_TEXT_CAP) continue;
        float x0 = c->rect.x, x1 = x0 + sb_run_width(c->text, c->text_len);
        if (x0 < clip.x) x0 = clip.x;
        if (x1 > clip.x + clip.w) x1 = clip.x + clip.w;
        if (x1 - x0 < 0.02f || c->rect.y >= clip.y + clip.h || c->rect.y + 10.0f <= clip.y) continue;
        bool hit = wlx_color_eq(c->color, SB_RED);
        float covered = sb_covered(x0, x1, c->rect.y);
        if (fabsf(covered - (hit ? x1 - x0 : 0.0f)) > 0.05f) return -1;
        red += hit;
    }
    return red;
}

static void sb_random_doc(void) {
    static const char *words[] = {
        "timeout", "time", "im", GR_EACUTE "t", "e" GR_MARK GR_MARK, GR_FAMILY, "\t", "  ",
        "mmm", "ill", "x", GR_FLAG, ".",
    };
    sb_len = 0;
    unsigned lines = 1 + sb_rand(30);
    for (unsigned l = 0; l < lines; l++) {
        unsigned n = sb_rand(9) == 0 ? 150 + sb_rand(700) : sb_rand(14);
        while (n-- > 0) {
            const char *w = words[sb_rand(sizeof(words) / sizeof(words[0]))];
            size_t k = strlen(w);
            memcpy(sb_doc + sb_len, w, k);
            sb_len += k;
        }
        sb_doc[sb_len++] = '\n';
    }
}

// Random documents, hits and places: the paint agrees with the judge, the
// next idle frame paints the same, and the text, the report and the measuring
// are those of a frame without the callback.
TEST(span_back_paints_exactly_the_hits) {
    static const char *needles[] = { "timeout", "e", "im", "t", GR_MARK, GR_WOMAN, GR_RI_V, "m", " " };
    static Rec_Call plain[REC_CAP];
    static WLX_Rect first[SB_MAX_PAINT];
    long judged = 0;
    for (unsigned seed = 1; seed <= 120; seed++) {
        sb_seed = seed * 7919u;
        WLX_Context ctx;
        sb_init(&ctx);
        sb_reset(seed & 1);
        sb_kern = false;
        sb_numbers = sb_rand(2) == 0;
        ctx.backend.measure_text = sb_measure;
        if (sb_rand(3) != 0) ctx.backend.measure_text_advances = sb_advances;
        sb_random_doc();
        SB_Hits hits = sb_find(needles[sb_rand(sizeof(needles) / sizeof(needles[0]))]);
        for (int jump = 0; jump < 4 && hits.count > 0; jump++) {
            hits.current = sb_rand((unsigned)hits.count);
            size_t at = hits.at[hits.current];
            sb_mark(hits);
            sb_reveal(&ctx, sb_rand(2) ? WLX_EDITOR_REVEAL_CENTER : WLX_EDITOR_REVEAL_NEAREST,
                at, at + hits.length);
            sb_collect();
            int first_count = sb_paint_count;
            memcpy(first, sb_paint, sizeof(first));
            sb_idle(&ctx);
            sb_collect();
            ASSERT_TRUE(sb_same_paint(first, first_count));
            ASSERT_TRUE(sb_paint_count > 0);
            for (int i = 0; i < sb_paint_count; i++)   // rows and text out of view are left out
                ASSERT_TRUE(sb_paint[i].w > 0.0f && sb_paint[i].y > -6.0f && sb_paint[i].y < 96.0f);
            sb_idle(&ctx);   // the frame after a jump may still measure, marked or not
            int marked_measures = sb_measures;
            WLX_Editor_View marked_view = sb_view;
            size_t texts = 0;
            for (size_t i = 0; i < rec_len; i++)
                if (rec_log[i].type == WLX_CMD_TEXT) plain[texts++] = rec_log[i];

            sb_back = NULL;
            sb_idle(&ctx);
            ASSERT_EQ_INT(sb_measures, marked_measures);
            ASSERT_TRUE(memcmp(&marked_view, &sb_view, sizeof(sb_view)) == 0);
            ASSERT_EQ_INT((long)texts, (long)rec_count(WLX_CMD_TEXT));
            for (size_t i = 0; i < texts; i++)
                ASSERT_TRUE(sb_same_call(&plain[i], rec_nth(WLX_CMD_TEXT, i)));

            sb_text = sb_judge;
            sb_text_user = &sb_marked;
            sb_idle(&ctx);
            sb_text = NULL;
            int red = sb_check_judge();
            if (red < 0) printf("    seed %u, jump %d, wrap %d\n", seed, jump, sb_wrap);
            ASSERT_TRUE(red >= 0);
            judged += red;
        }
        wlx_context_destroy(&ctx);
    }
    ASSERT_TRUE(judged > 5000);
}

static void span_back_places_the_hits_case(WLX_Context *ctx) {
    sb_set("a timeout b\n\ntimeout\nend");
    SB_Hits hits = sb_find("timeout");
    hits.current = 1;
    sb_mark(hits);
    sb_idle(ctx);
    sb_collect();
    ASSERT_EQ_INT(2, sb_paint_count);
    SB_EXPECT_PAINT(0, sb_x(2), 4.0f, 35.0f);
    SB_EXPECT_PAINT(1, sb_x(0), 24.0f, 35.0f);
    ASSERT_EQ_INT(1, (long)rec_count_color(WLX_CMD_RECT, SB_HIT));
    ASSERT_EQ_INT(1, (long)rec_count_color(WLX_CMD_RECT, SB_CUR));
    ASSERT_FALSE(sb_focused);
}
TEST(span_back_places_the_hits_without_the_focus) { sb_both(span_back_places_the_hits_case); }

// A hit that the row's end cuts goes on at the next row's start, whose first
// question lies in the middle of it.
TEST(span_back_follows_a_hit_onto_the_next_row) {
    WLX_Context ctx;
    sb_init(&ctx);
    sb_reset(true);
    memset(sb_doc, 'x', 200);
    sb_len = 200;
    sb_idle(&ctx);
    size_t row = rec_nth(WLX_CMD_TEXT, 0)->text_len;
    ASSERT_TRUE(row > 20 && row < 100);
    sb_mark(sb_one(row - 3, 8));
    sb_idle(&ctx);
    sb_collect();
    ASSERT_EQ_INT(2, sb_paint_count);
    SB_EXPECT_PAINT(0, sb_x(row - 3), 4.0f, 15.0f);
    SB_EXPECT_PAINT(1, sb_x(0), 14.0f, 25.0f);
    wlx_context_destroy(&ctx);
}

// Only text is painted: not the line break, not the empty line, not the space
// to the right of a short line.
static void span_back_paints_text_only_case(WLX_Context *ctx) {
    sb_set("ab\n\n\r\ncdef\n");
    sb_color = SB_HIT;
    sb_back = sb_constant;
    sb_idle(ctx);
    sb_collect();
    ASSERT_EQ_INT(2, sb_paint_count);
    SB_EXPECT_PAINT(0, sb_x(0), 4.0f, 10.0f);
    SB_EXPECT_PAINT(1, sb_x(0), 34.0f, 20.0f);
}
TEST(span_back_paints_text_only) { sb_both(span_back_paints_text_only_case); }

// One span across a line break paints each line's part of it.
static void span_back_crosses_a_line_break_case(WLX_Context *ctx) {
    sb_set("abcd\nefgh\n");
    sb_mark(sb_one(2, 5));
    sb_idle(ctx);
    sb_collect();
    ASSERT_EQ_INT(2, sb_paint_count);
    SB_EXPECT_PAINT(0, sb_x(2), 4.0f, 10.0f);
    SB_EXPECT_PAINT(1, sb_x(0), 14.0f, 10.0f);
}
TEST(span_back_crosses_a_line_break) { sb_both(span_back_crosses_a_line_break_case); }

// Tabs draw no glyph, so the judge cannot see them: a hit on a tab paints up
// to the tab stop, and hits beside one start and end at it.
static void span_back_on_and_beside_tabs_case(WLX_Context *ctx) {
    sb_set("ab\tcd\t\tef");   // c at 20 px, e at 60 px
    SB_Hits tabs = sb_find("\t");
    sb_mark(tabs);
    sb_idle(ctx);
    sb_collect();
    ASSERT_EQ_INT(3, sb_paint_count);
    SB_EXPECT_PAINT(0, 9.0f + 10.0f, 4.0f, 10.0f);
    SB_EXPECT_PAINT(1, 9.0f + 30.0f, 4.0f, 10.0f);
    SB_EXPECT_PAINT(2, 9.0f + 40.0f, 4.0f, 20.0f);
    SB_Hits beside = sb_find("cd");
    sb_mark(beside);
    sb_idle(ctx);
    sb_collect();
    ASSERT_EQ_INT(1, sb_paint_count);
    SB_EXPECT_PAINT(0, 9.0f + 20.0f, 4.0f, 10.0f);
    SB_Hits across = sb_find("b\tc");
    sb_mark(across);
    sb_idle(ctx);
    sb_collect();
    ASSERT_EQ_INT(1, sb_paint_count);
    SB_EXPECT_PAINT(0, 9.0f + 5.0f, 4.0f, 20.0f);
}
TEST(span_back_on_and_beside_tabs) { sb_both(span_back_on_and_beside_tabs_case); }

// A hit deep in one 300 KB line: painted where its text is drawn, and only
// what is in view is recorded.
static void span_back_in_a_giant_line_case(WLX_Context *ctx) {
    size_t at = sb_wrap ? 700 : 250000;   // wrapped, a line's rows end at its limit
    for (size_t i = 0; i < 300000; i++) sb_doc[i] = (char)(i % 2 == 0 ? 'a' : 'b');
    memcpy(sb_doc + at, "[hit]", 5);
    sb_len = 300000;
    SB_Hits hits = sb_find("[hit]");
    ASSERT_EQ_INT(1, (long)hits.count);
    sb_mark(hits);
    sb_idle(ctx);
    sb_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, at, at + 5);
    for (int frame = 0; frame < 2; frame++) {
        sb_collect();
        ASSERT_EQ_INT(1, sb_paint_count);
        ASSERT_EQ_F(sb_paint[0].w, 25.0f, 0.05f);
        ASSERT_TRUE(sb_paint[0].x >= 9.0f - 0.01f && sb_paint[0].x + 25.0f <= 391.0f + 0.01f);
        WLX_Rect paint = sb_paint[0];
        sb_text = sb_judge;
        sb_text_user = &sb_marked;
        sb_idle(ctx);
        int red = -1;
        for (size_t i = 0; i < rec_len; i++)
            if (rec_log[i].type == WLX_CMD_TEXT && rec_log[i].text[0] == '[') red = (int)i;
        ASSERT_TRUE(red >= 0);
        ASSERT_EQ_F(rec_log[red].rect.x, paint.x, 0.05f);
        ASSERT_EQ_F(rec_log[red].rect.y, paint.y, 0.05f);
        sb_text = NULL;
        sb_idle(ctx);
    }
    // Every other byte a hit, far past both sides of the view: 76 columns show
    // unwrapped, 74 in each of 9 rows wrapped.
    SB_Hits dense = { .at = sb_at, .needle = "a", .length = 1, .current = (size_t)-1 };
    for (size_t i = at > 2000 ? at - 2000 : 0; i < at + 2000; i++)
        if (sb_doc[i] == 'a') sb_at[dense.count++] = i;
    sb_mark(dense);
    sb_idle(ctx);
    sb_collect();
    ASSERT_TRUE(sb_paint_count >= (sb_wrap ? 300 : 34) && sb_paint_count <= (sb_wrap ? 380 : 40));
    for (int i = 0; i < sb_paint_count; i++)
        ASSERT_TRUE(sb_paint[i].x + 5.0f > 9.0f && sb_paint[i].x < 392.0f);
}
TEST(span_back_in_a_giant_line) { sb_both(span_back_in_a_giant_line_case); }

// Every byte a span of its own, and a log of which were asked about.
static size_t sb_first_asked, sb_last_asked, sb_asked_limit, sb_text_limit;

static WLX_Color sb_bytewise(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    (void)user;
    if (sb_asked++ == 0) sb_first_asked = q->offset;
    sb_last_asked = q->offset;
    sb_asked_limit = q->limit;
    *span_end = q->offset + 1;
    return sb_color;
}

// The limit the text colour hook is given for the same row.
static WLX_Color sb_limit_probe(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    (void)span_end;
    (void)user;
    sb_text_limit = q->limit;
    return (WLX_Color){0};
}

// A long unwrapped line is asked about where it shows, not from its start and
// not to its end, whether the answers paint or not. The text at both edges of
// the view is painted as far as it shows.
TEST(span_back_asks_about_the_text_in_view) {
    WLX_Context ctx;
    sb_init(&ctx);
    sb_reset(false);
    memset(sb_doc, 'x', 900);
    sb_len = 900;
    sb_idle(&ctx);
    sb_reveal(&ctx, WLX_EDITOR_REVEAL_NEAREST, 500, 501);
    sb_back = sb_bytewise;
    sb_text = sb_limit_probe;
    for (int paints = 0; paints < 2; paints++) {
        sb_color = paints ? SB_HIT : (WLX_Color){0};
        sb_asked = 0;
        sb_idle(&ctx);
        sb_collect();
        ASSERT_TRUE(sb_asked >= 77 && sb_asked <= 80);   // 383 px of 5 px columns
        ASSERT_TRUE(sb_first_asked > 420 && sb_first_asked <= 500 && sb_last_asked >= 500);
        ASSERT_EQ_INT((long)sb_text_limit, (long)sb_asked_limit);   // still the row's end
        ASSERT_TRUE(sb_asked_limit > sb_last_asked + 10);
        ASSERT_EQ_F(sb_covered(9.0f, 392.0f, 4.0f), paints ? 383.0f : 0.0f, 0.05f);
    }
    sb_text = NULL;
    // A hit that starts left of the view, and one that ends right of it.
    size_t first = sb_first_asked, last = sb_last_asked;
    sb_at[0] = first - 5;
    sb_at[1] = last - 3;
    sb_mark((SB_Hits){ .at = sb_at, .count = 2, .needle = "xxxxxxxx", .length = 8, .current = 0 });
    sb_idle(&ctx);
    sb_collect();
    ASSERT_EQ_INT(2, sb_paint_count);
    ASSERT_EQ_F(sb_paint[0].x, 9.0f, 0.01f);
    ASSERT_TRUE(sb_paint[0].w > 10.0f && sb_paint[0].w <= 15.01f);
    ASSERT_EQ_F(sb_paint[1].x + sb_paint[1].w, 392.0f, 0.01f);
    ASSERT_TRUE(sb_paint[1].w > 10.0f && sb_paint[1].w <= 20.01f);
    wlx_context_destroy(&ctx);
}

// A wrapped row can be wider than the view when one character is. The rows
// keep their stored advances each from its own start, so no row's edges may be
// looked up among another's: every row is painted whole, whatever its place.
TEST(span_back_paints_wrapped_rows_wider_than_the_view) {
    for (size_t lead = 0; lead <= 8; lead++) {
        WLX_Context ctx;
        sb_init(&ctx);
        sb_reset(true);
        sb_width = 50.0f;   // 42 px of text area; a family is 18 bytes, 90 px
        memset(sb_doc, 'a', lead);
        sb_len = lead + (size_t)snprintf(sb_doc + lead, 64, "%s", GR_FAMILY "bcd" GR_FAMILY "ef");
        sb_color = SB_HIT;
        sb_back = sb_constant;
        sb_idle(&ctx);
        sb_collect();
        size_t rows = rec_count(WLX_CMD_TEXT);
        ASSERT_TRUE(rows >= 4);
        ASSERT_EQ_INT((long)rows, sb_paint_count);
        for (size_t i = 0; i < rows; i++)
            ASSERT_EQ_F(sb_paint[i].y, rec_nth(WLX_CMD_TEXT, i)->rect.y, 0.01f);
        wlx_context_destroy(&ctx);
    }
}

// ============================================================================
// Clusters and answers
// ============================================================================

// A hit inside a cluster paints the whole cluster; two hits in one cluster
// paint it once, in the first one's colour.
static void span_back_paints_whole_clusters_case(WLX_Context *ctx) {
    static const struct { const char *text, *needle; size_t column, bytes; } cases[] = {
        { "x " GR_EACUTE " y",  GR_MARK,   2, 3 },
        { "x " GR_EACUTE " y",  "e",       2, 3 },
        { "x " GR_FAMILY " y",  GR_WOMAN,  2, 18 },
        { "x " GR_FLAG " y",    GR_RI_V,   2, 8 },
        { "x " GR_EACUTE " y",  " e",      1, 4 },
        { "x " GR_EACUTE " y",  GR_MARK " ", 2, 4 },
        { "x " GR_FAMILY " y",  GR_FAMILY, 2, 18 },
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        sb_set(cases[i].text);
        SB_Hits hits = sb_find(cases[i].needle);
        ASSERT_EQ_INT(1, (long)hits.count);
        sb_mark(hits);
        sb_idle(ctx);
        sb_collect();
        ASSERT_EQ_INT(1, sb_paint_count);
        SB_EXPECT_PAINT(0, sb_x(cases[i].column), 4.0f, 5.0f * (float)cases[i].bytes);
    }
    sb_set("x a" GR_MARK GR_MARK " y");
    SB_Hits two = sb_find(GR_MARK);
    ASSERT_EQ_INT(2, (long)two.count);
    two.current = 1;
    sb_mark(two);
    sb_idle(ctx);
    sb_collect();
    ASSERT_EQ_INT(1, sb_paint_count);
    SB_EXPECT_PAINT(0, sb_x(2), 4.0f, 25.0f);
    ASSERT_EQ_INT(1, (long)rec_count_color(WLX_CMD_RECT, SB_HIT));
}
TEST(span_back_paints_whole_clusters) { sb_both(span_back_paints_whole_clusters_case); }

// Spans that start inside a cluster another one has painted and go on past
// it: each paints what is new, so nothing is painted twice.
static WLX_Color sb_three_bytes(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    (void)user;
    *span_end = q->offset + 3 < q->limit ? q->offset + 3 : q->limit;
    return SB_HIT;
}

static void span_back_goes_on_past_a_shared_cluster_case(WLX_Context *ctx) {
    sb_set("a" GR_MARK GR_MARK "bc");   // a cluster of 5 bytes; spans [0,3) [3,6) [6,7)
    sb_back = sb_three_bytes;
    sb_idle(ctx);
    sb_collect();
    ASSERT_EQ_INT(3, sb_paint_count);
    SB_EXPECT_PAINT(0, sb_x(0), 4.0f, 25.0f);
    SB_EXPECT_PAINT(1, sb_x(5), 4.0f, 5.0f);
    SB_EXPECT_PAINT(2, sb_x(6), 4.0f, 5.0f);
}
TEST(span_back_goes_on_past_a_shared_cluster) { sb_both(span_back_goes_on_past_a_shared_cluster_case); }

// An answering machine for every kind of end, and a log of the questions.
typedef enum { SB_STALL, SB_BACK, SB_BYTE, SB_PAST_ROW, SB_PAST_DOC, SB_MIXED, SB_ANSWERS } SB_Answer;

static struct {
    SB_Answer answer;
    size_t last, limit, end;
    long asked, not_chained, not_increasing, outside;
} sb_q;

static WLX_Color sb_answer(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    (void)user;
    bool same_row = sb_q.asked > 0 && q->limit == sb_q.limit;
    if (same_row && q->offset <= sb_q.last) sb_q.not_increasing++;
    if (same_row && sb_q.end > sb_q.last && q->offset != sb_q.end) sb_q.not_chained++;
    if (q->offset >= q->limit || q->limit > q->length
        || q->offset < q->line_start || q->offset >= q->line_next) sb_q.outside++;
    SB_Answer a = sb_q.answer == SB_MIXED ? (SB_Answer)sb_rand(SB_MIXED) : sb_q.answer;
    switch (a) {
    case SB_STALL:    *span_end = q->offset; break;
    case SB_BACK:     *span_end = 0; break;
    case SB_BYTE:     *span_end = q->offset + 1; break;
    case SB_PAST_ROW: *span_end = q->limit < q->length ? q->limit + 1 : q->limit; break;
    case SB_PAST_DOC: *span_end = (size_t)-1; break;
    case SB_MIXED: case SB_ANSWERS: break;
    }
    sb_q.asked++;
    sb_q.last = q->offset;
    sb_q.limit = q->limit;
    sb_q.end = *span_end < q->limit ? *span_end : q->limit;
    return SB_HIT;
}

// Whatever the callback answers, the offsets of a row increase, each follows
// the last answer, and the row is painted whole, once. Answers that stall or
// leave the document are reported in a debug build.
static void span_back_survives_any_answer_case(WLX_Context *ctx) {
    sb_set("ab" GR_EACUTE "\t" GR_FAMILY " c\xFF\xC3 d\nsecond " GR_FLAG " row\n");
    sb_text = NULL;
    sb_back = NULL;
    sb_idle(ctx);
    size_t texts = rec_count(WLX_CMD_TEXT);
    for (int answer = 0; answer < SB_ANSWERS; answer++) {
        memset(&sb_q, 0, sizeof(sb_q));
        sb_q.answer = (SB_Answer)answer;
        sb_seed = 12345u;
        sb_back = sb_answer;
        int reported = test_span_assert_hits;
        sb_idle(ctx);
        reported = test_span_assert_hits - reported;
        sb_collect();
        ASSERT_TRUE(sb_q.asked >= 2);
        ASSERT_EQ_INT(0, sb_q.not_increasing);
        ASSERT_EQ_INT(0, sb_q.not_chained);
        ASSERT_EQ_INT(0, sb_q.outside);
        if (answer == SB_STALL || answer == SB_BACK || answer == SB_PAST_DOC || answer == SB_MIXED)
            ASSERT_TRUE(reported > 0);
        else
            ASSERT_EQ_INT(0, reported);
        // "ab", e + U+0301 -> 25 px, the tab to 40, then 18 + 2 + 2 + 2 bytes;
        // the second row is 19 bytes.
        ASSERT_EQ_F(sb_covered(9.0f, 391.0f, 4.0f), 40.0f + 24.0f * 5.0f, 0.05f);
        ASSERT_EQ_F(sb_covered(9.0f, 391.0f, 14.0f), 19.0f * 5.0f, 0.05f);
        ASSERT_EQ_INT((long)texts, (long)rec_count(WLX_CMD_TEXT));
    }
}
TEST(span_back_survives_any_answer) { sb_both(span_back_survives_any_answer_case); }

// Hits found before an edit or a composition: the recipe marks the ones whose
// text is still there and no other, in the frame of the edit too, and never
// answers past a document that got shorter.
static void span_back_recipe_takes_stale_hits_case(WLX_Context *ctx) {
    sb_editable = true;
    sb_set("timeout one timeout two");
    SB_Hits hits = sb_find("timeout");
    ASSERT_EQ_INT(2, (long)hits.count);
    sb_mark(hits);
    sb_click(ctx, 12, 8);
    sb_select(ctx, 8, 8);
    int reported = test_span_assert_hits;
    WLX_Input_State in = { .mouse_x = 900, .mouse_y = 900 };
    snprintf(in.text_input, sizeof(in.text_input), "xyz");
    sb_frame_input(ctx, &in);
    sb_collect();
    ASSERT_EQ_INT(26, (long)sb_len);
    ASSERT_EQ_INT(1, sb_paint_count);   // the second one is three bytes further now
    SB_EXPECT_PAINT(0, sb_x(0), 4.0f, 35.0f);
    sb_mark(sb_find("timeout"));
    sb_idle(ctx);
    sb_collect();
    ASSERT_EQ_INT(2, sb_paint_count);
    SB_EXPECT_PAINT(1, sb_x(15), 4.0f, 35.0f);
    // A composition moves the text after the caret for as long as it lasts.
    WLX_Input_State composing = { .mouse_x = 900, .mouse_y = 900, .preedit_cursor = -1, .preedit_sel_len = -1 };
    snprintf(composing.preedit, sizeof(composing.preedit), "abcd");
    for (int frame = 0; frame < 2; frame++) {
        sb_frame_input(ctx, &composing);
        sb_collect();
        ASSERT_EQ_INT(30, (long)sb_len);
        ASSERT_EQ_INT(1, sb_paint_count);
        SB_EXPECT_PAINT(0, sb_x(0), 4.0f, 35.0f);
    }
    sb_idle(ctx);   // cancelled
    sb_collect();
    ASSERT_EQ_INT(2, sb_paint_count);
    sb_len = 18;   // in the middle of the second
    sb_idle(ctx);
    sb_collect();
    ASSERT_EQ_INT(1, sb_paint_count);
    ASSERT_EQ_INT(reported, test_span_assert_hits);
}
TEST(span_back_recipe_takes_stale_hits) { sb_both(span_back_recipe_takes_stale_hits_case); }

// ============================================================================
// Under what, and in what colour
// ============================================================================

// The background, then the selection, then the text.
static void span_back_lies_under_the_selection_case(WLX_Context *ctx) {
    sb_set("one timeout two");
    SB_Hits hits = sb_find("timeout");
    sb_mark(hits);
    sb_click(ctx, 12, 8);
    ASSERT_TRUE(sb_focused);
    sb_select(ctx, 6, 13);
    sb_idle(ctx);
    WLX_Color selection = wlx_theme_input_selection(ctx->theme);
    int back = rec_find_color(SB_HIT, 0), sel = rec_find_color(selection, 0);
    int text = rec_find_text("timeout", 0);
    ASSERT_TRUE(back >= 0 && sel > back && text > sel);
    ASSERT_EQ_INT(1, (long)rec_count(WLX_CMD_TEXT));   // the text is one run
}
TEST(span_back_lies_under_the_selection) { sb_both(span_back_lies_under_the_selection_case); }

// The callback reads a composition string as the text it is, and its marks
// draw over the background.
static void span_back_lies_under_a_composition_case(WLX_Context *ctx) {
    sb_editable = true;
    sb_set("one two");
    sb_click(ctx, 12, 8);
    sb_select(ctx, 4, 4);
    sb_color = SB_HIT;
    sb_back = sb_constant;
    WLX_Input_State in = { .mouse_x = 900, .mouse_y = 900, .preedit_cursor = 1, .preedit_sel_len = 2 };
    snprintf(in.preedit, sizeof(in.preedit), "abc");
    sb_frame_input(ctx, &in);
    sb_collect();
    ASSERT_EQ_INT(1, sb_paint_count);
    SB_EXPECT_PAINT(0, sb_x(0), 4.0f, 50.0f);   // "one abctwo"
    int back = rec_find_color(SB_HIT, 0);
    int clause = rec_find_color(wlx_theme_input_selection(ctx->theme), 0);
    int underline = rec_find(WLX_CMD_LINE, 0);
    ASSERT_TRUE(clause > back && underline > back);
}
TEST(span_back_lies_under_a_composition) { sb_both(span_back_lies_under_a_composition_case); }

// The background of a range is the rectangle a selection of it has, with a
// font whose runs are narrower than their parts.
TEST(span_back_is_the_selections_rectangle) {
    static const char *words[] = { "AVAVA", "To", "x", "\t", " ", GR_EACUTE, "Tomato", "VAT" };
    long compared = 0;
    for (unsigned seed = 1; seed <= 60; seed++) {
        sb_seed = seed * 31337u;
        WLX_Context ctx;
        sb_init(&ctx);
        sb_reset(seed & 1);
        sb_kern = true;
        ctx.backend.measure_text = sb_measure;
        if (seed % 3 != 0) ctx.backend.measure_text_advances = sb_advances;
        unsigned lines = 1 + sb_rand(12);
        for (unsigned l = 0; l < lines; l++) {
            unsigned n = sb_rand(5) == 0 ? 120 + sb_rand(300) : sb_rand(14);
            while (n-- > 0) {
                const char *w = words[sb_rand(8)];
                memcpy(sb_doc + sb_len, w, strlen(w));
                sb_len += strlen(w);
            }
            sb_doc[sb_len++] = '\n';
        }
        sb_click(&ctx, 200, 8);
        WLX_Color selection = wlx_theme_input_selection(ctx.theme);
        for (int i = 0; i < 6; i++) {
            size_t lo = wlx_text_normalize_cursor_offset(sb_doc, sb_len, sb_rand((unsigned)sb_len));
            size_t hi = lo + 1 + sb_rand(30);
            hi = wlx_text_unit_ceil(sb_doc, sb_len, hi < sb_len ? hi : sb_len);
            sb_mark(sb_one(lo, hi - lo));
            sb_request.select = true;
            sb_request.anchor = lo;
            sb_request.cursor = hi;
            sb_reveal(&ctx, WLX_EDITOR_REVEAL_CENTER, lo, hi);
            sb_idle(&ctx);
            sb_collect();
            for (int k = 0; k < sb_paint_count; k++) {
                ASSERT_TRUE(rec_has(WLX_CMD_RECT, selection, sb_paint[k], 0.001f));
                compared++;
            }
        }
        wlx_context_destroy(&ctx);
    }
    sb_kern = false;
    ASSERT_TRUE(compared > 200);
}

// A row without stored advances measures both edges from the row's start: tab
// stops count, and a run keeps the spacing a sum of its parts would lose. No
// other test gets here, since the editor stores every row it shows, so the
// extents a background shares with the selection are asked for directly.
TEST(span_back_measures_a_row_without_stored_advances) {
    WLX_Context ctx;
    sb_init(&ctx);
    sb_reset(false);
    sb_kern = true;
    ctx.backend.measure_text = sb_measure;
    sb_set("xAVA\tTo");
    WLX_Text_Line_Record rec;
    memset(&rec, 0, sizeof(rec));
    rec.visible_start = 1;
    rec.visible_end = sb_len;
    rec.origin_x = 9.0f;
    rec.origin_y = 4.0f;
    rec.line_h = 10.0f;
    WLX_Text_Style ts = {0};
    ts.font_size = 10;
    WLX_Text_Measure_Args m = { &ctx, sb_doc, sb_len, ts, 20.0f, rec.line_h };
    static const struct { size_t lo, hi; float x, w; } cases[] = {
        { 1, 2, 0.0f, 5.25f },     // A
        { 2, 4, 5.25f, 8.0f },     // VA, in a run of 13.25
        { 4, 5, 13.25f, 6.75f },   // the tab, up to its stop
        { 5, 7, 20.0f, 9.25f },    // To
        { 1, 7, 0.0f, 29.25f },
    };
    float x0, x1;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        ASSERT_TRUE(wlx_text_range_extents(&m, NULL, &rec, cases[i].lo, cases[i].hi, &x0, &x1));
        ASSERT_EQ_F(x0, cases[i].x, 0.01f);
        ASSERT_EQ_F(x1 - x0, cases[i].w, 0.01f);
    }
    ASSERT_FALSE(wlx_text_range_extents(&m, NULL, &rec, 3, 3, &x0, &x1));
    sb_kern = false;
    wlx_context_destroy(&ctx);
}

// The disabled shift and the opacity, as on a text colour; a colour with no
// alpha paints nothing, before or after them.
static void span_back_takes_the_visual_state_case(WLX_Context *ctx) {
    sb_set("abc");
    sb_color = (WLX_Color){ 200, 100, 50, 200 };
    sb_back = sb_constant;
    for (int variant = 0; variant < 3; variant++) {
        sb_disabled = variant != 1;
        sb_opacity = variant != 0 ? 0.5f : -1.0f;
        sb_text = sb_constant;
        sb_idle(ctx);
        WLX_Color want = rec_nth(WLX_CMD_TEXT, 0)->color;
        ASSERT_FALSE(wlx_color_eq(want, sb_color));
        ASSERT_EQ_INT(1, (long)rec_count_color(WLX_CMD_RECT, want));
    }
    sb_disabled = false;
    sb_text = NULL;
    for (int variant = 0; variant < 3; variant++) {
        sb_opacity = -1.0f;
        sb_back = NULL;
        sb_color = (WLX_Color){ 200, 100, 50, 200 };
        if (variant == 0) sb_color = (WLX_Color){0};
        if (variant == 1) sb_color.a = 0;
        if (variant == 2) sb_opacity = 0.0f;
        sb_idle(ctx);
        size_t commands = rec_len;
        sb_back = sb_constant;
        sb_idle(ctx);
        ASSERT_EQ_INT((long)commands, (long)rec_len);
    }
}
TEST(span_back_takes_the_visual_state) { sb_both(span_back_takes_the_visual_state_case); }

// ============================================================================
// What stays as it was
// ============================================================================

// A callback that paints nothing is asked, and the frame is the one without
// it, call for call; a hit adds a clip and one rectangle.
static void span_back_records_nothing_for_nothing_case(WLX_Context *ctx) {
    static Rec_Call plain[256];
    sb_set("one timeout two\n\nthree\tfour");
    sb_idle(ctx);
    sb_idle(ctx);
    size_t count = rec_len;
    ASSERT_TRUE(count > 0 && count <= 256);
    memcpy(plain, rec_log, count * sizeof(plain[0]));
    sb_asked = 0;
    sb_back = sb_nothing;
    sb_idle(ctx);
    ASSERT_EQ_INT(2, sb_asked);   // one answer a row, the empty line not asked about
    ASSERT_EQ_INT((long)count, (long)rec_len);
    for (size_t i = 0; i < count; i++) ASSERT_TRUE(sb_same_call(&plain[i], &rec_log[i]));
    SB_Hits hits = sb_find("timeout");
    sb_mark(hits);
    sb_idle(ctx);
    ASSERT_EQ_INT((long)count + 3, (long)rec_len);
}
TEST(span_back_records_nothing_for_nothing) { sb_both(span_back_records_nothing_for_nothing_case); }

// Both callbacks at once, over spans that overlap: the text has the colours
// and the pieces it has alone, the background its own edges.
static WLX_Color sb_first_four(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    (void)user;
    if (q->offset >= 4) return (WLX_Color){0};
    *span_end = 4;
    return SB_RED;
}

static void span_back_beside_text_colours_case(WLX_Context *ctx) {
    sb_set("abcdefgh");
    sb_mark(sb_one(2, 4));
    sb_text = sb_first_four;
    sb_idle(ctx);
    sb_collect();
    ASSERT_EQ_INT(1, sb_paint_count);
    SB_EXPECT_PAINT(0, sb_x(2), 4.0f, 20.0f);
    ASSERT_EQ_INT(2, (long)rec_count(WLX_CMD_TEXT));
    ASSERT_EQ_STR(rec_nth(WLX_CMD_TEXT, 0)->text, "abcd");
    ASSERT_EQ_COLOR(rec_nth(WLX_CMD_TEXT, 0)->color, SB_RED);
    ASSERT_EQ_STR(rec_nth(WLX_CMD_TEXT, 1)->text, "efgh");
}
TEST(span_back_beside_text_colours) { sb_both(span_back_beside_text_colours_case); }

// The line numbers are outside the paint, and the clip keeps it there when the
// view is scrolled sideways into a hit.
TEST(span_back_stays_out_of_the_line_numbers) {
    WLX_Context ctx;
    sb_init(&ctx);
    sb_reset(false);
    sb_numbers = true;
    memset(sb_doc, 'x', 200);
    sb_len = 200;
    sb_idle(&ctx);
    sb_reveal(&ctx, WLX_EDITOR_REVEAL_NEAREST, 150, 151);
    sb_color = SB_HIT;
    sb_back = sb_constant;
    sb_idle(&ctx);
    int back = rec_find_color(SB_HIT, 0);
    ASSERT_TRUE(back > 0);
    ASSERT_EQ_INT(WLX_CMD_SCISSOR_BEGIN, rec_log[back - 1].type);
    int text = rec_find_text("xxx", 0);
    ASSERT_TRUE(text > back);
    int clip = text;
    while (clip > back && rec_log[clip].type != WLX_CMD_SCISSOR_BEGIN) clip--;
    ASSERT_TRUE(clip > back);
    ASSERT_EQ_RECT(rec_log[back - 1].rect, rec_log[clip].rect, 0.001f);   // the text's clip
    ASSERT_TRUE(rec_log[back].rect.x < rec_log[clip].rect.x);
    wlx_context_destroy(&ctx);
}

// An unwrapped row is asked about up to the end of the character the view's
// right edge falls in, so a character that starts exactly at that edge is
// asked about too. Its background lies wholly outside the view: it draws
// nothing and opens no clip.
TEST(span_back_at_the_views_right_edge_draws_nothing) {
    WLX_Context ctx;
    sb_init(&ctx);
    sb_reset(false);
    sb_width = 217.0f;   // a text area of 200 px from x 9: column 40 starts at its edge
    static char line[301];
    memset(line, 'a', 300);
    line[300] = 0;
    sb_set(line);
    for (size_t column = 39; column <= 40; column++) {
        sb_mark(sb_one(column, 1));
        sb_idle(&ctx);
        sb_collect();
        size_t clips = rec_count(WLX_CMD_SCISSOR_BEGIN);
        if (column == 39) {
            ASSERT_EQ_INT(1, sb_paint_count);   // the last column in view
            SB_EXPECT_PAINT(0, sb_x(39), 4.0f, 5.0f);
            ASSERT_EQ_INT(2, (long)clips);
        } else {
            ASSERT_EQ_INT(0, sb_paint_count);
            ASSERT_EQ_INT(0, (long)rec_count_color(WLX_CMD_RECT, SB_CUR));
            ASSERT_EQ_INT(1, (long)clips);      // the text's own
        }
    }
    wlx_context_destroy(&ctx);
}

// No room for text: the callback is not asked.
static void span_back_without_room_case(WLX_Context *ctx) {
    sb_set("one two");
    sb_asked = 0;
    sb_back = sb_nothing;
    sb_width = 5.0f;
    sb_idle(ctx);
    ASSERT_EQ_INT(0, (long)sb_view.line_count);
    ASSERT_EQ_INT(0, sb_asked);
    sb_width = -1.0f;
    sb_len = 0;
    sb_idle(ctx);
    ASSERT_EQ_INT(0, sb_asked);   // nor about an empty document
}
TEST(span_back_without_room) { sb_both(span_back_without_room_case); }

// The callback is handed the text as this frame's typing left it.
static WLX_Color sb_digits(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    (void)user;
    bool digit = q->text[q->offset] >= '0' && q->text[q->offset] <= '9';
    size_t p = q->offset + 1;
    while (p < q->limit && (q->text[p] >= '0' && q->text[p] <= '9') == digit) p++;
    *span_end = p;
    return digit ? SB_HIT : (WLX_Color){0};
}

static void span_back_reads_this_frames_edit_case(WLX_Context *ctx) {
    sb_editable = true;
    sb_set("ab 42");
    sb_click(ctx, 12, 8);
    sb_select(ctx, 0, 0);
    sb_back = sb_digits;
    WLX_Input_State in = { .mouse_x = 900, .mouse_y = 900 };
    snprintf(in.text_input, sizeof(in.text_input), "xyz");
    sb_frame_input(ctx, &in);
    sb_collect();
    ASSERT_EQ_INT(8, (long)sb_len);
    ASSERT_EQ_INT(1, sb_paint_count);
    SB_EXPECT_PAINT(0, sb_x(6), 4.0f, 10.0f);
}
TEST(span_back_reads_this_frames_edit) { sb_both(span_back_reads_this_frames_edit_case); }

// ============================================================================
// Suite
// ============================================================================

SUITE(editor_span_back) {
    RUN_TEST(span_back_paints_exactly_the_hits);
    RUN_TEST(span_back_places_the_hits_without_the_focus);
    RUN_TEST(span_back_follows_a_hit_onto_the_next_row);
    RUN_TEST(span_back_paints_text_only);
    RUN_TEST(span_back_crosses_a_line_break);
    RUN_TEST(span_back_on_and_beside_tabs);
    RUN_TEST(span_back_in_a_giant_line);
    RUN_TEST(span_back_asks_about_the_text_in_view);
    RUN_TEST(span_back_paints_wrapped_rows_wider_than_the_view);
    RUN_TEST(span_back_paints_whole_clusters);
    RUN_TEST(span_back_goes_on_past_a_shared_cluster);
    RUN_TEST(span_back_survives_any_answer);
    RUN_TEST(span_back_recipe_takes_stale_hits);
    RUN_TEST(span_back_lies_under_the_selection);
    RUN_TEST(span_back_lies_under_a_composition);
    RUN_TEST(span_back_is_the_selections_rectangle);
    RUN_TEST(span_back_measures_a_row_without_stored_advances);
    RUN_TEST(span_back_takes_the_visual_state);
    RUN_TEST(span_back_records_nothing_for_nothing);
    RUN_TEST(span_back_beside_text_colours);
    RUN_TEST(span_back_stays_out_of_the_line_numbers);
    RUN_TEST(span_back_at_the_views_right_edge_draws_nothing);
    RUN_TEST(span_back_without_room);
    RUN_TEST(span_back_reads_this_frames_edit);
}
