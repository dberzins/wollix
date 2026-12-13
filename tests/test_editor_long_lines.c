// test_editor_long_lines.c - wlx_editor wrapped, with lines far longer than
// WLX_TEXT_LINE_MAX_UNITS and than one piece: typing, keys, clicks, jumps, the
// switch from unwrapped, compositions, marks, colours, selections, numbers and
// the view report, each judged by what is drawn. Where pieces start, random use
// and the stored rows are tests/standalone/test_wrap_pieces.c, with short
// pieces; here they have their default length.
//
// Geometry model (mock backend): char width = font_size/2 = 5 px at
// font_size 10, line height 10. Fixture: 400x100 context, content_padding 4,
// border 0: nine rows show whole, from x 9 and y 4, 74 characters each beside
// the scrollbar.

enum { LL_CAP = 40000, LL_ROW = 74, LL_PIECE = WLX_EDITOR_WRAP_PIECE_BYTES };

typedef struct { float x, y; size_t len; WLX_Color color; char text[96]; } LL_Text;
typedef struct { WLX_Rect r; WLX_Color color; } LL_Rect;

static const WLX_Color ll_caret_color = { 200, 20, 10, 255 };
static const WLX_Color ll_selection_color = { 10, 20, 200, 255 };
static const WLX_Color ll_mark_color = { 30, 160, 40, 255 };
static const WLX_Color ll_text_color = { 250, 250, 250, 255 };

static struct {
    WLX_Context ctx;
    char doc[LL_CAP];
    size_t len;
    WLX_Editor_View view;
    WLX_Editor_Request request;
    bool wrap, numbers, colored;
    size_t mark_lo, mark_hi;     // the marked bytes
    LL_Text texts[128];
    int text_count;
    LL_Rect rects[64];
    int rect_count;
    float caret_x, caret_y;      // y is the top of the caret's bar
    bool caret_drawn, underlined;
    float clip_x;                // the text area's left edge
} ll;

