// test_home_end_rows.c - one caret rule at a soft-wrap break for the
// wrapped textarea and editor: the break belongs to the row it starts.
// HOME/END stay on the caret's visual row (the editor's too, Command+HOME/END
// keeping the document ends), DOWN from column 0 crosses breaks, and a
// click at a row's start or past its end stays on that row.
// The caret's row and x come from the composition anchor the focused field
// pushes every frame (wlx_text_input_area), so blinking does not matter.
// Included from test_main.c (single TU build).

typedef enum { HE_TEXTAREA, HE_EDITOR } HE_Kind;

// One wrapping long line: in a 220 px field at the theme font it wraps into
// more than three rows, so the second row is a middle row of its hard line.
static const char *const he_text =
    "alpha bravo charlie delta echo foxtrot golf hotel india juliet kilo lima mike";

static char   he_buf[256];
static size_t he_len;

// One frame of the field, from one source line per kind across frames;
// `key` (WLX_KEY_COUNT for none) is pressed with the modifiers `mods`.
static void he_frame_mod(WLX_Context *ctx, HE_Kind k, int mx, int my, bool press,
                         WLX_Key_Code key, uint32_t mods) {
    bool keys[WLX_KEY_COUNT] = {0};
    if (key != WLX_KEY_COUNT) keys[key] = true;
    test_frame_begin_full(ctx, mx, my, press, press, press, 0.0f, NULL, keys, NULL, mods, NULL);
    wlx_layout_begin(ctx, 1, WLX_VERT);
    if (k == HE_TEXTAREA) (void)wlx_textarea(ctx, NULL, he_buf, sizeof he_buf);
    else                  (void)wlx_editor(ctx, "he", he_buf, sizeof he_buf, &he_len, .wrap = true);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

static void he_frame(WLX_Context *ctx, HE_Kind k, int mx, int my, bool press, WLX_Key_Code key) {
    he_frame_mod(ctx, k, mx, my, press, key, 0);
}

// Focuses the field with a click near its top-left text, then moves the
// caret down one visual row; returns the anchor there.
static WLX_Text_Input_Area he_on_second_row(WLX_Context *ctx, HE_Kind k) {
    snprintf(he_buf, sizeof he_buf, "%s", he_text);
    he_len = strlen(he_buf);
    test_ctx_init(ctx, 220, 200);
    he_frame(ctx, k, 30, 12, true, WLX_KEY_COUNT);
    he_frame(ctx, k, 30, 12, false, WLX_KEY_COUNT);
    he_frame(ctx, k, 30, 12, false, WLX_KEY_DOWN);
    return wlx_text_input_area(ctx);
}

// HOME/END from a middle row: END at the row's end, HOME at its start, both
// drawn on that row.
static void he_check(HE_Kind k) {
    WLX_Context ctx;
    WLX_Text_Input_Area a = he_on_second_row(&ctx, k);
    ASSERT_TRUE(a.active);
    he_frame(&ctx, k, 30, 12, false, WLX_KEY_END);
    WLX_Text_Input_Area e = wlx_text_input_area(&ctx);
    he_frame(&ctx, k, 30, 12, false, WLX_KEY_HOME);
    WLX_Text_Input_Area h = wlx_text_input_area(&ctx);
    if (e.line.y != a.line.y || h.line.y != a.line.y)
        printf("    %s rows: start %.1f, END %.1f, HOME %.1f\n",
               k == HE_TEXTAREA ? "textarea" : "editor", a.line.y, e.line.y, h.line.y);
    ASSERT_EQ_F(a.line.y, e.line.y, 0.01f);   // END stays on the row
    ASSERT_TRUE(e.cursor > a.cursor);         // ... at its end
    ASSERT_EQ_F(a.line.y, h.line.y, 0.01f);   // HOME stays on the row
    ASSERT_TRUE(h.cursor < e.cursor);
    ASSERT_EQ_F(0.0f, h.cursor, 0.5f);        // ... at its start
    wlx_context_destroy(&ctx);
}

TEST(textarea_home_end_stay_on_the_visual_row) { he_check(HE_TEXTAREA); }
TEST(editor_home_end_stay_on_the_visual_row)   { he_check(HE_EDITOR); }

// The command modifier keeps its document meaning in a wrapped editor:
// Command+END leaves the row for the end of the text, on a later row.
TEST(editor_command_end_goes_to_the_document_end) {
    WLX_Context ctx;
    WLX_Text_Input_Area a = he_on_second_row(&ctx, HE_EDITOR);
    he_frame_mod(&ctx, HE_EDITOR, 30, 12, false, WLX_KEY_END, test_command_mod());
    WLX_Text_Input_Area e = wlx_text_input_area(&ctx);
    ASSERT_TRUE(e.line.y > a.line.y);
    wlx_context_destroy(&ctx);
}

// From column 0 of row 0, DOWN crosses a soft break each time (the textarea
// stayed at the end of row 0, the break drawn on the row it ends).
TEST(wrapped_down_from_column_0_crosses_breaks) {
    for (int k = 0; k < 2; k++) {
        WLX_Context ctx;
        (void)he_on_second_row(&ctx, (HE_Kind)k);
        he_frame(&ctx, (HE_Kind)k, 30, 12, false, WLX_KEY_UP);
        he_frame(&ctx, (HE_Kind)k, 30, 12, false, WLX_KEY_HOME);
        WLX_Text_Input_Area r0 = wlx_text_input_area(&ctx);
        he_frame(&ctx, (HE_Kind)k, 30, 12, false, WLX_KEY_DOWN);
        WLX_Text_Input_Area r1 = wlx_text_input_area(&ctx);
        he_frame(&ctx, (HE_Kind)k, 30, 12, false, WLX_KEY_DOWN);
        WLX_Text_Input_Area r2 = wlx_text_input_area(&ctx);
        if (!(r1.line.y > r0.line.y && r2.line.y > r1.line.y))
            printf("    %s rows: %.1f %.1f %.1f\n", k == 0 ? "textarea" : "editor",
                   r0.line.y, r1.line.y, r2.line.y);
        ASSERT_EQ_F(0.0f, r0.cursor, 0.5f);
        ASSERT_TRUE(r1.line.y > r0.line.y);
        ASSERT_TRUE(r2.line.y > r1.line.y);
        ASSERT_EQ_F(0.0f, r1.cursor, 0.5f);
        ASSERT_EQ_F(0.0f, r2.cursor, 0.5f);
        wlx_context_destroy(&ctx);
    }
}

// A click at a row's left edge lands at its start, and a click past its
// last glyph lands at its end: both drawn on the row clicked (the textarea
// drew a row-start click on the row above; the editor drew a past-the-end
// click at the start of the row below).
TEST(wrapped_click_stays_on_the_row_clicked) {
    for (int k = 0; k < 2; k++) {
        WLX_Context ctx;
        WLX_Text_Input_Area a = he_on_second_row(&ctx, (HE_Kind)k);
        int y1 = (int)(a.line.y + a.line.h * 0.5f);           // row 1's middle
        int left = (int)a.line.x + 1;
        int right = (int)(a.line.x + a.line.w) - 2;
        he_frame(&ctx, (HE_Kind)k, left, y1, true, WLX_KEY_COUNT);
        he_frame(&ctx, (HE_Kind)k, left, y1, false, WLX_KEY_COUNT);
        WLX_Text_Input_Area l = wlx_text_input_area(&ctx);
        he_frame(&ctx, (HE_Kind)k, right, y1, true, WLX_KEY_COUNT);
        he_frame(&ctx, (HE_Kind)k, right, y1, false, WLX_KEY_COUNT);
        WLX_Text_Input_Area r = wlx_text_input_area(&ctx);
        if (l.line.y != a.line.y || r.line.y != a.line.y)
            printf("    %s click rows: left %.1f right %.1f (row %.1f)\n",
                   k == 0 ? "textarea" : "editor", l.line.y, r.line.y, a.line.y);
        ASSERT_EQ_F(a.line.y, l.line.y, 0.01f);
        ASSERT_EQ_F(0.0f, l.cursor, 0.5f);
        ASSERT_EQ_F(a.line.y, r.line.y, 0.01f);
        ASSERT_TRUE(r.cursor > l.cursor);
        wlx_context_destroy(&ctx);
    }
}

SUITE(home_end_rows) {
    RUN_TEST(textarea_home_end_stay_on_the_visual_row);
    RUN_TEST(editor_home_end_stay_on_the_visual_row);
    RUN_TEST(editor_command_end_goes_to_the_document_end);
    RUN_TEST(wrapped_down_from_column_0_crosses_breaks);
    RUN_TEST(wrapped_click_stays_on_the_row_clicked);
}
