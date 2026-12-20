// test_editor_wrap.c - wlx_editor wrapped mode, view path: rows drawn at
// the band width, row-space wheel scrolling (anchor first_line/first_row),
// the overflow probe for few heavily wrapped lines, top and bottom clamps
// (backfilled exact end), thumb drag with track-end-means-document-end,
// the thumb range ending at the bottom anchor (no sticking at the track
// end), wrap toggling carrying the anchor, anchor row clamping on document
// change, and first-row-only gutter numbering.
//
// Geometry model (mock backend): char width = font_size/2 = 5 px at
// font_size 10, line height 10. Fixture: 400x100 context, content_padding
// 4, border 0 -> input_rect {4,4,392,92}, band {9,4,383,92} before strips;
// the vertical strip narrows the band to 373 (74 chars per wrapped row).
// Reuses the ev_* fixture from test_editor_view.c.


static bool ew_frame_wheel(WLX_Context *ctx, char *buf, size_t cap, size_t *len, uint32_t rev,
                           float wheel) {
    return ew_frame_full(ctx, buf, cap, len, rev, true, false, 200, 50, false, false, wheel);
}

// Fill buf with one long line of n_a 'a' bytes, a newline, "xy", a newline,
// then extra short lines.
static size_t ew_fill_long_first(char *buf, size_t cap, size_t n_a, size_t extra_lines) {
    size_t off = 0;
    for (size_t i = 0; i < n_a && off + 1 < cap; i++) buf[off++] = 'a';
    buf[off++] = '\n';
    buf[off++] = 'x';
    buf[off++] = 'y';
    buf[off++] = '\n';
    for (size_t i = 0; i < extra_lines && off + 4 < cap; i++) {
        buf[off++] = 'l';
        buf[off++] = (char)('0' + (i / 10) % 10);
        buf[off++] = (char)('0' + i % 10);
        buf[off++] = '\n';
    }
    buf[off] = '\0';
    return off;
}

// ============================================================================
// Wrapped rows render at the band width
// ============================================================================

TEST(editor_wrap_draws_band_wide_rows) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ctx.backend.draw_text = _ev_capture_draw_text;

    // 200 'a's wrap into 3 rows at ~74 chars per row, then "xy".
    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 0);

    _ev_reset_captures();
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);

    // Rows stack at x = band.x, successive y (band.y = 4, line_h 10); the
    // wrapped line yields three rows and "xy" follows on the fourth.
    ASSERT_TRUE(_ev_capture_count >= 4);
    for (int i = 0; i < 4; i++) {
        ASSERT_EQ_F(_ev_captures[i].x, 9.0f, 0.01f);
        ASSERT_EQ_F(_ev_captures[i].y, 4.0f + 10.0f * (float)i, 0.01f);
    }
    ASSERT_TRUE(strcmp(_ev_captures[3].text, "xy") == 0);
    // No row measures wider than the band in characters.
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(strlen(_ev_captures[i].text) <= 76);
        ASSERT_TRUE(_ev_captures[i].text[0] == 'a');
    }

    wlx_context_destroy(&ctx);
}

// ============================================================================
// Wheel moves visual rows, crossing hard line boundaries
// ============================================================================

TEST(editor_wrap_wheel_scrolls_rows_not_lines) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    // Line 0 wraps into 3 rows; then "xy" and 20 short lines.
    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 20);

    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);

    // One notch = 20 px = 2 rows: stays inside the wrapped line.
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -1.0f);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(2, (long)state->first_row);

    // Two more notches = 4 rows: row 3 of line 0 does not exist (3 rows),
    // so the anchor walks into the following hard lines.
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -2.0f);
    ASSERT_EQ_INT(4, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);

    // Back up 5 rows: 4 line starts back, then one wrapped row up ends on
    // the long line's last row.
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, 2.5f);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(1, (long)state->first_row);

    wlx_context_destroy(&ctx);
}

// ============================================================================
// Overflow probe: few hard lines, many rows
// ============================================================================

TEST(editor_wrap_overflow_probe_detects_heavy_wrapping) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    // Three 300-char lines: 4 rows each at ~74 chars per row - 12 rows in a
    // 9-row band while the hard line count (4 with the trailing empty
    // line) stays under it, so only the probe can see the overflow.
    static char buf[1024];
    size_t off = 0;
    for (int l = 0; l < 3; l++) {
        for (int i = 0; i < 300; i++) buf[off++] = (char)('a' + l);
        buf[off++] = '\n';
    }
    buf[off] = '\0';
    size_t len = off;

    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // The wheel is consumed and moves rows: overflow was detected.
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -1.0f);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(2, (long)state->first_row);

    wlx_context_destroy(&ctx);
}

TEST(editor_wrap_no_overflow_leaves_anchor_alone) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[64];
    size_t len = ev_fill_lines(buf, sizeof(buf), 3);

    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -1.0f);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);
    ASSERT_EQ_F(state->y_frac, 0.0f, 0.001f);

    wlx_context_destroy(&ctx);
}

// ============================================================================
// A scrolled view whose text no longer overflows: no bar on the first frame
// ============================================================================

// The frame's first clip is the editor's band; a rect drawn at the track's
// right edge (x >= 385 in the fixture) is the vertical thumb.
static WLX_Rect ew_band;
static bool ew_band_seen;
static void ew_keep_band(WLX_Rect r, void *user) {
    (void)user;
    if (!ew_band_seen) { ew_band = r; ew_band_seen = true; }
}
static void ew_watch(WLX_Context *ctx) {
    ctx->backend.begin_scissor = ew_keep_band;
    ctx->backend.draw_rect = _ev_capture_draw_rect;
}
static void ew_watch_reset(void) {
    ew_band_seen = false;
    _ev_reset_rects();
}
static bool ew_thumb_drawn(void) {
    for (int i = 0; i < _ev_rect_count; i++) {
        if (_ev_rects[i].r.x >= 385.0f && _ev_rects[i].r.w > 0.0f && _ev_rects[i].r.h > 0.0f) return true;
    }
    return false;
}

// Asserts the next frame of buf draws no thumb and the band at full width.
#define EW_ASSERT_FITS_AT_ONCE(ctx, buf, len, rev) do {                     \
        ew_watch_reset();                                                   \
        ew_frame((ctx), (buf), sizeof(buf), &(len), (rev));                 \
        ASSERT_FALSE(ew_thumb_drawn());                                     \
        ASSERT_EQ_F(ew_band.w, 383.0f, 0.01f);                              \
    } while (0)

