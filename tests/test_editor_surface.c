// test_editor_surface.c - what an application reads from wlx_editor
// (.out_view: the caret, the selection, the caret's line, the line count
// and the visible lines) and what it asks of it (.request: set the
// selection, bring a range into view).
//
// Geometry model (mock backend): glyph 5 px, line 10 px at font_size 10.
// Fixture: 400x100 context, content_padding 4, border 0 -> text band
// {9,4,..,92}: 9.2 rows, 74 characters a row when wrapped. Documents are
// vr_fill's lines of VR_LINE bytes, so a line's start is its number times
// VR_LINE, and one line is one row in either mode. Reuses ev_state and
// ev_index from fixtures/editor.h. Every frame of a test goes through
// vr_frame, since the editor's state is keyed by its call site.
//
// A line in view is not yet a hit in view: the tests of where a reveal lands
// mark the hit in the document and check the drawn text against the text
// area, in the jump's frame and in the next (vr_jump).

#define VR_LINE 16
#define VR_CAP  320000

static bool     vr_wrap;
static bool     vr_read_only;
static bool     vr_disabled;
static bool     vr_no_options;   // leave the options unset
static float    vr_height;       // the editor's slot
static float    vr_width;        // the editor's own, -1 = the slot's
static uint32_t vr_revision;
static bool     vr_focused;
static char     vr_doc[VR_CAP];
static int      vr_font_size;
static char    *vr_buf;          // vr_doc, unless a test brings its own
static size_t   vr_cap;
static size_t   vr_len;
static WLX_Editor_View vr_view;
static WLX_Editor_Request vr_request;

static void vr_reset(bool wrap) {
    vr_wrap = wrap;
    vr_read_only = vr_disabled = vr_no_options = vr_focused = false;
    vr_height = 100.0f;
    vr_width = -1.0f;
    vr_revision = 0;
    vr_font_size = 10;
    vr_buf = vr_doc;
    vr_cap = sizeof(vr_doc);
    memset(&vr_request, 0, sizeof(vr_request));
    memset(&vr_view, 0xAB, sizeof(vr_view));   // stale bytes: every call must overwrite them
}

// n lines "line NNNN abcde\n"; the document ends in a separator, so it has
// n + 1 lines.
static void vr_fill(size_t n) {
    vr_len = 0;
    for (size_t i = 0; i < n && vr_len + VR_LINE < VR_CAP; i++)
        vr_len += (size_t)snprintf(vr_doc + vr_len, VR_CAP - vr_len, "line %04u abcde\n", (unsigned)i);
}

static bool vr_frame_input(WLX_Context *ctx, const WLX_Input_State *in) {
    test_frame_begin_input(ctx, in);
    wlx_layout_begin(ctx, 2, WLX_VERT, .padding = 0, .gap = 0,
        .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(vr_height), WLX_SLOT_FLEX(1) });
    bool changed = wlx_editor_impl(ctx, NULL, vr_buf, vr_cap, &vr_len,
        wlx_default_editor_opt(.content_padding = 4, .font_size = vr_font_size, .border_width = 0,
            .wrap = vr_wrap, .read_only = vr_read_only, .disabled = vr_disabled,
            .width = vr_width,
            .revision = vr_revision, .out_focused = &vr_focused,
            .out_view = vr_no_options ? NULL : &vr_view,
            .request = vr_no_options ? NULL : &vr_request),
        __FILE__, __LINE__);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return changed;
}

static bool vr_idle(WLX_Context *ctx) {
    WLX_Input_State in = {0};
    return vr_frame_input(ctx, &in);
}

static bool vr_key(WLX_Context *ctx, WLX_Key_Code key, uint32_t mods) {
    WLX_Input_State in = { .mouse_x = 200, .mouse_y = 50, .modifiers = mods };
    in.keys_pressed[key] = true;
    return vr_frame_input(ctx, &in);
}

static bool vr_type(WLX_Context *ctx, const char *text) {
    WLX_Input_State in = { .mouse_x = 200, .mouse_y = 50 };
    snprintf(in.text_input, sizeof(in.text_input), "%s", text);
    return vr_frame_input(ctx, &in);
}

static void vr_mouse(WLX_Context *ctx, int x, int y, bool clicked, bool down) {
    WLX_Input_State in = { .mouse_x = x, .mouse_y = y, .mouse_clicked = clicked, .mouse_down = down };
    (void)vr_frame_input(ctx, &in);
}

// Click the column of the row the view shows at `row`, and let go.
static void vr_click(WLX_Context *ctx, int col, int row) {
    vr_mouse(ctx, 9 + col * 5 + 1, 4 + row * 10 + 5, true, true);
    vr_mouse(ctx, 9 + col * 5 + 1, 4 + row * 10 + 5, false, false);
}

// Press outside the editor: the focus goes.
static void vr_blur(WLX_Context *ctx) {
    vr_mouse(ctx, 900, 900, true, true);
    vr_idle(ctx);
}

static bool vr_request_is_clear(void) {
    WLX_Editor_Request zero;
    memset(&zero, 0, sizeof(zero));
    return memcmp(&zero, &vr_request, sizeof(zero)) == 0;
}

// Ask for a reveal and run the frame that applies it.
static void vr_reveal(WLX_Context *ctx, WLX_Editor_Reveal how, size_t offset) {
    vr_request.reveal = how;
    vr_request.offset = offset;
    vr_idle(ctx);
}

static void vr_ask_select(size_t anchor, size_t cursor) {
    vr_request.select = true;
    vr_request.anchor = anchor;
    vr_request.cursor = cursor;
}

#define VR_ASSERT_SELECTION(a, c) do {                       \
    ASSERT_EQ_INT((long)(a), (long)vr_view.anchor);          \
    ASSERT_EQ_INT((long)(c), (long)vr_view.cursor);          \
} while (0)

#define VR_ASSERT_VISIBLE(first, last) do {                  \
    ASSERT_EQ_INT((first), (long)vr_view.first_visible);     \
    ASSERT_EQ_INT((last), (long)vr_view.last_visible);       \
} while (0)

// Run a case unwrapped, then wrapped, each on a fresh context.
static void vr_both(void (*body)(WLX_Context *ctx)) {
    for (int wrap = 0; wrap < 2; wrap++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 400, 100);
        vr_reset(wrap != 0);
        body(&ctx);
        wlx_context_destroy(&ctx);
        if (_test_current_failed) {
            fprintf(stderr, "    (in the %s editor)\n", wrap ? "wrapped" : "unwrapped");
            return;
        }
    }
}

// ============================================================================
// The caret and the selection
// ============================================================================

static void view_reports_caret_and_selection_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    ASSERT_EQ_INT(0, (long)vr_view.cursor);
    ASSERT_EQ_INT(0, (long)vr_view.anchor);
    ASSERT_EQ_INT(101, (long)vr_view.line_count);

    vr_click(ctx, 5, 3);
    ASSERT_TRUE(vr_focused);
    ASSERT_EQ_INT(3 * VR_LINE + 5, (long)vr_view.cursor);
    ASSERT_EQ_INT(3 * VR_LINE + 5, (long)vr_view.anchor);
    ASSERT_EQ_INT(3, (long)vr_view.line);
    ASSERT_EQ_INT(3 * VR_LINE, (long)vr_view.line_start);

    // The caret is the moving end, on either side of the anchor.
    vr_key(ctx, WLX_KEY_RIGHT, WLX_MOD_SHIFT);
    vr_key(ctx, WLX_KEY_RIGHT, WLX_MOD_SHIFT);
    ASSERT_EQ_INT(3 * VR_LINE + 7, (long)vr_view.cursor);
    ASSERT_EQ_INT(3 * VR_LINE + 5, (long)vr_view.anchor);
    vr_key(ctx, WLX_KEY_UP, WLX_MOD_SHIFT);
    ASSERT_EQ_INT(2 * VR_LINE + 7, (long)vr_view.cursor);
    ASSERT_EQ_INT(3 * VR_LINE + 5, (long)vr_view.anchor);
    ASSERT_EQ_INT(2, (long)vr_view.line);
    ASSERT_EQ_INT(2 * VR_LINE, (long)vr_view.line_start);
}
TEST(editor_view_reports_caret_and_selection) { vr_both(view_reports_caret_and_selection_case); }

// The offsets are the buffer's as the call returns it.
static void view_includes_this_frames_edit_case(WLX_Context *ctx) {
    vr_fill(20);
    vr_idle(ctx);
    vr_click(ctx, 5, 3);
    ASSERT_TRUE(vr_type(ctx, "xyz"));
    ASSERT_EQ_INT(3 * VR_LINE + 8, (long)vr_view.cursor);
    ASSERT_EQ_INT(3, (long)vr_view.line);
    ASSERT_EQ_INT(21, (long)vr_view.line_count);
    ASSERT_TRUE(vr_key(ctx, WLX_KEY_ENTER, 0));
    ASSERT_EQ_INT(3 * VR_LINE + 9, (long)vr_view.cursor);
    ASSERT_EQ_INT(4, (long)vr_view.line);
    ASSERT_EQ_INT(3 * VR_LINE + 9, (long)vr_view.line_start);
    ASSERT_EQ_INT(22, (long)vr_view.line_count);
}
TEST(editor_view_includes_this_frames_edit) { vr_both(view_includes_this_frames_edit_case); }

