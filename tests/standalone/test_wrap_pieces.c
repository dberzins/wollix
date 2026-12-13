// test_wrap_pieces.c - a wrapped editor lays a long line out in pieces; here
// with pieces of 200 bytes, so that a short document has many piece ends.
//
// The test works the rows out by itself, from the rule in the docs and the
// mock's widths, and shares only the text units with the editor. Every check
// compares with what the editor drew, not with its buffer alone:
//   - where pieces start, for every kind of text;
//   - random use (typing, deleting, undo, cut and paste, keys, clicks, wheel,
//     drags of the thumb and of a selection, jumps, compositions, edits from
//     outside, other sizes and fonts): after every frame each row on screen is
//     the right text at the right place, the line numbers, the selection, the
//     caret and the scrollbar too, and the frame after it draws the same and
//     measures nothing;
//   - the stored rows: none is left from before an edit, and they keep to
//     their ceiling.
//
// Compiled as its own translation unit (it is NOT part of the single-TU
// test_runner) with -DWLX_EDITOR_WRAP_PIECE_BYTES=200.

#define WLX_DEBUG
#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#include "wollix_editor.h"
#include "tests.h"
#include "test_mock_backend.h"

#if WLX_EDITOR_WRAP_PIECE_BYTES != 200
#error "build with -DWLX_EDITOR_WRAP_PIECE_BYTES=200"
#endif

enum { PIECE = 200, BACK = 128, DOC_CAP = 100000, MAX_ROWS = 24000 };

// ============================================================================
// The backend: whole-pixel widths, so that sums are exact; every call counted
// ============================================================================

static const WLX_Color TEXT_COLOR = { 250, 250, 250, 255 };
static const WLX_Color SELECTION_COLOR = { 10, 20, 200, 255 };
static const WLX_Color CARET_COLOR = { 200, 20, 10, 255 };

typedef struct { float x, y; size_t len; char text[260]; } Drawn_Text;
typedef struct { float x0, x1, y; } Drawn_Bar;

static Drawn_Text texts[4000];
static int text_count;
static Drawn_Bar selected[400];
static int selected_count;
static Drawn_Bar caret;       // x1 unused
static int caret_count;
static WLX_Rect text_area;    // the frame's first clip: the band
static WLX_Rect thumb;        // the last rectangle drawn at the right edge
static bool text_area_seen;
static long measures;
static long units_measured;
static bool proportional;
static int font_size;

static float byte_w(unsigned char c) {
    if (!proportional) return 5.0f;
    return c == 'i' || c == ' ' || c == '.' ? 2.0f : c == 'W' ? 9.0f : 5.0f;
}

static float text_w(const char *text, size_t len) {
    float x = 0.0f;
    for (size_t i = 0; i < len; i++) x += byte_w((unsigned char)text[i]);
    return x;
}

static void count_measure(const char *text, size_t len, WLX_Text_Style style,
                          float *out_w, float *out_h, void *user) {
    (void)style; (void)user;
    measures++;
    if (out_w) *out_w = text_w(text, len);
    if (out_h) *out_h = (float)font_size;
}

static size_t count_advances(const char *text, size_t len, WLX_Text_Style style,
                             const size_t *unit_ends, size_t unit_count, float *out, void *user) {
    (void)len; (void)style; (void)user;
    measures++;
    units_measured += (long)unit_count;
    float x = 0.0f;
    size_t at = 0;
    for (size_t k = 0; k < unit_count; k++) {
        x += text_w(text + at, unit_ends[k] - at);
        at = unit_ends[k];
        out[k] = x;
    }
    return unit_count;
}

static void keep_clip(WLX_Rect rect, void *user) {
    (void)user;
    if (!text_area_seen) { text_area = rect; text_area_seen = true; }
}

static void keep_text(const char *text, size_t len, float x, float y, WLX_Text_Style style, void *user) {
    (void)style; (void)user;
    if (text_count == (int)(sizeof(texts) / sizeof(texts[0]))) return;
    Drawn_Text *t = &texts[text_count++];
    t->x = x;
    t->y = y;
    t->len = len;
    memcpy(t->text, text, len < sizeof(t->text) ? len : sizeof(t->text));
}

static bool same_color(WLX_Color a, WLX_Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

static void keep_rect(WLX_Rect r, WLX_Color color, void *user) {
    (void)user;
    if (r.x >= text_area.x + text_area.w && r.w < 20.0f) thumb = r;
    if (!same_color(color, SELECTION_COLOR)) return;
    if (selected_count == (int)(sizeof(selected) / sizeof(selected[0]))) return;
    selected[selected_count++] = (Drawn_Bar){ r.x, r.x + r.w, r.y };
}

static void keep_line(float x1, float y1, float x2, float y2, float thick, WLX_Color color, void *user) {
    (void)x2; (void)y2; (void)thick; (void)user;
    if (!same_color(color, CARET_COLOR)) return;
    caret = (Drawn_Bar){ x1, 0.0f, y1 };
    caret_count++;
}

// ============================================================================
// The editor under test
// ============================================================================

static WLX_Context ctx;
static char doc[DOC_CAP];
static size_t doc_len;
static WLX_Editor_View view;
static WLX_Editor_Request request;
static bool focused;
static float editor_w, editor_h;
static bool wrapped, numbers, read_only, batched;
static uint32_t revision;

static void open_editor(float w, float h) {
    test_ctx_init(&ctx, 1000.0f, 5000.0f);   // room for every size of the editor
    ctx.backend.measure_text = count_measure;
    if (batched) ctx.backend.measure_text_advances = count_advances;
    ctx.backend.draw_text = keep_text;
    ctx.backend.draw_rect = keep_rect;
    ctx.backend.draw_line = keep_line;
    ctx.backend.begin_scissor = keep_clip;
    editor_w = w;
    editor_h = h;
    wlx_zero_struct(view);
    wlx_zero_struct(request);
}

static bool frame(const WLX_Input_State *in) {
    text_count = selected_count = caret_count = 0;
    text_area_seen = false;
    wlx_zero_struct(thumb);
    measures = units_measured = 0;
    test_frame_begin_input(&ctx, in);
    wlx_layout_begin(&ctx, 2, WLX_VERT, .padding = 0, .gap = 0,
        .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(editor_h), WLX_SLOT_FLEX(1) });
    bool changed = wlx_editor_impl(&ctx, NULL, doc, sizeof(doc), &doc_len,
        wlx_default_editor_opt(.content_padding = 4, .border_width = 0,
            .font_size = font_size, .wrap = wrapped, .line_numbers = numbers,
            .read_only = read_only, .width = editor_w, .revision = revision,
            .front_color = TEXT_COLOR, .selection_color = SELECTION_COLOR,
            .cursor_color = CARET_COLOR, .out_view = &view, .out_focused = &focused,
            .request = &request), "pieces", 1);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    return changed;
}

// The mouse far outside, no key down.
static WLX_Input_State rest(void) {
    WLX_Input_State in;
    wlx_zero_struct(in);
    in.mouse_x = in.mouse_y = -100;
    return in;
}

static void press(WLX_Input_State *in, int key, uint32_t mods) {
    in->keys_pressed[key] = in->keys_down[key] = true;
    in->modifiers |= mods;
}

static WLX_Editor_State *editor_state(void) {
    for (size_t i = 0; i < ctx.states.capacity; i++) {
        WLX_State_Map_Slot *slot = &ctx.states.slots[i];
        if (slot->id != 0 && slot->data_size == sizeof(WLX_Editor_State))
            return (WLX_Editor_State *)slot->data;
    }
    return NULL;
}

static WLX_Line_Index *editor_index(void) {
    return ctx.editor_indices.count > 0 ? &ctx.editor_indices.items[0] : NULL;
}

// ============================================================================
// The rows, worked out from the rule
// ============================================================================

typedef struct {
    size_t line;         // and the line's first byte
    size_t piece, row;   // the piece's number in the line, the row's in the piece
    size_t start, end;   // the text drawn
    bool soft;           // the line goes on in the next row
    bool head;           // the line's first row
} Row;

