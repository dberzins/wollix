// test_text_overflow.c - text that does not fit: wlx_draw_text_in, and the
// widgets' .text_overflow.
// Included from test_main.c (single TU build).
//
// The ellipsis makes one line and ends it with WLX_TEXT_ELLIPSIS where it is cut:
// never on a text that fits, a box sized to its text included, never through an
// accented letter, and at no higher cost for a longer text.

// Widths that fall between whole units, so a box sized to its text comes out of
// rounded sums; a combining mark adds none. A gap lies between two characters, as in
// Raylib's own font, and none behind the last. Lines are measured as Raylib does it
// too, the widest of them wide and all of them high.
static size_t to_measured;   // bytes handed to the backend for measuring

static float to_unit_w(unsigned char c, int font_size) {
    if (c >= 0x80) return 0.0f;   // U+0301, the one non-ASCII character here
    return (float)font_size * (0.31f + 0.07f * (float)(c % 5));
}

static float to_gap(int font_size) { return 0.1f * (float)font_size; }

static void to_measure(const char *text, size_t len, WLX_Text_Style style, float *w, float *h, void *user) {
    (void)user;
    to_measured += len;
    float line = 0.0f, widest = 0.0f, lines = 1.0f;
    for (size_t i = 0; i < len; i++) {
        if (text[i] == '\n') { lines += 1.0f; line = 0.0f; continue; }
        if (text[i] == '\r') continue;
        if (line > 0.0f && (unsigned char)text[i] < 0x80) line += to_gap(style.font_size) + (float)style.spacing;
        line += to_unit_w((unsigned char)text[i], style.font_size);
        if (line > widest) widest = line;
    }
    *w = widest;
    *h = len > 0 ? lines * (float)style.font_size : 0.0f;   // Raylib: an empty text is 0 high
}

static void to_ctx_init(WLX_Context *ctx, float w, float h) {
    rec_ctx_init(ctx, w, h);
    ctx->backend.measure_text = to_measure;
    ctx->backend.measure_text_advances = NULL;
}

static float to_width(const char *text, int font_size) {
    float w = 0.0f, h = 0.0f;
    to_measure(text, strlen(text), (WLX_Text_Style){ .font_size = font_size }, &w, &h, NULL);
    return w;
}

// The texts of a frame, one after the other, and where they lie.
typedef struct {
    char  text[512];
    int   draws, rows;
    float left, right, top;
} TO_Seen;

static TO_Seen to_seen(void) {
    TO_Seen s = { .draws = 0 };
    size_t n = 0;
    for (size_t i = 0; i < rec_len; i++) {
        const Rec_Call *c = &rec_log[i];
        if (c->type != WLX_CMD_TEXT) continue;
        for (size_t k = 0; c->text[k] != '\0' && n < sizeof s.text - 1; k++) s.text[n++] = c->text[k];
        float right = c->rect.x + to_width(c->text, c->style.font_size);
        if (s.draws == 0) { s.left = c->rect.x; s.right = right; s.top = c->rect.y; }
        if (s.draws == 0 || c->rect.y != s.top) s.rows++;
        if (c->rect.x < s.left) s.left = c->rect.x;
        if (right > s.right) s.right = right;
        s.draws++;
    }
    s.text[n] = '\0';
    return s;
}

static int to_marks(void) {
    int marks = 0;
    for (size_t i = 0; i < rec_len; i++)
        marks += rec_log[i].type == WLX_CMD_TEXT && strcmp(rec_log[i].text, WLX_TEXT_ELLIPSIS) == 0;
    return marks;
}

static bool to_ends_with(const char *s, const char *end) {
    size_t n = strlen(s), m = strlen(end);
    return n >= m && strcmp(s + n - m, end) == 0;
}

// ============================================================================
// wlx_draw_text_in
// ============================================================================

static TO_Seen to_draw_in(WLX_Context *ctx, WLX_Rect r, const char *text, WLX_Align align, WLX_Text_Overflow overflow) {
    rec_frame_begin(ctx, 0, 0, false, false);
    wlx_draw_text_in(ctx, r, text, (WLX_Text_Style){ .font_size = 10, .color = WLX_WHITE }, align, overflow);
    rec_frame_end(ctx);
    return to_seen();
}