// An unfocused editor leaves its caret where it was when the document
// shrinks behind it. The report still lies in the document.
static void view_stays_in_a_document_cut_short_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    vr_click(ctx, 0, 0);
    vr_key(ctx, WLX_KEY_END, test_command_mod());
    ASSERT_EQ_INT(100 * VR_LINE, (long)vr_view.cursor);
    vr_blur(ctx);
    ASSERT_FALSE(vr_focused);
    vr_fill(3);
    vr_revision++;
    vr_idle(ctx);
    ASSERT_TRUE(ev_state(ctx)->caret.cursor_pos > vr_len);   // the state's own is stale
    ASSERT_EQ_INT((long)vr_len, (long)vr_view.cursor);
    ASSERT_EQ_INT((long)vr_len, (long)vr_view.anchor);
    ASSERT_EQ_INT(3, (long)vr_view.line);
    ASSERT_EQ_INT((long)vr_len, (long)vr_view.line_start);
    ASSERT_EQ_INT(4, (long)vr_view.line_count);
}
TEST(editor_view_stays_in_a_document_cut_short) { vr_both(view_stays_in_a_document_cut_short_case); }

// Bytes replaced behind an unfocused editor can leave its caret inside a
// cluster; the report is on the cluster's start.
static void view_lies_on_a_cluster_boundary_case(WLX_Context *ctx) {
    vr_len = (size_t)snprintf(vr_doc, sizeof(vr_doc), "abcdef\n");
    vr_idle(ctx);
    vr_click(ctx, 2, 0);
    ASSERT_EQ_INT(2, (long)vr_view.cursor);
    vr_blur(ctx);
    vr_len = (size_t)snprintf(vr_doc, sizeof(vr_doc), "a" GR_EACUTE "ef\n");
    vr_revision++;
    vr_idle(ctx);
    ASSERT_EQ_INT(2, (long)ev_state(ctx)->caret.cursor_pos);
    ASSERT_EQ_INT(1, (long)vr_view.cursor);
    ASSERT_EQ_INT(1, (long)vr_view.anchor);
}
TEST(editor_view_lies_on_a_cluster_boundary) { vr_both(view_lies_on_a_cluster_boundary_case); }

// ============================================================================
// The visible lines
// ============================================================================

static void view_reports_visible_lines_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    VR_ASSERT_VISIBLE(0, 9);      // nine rows and 2 px of the tenth
    // The last lines, the top one partly: 91.8 to 101.
    vr_click(ctx, 0, 0);
    vr_key(ctx, WLX_KEY_END, test_command_mod());
    VR_ASSERT_VISIBLE(91, 100);

    // A line counts while more than the row tolerance (0.5 px) shows.
    WLX_Editor_State *st = ev_state(ctx);
    st->first_line = 20;
    st->y_frac = 0.5f;
    vr_idle(ctx);
    VR_ASSERT_VISIBLE(20, 29);
    st->y_frac = 0.9f;            // 1 px of line 20, 1 px of line 30
    vr_idle(ctx);
    VR_ASSERT_VISIBLE(20, 30);
    st->y_frac = 0.97f;           // 0.3 px of line 20
    vr_idle(ctx);
    VR_ASSERT_VISIBLE(21, 30);
}
TEST(editor_view_reports_visible_lines) { vr_both(view_reports_visible_lines_case); }

// The document's end stays the end when the text area's height changes by
// part of a row: growing, it takes the part from above, and shrunk, the
// wheel still reaches the last line whole.
static void view_at_the_end_follows_the_height_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_NEAREST, vr_len);
    ASSERT_EQ_F(0.8f, ev_state(ctx)->y_frac, 0.001f);
    vr_height = 96.0f;
    vr_idle(ctx);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_NEAREST, vr_len);
    ASSERT_EQ_INT(92, (long)ev_state(ctx)->first_line);
    ASSERT_EQ_F(0.2f, ev_state(ctx)->y_frac, 0.001f);
    vr_height = 97.0f;
    vr_idle(ctx);
    ASSERT_EQ_INT(92, (long)ev_state(ctx)->first_line);
    ASSERT_EQ_F(0.1f, ev_state(ctx)->y_frac, 0.001f);
    VR_ASSERT_VISIBLE(92, 100);
    vr_height = 91.0f;
    WLX_Input_State in = { .mouse_x = 200, .mouse_y = 50, .wheel_delta = -1.0f };
    vr_frame_input(ctx, &in);
    ASSERT_EQ_INT(92, (long)ev_state(ctx)->first_line);
    ASSERT_EQ_F(0.7f, ev_state(ctx)->y_frac, 0.001f);
}
TEST(editor_view_at_the_end_follows_the_height) { vr_both(view_at_the_end_follows_the_height_case); }

static void view_visible_lines_of_short_documents_case(WLX_Context *ctx) {
    vr_fill(3);
    vr_idle(ctx);
    VR_ASSERT_VISIBLE(0, 3);
    ASSERT_EQ_INT(4, (long)vr_view.line_count);
    vr_len = 0;
    vr_idle(ctx);
    VR_ASSERT_VISIBLE(0, 0);
    ASSERT_EQ_INT(1, (long)vr_view.line_count);
    ASSERT_EQ_INT(0, (long)vr_view.cursor);
}
TEST(editor_view_visible_lines_of_short_documents) { vr_both(view_visible_lines_of_short_documents_case); }

// A slot without height still gives the editor its minimum, a row.
static void view_of_an_editor_without_height_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    ev_state(ctx)->first_line = 20;
    vr_height = 0.0f;
    vr_idle(ctx);
    ASSERT_EQ_INT(101, (long)vr_view.line_count);
    VR_ASSERT_VISIBLE(20, 20);
}
TEST(editor_view_of_an_editor_without_height) { vr_both(view_of_an_editor_without_height_case); }

// A line is a hard line: the rows of one wrapped line are one visible line.
TEST(editor_view_counts_hard_lines_not_rows) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    vr_reset(true);
    memset(vr_doc, 'a', 1000);          // 14 rows
    vr_len = 1000 + (size_t)snprintf(vr_doc + 1000, 8, "\nb\nc\n");
    vr_idle(&ctx);
    VR_ASSERT_VISIBLE(0, 0);
    ASSERT_EQ_INT(4, (long)vr_view.line_count);
    ev_state(&ctx)->first_row = 6;      // rows 6 to 13, then lines 1 and 2
    vr_idle(&ctx);
    VR_ASSERT_VISIBLE(0, 2);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// The option itself
// ============================================================================

static void vr_ignore_error(const WLX_Error *err, void *user) {
    (void)err;
    (void)user;
}

static void view_is_zeroed_by_a_skipped_call_case(WLX_Context *ctx) {
    wlx_set_error_handler(ctx, vr_ignore_error, NULL);
    WLX_Input_State in = {0};
    test_frame_begin_input(ctx, &in);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    ASSERT_FALSE(wlx_editor(ctx, NULL, NULL, 0, &vr_len, .wrap = vr_wrap, .out_view = &vr_view));
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    WLX_Editor_View zero;
    memset(&zero, 0, sizeof(zero));
    ASSERT_TRUE(memcmp(&zero, &vr_view, sizeof(zero)) == 0);
}
TEST(editor_view_is_zeroed_by_a_skipped_call) { vr_both(view_is_zeroed_by_a_skipped_call_case); }

// Reading the view, or passing an empty request, draws nothing and moves
// nothing.
static void view_leaves_the_frame_alone_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    vr_click(ctx, 3, 4);
    vr_key(ctx, WLX_KEY_RIGHT, WLX_MOD_SHIFT);
    test_stream_install(ctx);
    test_stream_reset();
    vr_idle(ctx);
    Test_Stream with = test_stream_take();
    vr_no_options = true;
    vr_idle(ctx);
    Test_Stream without = test_stream_take();
    ASSERT_TRUE(with.count > 0);
    ASSERT_TRUE(test_stream_equal(&with, &without));
}
TEST(editor_view_leaves_the_frame_alone) { vr_both(view_leaves_the_frame_alone_case); }

// ============================================================================
// Reveal
// ============================================================================

// The frame that asks shows the target, the editor's first frame and an
// unfocused editor included, and the request is spent.
static void request_reveals_in_the_first_frame_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_NEAREST, 50 * VR_LINE + 5);
    VR_ASSERT_VISIBLE(41, 50);          // the target's line ends on the band's bottom
    ASSERT_FALSE(vr_focused);
    ASSERT_TRUE(vr_request_is_clear());
    VR_ASSERT_SELECTION(0, 0);
    vr_idle(ctx);
    VR_ASSERT_VISIBLE(41, 50);
}
TEST(editor_request_reveals_in_the_first_frame) { vr_both(request_reveals_in_the_first_frame_case); }