static bool ll_same(WLX_Color a, WLX_Color b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

static void ll_draw_text(const char *text, size_t len, float x, float y, WLX_Text_Style style, void *user) {
    (void)user;
    if (ll.text_count == 128) return;
    LL_Text *t = &ll.texts[ll.text_count++];
    *t = (LL_Text){ .x = x, .y = y, .len = len, .color = style.color };
    memcpy(t->text, text, len < sizeof(t->text) ? len : sizeof(t->text));
}

static void ll_draw_rect(WLX_Rect r, WLX_Color color, void *user) {
    (void)user;
    if (ll.rect_count < 64) ll.rects[ll.rect_count++] = (LL_Rect){ r, color };
}

static void ll_draw_line(float x1, float y1, float x2, float y2, float thick, WLX_Color color, void *user) {
    (void)x2; (void)thick; (void)user;
    if (ll_same(color, ll_caret_color)) {
        ll.caret_x = x1;
        ll.caret_y = y1;
        ll.caret_drawn = true;
    } else if (y1 == y2) {
        ll.underlined = true;
    }
}

static WLX_Color ll_mark(const WLX_Text_Span_Query *q, size_t *end, void *user) {
    (void)user;
    if (q->offset < ll.mark_lo) { *end = ll.mark_lo; return (WLX_Color){0}; }
    if (q->offset < ll.mark_hi) { *end = ll.mark_hi; return ll_mark_color; }
    *end = q->length;
    return (WLX_Color){0};
}

static bool ll_frame(const WLX_Input_State *in) {
    ll.text_count = ll.rect_count = 0;
    ll.caret_drawn = ll.underlined = false;
    test_frame_begin_input(&ll.ctx, in);
    wlx_layout_begin(&ll.ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    bool changed = wlx_editor_impl(&ll.ctx, NULL, ll.doc, sizeof(ll.doc), &ll.len,
        wlx_default_editor_opt(.content_padding = 4, .font_size = 10, .border_width = 0,
            .wrap = ll.wrap, .line_numbers = ll.numbers, .front_color = ll_text_color,
            .selection_color = ll_selection_color, .cursor_color = ll_caret_color,
            .span_color = ll.colored ? ll_mark : NULL,
            .span_back_color = ll.mark_hi > 0 && !ll.colored ? ll_mark : NULL,
            .out_view = &ll.view, .request = &ll.request), "long_lines", 1);
    wlx_layout_end(&ll.ctx);
    test_frame_end(&ll.ctx);
    return changed;
}

static WLX_Input_State ll_rest(void) {
    WLX_Input_State in;
    wlx_zero_struct(in);
    in.mouse_x = 200;
    in.mouse_y = 50;
    return in;
}

static bool ll_idle(void) {
    WLX_Input_State in = ll_rest();
    return ll_frame(&in);
}

static bool ll_key(WLX_Key_Code key, uint32_t mods) {
    WLX_Input_State in = ll_rest();
    in.keys_pressed[key] = in.keys_down[key] = true;
    in.modifiers = mods;
    return ll_frame(&in);
}

static bool ll_type(const char *text) {
    WLX_Input_State in = ll_rest();
    snprintf(in.text_input, sizeof(in.text_input), "%s", text);
    return ll_frame(&in);
}

static void ll_click(float x, float y) {
    WLX_Input_State in = ll_rest();
    in.mouse_x = (int)x;
    in.mouse_y = (int)y;
    in.mouse_clicked = in.mouse_down = true;
    (void)ll_frame(&in);
    in.mouse_clicked = in.mouse_down = false;
    (void)ll_frame(&in);
}

// The caret goes to a place and the view with it, as "go to" does.
static void ll_go(size_t at) {
    ll.request = (WLX_Editor_Request){ .select = true, .anchor = at, .cursor = at,
        .reveal = WLX_EDITOR_REVEAL_CENTER, .offset = at };
    (void)ll_idle();
}

static void ll_open(bool focus) {
    test_ctx_init(&ll.ctx, 400, 100);
    ll.ctx.backend.draw_text = ll_draw_text;
    ll.ctx.backend.draw_rect = ll_draw_rect;
    ll.ctx.backend.draw_line = ll_draw_line;
    (void)ll_idle();
    if (focus) ll_click(10.0f, 8.0f);
}

static void ll_reset(void) {
    wlx_zero_struct(ll.view);
    wlx_zero_struct(ll.request);
    ll.len = 0;
    ll.wrap = true;
    ll.numbers = ll.colored = false;
    ll.mark_lo = ll.mark_hi = 0;
    ll.clip_x = 9.0f;
}

// Numbered words, so that any few of them occur at one place only. A space
// ends each, and the line.
static void ll_fill_words(size_t want) {
    for (unsigned i = 0; ll.len < want; i++)
        ll.len += (size_t)snprintf(ll.doc + ll.len, sizeof(ll.doc) - ll.len, "w%u ", i);
}

static void ll_fill(char c, size_t n) {
    memset(ll.doc + ll.len, c, n);
    ll.len += n;
}

// The document's bytes the editor drew, [*from, *to): its rows in order, put
// together, found in the document. False when they are nowhere in it.
static bool ll_shown(size_t *from, size_t *to) {
    static char shown[8192];
    size_t n = 0;
    for (int i = 0; i < ll.text_count; i++) {
        const LL_Text *t = &ll.texts[i];
        if (t->x < ll.clip_x || t->y >= 96.0f || t->len > sizeof(t->text)) continue;
        memcpy(shown + n, t->text, t->len);
        n += t->len;
    }
    for (size_t at = 0; at + n <= ll.len; at++) {
        if (memcmp(ll.doc + at, shown, n) == 0) { *from = at; *to = at + n; return n > 0; }
    }
    return false;
}

// The caret's bar stands before the character at `at`: that is the one drawn to
// its right, or its left neighbour the last of its row.
static void ll_expect_caret_at(size_t at) {
    ASSERT_EQ_INT((long)at, (long)ll.view.cursor);
    ASSERT_TRUE(ll.caret_drawn);
    size_t pos = 0, from = 0, to = 0;
    ASSERT_TRUE(ll_shown(&from, &to));
    pos = from;
    for (int i = 0; i < ll.text_count; i++) {
        const LL_Text *t = &ll.texts[i];
        if (t->x < ll.clip_x || t->y >= 96.0f) continue;
        bool last = pos + t->len == ll.len;
        if (at >= pos && (at < pos + t->len || (last && at == pos + t->len))) {
            ASSERT_EQ_F(t->x + (float)(at - pos) * 5.0f, ll.caret_x, 1.01f);
            ASSERT_TRUE(ll.caret_y >= t->y && ll.caret_y < t->y + 10.0f);
            return;
        }
        pos += t->len;
    }
    ASSERT_TRUE(at >= from && at <= to && "the caret is at text that is not drawn");
}

// ============================================================================
// Typing
// ============================================================================

// One paragraph typed word by word from nothing to 10,000 characters. After
// every word the screen ends with what was typed, the caret behind it.
TEST(editor_long_line_typing_is_always_on_screen) {
    ll_reset();
    ll_open(true);
    for (unsigned i = 0; ll.len < 10000; i++) {
        char word[16];
        snprintf(word, sizeof(word), "w%u ", i);
        ASSERT_TRUE(ll_type(word));
        size_t from = 0, to = 0;
        ASSERT_TRUE(ll_shown(&from, &to));
        ASSERT_EQ_INT((long)ll.len, (long)to);
        ll_expect_caret_at(ll.len);
        if (ll.len > 1000) ASSERT_TRUE(to - from > 8 * 60);
    }
    wlx_context_destroy(&ll.ctx);
}

// Typed into the middle of it, past each limit.
TEST(editor_long_line_typing_in_the_middle_shows) {
    ll_reset();
    ll_fill_words(12000);
    ll_open(true);
    static const size_t places[] = { 1020, 1500, 3060, 3080, 6140, 9300 };
    for (size_t p = 0; p < sizeof(places) / sizeof(places[0]); p++) {
        ll_go(places[p]);
        for (int i = 0; i < 12; i++) {
            ASSERT_TRUE(ll_type("XY"));
            ll_expect_caret_at(places[p] + 2 * (size_t)(i + 1));
        }
        for (int i = 0; i < 24; i++) ASSERT_TRUE(ll_key(WLX_KEY_BACKSPACE, 0));
        ll_expect_caret_at(places[p]);
    }
    wlx_context_destroy(&ll.ctx);
}

// ============================================================================
// The caret
// ============================================================================

// RIGHT over each limit, a character at a time, and back with LEFT.
TEST(editor_long_line_right_and_left_cross_the_limits) {
    ll_reset();
    ll_fill_words(8000);
    ll_open(true);
    static const size_t limits[] = { 1024, LL_PIECE, 2 * LL_PIECE };
    for (size_t l = 0; l < sizeof(limits) / sizeof(limits[0]); l++) {
        size_t at = limits[l] - 12;
        ll_go(at);
        while (at < limits[l] + 12) {
            (void)ll_key(WLX_KEY_RIGHT, 0);
            ll_expect_caret_at(++at);
        }
        while (at > limits[l] - 12) {
            (void)ll_key(WLX_KEY_LEFT, 0);
            ll_expect_caret_at(--at);
        }
    }
    wlx_context_destroy(&ll.ctx);
}

// Without a space a piece is 3,072 characters: 41 rows and one of 38. The caret
// after its last character is the next row's first; END and a click past the row
// stay on it, and UP and DOWN go over it as over any break.
TEST(editor_long_line_caret_at_the_end_of_a_piece) {
    ll_reset();
    ll_fill('x', 10000);
    ll_open(true);
    size_t cut = LL_PIECE, short_row = LL_PIECE % LL_ROW;
    ASSERT_TRUE(short_row > 10 && short_row < 70);
    ll_go(cut);
    // A repeated letter is found anywhere in the document: the checks here go by
    // the caret's own numbers.
    ASSERT_EQ_INT((long)cut, (long)ll.view.cursor);
    ASSERT_EQ_F(9.0f, ll.caret_x, 1.01f);
    float y = ll.caret_y;

    (void)ll_key(WLX_KEY_UP, 0);
    ASSERT_EQ_INT((long)(cut - short_row), (long)ll.view.cursor);
    ASSERT_EQ_F(y - 10.0f, ll.caret_y, 0.01f);
    (void)ll_key(WLX_KEY_END, 0);
    ASSERT_EQ_INT((long)(cut - 1), (long)ll.view.cursor);
    ASSERT_EQ_F(9.0f + (float)(short_row - 1) * 5.0f, ll.caret_x, 1.01f);
    ASSERT_EQ_F(y - 10.0f, ll.caret_y, 0.01f);
    (void)ll_key(WLX_KEY_RIGHT, 0);
    ASSERT_EQ_INT((long)cut, (long)ll.view.cursor);
    ASSERT_EQ_F(y, ll.caret_y, 0.01f);
    (void)ll_key(WLX_KEY_END, 0);
    ASSERT_EQ_INT((long)(cut + LL_ROW - 1), (long)ll.view.cursor);
    (void)ll_key(WLX_KEY_HOME, 0);
    ASSERT_EQ_INT((long)cut, (long)ll.view.cursor);

    // Down through the short row at a column it does not have.
    ll_go(cut - short_row - LL_ROW + 60);
    (void)ll_key(WLX_KEY_DOWN, 0);
    ASSERT_EQ_INT((long)(cut - 1), (long)ll.view.cursor);
    (void)ll_key(WLX_KEY_DOWN, 0);
    ASSERT_EQ_INT((long)(cut + 60), (long)ll.view.cursor);

    // A click right of the short row.
    ll_go(cut);
    ll_click(350.0f, ll.caret_y - 5.0f);
    ASSERT_EQ_INT((long)(cut - 1), (long)ll.view.cursor);
    wlx_context_destroy(&ll.ctx);
}

TEST(editor_long_line_keys_and_clicks_reach_the_end) {
    ll_reset();
    ll_fill_words(9000);
    ll_open(true);
    (void)ll_key(WLX_KEY_END, test_command_mod());
    ll_expect_caret_at(ll.len);
    (void)ll_key(WLX_KEY_HOME, test_command_mod());
    ll_expect_caret_at(0);

    // Page Down to the end: no text passed over on the way.
    size_t seen = 0;
    for (int i = 0; i < 400 && seen < ll.len; i++) {
        size_t from = 0, to = 0;
        ASSERT_TRUE(ll_shown(&from, &to));
        ASSERT_TRUE(from <= seen);
        seen = to;
        (void)ll_key(WLX_KEY_PAGE_DOWN, 0);
    }
    ASSERT_EQ_INT((long)ll.len, (long)seen);
    ll_go(0);

    // The wheel to the end, then a click behind the last word.
    for (int i = 0; i < 60; i++) {
        WLX_Input_State in = ll_rest();
        in.wheel_delta = -8.0f;
        (void)ll_frame(&in);
    }
    size_t from = 0, to = 0;
    ASSERT_TRUE(ll_shown(&from, &to));
    ASSERT_EQ_INT((long)ll.len, (long)to);
    const LL_Text *last = &ll.texts[ll.text_count - 1];
    ll_click(last->x + (float)last->len * 5.0f + 20.0f, last->y + 5.0f);
    ll_expect_caret_at(ll.len);
    wlx_context_destroy(&ll.ctx);
}

// From unwrapped, with the caret and the view deep in the line.
TEST(editor_long_line_switch_to_wrapped) {
    ll_reset();
    ll_fill_words(9000);
    ll.wrap = false;
    ll_open(true);
    static const size_t places[] = { 1500, 5000, 8990 };
    for (size_t p = 0; p < sizeof(places) / sizeof(places[0]); p++) {
        ll.wrap = false;
        ll_go(places[p]);
        ll.wrap = true;
        (void)ll_idle();
        (void)ll_key(WLX_KEY_RIGHT, 0);
        ll_expect_caret_at(places[p] + 1);
        ASSERT_TRUE(ll_type("Z"));
        ll_expect_caret_at(places[p] + 2);
        (void)ll_key(WLX_KEY_BACKSPACE, 0);
    }
    wlx_context_destroy(&ll.ctx);
}

// A selection dragged past the bottom edge and held there goes to the document's
// end, and past the top edge to its start.
TEST(editor_long_line_drag_selects_to_the_ends) {
    for (int up = 0; up < 2; up++) {
        ll_reset();
        ll_fill_words(10000);
        ll_open(true);
        ll_go(5000);
        WLX_Input_State in = ll_rest();
        in.mouse_clicked = in.mouse_down = true;
        (void)ll_frame(&in);
        size_t pressed_at = ll.view.anchor;
        in.mouse_clicked = false;
        in.mouse_y = up ? -50 : 150;
        for (int f = 0; f < 400; f++) (void)ll_frame(&in);
        size_t from = 0, to = 0;
        ASSERT_TRUE(ll_shown(&from, &to));
        ASSERT_EQ_INT((long)pressed_at, (long)ll.view.anchor);
        if (up) {
            ASSERT_EQ_INT(0, (long)from);
            ASSERT_TRUE(ll.view.cursor < LL_ROW);
        } else {
            ASSERT_EQ_INT((long)ll.len, (long)to);
            ASSERT_TRUE(ll.view.cursor + LL_ROW > ll.len);
        }
        // At the end nothing is left to do: no further frame is asked for.
        ASSERT_TRUE(wlx_frame_delay(&ll.ctx) != 0.0f);
        wlx_context_destroy(&ll.ctx);
    }
}

// ============================================================================
// Jumps and compositions
// ============================================================================

// A jump to any place shows the text of that place, in a line of 1,000 pieces
// too, and comes back.
TEST(editor_long_line_jumps_show_their_place) {
    ll_reset();
    ll_fill_words(39000);
    ll_open(false);
    for (size_t at = 0; at < ll.len; at += 977) {
        ll_go(at);
        size_t from = 0, to = 0;
        ASSERT_TRUE(ll_shown(&from, &to));
        ASSERT_TRUE(from <= at && at < to);
        ASSERT_EQ_INT((long)at, (long)ll.view.cursor);
        // Centred: about as much before as after, away from the ends.
        if (at > 500 && at + 500 < ll.len) ASSERT_TRUE(at - from > 150 && to - at > 150);
    }
    ll_go(0);
    size_t from = 1, to = 0;
    ASSERT_TRUE(ll_shown(&from, &to));
    ASSERT_EQ_INT(0, (long)from);
    wlx_context_destroy(&ll.ctx);
}

TEST(editor_long_line_composition_shows) {
    ll_reset();
    ll_fill_words(9000);
    ll_open(true);
    static const size_t places[] = { 1100, 3071, 3072, 5000, 8000 };
    for (size_t p = 0; p < sizeof(places) / sizeof(places[0]); p++) {
        ll_go(places[p]);
        size_t was = ll.len;
        static const char *const steps[] = { "K", "KA", "KAN", "KANA" };
        for (int i = 0; i < 4; i++) {
            WLX_Input_State in = ll_rest();
            snprintf(in.preedit, sizeof(in.preedit), "%s", steps[i]);
            in.preedit_cursor = in.preedit_sel_len = -1;
            (void)ll_frame(&in);
            size_t from = 0, to = 0;
            ASSERT_TRUE(ll_shown(&from, &to));
            ASSERT_EQ_INT((long)(was + (size_t)i + 1), (long)ll.len);
            ASSERT_TRUE(memcmp(ll.doc + places[p], steps[i], (size_t)i + 1) == 0);
            ASSERT_TRUE(from <= places[p] && places[p] + (size_t)i < to);
            ASSERT_TRUE(ll.underlined);
        }
        ASSERT_TRUE(ll_type("KANA"));   // the commit
        ll_expect_caret_at(places[p] + 4);
        for (int i = 0; i < 4; i++) (void)ll_key(WLX_KEY_BACKSPACE, 0);
        ASSERT_EQ_INT((long)was, (long)ll.len);
    }
    wlx_context_destroy(&ll.ctx);
}

// ============================================================================
// Marks, colours, selections
// ============================================================================

static int ll_rects_of(WLX_Color color, LL_Rect out[4]) {
    int n = 0;
    for (int i = 0; i < ll.rect_count; i++)
        if (ll_same(ll.rects[i].color, color) && n < 4) out[n++] = ll.rects[i];
    return n;
}

// [cut - 3, cut + 4) around a piece's end: the last three characters of its
// short row, and the first four of the row below.
static void ll_expect_across_the_cut(WLX_Color color) {
    LL_Rect r[4];
    ASSERT_EQ_INT(2, ll_rects_of(color, r));
    float short_end = 9.0f + (float)(LL_PIECE % LL_ROW) * 5.0f;
    ASSERT_EQ_F(short_end - 15.0f, r[0].r.x, 0.01f);
    ASSERT_EQ_F(15.0f, r[0].r.w, 0.01f);
    ASSERT_EQ_F(9.0f, r[1].r.x, 0.01f);
    ASSERT_EQ_F(20.0f, r[1].r.w, 0.01f);
    ASSERT_EQ_F(r[0].r.y + 10.0f, r[1].r.y, 0.01f);
}

TEST(editor_long_line_marks_show_past_the_limits) {
    ll_reset();
    ll_fill('x', 10000);
    ll_open(false);
    ll.mark_lo = LL_PIECE - 3;
    ll.mark_hi = LL_PIECE + 4;
    ll_go(LL_PIECE);
    ll_expect_across_the_cut(ll_mark_color);

    // And wholly past the old limit, and in a later piece.
    static const size_t places[] = { 1500, 7000, 9990 };
    for (size_t p = 0; p < sizeof(places) / sizeof(places[0]); p++) {
        ll.mark_lo = places[p];
        ll.mark_hi = places[p] + 1;
        ll_go(places[p]);
        LL_Rect r[4];
        ASSERT_EQ_INT(1, ll_rects_of(ll_mark_color, r));
        ASSERT_EQ_F(5.0f, r[0].r.w, 0.01f);
    }
    wlx_context_destroy(&ll.ctx);
}

TEST(editor_long_line_selection_crosses_the_end_of_a_piece) {
    ll_reset();
    ll_fill('x', 10000);
    ll_open(true);
    ll.request = (WLX_Editor_Request){ .select = true, .anchor = LL_PIECE - 3,
        .cursor = LL_PIECE + 4, .reveal = WLX_EDITOR_REVEAL_CENTER, .offset = LL_PIECE };
    (void)ll_idle();
    ll_expect_across_the_cut(ll_selection_color);
    ASSERT_TRUE(ll_type("Y"));
    ASSERT_EQ_INT(10000 - 7 + 1, (long)ll.len);
    ASSERT_TRUE(ll.doc[LL_PIECE - 3] == 'Y');
    wlx_context_destroy(&ll.ctx);
}

TEST(editor_long_line_text_colours_cross_the_end_of_a_piece) {
    ll_reset();
    ll_fill('x', 10000);
    ll_open(false);
    ll.colored = true;
    ll.mark_lo = LL_PIECE - 3;
    ll.mark_hi = LL_PIECE + 4;
    ll_go(LL_PIECE);
    float short_end = 9.0f + (float)(LL_PIECE % LL_ROW) * 5.0f;
    int found = 0;
    for (int i = 0; i < ll.text_count; i++) {
        const LL_Text *t = &ll.texts[i];
        if (!ll_same(t->color, ll_mark_color)) continue;
        ASSERT_TRUE(found < 2);
        ASSERT_EQ_F(found == 0 ? short_end - 15.0f : 9.0f, t->x, 0.01f);
        ASSERT_EQ_INT(found == 0 ? 3 : 4, (long)t->len);
        found++;
    }
    ASSERT_EQ_INT(2, found);
    wlx_context_destroy(&ll.ctx);
}

// ============================================================================
// Pieces stay inside the editor
// ============================================================================

// One number for a long line, at its first row; the report and a callback name
// the line of the document, with its whole extent.
static size_t ll_query_line_start, ll_query_line_next, ll_query_line;
static WLX_Color ll_note_query(const WLX_Text_Span_Query *q, size_t *end, void *user) {
    (void)user;
    ll_query_line = q->line;
    ll_query_line_start = q->line_start;
    ll_query_line_next = q->line_next;
    *end = q->limit;
    return (WLX_Color){0};
}

TEST(editor_long_line_is_one_line_to_the_outside) {
    ll_reset();
    memcpy(ll.doc, "one\n", 4);
    ll.len = 4;
    ll_fill('x', 9000);
    memcpy(ll.doc + ll.len, "\nlast", 5);
    ll.len += 5;
    ll.numbers = true;
    ll_open(false);
    size_t line_next = 4 + 9000 + 1;

    // Both first lines show their numbers; the gutter is as wide as "3".
    int numbers = 0;
    ll.clip_x = 1e9f;
    for (int i = 0; i < ll.text_count; i++)
        if (ll.texts[i].len == 1 && ll.texts[i].text[0] == '1' + numbers) numbers++;
    ASSERT_EQ_INT(2, numbers);

    for (size_t at = 1000; at < 8500; at += 500) {
        ll_go(at);
        for (int i = 0; i < ll.text_count; i++) ASSERT_TRUE(ll.texts[i].text[0] == 'x');
        ASSERT_EQ_INT(1, (long)ll.view.line);
        ASSERT_EQ_INT(4, (long)ll.view.line_start);
        ASSERT_EQ_INT(3, (long)ll.view.line_count);
        ASSERT_EQ_INT(1, (long)ll.view.first_visible);
        ASSERT_EQ_INT(1, (long)ll.view.last_visible);
    }
    ll_go(ll.len);
    ASSERT_EQ_INT(2, (long)ll.view.line);
    numbers = 0;
    for (int i = 0; i < ll.text_count; i++)
        if (ll.texts[i].len == 1 && ll.texts[i].text[0] == '3') numbers++;
    ASSERT_EQ_INT(1, numbers);

    ll.request = (WLX_Editor_Request){ .reveal = WLX_EDITOR_REVEAL_CENTER, .offset = 7000 };
    (void)ll_idle();
    test_frame_begin(&ll.ctx, 0, 0, false, false);
    wlx_layout_begin(&ll.ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    (void)wlx_editor_impl(&ll.ctx, NULL, ll.doc, sizeof(ll.doc), &ll.len,
        wlx_default_editor_opt(.content_padding = 4, .font_size = 10, .border_width = 0,
            .wrap = true, .line_numbers = true, .span_color = ll_note_query), "long_lines", 1);
    wlx_layout_end(&ll.ctx);
    test_frame_end(&ll.ctx);
    ASSERT_EQ_INT(1, (long)ll_query_line);
    ASSERT_EQ_INT(4, (long)ll_query_line_start);
    ASSERT_EQ_INT((long)line_next, (long)ll_query_line_next);
    wlx_context_destroy(&ll.ctx);
}

// A line of one piece has no short row: exactly at the limit all its rows but
// the last are full, and a character more starts a second piece.
TEST(editor_long_line_up_to_one_piece_has_full_rows) {
    for (int extra = 0; extra < 2; extra++) {
        ll_reset();
        ll_fill('x', LL_PIECE + (size_t)extra);
        ll_open(false);
        ll_go(ll.len);
        size_t short_rows = 0;
        for (int i = 0; i < ll.text_count; i++)
            if (ll.texts[i].len != LL_ROW) short_rows++;
        ASSERT_EQ_INT(1 + extra, (long)short_rows);
        ASSERT_EQ_INT(extra ? 1 : LL_PIECE % LL_ROW, (long)ll.texts[ll.text_count - 1].len);
        wlx_context_destroy(&ll.ctx);
    }
}

SUITE(editor_long_lines) {
    RUN_TEST(editor_long_line_typing_is_always_on_screen);
    RUN_TEST(editor_long_line_typing_in_the_middle_shows);
    RUN_TEST(editor_long_line_right_and_left_cross_the_limits);
    RUN_TEST(editor_long_line_caret_at_the_end_of_a_piece);
    RUN_TEST(editor_long_line_keys_and_clicks_reach_the_end);
    RUN_TEST(editor_long_line_switch_to_wrapped);
    RUN_TEST(editor_long_line_drag_selects_to_the_ends);
    RUN_TEST(editor_long_line_jumps_show_their_place);
    RUN_TEST(editor_long_line_composition_shows);
    RUN_TEST(editor_long_line_marks_show_past_the_limits);
    RUN_TEST(editor_long_line_selection_crosses_the_end_of_a_piece);
    RUN_TEST(editor_long_line_text_colours_cross_the_end_of_a_piece);
    RUN_TEST(editor_long_line_is_one_line_to_the_outside);
    RUN_TEST(editor_long_line_up_to_one_piece_has_full_rows);
}