TEST(text_in_marks_what_it_cuts_and_aligns_both_as_one) {
    WLX_Context ctx;
    to_ctx_init(&ctx, 400, 100);
    const char *text = "a long file name";
    float whole = to_width(text, 10), mark = to_width(WLX_TEXT_ELLIPSIS, 10);
    static const WLX_Align aligns[] = { WLX_LEFT, WLX_CENTER, WLX_RIGHT };
    int marked = 0;
    for (float w = 0.5f; w < whole + 20.0f; w += 0.5f) for (int a = 0; a < 3; a++) {
        WLX_Rect r = { 20.0f, 10.0f, w, 30.0f };
        TO_Seen cut = to_draw_in(&ctx, r, text, aligns[a], WLX_TEXT_OVERFLOW_CUT);
        TO_Seen got = to_draw_in(&ctx, r, text, aligns[a], WLX_TEXT_OVERFLOW_ELLIPSIS);
        if (w >= whole || w < mark) {
            // It fits, or the mark itself does not: as without the option.
            ASSERT_TRUE(strcmp(cut.text, got.text) == 0);
            ASSERT_EQ_INT(cut.draws, got.draws);
            ASSERT_EQ_F(cut.left, got.left, 0.0f);
            if (w >= whole) ASSERT_TRUE(strcmp(got.text, text) == 0);
            continue;
        }
        marked++;
        ASSERT_TRUE(to_ends_with(got.text, WLX_TEXT_ELLIPSIS));
        size_t head = strlen(got.text) - strlen(WLX_TEXT_ELLIPSIS);
        ASSERT_TRUE(strncmp(got.text, text, head) == 0);
        ASSERT_TRUE(got.left >= r.x - 0.02f && got.right <= r.x + r.w + 0.02f);
        // As much of the text as fits beside the mark.
        ASSERT_TRUE(got.right - got.left + to_unit_w((unsigned char)text[head], 10) + to_gap(10) > w);
        // Together as wide as if they were one text: a gap lies between them.
        ASSERT_EQ_F(to_width(got.text, 10), got.right - got.left, 0.001f);
        ASSERT_EQ_INT(1, got.rows);
        if (a == 0) ASSERT_EQ_F(r.x, got.left, 0.001f);
        if (a == 1) ASSERT_EQ_F(r.x + w / 2.0f, (got.left + got.right) / 2.0f, 0.001f);
        if (a == 2) ASSERT_EQ_F(r.x + w, got.right, 0.001f);
        ASSERT_EQ_INT(0, (long)rec_count(WLX_CMD_SCISSOR_BEGIN));
    }
    ASSERT_TRUE(marked > 200);
    wlx_context_destroy(&ctx);
}

// Placed as a label places it, up and down included, and drawn the same.
TEST(text_in_is_placed_like_a_label) {
    WLX_Context ctx;
    to_ctx_init(&ctx, 90, 40);
    for (WLX_Align align = WLX_ALIGN_NONE; align <= WLX_BOTTOM_RIGHT; align++) for (int cut = 0; cut < 2; cut++) {
        const char *text = cut ? "a name longer than its label" : "short";
        rec_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        wlx_label(&ctx, text, .font_size = 10, .content_align = align, .wrap = false,
            .text_overflow = WLX_TEXT_OVERFLOW_ELLIPSIS);
        rec_frame_end(&ctx);
        TO_Seen label = to_seen();
        TO_Seen in = to_draw_in(&ctx, (WLX_Rect){ 0, 0, 90, 40 }, text, align, WLX_TEXT_OVERFLOW_ELLIPSIS);
        ASSERT_TRUE(strcmp(label.text, in.text) == 0);
        ASSERT_EQ_F(label.left, in.left, 0.001f);
        ASSERT_EQ_F(label.top, in.top, 0.001f);
    }
    wlx_context_destroy(&ctx);
}

