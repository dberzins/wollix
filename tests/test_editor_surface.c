// test_editor_surface.c - what an application reads from wlx_editor
// (.out_view: the caret, the selection, the caret's line, the line count
// and the visible lines).
//
// Geometry model (mock backend): glyph 5 px, line 10 px at font_size 10.
// Fixture: 400x100 context, content_padding 4, border 0 -> text band
// {9,4,..,92}: 9.2 rows, 74 characters a row when wrapped. Documents are
// vr_fill's lines of VR_LINE bytes, so a line's start is its number times
// VR_LINE, and one line is one row in either mode. Reuses ev_state and
// ev_index from fixtures/editor.h. Every frame of a test goes through
// vr_frame, since the editor's state is keyed by its call site.

#define VR_LINE 16
#define VR_CAP  32768

static bool     vr_wrap;
static bool     vr_read_only;
static bool     vr_disabled;
static bool     vr_no_options;   // leave the options unset
static float    vr_height;       // the editor's slot
static uint32_t vr_revision;
static bool     vr_focused;
static char     vr_doc[VR_CAP];
static size_t   vr_len;
static WLX_Editor_View vr_view;

static void vr_reset(bool wrap) {
    vr_wrap = wrap;
    vr_read_only = vr_disabled = vr_no_options = vr_focused = false;
    vr_height = 100.0f;
    vr_revision = 0;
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
    bool changed = wlx_editor_impl(ctx, NULL, vr_doc, sizeof(vr_doc), &vr_len,
        wlx_default_editor_opt(.content_padding = 4, .font_size = 10, .border_width = 0,
            .wrap = vr_wrap, .read_only = vr_read_only, .disabled = vr_disabled,
            .revision = vr_revision, .out_focused = &vr_focused,
            .out_view = vr_no_options ? NULL : &vr_view),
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

// An editor with no room is laid out: the document is known, and the view
// is where its anchor is.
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

// Reading the view draws nothing and moves nothing.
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

SUITE(editor_surface) {
    RUN_TEST(editor_view_reports_caret_and_selection);
    RUN_TEST(editor_view_includes_this_frames_edit);
    RUN_TEST(editor_view_stays_in_a_document_cut_short);
    RUN_TEST(editor_view_lies_on_a_cluster_boundary);
    RUN_TEST(editor_view_reports_visible_lines);
    RUN_TEST(editor_view_visible_lines_of_short_documents);
    RUN_TEST(editor_view_of_an_editor_without_height);
    RUN_TEST(editor_view_counts_hard_lines_not_rows);
    RUN_TEST(editor_view_is_zeroed_by_a_skipped_call);
    RUN_TEST(editor_view_leaves_the_frame_alone);
}
