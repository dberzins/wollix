// test_dropdown.c - wlx_dropdown: closed face + overlay row list.
//
// The face toggles a below-anchored overlay list on the next layer; choosing
// a row writes *selected, closes, and returns true. The list closes on
// Escape and on a press whose owner lies outside the dropdown (press-owner
// claim delta, not rect math). Arbitration is previous-frame based, so every
// flow warms candidates first and allows one settle frame after a close
// before probing what the pointer reaches.
//
// Geometry (ctx 400x300, VERT slots 30/150/30 so widgets fill their slots
// exactly): face 0..30, open list rows 30..60 / 60..90 / 90..120,
// base "outside" button 180..210, empty space 120..180 and below 210.

static const char *_dd_options[3] = { "alpha", "beta", "gamma" };
static int _dd_sel = 0;
static size_t _dd_count = 3;     // options shown; a test sets 0 for an empty dropdown
static bool _dd_outside_clicked = false;

static WLX_Rect _dd_last_after_dropdown;

static bool _dd_frame_ex(WLX_Context *ctx, int mx, int my,
                         bool down, bool clicked, bool escape) {
    bool keys[WLX_KEY_COUNT] = {0};
    if (escape) keys[WLX_KEY_ESCAPE] = true;
    test_frame_begin_ex(ctx, mx, my, down, clicked, 0.0f,
                        escape ? keys : NULL, escape ? keys : NULL, NULL);
    wlx_layout_begin_s(ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_PX(150), WLX_SLOT_PX(30)),
        .padding = 0, .gap = 0);
    bool changed = wlx_dropdown(ctx, "pick", &_dd_sel, _dd_options, _dd_count,
                                .height = 30, .row_height = 30);
    _dd_last_after_dropdown = wlx_last_rect(ctx);
    _dd_outside_clicked |= wlx_button(ctx, "outside", .height = 30, .pos = 2);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return changed;
}

static bool _dd_frame(WLX_Context *ctx, int mx, int my, bool down, bool clicked) {
    return _dd_frame_ex(ctx, mx, my, down, clicked, false);
}

// Press + release at a point; returns whether the release frame reported a
// selection change.
static bool _dd_click(WLX_Context *ctx, int mx, int my) {
    _dd_frame(ctx, mx, my, true, true);
    return _dd_frame(ctx, mx, my, false, false);
}

static void _dd_reset(WLX_Context *ctx) {
    _dd_sel = 0;
    _dd_count = 3;
    _dd_outside_clicked = false;
    test_ctx_init(ctx, 400, 300);
    _dd_frame(ctx, 200, 250, false, false);   // warm the candidate list
}

TEST(dropdown_open_choose_changes_and_closes) {
    WLX_Context ctx;
    _dd_reset(&ctx);

    ASSERT_TRUE(!_dd_click(&ctx, 10, 15));    // open via the face; no change yet
    ASSERT_TRUE(_dd_click(&ctx, 10, 75));     // row 1 ("beta")
    ASSERT_EQ_INT(1, _dd_sel);

    // Closed: after a settle frame the old row position reaches nothing,
    // and the base button below is clickable again.
    _dd_frame(&ctx, 10, 45, false, false);
    ASSERT_TRUE(!_dd_click(&ctx, 10, 45));
    ASSERT_EQ_INT(1, _dd_sel);
    _dd_click(&ctx, 10, 195);
    ASSERT_TRUE(_dd_outside_clicked);

    wlx_context_destroy(&ctx);
}