TEST(editor_wrap_text_replaced_under_a_scrolled_view_fits_at_once) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ew_watch(&ctx);
    static char buf[1024];
    size_t len = ev_fill_lines(buf, sizeof(buf), 60);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -100.0f);
    ew_watch_reset();
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    ASSERT_TRUE(ew_thumb_drawn());
    ASSERT_TRUE(ev_state(&ctx)->first_line > 0);

    len = (size_t)snprintf(buf, sizeof(buf), "hello");
    EW_ASSERT_FITS_AT_ONCE(&ctx, buf, len, 1);
    wlx_context_destroy(&ctx);
}

// The anchor line still exists after the change, and the rest now fits.
TEST(editor_wrap_text_shrunk_under_a_scrolled_view_fits_at_once) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ew_watch(&ctx);
    static char buf[1024];
    size_t len = ev_fill_lines(buf, sizeof(buf), 60);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -1.5f);
    ASSERT_EQ_INT(3, (long)ev_state(&ctx)->first_line);

    len = ev_fill_lines(buf, sizeof(buf), 5);
    EW_ASSERT_FITS_AT_ONCE(&ctx, buf, len, 1);
    wlx_context_destroy(&ctx);
}

// One wrapped paragraph made shorter: the line count stays at one.
TEST(editor_wrap_paragraph_shortened_under_a_scrolled_view_fits_at_once) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ew_watch(&ctx);
    static char buf[4096];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 2000, 0);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -100.0f);
    ASSERT_TRUE(ev_state(&ctx)->first_row > 0 || ev_state(&ctx)->first_line > 0);

    len = ew_fill_long_first(buf, sizeof(buf), 300, 0);
    EW_ASSERT_FITS_AT_ONCE(&ctx, buf, len, 1);
    wlx_context_destroy(&ctx);
}

// The widget's own edit deletes lines until the rest fits: select all, then
// Backspace, with the view scrolled to the end.
static void ew_key_frame(WLX_Context *ctx, char *buf, size_t cap, size_t *len,
                         WLX_Key_Code key, uint32_t mods) {
    bool pressed[WLX_KEY_COUNT] = {0};
    pressed[key] = true;
    test_frame_begin_full(ctx, 200, 50, false, false, 0.0f, pressed, pressed, NULL, mods, NULL);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    (void)ew_editor(ctx, buf, cap, len, 0, true, false);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

TEST(editor_wrap_lines_deleted_under_a_scrolled_view_fit_at_once) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ew_watch(&ctx);
    static char buf[1024];
    size_t len = ev_fill_lines(buf, sizeof(buf), 30);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 200, 50, true, true, 0.0f);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 200, 50, false, false, 0.0f);
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -100.0f);
    ASSERT_TRUE(ev_state(&ctx)->first_line > 0);
    ew_key_frame(&ctx, buf, sizeof(buf), &len, WLX_KEY_A, test_command_mod());

    ew_watch_reset();
    ew_key_frame(&ctx, buf, sizeof(buf), &len, WLX_KEY_BACKSPACE, 0);
    ASSERT_EQ_INT(0, (long)len);
    ASSERT_FALSE(ew_thumb_drawn());
    ASSERT_EQ_F(ew_band.w, 383.0f, 0.01f);
    wlx_context_destroy(&ctx);
}

// The band grows under a scrolled view until the text fits.
TEST(editor_wrap_band_grown_under_a_scrolled_view_fits_at_once) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ew_watch(&ctx);
    static char buf[1024];
    size_t len = ev_fill_lines(buf, sizeof(buf), 15);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -100.0f);
    ASSERT_TRUE(ev_state(&ctx)->first_line > 0);

    ctx.rect.h = 300.0f;
    ew_watch_reset();
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    ASSERT_FALSE(ew_thumb_drawn());
    ASSERT_EQ_F(ew_band.w, 383.0f, 0.01f);
    wlx_context_destroy(&ctx);
}

// Typing and deleting in a scrolled paragraph keep the cheap answer: the
// overflow probe, which lays out the top of the document, does not run for a
// keystroke.
TEST(editor_wrap_typing_while_scrolled_asks_no_probe) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ew_watch(&ctx);
    static char buf[4096];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 2000, 0);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 200, 50, true, true, 0.0f);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 200, 50, false, false, 0.0f);
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -100.0f);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state->first_row > 0 || state->first_line > 0);

    size_t before = len;
    test_frame_begin_full(&ctx, 200, 50, false, false, 0.0f, NULL, NULL, NULL, 0, "z");
    wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    (void)ew_editor(&ctx, buf, sizeof(buf), &len, 0, true, false);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    ASSERT_TRUE(len == before + 1);
    ASSERT_FALSE(state->overflow_valid);

    ew_key_frame(&ctx, buf, sizeof(buf), &len, WLX_KEY_BACKSPACE, 0);
    ASSERT_TRUE(len == before);
    ASSERT_FALSE(state->overflow_valid);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Clamps: the top stops at (0,0,0), the bottom backfills the exact end
// ============================================================================

TEST(editor_wrap_bottom_clamp_lands_exact_end) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    // 30 one-row lines plus the trailing empty line = 31 rows; the band
    // shows 9.2 rows, so the bottom anchor backfills ceil(9.2) = 10 rows
    // from the end: anchor line 21, fraction 0.8 of a row cut off above.
    static char buf[256];
    size_t len = ev_fill_lines(buf, sizeof(buf), 30);

    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Wheel far past the end in one gesture.
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -100.0f);
    ASSERT_EQ_INT(21, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);
    ASSERT_EQ_F(state->y_frac, 0.8f, 0.01f);

    // And back up past the start.
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, 100.0f);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);
    ASSERT_EQ_F(state->y_frac, 0.0f, 0.001f);

    wlx_context_destroy(&ctx);
}