// Letters set apart with .spacing: the mark keeps the same distance.
TEST(text_in_keeps_the_spacing_before_the_mark) {
    WLX_Context ctx;
    to_ctx_init(&ctx, 400, 100);
    for (int spacing = 0; spacing <= 6; spacing += 3) {
        rec_frame_begin(&ctx, 0, 0, false, false);
        wlx_draw_text_in(&ctx, (WLX_Rect){ 0, 0, 60, 30 }, "a long file name",
            (WLX_Text_Style){ .font_size = 10, .color = WLX_WHITE, .spacing = spacing }, WLX_LEFT, WLX_TEXT_OVERFLOW_ELLIPSIS);
        rec_frame_end(&ctx);
        ASSERT_EQ_INT(1, to_marks());
        const Rec_Call *text = rec_nth(WLX_CMD_TEXT, 0), *mark = rec_nth(WLX_CMD_TEXT, 1);
        float w = 0.0f, h = 0.0f;
        to_measure(text->text, strlen(text->text), text->style, &w, &h, NULL);
        ASSERT_EQ_F(text->rect.x + w + to_gap(10) + (float)spacing, mark->rect.x, 0.001f);
    }
    wlx_context_destroy(&ctx);
}

TEST(text_in_keeps_accented_letters_whole) {
    WLX_Context ctx;
    to_ctx_init(&ctx, 400, 100);
    const char *text = "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81";
    for (float w = 1.0f; w < 40.0f; w += 0.5f) {
        TO_Seen s = to_draw_in(&ctx, (WLX_Rect){ 0, 0, w, 20 }, text, WLX_LEFT, WLX_TEXT_OVERFLOW_ELLIPSIS);
        size_t n = strlen(s.text);
        if (to_ends_with(s.text, WLX_TEXT_ELLIPSIS)) n -= strlen(WLX_TEXT_ELLIPSIS);
        ASSERT_EQ_INT(0, (long)(n % 3));
    }
    wlx_context_destroy(&ctx);
}

// A line break ends the text. More after it: the mark, if asked for. One at the
// very end hides nothing.
TEST(text_in_ends_at_a_line_break) {
    WLX_Context ctx;
    to_ctx_init(&ctx, 400, 100);
    static const struct { const char *text, *marked, *cut; } t[] = {
        { "one\ntwo", "one" WLX_TEXT_ELLIPSIS, "one" }, { "one\r\ntwo", "one" WLX_TEXT_ELLIPSIS, "one" }, { "one\rtwo", "one" WLX_TEXT_ELLIPSIS, "one" },
        { "one\n", "one", "one" }, { "one\r\n", "one", "one" }, { "one\n\n", "one" WLX_TEXT_ELLIPSIS, "one" },
        { "\ntwo", WLX_TEXT_ELLIPSIS, "" }, { "", "", "" },
    };
    WLX_Rect r = { 0, 0, 200, 20 };
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
        ASSERT_TRUE(strcmp(t[i].marked, to_draw_in(&ctx, r, t[i].text, WLX_CENTER, WLX_TEXT_OVERFLOW_ELLIPSIS).text) == 0);
        ASSERT_TRUE(strcmp(t[i].cut, to_draw_in(&ctx, r, t[i].text, WLX_CENTER, WLX_TEXT_OVERFLOW_CUT).text) == 0);
    }
    // Nothing to draw, and nowhere to draw it.
    ASSERT_EQ_INT(0, to_draw_in(&ctx, r, NULL, WLX_LEFT, WLX_TEXT_OVERFLOW_ELLIPSIS).draws);
    for (int o = 0; o < 2; o++) for (int side = -5; side <= 0; side += 5) {
        ASSERT_EQ_INT(0, to_draw_in(&ctx, (WLX_Rect){ 0, 0, (float)side, 20 }, "one", WLX_LEFT, (WLX_Text_Overflow)o).draws);
        ASSERT_EQ_INT(0, to_draw_in(&ctx, (WLX_Rect){ 0, 0, 200, (float)side }, "one", WLX_LEFT, (WLX_Text_Overflow)o).draws);
    }
    wlx_context_destroy(&ctx);
}

// ============================================================================
// The widgets
// ============================================================================

// The option, passed on by whatever draws the widget. Every option struct that
// embeds the field group has a row (to_every_widget_with_the_option).
typedef struct {
    const char       *name;   // the row's name in option_structs.h
    const char       *text;
    WLX_Text_Overflow overflow;
    float             width;  // of the popups' lists
    bool              image;
    WLX_Image_Placement placement;
    float             gap;    // of the content slot case, and its display scale (0: 1)
    float             scale;
} TO_Case;

static bool to_menu_open, to_sub_open;
static int  to_picked;
static bool to_flag;