// A dropdown with no options does not stay open: a face click opens
// nothing, so when the options arrive the list stays closed until the face
// is clicked. The old row 1 position reaches nothing.
TEST(dropdown_empty_closes) {
    WLX_Context ctx;
    _dd_reset(&ctx);
    _dd_count = 0;
    _dd_frame(&ctx, 200, 250, false, false);
    ASSERT_TRUE(!_dd_click(&ctx, 10, 15));    // face click, no options
    _dd_count = 3;                            // the options arrive
    _dd_frame(&ctx, 10, 75, false, false);    // settle
    ASSERT_TRUE(!_dd_click(&ctx, 10, 75));    // no list: row 1 is not there
    ASSERT_EQ_INT(0, _dd_sel);
    ASSERT_TRUE(!_dd_click(&ctx, 10, 15));    // one face click opens it
    ASSERT_TRUE(_dd_click(&ctx, 10, 75));     // row 1 ("beta")
    ASSERT_EQ_INT(1, _dd_sel);
    _dd_count = 3;
    wlx_context_destroy(&ctx);
}

TEST(dropdown_reopens_and_selection_persists) {
    WLX_Context ctx;
    _dd_reset(&ctx);

    _dd_click(&ctx, 10, 15);                  // open
    ASSERT_TRUE(_dd_click(&ctx, 10, 105));    // row 2 ("gamma")
    ASSERT_EQ_INT(2, _dd_sel);

    _dd_frame(&ctx, 10, 15, false, false);    // idle frames: selection holds
    _dd_frame(&ctx, 10, 15, false, false);
    ASSERT_EQ_INT(2, _dd_sel);

    _dd_click(&ctx, 10, 15);                  // reopen
    ASSERT_TRUE(_dd_click(&ctx, 10, 45));     // row 0 ("alpha")
    ASSERT_EQ_INT(0, _dd_sel);

    wlx_context_destroy(&ctx);
}

// An outside press closes the list AND still reaches its own target: the
// same press latches the base button, whose release clicks it.
TEST(dropdown_outside_press_closes) {
    WLX_Context ctx;
    _dd_reset(&ctx);

    _dd_click(&ctx, 10, 15);                  // open
    _dd_click(&ctx, 10, 195);                 // press the base button
    ASSERT_TRUE(_dd_outside_clicked);         // press was not eaten
    _dd_frame(&ctx, 10, 45, false, false);    // settle
    ASSERT_TRUE(!_dd_click(&ctx, 10, 45));    // old row position: nothing
    ASSERT_EQ_INT(0, _dd_sel);

    // Reopen, then press empty space (owner is nobody): also closes.
    _dd_click(&ctx, 10, 15);
    _dd_click(&ctx, 200, 250);
    _dd_frame(&ctx, 10, 45, false, false);    // settle
    ASSERT_TRUE(!_dd_click(&ctx, 10, 45));
    ASSERT_EQ_INT(0, _dd_sel);

    wlx_context_destroy(&ctx);
}

// wlx_last_rect after the dropdown call reports the face even while the
// list is open (its rows are internal) - the tooltip anchor stays stable.
TEST(dropdown_last_rect_is_the_face_while_open) {
    WLX_Context ctx;
    _dd_reset(&ctx);

    _dd_click(&ctx, 10, 15);                  // open: rows built this frame
    ASSERT_TRUE(_dd_last_after_dropdown.y == 0.0f);
    ASSERT_TRUE(_dd_last_after_dropdown.h == 30.0f);

    wlx_context_destroy(&ctx);
}

TEST(dropdown_escape_closes) {
    WLX_Context ctx;
    _dd_reset(&ctx);

    _dd_click(&ctx, 10, 15);                  // open
    // Sanity: the list is really open - row 0 is the hover owner.
    _dd_frame(&ctx, 10, 45, false, false);
    ASSERT_TRUE(ctx.interaction.hot_id != 0);

    _dd_frame_ex(&ctx, 200, 250, false, false, true);   // Escape
    _dd_frame(&ctx, 10, 45, false, false);    // settle
    ASSERT_TRUE(!_dd_click(&ctx, 10, 45));    // list is gone
    ASSERT_EQ_INT(0, _dd_sel);

    wlx_context_destroy(&ctx);
}

// Two dropdowns: pressing the second one's face is an outside press for the
// first (closes it) and the same press opens the second on release.
// Geometry: A face 0..30 (list 30..120), B face 180..210 (list 210..300).
static int _dd2_sel_a = 0, _dd2_sel_b = 0;
static bool _dd2_changed_a = false, _dd2_changed_b = false;