TEST(editor_wrap_thumb_drag_to_track_end_reaches_document_end) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[256];
    size_t len = ev_fill_lines(buf, sizeof(buf), 30);

    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Press on the thumb (top of the track at anchor 0), then drag far
    // below the track: the position clamps to the track end, which always
    // means the document end - the same backfilled anchor as the wheel
    // clamp.
    float sb_w = ctx.theme->scrollbar.width > 0.0f ? ctx.theme->scrollbar.width : 10.0f;
    WLX_Rect thumb = wlx_scrollbar_rect((WLX_Rect){ 4, 4, 392, 92 }, 310.0f, 0.0f, sb_w);
    int tx = (int)(thumb.x + thumb.w * 0.5f);
    int ty = (int)(thumb.y + thumb.h * 0.5f);

    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, tx, ty, true, true, 0.0f);
    ASSERT_TRUE(state->caret.vbar.active);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, tx, 500, true, false, 0.0f);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, tx, 500, false, false, 0.0f);

    ASSERT_EQ_INT(21, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);
    ASSERT_EQ_F(state->y_frac, 0.8f, 0.01f);

    wlx_context_destroy(&ctx);
}

// The vertical thumb among the captured rects: strip-wide at the track's
// right edge and shorter than the track.
static bool _ew_find_vthumb(WLX_Context *ctx, WLX_Rect *out) {
    float sb_w = ctx->theme->scrollbar.width > 0.0f ? ctx->theme->scrollbar.width : 10.0f;
    float x = 4.0f + 392.0f - sb_w;
    for (int i = 0; i < _ev_rect_count; i++) {
        WLX_Rect g = _ev_rects[i].r;
        if (fabsf(g.x - x) <= 0.01f && fabsf(g.w - sb_w) <= 0.01f && g.h < 92.0f) {
            if (out != NULL) *out = g;
            return true;
        }
    }
    return false;
}

// Heavily wrapped rows: the thumb range ends at the bottom anchor's pseudo
// scroll, so the thumb leaves the track end on the first rows scrolled
// back up and moves strictly up on every notch after. With the range
// ending at line_count * line_h - band.h (28 here) the thumb reached the
// track end at line 2.8 of 12 and sat there while the view scrolled up
// through the last nine lines.
TEST(editor_wrap_thumb_tracks_rows_near_document_end) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ctx.backend.draw_rect = _ev_capture_draw_rect;

    // 12 lines of 200 'a's: three rows each (74 + 74 + 52) at the 373 px
    // band, 36 rows against the 92 px band (need = 10 rows). The bottom
    // anchor fills 10 rows backward from the last row: line 8 row 2,
    // y_frac 0.8, pseudo scroll (8 + 2.8/3) * 10.
    static char buf[4096];
    size_t len = 0;
    for (int l = 0; l < 12; l++) {
        if (l > 0) buf[len++] = '\n';
        for (int i = 0; i < 200; i++) buf[len++] = 'a';
    }
    buf[len] = '\0';

    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    float sb_w = ctx.theme->scrollbar.width > 0.0f ? ctx.theme->scrollbar.width : 10.0f;
    WLX_Rect track = { 4, 4, 392, 92 };
    float bottom = (8.0f + (2.0f + 0.8f) / 3.0f) * 10.0f;
    float content_h = bottom + 92.0f;

    // Wheel far past the end: the backfilled bottom anchor, thumb at the
    // track end.
    _ev_reset_rects();
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -100.0f);
    ASSERT_EQ_INT(8, (long)state->first_line);
    ASSERT_EQ_INT(2, (long)state->first_row);
    ASSERT_EQ_F(state->y_frac, 0.8f, 0.01f);
    WLX_Rect end_thumb = wlx_scrollbar_rect(track, content_h, bottom, sb_w);
    ASSERT_TRUE(_ev_rect_captured(end_thumb, 0.05f));
    ASSERT_EQ_F(end_thumb.y + end_thumb.h, track.y + track.h, 0.01f);

    // One notch up (two rows): anchor (8, 0, 0.8), pseudo (8 + 0.8/3) * 10
    // - the thumb leaves the track end right away.
    _ev_reset_rects();
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, 1.0f);
    ASSERT_EQ_INT(8, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);
    ASSERT_EQ_F(state->y_frac, 0.8f, 0.01f);
    WLX_Rect up_thumb = wlx_scrollbar_rect(track, content_h,
        (8.0f + 0.8f / 3.0f) * 10.0f, sb_w);
    ASSERT_TRUE(_ev_rect_captured(up_thumb, 0.05f));
    ASSERT_TRUE(up_thumb.y + up_thumb.h < track.y + track.h - 1.0f);

    // Every further notch moves the thumb strictly up until the top.
    float prev_y = up_thumb.y;
    for (int i = 0; i < 16; i++) {
        _ev_reset_rects();
        ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, 1.0f);
        WLX_Rect thumb = {0};
        ASSERT_TRUE(_ew_find_vthumb(&ctx, &thumb));
        if (state->first_line == 0 && state->first_row == 0 && state->y_frac <= 0.0f) {
            ASSERT_EQ_F(thumb.y, track.y, 0.01f);
            break;
        }
        ASSERT_TRUE(thumb.y < prev_y - 0.5f);
        prev_y = thumb.y;
    }
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_F(state->y_frac, 0.0f, 0.001f);

    wlx_context_destroy(&ctx);
}

// ============================================================================
// Mode transitions carry the anchor and reset the foreign-mode state
// ============================================================================

TEST(editor_wrap_toggle_carries_anchor_and_resets) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 20);

    // Scroll two wrapped rows in.
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -1.0f);
    ASSERT_EQ_INT(2, (long)state->first_row);
    state->caret.preferred_x = 33.0f;
    state->caret.preferred_x_valid = true;

    // Leaving wrap zeroes the row and drops the sticky column; the anchor
    // line survives.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, false, false, 200, 50, false, false, 0.0f);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);
    ASSERT_FALSE(state->caret.preferred_x_valid);

    // Scroll sideways in no-wrap mode, then re-enter wrap: scroll_x resets.
    state->scroll_x = 120.0f;
    state->caret.preferred_x_valid = true;
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    ASSERT_EQ_F(state->scroll_x, 0.0f, 0.001f);
    ASSERT_FALSE(state->caret.preferred_x_valid);

    wlx_context_destroy(&ctx);
}

// ============================================================================
// Anchor row clamps when the document changes under the anchor
// ============================================================================