static void to_widget(WLX_Context *ctx, const TO_Case *c) {
    const WLX_Text_Overflow o = c->overflow;
    const char *n = c->name;
    WLX_Texture tex = c->image ? rec_texture(16, 16) : (WLX_Texture){ 0 };
    if (strcmp(n, "label") == 0)
        wlx_label(ctx, c->text, .font_size = 10, .text_overflow = o, .texture = tex, .image_placement = c->placement);
    if (strcmp(n, "button") == 0)
        wlx_button(ctx, c->text, .font_size = 10, .text_overflow = o, .texture = tex, .image_placement = c->placement);
    if (strcmp(n, "checkbox") == 0) wlx_checkbox(ctx, c->text, &to_flag, .font_size = 10, .text_overflow = o);
    if (strcmp(n, "toggle") == 0) wlx_toggle(ctx, c->text, &to_flag, .font_size = 10, .text_overflow = o);
    if (strcmp(n, "radio") == 0) wlx_radio(ctx, c->text, &to_picked, 1, .font_size = 10, .text_overflow = o);
    if (strcmp(n, "dropdown") == 0) {
        const char *options[2] = { c->text, c->text };
        wlx_dropdown(ctx, c->text, &to_picked, options, 2, .font_size = 10, .text_overflow = o);
    }
    if (strcmp(n, "stepper") == 0) {
        const char *options[1] = { c->text };
        int index = 0;
        wlx_stepper(ctx, c->text, &index, options, 1, .font_size = 10, .text_overflow = o);
    }
    if (strcmp(n, "stepper_int") == 0) {
        int value = 0;
        wlx_stepper_int(ctx, c->text, &value, .max_value = 5, .font_size = 10, .text_overflow = o);
    }
    if (strcmp(n, "menu") == 0) {
        if (wlx_menu_begin(ctx, &to_menu_open, 0, 0, .font_size = 10, .width = c->width, .text_overflow = o)) {
            wlx_menu_item(ctx, c->text, .keep_open = true);
            // Its option left alone: the menu's.
            if (wlx_submenu_begin(ctx, &to_sub_open, .width = c->width)) {
                wlx_menu_item(ctx, c->text);
                wlx_menu_end(ctx);
            }
            wlx_menu_end(ctx);
        }
    }
    if (strcmp(n, "menu_button") == 0) {
        if (wlx_menu_button_begin(ctx, c->text, &to_menu_open, .font_size = 10, .list_width = c->width, .text_overflow = o)) {
            wlx_menu_item(ctx, c->text);
            wlx_menu_end(ctx);
        }
    }
}

#include "option_structs.h"

static const struct { const char *name; int texts; } to_widgets[] = {
    { "label", 1 }, { "button", 1 }, { "checkbox", 1 }, { "toggle", 1 }, { "radio", 1 },
    { "dropdown", 3 },      // the face and two rows
    { "stepper", 2 },       // the label and the value
    { "stepper_int", 1 },   // the label; the number fits
    { "menu", 2 },          // an item and the submenu's
    { "menu_button", 2 },   // the face and an item
};
#define TO_WIDGETS (int)(sizeof to_widgets / sizeof to_widgets[0])

// What a widget of one line shows of a text: a stepper has its value beside it.
static const char *to_shown(const char *name, const char *text) {
    static char shown[256];
    const char *value = strcmp(name, "stepper") == 0 ? text : strcmp(name, "stepper_int") == 0 ? "0" : "";
    snprintf(shown, sizeof shown, "%s%s", text, value);
    return shown;
}

static float to_scale;
static float to_get_scale(void *user) { (void)user; return to_scale; }