static void _dd2_frame(WLX_Context *ctx, int mx, int my, bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    wlx_layout_begin_s(ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_PX(150), WLX_SLOT_PX(30)),
        .padding = 0, .gap = 0);
    _dd2_changed_a |= wlx_dropdown(ctx, "aa", &_dd2_sel_a, _dd_options, 3,
                                   .height = 30, .row_height = 30);
    _dd2_changed_b |= wlx_dropdown(ctx, "bb", &_dd2_sel_b, _dd_options, 3,
                                   .height = 30, .row_height = 30, .pos = 2);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

static void _dd2_click(WLX_Context *ctx, int mx, int my) {
    _dd2_frame(ctx, mx, my, true, true);
    _dd2_frame(ctx, mx, my, false, false);
}

TEST(dropdown_opening_one_closes_the_other) {
    WLX_Context ctx;
    _dd2_sel_a = 0; _dd2_sel_b = 0;
    _dd2_changed_a = false; _dd2_changed_b = false;
    test_ctx_init(&ctx, 400, 300);
    _dd2_frame(&ctx, 200, 250, false, false);   // warm

    _dd2_click(&ctx, 10, 15);                   // open A
    _dd2_click(&ctx, 10, 195);                  // press B's face: closes A, opens B
    _dd2_frame(&ctx, 10, 45, false, false);     // settle

    _dd2_click(&ctx, 10, 255);                  // B is open: row 1 at 240..270
    ASSERT_TRUE(_dd2_changed_b);
    ASSERT_EQ_INT(1, _dd2_sel_b);

    // A closed when B's face took the press: its old row 0 reaches nothing
    // (any press there would have chosen "alpha" were A still open).
    _dd2_frame(&ctx, 10, 45, false, false);     // settle after B closed
    _dd2_click(&ctx, 10, 45);
    ASSERT_TRUE(!_dd2_changed_a);
    ASSERT_EQ_INT(0, _dd2_sel_a);

    wlx_context_destroy(&ctx);
}

// ---------------------------------------------------------------------------
// Dropdown declared INSIDE a scroll panel - the common placement. The open
// list escapes the base panel for drawing and input. Geometry (ctx 400x300):
// panel viewport 0..150 (PX(150) slot); face at 70..100 inside it; open rows
// 100..130 / 130..160 / 160..190 - the last row lies outside the viewport.
// ---------------------------------------------------------------------------

static int _ddp_sel = 0;
static WLX_Rect _ddp_scissors[32];
static int _ddp_scissor_count = 0;
static void _ddp_rec_scissor(WLX_Rect r, void *user) {
    (void)user;
    if (_ddp_scissor_count < 32) _ddp_scissors[_ddp_scissor_count++] = r;
}

static bool _ddp_frame(WLX_Context *ctx, int mx, int my, bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    wlx_layout_begin_s(ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(150), WLX_SLOT_PX(150)), .padding = 0, .gap = 0);
    wlx_scroll_panel_begin(ctx, 100.0f, .padding = 0);
    wlx_layout_begin_s(ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(70), WLX_SLOT_PX(30)), .padding = 0, .gap = 0);
    wlx_widget(ctx, .pos = 0, .height = 70);
    bool changed = wlx_dropdown(ctx, "pick", &_ddp_sel, _dd_options, 3,
                                .height = 30, .row_height = 30, .pos = 1);
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return changed;
}

static bool _ddp_click(WLX_Context *ctx, int mx, int my) {
    _ddp_frame(ctx, mx, my, true, true);
    return _ddp_frame(ctx, mx, my, false, false);
}

static void _ddp_reset(WLX_Context *ctx) {
    _ddp_sel = 0;
    _ddp_scissor_count = 0;
    test_ctx_init(ctx, 400, 300);
    _ddp_frame(ctx, 200, 250, false, false);   // warm the candidate list
}