TEST(editor_wrap_anchor_row_clamps_on_document_change) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 20);

    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -1.0f);
    ASSERT_EQ_INT(2, (long)state->first_row);

    // The long first line shrinks to one row (external mutation, revision
    // bump): the anchor row must clamp inside the line's new row count.
    len = ev_fill_lines(buf, sizeof(buf), 30);
    ew_frame(&ctx, buf, sizeof(buf), &len, 1);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);

    wlx_context_destroy(&ctx);
}

// ============================================================================
// Gutter numbers only the first row of each hard line
// ============================================================================

TEST(editor_wrap_gutter_numbers_first_rows_only) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ctx.backend.draw_text = _ev_capture_draw_text;

    // Line 1 wraps into 3 rows, line 2 is "xy", line 3 is the trailing
    // empty line: the gutter draws "1", "2", "3" exactly once each.
    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 0);

    _ev_reset_captures();
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, true, 200, 50, false, false, 0.0f);

    int ones = 0, twos = 0, threes = 0;
    for (int i = 0; i < _ev_capture_count; i++) {
        if (strcmp(_ev_captures[i].text, "1") == 0) ones++;
        if (strcmp(_ev_captures[i].text, "2") == 0) twos++;
        if (strcmp(_ev_captures[i].text, "3") == 0) threes++;
    }
    ASSERT_EQ_INT(1, ones);
    ASSERT_EQ_INT(1, twos);
    ASSERT_EQ_INT(1, threes);

    wlx_context_destroy(&ctx);
}

// ============================================================================
// Caret in rows: click, UP/DOWN across rows and line boundaries, paging
// ============================================================================

static bool ew_frame_key(WLX_Context *ctx, char *buf, size_t cap, size_t *len,
                         WLX_Key_Code key, uint32_t mods) {
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[key] = true;
    test_frame_begin_full(ctx, 200, 50, false, false, 0.0f, NULL, keys_pressed,
        NULL, mods, NULL);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    bool focused = ew_editor(ctx, buf, cap, len, 0, true, false);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return focused;
}

TEST(editor_wrap_click_and_vertical_motion_step_rows) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    // Line 0 wraps into 3 rows; enough extra lines for vertical overflow.
    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 20);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Click on row 0, column 2 (band x 9 + 11 px -> boundary midpoint puts
    // the caret at offset 2), which also focuses the editor.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 8, true, true, 0.0f);
    ASSERT_EQ_INT(2, (long)state->caret.cursor_pos);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 8, false, false, 0.0f);

    // DOWN moves one visual row inside the same hard line, keeping the
    // column; a second DOWN repeats it. The row width in characters is
    // unknown here, but both steps must advance by exactly one row:
    // c1 = width + 2, c2 = 2 * width + 2 -> c2 - c1 == c1 - 2.
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_DOWN, 0);
    size_t c1 = state->caret.cursor_pos;
    ASSERT_TRUE(c1 > 2 && c1 < 200);
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_DOWN, 0);
    size_t c2 = state->caret.cursor_pos;
    ASSERT_EQ_INT((long)(c1 - 2), (long)(c2 - c1));

    // UP twice returns to the click position.
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_UP, 0);
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_UP, 0);
    ASSERT_EQ_INT(2, (long)state->caret.cursor_pos);

    wlx_context_destroy(&ctx);
}

TEST(editor_wrap_vertical_motion_crosses_line_boundaries) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 20);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Click at the start of the "xy" row (row 3: the long line holds rows
    // 0-2): caret lands on the line start, offset 201.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 10, 38, true, true, 0.0f);
    ASSERT_EQ_INT(201, (long)state->caret.cursor_pos);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 10, 38, false, false, 0.0f);

    // UP lands on the long line's LAST row (not its start), at column 0 of
    // that row: an offset strictly inside the line, past two full rows.
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_UP, 0);
    size_t on_last_row = state->caret.cursor_pos;
    ASSERT_TRUE(on_last_row > 100 && on_last_row < 200);

    // DOWN returns to the "xy" line start.
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_DOWN, 0);
    ASSERT_EQ_INT(201, (long)state->caret.cursor_pos);

    wlx_context_destroy(&ctx);
}

TEST(editor_wrap_page_keys_step_band_rows) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[256];
    size_t len = ev_fill_lines(buf, sizeof(buf), 30);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Focus at the document start.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 10, 8, true, true, 0.0f);
    ASSERT_EQ_INT(0, (long)state->caret.cursor_pos);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 10, 8, false, false, 0.0f);

    // One-row lines: PageDown steps the caret a band of rows (92 px / 10),
    // 9 lines of 4 bytes each.
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_PAGE_DOWN, 0);
    ASSERT_EQ_INT(36, (long)state->caret.cursor_pos);
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_PAGE_UP, 0);
    ASSERT_EQ_INT(0, (long)state->caret.cursor_pos);

    wlx_context_destroy(&ctx);
}

// ============================================================================
// Caret-follow: near moves scroll by rows, far jumps re-anchor exactly
// ============================================================================

TEST(editor_wrap_ctrl_end_bottom_aligns_and_home_returns) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[256];
    size_t len = ev_fill_lines(buf, sizeof(buf), 30);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Focus, then Ctrl+End: the caret jumps to the document end and the
    // view bottom-aligns through the backward fill - the same anchor the
    // bottom clamp derives: line 21, fraction 0.8.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 10, 8, true, true, 0.0f);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 10, 8, false, false, 0.0f);
    uint32_t command = 0;
#if defined(__APPLE__)
    command = WLX_MOD_SUPER;
#else
    command = WLX_MOD_CTRL;
#endif
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_END, command);
    ASSERT_EQ_INT((long)len, (long)state->caret.cursor_pos);
    ASSERT_EQ_INT(21, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);
    ASSERT_EQ_F(state->y_frac, 0.8f, 0.01f);

    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_HOME, command);
    ASSERT_EQ_INT(0, (long)state->caret.cursor_pos);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);
    ASSERT_EQ_F(state->y_frac, 0.0f, 0.001f);

    wlx_context_destroy(&ctx);
}