static Row rows[MAX_ROWS];
static size_t row_count;

static size_t unit_at[DOC_CAP + 1];   // where the character that holds a byte starts

static void find_units(void) {
    for (size_t at = 0; at < doc_len; ) {
        size_t next = wlx_text_unit_next(doc, doc_len, at);
        for (size_t i = at; i < next; i++) unit_at[i] = at;
        at = next;
    }
    unit_at[doc_len] = doc_len;
}

static bool blank(size_t at) { return doc[at] == ' ' || doc[at] == '\t'; }

// A piece starts just after the last space or tab in the 128 bytes before k
// pieces' length, else at the start of the character there.
static size_t piece_start(size_t line_start, size_t k) {
    size_t target = line_start + k * PIECE;
    for (size_t at = target; at > target - BACK; at--)
        if (blank(at - 1) && unit_at[at] == at) return at;
    return unit_at[target];
}

// Where the row from `start` ends, in a piece whose text ends at `end`.
static size_t row_end(size_t start, size_t end, float width, float tab) {
    float x = 0.0f;
    size_t at = start, after_blank = start;
    while (at < end) {
        size_t next = wlx_text_unit_next(doc, doc_len, at);
        float to = doc[at] == '\t' ? (floorf(x / tab) + 1.0f) * tab : x + text_w(doc + at, next - at);
        if (to > width && at > start) return after_blank > start ? after_blank : at;
        x = to;
        if (blank(at)) after_blank = next;
        at = next;
    }
    return end;
}

static void add_row(Row r) {
    if (row_count < MAX_ROWS) rows[row_count++] = r;
}

static void work_rows_out(float width, float tab) {
    row_count = 0;
    find_units();
    size_t line = 0, start = 0;
    for (;;) {
        size_t end = start;
        while (end < doc_len && doc[end] != '\n' && doc[end] != '\r') end++;
        size_t piece = 0, from = start;
        bool head = true;
        while (from < end || (head && end == start)) {
            size_t to = end, number = piece;   // of the piece after
            for (size_t k = 1; start + k * PIECE < end; k++) {
                size_t at = piece_start(start, k);
                if (at > from) { to = at; number = k; break; }
            }
            size_t row = 0;
            for (size_t at = from;;) {
                size_t stop = row_end(at, to, width, tab);
                add_row((Row){ line, piece, row, at, stop, stop < end, head });
                head = false;
                row++;
                at = stop;
                if (at >= to) break;
            }
            piece = number;
            from = to;
            if (end == start) break;
        }
        if (end >= doc_len) break;
        start = end + (doc[end] == '\r' && end + 1 < doc_len && doc[end + 1] == '\n' ? 2 : 1);
        line++;
    }
}

// The row an offset is shown on: a soft break belongs to the row it starts.
static size_t row_of(size_t at) {
    size_t lo = 0, hi = row_count;
    while (lo + 1 < hi) {
        size_t mid = (lo + hi) / 2;
        if (rows[mid].start <= at) lo = mid; else hi = mid;
    }
    return lo;
}

static float row_x(const Row *r, size_t at, float tab) {
    float x = 0.0f;
    for (size_t p = r->start; p < at && p < r->end; ) {
        size_t next = wlx_text_unit_next(doc, doc_len, p);
        x = doc[p] == '\t' ? (floorf(x / tab) + 1.0f) * tab : x + text_w(doc + p, next - p);
        p = next;
    }
    return x;
}

// ============================================================================
// What is on screen against the rows
// ============================================================================

static char why[300];
static bool composing;   // the caret is drawn in the input method's string then
static long rows_checked, carets_checked, clicks_checked, jumps_checked, scrolls_checked;

#define WRONG(...) do { snprintf(why, sizeof(why), __VA_ARGS__); return false; } while (0)

static float tab_px(void) { return 4.0f * byte_w(' '); }

// The anchor as a row of the document, and the fraction above the view.
static bool anchor_row(size_t *out) {
    const WLX_Editor_State *s = editor_state();
    for (size_t k = 0; k < row_count; k++) {
        if (rows[k].line == s->first_line && rows[k].piece == s->first_piece
            && rows[k].row == s->first_row) { *out = k; return true; }
    }
    WRONG("no row %zu in piece %zu of line %zu", s->first_row, s->first_piece, s->first_line);
}

static bool row_drawn_right(const Row *r, float y, int *next) {
    size_t at = r->start;
    while (*next < text_count && fabsf(texts[*next].y - y) < 0.01f && texts[*next].x >= text_area.x) {
        const Drawn_Text *t = &texts[*next];
        while (at < r->end && doc[at] == '\t') at++;
        if (fabsf(t->x - (text_area.x + row_x(r, at, tab_px()))) > 0.01f)
            WRONG("text at %zu drawn at x %.1f", at, t->x - text_area.x);
        size_t n = t->len < sizeof(t->text) ? t->len : sizeof(t->text);
        if (at + t->len > r->end || memcmp(t->text, doc + at, n) != 0)
            WRONG("row [%zu,%zu) draws other text at %zu", r->start, r->end, at);
        at += t->len;
        (*next)++;
    }
    while (at < r->end && doc[at] == '\t') at++;
    if (at != r->end) WRONG("row [%zu,%zu) stops at %zu", r->start, r->end, at);
    return true;
}

static bool selection_drawn_right(const Row *r, float y) {
    size_t lo = view.cursor < view.anchor ? view.cursor : view.anchor;
    size_t hi = view.cursor < view.anchor ? view.anchor : view.cursor;
    if (lo < r->start) lo = r->start;
    if (hi > r->end) hi = r->end;
    int found = 0;
    for (int i = 0; i < selected_count; i++) {
        if (fabsf(selected[i].y - y) > 0.01f) continue;
        found++;
        if (lo >= hi || fabsf(selected[i].x0 - text_area.x - row_x(r, lo, tab_px())) > 0.01f
            || fabsf(selected[i].x1 - text_area.x - row_x(r, hi, tab_px())) > 0.01f)
            WRONG("the selection on row [%zu,%zu) runs from %.1f to %.1f", r->start, r->end,
                selected[i].x0 - text_area.x, selected[i].x1 - text_area.x);
    }
    if (focused && lo < hi && found != 1) WRONG("row [%zu,%zu) has %d selections", r->start, r->end, found);
    return true;
}

// The numbers stand beside the first rows of lines, and nowhere else.
static bool number_drawn_right(const Row *r, float y) {
    int found = 0;
    for (int i = 0; i < text_count; i++) {
        if (texts[i].x >= text_area.x || fabsf(texts[i].y - y) > 0.01f) continue;
        char want[24];
        int n = snprintf(want, sizeof(want), "%zu", r->line + 1);
        if (!r->head || texts[i].len != (size_t)n || memcmp(texts[i].text, want, (size_t)n) != 0)
            WRONG("\"%.*s\" beside row [%zu,%zu) of line %zu", (int)texts[i].len, texts[i].text,
                r->start, r->end, r->line + 1);
        found++;
    }
    if (found != (numbers && r->head ? 1 : 0)) WRONG("%d numbers beside row [%zu,%zu)", found, r->start, r->end);
    return true;
}

// The first and last row that show whole; first > last when none does.
static size_t whole_first, whole_last;