TEST(dropdown_inside_scroll_panel_rows_below_viewport_select) {
    WLX_Context ctx;
    _ddp_reset(&ctx);

    _ddp_click(&ctx, 10, 85);                 // open via the face (inside the viewport)
    _ddp_frame(&ctx, 10, 85, false, false);   // settle
    ASSERT_TRUE(_ddp_click(&ctx, 10, 145));   // row 2 (130..160): inside the viewport
    ASSERT_TRUE(_ddp_sel == 1);

    _ddp_click(&ctx, 10, 85);                 // reopen
    _ddp_frame(&ctx, 10, 85, false, false);
    ASSERT_TRUE(_ddp_click(&ctx, 10, 175));   // row 3 (160..190): OUTSIDE the base viewport
    ASSERT_TRUE(_ddp_sel == 2);

    wlx_context_destroy(&ctx);
}

// The open list's own scroll panel scissor is the list rect, not the list
// rect intersected with the base panel viewport.
TEST(dropdown_inside_scroll_panel_inner_scissor_is_the_list_rect) {
    WLX_Context ctx;
    _ddp_reset(&ctx);
    ctx.backend.begin_scissor = _ddp_rec_scissor;

    _ddp_click(&ctx, 10, 85);                 // open
    _ddp_scissor_count = 0;
    _ddp_frame(&ctx, 10, 85, false, false);   // settle: list built and replayed

    // List rect: x 0, y 100, w 400, h 90. Its scissor must be recorded
    // unclipped (h 90), not cut at the viewport bottom (h 50).
    bool full = false, cut = false;
    for (int i = 0; i < _ddp_scissor_count; i++) {
        WLX_Rect r = _ddp_scissors[i];
        if (r.y == 100.0f && r.h == 90.0f) full = true;
        if (r.y == 100.0f && r.h == 50.0f) cut = true;
    }
    ASSERT_TRUE(full);
    ASSERT_TRUE(!cut);

    wlx_context_destroy(&ctx);
}

// ---------------------------------------------------------------------------
// The dropdown face is the button face: with the same options in the same
// slot, a closed dropdown and a wlx_button record the same draw stream
// (box, border, text) - hovered and plain - so a face feature can only land
// once.
// ---------------------------------------------------------------------------

static Test_Stream _fe_record(WLX_Context *ctx, bool dropdown, int mx, int my) {
    static const char *opts[2] = { "alpha", "beta" };
    static int sel = -1;                       // -1: the label shows on the face
    test_frame_begin(ctx, mx, my, false, false);
    test_stream_reset();
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(40)), .padding = 0);
    if (dropdown) {
        (void)wlx_dropdown(ctx, "pick", &sel, opts, 2, .height = 40,
            .font_size = 20, .border_width = 2, .roundness = 0,
            .content_padding = 6, .hover_brightness = 0.3f);
    } else {
        (void)wlx_button(ctx, "pick", .height = 40,
            .font_size = 20, .border_width = 2, .roundness = 0,
            .content_padding = 6, .hover_brightness = 0.3f);
    }
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return test_stream_take();
}

TEST(dropdown_face_draws_like_a_button) {
    WLX_Context a, b;
    test_ctx_init(&a, 400, 300); test_stream_install(&a);
    test_ctx_init(&b, 400, 300); test_stream_install(&b);

    // Plain (pointer away), two frames so candidates exist for hover.
    _fe_record(&a, true, 300, 250);  _fe_record(&b, false, 300, 250);
    Test_Stream da = _fe_record(&a, true, 300, 250);
    Test_Stream db = _fe_record(&b, false, 300, 250);
    ASSERT_TRUE(da.count >= 2);                  // box + text at least
    ASSERT_TRUE(test_stream_equal(&da, &db));

    // Hovered: the tint path runs in both.
    _fe_record(&a, true, 20, 20);  _fe_record(&b, false, 20, 20);
    Test_Stream ha = _fe_record(&a, true, 20, 20);
    Test_Stream hb = _fe_record(&b, false, 20, 20);
    ASSERT_TRUE(test_stream_equal(&ha, &hb));
    ASSERT_TRUE(!test_stream_equal(&da, &ha));   // hover did change the fill

    wlx_context_destroy(&a);
    wlx_context_destroy(&b);
}