// A document a fraction of a row taller than the band bottom-anchors on
// its own first row: 10 lines of 10 px in a 92 px band anchor at (0, 0,
// 0.8). Ctrl+Home then lands the caret on the anchor row itself, which
// the follow took for visible (the row matched; y_frac was ignored) - the
// first line stayed cut off and no key scrolled it back. Up onto the same
// row from below must reveal it too.
TEST(editor_wrap_home_reveals_partly_hidden_first_row) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[256];
    size_t len = ev_fill_lines(buf, sizeof(buf), 9); // 10 lines
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 10, 8, true, true, 0.0f);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 10, 8, false, false, 0.0f);
    uint32_t command = test_command_mod();

    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_END, command);
    ASSERT_EQ_INT((long)len, (long)state->caret.cursor_pos);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);
    ASSERT_EQ_F(state->y_frac, 0.8f, 0.01f);

    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_HOME, command);
    ASSERT_EQ_INT(0, (long)state->caret.cursor_pos);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);
    ASSERT_EQ_F(state->y_frac, 0.0f, 0.001f);
    // The settled view holds: the next frame's build keeps the top.
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    ASSERT_EQ_F(state->y_frac, 0.0f, 0.001f);

    // Back to the end, then Up line by line: the caret's arrival on line
    // 0 reveals the row; the rows below it never scroll the view.
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_END, command);
    ASSERT_EQ_F(state->y_frac, 0.8f, 0.01f);
    for (int i = 0; i < 8; i++) {
        ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_UP, 0);
        ASSERT_EQ_F(state->y_frac, 0.8f, 0.01f);
    }
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_UP, 0);
    ASSERT_TRUE(state->caret.cursor_pos <= 3);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);
    ASSERT_EQ_F(state->y_frac, 0.0f, 0.001f);

    wlx_context_destroy(&ctx);
}

TEST(editor_wrap_drag_select_auto_scrolls_rows) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 20);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Press on row 0 column 2, then hold the pointer below the band: the
    // view scrolls down by rows while the selection grows toward it.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 8, true, true, 0.0f);
    size_t anchor = state->caret.selection_anchor;
    ASSERT_EQ_INT(2, (long)anchor);

    for (int i = 0; i < 10; i++) {
        ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 200, true, false, 0.0f);
    }
    ASSERT_TRUE(state->first_line > 0 || state->first_row > 0);
    ASSERT_EQ_INT((long)anchor, (long)state->caret.selection_anchor);
    ASSERT_TRUE(state->caret.cursor_pos > 201);
    ASSERT_TRUE(state->caret.mouse_selecting);

    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 200, false, false, 0.0f);
    ASSERT_FALSE(state->caret.mouse_selecting);

    wlx_context_destroy(&ctx);
}

// ============================================================================
// Caret draw: on its row's y, only when the row is inside the window
// ============================================================================

#define EW_MAX_LINES_CAP_ 16
static struct { float x; float y0; float y1; } _ew_lines[EW_MAX_LINES_CAP_];
static int _ew_line_count = 0;

static void _ew_capture_draw_line(float x1, float y1, float x2, float y2, float thick,
                                  WLX_Color c, void *user) {
    (void)user;
    (void)thick; (void)c;
    if (_ew_line_count < EW_MAX_LINES_CAP_) {
        _ew_lines[_ew_line_count].x = x1;
        _ew_lines[_ew_line_count].y0 = y1;
        _ew_lines[_ew_line_count].y1 = y2;
        (void)x2;
        _ew_line_count++;
    }
}

TEST(editor_wrap_caret_draws_on_its_row) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ctx.backend.draw_line = _ew_capture_draw_line;

    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 20);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Click row 0 column 2, DOWN to row 1: the caret line must draw inside
    // the second row's y band (14..24) at the sticky column x (band 9 +
    // 10 px prefix + cursor padding).
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 8, true, true, 0.0f);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 8, false, false, 0.0f);
    _ew_line_count = 0;
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_DOWN, 0);

    ASSERT_TRUE(_ew_line_count >= 1);
    bool found = false;
    for (int i = 0; i < _ew_line_count; i++) {
        if (_ew_lines[i].y0 >= 14.0f && _ew_lines[i].y1 <= 24.0f
            && _ew_lines[i].x > 9.0f && _ew_lines[i].x < 30.0f) found = true;
    }
    ASSERT_TRUE(found);

    wlx_context_destroy(&ctx);
}

// ============================================================================
// Editing under wrap: reflow, splits, select-all replace,
// and mode toggles with live state (offsets are mode-independent)
// ============================================================================

static bool ew_frame_text(WLX_Context *ctx, char *buf, size_t cap, size_t *len,
                          const char *text) {
    test_frame_begin_full(ctx, 200, 50, false, false, 0.0f, NULL, NULL, NULL, 0, text);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    bool focused = ew_editor(ctx, buf, cap, len, 0, true, false);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return focused;
}

// Hold the pointer `overshoot` px past the band (y 4 to 96) for 30
// stepping frames of a drag through a long document, at frame time `dt`,
// and return how many lines the view moved. Upward, the press lands mid
// band after Ctrl+End, so the anchor row is partly hidden as the drag
// begins; downward, it starts from the top.
static float _ew_dt = 1.0f / 60.0f;
static float _ew_frame_time(void *user) { (void)user; return _ew_dt; }

static long ew_drag_lines(bool down, int overshoot, float dt) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ctx.backend.get_frame_time = _ew_frame_time;
    _ew_dt = 1.0f / 60.0f;
    static char buf[4096];
    size_t len = ev_fill_lines(buf, sizeof(buf), 300);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 8, true, true, 0.0f);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 8, false, false, 0.0f);
    if (!down) {
        ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_END, test_command_mod());
        ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    }
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 50, true, true, 0.0f);
    long start = (long)state->first_line;
    _ew_dt = dt;
    int hold_y = down ? 96 + overshoot : 4 - overshoot;
    // The first frame past the edge steps nothing; 30 frames step after it.
    for (int i = 0; i < 31; i++) {
        ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, hold_y,
                      true, false, 0.0f);
    }
    long moved = (long)state->first_line - start;
    wlx_context_destroy(&ctx);
    return moved < 0 ? -moved : moved;
}

static long ew_upward_drag_lines(int overshoot) {
    return ew_drag_lines(false, overshoot, 1.0f / 60.0f);
}