static bool screen_right(void) {
    float lh = (float)font_size;
    work_rows_out(text_area.w, tab_px());
    if (row_count == MAX_ROWS) WRONG("more rows than the test holds");
    size_t top = 0;
    if (!anchor_row(&top)) return false;
    float hidden = editor_state()->y_frac * lh;
    whole_first = 1;
    whole_last = 0;
    int next = 0;   // the rows' text comes first, then the line numbers
    for (size_t k = top; k < row_count; k++) {
        float y = text_area.y + (float)(k - top) * lh - hidden;
        if (y >= text_area.y + text_area.h) break;
        // A row hidden whole: the fraction above the view can round up to one.
        if (y + lh < text_area.y + 0.01f && (next == text_count || texts[next].y > y + 0.5f)) continue;
        if (!row_drawn_right(&rows[k], y, &next)) return false;
        if (y + lh > text_area.y) {
            if (!selection_drawn_right(&rows[k], y)) return false;
            if (!number_drawn_right(&rows[k], y)) return false;
        }
        if (y >= text_area.y - 0.51f && y + lh <= text_area.y + text_area.h + 0.51f) {
            if (whole_first > whole_last) whole_first = k;
            whole_last = k;
        }
        rows_checked++;
    }
    if (next < text_count && texts[next].x >= text_area.x) WRONG("text below the last row");
    if ((float)(row_count - top) * lh - hidden < text_area.h - 0.6f && (top > 0 || hidden > 0.0f))
        WRONG("room below the last row");

    size_t first = row_of(view.cursor);
    if (view.line != rows[first].line) WRONG("the caret's line reads %zu, not %zu", view.line, rows[first].line);
    if (caret_count > 0 && !composing) {
        float y = text_area.y + ((float)first - (float)top) * lh - hidden;
        if (first < top || fabsf(caret.x0 - text_area.x - row_x(&rows[first], view.cursor, tab_px())) > 1.01f
            || caret.y < y - 0.01f || caret.y > y + lh)
            WRONG("the caret of %zu is drawn at %.1f,%.1f; row [%zu,%zu) is at %.1f", view.cursor,
                caret.x0 - text_area.x, caret.y, rows[first].start, rows[first].end, y);
        carets_checked++;
    }
    return true;
}

static bool shows(size_t row) { return whole_first <= whole_last && row >= whole_first && row <= whole_last; }

// ============================================================================
// Random use
// ============================================================================

static unsigned seed;

static unsigned pick(unsigned n) {
    seed = seed * 1103515245u + 12345u;
    return ((seed >> 8) & 0xFFFFFFu) % n;
}

static void put(const char *s) {
    size_t n = strlen(s);
    if (doc_len + n >= sizeof(doc) / 2) return;
    memcpy(doc + doc_len, s, n);
    doc_len += n;
}

// Lines of up to about 2,500 bytes: one letter, words, marks on one character,
// or everything; some of them ended by CRLF, some documents by nothing.
static void fill_doc(void) {
    static const char *const parts[] = { "word ", "i", "W", " ", "  ", "longerword ", ". ", "\t",
        "\xC3\xA9", "e\xCC\x81", "\xE6\xBC\xA2", "\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7",
        "\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8", "\xFF" };
    doc_len = 0;
    unsigned kind = pick(5);
    unsigned lines = 1 + pick(6);
    for (unsigned l = 0; l < lines; l++) {
        unsigned n = pick(3) ? pick(500) : pick(8);
        while (n-- > 0) {
            if (kind == 0) put("a");
            else if (kind == 1) put(pick(2) ? "word " : "longerword ");
            else if (kind == 2 && pick(40)) put("\xCC\x81");
            else put(parts[pick(sizeof(parts) / sizeof(parts[0]))]);
        }
        if (l + 1 < lines || pick(2)) put(pick(5) ? "\n" : "\r\n");
    }
    doc[doc_len] = '\0';
}

// The scroll position in rows from the document's start.
static float position(void) {
    size_t top = 0;
    (void)anchor_row(&top);
    return (float)top + editor_state()->y_frac;
}

static long bars_checked, bars_shown;

// At rest the scrollbar is there when the rows do not fit at the width the text
// has without it. Where they do fit it stays only under a view that is scrolled,
// which the narrower text can be.
static bool bar_right(void) {
    if (numbers || doc_len == 0 || text_area.h < (float)font_size) return true;
    float full = editor_w - 8.0f - WLX_TEXT_FIELD_INSET - WLX_TEXT_CARET_ROOM, shown = text_area.w;
    bool bar = shown < full - 1.0f;
    work_rows_out(full, tab_px());
    bool needed = row_count > (size_t)(text_area.h / (float)font_size);
    work_rows_out(shown, tab_px());
    bars_checked++;
    if (bar) bars_shown++;
    if (needed && !bar) WRONG("no scrollbar, and the rows do not fit");
    if (bar && !needed && position() <= 0.0f) WRONG("a scrollbar, and the rows fit");
    return true;
}

// The frame as it stands, and two at rest after it.
static bool settles_right(void) {
    if (view.line_count == 0 || doc_len == 0) return true;
    if (!screen_right()) return false;
    WLX_Input_State calm = rest();
    for (int i = 0; i < 2; i++) {
        (void)frame(&calm);
        if (!screen_right()) return false;
    }
    if (measures > 1 + (numbers ? 1 + text_count : 0)) WRONG("a frame at rest measured %ld times", measures);
    return bar_right();
}

static size_t any_place(size_t limit) {
    return wlx_text_normalize_cursor_offset(doc, doc_len, pick((unsigned)limit + 1));
}

// The application changes the text: a stretch goes, or a stretch comes.
static void edit_from_outside(void) {
    size_t at = any_place(doc_len);
    if (pick(2)) {
        size_t end = at + pick(2 * PIECE);
        end = wlx_text_normalize_cursor_offset(doc, doc_len, end < doc_len ? end : doc_len);
        memmove(doc + at, doc + end, doc_len - end);
        doc_len -= end - at;
    } else if (doc_len < 20000) {
        size_t n = 1 + pick(600);
        memmove(doc + at + n, doc + at, doc_len - at);
        for (size_t i = 0; i < n; i++) doc[at + i] = pick(7) ? 'q' : pick(6) ? ' ' : '\n';
        doc_len += n;
    }
    revision++;
}

// A selection dragged from the text past the top or bottom edge, some frames long.
static bool drag_a_selection(void) {
    if (text_area.h < 3.0f * (float)font_size) return true;
    WLX_Input_State in = rest();
    in.mouse_x = (int)text_area.x + 5 + (int)pick(40);
    in.mouse_y = (int)text_area.y + font_size;
    in.mouse_clicked = in.mouse_down = true;
    (void)frame(&in);
    in.mouse_clicked = false;
    in.mouse_y = pick(2) ? (int)(text_area.y + text_area.h) + 5 + (int)pick(60)
        : (int)text_area.y - 5 - (int)pick(60);
    for (unsigned n = 2 + pick(12); n > 0; n--) {
        in.mouse_x = (int)text_area.x + (int)pick(200);
        (void)frame(&in);
        if (doc_len > 0 && !screen_right()) return false;
    }
    return true;
}

// An input method's string grows at the caret; the frame after commits or drops
// it.
static bool compose(void) {
    static const char *const strings[] = { "k", "ka", "kan", "kanji" };
    composing = true;
    bool right = true;
    for (unsigned n = 1 + pick(4), i = 0; right && i < n; i++) {
        WLX_Input_State in = rest();
        strcpy(in.preedit, strings[i]);
        in.preedit_cursor = in.preedit_sel_len = -1;
        (void)frame(&in);
        right = doc_len == 0 || screen_right();
    }
    composing = false;
    return right;
}

// The uses that act on more than a place: what they do to the text is the
// editor's affair, and after each the screen has to be right.
static bool use_more(void) {
    WLX_Input_State in = rest();
    uint32_t command = test_command_mod();
    switch (pick(12)) {
    case 0: press(&in, WLX_KEY_Z, command); break;
    case 1: press(&in, WLX_KEY_Z, command | WLX_MOD_SHIFT); break;
    case 2: {
        size_t from = any_place(doc_len), to = from + pick(3 * PIECE);
        request = (WLX_Editor_Request){ .select = true, .anchor = from, .cursor = to };
        press(&in, pick(2) ? WLX_KEY_X : WLX_KEY_C, command);
        break;
    }
    case 3: case 4: press(&in, WLX_KEY_V, command); break;
    case 5: press(&in, pick(2) ? WLX_KEY_BACKSPACE : WLX_KEY_DELETE, pick(2) ? WLX_MOD_CTRL : 0); break;
    case 6: if (!drag_a_selection()) return false; break;
    case 7:
        if (!compose()) return false;
        if (pick(2)) strcpy(in.text_input, "KANJI");
        break;
    case 8: edit_from_outside(); break;
    case 9:
        press(&in, WLX_KEY_A, command);
        if (pick(4) == 0) {
            (void)frame(&in);
            in = rest();
            strcpy(in.text_input, "z");
        }
        break;
    case 10: strcpy(in.text_input, "several words at once \n"); break;
    case 11:
        wrapped = false;
        (void)frame(&in);
        wrapped = true;
        break;
    default: break;
    }
    (void)frame(&in);
    return settles_right();
}