// Nine whole rows fit: four above a centred one, in both modes.
static void request_centers_in_the_first_frame_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, 50 * VR_LINE + 5);
    VR_ASSERT_VISIBLE(46, 55);
    ASSERT_EQ_F(0.0f, ev_state(ctx)->y_frac, 0.0f);
    ASSERT_TRUE(vr_request_is_clear());
    ASSERT_FALSE(vr_focused);
}
TEST(editor_request_centers_in_the_first_frame) { vr_both(request_centers_in_the_first_frame_case); }

static void request_reveals_at_the_document_ends_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, 99 * VR_LINE);
    VR_ASSERT_VISIBLE(91, 100);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, 2 * VR_LINE);
    VR_ASSERT_VISIBLE(0, 9);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_NEAREST, vr_len);
    VR_ASSERT_VISIBLE(91, 100);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_NEAREST, 0);
    VR_ASSERT_VISIBLE(0, 9);
    // Past the end reads as the end.
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, SIZE_MAX);
    VR_ASSERT_VISIBLE(91, 100);
}
TEST(editor_request_reveals_at_the_document_ends) { vr_both(request_reveals_at_the_document_ends_case); }

// A row that shows whole stays where it is; one cut by the band's edge does
// not count as shown.
static void request_center_holds_for_a_visible_row_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, 50 * VR_LINE);
    VR_ASSERT_VISIBLE(46, 55);
    static const size_t whole[] = { 46, 47, 50, 53, 54 };
    for (size_t i = 0; i < sizeof(whole) / sizeof(whole[0]); i++) {
        vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, whole[i] * VR_LINE + 3);
        VR_ASSERT_VISIBLE(46, 55);
    }
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, 55 * VR_LINE);
    VR_ASSERT_VISIBLE(51, 60);
    // A row a nearest reveal has just put on the edge shows whole.
    vr_reveal(ctx, WLX_EDITOR_REVEAL_NEAREST, 80 * VR_LINE);
    VR_ASSERT_VISIBLE(71, 80);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, 80 * VR_LINE);
    VR_ASSERT_VISIBLE(71, 80);
}
TEST(editor_request_center_holds_for_a_visible_row) { vr_both(request_center_holds_for_a_visible_row_case); }

// Centring counts rows, not lines: four rows above the target's own.
TEST(editor_request_centers_a_row_of_a_wrapped_line) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    vr_reset(true);
    vr_len = 0;
    for (int i = 0; i < 30; i++) {      // three rows a line
        memset(vr_doc + vr_len, 'a', 200);
        vr_len += 200;
        vr_doc[vr_len++] = '\n';
    }
    vr_reveal(&ctx, WLX_EDITOR_REVEAL_CENTER, 10 * 201 + 80);   // line 10, its second row
    ASSERT_EQ_INT(9, (long)ev_state(&ctx)->first_line);
    ASSERT_EQ_INT(0, (long)ev_state(&ctx)->first_row);
    VR_ASSERT_VISIBLE(9, 12);
    wlx_context_destroy(&ctx);
}

// At two million 13 px lines a pixel offset from the document's top is past
// what a float holds exactly; both placements and the test for a visible row
// are still exact. Seven whole rows fit, three above a centred one.
TEST(editor_request_is_exact_in_a_tall_document) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    vr_reset(false);
    vr_font_size = 13;
    size_t lines = 2000001;
    vr_buf = (char *)malloc(lines);
    ASSERT_TRUE(vr_buf != NULL);
    vr_cap = vr_len = lines;
    memset(vr_buf, '\n', lines);
    for (size_t target = 1900001; target < 1900004; target++) {
        vr_reveal(&ctx, WLX_EDITOR_REVEAL_CENTER, 0);
        vr_reveal(&ctx, WLX_EDITOR_REVEAL_CENTER, target);
        size_t first = vr_view.first_visible;
        float y_frac = ev_state(&ctx)->y_frac;
        bool held = true;
        for (size_t row = 0; row < 7; row++) {
            vr_reveal(&ctx, WLX_EDITOR_REVEAL_CENTER, first + row);
            if (vr_view.first_visible != first) held = false;
        }
        // The nearest placement from above: the target's line ends on the
        // band's bottom edge, 92 px down, and asking again moves nothing.
        vr_reveal(&ctx, WLX_EDITOR_REVEAL_NEAREST, 0);
        for (int again = 0; again < 2; again++) {
            vr_reveal(&ctx, WLX_EDITOR_REVEAL_NEAREST, target);
            WLX_Editor_State *st = ev_state(&ctx);
            float bottom = ((float)(target - st->first_line) + 1.0f - st->y_frac) * 13.0f;
            if (fabsf(bottom - 92.0f) > 0.05f) held = false;
        }
        if (first != target - 3 || y_frac != 0.0f || !held) {
            free(vr_buf);
            ASSERT_EQ_INT((long)target - 3, (long)first);
            ASSERT_EQ_F(0.0f, y_frac, 0.0f);
            ASSERT_TRUE(held);
        }
    }
    free(vr_buf);
    wlx_context_destroy(&ctx);
}

// A request on an editor that has only its minimum height is applied, and
// the target is still in view when the editor grows.
static void request_survives_an_editor_without_height_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_height = 0.0f;
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, 50 * VR_LINE);
    ASSERT_TRUE(vr_request_is_clear());
    vr_height = 100.0f;
    vr_idle(ctx);
    ASSERT_EQ_INT(50, (long)vr_view.first_visible);
}
TEST(editor_request_survives_an_editor_without_height) { vr_both(request_survives_an_editor_without_height_case); }

// An offset deep in a line longer than the measuring budget.
TEST(editor_request_reveals_deep_in_a_long_line) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    vr_reset(false);
    memset(vr_doc, 'x', 300000);
    vr_len = 300000;
    vr_reveal(&ctx, WLX_EDITOR_REVEAL_CENTER, 250000);
    vr_idle(&ctx);
    float x = 250000 * 5.0f;
    float left = ev_state(&ctx)->scroll_x;
    ASSERT_TRUE(left <= x);
    ASSERT_TRUE(x <= left + 383.0f);
    // Back to the start, sideways too.
    vr_reveal(&ctx, WLX_EDITOR_REVEAL_NEAREST, 0);
    ASSERT_EQ_F(0.0f, ev_state(&ctx)->scroll_x, 0.01f);
    wlx_context_destroy(&ctx);
}

// The caret at column 1542 of a line far longer than the measuring budget, the
// view scrolled away to the right, then an arrow key: back to the caret.
TEST(editor_caret_follow_goes_back_in_a_long_line) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    vr_reset(false);
    vr_read_only = true;
    memset(vr_doc, 'x', 6000);
    vr_len = 6000;
    vr_idle(&ctx);
    vr_click(&ctx, 0, 0);
    vr_ask_select(1542, 1542);
    vr_reveal(&ctx, WLX_EDITOR_REVEAL_NEAREST, 5000);
    vr_idle(&ctx);
    ASSERT_TRUE(ev_state(&ctx)->scroll_x > 24000.0f);
    vr_key(&ctx, WLX_KEY_LEFT, 0);
    ASSERT_EQ_INT(1541, (long)vr_view.cursor);
    float x = 1541 * 5.0f, left = ev_state(&ctx)->scroll_x;
    ASSERT_TRUE(left <= x + 0.01f && x + 4.0f <= left + 383.01f);
    wlx_context_destroy(&ctx);
}


// ============================================================================
// Where the hit itself lands
// ============================================================================

// The hit of a test document is written "[...]", once. The draw callback
// notes where it was drawn and the clip it was drawn under, the text area.
static struct {
    bool drawn;
    float x0, x1, y;
    WLX_Rect clip, area;
} vr_hit;

static void vr_clip(WLX_Rect r, void *user) {
    (void)user;
    vr_hit.clip = r;
}

static void vr_draw_text(const char *text, size_t len, float x, float y, WLX_Text_Style style, void *user) {
    (void)style;
    (void)user;
    for (size_t i = 0; i < len; i++) {
        if (text[i] == '[') {
            vr_hit.drawn = true;
            vr_hit.x0 = x + (float)i * 5.0f;
            vr_hit.y = y;
            vr_hit.area = vr_hit.clip;
        }
        if (text[i] == ']') vr_hit.x1 = x + (float)(i + 1) * 5.0f;
    }
}

static void vr_watch_hit(WLX_Context *ctx) {
    ctx->backend.draw_text = vr_draw_text;
    ctx->backend.begin_scissor = vr_clip;
}

static bool vr_hit_is_whole(void) {
    const WLX_Rect a = vr_hit.area;
    return vr_hit.drawn && vr_hit.x0 >= a.x - 0.01f && vr_hit.x1 <= a.x + a.w + 0.01f
        && vr_hit.y >= a.y - 0.5f && vr_hit.y + 10.0f <= a.y + a.h + 0.5f;
}