// The speed of a drag's auto-scroll follows how far past the band the
// pointer is held: 15 px a second per px of overshoot, so with 10 px rows
// and 1/60 s frames, 1, 4 and 20 px move about 0, 3 and 15 rows in 30
// frames. An upward drag keeps the caret on the partly hidden anchor row,
// which a keyboard move there reveals; done on a drag frame, that snapped
// the fraction away and the view moved a whole row every frame (30 rows at
// any overshoot).
TEST(editor_wrap_upward_drag_speed_follows_the_overshoot) {
    long slow = ew_upward_drag_lines(1);
    long mid = ew_upward_drag_lines(4);
    long fast = ew_upward_drag_lines(20);
    ASSERT_TRUE(slow <= 1);
    ASSERT_TRUE(mid >= 2 && mid <= 4);
    ASSERT_TRUE(fast >= 13 && fast <= 17);
}

// Downward too: the drag's hit sits on the partly visible bottom row, and
// revealing that row on every drag frame stepped a whole row a frame (30
// rows at any overshoot, and at a frame time of 0). The drag owns the view
// while it scrolls; with no time passing, nothing moves either way.
TEST(editor_wrap_downward_drag_speed_follows_the_overshoot) {
    long slow = ew_drag_lines(true, 1, 1.0f / 60.0f);
    long mid = ew_drag_lines(true, 4, 1.0f / 60.0f);
    long fast = ew_drag_lines(true, 20, 1.0f / 60.0f);
    ASSERT_TRUE(slow <= 1);
    ASSERT_TRUE(mid >= 2 && mid <= 4);
    ASSERT_TRUE(fast >= 13 && fast <= 17);
    ASSERT_EQ_INT(0, ew_drag_lines(true, 20, 0.0f));
    ASSERT_EQ_INT(0, ew_drag_lines(false, 20, 0.0f));
}

// A band shorter than one row (8 px of a 10 px row) cannot show the caret's
// row whole. The follow shows the top of the caret's row and stops there.
// It used to alternate between that and bottom-aligning the row, moving
// the text 2 px on every keystroke and arrow key.
TEST(editor_wrap_band_shorter_than_a_row_holds_still) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 16);
    static char buf[256] = "hello world\nsecond\nthird\n";
    size_t len = strlen(buf);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 30, 8, true, true, 0.0f);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 30, 8, false, false, 0.0f);
    ASSERT_EQ_F(0.0f, state->y_frac, 0.0f);
    const char *typed[] = { "a", "b", "c", "d", "e", "f" };
    for (int i = 0; i < 6; i++) {
        ew_frame_text(&ctx, buf, sizeof(buf), &len, typed[i]);
        ASSERT_EQ_INT(0, (long)state->first_line);
        ASSERT_EQ_INT(0, (long)state->first_row);
        ASSERT_EQ_F(0.0f, state->y_frac, 0.0f);
    }
    for (int i = 0; i < 4; i++) {
        ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_RIGHT, 0);
        ASSERT_EQ_F(0.0f, state->y_frac, 0.0f);
    }
    // Down onto the next line shows that row's top.
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_DOWN, 0);
    ASSERT_EQ_INT(1, (long)state->first_line);
    ASSERT_EQ_F(0.0f, state->y_frac, 0.0f);
    wlx_context_destroy(&ctx);
}


TEST(editor_wrap_typing_inserts_at_row_caret) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 20);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Click row 0 column 2, type one character: it lands at offset 2 and
    // the caret advances with it.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 8, true, true, 0.0f);
    ASSERT_EQ_INT(2, (long)state->caret.cursor_pos);
    size_t before = len;
    ew_frame_text(&ctx, buf, sizeof(buf), &len, "Z");
    ASSERT_EQ_INT((long)(before + 1), (long)len);
    ASSERT_TRUE(buf[2] == 'Z');
    ASSERT_EQ_INT(3, (long)state->caret.cursor_pos);

    wlx_context_destroy(&ctx);
}

TEST(editor_wrap_enter_splits_wrapped_line) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 20);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    WLX_Line_Index *idx = ev_index(&ctx);
    ASSERT_TRUE(state != NULL && idx != NULL);
    size_t lines_before = idx->count;

    // Caret one row down (row 1 start region), then Enter: the wrapped
    // line splits into two hard lines and the index grows by one.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 10, 18, true, true, 0.0f);
    size_t at = state->caret.cursor_pos;
    ASSERT_TRUE(at > 2 && at < 200);
    size_t before = len;
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_ENTER, 0);
    ASSERT_EQ_INT((long)(before + 1), (long)len);
    ASSERT_TRUE(buf[at] == '\n');
    ASSERT_EQ_INT((long)(at + 1), (long)state->caret.cursor_pos);
    ASSERT_EQ_INT((long)(lines_before + 1), (long)idx->count);

    wlx_context_destroy(&ctx);
}

TEST(editor_wrap_select_all_replace_clamps_anchor) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[256];
    size_t len = ev_fill_lines(buf, sizeof(buf), 30);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    WLX_Line_Index *idx = ev_index(&ctx);
    ASSERT_TRUE(state != NULL && idx != NULL);

    // Scroll to the bottom, then select-all and type: the document
    // collapses to one character and the anchor clamps back to the top.
    ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -100.0f);
    ASSERT_TRUE(state->first_line > 0);

    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 8, true, true, 0.0f);
    uint32_t command = 0;
#if defined(__APPLE__)
    command = WLX_MOD_SUPER;
#else
    command = WLX_MOD_CTRL;
#endif
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_A, command);
    ASSERT_EQ_INT(0, (long)state->caret.selection_anchor);
    ASSERT_EQ_INT((long)len, (long)state->caret.cursor_pos);

    ew_frame_text(&ctx, buf, sizeof(buf), &len, "Q");
    ASSERT_EQ_INT(1, (long)len);
    ASSERT_TRUE(buf[0] == 'Q');
    ASSERT_EQ_INT(1, (long)state->caret.cursor_pos);
    ASSERT_EQ_INT(1, (long)idx->count);
    ASSERT_EQ_INT(0, (long)state->first_line);
    ASSERT_EQ_INT(0, (long)state->first_row);

    wlx_context_destroy(&ctx);
}

TEST(editor_wrap_toggle_preserves_caret_and_selection) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);

    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 20);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Select from row 0 column 2 down one row by dragging.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 8, true, true, 0.0f);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 18, true, false, 0.0f);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 18, false, false, 0.0f);
    size_t anchor = state->caret.selection_anchor;
    size_t cursor = state->caret.cursor_pos;
    ASSERT_EQ_INT(2, (long)anchor);
    ASSERT_TRUE(cursor > anchor);

    // Byte offsets are mode-independent: both survive a round trip
    // through no-wrap mode.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, false, false, 200, 50, false, false, 0.0f);
    ASSERT_EQ_INT((long)anchor, (long)state->caret.selection_anchor);
    ASSERT_EQ_INT((long)cursor, (long)state->caret.cursor_pos);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    ASSERT_EQ_INT((long)anchor, (long)state->caret.selection_anchor);
    ASSERT_EQ_INT((long)cursor, (long)state->caret.cursor_pos);

    wlx_context_destroy(&ctx);
}