// The last of some frames of one widget in a root of w x h, a popup open.
static TO_Seen to_frames(const TO_Case *c, float w, float h, bool content_slot) {
    WLX_Context ctx;
    to_ctx_init(&ctx, w, h);
    to_scale = c->scale > 0.0f ? c->scale : 1.0f;
    ctx.backend.get_content_scale = to_get_scale;
    to_menu_open = to_sub_open = false;
    to_picked = -1;
    // A click on the face opens a dropdown; the menus are open from the start.
    for (int frame = 0; frame < 6; frame++) {
        bool on_face = frame <= 2 && strcmp(c->name, "dropdown") == 0 && !content_slot;
        bool press = on_face && frame == 1;
        if (frame == 1 && !content_slot) to_menu_open = strcmp(c->name, "dropdown") != 0;
        if (frame == 2 && !content_slot) to_sub_open = true;
        rec_frame_begin(&ctx, on_face ? 2 : 390, on_face ? 2 : 290, press, press);
        if (content_slot) {
            // A fractional start, so that the box's edges are rounded sums, and a
            // second box behind the first, a gap away.
            wlx_layout_begin_s(&ctx, WLX_HORZ, WLX_SIZES(WLX_SLOT_PX(33.3f), WLX_SLOT_CONTENT, WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1)),
                .gap = c->gap);
            wlx_slot_rect(&ctx);
            to_widget(&ctx, c);
            wlx_progress(&ctx, 0.5f);
            wlx_slot_rect(&ctx);
        } else {
            wlx_layout_begin_s(&ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(c->image ? 60 : 20), WLX_SLOT_FLEX(1)));
            to_widget(&ctx, c);
        }
        rec_frame_end(&ctx);
    }
    TO_Seen s = to_seen();
    wlx_context_destroy(&ctx);
    return s;
}

TEST(text_overflow_reaches_every_text_of_every_widget_with_it) {
    // The rows of option_structs.h that embed the group, and no others.
#define G(group) " " #group
#define X(name, type, groups) { #name, "" groups },
    static const char *const rows[][2] = { OPTION_STRUCTS(X) };
#undef X
#undef G
    int with_option = 0;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        if (strstr(rows[i][1], " TEXT_OVERFLOW") == NULL) continue;
        with_option++;
        bool known = false;
        for (int k = 0; k < TO_WIDGETS; k++) known |= strcmp(rows[i][0], to_widgets[k].name) == 0;
        if (!known) printf("    %s has .text_overflow and no case here\n", rows[i][0]);
        ASSERT_TRUE(known);
    }
    ASSERT_EQ_INT(TO_WIDGETS, with_option);

    for (int k = 0; k < TO_WIDGETS; k++) {
        TO_Case c = { .name = to_widgets[k].name, .text = "a text that is much too long for it",
                      .overflow = WLX_TEXT_OVERFLOW_ELLIPSIS, .width = 80 };
        float w = strncmp(c.name, "stepper", 7) == 0 ? 160 : 80;   // a stepper has two arrows as well
        TO_Seen s = to_frames(&c, w, 300, false);
        if (to_marks() != to_widgets[k].texts) printf("    %s: \"%s\"\n", c.name, s.text);
        ASSERT_EQ_INT(to_widgets[k].texts, to_marks());
        c.overflow = WLX_TEXT_OVERFLOW_CUT;
        (void)to_frames(&c, w, 300, false);
        ASSERT_EQ_INT(0, to_marks());
    }
}

// .wrap, on by default for some widgets and on here for all, does not make a
// second line of a text with the ellipsis.
TEST(text_overflow_ellipsis_is_one_line_whatever_wrap_says) {
    WLX_Context ctx;
    to_ctx_init(&ctx, 80, 250);
    const char *text = "words that would wrap into some rows";
    for (int overflow = 0; overflow < 2; overflow++) for (int k = 0; k < 5; k++) {
        WLX_Text_Overflow o = overflow ? WLX_TEXT_OVERFLOW_ELLIPSIS : WLX_TEXT_OVERFLOW_CUT;
        rec_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        if (k == 0) wlx_label(&ctx, text, .font_size = 10, .wrap = true, .text_overflow = o);
        if (k == 1) wlx_button(&ctx, text, .font_size = 10, .wrap = true, .text_overflow = o);
        if (k == 2) wlx_checkbox(&ctx, text, &to_flag, .font_size = 10, .wrap = true, .text_overflow = o);
        if (k == 3) wlx_toggle(&ctx, text, &to_flag, .font_size = 10, .wrap = true, .text_overflow = o);
        if (k == 4) wlx_radio(&ctx, text, &to_picked, 1, .font_size = 10, .wrap = true, .text_overflow = o);
        rec_frame_end(&ctx);
        TO_Seen s = to_seen();
        if (overflow) ASSERT_EQ_INT(1, s.rows);
        else ASSERT_TRUE(s.rows > 1);
    }
    wlx_context_destroy(&ctx);
}