// Ask for a range and run two frames: the one that applies the request, and
// an idle one, which must find nothing left to move.
static void vr_jump(WLX_Context *ctx, WLX_Editor_Reveal how, size_t start, size_t end) {
    vr_request.offset_end = end;
    memset(&vr_hit, 0, sizeof(vr_hit));
    vr_reveal(ctx, how, start);
    WLX_Editor_State before = *ev_state(ctx);
    bool whole = vr_hit_is_whole();
    memset(&vr_hit, 0, sizeof(vr_hit));
    vr_idle(ctx);
    const WLX_Editor_State *st = ev_state(ctx);
    ASSERT_EQ_INT((long)before.first_line, (long)st->first_line);
    ASSERT_EQ_INT((long)before.first_row, (long)st->first_row);
    ASSERT_EQ_F(before.y_frac, st->y_frac, 0.001f);
    ASSERT_EQ_F(before.scroll_x, st->scroll_x, 0.01f);
    ASSERT_EQ_INT(whole, vr_hit_is_whole());
}

// n lines of `width` characters, each 'a' to 'z' by its number, with "[hit]"
// written over line `line` at column `col`; returns the hit's offset.
#define VR_HIT_LEN 5
static size_t vr_fill_hit(size_t n, size_t width, size_t line, size_t col) {
    vr_len = 0;
    for (size_t i = 0; i < n; i++) {
        memset(vr_doc + vr_len, 'a' + (int)(i % 26), width);
        vr_len += width;
        vr_doc[vr_len++] = '\n';
    }
    size_t hit = line * (width + 1) + col;
    memcpy(vr_doc + hit, "[hit]", VR_HIT_LEN);
    vr_revision++;
    return hit;
}

// A hit anywhere on a line wider than the editor shows whole, whichever side
// the view comes from, at either placement.
static void request_shows_the_hit_from_either_side_case(WLX_Context *ctx) {
    vr_watch_hit(ctx);
    static const size_t from[] = { 0, 100, 250, 395 };
    for (size_t col = 0; col + VR_HIT_LEN <= 400; col += 79) {
        size_t hit = vr_fill_hit(60, 400, 40, col);
        size_t line = 40 * 401;
        for (size_t i = 0; i < sizeof(from) / sizeof(from[0]); i++) {
            for (int how = WLX_EDITOR_REVEAL_NEAREST; how <= WLX_EDITOR_REVEAL_CENTER; how++) {
                vr_jump(ctx, WLX_EDITOR_REVEAL_NEAREST, line + from[i], 0);
                vr_jump(ctx, (WLX_Editor_Reveal)how, hit, hit + VR_HIT_LEN);
                ASSERT_TRUE(vr_hit_is_whole());
            }
        }
    }
}
TEST(editor_request_shows_the_hit_from_either_side) { vr_both(request_shows_the_hit_from_either_side_case); }

// Where it lands: the text area is 373 px wide beside the vertical bar, and
// a range keeps the 4 px a caret needs past its end.
TEST(editor_request_places_a_range_sideways) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    vr_reset(false);
    size_t hit = vr_fill_hit(60, 400, 40, 200);      // x 1000 to 1025 of 2000
    size_t line = 40 * 401;
    vr_jump(&ctx, WLX_EDITOR_REVEAL_NEAREST, hit, hit + VR_HIT_LEN);
    WLX_Editor_State *st = ev_state(&ctx);
    ASSERT_EQ_F(1025.0f + 4.0f - 373.0f, st->scroll_x, 0.01f);
    // Whole already: neither placement moves it.
    vr_jump(&ctx, WLX_EDITOR_REVEAL_CENTER, hit, hit + VR_HIT_LEN);
    ASSERT_EQ_F(1025.0f + 4.0f - 373.0f, st->scroll_x, 0.01f);
    // From the right: the start on the left edge.
    vr_jump(&ctx, WLX_EDITOR_REVEAL_NEAREST, line + 390, 0);
    vr_jump(&ctx, WLX_EDITOR_REVEAL_NEAREST, hit, hit + VR_HIT_LEN);
    ASSERT_EQ_F(1000.0f, st->scroll_x, 0.01f);
    // Centred, from either side: as much text before it as after.
    for (int side = 0; side < 2; side++) {
        vr_jump(&ctx, WLX_EDITOR_REVEAL_NEAREST, line + (side ? 390 : 0), 0);
        vr_jump(&ctx, WLX_EDITOR_REVEAL_CENTER, hit, hit + VR_HIT_LEN);
        ASSERT_EQ_F(1000.0f - (373.0f - 29.0f) / 2.0f, st->scroll_x, 0.01f);
    }
    // Where the line's start shows the range too, that is where it goes.
    vr_jump(&ctx, WLX_EDITOR_REVEAL_CENTER, line + 60, line + 65);
    ASSERT_EQ_F(0.0f, st->scroll_x, 0.01f);
    // Near the line's end the text stops the view, in the jump's own frame.
    vr_jump(&ctx, WLX_EDITOR_REVEAL_CENTER, line + 390, line + 395);
    ASSERT_EQ_F(2000.0f + 4.0f - 373.0f, st->scroll_x, 0.01f);
    // Wider than the text area, a range shows from its start.
    for (int how = WLX_EDITOR_REVEAL_NEAREST; how <= WLX_EDITOR_REVEAL_CENTER; how++) {
        vr_jump(&ctx, WLX_EDITOR_REVEAL_NEAREST, line, 0);
        vr_jump(&ctx, (WLX_Editor_Reveal)how, line + 100, line + 300);
        ASSERT_EQ_F(500.0f, st->scroll_x, 0.01f);
    }
    wlx_context_destroy(&ctx);
}

// A range of several lines. Nine whole rows fit.
static void request_shows_the_lines_of_a_range_case(WLX_Context *ctx) {
    vr_fill(100);
    // From above, its last line on the bottom edge; the newline it ends with
    // does not count the line after.
    vr_jump(ctx, WLX_EDITOR_REVEAL_NEAREST, 50 * VR_LINE, 54 * VR_LINE);
    VR_ASSERT_VISIBLE(44, 53);
    vr_jump(ctx, WLX_EDITOR_REVEAL_NEAREST, 50 * VR_LINE, 54 * VR_LINE + 1);
    VR_ASSERT_VISIBLE(45, 54);
    // From below, its first line on the top edge.
    vr_jump(ctx, WLX_EDITOR_REVEAL_NEAREST, 20 * VR_LINE, 24 * VR_LINE);
    VR_ASSERT_VISIBLE(20, 29);
    // Centred: five lines, two above them.
    vr_jump(ctx, WLX_EDITOR_REVEAL_CENTER, 50 * VR_LINE, 55 * VR_LINE);
    VR_ASSERT_VISIBLE(48, 57);
    vr_jump(ctx, WLX_EDITOR_REVEAL_CENTER, 49 * VR_LINE, 56 * VR_LINE);   // whole: stays
    VR_ASSERT_VISIBLE(48, 57);
    vr_jump(ctx, WLX_EDITOR_REVEAL_CENTER, 49 * VR_LINE, 58 * VR_LINE);   // its last line is cut
    VR_ASSERT_VISIBLE(49, 58);
    // More lines than fit: from the first, however it is asked.
    for (int how = WLX_EDITOR_REVEAL_NEAREST; how <= WLX_EDITOR_REVEAL_CENTER; how++) {
        vr_jump(ctx, (WLX_Editor_Reveal)how, 0, 0);
        vr_jump(ctx, (WLX_Editor_Reveal)how, 30 * VR_LINE, 90 * VR_LINE);
        VR_ASSERT_VISIBLE(30, 39);
        vr_jump(ctx, (WLX_Editor_Reveal)how, 30 * VR_LINE, SIZE_MAX);
        VR_ASSERT_VISIBLE(30, 39);
    }
}
TEST(editor_request_shows_the_lines_of_a_range) { vr_both(request_shows_the_lines_of_a_range_case); }

// Wrapped, a hit broken over two rows shows both.
TEST(editor_request_shows_both_rows_of_a_broken_hit) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    vr_reset(true);
    vr_watch_hit(&ctx);
    size_t hit = vr_fill_hit(30, 200, 20, 72);       // 74 characters a row
    vr_jump(&ctx, WLX_EDITOR_REVEAL_NEAREST, hit, hit + VR_HIT_LEN);
    // Rows 20.0 and 20.1, the second on the bottom edge: 9.2 rows up from it.
    ASSERT_EQ_INT(17, (long)ev_state(&ctx)->first_line);
    ASSERT_EQ_INT(1, (long)ev_state(&ctx)->first_row);
    ASSERT_EQ_F(0.8f, ev_state(&ctx)->y_frac, 0.001f);
    vr_jump(&ctx, WLX_EDITOR_REVEAL_NEAREST, 0, 0);
    vr_jump(&ctx, WLX_EDITOR_REVEAL_CENTER, hit, hit + VR_HIT_LEN);
    ASSERT_EQ_INT(19, (long)ev_state(&ctx)->first_line);   // three rows above the two
    ASSERT_EQ_INT(0, (long)ev_state(&ctx)->first_row);
    wlx_context_destroy(&ctx);
}