static bool use_once(bool *dragging, int *drag_y) {
    float lh = (float)font_size;
    WLX_Input_State in = rest();
    bool key = false, jump = false, click = false, wheel = false;
    size_t caret_was = view.cursor, row_was = row_of(view.cursor), jump_to = 0, jump_last = 0, click_to = 0;
    size_t was_first = whole_first, was_last = whole_last;
    bool centred = false;
    float pos_was = position(), notches = 0.0f;
    int step = 0;

    if (*dragging) {
        *drag_y += (int)pick(80) - 40;
        in.mouse_x = (int)(editor_w - 6.0f);
        in.mouse_y = *drag_y;
        in.mouse_down = pick(5) != 0;
        *dragging = in.mouse_down;
    } else switch (pick(22)) {
    case 0: case 1:
        notches = (float)((int)pick(13) - 6);
        in.mouse_x = (int)(text_area.x + text_area.w / 2.0f);
        in.mouse_y = (int)(text_area.y + text_area.h / 2.0f);
        in.wheel_delta = notches;
        wheel = true;
        break;
    case 2: case 3: step = 1;  press(&in, WLX_KEY_DOWN, 0); key = true; break;
    case 4: case 5: step = -1; press(&in, WLX_KEY_UP, 0);   key = true; break;
    case 6: press(&in, WLX_KEY_PAGE_DOWN, pick(2) ? WLX_MOD_SHIFT : 0); key = true; break;
    case 7: press(&in, WLX_KEY_PAGE_UP, pick(2) ? WLX_MOD_SHIFT : 0);   key = true; break;
    case 8: press(&in, WLX_KEY_END, pick(3) ? 0 : test_command_mod());  key = true; break;
    case 9: press(&in, WLX_KEY_HOME, pick(3) ? 0 : test_command_mod()); key = true; break;
    case 10: press(&in, pick(2) ? WLX_KEY_LEFT : WLX_KEY_RIGHT, pick(2) ? WLX_MOD_SHIFT : 0); key = true; break;
    case 11: case 12: case 13:
        strcpy(in.text_input, pick(3) ? "typed " : pick(2) ? "\xC3\xA9" : "x");
        key = true;
        break;
    case 14: press(&in, pick(2) ? WLX_KEY_BACKSPACE : WLX_KEY_ENTER, 0); key = true; break;
    case 15: case 16: {
        // To one place, or to a range of up to 90 characters.
        jump_to = jump_last = wlx_text_normalize_cursor_offset(doc, doc_len, pick((unsigned)doc_len + 1));
        size_t end = jump_to;
        for (unsigned n = pick(2) ? pick(90) : 0; n > 0 && end < doc_len; n--) {
            jump_last = end;
            end = wlx_text_unit_next(doc, doc_len, end);
        }
        request = (WLX_Editor_Request){ .select = pick(2) != 0, .anchor = jump_to, .cursor = jump_to,
            .reveal = pick(2) ? WLX_EDITOR_REVEAL_CENTER : WLX_EDITOR_REVEAL_NEAREST,
            .offset = jump_to, .offset_end = end };
        centred = request.reveal == WLX_EDITOR_REVEAL_CENTER;
        jump = true;
        break;
    }
    case 17: case 18:
        if (whole_first <= whole_last) {
            const Row *r = &rows[whole_first + pick((unsigned)(whole_last - whole_first + 1))];
            // A pixel into a character is before it.
            size_t at = r->start;
            for (unsigned n = pick(60); n > 0 && at < r->end; n--) {
                size_t after = wlx_text_unit_next(doc, doc_len, at);
                if (after >= r->end) break;
                at = after;
            }
            if (at < r->end && doc[at] != '\t' && doc[at] != ' ' && doc[at] != '.' && doc[at] != 'i') {
                size_t k = (size_t)(r - rows);
                in.mouse_x = (int)(text_area.x + row_x(r, at, tab_px())) + 1;
                in.mouse_y = (int)(text_area.y + ((float)k - position()) * lh + lh / 2.0f);
                in.mouse_clicked = in.mouse_down = true;
                click_to = at;
                click = true;
            }
        }
        break;
    case 19: editor_w = 70.0f + (float)pick(400); break;
    case 20: editor_h = 30.0f + (float)pick(300); break;
    case 21:
        if (pick(3) == 0) { font_size = 8 + (int)pick(10); }
        else {
            in.mouse_x = (int)(editor_w - 6.0f);
            in.mouse_y = *drag_y = (int)pick((unsigned)editor_h);
            in.mouse_clicked = in.mouse_down = true;
            *dragging = true;
        }
        break;
    default: break;
    }

    bool changed = frame(&in);
    if (view.line_count == 0 || doc_len == 0) return true;
    if (!screen_right()) return false;

    bool room = text_area.h >= 2.0f * lh;
    bool caret_follows = key && focused && room && (changed || view.cursor != caret_was);
    if (jump && room) {
        size_t from = row_of(jump_to), to = row_of(jump_last);
        if (!shows(from)) WRONG("the jump to %zu does not show it", jump_to);
        // Where the view goes: nowhere when the rows showed whole; with them in
        // the middle; or just so far that they show, from above or below. More
        // rows than fit show from the first.
        size_t fit = (size_t)(text_area.h / lh), n = to - from + 1;
        float end = (float)row_count - text_area.h / lh;
        float want = (float)from;
        if (from >= was_first && to <= was_last) want = pos_was;
        else if (n <= fit && centred) want = from > (fit - n) / 2 ? (float)(from - (fit - n) / 2) : 0.0f;
        else if (n <= fit && from >= was_first && was_first <= was_last) want = (float)(to + 1) - text_area.h / lh;
        want = wlx_clampf(want, 0.0f, end > 0.0f ? end : 0.0f);
        if (fabsf(position() - want) > 0.06f)
            WRONG("the jump to rows %zu to %zu went to row %.2f, not %.2f", from, to, position(), want);
        jumps_checked++;
    }
    if (caret_follows && !shows(row_of(view.cursor)))
        WRONG("the caret at %zu moved out of view", view.cursor);
    if (step != 0 && focused && !changed && view.cursor != caret_was) {
        size_t row = row_of(view.cursor);
        bool edge = view.cursor == 0 || view.cursor == doc_len;
        if (!edge && row != row_was + (size_t)step) WRONG("an arrow went from row %zu to %zu", row_was, row);
    }
    if (click && focused && view.anchor == view.cursor) {   // a double click selects a word
        if (view.cursor != click_to) WRONG("a click on %zu went to %zu", click_to, view.cursor);
        clicks_checked++;
    }
    if (wheel && !changed) {
        float end = (float)row_count - text_area.h / lh;
        float want = wlx_clampf(pos_was - notches * WLX_WHEEL_SCROLL_SPEED / lh, 0.0f, end > 0.0f ? end : 0.0f);
        if (fabsf(position() - want) > 0.02f) WRONG("the wheel went to row %.2f, not %.2f", position(), want);
        scrolls_checked++;
    }

    // The frame after draws the same and measures nothing but the reference
    // and the numbers. The bar may go once the text fits, one frame late.
    if (*dragging) return true;
    float band_w = text_area.w;
    WLX_Input_State calm = rest();
    (void)frame(&calm);
    if (!screen_right()) return false;
    (void)frame(&calm);
    if (measures > 1 + (numbers ? 1 + text_count : 0)) WRONG("a frame at rest measured %ld times", measures);
    if (caret_follows && text_area.w == band_w && !shows(row_of(view.cursor)))
        WRONG("the caret left the view a frame later");
    return true;
}