// ============================================================================
// By keyboard: the ring in the list, and back on the face
// ============================================================================

// Button 0, a dropdown of 20 options (its face is widget 1, its rows are
// 100 ...), button 2, all in an .arrow_nav column. a: how many options fewer.
static const char *_ddk_options[20] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
    "10", "11", "12", "13", "14", "15", "16", "17", "18", "19" };

static void _ddk_body(FS *t) {
    WLX_Context *ctx = &t->ctx;
    bool has = false;
    wlx_layout_begin_auto(ctx, WLX_VERT, 30, .arrow_nav = true);
    fs_button(t, 0, 30);
    if (wlx_dropdown(ctx, "d", &t->sel, _ddk_options, (size_t)(20 - t->a), .height = 30, .row_height = 20,
            .out_focused = &has, .take_focus = t->ask == 1)) t->clicks++;
    fs_say(t, 1, has);
    fs_button(t, 2, 30);
    wlx_layout_end(ctx);
    // A row with the ring, told by its place in the list.
    const WLX_Interaction_Candidate *c = fs_holder(t);
    if (c != NULL && c->layer > 0) {
        const WLX_Scroll_Panel_State *p = wlx_scroll_panel_by_id(ctx, c->panel);
        fs_say(t, 100 + (int)((c->full.y + p->drawn_offset - p->panel_rect.y) / 20.0f + 0.5f), true);
    }
}

static bool _ddk_open(FS *t) {
    const WLX_Candidate_List *l = &t->ctx.cands[t->ctx.cand_frame & 1];
    for (size_t i = 0; i < l->count; i++) if (l->items[i].layer > 0) return true;
    return false;
}

static void _ddk_init(FS *t, int selected) {
    fs_init(t, _ddk_body, 200, 400);
    t->sel = selected;
    fs_frame(t);
}

TEST(dropdown_opened_by_key_takes_the_ring) {
    static const struct { int selected, row; } starts[] = { { -1, 0 }, { 0, 0 }, { 12, 12 }, { 19, 19 }, { 40, 0 } };
    static const WLX_Key_Code keys[] = { WLX_KEY_ENTER, WLX_KEY_SPACE };
    for (int k = 0; k < 2; k++) {
        for (int s = 0; s < 5; s++) {
            FS t;
            _ddk_init(&t, starts[s].selected);
            t.ask = 1;
            fs_frame(&t);
            fs_frame(&t);
            ASSERT_EQ_INT(1, t.ring);
            ASSERT_EQ_INT(1, fs_key(&t, keys[k]));      // still on the face in the frame of the key
            fs_frame(&t);
            ASSERT_EQ_INT(100 + starts[s].row, t.ring);
            ASSERT_TRUE(fs_whole(&t));
            // The arrows walk the list, around its ends too, and the page gets none.
            ASSERT_EQ_INT(100 + (starts[s].row + 1) % 20, fs_key(&t, WLX_KEY_DOWN));
            ASSERT_FALSE(t.left_over);
            ASSERT_TRUE(fs_whole(&t));
            ASSERT_EQ_INT(100 + starts[s].row, fs_key(&t, WLX_KEY_UP));
            ASSERT_EQ_INT(100 + (starts[s].row + 19) % 20, fs_key(&t, WLX_KEY_UP));
            ASSERT_TRUE(fs_whole(&t));
            // Enter takes the row, and the ring is back on the face.
            fs_key(&t, WLX_KEY_ENTER);
            ASSERT_EQ_INT((starts[s].row + 19) % 20, t.sel);
            ASSERT_EQ_INT(1, t.clicks);
            fs_frame(&t);
            ASSERT_EQ_INT(1, t.ring);
            ASSERT_FALSE(_ddk_open(&t));
            ASSERT_EQ_INT(2, fs_key(&t, WLX_KEY_DOWN));
            fs_done(&t);
        }
    }
}