// Wrapped, at any place of a line that long: the hit is drawn, and the view goes
// back to the line's start.
TEST(editor_request_shows_a_hit_deep_in_a_wrapped_line) {
    static const size_t places[] = { WLX_TEXT_LINE_MAX_UNITS + 10, 100000, 250000, 299990 };
    for (size_t p = 0; p < sizeof(places) / sizeof(places[0]); p++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 400, 100);
        ctx.backend.draw_text = vr_draw_text;
        ctx.backend.begin_scissor = vr_clip;
        vr_reset(true);
        memset(vr_doc, 'x', 300000);
        vr_len = 300000;
        memcpy(vr_doc + places[p], "[hit]", 5);
        for (int turn = 0; turn < 2; turn++) {
            vr_hit.drawn = false;
            vr_reveal(&ctx, turn ? WLX_EDITOR_REVEAL_CENTER : WLX_EDITOR_REVEAL_NEAREST, places[p]);
            ASSERT_TRUE(vr_hit.drawn);
            ASSERT_TRUE(vr_hit.y >= vr_hit.area.y && vr_hit.y + 10.0f <= vr_hit.area.y + vr_hit.area.h + 0.5f);
            vr_hit.drawn = false;
            vr_reveal(&ctx, WLX_EDITOR_REVEAL_NEAREST, 0);
            ASSERT_FALSE(vr_hit.drawn);
            const WLX_Editor_State *st = ev_state(&ctx);
            ASSERT_TRUE(st->first_piece == 0 && st->first_row == 0);
        }
        wlx_context_destroy(&ctx);
    }
}

// Back and forth in one line far longer than the measuring budget: 900
// characters stay inside what is measured, 1100 and 3000 do not.
TEST(editor_request_goes_back_in_a_long_line) {
    static const size_t back[] = { 900, 1100, 3000, 4990 };
    for (int batched = 0; batched < 2; batched++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 400, 100);
        if (batched) test_install_mock_advances(&ctx);
        vr_reset(false);
        vr_watch_hit(&ctx);
        for (size_t i = 0; i < sizeof(back) / sizeof(back[0]); i++) {
            size_t hit = vr_fill_hit(1, 6000, 0, 5000 - back[i]);
            for (int how = WLX_EDITOR_REVEAL_NEAREST; how <= WLX_EDITOR_REVEAL_CENTER; how++) {
                vr_jump(&ctx, WLX_EDITOR_REVEAL_CENTER, 5000, 0);
                ASSERT_FALSE(vr_hit_is_whole());
                vr_jump(&ctx, (WLX_Editor_Reveal)how, hit, hit + VR_HIT_LEN);
                ASSERT_TRUE(vr_hit_is_whole());
                // Asked for as one place: the start of the hit.
                vr_jump(&ctx, WLX_EDITOR_REVEAL_CENTER, 5000, 0);
                vr_jump(&ctx, (WLX_Editor_Reveal)how, hit, 0);
                ASSERT_TRUE(vr_hit.drawn && vr_hit.x0 >= vr_hit.area.x - 0.01f);
                ASSERT_TRUE(vr_hit.x0 + 4.0f <= vr_hit.area.x + vr_hit.area.w + 0.01f);
            }
        }
        wlx_context_destroy(&ctx);
    }
}

// A hit that begins inside what is measured from the line's start and ends
// past it: the whole of it counts, not the part the budget reaches.
TEST(editor_request_shows_a_hit_across_the_budget) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    vr_reset(false);
    vr_watch_hit(&ctx);
    for (size_t col = WLX_TEXT_LINE_MAX_UNITS - 6; col <= WLX_TEXT_LINE_MAX_UNITS + 1; col++) {
        size_t hit = vr_fill_hit(1, 6000, 0, col);
        vr_jump(&ctx, WLX_EDITOR_REVEAL_NEAREST, 0, 0);
        vr_jump(&ctx, WLX_EDITOR_REVEAL_NEAREST, hit, hit + VR_HIT_LEN);
        ASSERT_TRUE(vr_hit_is_whole());
    }
    wlx_context_destroy(&ctx);
}

// The jump brings in the first lines wider than the editor, so the
// horizontal bar appears with it: in its frame, not on the next one over the
// line it went to. The caret's own follow takes the same path.
TEST(editor_reveal_makes_room_for_a_new_horizontal_bar) {
    WLX_Context ctx;
    for (int how = 0; how < 3; how++) {
        test_ctx_init(&ctx, 400, 100);
        vr_reset(false);
        vr_watch_hit(&ctx);
        vr_fill(50);
        size_t hit = 0;
        for (int i = 50; i < 100; i++) {         // the last line is the hit's
            memset(vr_doc + vr_len, 'x', 200);
            if (i == 99) {
                hit = vr_len;
                memcpy(vr_doc + hit, "[hit]", VR_HIT_LEN);
            }
            vr_len += 200;
            if (i < 99) vr_doc[vr_len++] = '\n';
        }
        vr_idle(&ctx);
        vr_idle(&ctx);
        VR_ASSERT_VISIBLE(0, 9);
        if (how < 2) {
            vr_jump(&ctx, how ? WLX_EDITOR_REVEAL_CENTER : WLX_EDITOR_REVEAL_NEAREST,
                hit, hit + VR_HIT_LEN);
            ASSERT_TRUE(vr_hit_is_whole());
        } else {
            vr_click(&ctx, 0, 0);
            vr_key(&ctx, WLX_KEY_END, test_command_mod());
        }
        for (int frame = 0; frame < 2; frame++) {
            // 8.2 rows beside the bar: 91 and 0.8 down to 99.
            VR_ASSERT_VISIBLE(91, 99);
            ASSERT_EQ_INT(91, (long)ev_state(&ctx)->first_line);
            ASSERT_EQ_F(0.8f, ev_state(&ctx)->y_frac, 0.001f);
            vr_idle(&ctx);
        }
        wlx_context_destroy(&ctx);
    }
    // Centred among the eight whole rows that are left, as if the bar had
    // been there from the start: three above.
    test_ctx_init(&ctx, 400, 100);
    vr_reset(false);
    vr_fill_hit(100, 10, 0, 0);
    memset(vr_doc + 70 * 11 - 1, 'x', 200);      // line 69 runs on to the end of 87
    vr_revision++;
    vr_idle(&ctx);
    vr_idle(&ctx);
    vr_jump(&ctx, WLX_EDITOR_REVEAL_CENTER, 69 * 11, 69 * 11 + 5);
    ASSERT_EQ_INT(66, (long)ev_state(&ctx)->first_line);
    ASSERT_EQ_F(0.0f, ev_state(&ctx)->y_frac, 0.0f);
    wlx_context_destroy(&ctx);
}

// An edge inside a cluster reads as the cluster's, outward; an end at or
// before the start asks for the one place.
static void request_range_covers_whole_clusters_case(WLX_Context *ctx) {
    vr_len = 0;
    for (int i = 0; i < 40; i++) {
        memset(vr_doc + vr_len, 'a', 200);
        vr_len += 200;
        if (i == 30) vr_len += (size_t)snprintf(vr_doc + vr_len, 8, GR_EACUTE);
        vr_doc[vr_len++] = '\n';
    }
    size_t at = 30 * 201 + 200;                  // the cluster: 3 bytes, 15 px on the mock
    vr_jump(ctx, WLX_EDITOR_REVEAL_NEAREST, at, at + 1);
    WLX_Editor_State whole = *ev_state(ctx);
    ASSERT_TRUE(vr_wrap || whole.scroll_x == 1015.0f + 4.0f - 373.0f);
    vr_jump(ctx, WLX_EDITOR_REVEAL_NEAREST, 0, 0);
    vr_jump(ctx, WLX_EDITOR_REVEAL_NEAREST, at + 1, at + 3);
    ASSERT_EQ_F(whole.scroll_x, ev_state(ctx)->scroll_x, 0.01f);
    ASSERT_EQ_INT((long)whole.first_line, (long)ev_state(ctx)->first_line);
    static const size_t none[] = { 0, 5, 30 * 201 + 200 };
    for (size_t i = 0; i < sizeof(none) / sizeof(none[0]); i++) {
        vr_jump(ctx, WLX_EDITOR_REVEAL_NEAREST, 0, 0);
        vr_jump(ctx, WLX_EDITOR_REVEAL_NEAREST, at, none[i]);
        ASSERT_EQ_F(vr_wrap ? 0.0f : 1000.0f + 4.0f - 373.0f, ev_state(ctx)->scroll_x, 0.01f);
        ASSERT_EQ_INT((long)whole.first_line, (long)ev_state(ctx)->first_line);
    }
}
TEST(editor_request_range_covers_whole_clusters) { vr_both(request_range_covers_whole_clusters_case); }

// ============================================================================
// Select, alone and with a reveal
// ============================================================================