// An image on any side of the text: the mark lies in the text's part.
TEST(text_overflow_beside_an_image) {
    for (int k = 0; k < 2; k++) for (WLX_Image_Placement p = WLX_IMAGE_PLACEMENT_LEFT; p <= WLX_IMAGE_PLACEMENT_BOTTOM; p++) {
        TO_Case c = { .name = to_widgets[k].name, .text = "a text that is much too long for it",
                      .overflow = WLX_TEXT_OVERFLOW_ELLIPSIS, .image = true, .placement = p };
        TO_Seen s = to_frames(&c, 80, 300, false);
        WLX_Rect image = rec_last(WLX_CMD_TEXTURE)->rect;
        ASSERT_EQ_INT(1, to_marks());
        ASSERT_TRUE(s.left >= -0.02f && s.right <= 80.02f);
        if (p == WLX_IMAGE_PLACEMENT_LEFT)  ASSERT_TRUE(s.left >= image.x + image.w);
        if (p == WLX_IMAGE_PLACEMENT_RIGHT) ASSERT_TRUE(s.right <= image.x);
        // An empty first line: the mark alone.
        c.text = "\nthe second line";
        s = to_frames(&c, 80, 300, false);
        ASSERT_TRUE(strcmp(s.text, WLX_TEXT_ELLIPSIS) == 0);
    }
}

// A box sized to its text holds it, whatever the rounding: no mark and no lost
// letter. With a line break in the text the box holds the first line and the mark.
TEST(text_overflow_leaves_a_text_in_a_content_slot_alone) {
    int bad = 0;
    for (int k = 0; k < TO_WIDGETS; k++) {
        if (strcmp(to_widgets[k].name, "menu") == 0) continue;   // takes no slot
        for (int image = 0; image < (k < 2 ? 2 : 1); image++) for (int len = 1; len <= 40; len++) {
            char text[64], broken[64], want[64];
            for (int i = 0; i < len; i++) text[i] = (char)('a' + (i * 7 + len) % 26);
            text[len] = '\0';
            snprintf(broken, sizeof broken, "%s\nb", text);
            snprintf(want, sizeof want, "%s%s", text, WLX_TEXT_ELLIPSIS);
            TO_Case c = { .name = to_widgets[k].name, .text = text, .overflow = WLX_TEXT_OVERFLOW_ELLIPSIS, .image = image != 0 };
            TO_Seen s = to_frames(&c, 900, 30, true);
            if (strcmp(s.text, to_shown(c.name, text)) != 0) { bad++; printf("    %s: \"%s\" for \"%s\"\n", c.name, s.text, text); }
            c.text = broken;
            s = to_frames(&c, 900, 30, true);
            if (strcmp(s.text, to_shown(c.name, want)) != 0) { bad++; printf("    %s: \"%s\" for \"%s\"\n", c.name, s.text, want); }
        }
    }
    ASSERT_EQ_INT(0, bad);
}