TEST(pieces_random_use_draws_the_right_rows) {
    long frames = 0;
    for (unsigned s = 1; s <= 60; s++) {
        seed = s * 7919u;
        proportional = pick(2) != 0;
        batched = pick(3) != 0;
        numbers = pick(3) == 0;
        read_only = pick(5) == 0;
        font_size = 8 + (int)pick(10);
        wrapped = true;
        revision = 0;
        fill_doc();
        open_editor(120.0f + (float)pick(350), 60.0f + (float)pick(260));
        WLX_Input_State in = rest();
        (void)frame(&in);
        // A click at the start, for the focus.
        in.mouse_x = (int)text_area.x + 1;
        in.mouse_y = (int)text_area.y + 2;
        in.mouse_clicked = in.mouse_down = true;
        (void)frame(&in);
        in = rest();
        (void)frame(&in);
        bool ok = doc_len == 0 || screen_right();
        bool dragging = false;
        int drag_y = 0;
        for (int f = 0; ok && f < 45; f++, frames++) {
            if (doc_len > sizeof(doc) / 2) break;
            ok = !dragging && pick(2) ? use_more()
                : use_once(&dragging, &drag_y) && (dragging || bar_right());
            if (!ok) fprintf(stderr, "seed %u, frame %d: %s\n", s, f, why);
        }
        wlx_context_destroy(&ctx);
        ASSERT_TRUE(ok);
    }
    printf("    %ld frames, %ld rows, %ld carets, %ld clicks, %ld jumps, %ld wheel steps, %ld of %ld with a bar\n",
        frames, rows_checked, carets_checked, clicks_checked, jumps_checked, scrolls_checked,
        bars_shown, bars_checked);
    ASSERT_TRUE(rows_checked > 30000);
    ASSERT_TRUE(carets_checked > 2000 && clicks_checked > 30);
    ASSERT_TRUE(jumps_checked > 50 && scrolls_checked > 50);
    ASSERT_TRUE(bars_shown > 200 && bars_checked - bars_shown > 200);
}

// ============================================================================
// Where pieces start
// ============================================================================

static void fixed_editor(void) {
    proportional = false;
    batched = true;
    numbers = read_only = false;
    font_size = 10;
    wrapped = true;
    revision++;
}

// Asks the editor for its pieces of the document and compares them with the
// rule, and both with the starts given: -1 ends the list.
static void expect_pieces(const long *starts) {
    fixed_editor();
    open_editor(300.0f, 4000.0f);
    WLX_Input_State in = rest();
    (void)frame(&in);
    why[0] = '\0';
    bool right = screen_right();
    if (!right) fprintf(stderr, "%s\n", why);
    ASSERT_TRUE(right);

    WLX_Line_Index *idx = editor_index();
    WLX_Text_Style ts = { .font_size = font_size };
    WLX_Text_Build_Inputs base = wlx_editor_wrap_build_inputs(&ctx, doc, doc_len, ts,
        text_area.w, (float)font_size, tab_px());
    WLX_Editor_Piece p = wlx_editor_piece_at(&base, idx, 0, 0);
    WLX_Editor_Piece before = p;
    size_t at = 0;
    bool more = true;
    for (int i = 0; more; i++) {
        if (starts != NULL) {
            ASSERT_TRUE(starts[i] >= 0);
            ASSERT_EQ_INT(starts[i], (long)p.start);
        }
        ASSERT_EQ_INT((long)at, (long)p.start);
        ASSERT_TRUE(p.end > p.start || p.start == doc_len);
        // Every way to a piece gives the same one.
        for (size_t off = p.start; off < p.end; off += 7) {
            WLX_Editor_Piece q = wlx_editor_piece_of(&base, idx, off);
            ASSERT_TRUE(q.start == p.start && q.end == p.end && q.number == p.number);
        }
        WLX_Editor_Piece q = wlx_editor_piece_at(&base, idx, p.line, p.number);
        ASSERT_TRUE(q.start == p.start && q.end == p.end && q.number == p.number);
        if (i > 0) {
            q = p;
            ASSERT_TRUE(wlx_editor_piece_prev(&base, idx, &q));
            ASSERT_TRUE(q.start == before.start && q.number == before.number);
        }
        at = p.end;
        before = p;
        more = wlx_editor_piece_next(&base, idx, &p);
        if (!more && starts != NULL) ASSERT_EQ_INT(-1, starts[i + 1]);
    }
    ASSERT_EQ_INT((long)doc_len, (long)at);
    WLX_Editor_Piece last = wlx_editor_piece_last(&base, idx);
    ASSERT_TRUE(last.start == p.start && last.end == p.end);
    wlx_context_destroy(&ctx);
}

static void repeat(const char *s, size_t times) {
    while (times-- > 0) put(s);
}

TEST(pieces_start_after_a_space_near_their_distance) {
    doc_len = 0;
    repeat("word ", 100);                    // 500 bytes; a space ends at every 5th
    expect_pieces((const long[]){ 0, 200, 400, -1 });

    doc_len = 0;
    repeat("sevenn ", 80);                   // 560 bytes: 196 and 399 are the last before
    expect_pieces((const long[]){ 0, 196, 399, -1 });
}

TEST(pieces_without_a_space_start_at_their_distance) {
    doc_len = 0;
    repeat("a", 650);
    expect_pieces((const long[]){ 0, 200, 400, 600, -1 });

    // The last space is 128 bytes before the distance: its end is 127 before,
    // and counts. One byte further it does not.
    doc_len = 0;
    repeat("a", 72); put(" "); repeat("a", 200);
    expect_pieces((const long[]){ 0, 73, -1 });
    doc_len = 0;
    repeat("a", 71); put(" "); repeat("a", 200);
    expect_pieces((const long[]){ 0, 200, -1 });
}

TEST(pieces_runs_of_spaces_and_tabs) {
    doc_len = 0;
    repeat(" ", 450);
    expect_pieces((const long[]){ 0, 200, 400, -1 });
    doc_len = 0;
    repeat("ab\t", 150);                     // a tab ends at every third byte
    expect_pieces((const long[]){ 0, 198, 399, -1 });
    // A space that carries a mark is one character: no start inside it.
    doc_len = 0;
    repeat("a", 190); put(" \xCC\x81"); repeat("a", 100);
    expect_pieces((const long[]){ 0, 200, -1 });
}

TEST(pieces_never_start_at_a_line_break) {
    // Text that ends right where a piece would start has no piece there.
    for (int crlf = 0; crlf < 2; crlf++) {
        doc_len = 0;
        repeat("a", 200); put(crlf ? "\r\n" : "\n"); put("b");
        expect_pieces((const long[]){ 0, crlf ? 202 : 201, -1 });
        doc_len = 0;
        repeat("a", 201); put(crlf ? "\r\n" : "\n"); put("b");
        expect_pieces((const long[]){ 0, 200, crlf ? 203 : 202, -1 });
    }
    doc_len = 0;
    repeat("a", 400);
    expect_pieces((const long[]){ 0, 200, -1 });
    doc_len = 0;
    repeat("a", 400); put("\n");             // the empty last line is a piece too
    expect_pieces((const long[]){ 0, 200, 401, -1 });
}

TEST(pieces_keep_characters_whole) {
    doc_len = 0;
    repeat("\xE6\xBC\xA2", 150);             // three bytes each: 198, 399
    expect_pieces((const long[]){ 0, 198, 399, -1 });
    doc_len = 0;
    repeat("\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8", 60);   // a flag is eight bytes
    expect_pieces((const long[]){ 0, 200, 400, -1 });
    doc_len = 0;
    put("ab"); repeat("\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8", 60);
    expect_pieces((const long[]){ 0, 194, 394, -1 });
    doc_len = 0;
    repeat("ab\xFF\xFE\xC3", 100);           // broken UTF-8: each byte on its own
    expect_pieces((const long[]){ 0, 200, 400, -1 });
}