// Setting the selection never scrolls, whatever has the focus, and neither
// does the focus arriving later.
static void request_select_leaves_the_view_alone_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_read_only = true;                // Tab below must only move the focus
    vr_idle(ctx);
    vr_ask_select(50 * VR_LINE, 50 * VR_LINE + 4);
    vr_idle(ctx);
    VR_ASSERT_SELECTION(50 * VR_LINE, 50 * VR_LINE + 4);
    VR_ASSERT_VISIBLE(0, 9);
    ASSERT_FALSE(vr_focused);
    ASSERT_TRUE(vr_request_is_clear());
    vr_key(ctx, WLX_KEY_TAB, 0);
    vr_idle(ctx);
    ASSERT_TRUE(vr_focused);
    VR_ASSERT_SELECTION(50 * VR_LINE, 50 * VR_LINE + 4);
    VR_ASSERT_VISIBLE(0, 9);

    vr_ask_select(70 * VR_LINE, 70 * VR_LINE);
    vr_idle(ctx);
    vr_idle(ctx);
    ASSERT_TRUE(vr_focused);
    ASSERT_EQ_INT(70, (long)vr_view.line);
    VR_ASSERT_VISIBLE(0, 9);
}
TEST(editor_request_select_leaves_the_view_alone) { vr_both(request_select_leaves_the_view_alone_case); }

// "Go to" uses both halves, and the next key goes on from there. A reveal
// alone leaves the caret, so the next key brings the view back to it.
static void request_go_to_then_arrow_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    vr_click(ctx, 0, 0);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, 50 * VR_LINE);
    VR_ASSERT_VISIBLE(46, 55);
    VR_ASSERT_SELECTION(0, 0);
    vr_key(ctx, WLX_KEY_DOWN, 0);
    ASSERT_EQ_INT(1, (long)vr_view.line);
    ASSERT_EQ_INT(1, (long)vr_view.first_visible);

    vr_ask_select(50 * VR_LINE, 50 * VR_LINE);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, 50 * VR_LINE);
    vr_key(ctx, WLX_KEY_DOWN, 0);
    ASSERT_EQ_INT(51, (long)vr_view.line);
    VR_ASSERT_VISIBLE(46, 55);
}
TEST(editor_request_go_to_then_arrow) { vr_both(request_go_to_then_arrow_case); }

// The selection applies ahead of the frame's keys.
static void request_select_then_type_in_one_frame_case(WLX_Context *ctx) {
    vr_fill(20);
    vr_idle(ctx);
    vr_click(ctx, 3, 5);
    vr_ask_select(0, 4);
    ASSERT_TRUE(vr_type(ctx, "ROW"));
    ASSERT_TRUE(memcmp(vr_doc, "ROW 0000", 8) == 0);
    VR_ASSERT_SELECTION(3, 3);
    vr_key(ctx, WLX_KEY_Z, test_command_mod());
    ASSERT_TRUE(memcmp(vr_doc, "line 0000", 9) == 0);
    VR_ASSERT_SELECTION(0, 4);
}
TEST(editor_request_select_then_type_in_one_frame) { vr_both(request_select_then_type_in_one_frame_case); }

// A programmatic caret move ends a typing run, as a click does, and is no
// undo step of its own.
static void request_select_ends_a_typing_run_case(WLX_Context *ctx) {
    vr_fill(20);
    size_t len = vr_len;
    vr_idle(ctx);
    vr_click(ctx, 0, 0);
    vr_type(ctx, "a");
    vr_type(ctx, "b");
    vr_ask_select(5 * VR_LINE, 5 * VR_LINE);
    vr_idle(ctx);
    vr_type(ctx, "c");
    ASSERT_EQ_INT((long)len + 3, (long)vr_len);
    vr_key(ctx, WLX_KEY_Z, test_command_mod());
    ASSERT_EQ_INT((long)len + 2, (long)vr_len);
    vr_key(ctx, WLX_KEY_Z, test_command_mod());
    ASSERT_EQ_INT((long)len, (long)vr_len);
}
TEST(editor_request_select_ends_a_typing_run) { vr_both(request_select_ends_a_typing_run_case); }

static void request_select_is_clamped_case(WLX_Context *ctx) {
    vr_len = (size_t)snprintf(vr_doc, sizeof(vr_doc), "a" GR_EACUTE "b\n");
    vr_ask_select(SIZE_MAX, 3);         // past the end; inside the cluster
    vr_idle(ctx);
    ASSERT_EQ_INT((long)vr_len, (long)ev_state(ctx)->caret.selection_anchor);
    ASSERT_EQ_INT(1, (long)ev_state(ctx)->caret.cursor_pos);
    VR_ASSERT_SELECTION(vr_len, 1);
}
TEST(editor_request_select_is_clamped) { vr_both(request_select_is_clamped_case); }

static void request_works_read_only_and_disabled_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_read_only = true;
    vr_ask_select(50 * VR_LINE, 50 * VR_LINE + 4);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, 50 * VR_LINE);
    VR_ASSERT_SELECTION(50 * VR_LINE, 50 * VR_LINE + 4);
    VR_ASSERT_VISIBLE(46, 55);
    vr_disabled = true;
    vr_ask_select(20 * VR_LINE, 20 * VR_LINE);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, 20 * VR_LINE);
    VR_ASSERT_SELECTION(20 * VR_LINE, 20 * VR_LINE);
    VR_ASSERT_VISIBLE(16, 25);
}
TEST(editor_request_works_read_only_and_disabled) { vr_both(request_works_read_only_and_disabled_case); }

// ============================================================================
// A request beside this frame's edit
// ============================================================================

// The reveal offset is the buffer's as passed in; the frame's edit carries
// it along with its text.
static void request_offset_rides_the_frames_edit_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    vr_click(ctx, 0, 0);

    // A line inserted above: the target is one line further down.
    vr_request.reveal = WLX_EDITOR_REVEAL_NEAREST;
    vr_request.offset = 50 * VR_LINE;
    ASSERT_TRUE(vr_key(ctx, WLX_KEY_ENTER, 0));
    ASSERT_EQ_INT(51, (long)vr_view.last_visible);
    vr_key(ctx, WLX_KEY_Z, test_command_mod());
    VR_ASSERT_VISIBLE(0, 9);

    // Inserted below: the target stays.
    vr_ask_select(80 * VR_LINE, 80 * VR_LINE);
    vr_request.reveal = WLX_EDITOR_REVEAL_NEAREST;
    vr_request.offset = 50 * VR_LINE;
    ASSERT_TRUE(vr_key(ctx, WLX_KEY_ENTER, 0));
    ASSERT_EQ_INT(50, (long)vr_view.last_visible);
    vr_key(ctx, WLX_KEY_Z, test_command_mod());
    vr_reveal(ctx, WLX_EDITOR_REVEAL_NEAREST, 0);

    // Inserted exactly there: the target is the text that followed, now on
    // the next line.
    vr_ask_select(50 * VR_LINE, 50 * VR_LINE);
    vr_request.reveal = WLX_EDITOR_REVEAL_NEAREST;
    vr_request.offset = 50 * VR_LINE;
    ASSERT_TRUE(vr_key(ctx, WLX_KEY_ENTER, 0));
    ASSERT_EQ_INT(51, (long)vr_view.last_visible);
    vr_key(ctx, WLX_KEY_Z, test_command_mod());
    vr_reveal(ctx, WLX_EDITOR_REVEAL_NEAREST, 0);

    // Deleted around it: the deletion's start.
    vr_ask_select(48 * VR_LINE, 52 * VR_LINE);
    vr_request.reveal = WLX_EDITOR_REVEAL_NEAREST;
    vr_request.offset = 50 * VR_LINE;
    ASSERT_TRUE(vr_key(ctx, WLX_KEY_BACKSPACE, 0));
    ASSERT_EQ_INT(48, (long)vr_view.last_visible);

    // Past the end, beside an insert: still the end.
    vr_ask_select(0, 0);
    vr_request.reveal = WLX_EDITOR_REVEAL_NEAREST;
    vr_request.offset = SIZE_MAX;
    ASSERT_TRUE(vr_type(ctx, "abc"));
    ASSERT_EQ_INT((long)vr_view.line_count - 1, (long)vr_view.last_visible);
}
TEST(editor_request_offset_rides_the_frames_edit) { vr_both(request_offset_rides_the_frames_edit_case); }

// Both ends of a range ride the edit. Text typed right at its end does not
// join it; text typed inside it does.
static void request_range_rides_the_frames_edit_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    vr_click(ctx, 0, 0);
    static const struct { size_t at, first, last; } cases[] = {
        { 0,            44, 53 },       // above: lines 50 to 52 are 51 to 53
        { 50 * VR_LINE, 44, 53 },       // at its start
        { 51 * VR_LINE, 44, 53 },       // inside: one line more
        { 53 * VR_LINE, 43, 52 },       // at its end
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        vr_jump(ctx, WLX_EDITOR_REVEAL_NEAREST, 0, 0);
        vr_ask_select(cases[i].at, cases[i].at);
        vr_request.reveal = WLX_EDITOR_REVEAL_NEAREST;
        vr_request.offset = 50 * VR_LINE;
        vr_request.offset_end = 53 * VR_LINE;
        ASSERT_TRUE(vr_key(ctx, WLX_KEY_ENTER, 0));
        VR_ASSERT_VISIBLE((long)cases[i].first, (long)cases[i].last);
        ASSERT_TRUE(vr_key(ctx, WLX_KEY_Z, test_command_mod()));
    }
    // Its tail typed over: what was typed is part of it.
    vr_jump(ctx, WLX_EDITOR_REVEAL_NEAREST, 0, 0);
    vr_ask_select(52 * VR_LINE, 53 * VR_LINE);
    vr_request.reveal = WLX_EDITOR_REVEAL_NEAREST;
    vr_request.offset = 50 * VR_LINE;
    vr_request.offset_end = 53 * VR_LINE;
    ASSERT_TRUE(vr_type(ctx, "a\nb\n"));
    VR_ASSERT_VISIBLE(44, 53);
    ASSERT_TRUE(vr_key(ctx, WLX_KEY_Z, test_command_mod()));
    // The range deleted whole is the place it was.
    vr_jump(ctx, WLX_EDITOR_REVEAL_NEAREST, 0, 0);
    vr_ask_select(50 * VR_LINE, 53 * VR_LINE);
    vr_request.reveal = WLX_EDITOR_REVEAL_NEAREST;
    vr_request.offset = 50 * VR_LINE;
    vr_request.offset_end = 53 * VR_LINE;
    ASSERT_TRUE(vr_key(ctx, WLX_KEY_BACKSPACE, 0));
    VR_ASSERT_VISIBLE(41, 50);
}
TEST(editor_request_range_rides_the_frames_edit) { vr_both(request_range_rides_the_frames_edit_case); }