TEST(dropdown_opened_by_mouse_shows_the_ring_with_the_first_arrow) {
    static const struct { int selected, mouse_y, ring; } cases[] = {
        { -1, -50, 100 }, { 5, -50, 105 }, { 12, -50, 112 },    // where a key would have put it
        { 5, 60 + 30, 101 },                                    // under the pointer: the second row
    };
    for (int i = 0; i < 4; i++) {
        FS t;
        _ddk_init(&t, cases[i].selected);
        fs_click(&t, 50, 45);
        ASSERT_TRUE(_ddk_open(&t));
        ASSERT_EQ_INT(-1, t.ring);
        fs_frame(&t);
        ASSERT_EQ_INT(-1, t.ring);
        if (cases[i].mouse_y > 0) { t.in.mouse_x = 50; t.in.mouse_y = cases[i].mouse_y; }
        fs_frame(&t);
        ASSERT_EQ_INT(cases[i].ring, fs_key(&t, WLX_KEY_DOWN));
        ASSERT_FALSE(t.left_over);
        ASSERT_TRUE(fs_whole(&t));
        ASSERT_EQ_INT(cases[i].ring + 1, fs_key(&t, WLX_KEY_DOWN));
        fs_done(&t);
    }
}

TEST(dropdown_gives_the_ring_back_when_it_closes) {
    FS t;
    // Escape: always, whether it was opened by key or by mouse.
    for (int mouse = 0; mouse < 2; mouse++) {
        _ddk_init(&t, 3);
        if (mouse) {
            fs_click(&t, 50, 45);
        } else {
            t.ask = 1;
            fs_frame(&t);
            fs_frame(&t);
            fs_key(&t, WLX_KEY_ENTER);
            fs_frame(&t);
            ASSERT_EQ_INT(103, t.ring);
        }
        ASSERT_TRUE(_ddk_open(&t));
        fs_key(&t, WLX_KEY_ESCAPE);
        fs_frame(&t);
        ASSERT_FALSE(_ddk_open(&t));
        ASSERT_EQ_INT(1, t.ring);
        ASSERT_EQ_INT(3, t.sel);
        // Closed, Escape drops the ring as anywhere else, for good.
        fs_key(&t, WLX_KEY_ESCAPE);
        fs_frame(&t);
        fs_frame(&t);
        ASSERT_EQ_INT(-1, t.ring);
        fs_done(&t);
    }
    // The mouse: a press removes the ring, and nothing goes back. On a row, on
    // the face, and beside everything.
    static const int press_y[] = { 60 + 10, 45, 350 };
    for (int i = 0; i < 3; i++) {
        _ddk_init(&t, 3);
        t.ask = 1;
        fs_frame(&t);
        fs_frame(&t);
        fs_key(&t, WLX_KEY_ENTER);
        fs_frame(&t);
        ASSERT_EQ_INT(103, t.ring);
        fs_click(&t, 50, press_y[i]);
        fs_frame(&t);
        ASSERT_FALSE(_ddk_open(&t));
        ASSERT_EQ_INT(-1, t.ring);
        ASSERT_EQ_INT(i == 0 ? 0 : 3, t.sel);
        fs_done(&t);
    }
    // The application takes the options away.
    _ddk_init(&t, 3);
    t.ask = 1;
    fs_frame(&t);
    fs_frame(&t);
    fs_key(&t, WLX_KEY_ENTER);
    fs_frame(&t);
    ASSERT_EQ_INT(103, t.ring);
    t.a = 20;
    fs_frame(&t);
    fs_frame(&t);
    ASSERT_FALSE(_ddk_open(&t));
    ASSERT_EQ_INT(1, t.ring);
    fs_done(&t);
    // The same with the ring on another widget by then, for a while (late 0)
    // or since this very frame (late 1): it stays there.
    for (int to = 0; to < 3; to += 2) {
        for (int late = 0; late < 2; late++) {
            _ddk_init(&t, 3);
            t.ask = 1;
            fs_frame(&t);
            fs_frame(&t);
            fs_key(&t, WLX_KEY_ENTER);
            fs_frame(&t);
            ASSERT_EQ_INT(103, t.ring);
            t.ask = to;
            fs_frame(&t);
            if (!late) {
                fs_frame(&t);
                ASSERT_EQ_INT(to, t.ring);
                ASSERT_TRUE(_ddk_open(&t));
            }
            t.a = 20;
            fs_frame(&t);
            ASSERT_EQ_INT(to, t.ring);
            fs_frame(&t);
            ASSERT_EQ_INT(to, t.ring);
            ASSERT_FALSE(_ddk_open(&t));
            fs_done(&t);
        }
    }
}