// One character can be longer than pieces are: it starts one piece, and the next
// one starts past it.
TEST(pieces_a_character_longer_than_several) {
    doc_len = 0;
    repeat("a", 150); put("e"); repeat("\xCC\x81", 400); repeat("b", 300);
    // The character spans 150 to 951; 1,000 is the first distance past it.
    expect_pieces((const long[]){ 0, 150, 1000, 1200, -1 });

    doc_len = 0;
    put("e"); repeat("\xCC\x81", 400); repeat("b", 300);      // at the line's start
    expect_pieces((const long[]){ 0, 1000, -1 });

    doc_len = 0;
    repeat("word ", 38); put("e"); repeat("\xCC\x81", 500);   // and up to its end
    // 190 is after a space and near 200, and the character starts there too.
    expect_pieces((const long[]){ 0, 190, -1 });

    doc_len = 0;
    repeat("word ", 38); put("xxe"); repeat("\xCC\x81", 500);
    // The space is near 200; the character, at 192, holds the distances after.
    expect_pieces((const long[]){ 0, 190, 192, -1 });
}

TEST(pieces_random_text_follows_the_rule) {
    for (unsigned s = 1; s <= 120; s++) {
        seed = s * 104729u;
        fill_doc();
        if (doc_len == 0) continue;
        expect_pieces(NULL);
    }
}

// ============================================================================
// Stored rows
// ============================================================================

// An edit early in a long line moves the start of every later piece through the
// text. Nothing stored before it may be used after, whichever piece is in view.
TEST(pieces_an_edit_leaves_no_stored_row_behind) {
    fixed_editor();
    for (int kind = 0; kind < 3; kind++) {
        doc_len = 0;
        put("first line\n");
        repeat(kind == 1 ? "a" : "words of it ", kind == 1 ? 1500 : 130);
        put("\nlast line\n");
        open_editor(300.0f, 900.0f);         // the whole line in view
        WLX_Input_State in = rest();
        (void)frame(&in);
        ASSERT_TRUE(screen_right());
        in.mouse_x = (int)text_area.x + 1;
        in.mouse_y = (int)text_area.y + 12;  // the long line's first row
        in.mouse_clicked = in.mouse_down = true;
        (void)frame(&in);
        ASSERT_TRUE(focused);
        for (int i = 0; i < 30; i++) {
            in = rest();
            if (kind == 2 && i % 10 == 9) press(&in, WLX_KEY_ENTER, 0);
            else if (i % 4 == 3) press(&in, WLX_KEY_BACKSPACE, 0);
            else strcpy(in.text_input, "x");
            ASSERT_TRUE(frame(&in));
            bool right = screen_right();
            if (!right) fprintf(stderr, "kind %d, edit %d: %s\n", kind, i, why);
            ASSERT_TRUE(right);

            // Every entry is one of today's pieces. One that lay before the
            // edit may have had another end: no lookup finds it.
            WLX_Line_Index *idx = editor_index();
            WLX_Text_Style ts = { .font_size = font_size };
            WLX_Text_Build_Inputs base = wlx_editor_wrap_build_inputs(&ctx, doc, doc_len, ts,
                text_area.w, (float)font_size, tab_px());
            for (size_t e = 0; e < idx->geom.count; e++) {
                const WLX_Text_Geom_Entry *entry = &idx->geom.entries[e];
                if (!entry->used) continue;
                WLX_Editor_Piece p = wlx_editor_piece_of(&base, idx, entry->line_start);
                ASSERT_TRUE(p.start == entry->line_start);
                ASSERT_TRUE(p.end == entry->line_next || entry->line_next < view.cursor);
            }
        }
        wlx_context_destroy(&ctx);
    }
}

// An edit measures the piece it is in and the ones after it. What lies before
// it is as it was: typing at the end of a paragraph costs its last piece. The
// lines above keep the question of the scrollbar, which measures too, out of it.
TEST(pieces_an_edit_measures_nothing_before_it) {
    fixed_editor();
    doc_len = 0;
    repeat("\n", 70);
    repeat("words of it ", 125);             // 1,500 bytes, seven pieces and a half
    open_editor(300.0f, 600.0f);             // all of them in view
    WLX_Input_State in = rest();
    (void)frame(&in);
    in.mouse_x = (int)text_area.x + 1;
    in.mouse_y = (int)text_area.y + 2;
    in.mouse_clicked = in.mouse_down = true;
    (void)frame(&in);
    static const struct { size_t at; long least, most; } places[] = {   // 0: the end
        { 72, 1500, 4000 },                  // at its start: every piece
        { 0, 60, 2 * (PIECE + BACK) },       // at its end: the last one
    };
    for (size_t k = 0; k < 2; k++) {
        in = rest();
        size_t at = places[k].at > 0 ? places[k].at : doc_len;
        request = (WLX_Editor_Request){ .select = true, .anchor = at, .cursor = at,
            .reveal = WLX_EDITOR_REVEAL_NEAREST, .offset = at };
        (void)frame(&in);
        (void)frame(&in);
        strcpy(in.text_input, "x");
        ASSERT_TRUE(frame(&in));
        ASSERT_TRUE(screen_right());
        ASSERT_EQ_INT((long)at + 1, (long)view.cursor);
        ASSERT_TRUE(units_measured >= places[k].least && units_measured <= places[k].most);
    }
    wlx_context_destroy(&ctx);
}

// The same in a document that fits, where an edit also asks whether a scrollbar
// is needed now: that is answered from the stored rows. And when it is needed,
// or no longer, the frame has it right at once.
TEST(pieces_an_edit_that_fits_measures_its_text_once) {
    fixed_editor();
    doc_len = 0;
    repeat("words of it ", 125);
    open_editor(300.0f, 600.0f);
    WLX_Input_State in = rest();
    (void)frame(&in);
    float full_w = text_area.w;
    in.mouse_x = (int)text_area.x + 1;
    in.mouse_y = (int)text_area.y + 2;
    in.mouse_clicked = in.mouse_down = true;
    (void)frame(&in);
    in = rest();
    press(&in, WLX_KEY_END, test_command_mod());
    (void)frame(&in);
    bool bar = false;
    int keys = 0;
    for (; !bar && keys < 400; keys++) {
        in = rest();
        strcpy(in.text_input, "typed ");
        ASSERT_TRUE(frame(&in));
        ASSERT_TRUE(screen_right());
        bar = text_area.w < full_w;
        if (!bar) ASSERT_TRUE(units_measured <= 2 * (PIECE + BACK));
        work_rows_out(full_w, tab_px());
        ASSERT_TRUE(bar == (row_count > (size_t)(text_area.h / (float)font_size)));
    }
    ASSERT_TRUE(bar && keys > 100);
    wlx_context_destroy(&ctx);
}

// The window lays out the pieces its rows are in and not the next one, however
// the last row falls; the others stored are those at the document's end.
TEST(pieces_the_window_lays_out_no_piece_below_it) {
    for (int h = 60; h < 260; h += 10) {
        fixed_editor();
        doc_len = 0;
        repeat("a", 8000);
        open_editor(300.0f, (float)h);
        WLX_Input_State in = rest();
        (void)frame(&in);
        ASSERT_TRUE(screen_right());
        size_t built = (size_t)(text_area.h / 10.0f) + 2 + WLX_EDITOR_OVERSCAN_LINES;
        size_t below = rows[built - 1].end, tail = rows[row_count - built].start;
        WLX_Line_Index *idx = editor_index();
        for (size_t e = 0; e < idx->geom.count; e++) {
            const WLX_Text_Geom_Entry *entry = &idx->geom.entries[e];
            if (entry->used) ASSERT_TRUE(entry->line_start < below || entry->line_next > tail);
        }
        wlx_context_destroy(&ctx);
    }
}