// The same with a gap beside the box and at fractional display scales, where the
// gap is no whole number of device pixels; with the mark and without. A text that
// lies in its box needs no clip either.
TEST(text_overflow_leaves_a_text_in_a_content_slot_alone_at_any_scale) {
    static const float scales[] = { 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
    int bad = 0, clipped = 0;
    for (int k = 0; k < TO_WIDGETS; k++) {
        if (strcmp(to_widgets[k].name, "menu") == 0) continue;   // takes no slot
        for (int s = 0; s < 5; s++) for (int gap = 0; gap <= 3; gap++) for (int len = 1; len <= 24; len++) for (int o = 0; o < 2; o++) {
            char text[64];
            for (int i = 0; i < len; i++) text[i] = (char)('a' + (i * 7 + len) % 26);
            text[len] = '\0';
            TO_Case c = { .name = to_widgets[k].name, .text = text, .gap = (float)gap, .scale = scales[s],
                          .overflow = o ? WLX_TEXT_OVERFLOW_ELLIPSIS : WLX_TEXT_OVERFLOW_CUT };
            TO_Seen seen = to_frames(&c, 900, 30, true);
            if (strcmp(seen.text, to_shown(c.name, text)) != 0 || seen.rows != 1) {
                if (bad++ < 5) printf("    %s at %g, gap %d: \"%s\" on %d rows for \"%s\"\n",
                    c.name, (double)scales[s], gap, seen.text, seen.rows, text);
            }
            if (k < 2) clipped += (int)rec_count(WLX_CMD_SCISSOR_BEGIN);
        }
    }
    ASSERT_EQ_INT(0, bad);
    ASSERT_EQ_INT(0, clipped);
}

// The room for rounding is not room to stand in: a text ends where its box does.
TEST(text_overflow_leaves_the_alignment_alone) {
    WLX_Context ctx;
    to_ctx_init(&ctx, 90, 40);
    for (int o = 0; o < 2; o++) for (int right = 0; right < 2; right++) {
        rec_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        wlx_label(&ctx, "one two", .font_size = 10, .padding = 0, .content_align = right ? WLX_RIGHT : WLX_CENTER,
            .text_overflow = o ? WLX_TEXT_OVERFLOW_ELLIPSIS : WLX_TEXT_OVERFLOW_CUT);
        rec_frame_end(&ctx);
        TO_Seen s = to_seen();
        ASSERT_EQ_F(right ? 90.0f : 45.0f, right ? s.right : (s.left + s.right) * 0.5f, 0.001f);
    }
    wlx_context_destroy(&ctx);
}

// A cut text costs the same to measure at 600 bytes and at 60 KB: the units are
// measured in small groups, up to the one that no longer fits.
TEST(text_overflow_costs_no_more_for_a_longer_text) {
    WLX_Context ctx;
    to_ctx_init(&ctx, 80, 40);
    static char text[61 * 1024];
    size_t bytes[2][3];
    for (int size = 0; size < 2; size++) {
        size_t len = size ? sizeof text - 1 : 600;
        for (size_t i = 0; i < len; i++) text[i] = (char)('a' + (i * 7) % 26);
        text[len] = '\0';
        for (int k = 0; k < 3; k++) {
            to_measured = 0;
            rec_frame_begin(&ctx, 0, 0, false, false);
            wlx_layout_begin(&ctx, 1, WLX_VERT);
            if (k == 0) wlx_label(&ctx, text, .font_size = 10, .text_overflow = WLX_TEXT_OVERFLOW_ELLIPSIS);
            if (k == 1) wlx_button(&ctx, text, .font_size = 10, .text_overflow = WLX_TEXT_OVERFLOW_ELLIPSIS);
            if (k == 2) wlx_draw_text_in(&ctx, (WLX_Rect){ 0, 0, 80, 40 }, text, (WLX_Text_Style){ .font_size = 10 },
                                         WLX_LEFT, WLX_TEXT_OVERFLOW_ELLIPSIS);
            rec_frame_end(&ctx);
            ASSERT_EQ_INT(1, to_marks());
            bytes[size][k] = to_measured;
        }
    }
    for (int k = 0; k < 3; k++) {
        ASSERT_EQ_INT((long)bytes[0][k], (long)bytes[1][k]);
        ASSERT_TRUE(bytes[1][k] < 1000);
    }
    wlx_context_destroy(&ctx);
}

// A text that starts with a character without a width (U+FEFF, a byte order
// mark), in boxes from none to a few letters: the mark never leaves its box,
// neither alone nor behind that character.
TEST(text_in_mark_stays_in_its_box_behind_a_character_without_width) {
    WLX_Context ctx;
    to_ctx_init(&ctx, 200, 40);
    float mark = to_width(WLX_TEXT_ELLIPSIS, 10);
    int marked = 0;
    for (float w = mark; w < mark + 12.0f; w += 0.25f) {
        TO_Seen s = to_draw_in(&ctx, (WLX_Rect){ 5, 0, w, 20 }, "\xEF\xBB\xBFname of a file", WLX_LEFT, WLX_TEXT_OVERFLOW_ELLIPSIS);
        marked += to_marks();
        ASSERT_TRUE(s.left >= 5.0f - 0.01f && s.right <= 5.0f + w + 0.02f);
    }
    ASSERT_EQ_INT(48, marked);
    wlx_context_destroy(&ctx);
}

// The box ends a line, not a count of characters: a long text in a box that has
// room for it is whole and gets no mark. Past WLX_TEXT_ONE_LINE_MAX_UNITS, wider
// than any screen, the count does, so a huge text in a box as huge stays cheap.
TEST(text_in_a_long_line_that_fits_is_whole) {
    WLX_Context ctx;
    to_ctx_init(&ctx, 200, 40);
    static char text[200 * 1024];
    static const struct { size_t len, drawn; } t[] = {
        { 512, 512 }, { 513, 513 }, { 3000, 3000 }, { WLX_TEXT_ONE_LINE_MAX_UNITS, WLX_TEXT_ONE_LINE_MAX_UNITS },
        { WLX_TEXT_ONE_LINE_MAX_UNITS + 1, WLX_TEXT_ONE_LINE_MAX_UNITS }, { sizeof text - 1, WLX_TEXT_ONE_LINE_MAX_UNITS },
    };
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
        memset(text, 'n', t[i].len);
        text[t[i].len] = '\0';
        for (int mark = 0; mark < 2; mark++) {
            WLX_Text_Overflow overflow = mark ? WLX_TEXT_OVERFLOW_ELLIPSIS : WLX_TEXT_OVERFLOW_CUT;
            to_measured = 0;
            (void)to_draw_in(&ctx, (WLX_Rect){ 0, 0, 1e7f, 20 }, text, WLX_LEFT, overflow);
            size_t measured = to_measured;
            size_t drawn = 0;
            for (size_t k = 0; k < rec_len; k++)
                if (rec_log[k].type == WLX_CMD_TEXT && strcmp(rec_log[k].text, WLX_TEXT_ELLIPSIS) != 0) drawn += rec_log[k].text_len;
            ASSERT_EQ_INT((long)t[i].drawn, (long)drawn);
            ASSERT_EQ_INT(mark && t[i].len > t[i].drawn, to_marks());
            ASSERT_TRUE(measured < 200 * 1024);
        }
    }
    wlx_context_destroy(&ctx);
}