// ============================================================================
// A request beside a gesture or a composition
// ============================================================================

// The request wins its frame; a thumb still held takes the view back on the
// next.
static void request_beside_a_held_thumb_case(WLX_Context *ctx) {
    vr_fill(1000);
    vr_idle(ctx);
    vr_idle(ctx);
    vr_mouse(ctx, 392, 8, true, true);
    vr_mouse(ctx, 392, 20, false, true);
    ASSERT_TRUE(ev_state(ctx)->caret.vbar.active);
    size_t dragged = vr_view.first_visible;
    ASSERT_TRUE(dragged > 0);
    vr_request.reveal = WLX_EDITOR_REVEAL_CENTER;
    vr_request.offset = 900 * VR_LINE;
    vr_mouse(ctx, 392, 20, false, true);
    VR_ASSERT_VISIBLE(896, 905);
    vr_mouse(ctx, 392, 20, false, true);
    ASSERT_EQ_INT((long)dragged, (long)vr_view.first_visible);
}
TEST(editor_request_beside_a_held_thumb) { vr_both(request_beside_a_held_thumb_case); }

TEST(editor_request_beside_a_held_horizontal_thumb) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    vr_reset(false);
    memset(vr_doc, 'x', 900);
    vr_len = 900;
    vr_doc[vr_len++] = '\n';
    size_t second = vr_len;
    for (int i = 0; i < 100; i++)
        vr_len += (size_t)snprintf(vr_doc + vr_len, 32, "line %04d abcde\n", i);
    vr_idle(&ctx);
    vr_idle(&ctx);
    vr_mouse(&ctx, 20, 92, true, true);
    vr_mouse(&ctx, 60, 92, false, true);
    ASSERT_TRUE(ev_state(&ctx)->hbar.active);
    ASSERT_TRUE(ev_state(&ctx)->scroll_x > 0.0f);
    vr_request.reveal = WLX_EDITOR_REVEAL_CENTER;
    vr_request.offset = second + 50 * VR_LINE;
    vr_mouse(&ctx, 60, 92, false, true);
    ASSERT_TRUE(vr_view.first_visible > 0);
    ASSERT_TRUE(vr_view.first_visible <= 51 && 51 <= vr_view.last_visible);
    ASSERT_EQ_F(0.0f, ev_state(&ctx)->scroll_x, 0.01f);
    wlx_context_destroy(&ctx);
}

// A drag-select ends with the request: the pointer, still held and moving,
// does not pull the caret back.
static void request_select_ends_a_drag_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    vr_mouse(ctx, 14, 9, true, true);
    vr_mouse(ctx, 60, 39, false, true);
    ASSERT_TRUE(vr_view.cursor != vr_view.anchor);
    vr_ask_select(5 * VR_LINE, 5 * VR_LINE + 4);
    vr_mouse(ctx, 60, 39, false, true);
    VR_ASSERT_SELECTION(5 * VR_LINE, 5 * VR_LINE + 4);
    vr_mouse(ctx, 60, 59, false, true);
    VR_ASSERT_SELECTION(5 * VR_LINE, 5 * VR_LINE + 4);
}
TEST(editor_request_select_ends_a_drag) { vr_both(request_select_ends_a_drag_case); }

static bool vr_compose(WLX_Context *ctx, const char *text, const char *preedit) {
    WLX_Input_State in = { .mouse_x = 200, .mouse_y = 50,
                           .preedit_cursor = -1, .preedit_sel_len = -1 };
    snprintf(in.text_input, sizeof(in.text_input), "%s", text);
    snprintf(in.preedit, sizeof(in.preedit), "%s", preedit);
    return vr_frame_input(ctx, &in);
}

// The caret is the input method's while it holds a string: the selection
// half does nothing. The reveal half scrolls. On the frame the string is
// committed the caret is free again, and the selection applies after the
// commit, its offsets moved by it; the view stays where it is.
static void request_beside_a_composition_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    vr_click(ctx, 5, 0);
    vr_compose(ctx, "", "ka");
    ASSERT_TRUE(wlx_text_composing(ctx));
    VR_ASSERT_SELECTION(7, 7);
    vr_ask_select(0, 4);
    vr_request.reveal = WLX_EDITOR_REVEAL_CENTER;
    vr_request.offset = 50 * VR_LINE + 2;
    ASSERT_FALSE(vr_compose(ctx, "", "ka"));
    ASSERT_TRUE(vr_request_is_clear());
    VR_ASSERT_SELECTION(7, 7);
    VR_ASSERT_VISIBLE(46, 55);
    vr_ask_select(4, 60 * VR_LINE);
    vr_compose(ctx, "KATA", "");
    ASSERT_TRUE(memcmp(vr_doc, "line KATA0000", 13) == 0);
    VR_ASSERT_SELECTION(4, 60 * VR_LINE + 2);
    VR_ASSERT_VISIBLE(46, 55);
    ASSERT_FALSE(wlx_text_composing(ctx));
    vr_key(ctx, WLX_KEY_Z, test_command_mod());
    ASSERT_TRUE(memcmp(vr_doc, "line 0000", 9) == 0);
}
TEST(editor_request_beside_a_composition) { vr_both(request_beside_a_composition_case); }

// The document replaced under a string the input method goes on holding: the
// caret is still its, and the text asked for is not typed over.
static void request_beside_a_composition_in_a_new_document_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    vr_click(ctx, 5, 0);
    vr_compose(ctx, "", "ka");
    vr_fill(90);
    vr_revision++;
    size_t len = vr_len;
    vr_ask_select(50 * VR_LINE, 50 * VR_LINE + 4);
    vr_compose(ctx, "", "ka");
    ASSERT_TRUE(wlx_text_composing(ctx));
    ASSERT_EQ_INT((long)len + 2, (long)vr_len);
    ASSERT_EQ_INT(0, (long)vr_view.line);
    ASSERT_TRUE(memcmp(vr_doc + 50 * VR_LINE + 2, "line 0050", 9) == 0);
}
TEST(editor_request_beside_a_composition_in_a_new_document) { vr_both(request_beside_a_composition_in_a_new_document_case); }

// Two more frames end a composition: the focus goes elsewhere, which keeps
// the string as text, and the application replaces the document under it.
static void request_as_a_composition_ends_case(WLX_Context *ctx) {
    for (int swap = 0; swap < 2; swap++) {
        vr_fill(100);
        vr_revision++;
        vr_idle(ctx);
        vr_click(ctx, 5, 0);
        vr_compose(ctx, "", "ka");
        ASSERT_TRUE(wlx_text_composing(ctx));
        if (swap) {
            vr_fill(90);
            vr_revision++;
        }
        vr_ask_select(50 * VR_LINE, 50 * VR_LINE + 4);
        if (swap) vr_compose(ctx, "", "");
        else vr_mouse(ctx, 900, 900, true, true);
        VR_ASSERT_SELECTION(50 * VR_LINE, 50 * VR_LINE + 4);
        ASSERT_FALSE(wlx_text_composing(ctx));
        ASSERT_EQ_INT(0, (long)vr_view.first_visible);
        ASSERT_TRUE(memcmp(vr_doc, swap ? "line 0000" : "line ka0000", swap ? 9 : 11) == 0);
        vr_idle(ctx);
        ASSERT_EQ_INT(0, (long)vr_view.first_visible);
    }
}
TEST(editor_request_as_a_composition_ends) { vr_both(request_as_a_composition_ends_case); }

// ============================================================================
// Once, and not before its call
// ============================================================================

// The view is the user's again on the next frame.
static void request_is_applied_once_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    vr_reveal(ctx, WLX_EDITOR_REVEAL_CENTER, 50 * VR_LINE);
    WLX_Input_State in = { .mouse_x = 200, .mouse_y = 50, .wheel_delta = -1.0f };
    vr_frame_input(ctx, &in);           // two rows
    VR_ASSERT_VISIBLE(48, 57);
    vr_idle(ctx);
    VR_ASSERT_VISIBLE(48, 57);
}
TEST(editor_request_is_applied_once) { vr_both(request_is_applied_once_case); }