static size_t stored_units(void) {
    const WLX_Text_Geom_Store *s = &editor_index()->geom;
    size_t held = 0;
    for (size_t i = 0; i < s->count; i++) held += s->entries[i].unit_cap;
    return held;
}

// The store's room is that of WLX_TEXT_LINE_MAX_UNITS units an entry, and what it
// holds over that is the entry being built. Pieces are short here, so the store
// is filled by hand with entries of the default length.
TEST(pieces_stored_rows_keep_to_their_ceiling) {
    WLX_Text_Geom_Store store;
    wlx_zero_struct(store);
    WLX_Text_Geom_Env env;
    wlx_zero_struct(env);
    env.wrap = true;
    enum { WANT = 12, BIG = 3000 };          // an entry takes 4,096, so three fit
    size_t ceiling = WANT * (size_t)WLX_TEXT_LINE_MAX_UNITS;
    size_t seen = 0;
    for (size_t f = 0; f < 40; f++) {
        wlx_text_geom_env_check(&store, &env, WANT);
        WLX_Text_Geom_Entry *e = wlx_text_geom_acquire(&store, f * BIG, (f + 1) * BIG);
        ASSERT_TRUE(e != NULL);
        for (uint32_t u = 0; u < BIG; u++) ASSERT_TRUE(wlx_text_geom_push_unit(e, u + 1, 0.0f, 0.0f));
        size_t held = 0;
        for (size_t i = 0; i < store.count; i++) held += store.entries[i].unit_cap;
        if (held > seen) seen = held;
        ASSERT_TRUE(held <= ceiling + e->unit_cap);
        // The oldest gave way: the two before it are there, in their order.
        if (f > 1) {
            ASSERT_TRUE(wlx_text_geom_find(&store, (f - 2) * BIG, (f - 1) * BIG) != NULL);
            ASSERT_TRUE(wlx_text_geom_find(&store, (f - 1) * BIG, f * BIG) != NULL);
            ASSERT_TRUE(wlx_text_geom_find(&store, f * BIG, (f + 1) * BIG) != NULL);
        }
        if (f > 4) ASSERT_TRUE(wlx_text_geom_find(&store, (f - 5) * BIG, (f - 4) * BIG) == NULL);
    }
    ASSERT_TRUE(seen > ceiling);

    // What a frame uses is not taken from it, however much that is.
    wlx_text_geom_env_check(&store, &env, WANT);
    for (size_t k = 0; k < WANT; k++) {
        WLX_Text_Geom_Entry *e = wlx_text_geom_acquire(&store, k * BIG, (k + 1) * BIG);
        ASSERT_TRUE(e != NULL);
        for (uint32_t u = (uint32_t)e->units; u < BIG; u++)
            ASSERT_TRUE(wlx_text_geom_push_unit(e, u + 1, 0.0f, 0.0f));
    }
    for (size_t k = 0; k < WANT; k++)
        ASSERT_TRUE(wlx_text_geom_find(&store, k * BIG, (k + 1) * BIG) != NULL);
    wlx_text_geom_store_free(&store);

    // Unwrapped there is no ceiling to hold: an entry has no more than its share
    // and what it takes is as it always was.
    wlx_zero_struct(store);
    env.wrap = false;
    wlx_text_geom_env_check(&store, &env, WANT);
    for (size_t k = 0; k < WANT; k++) {
        WLX_Text_Geom_Entry *e = wlx_text_geom_acquire(&store, k * BIG, (k + 1) * BIG);
        for (uint32_t u = 0; u < BIG; u++) ASSERT_TRUE(wlx_text_geom_push_unit(e, u + 1, 0.0f, 0.0f));
        wlx_text_geom_env_check(&store, &env, WANT);
    }
    for (size_t k = 0; k < WANT; k++)
        ASSERT_TRUE(wlx_text_geom_find(&store, k * BIG, (k + 1) * BIG) != NULL);
    wlx_text_geom_store_free(&store);
}

// Paging through a long line holds no more than the ceiling either.
TEST(pieces_paging_through_a_line_stays_bounded) {
    fixed_editor();
    doc_len = 0;
    repeat("words to page through ", 900);
    open_editor(300.0f, 120.0f);
    size_t most = 0;
    for (int f = 0; f < 200; f++) {
        WLX_Input_State in = rest();
        in.mouse_x = 50;
        in.mouse_y = 50;
        in.wheel_delta = -4.0f;
        (void)frame(&in);
        ASSERT_TRUE(screen_right());
        if (stored_units() > most) most = stored_units();
    }
    ASSERT_TRUE(most <= editor_index()->geom.want_cap * (size_t)WLX_TEXT_LINE_MAX_UNITS);
    ASSERT_TRUE(whole_last + 1 == row_count);
    wlx_context_destroy(&ctx);
}

// Switching wrapping off in the middle of a long line and on again: no piece is
// left over in the position, in either mode.
TEST(pieces_leave_the_position_with_the_wrap) {
    fixed_editor();
    doc_len = 0;
    repeat("words of a long line ", 100);
    put("\nsecond\n");
    open_editor(300.0f, 100.0f);
    WLX_Input_State in = rest();
    (void)frame(&in);
    request = (WLX_Editor_Request){ .reveal = WLX_EDITOR_REVEAL_CENTER, .offset = 1200 };
    (void)frame(&in);
    ASSERT_TRUE(screen_right());
    ASSERT_TRUE(editor_state()->first_piece > 2);
    wrapped = false;
    (void)frame(&in);
    ASSERT_EQ_INT(0, (long)editor_state()->first_piece);
    ASSERT_EQ_INT(0, (long)editor_state()->first_row);
    wrapped = true;
    (void)frame(&in);
    ASSERT_TRUE(screen_right());
    wlx_context_destroy(&ctx);
}

// The position holds a piece's number. An edit that shortens the line below it
// leaves a number with no piece; the view then goes to the line's last one.
TEST(pieces_a_position_past_the_line_is_put_right) {
    fixed_editor();
    doc_len = 0;
    repeat("words of a long line ", 100);
    open_editor(300.0f, 100.0f);
    WLX_Input_State in = rest();
    (void)frame(&in);
    request = (WLX_Editor_Request){ .reveal = WLX_EDITOR_REVEAL_CENTER, .offset = 1900 };
    (void)frame(&in);
    ASSERT_TRUE(editor_state()->first_piece > 6);
    doc_len = 450;
    revision++;
    (void)frame(&in);
    bool right = screen_right();
    if (!right) fprintf(stderr, "%s\n", why);
    ASSERT_TRUE(right);
    ASSERT_TRUE(editor_state()->first_piece <= 2);
    wlx_context_destroy(&ctx);
}

// The same with lines after it: the view stays at the line, its first piece now,
// and the numbers beside it go by that.
TEST(pieces_a_position_past_a_line_among_others) {
    fixed_editor();
    numbers = true;
    doc_len = 0;
    repeat("words of a long line ", 100);
    size_t long_len = doc_len;
    for (int i = 0; i < 40; i++) put("\nshort");
    open_editor(300.0f, 100.0f);
    WLX_Input_State in = rest();
    (void)frame(&in);
    request = (WLX_Editor_Request){ .reveal = WLX_EDITOR_REVEAL_CENTER, .offset = 1900 };
    (void)frame(&in);
    ASSERT_TRUE(editor_state()->first_piece > 6);
    // All but 100 bytes of the long line go.
    memmove(doc + 100, doc + long_len, doc_len - long_len);
    doc_len -= long_len - 100;
    revision++;
    for (int f = 0; f < 2; f++) {
        (void)frame(&in);
        bool right = screen_right();
        if (!right) fprintf(stderr, "%s\n", why);
        ASSERT_TRUE(right);
        ASSERT_EQ_INT(0, (long)editor_state()->first_line);
        ASSERT_EQ_INT(0, (long)editor_state()->first_piece);
    }
    wlx_context_destroy(&ctx);
}