// Mimic the SDL_ttf backends' zero-length hazard: TTF text APIs treat a
// zero length as "NUL-terminated", so an empty-slice measure that leaks
// through returns the width of everything up to the next NUL. The wrapped
// caret x must never measure an empty prefix - on such a backend a
// column-0 caret teleports to the row's end (or past the band, where the
// gate culls it entirely).
static void ew_poison_measure(const char *text, size_t len, WLX_Text_Style ts,
                              float *w, float *h, void *user) {
    (void)user;
    (void)text;
    int fs = ts.font_size > 0 ? ts.font_size : 10;
    if (len == 0) { if (w) *w = 9999.0f; if (h) *h = (float)fs; return; }
    // Non-empty spans keep the mock's metric (half font_size per byte).
    if (w) *w = (float)len * (float)fs * 0.5f;
    if (h) *h = (float)fs;
}

TEST(editor_wrap_caret_col0_draws_at_row_start) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ctx.backend.draw_line = _ew_capture_draw_line;
    ctx.backend.measure_text = ew_poison_measure;

    static char buf[512];
    size_t len = ew_fill_long_first(buf, sizeof(buf), 200, 5);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, true, 200, 50, false, false, 0.0f);

    // Focus with a click, then HOME: caret at column 0 of the wrapped line.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, true, 40, 8, true, true, 0.0f);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, true, 40, 8, false, false, 0.0f);
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_HOME, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);
    ASSERT_EQ_INT(0, (long)state->caret.cursor_pos);

    // The caret must draw at the row's start, not at a measured-empty-prefix
    // offset near (or past) the band's right edge.
    _ew_line_count = 0;
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, true, 200, 50, false, false, 0.0f);
    ASSERT_TRUE(_ew_line_count >= 1);
    for (int i = 0; i < _ew_line_count; i++) {
        ASSERT_TRUE(_ew_lines[i].x < 60.0f);
    }
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Word-boundary rows: caret affinity at a cut, motion across it, counts
// ============================================================================

// Fill buf with a prose line of n_tokens "wNN " tokens (4 bytes each; 18
// fill a 373 px row, so rows are 72 bytes and every cut lands after a
// space), a newline, "xy", a newline, then extra short lines so the
// document overflows vertically and the strip narrows the band.
static size_t ew_fill_prose(char *buf, size_t cap, size_t n_tokens, size_t extra_lines) {
    size_t off = 0;
    for (size_t i = 0; i < n_tokens && off + 5 < cap; i++)
        off += (size_t)snprintf(buf + off, cap - off, "w%02zu ", i % 100);
    buf[off++] = '\n';
    buf[off++] = 'x';
    buf[off++] = 'y';
    buf[off++] = '\n';
    for (size_t i = 0; i < extra_lines && off + 4 < cap; i++) {
        buf[off++] = 'l';
        buf[off++] = (char)('0' + (i / 10) % 10);
        buf[off++] = (char)('0' + i % 10);
        buf[off++] = '\n';
    }
    buf[off] = '\0';
    return off;
}

TEST(editor_wrap_vertical_motion_keeps_column_across_word_break) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    static char buf[512];
    size_t len = ew_fill_prose(buf, sizeof(buf), 40, 20);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Click on row 0, column 2.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 8, true, true, 0.0f);
    ASSERT_EQ_INT(2, (long)state->caret.cursor_pos);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 20, 8, false, false, 0.0f);

    // Rows are 72 bytes (18 tokens, cut after the 18th space): DOWN keeps
    // column 2 across each cut, UP returns.
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_DOWN, 0);
    ASSERT_EQ_INT(74, (long)state->caret.cursor_pos);
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_DOWN, 0);
    ASSERT_EQ_INT(146, (long)state->caret.cursor_pos);
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_UP, 0);
    ASSERT_EQ_INT(74, (long)state->caret.cursor_pos);
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_UP, 0);
    ASSERT_EQ_INT(2, (long)state->caret.cursor_pos);
    wlx_context_destroy(&ctx);
}

TEST(editor_wrap_click_past_row_end_stays_on_the_row) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ctx.backend.draw_line = _ew_capture_draw_line;
    static char buf[512];
    size_t len = ew_fill_prose(buf, sizeof(buf), 40, 20);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Click right of row 0's last glyph (content x 362, past the cut's
    // trailing space at 355..360). The break offset 72 belongs to the row
    // it starts, so the click lands on row 0's last caret position, 71,
    // before the kept space.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 371, 8, true, true, 0.0f);
    ASSERT_EQ_INT(71, (long)state->caret.cursor_pos);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 371, 8, false, false, 0.0f);

    // The caret draws on row 0, at its end, not at row 1's start.
    _ew_line_count = 0;
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 200, 50, false, false, 0.0f);
    ASSERT_TRUE(_ew_line_count >= 1);
    for (int i = 0; i < _ew_line_count; i++) {
        ASSERT_TRUE(_ew_lines[i].x > 300.0f);
        ASSERT_TRUE(_ew_lines[i].y0 < 13.0f);
    }
    wlx_context_destroy(&ctx);
}