// Keys right after the one that closed the list go on from the face, not from a
// row of the list that is gone; and right after the one that opened it, from
// the row. A Tab goes with the move back to the face, as with any request.
TEST(dropdown_keys_in_neighbouring_frames) {
    for (int escape = 0; escape < 2; escape++) {
        for (int tab = 0; tab < 2; tab++) {
            FS t;
            _ddk_init(&t, 3);
            t.ask = 1;
            fs_frame(&t);
            fs_frame(&t);
            fs_key(&t, WLX_KEY_ENTER);
            ASSERT_EQ_INT(104, fs_key(&t, WLX_KEY_DOWN));
            fs_key(&t, escape ? WLX_KEY_ESCAPE : WLX_KEY_ENTER);
            ASSERT_EQ_INT(escape ? 3 : 4, t.sel);
            ASSERT_EQ_INT(tab ? 1 : 2, fs_key(&t, tab ? WLX_KEY_TAB : WLX_KEY_DOWN));
            if (tab) fs_key(&t, WLX_KEY_TAB); else fs_frame(&t);
            ASSERT_EQ_INT(2, t.ring);
            fs_done(&t);
        }
    }
}

// The application has a field on the page take the typing while the list is
// open. The list then gets none of its keys, and Escape leaves the field.
static bool _ddf_ask, _ddf_typing;
static void _ddf_body(FS *t) {
    static char text[16];
    wlx_layout_begin_s(&t->ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(100), WLX_SLOT_PX(30)));
    _ddk_body(t);
    wlx_inputbox(&t->ctx, "", text, sizeof text, .height = 30, .out_focused = &_ddf_typing, .take_focus = _ddf_ask);
    wlx_layout_end(&t->ctx);
}
TEST(dropdown_leaves_the_keys_to_a_field_being_typed_in) {
    for (int mouse = 0; mouse < 2; mouse++) {
        FS t;
        _ddf_ask = false;
        _ddk_init(&t, 3);
        t.body = _ddf_body;
        if (mouse) {
            fs_frame(&t);
            fs_click(&t, 50, 45);
        } else {
            t.ask = 1;
            fs_frame(&t);
            fs_frame(&t);
            fs_key(&t, WLX_KEY_ENTER);
        }
        fs_frame(&t);
        _ddf_ask = true;
        fs_frame(&t);
        fs_frame(&t);
        ASSERT_TRUE(_ddf_typing && _ddk_open(&t));
        fs_key(&t, WLX_KEY_DOWN);
        ASSERT_TRUE(t.left_over && _ddf_typing);
        fs_key(&t, WLX_KEY_ESCAPE);
        fs_frame(&t);
        fs_frame(&t);
        ASSERT_FALSE(_ddf_typing || _ddk_open(&t));
        ASSERT_EQ_INT(-1, t.ring);
        fs_done(&t);
    }
}