// The thumb follows the bytes within a long line. A document that is one line
// leaves it a few pixels to move, and each of them goes further through the
// line, to its end.
TEST(pieces_the_scrollbar_goes_through_one_long_line) {
    fixed_editor();
    doc_len = 0;
    repeat("words of a long line ", 180);
    open_editor(300.0f, 200.0f);
    WLX_Input_State in = rest();
    (void)frame(&in);
    ASSERT_TRUE(screen_right());
    in.mouse_x = 290;
    in.mouse_y = 6;
    in.mouse_clicked = in.mouse_down = true;
    (void)frame(&in);
    float last = position();
    int moves = 0;
    for (int y = 6; y <= 60; y++) {
        in = rest();
        in.mouse_x = 290;
        in.mouse_y = y;
        in.mouse_down = true;
        (void)frame(&in);
        ASSERT_TRUE(screen_right());
        ASSERT_TRUE(position() >= last - 0.01f);
        if (position() > last + 1.0f) moves++;
        last = position();
    }
    ASSERT_TRUE(whole_last + 1 == row_count);
    ASSERT_TRUE(moves > 4);
    wlx_context_destroy(&ctx);
}

// A press in the text, held past an edge, scrolls the view to the document's end
// and the selection with it, or to its start. The long line is the document, or
// its last or first line; the scrollbar counts it as one line either way.
TEST(pieces_a_text_drag_reaches_both_ends) {
    for (int kind = 0; kind < 3; kind++) for (int up = 0; up < 2; up++) {
        fixed_editor();
        doc_len = 0;
        if (kind == 1) repeat("short\n", 30);
        repeat("words of a long line ", 450);
        if (kind == 2) repeat("\nshort", 30);
        open_editor(220.0f, 150.0f);
        WLX_Input_State in = rest();
        (void)frame(&in);
        request = (WLX_Editor_Request){ .reveal = WLX_EDITOR_REVEAL_CENTER, .offset = doc_len / 2 };
        (void)frame(&in);
        ASSERT_TRUE(screen_right());
        in.mouse_x = (int)text_area.x + 60;
        in.mouse_y = (int)text_area.y + 75;
        in.mouse_clicked = in.mouse_down = true;
        (void)frame(&in);
        size_t pressed_at = view.cursor;
        in.mouse_clicked = false;
        in.mouse_y = up ? -60 : 260;
        int frames = 0;
        for (bool scrolling = true; scrolling && frames < 2000; frames++) {
            float was = position();
            (void)frame(&in);
            ASSERT_TRUE(screen_right());
            scrolling = wlx_frame_delay(&ctx) == 0.0f || position() != was;
        }
        ASSERT_TRUE(frames > 20 && frames < 2000);   // it scrolled, and came to rest
        ASSERT_EQ_INT((long)pressed_at, (long)view.anchor);
        ASSERT_EQ_INT(up ? 0 : (long)row_count - 1, (long)row_of(view.cursor));
        ASSERT_TRUE(shows(up ? 0 : row_count - 1));
        wlx_context_destroy(&ctx);
    }
}

// A press on the thumb moves nothing. The thumb's place is one number for a line
// and the fraction of it, and the row it stands for cannot be read back from it;
// the pointer has to move first, and then the view goes with it.
TEST(pieces_a_press_on_the_thumb_moves_nothing) {
    for (int lines = 0; lines <= 3000; lines += 1500) {
        fixed_editor();
        doc_len = 0;
        repeat("short\n", (size_t)lines);
        size_t long_start = doc_len;
        repeat("words of a long line ", 900);
        repeat("\nshort", (size_t)lines / 5);
        ASSERT_TRUE(doc_len > long_start + 18000);
        open_editor(220.0f, 150.0f);
        WLX_Input_State in = rest();
        (void)frame(&in);
        for (int k = 1; k < 8; k++) {
            request = (WLX_Editor_Request){ .reveal = WLX_EDITOR_REVEAL_CENTER,
                .offset = long_start + (size_t)k * 2300 };
            in = rest();
            (void)frame(&in);
            (void)frame(&in);
            ASSERT_TRUE(screen_right());
            float before = position();
            ASSERT_TRUE(thumb.h > 0.0f);
            in.mouse_x = (int)(thumb.x + thumb.w / 2.0f);
            in.mouse_y = (int)(thumb.y + thumb.h / 2.0f);
            in.mouse_clicked = in.mouse_down = true;
            (void)frame(&in);
            ASSERT_TRUE(editor_state()->caret.vbar.active);
            in.mouse_clicked = false;
            for (int held = 0; held < 3; held++) (void)frame(&in);
            ASSERT_EQ_F(before, position(), 0.0f);
            in.mouse_y += 4;
            (void)frame(&in);
            ASSERT_TRUE(screen_right());
            ASSERT_TRUE(position() > before);
            // Back where the press was: the thumb was moved, so the view follows.
            in.mouse_y -= 4;
            (void)frame(&in);
            ASSERT_TRUE(position() < before + 400.0f);
        }
        wlx_context_destroy(&ctx);
    }
}

// A thumb dragged a pixel at a time gets to the track's ends and the view to the
// document's, though its last step there is shorter than half a pixel in some
// heights: once it has moved, every place of it counts.
TEST(pieces_a_slow_thumb_reaches_both_ends) {
    for (int h = 140; h < 180; h++) for (int up = 0; up < 2; up++) {
        fixed_editor();
        doc_len = 0;
        repeat("words of a long line ", 180);
        open_editor(220.0f, (float)h);
        WLX_Input_State in = rest();
        (void)frame(&in);
        request = (WLX_Editor_Request){ .reveal = WLX_EDITOR_REVEAL_CENTER, .offset = doc_len / 2 };
        (void)frame(&in);
        (void)frame(&in);
        in.mouse_x = (int)(thumb.x + thumb.w / 2.0f);
        in.mouse_y = (int)(thumb.y + thumb.h / 2.0f);
        in.mouse_clicked = in.mouse_down = true;
        (void)frame(&in);
        in.mouse_clicked = false;
        for (int step = 0; step < 30; step++) {
            in.mouse_y += up ? -1 : 1;
            (void)frame(&in);
        }
        ASSERT_TRUE(screen_right());
        if (up) ASSERT_EQ_F(0.0f, position(), 0.0f);
        else ASSERT_TRUE(whole_last + 1 == row_count);
        wlx_context_destroy(&ctx);
    }
}

SUITE(wrap_pieces) {
    RUN_TEST(pieces_start_after_a_space_near_their_distance);
    RUN_TEST(pieces_without_a_space_start_at_their_distance);
    RUN_TEST(pieces_runs_of_spaces_and_tabs);
    RUN_TEST(pieces_never_start_at_a_line_break);
    RUN_TEST(pieces_keep_characters_whole);
    RUN_TEST(pieces_a_character_longer_than_several);
    RUN_TEST(pieces_random_text_follows_the_rule);
    RUN_TEST(pieces_random_use_draws_the_right_rows);
    RUN_TEST(pieces_an_edit_leaves_no_stored_row_behind);
    RUN_TEST(pieces_an_edit_measures_nothing_before_it);
    RUN_TEST(pieces_an_edit_that_fits_measures_its_text_once);
    RUN_TEST(pieces_the_window_lays_out_no_piece_below_it);
    RUN_TEST(pieces_stored_rows_keep_to_their_ceiling);
    RUN_TEST(pieces_paging_through_a_line_stays_bounded);
    RUN_TEST(pieces_leave_the_position_with_the_wrap);
    RUN_TEST(pieces_a_position_past_the_line_is_put_right);
    RUN_TEST(pieces_a_position_past_a_line_among_others);
    RUN_TEST(pieces_the_scrollbar_goes_through_one_long_line);
    RUN_TEST(pieces_a_text_drag_reaches_both_ends);
    RUN_TEST(pieces_a_press_on_the_thumb_moves_nothing);
    RUN_TEST(pieces_a_slow_thumb_reaches_both_ends);
}

int main(void) {
    RUN_SUITE(wrap_pieces);
    return test_summary();
}