static void request_waits_for_its_editor_case(WLX_Context *ctx) {
    vr_fill(100);
    vr_idle(ctx);
    vr_ask_select(50 * VR_LINE, 50 * VR_LINE);
    vr_request.reveal = WLX_EDITOR_REVEAL_CENTER;
    vr_request.offset = 50 * VR_LINE;
    WLX_Editor_Request asked = vr_request;

    // A frame that does not call the editor, then a call that is skipped.
    wlx_set_error_handler(ctx, vr_ignore_error, NULL);
    for (int skipped_call = 0; skipped_call < 2; skipped_call++) {
        WLX_Input_State in = {0};
        test_frame_begin_input(ctx, &in);
        wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
        if (skipped_call)
            (void)wlx_editor(ctx, NULL, NULL, 0, &vr_len, .request = &vr_request);
        wlx_layout_end(ctx);
        test_frame_end(ctx);
        ASSERT_TRUE(memcmp(&asked, &vr_request, sizeof(asked)) == 0);
    }

    vr_idle(ctx);
    ASSERT_TRUE(vr_request_is_clear());
    ASSERT_EQ_INT(50, (long)vr_view.line);
    VR_ASSERT_VISIBLE(46, 55);
}
TEST(editor_request_waits_for_its_editor) { vr_both(request_waits_for_its_editor_case); }

// Without width the editor has no text area: the view reads as not laid out,
// the selection applies, and the reveal stays in the request, moving with
// what is typed, until there is room.
static void request_waits_for_room_case(WLX_Context *ctx) {
    vr_watch_hit(ctx);
    size_t hit = vr_fill_hit(60, 400, 40, 300);
    vr_idle(ctx);
    vr_click(ctx, 0, 0);
    vr_width = 5.0f;
    vr_ask_select(7, 7);
    vr_request.reveal = WLX_EDITOR_REVEAL_CENTER;
    vr_request.offset = hit;
    vr_request.offset_end = hit + VR_HIT_LEN;
    for (int frame = 0; frame < 2; frame++) {
        vr_idle(ctx);
        ASSERT_EQ_INT(0, (long)vr_view.line_count);
        ASSERT_EQ_INT(7, (long)ev_state(ctx)->caret.cursor_pos);
        ASSERT_FALSE(vr_request.select);
        ASSERT_EQ_INT(WLX_EDITOR_REVEAL_CENTER, vr_request.reveal);
        ASSERT_EQ_INT((long)hit, (long)vr_request.offset);
        ASSERT_EQ_INT((long)hit + VR_HIT_LEN, (long)vr_request.offset_end);
    }
    ASSERT_TRUE(vr_type(ctx, "xyz"));
    ASSERT_EQ_INT((long)hit + 3, (long)vr_request.offset);
    ASSERT_EQ_INT((long)hit + 3 + VR_HIT_LEN, (long)vr_request.offset_end);
    vr_width = -1.0f;
    vr_idle(ctx);
    ASSERT_TRUE(vr_request_is_clear());
    ASSERT_TRUE(vr_hit_is_whole());
    ASSERT_EQ_INT(61, (long)vr_view.line_count);
    vr_idle(ctx);
    ASSERT_TRUE(vr_hit_is_whole());
}
TEST(editor_request_waits_for_room) { vr_both(request_waits_for_room_case); }

// A slot without height gives the editor one row, and the horizontal bar that
// its long line brings takes that: no room after all.
TEST(editor_request_waits_for_room_beside_the_bar) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    vr_reset(false);
    vr_watch_hit(&ctx);
    size_t hit = vr_fill_hit(60, 400, 40, 300);
    vr_height = 0.0f;
    vr_request.reveal = WLX_EDITOR_REVEAL_CENTER;
    vr_request.offset = hit;
    vr_request.offset_end = hit + VR_HIT_LEN;
    for (int frame = 0; frame < 2; frame++) {
        vr_idle(&ctx);
        ASSERT_EQ_INT(0, (long)vr_view.line_count);
        ASSERT_EQ_INT(WLX_EDITOR_REVEAL_CENTER, vr_request.reveal);
    }
    vr_height = 100.0f;
    vr_idle(&ctx);
    ASSERT_TRUE(vr_request_is_clear());
    ASSERT_TRUE(vr_hit_is_whole());
    wlx_context_destroy(&ctx);
}

// The line index could not grow: the view says the editor was not laid out
// instead of counting the lines it had room for, and the reveal waits for
// the frame that has the memory.
static void request_waits_for_memory_case(WLX_Context *ctx) {
    vr_fill(10);
    vr_idle(ctx);
    vr_fill(10000);
    vr_revision++;
    vr_ask_select(9000 * VR_LINE, 9000 * VR_LINE);
    vr_request.reveal = WLX_EDITOR_REVEAL_CENTER;
    vr_request.offset = 9000 * VR_LINE;
    for (int frame = 0; frame < 2; frame++) {
        test_realloc_limit = 20000;
        vr_idle(ctx);
        test_realloc_limit = SIZE_MAX;
        ASSERT_EQ_INT(0, (long)vr_view.line_count);
        ASSERT_EQ_INT(0, (long)vr_view.last_visible);
        ASSERT_EQ_INT(WLX_EDITOR_REVEAL_CENTER, vr_request.reveal);
        ASSERT_EQ_INT(9000 * VR_LINE, (long)vr_request.offset);
    }
    vr_idle(ctx);
    ASSERT_TRUE(vr_request_is_clear());
    ASSERT_EQ_INT(10001, (long)vr_view.line_count);
    ASSERT_EQ_INT(9000, (long)vr_view.line);
    VR_ASSERT_VISIBLE(8996, 9005);
}
TEST(editor_request_waits_for_memory) { vr_both(request_waits_for_memory_case); }

SUITE(editor_surface) {
    RUN_TEST(editor_view_reports_caret_and_selection);
    RUN_TEST(editor_view_includes_this_frames_edit);
    RUN_TEST(editor_view_stays_in_a_document_cut_short);
    RUN_TEST(editor_view_lies_on_a_cluster_boundary);
    RUN_TEST(editor_view_reports_visible_lines);
    RUN_TEST(editor_view_at_the_end_follows_the_height);
    RUN_TEST(editor_view_visible_lines_of_short_documents);
    RUN_TEST(editor_view_of_an_editor_without_height);
    RUN_TEST(editor_view_counts_hard_lines_not_rows);
    RUN_TEST(editor_view_is_zeroed_by_a_skipped_call);
    RUN_TEST(editor_view_leaves_the_frame_alone);
    RUN_TEST(editor_request_reveals_in_the_first_frame);
    RUN_TEST(editor_request_centers_in_the_first_frame);
    RUN_TEST(editor_request_reveals_at_the_document_ends);
    RUN_TEST(editor_request_center_holds_for_a_visible_row);
    RUN_TEST(editor_request_centers_a_row_of_a_wrapped_line);
    RUN_TEST(editor_request_is_exact_in_a_tall_document);
    RUN_TEST(editor_request_survives_an_editor_without_height);
    RUN_TEST(editor_request_reveals_deep_in_a_long_line);
    RUN_TEST(editor_caret_follow_goes_back_in_a_long_line);
    RUN_TEST(editor_request_shows_a_hit_deep_in_a_wrapped_line);
    RUN_TEST(editor_request_shows_the_hit_from_either_side);
    RUN_TEST(editor_request_places_a_range_sideways);
    RUN_TEST(editor_request_shows_the_lines_of_a_range);
    RUN_TEST(editor_request_shows_both_rows_of_a_broken_hit);
    RUN_TEST(editor_request_goes_back_in_a_long_line);
    RUN_TEST(editor_request_shows_a_hit_across_the_budget);
    RUN_TEST(editor_reveal_makes_room_for_a_new_horizontal_bar);
    RUN_TEST(editor_request_range_covers_whole_clusters);
    RUN_TEST(editor_request_select_leaves_the_view_alone);
    RUN_TEST(editor_request_go_to_then_arrow);
    RUN_TEST(editor_request_select_then_type_in_one_frame);
    RUN_TEST(editor_request_select_ends_a_typing_run);
    RUN_TEST(editor_request_select_is_clamped);
    RUN_TEST(editor_request_works_read_only_and_disabled);
    RUN_TEST(editor_request_offset_rides_the_frames_edit);
    RUN_TEST(editor_request_range_rides_the_frames_edit);
    RUN_TEST(editor_request_beside_a_held_thumb);
    RUN_TEST(editor_request_beside_a_held_horizontal_thumb);
    RUN_TEST(editor_request_select_ends_a_drag);
    RUN_TEST(editor_request_beside_a_composition);
    RUN_TEST(editor_request_beside_a_composition_in_a_new_document);
    RUN_TEST(editor_request_as_a_composition_ends);
    RUN_TEST(editor_request_is_applied_once);
    RUN_TEST(editor_request_waits_for_its_editor);
    RUN_TEST(editor_request_waits_for_room);
    RUN_TEST(editor_request_waits_for_room_beside_the_bar);
    RUN_TEST(editor_request_waits_for_memory);
}