// The application's .take_focus in the same frame comes first, whether its
// widget is drawn before the dropdown (0) or after it (2): as the list opens,
// as a row is taken, and at Escape.
TEST(dropdown_gives_way_to_a_request_of_the_application) {
    for (int to = 0; to < 3; to += 2) {
        for (int when = 0; when < 3; when++) {
            FS t;
            _ddk_init(&t, 3);
            t.ask = 1;
            fs_frame(&t);
            fs_frame(&t);
            if (when == 0) t.ask = to;
            fs_key(&t, WLX_KEY_ENTER);
            fs_frame(&t);
            if (when > 0) {
                ASSERT_EQ_INT(103, t.ring);
                t.ask = to;
                fs_key(&t, when == 1 ? WLX_KEY_ENTER : WLX_KEY_ESCAPE);
                fs_frame(&t);
                ASSERT_FALSE(_ddk_open(&t));
            }
            ASSERT_EQ_INT(to, t.ring);
            fs_frame(&t);
            ASSERT_EQ_INT(to, t.ring);
            fs_done(&t);
        }
    }
}

// A click on a row under the pointer with Enter, no ring on the screen: there
// was none in the list, so none comes back.
TEST(dropdown_enter_on_the_hovered_row_brings_no_ring) {
    FS t;
    _ddk_init(&t, -1);
    fs_click(&t, 50, 45);
    t.in.mouse_x = 50; t.in.mouse_y = 60 + 50;
    fs_frame(&t);
    fs_key(&t, WLX_KEY_ENTER);
    ASSERT_EQ_INT(2, t.sel);
    fs_frame(&t);
    fs_frame(&t);
    ASSERT_FALSE(_ddk_open(&t));
    ASSERT_EQ_INT(-1, t.ring);
    fs_done(&t);
}

// It asks for the frames in which the ring moves, in a loop that rests, and
// for none after them.
TEST(dropdown_ring_moves_in_a_loop_that_rests) {
    FS t;
    _ddk_init(&t, 3);
    t.ask = 1;
    fs_frame(&t);
    for (int i = 0; i < 4; i++) fs_frame(&t);
    ASSERT_TRUE(wlx_frame_delay(&t.ctx) < 0.0f);
    static const WLX_Key_Code keys[] = { WLX_KEY_ENTER, WLX_KEY_ENTER, WLX_KEY_ENTER, WLX_KEY_ESCAPE };
    static const int at[] = { 103, 1, 103, 1 };
    for (int i = 0; i < 4; i++) {
        fs_key(&t, keys[i]);
        int frames = 0;
        while (wlx_frame_delay(&t.ctx) == 0.0f && frames < 20) { fs_frame(&t); frames++; }
        ASSERT_TRUE(frames < 20);
        ASSERT_EQ_INT(at[i], t.ring);
    }
    fs_done(&t);
}

SUITE(dropdown) {
    RUN_TEST(dropdown_open_choose_changes_and_closes);
    RUN_TEST(dropdown_empty_closes);
    RUN_TEST(dropdown_reopens_and_selection_persists);
    RUN_TEST(dropdown_outside_press_closes);
    RUN_TEST(dropdown_escape_closes);
    RUN_TEST(dropdown_last_rect_is_the_face_while_open);
    RUN_TEST(dropdown_opening_one_closes_the_other);
    RUN_TEST(dropdown_inside_scroll_panel_rows_below_viewport_select);
    RUN_TEST(dropdown_inside_scroll_panel_inner_scissor_is_the_list_rect);
    RUN_TEST(dropdown_face_draws_like_a_button);
    RUN_TEST(dropdown_opened_by_key_takes_the_ring);
    RUN_TEST(dropdown_opened_by_mouse_shows_the_ring_with_the_first_arrow);
    RUN_TEST(dropdown_gives_the_ring_back_when_it_closes);
    RUN_TEST(dropdown_keys_in_neighbouring_frames);
    RUN_TEST(dropdown_leaves_the_keys_to_a_field_being_typed_in);
    RUN_TEST(dropdown_gives_way_to_a_request_of_the_application);
    RUN_TEST(dropdown_enter_on_the_hovered_row_brings_no_ring);
    RUN_TEST(dropdown_ring_moves_in_a_loop_that_rests);
}