TEST(editor_wrap_row_counts_agree_with_and_without_store_on_prose) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    static char buf[512];
    size_t len = ew_fill_prose(buf, sizeof(buf), 40, 20);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    WLX_Line_Index *idx = ev_index(&ctx);
    ASSERT_TRUE(state != NULL && idx != NULL);

    WLX_Text_Style ts = { .font = 0, .font_size = 10, .color = {255,255,255,255}, .spacing = 0 };
    WLX_Text_Build_Inputs base = wlx_editor_wrap_build_inputs(&ctx, buf, len, ts,
        idx->geom.env.band_w, idx->geom.env.line_h, idx->geom.env.tab_advance);
    WLX_Text_Build_Inputs with_geom = base;
    with_geom.geom = &idx->geom;
    for (size_t line = 0; line < idx->count; line++) {
        size_t start = idx->offsets[line];
        size_t next = line + 1 < idx->count ? idx->offsets[line + 1] : len;
        size_t ra = wlx_editor_wrap_row_count(&with_geom, start, next);
        size_t rb = wlx_editor_wrap_row_count(&base, start, next);
        ASSERT_EQ_INT((long)rb, (long)ra);
        if (line == 0) ASSERT_EQ_INT(3, (long)ra);
    }

    // Wheel to the end: the anchor stays a valid (line, row) pair.
    for (int i = 0; i < 12; i++) ew_frame_wheel(&ctx, buf, sizeof(buf), &len, 0, -10.0f);
    ASSERT_TRUE(state->first_line < idx->count);
    size_t first_next = state->first_line + 1 < idx->count
        ? idx->offsets[state->first_line + 1] : len;
    ASSERT_TRUE(state->first_row
        < wlx_editor_wrap_row_count(&with_geom, idx->offsets[state->first_line], first_next));
    wlx_context_destroy(&ctx);
}

TEST(editor_wrap_caret_draws_inside_trailing_spaces) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    ctx.backend.draw_line = _ew_capture_draw_line;
    static char buf[512];
    // 74 a's fill the 373 px band (370 px); extra lines keep the strip.
    size_t len = ew_fill_long_first(buf, sizeof(buf), 74, 20);
    ew_frame(&ctx, buf, sizeof(buf), &len, 0);
    WLX_Editor_State *state = ev_state(&ctx);
    ASSERT_TRUE(state != NULL);

    // Click at the end of the a's: caret 74.
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 379, 8, true, true, 0.0f);
    ASSERT_EQ_INT(74, (long)state->caret.cursor_pos);
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 379, 8, false, false, 0.0f);

    // A typed space does not fit the row: it opens row 1 and the caret
    // after it draws there, inside the band, never past the edge.
    ew_frame_text(&ctx, buf, sizeof(buf), &len, " ");
    ASSERT_EQ_INT(75, (long)state->caret.cursor_pos);
    _ew_line_count = 0;
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 200, 50, false, false, 0.0f);
    ASSERT_TRUE(_ew_line_count >= 1);
    for (int i = 0; i < _ew_line_count; i++) {
        ASSERT_TRUE(_ew_lines[i].x < 60.0f);
        ASSERT_TRUE(_ew_lines[i].y0 >= 13.0f);
    }

    // Between two trailing spaces likewise.
    ew_frame_text(&ctx, buf, sizeof(buf), &len, " ");
    ew_frame_key(&ctx, buf, sizeof(buf), &len, WLX_KEY_LEFT, 0);
    ASSERT_EQ_INT(75, (long)state->caret.cursor_pos);
    _ew_line_count = 0;
    ew_frame_full(&ctx, buf, sizeof(buf), &len, 0, true, false, 200, 50, false, false, 0.0f);
    ASSERT_TRUE(_ew_line_count >= 1);
    for (int i = 0; i < _ew_line_count; i++) {
        ASSERT_TRUE(_ew_lines[i].x < 60.0f);
        ASSERT_TRUE(_ew_lines[i].y0 >= 13.0f);
    }
    wlx_context_destroy(&ctx);
}

SUITE(editor_wrap) {
    RUN_TEST(editor_wrap_draws_band_wide_rows);
    RUN_TEST(editor_wrap_wheel_scrolls_rows_not_lines);
    RUN_TEST(editor_wrap_overflow_probe_detects_heavy_wrapping);
    RUN_TEST(editor_wrap_no_overflow_leaves_anchor_alone);
    RUN_TEST(editor_wrap_text_replaced_under_a_scrolled_view_fits_at_once);
    RUN_TEST(editor_wrap_text_shrunk_under_a_scrolled_view_fits_at_once);
    RUN_TEST(editor_wrap_paragraph_shortened_under_a_scrolled_view_fits_at_once);
    RUN_TEST(editor_wrap_lines_deleted_under_a_scrolled_view_fit_at_once);
    RUN_TEST(editor_wrap_band_grown_under_a_scrolled_view_fits_at_once);
    RUN_TEST(editor_wrap_typing_while_scrolled_asks_no_probe);
    RUN_TEST(editor_wrap_bottom_clamp_lands_exact_end);
    RUN_TEST(editor_wrap_thumb_drag_to_track_end_reaches_document_end);
    RUN_TEST(editor_wrap_thumb_tracks_rows_near_document_end);
    RUN_TEST(editor_wrap_toggle_carries_anchor_and_resets);
    RUN_TEST(editor_wrap_anchor_row_clamps_on_document_change);
    RUN_TEST(editor_wrap_gutter_numbers_first_rows_only);
    RUN_TEST(editor_wrap_click_and_vertical_motion_step_rows);
    RUN_TEST(editor_wrap_vertical_motion_crosses_line_boundaries);
    RUN_TEST(editor_wrap_page_keys_step_band_rows);
    RUN_TEST(editor_wrap_ctrl_end_bottom_aligns_and_home_returns);
    RUN_TEST(editor_wrap_home_reveals_partly_hidden_first_row);
    RUN_TEST(editor_wrap_drag_select_auto_scrolls_rows);
    RUN_TEST(editor_wrap_upward_drag_speed_follows_the_overshoot);
    RUN_TEST(editor_wrap_downward_drag_speed_follows_the_overshoot);
    RUN_TEST(editor_wrap_band_shorter_than_a_row_holds_still);
    RUN_TEST(editor_wrap_caret_draws_on_its_row);
    RUN_TEST(editor_wrap_typing_inserts_at_row_caret);
    RUN_TEST(editor_wrap_enter_splits_wrapped_line);
    RUN_TEST(editor_wrap_select_all_replace_clamps_anchor);
    RUN_TEST(editor_wrap_toggle_preserves_caret_and_selection);
    RUN_TEST(editor_wrap_caret_col0_draws_at_row_start);
    RUN_TEST(editor_wrap_vertical_motion_keeps_column_across_word_break);
    RUN_TEST(editor_wrap_click_past_row_end_stays_on_the_row);
    RUN_TEST(editor_wrap_row_counts_agree_with_and_without_store_on_prose);
    RUN_TEST(editor_wrap_caret_draws_inside_trailing_spaces);
}