// The example in the docs: the size whole at the right end, the name before it.
#include "fixtures/example_draw_text_in.h"

TEST(text_in_example_of_the_docs) {
    const char *name = "holiday pictures from the coast.tar", *size = "12 MB";
    for (float w = 20.0f; w <= 400.0f; w += 10.0f) {
        WLX_Context ctx;
        to_ctx_init(&ctx, w, 100);
        rec_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        file_row(&ctx, name, size);
        rec_frame_end(&ctx);
        float size_x = w - to_width(size, 16), room = size_x - 12.0f;
        TO_Seen s = to_seen();
        const Rec_Call *last = rec_last(WLX_CMD_TEXT);
        if (size_x >= 0.0f) {
            ASSERT_TRUE(strcmp(last->text, size) == 0);
            ASSERT_EQ_F(size_x, last->rect.x, 0.001f);
        }
        ASSERT_EQ_INT(room >= to_width(WLX_TEXT_ELLIPSIS, 16) && room < to_width(name, 16), to_marks());
        if (room <= 0.0f) ASSERT_TRUE(s.draws <= 1);
        wlx_context_destroy(&ctx);
    }
}

SUITE(text_overflow) {
    RUN_TEST(text_in_example_of_the_docs);
    RUN_TEST(text_in_marks_what_it_cuts_and_aligns_both_as_one);
    RUN_TEST(text_in_is_placed_like_a_label);
    RUN_TEST(text_in_keeps_the_spacing_before_the_mark);
    RUN_TEST(text_in_keeps_accented_letters_whole);
    RUN_TEST(text_in_ends_at_a_line_break);
    RUN_TEST(text_overflow_reaches_every_text_of_every_widget_with_it);
    RUN_TEST(text_overflow_ellipsis_is_one_line_whatever_wrap_says);
    RUN_TEST(text_overflow_beside_an_image);
    RUN_TEST(text_overflow_leaves_a_text_in_a_content_slot_alone);
    RUN_TEST(text_overflow_leaves_a_text_in_a_content_slot_alone_at_any_scale);
    RUN_TEST(text_overflow_leaves_the_alignment_alone);
    RUN_TEST(text_overflow_costs_no_more_for_a_longer_text);
    RUN_TEST(text_in_mark_stays_in_its_box_behind_a_character_without_width);
    RUN_TEST(text_in_a_long_line_that_fits_is_whole);
}
