// test_menu.c - wlx_menu_begin / wlx_menu_item / wlx_menu_end.
//
// A point-anchored overlay list of click items; opening is caller-owned
// (*open), closing happens at wlx_menu_end on item click, Escape, or an
// outside press (press-owner claim delta). One nested wlx_menu_begin
// opens a submenu on the next layer, beating parent items under the
// pointer. Chrome height follows the previous frame's item count.
//
// Geometry (ctx 400x300): base button 0..30; menu at (50,50) w=120 rows=30
// -> "copy" 50..80, "paste" 80..110, "more" (keep_open submenu trigger)
// 110..140; submenu at (100,60) -> "sub one" 60..90 x 100..220,
// overlapping "copy"/"paste" in x >= 100.

static bool _mn_open = false, _mn_sub_open = false;
static bool _mn_copy = false, _mn_paste = false, _mn_sub_one = false;
static bool _mn_base_clicked = false;

static WLX_Rect _mn_rects[32];
static int _mn_rect_count = 0;
static void _mn_rec_rect(WLX_Rect r, WLX_Color c, void *user) {
    (void)user;
    (void)c;
    if (_mn_rect_count < 32) _mn_rects[_mn_rect_count++] = r;
}

static void _mn_frame_ex(WLX_Context *ctx, int mx, int my,
                         bool down, bool clicked, bool escape) {
    bool keys[WLX_KEY_COUNT] = {0};
    if (escape) keys[WLX_KEY_ESCAPE] = true;
    test_frame_begin_ex(ctx, mx, my, down, clicked, 0.0f,
                        escape ? keys : NULL, escape ? keys : NULL, NULL);
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(30)), .padding = 0);
    _mn_base_clicked |= wlx_button(ctx, "base", .height = 30);
    if (wlx_menu_begin(ctx, &_mn_open, 50, 50, .width = 120, .row_height = 30)) {
        _mn_copy  |= wlx_menu_item(ctx, "copy");
        _mn_paste |= wlx_menu_item(ctx, "paste");
        if (wlx_menu_item(ctx, "more", .keep_open = true)) {
            _mn_sub_open = !_mn_sub_open;
        }
        if (wlx_menu_begin(ctx, &_mn_sub_open, 100, 60,
                           .width = 120, .row_height = 30)) {
            _mn_sub_one |= wlx_menu_item(ctx, "sub one");
            wlx_menu_end(ctx);
        }
        wlx_menu_end(ctx);
    }
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

static void _mn_frame(WLX_Context *ctx, int mx, int my, bool down, bool clicked) {
    _mn_frame_ex(ctx, mx, my, down, clicked, false);
}

static void _mn_click(WLX_Context *ctx, int mx, int my) {
    _mn_frame(ctx, mx, my, true, true);
    _mn_frame(ctx, mx, my, false, false);
}

// Reset flags and warm two frames (bootstrap + candidate build).
static void _mn_reset(WLX_Context *ctx, bool open, bool sub_open) {
    _mn_open = open; _mn_sub_open = sub_open;
    _mn_copy = false; _mn_paste = false; _mn_sub_one = false;
    _mn_base_clicked = false;
    _mn_rect_count = 0;
    test_ctx_init(ctx, 400, 300);
    _mn_frame(ctx, 300, 200, false, false);
    _mn_frame(ctx, 300, 200, false, false);
}

TEST(menu_item_fires_and_closes) {
    WLX_Context ctx;
    _mn_reset(&ctx, true, false);

    _mn_click(&ctx, 60, 95);                  // "paste" row
    ASSERT_TRUE(_mn_paste);
    ASSERT_TRUE(!_mn_copy);
    ASSERT_TRUE(!_mn_open);                   // item click closed the menu

    _mn_frame(&ctx, 60, 95, false, false);    // settle
    _mn_click(&ctx, 60, 95);                  // menu gone: nothing fires
    ASSERT_TRUE(!_mn_copy && !_mn_open);

    wlx_context_destroy(&ctx);
}

// An outside press closes the menu AND still reaches its own target.
TEST(menu_outside_press_closes) {
    WLX_Context ctx;
    _mn_reset(&ctx, true, false);

    _mn_click(&ctx, 10, 15);                  // press the base button
    ASSERT_TRUE(!_mn_open);
    ASSERT_TRUE(_mn_base_clicked);            // press was not eaten
    ASSERT_TRUE(!_mn_copy && !_mn_paste);

    wlx_context_destroy(&ctx);
}

TEST(menu_escape_closes) {
    WLX_Context ctx;
    _mn_reset(&ctx, true, false);

    _mn_frame_ex(&ctx, 300, 200, false, false, true);
    ASSERT_TRUE(!_mn_open);

    wlx_context_destroy(&ctx);
}

// A submenu draws and arbitrates on the next layer: its item under the
// pointer beats the parent item beneath, and choosing it dismisses the
// whole menu chain (a leaf activation closes every ancestor too).
TEST(menu_submenu_wins_over_parent_and_closes_the_chain) {
    WLX_Context ctx;
    _mn_reset(&ctx, true, true);

    _mn_click(&ctx, 110, 70);                 // "sub one" over "copy"
    ASSERT_TRUE(_mn_sub_one);
    ASSERT_TRUE(!_mn_copy);
    ASSERT_TRUE(!_mn_sub_open);               // submenu closed by its item
    ASSERT_TRUE(!_mn_open);                   // ...and the parent with it

    wlx_context_destroy(&ctx);
}

// A keep_open item (the submenu trigger) leaves its menu open when
// clicked: the submenu it summoned survives past the click frame and its
// items are reachable afterwards.
TEST(menu_keep_open_trigger_leaves_parent_open) {
    WLX_Context ctx;
    _mn_reset(&ctx, true, false);

    _mn_click(&ctx, 60, 125);                 // click "more"
    ASSERT_TRUE(_mn_open);                    // parent did NOT close
    ASSERT_TRUE(_mn_sub_open);                // trigger opened the submenu

    _mn_frame(&ctx, 110, 70, false, false);   // settle: submenu candidates live
    _mn_click(&ctx, 110, 70);                 // submenu leaf: fires and...
    ASSERT_TRUE(_mn_sub_one);
    ASSERT_TRUE(!_mn_open);                   // ...dismisses the whole chain

    wlx_context_destroy(&ctx);
}

// Chrome height adapts to the item count recorded last frame.
TEST(menu_chrome_follows_item_count) {
    WLX_Context ctx;
    _mn_reset(&ctx, true, false);
    ctx.backend.draw_rect = _mn_rec_rect;

    _mn_rect_count = 0;
    _mn_frame(&ctx, 300, 200, false, false);  // two items known by now

    bool found = false;
    for (int i = 0; i < _mn_rect_count; i++) {
        WLX_Rect r = _mn_rects[i];
        if (r.x == 50.0f && r.y == 50.0f && r.w == 120.0f && r.h == 90.0f) {
            found = true;
        }
    }
    ASSERT_TRUE(found);                       // panel chrome spans all three rows

    wlx_context_destroy(&ctx);
}

// ---------------------------------------------------------------------------
// wlx_menu_button_begin: a face button that toggles the menu and anchors
// the list below itself. The face sits inside the menu's press-claim
// window, so pressing it while open closes cleanly on release instead of
// fighting an outside-close on the press (the close-reopen flicker).
//
// Geometry (ctx 400x300, VERT slots 30/200/30): face 0..30 full width,
// list rows 30..60 / 60..90, base button 230..260, empty space around.
// ---------------------------------------------------------------------------

static bool _mb_open = false;
static bool _mb_a = false, _mb_b = false;
static bool _mb_base_clicked = false;
static WLX_Rect _mb_last_after_block;

static void _mb_frame(WLX_Context *ctx, int mx, int my, bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    wlx_layout_begin_s(ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_PX(200), WLX_SLOT_PX(30)),
        .padding = 0, .gap = 0);
    if (wlx_menu_button_begin(ctx, "open", &_mb_open,
            .height = 30, .row_height = 30)) {
        _mb_a |= wlx_menu_item(ctx, "item a");
        _mb_b |= wlx_menu_item(ctx, "item b");
        wlx_menu_end(ctx);
    }
    _mb_last_after_block = wlx_last_rect(ctx);
    _mb_base_clicked |= wlx_button(ctx, "base", .height = 30, .pos = 2);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

static void _mb_click(WLX_Context *ctx, int mx, int my) {
    _mb_frame(ctx, mx, my, true, true);
    _mb_frame(ctx, mx, my, false, false);
}

static void _mb_reset(WLX_Context *ctx) {
    _mb_open = false;
    _mb_a = false; _mb_b = false;
    _mb_base_clicked = false;
    _mn_rect_count = 0;
    test_ctx_init(ctx, 400, 300);
    _mb_frame(ctx, 200, 150, false, false);
    _mb_frame(ctx, 200, 150, false, false);
}

// The reported bug pin: the second click on the face closes the menu and
// does NOT reopen it.
TEST(menu_button_toggles_open_and_closed) {
    WLX_Context ctx;
    _mb_reset(&ctx);

    _mb_click(&ctx, 10, 15);                  // first click: opens
    ASSERT_TRUE(_mb_open);

    _mb_frame(&ctx, 10, 15, false, false);    // settle: list candidates live
    _mb_click(&ctx, 10, 15);                  // second click: closes
    ASSERT_TRUE(!_mb_open);

    _mb_frame(&ctx, 10, 45, false, false);    // settle
    ASSERT_TRUE(!_mb_open);                   // ...and stays closed
    _mb_click(&ctx, 10, 45);                  // old item position: nothing
    ASSERT_TRUE(!_mb_a);
    ASSERT_TRUE(!_mb_open);

    wlx_context_destroy(&ctx);
}

// A menu button is one widget: after the block, wlx_last_rect reports the
// face (y 0, h 30), not the last item row (y 60..90) - the dropdown rule.
TEST(menu_button_last_rect_is_the_face_while_open) {
    WLX_Context ctx;
    _mb_reset(&ctx);

    _mb_click(&ctx, 10, 15);                  // open: items built this frame
    ASSERT_TRUE(_mb_open);
    _mb_frame(&ctx, 10, 15, false, false);    // settle with the list open
    ASSERT_TRUE(_mb_last_after_block.y == 0.0f);
    ASSERT_TRUE(_mb_last_after_block.h == 30.0f);

    wlx_context_destroy(&ctx);
}

TEST(menu_button_item_fires_and_closes) {
    WLX_Context ctx;
    _mb_reset(&ctx);

    _mb_click(&ctx, 10, 15);                  // open
    _mb_frame(&ctx, 10, 45, false, false);    // settle
    _mb_click(&ctx, 10, 45);                  // "item a"
    ASSERT_TRUE(_mb_a);
    ASSERT_TRUE(!_mb_open);

    wlx_context_destroy(&ctx);
}

TEST(menu_button_outside_press_closes) {
    WLX_Context ctx;
    _mb_reset(&ctx);

    _mb_click(&ctx, 10, 15);                  // open
    _mb_frame(&ctx, 10, 15, false, false);    // settle
    _mb_click(&ctx, 10, 245);                 // press the base button
    ASSERT_TRUE(!_mb_open);
    ASSERT_TRUE(_mb_base_clicked);            // press was not eaten

    wlx_context_destroy(&ctx);
}

// The list hangs from the face's bottom edge at face width; its chrome
// spans the item count recorded last frame.
TEST(menu_button_anchors_below_face) {
    WLX_Context ctx;
    _mb_reset(&ctx);
    ctx.backend.draw_rect = _mn_rec_rect;

    _mb_click(&ctx, 10, 15);                  // open
    _mb_frame(&ctx, 10, 15, false, false);    // item count now 2
    _mn_rect_count = 0;
    _mb_frame(&ctx, 10, 15, false, false);

    bool found = false;
    for (int i = 0; i < _mn_rect_count; i++) {
        WLX_Rect r = _mn_rects[i];
        if (r.x == 0.0f && r.y == 30.0f && r.w == 400.0f && r.h == 60.0f) {
            found = true;
        }
    }
    ASSERT_TRUE(found);

    wlx_context_destroy(&ctx);
}

// The list's width follows Rule U: unset (omitted or WLX_UNSET) is the
// face's resolved width, a positive width is taken as given, and 0 is a
// zero-width list, not the face's width.
static float _mb_list_w;
static bool _mb_list_w_given;
static void _mb_list_frame(WLX_Context *ctx, int mx, int my, bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    wlx_layout_begin_s(ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_PX(200), WLX_SLOT_PX(30)),
        .padding = 0, .gap = 0);
    bool open = _mb_list_w_given
        ? wlx_menu_button_begin(ctx, "open", &_mb_open, .height = 30, .row_height = 30,
                                .list_width = _mb_list_w)
        : wlx_menu_button_begin(ctx, "open", &_mb_open, .height = 30, .row_height = 30);
    if (open) {
        (void)wlx_menu_item(ctx, "item a");
        (void)wlx_menu_item(ctx, "item b");
        wlx_menu_end(ctx);
    }
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

// The width of the list's background rect (the rect at the face's bottom
// edge, two rows tall); -1 when none was drawn.
static float _mb_list_rect_w(bool given, float w) {
    WLX_Context ctx;
    _mb_reset(&ctx);
    _mb_list_w_given = given;
    _mb_list_w = w;
    ctx.backend.draw_rect = _mn_rec_rect;
    _mb_list_frame(&ctx, 200, 150, false, false); // warm this call site's candidates
    _mb_list_frame(&ctx, 200, 150, false, false);
    _mb_list_frame(&ctx, 10, 15, true, true);     // open
    _mb_list_frame(&ctx, 10, 15, false, false);
    _mb_list_frame(&ctx, 10, 15, false, false);   // item count now 2
    _mn_rect_count = 0;
    _mb_list_frame(&ctx, 10, 15, false, false);
    float found = -1.0f;
    for (int i = 0; i < _mn_rect_count; i++) {
        WLX_Rect r = _mn_rects[i];
        if (r.x == 0.0f && r.y == 30.0f && r.h == 60.0f) { found = r.w; break; }
    }
    wlx_context_destroy(&ctx);
    return found;
}

TEST(menu_button_list_width_rule_u) {
    ASSERT_EQ_F(400.0f, _mb_list_rect_w(false, 0.0f), 0.0f);        // omitted: the face's width
    ASSERT_EQ_F(400.0f, _mb_list_rect_w(true, WLX_UNSET), 0.0f);    // explicit unset: the same
    ASSERT_EQ_F(150.0f, _mb_list_rect_w(true, 150.0f), 0.0f);       // given
    ASSERT_EQ_F(0.0f, _mb_list_rect_w(true, 0.0f), 0.0f);          // literal zero
}

// ---------------------------------------------------------------------------
// wlx_submenu_begin: no coordinates - the list anchors flush to the parent
// panel's right edge at the trigger item's row, inherits the parent's
// styling, and shares the parent's press scope so the trigger toggles it
// without the close-on-press / reopen-on-release flicker.
//
// Geometry: parent menu at (50,50) w=120 rows=30 -> "one" 50..80, trigger
// "more" 80..110; submenu (inherits w=120, rh=30) at (170,80) ->
// "rename" 80..110, "delete" 110..140, all in x 170..290.
// ---------------------------------------------------------------------------

static bool _sb_open = false, _sb_sub = false;
static bool _sb_one = false, _sb_rename = false;

static void _sb_frame(WLX_Context *ctx, int mx, int my, bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(30)),
        .padding = 0, .gap = 0);
    wlx_widget(ctx, .height = 30);
    if (wlx_menu_begin(ctx, &_sb_open, 50, 50, .width = 120, .row_height = 30)) {
        _sb_one |= wlx_menu_item(ctx, "one");
        if (wlx_menu_item(ctx, "more", .keep_open = true)) {
            _sb_sub = !_sb_sub;
        }
        if (wlx_submenu_begin(ctx, &_sb_sub)) {
            _sb_rename |= wlx_menu_item(ctx, "rename");
            (void)wlx_menu_item(ctx, "delete");
            wlx_menu_end(ctx);
        }
        wlx_menu_end(ctx);
    }
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

static void _sb_click(WLX_Context *ctx, int mx, int my) {
    _sb_frame(ctx, mx, my, true, true);
    _sb_frame(ctx, mx, my, false, false);
}

static void _sb_reset(WLX_Context *ctx) {
    _sb_open = true; _sb_sub = false;
    _sb_one = false; _sb_rename = false;
    _mn_rect_count = 0;
    test_ctx_init(ctx, 400, 300);
    _sb_frame(ctx, 300, 250, false, false);
    _sb_frame(ctx, 300, 250, false, false);
}

TEST(submenu_anchors_beside_trigger_row) {
    WLX_Context ctx;
    _sb_reset(&ctx);
    ctx.backend.draw_rect = _mn_rec_rect;

    _sb_click(&ctx, 60, 95);                  // click "more": submenu opens
    ASSERT_TRUE(_sb_sub);
    _sb_frame(&ctx, 60, 95, false, false);    // item count now 2
    _mn_rect_count = 0;
    _sb_frame(&ctx, 60, 95, false, false);

    // Chrome flush to the parent's right edge (50+120) at the trigger row
    // (50 + 1*30), two inherited 30px rows tall.
    bool found = false;
    for (int i = 0; i < _mn_rect_count; i++) {
        WLX_Rect r = _mn_rects[i];
        if (r.x == 170.0f && r.y == 80.0f && r.w == 120.0f && r.h == 60.0f) {
            found = true;
        }
    }
    ASSERT_TRUE(found);

    wlx_context_destroy(&ctx);
}

// The bug pin: clicking the trigger of an OPEN submenu closes it cleanly -
// no outside-close on the press followed by a reopening toggle on release.
TEST(submenu_trigger_toggles_without_flicker) {
    WLX_Context ctx;
    _sb_reset(&ctx);

    _sb_click(&ctx, 60, 95);                  // open the submenu
    ASSERT_TRUE(_sb_sub);
    _sb_frame(&ctx, 60, 95, false, false);    // settle

    _sb_click(&ctx, 60, 95);                  // click "more" again
    ASSERT_TRUE(!_sb_sub);                    // closed...
    ASSERT_TRUE(_sb_open);                    // ...parent untouched by the toggle
    _sb_frame(&ctx, 200, 95, false, false);   // settle
    ASSERT_TRUE(!_sb_sub);                    // ...and stays closed
    // The old "rename" position is empty space now: nothing fires there
    // (that empty-space press closes the parent too - by design).
    _sb_click(&ctx, 200, 95);
    ASSERT_TRUE(!_sb_rename);

    wlx_context_destroy(&ctx);
}

TEST(submenu_item_click_closes_the_whole_chain) {
    WLX_Context ctx;
    _sb_reset(&ctx);

    _sb_click(&ctx, 60, 95);                  // open the submenu
    _sb_frame(&ctx, 200, 95, false, false);   // settle
    _sb_click(&ctx, 200, 95);                 // "rename"
    ASSERT_TRUE(_sb_rename);
    ASSERT_TRUE(!_sb_sub);                    // submenu closed by its item
    ASSERT_TRUE(!_sb_open);                   // ...and its parent with it

    wlx_context_destroy(&ctx);
}

// A parent leaf declared BEFORE the submenu closes the parent; the submenu's
// caller-owned flag must not survive (the core clears it - consumers no
// longer need `if (!open) sub = false;`), and a parent that re-opens with a
// stale submenu flag shows no stale submenu.
TEST(submenu_flag_clears_when_parent_item_closes_chain) {
    WLX_Context ctx;
    _sb_reset(&ctx);

    _sb_click(&ctx, 60, 95);                  // open the submenu via "more"
    ASSERT_TRUE(_sb_sub);
    _sb_frame(&ctx, 60, 65, false, false);    // settle over "one"
    _sb_click(&ctx, 60, 65);                  // "one": a leaf before the submenu
    ASSERT_TRUE(_sb_one);
    ASSERT_TRUE(!_sb_open);                   // parent closed by its item...
    ASSERT_TRUE(!_sb_sub);                    // ...and the submenu flag with it

    // Stale flag on reopen: the parent's first frame clears it. (One closed
    // frame first - that is what every real close/reopen sequence has.)
    _sb_frame(&ctx, 300, 250, false, false);
    _sb_open = true; _sb_sub = true;
    _sb_frame(&ctx, 300, 250, false, false);
    ASSERT_TRUE(_sb_open);
    ASSERT_TRUE(!_sb_sub);

    wlx_context_destroy(&ctx);
}

// A menu button declared INSIDE a scroll panel: items below the base
// viewport still take the press (the list escapes the panel for input).
// Geometry: panel viewport 0..150; face 70..100; items 100..130 / 130..160
// / 160..190 (the last outside the viewport).
static bool _mbp_open = false, _mbp_c = false;

static void _mbp_frame(WLX_Context *ctx, int mx, int my, bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    wlx_layout_begin_s(ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(150), WLX_SLOT_PX(150)), .padding = 0, .gap = 0);
    wlx_scroll_panel_begin(ctx, 100.0f, .padding = 0);
    wlx_layout_begin_s(ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(70), WLX_SLOT_PX(30)), .padding = 0, .gap = 0);
    wlx_widget(ctx, .pos = 0, .height = 70);
    if (wlx_menu_button_begin(ctx, "open", &_mbp_open,
            .height = 30, .row_height = 30, .pos = 1)) {
        (void)wlx_menu_item(ctx, "a");
        (void)wlx_menu_item(ctx, "b");
        _mbp_c |= wlx_menu_item(ctx, "c");
        wlx_menu_end(ctx);
    }
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

TEST(menu_inside_scroll_panel_item_below_viewport_clicks) {
    WLX_Context ctx;
    _mbp_open = false; _mbp_c = false;
    test_ctx_init(&ctx, 400, 300);
    _mbp_frame(&ctx, 200, 250, false, false);   // warm
    _mbp_frame(&ctx, 200, 250, false, false);

    _mbp_frame(&ctx, 10, 85, true, true);        // open via the face
    _mbp_frame(&ctx, 10, 85, false, false);
    ASSERT_TRUE(_mbp_open);
    _mbp_frame(&ctx, 10, 175, false, false);     // settle over "c" (outside the viewport)
    _mbp_frame(&ctx, 10, 175, true, true);
    _mbp_frame(&ctx, 10, 175, false, false);
    ASSERT_TRUE(_mbp_c);
    ASSERT_TRUE(!_mbp_open);                     // the leaf closed the menu

    wlx_context_destroy(&ctx);
}

// The menu-button face is the button face: same options, same slot, same
// draw stream as a wlx_button (closed menu), plain and hovered.
static Test_Stream _mfe_record(WLX_Context *ctx, bool menu_button, int mx, int my) {
    static bool open = false;
    test_frame_begin(ctx, mx, my, false, false);
    test_stream_reset();
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(40)), .padding = 0);
    if (menu_button) {
        if (wlx_menu_button_begin(ctx, "open", &open, .height = 40,
                .font_size = 20, .border_width = 2, .roundness = 0,
                .content_padding = 6, .hover_brightness = 0.3f)) {
            wlx_menu_end(ctx);
        }
    } else {
        (void)wlx_button(ctx, "open", .height = 40,
            .font_size = 20, .border_width = 2, .roundness = 0,
            .content_padding = 6, .hover_brightness = 0.3f);
    }
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return test_stream_take();
}

TEST(menu_button_face_draws_like_a_button) {
    WLX_Context a, b;
    test_ctx_init(&a, 400, 300); test_stream_install(&a);
    test_ctx_init(&b, 400, 300); test_stream_install(&b);

    _mfe_record(&a, true, 300, 250);  _mfe_record(&b, false, 300, 250);
    Test_Stream da = _mfe_record(&a, true, 300, 250);
    Test_Stream db = _mfe_record(&b, false, 300, 250);
    ASSERT_TRUE(da.count >= 2);
    ASSERT_TRUE(test_stream_equal(&da, &db));

    _mfe_record(&a, true, 20, 20);  _mfe_record(&b, false, 20, 20);
    Test_Stream ha = _mfe_record(&a, true, 20, 20);
    Test_Stream hb = _mfe_record(&b, false, 20, 20);
    ASSERT_TRUE(test_stream_equal(&ha, &hb));
    ASSERT_TRUE(!test_stream_equal(&da, &ha));

    wlx_context_destroy(&a);
    wlx_context_destroy(&b);
}

// The same pair in a 10 px slot with no explicit height: each face
// resolves its own min_height (font_size), so both grow to 20 px.
static Test_Stream _mfe_record_slot(WLX_Context *ctx, bool menu_button, float slot_px) {
    static bool open = false;
    test_frame_begin(ctx, 300, 250, false, false);
    test_stream_reset();
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(slot_px)), .padding = 0);
    if (menu_button) {
        if (wlx_menu_button_begin(ctx, "open", &open, .font_size = 20,
                .border_width = 2, .roundness = 0, .content_padding = 6)) {
            wlx_menu_end(ctx);
        }
    } else {
        (void)wlx_button(ctx, "open", .font_size = 20, .border_width = 2,
            .roundness = 0, .content_padding = 6);
    }
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return test_stream_take();
}

TEST(menu_button_face_draws_like_a_button_in_a_short_slot) {
    WLX_Context a, b;
    test_ctx_init(&a, 400, 300); test_stream_install(&a);
    test_ctx_init(&b, 400, 300); test_stream_install(&b);
    _mfe_record_slot(&a, true, 10.0f); _mfe_record_slot(&b, false, 10.0f);
    Test_Stream da = _mfe_record_slot(&a, true, 10.0f);
    Test_Stream db = _mfe_record_slot(&b, false, 10.0f);
    ASSERT_TRUE(da.count >= 2 && db.count >= 2);
    // The face spans the 20 unit slot: its border (the second command)
    // takes the whole rect, the fill stops under the opaque border.
    ASSERT_EQ_INT(2, db.cmds[1].kind);
    ASSERT_EQ_F(db.cmds[1].rect.h, 20.0f, 0.01f);
    ASSERT_EQ_F(da.cmds[0].rect.h, db.cmds[0].rect.h, 0.01f);
    ASSERT_TRUE(test_stream_equal(&da, &db));
    wlx_context_destroy(&a);
    wlx_context_destroy(&b);
}

// In a panel body every slot is CONTENT: the three button-like faces
// (button, dropdown, menu button) measure their font_size tall.
static float _mfe_fill_h(const Test_Stream *st, WLX_Color c) {
    for (int i = 0; i < st->count; i++) {
        const Test_Stream_Cmd *k = &st->cmds[i];
        if ((k->kind == 1 || k->kind == 3) && k->color.r == c.r && k->color.g == c.g
                && k->color.b == c.b && k->color.a == c.a) {
            return k->rect.h;
        }
    }
    return -1.0f;
}

TEST(menu_button_face_height_in_content_slot) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_stream_install(&ctx);
    static const char *opts[] = { "a", "b" };
    WLX_Color cb = { 200, 10, 10, 255 }, cd = { 10, 200, 10, 255 }, cm = { 10, 10, 200, 255 };
    bool open = false;
    int sel = 0;
    for (int frame = 0; frame < 2; frame++) {
        test_frame_begin(&ctx, 390, 290, false, false);
        test_stream_reset();
        wlx_panel_begin(&ctx);
            (void)wlx_button(&ctx, "b", .font_size = 16, .back_color = cb, .border_width = 0);
            (void)wlx_dropdown(&ctx, "d", &sel, opts, 2, .font_size = 16, .back_color = cd,
                .border_width = 0);
            if (wlx_menu_button_begin(&ctx, "m", &open, .font_size = 16, .back_color = cm,
                    .border_width = 0)) {
                wlx_menu_end(&ctx);
            }
        wlx_panel_end(&ctx);
        test_frame_end(&ctx);
    }
    float hb = _mfe_fill_h(&_test_stream, cb);
    float hd = _mfe_fill_h(&_test_stream, cd);
    float hm = _mfe_fill_h(&_test_stream, cm);
    ASSERT_EQ_F(hb, 16.0f, 0.01f);
    ASSERT_EQ_F(hd, 16.0f, 0.01f);
    ASSERT_EQ_F(hm, 16.0f, 0.01f);
    wlx_context_destroy(&ctx);
}

// The menu stack is heap-backed: NULL until a menu opens, allocated once
// (the pointer never changes - frame pointers stay valid), and released by
// wlx_context_destroy (leak-checked under ASan).
TEST(menu_stack_allocated_once_and_freed) {
    WLX_Context ctx;
    _mn_reset(&ctx, false, false);            // two warm frames, menu closed
    ASSERT_TRUE(ctx.menu_stack == NULL);      // no menu body yet

    _mn_open = true;
    _mn_frame(&ctx, 300, 200, false, false);  // menu body built: stack allocated
    WLX_Menu_Call *stack = ctx.menu_stack;
    ASSERT_TRUE(stack != NULL);
    ASSERT_TRUE(ctx.menu_stack_count == 0);   // balanced after the frame

    _mn_click(&ctx, 60, 125);                 // "more": submenu opens (nesting)
    _mn_frame(&ctx, 60, 125, false, false);
    ASSERT_TRUE(_mn_sub_open);
    ASSERT_TRUE(ctx.menu_stack == stack);     // same block, no reallocation

    _mn_open = false; _mn_sub_open = false;
    _mn_frame(&ctx, 300, 200, false, false);  // closed again: block retained
    ASSERT_TRUE(ctx.menu_stack == stack);

    wlx_context_destroy(&ctx);               // frees it (ASan leak check)
    ASSERT_TRUE(ctx.menu_stack == NULL);
}

// ============================================================================
// By keyboard: the ring in the menu, in its submenus, and back
// ============================================================================

// Page buttons 0 and 2 and the opener 1 in an .arrow_nav column, and a menu of
// up to three levels. Level L has items L * 10 + 0 .. 3: 0 is plain, 1 opens
// level L + 1 (in the third it is plain too), 2 is .keep_open, and 3 closes
// its own level from the application's code.
static struct {
    bool open[3];
    int  form;       // the first level: 0 wlx_menu_begin (1 is a button), 1 wlx_menu_button_begin
    int  nest;       // the others: 0 wlx_submenu_begin, 1 wlx_menu_begin, 2 wlx_menu_button_begin
    bool early;      // the menu is drawn before the page (form 0)
    bool guarded;    // begin is called only while the menu is open (form 0)
    bool own;        // item 0 is a button of the application's, which closes everything itself
    bool shut;       // the application closes the menu before the call, for one frame
    bool title;      // every level starts with a widget that is only hovered
    bool extra;      // a context menu of the first level's, right after its submenu
} _mk;

static void _mk_level(FS *t, int L);

static bool _mk_item(FS *t, int n, bool keep_open) {
    bool has = false, hit;
    wlx_push_id(&t->ctx, (size_t)(n + 1));
    if (_mk.own && n % 10 == 0) {
        hit = wlx_button(&t->ctx, "own", .height = 20, .out_focused = &has, .take_focus = t->ask == n,
                         .disabled = t->off == n);
        if (hit) memset(_mk.open, 0, sizeof _mk.open);
    } else {
        hit = wlx_menu_item(&t->ctx, "i", .keep_open = keep_open, .out_focused = &has,
                            .take_focus = t->ask == n, .disabled = t->off == n);
    }
    wlx_pop_id(&t->ctx);
    fs_say(t, n, has);
    if (hit) { t->clicked = n; t->clicks++; }
    return hit;
}

// The widget that opens level L, and that level when it is a menu button.
static void _mk_button_and_level(FS *t, int n, int L) {
    bool has = false;
    bool shown = wlx_menu_button_begin(&t->ctx, "m", &_mk.open[L - 1], .height = L == 1 ? 30 : 20, .row_height = 20,
        .list_width = 100, .out_focused = &has, .take_focus = t->ask == n, .disabled = t->off == n);
    fs_say(t, n, has);
    if (shown) { _mk_level(t, L); wlx_menu_end(&t->ctx); }
}

static void _mk_level(FS *t, int L) {
    WLX_Context *ctx = &t->ctx;
    if (_mk.title) {
        WLX_Rect r = wlx_rect(0, 0, 10, 10);
        wlx_get_interaction(ctx, r, WLX_INTERACT_HOVER);
    }
    _mk_item(t, L * 10, false);
    if (L == 3) {
        _mk_item(t, 31, false);
    } else {
        bool *open = &_mk.open[L];
        wlx_push_id(ctx, (size_t)(100 + L));
        if (_mk.nest == 2) {
            _mk_button_and_level(t, L * 10 + 1, L + 1);
        } else {
            if (_mk_item(t, L * 10 + 1, true)) *open = !*open;
            if (_mk.nest == 0 ? wlx_submenu_begin(ctx, open)
                              : wlx_menu_begin(ctx, open, 220 + 110 * (float)L, 120, .width = 100, .row_height = 20)) {
                _mk_level(t, L + 1);
                wlx_menu_end(ctx);
            }
            if (_mk.extra && L == 1 && wlx_menu_begin(ctx, &t->on, 400, 300, .width = 100, .row_height = 20)) {
                _mk_item(t, 40, false);
                wlx_menu_end(ctx);
            }
        }
        wlx_pop_id(ctx);
    }
    _mk_item(t, L * 10 + 2, true);
    if (_mk_item(t, L * 10 + 3, true)) _mk.open[L - 1] = false;
}

static void _mk_menu(FS *t) {
    if (_mk.guarded && !_mk.open[0]) return;
    if (wlx_menu_begin(&t->ctx, &_mk.open[0], 220, 100, .width = 100, .row_height = 20)) {
        _mk_level(t, 1);
        wlx_menu_end(&t->ctx);
    }
}

static void _mk_body(FS *t) {
    WLX_Context *ctx = &t->ctx;
    if (_mk.shut) _mk.open[0] = false;
    _mk.shut = false;
    if (_mk.form == 0 && _mk.early) _mk_menu(t);
    wlx_layout_begin_auto(ctx, WLX_VERT, 30, .arrow_nav = true);
    fs_button(t, 0, 30);
    if (_mk.form == 0) {
        if (fs_button(t, 1, 30)) _mk.open[0] = !_mk.open[0];
    } else {
        _mk_button_and_level(t, 1, 1);
    }
    fs_button(t, 2, 30);
    wlx_layout_end(ctx);
    if (_mk.form == 0 && !_mk.early) _mk_menu(t);
}

// form also counts the ways to draw wlx_menu_begin: 2 before the page, 3 only
// while it is open.
enum { MK_FORMS = 4 };
static void _mk_init(FS *t, int form, int nest) {
    memset(&_mk, 0, sizeof _mk);
    _mk.form = form == 1;
    _mk.early = form == 2;
    _mk.guarded = form == 3;
    _mk.nest = nest;
    fs_init(t, _mk_body, 700, 400);
}
static int _mk_depth(void) { return !_mk.open[0] ? 0 : !_mk.open[1] ? 1 : !_mk.open[2] ? 2 : 3; }

static void _mk_settle(FS *t) { fs_frame(t); fs_frame(t); }
static void _mk_ring_at(FS *t, int n) { t->ask = n; _mk_settle(t); }
static int _mk_press(FS *t, WLX_Key_Code key) { fs_key(t, key); _mk_settle(t); return t->ring; }

// A click on item i of the first level, or on the opener (-1).
static void _mk_click_at(FS *t, int i) {
    int x = 50, y = 45;
    if (i >= 0) { x = _mk.form ? 50 : 270; y = (_mk.form ? 60 : 100) + 20 * i + 10; }
    fs_click(t, x, y);
}

TEST(menu_opened_by_key_takes_the_ring_and_gives_it_back) {
    static const WLX_Key_Code keys[] = { WLX_KEY_ENTER, WLX_KEY_SPACE };
    for (int form = 0; form < MK_FORMS; form++) {
        for (int k = 0; k < 2; k++) {
            FS t;
            _mk_init(&t, form, 0);
            _mk_ring_at(&t, 1);
            for (int round = 0; round < 3; round++) {
                t.off = round == 1 ? 10 : -1;                       // the first item disabled
                _mk.own = round == 2;                               // or the application's own
                int first = round == 1 ? 11 : 10;
                ASSERT_EQ_INT(1, fs_key(&t, keys[k]));
                fs_frame(&t);
                if (form == 2) fs_frame(&t);                        // drawn before its button: a frame later
                ASSERT_EQ_INT(first, t.ring);
                ASSERT_EQ_INT(1, _mk_depth());
                ASSERT_EQ_INT(first + 1, fs_key(&t, WLX_KEY_DOWN));
                ASSERT_FALSE(t.left_over);
                ASSERT_EQ_INT(first, fs_key(&t, WLX_KEY_UP));
                ASSERT_EQ_INT(13, fs_key(&t, WLX_KEY_UP));          // around, inside the menu
                ASSERT_FALSE(t.left_over);
                ASSERT_EQ_INT(12, fs_repeat(&t, WLX_KEY_UP));
                fs_key(&t, WLX_KEY_ENTER);                          // .keep_open
                _mk_settle(&t);
                ASSERT_EQ_INT(12, t.clicked);
                ASSERT_EQ_INT(12, t.ring);
                ASSERT_EQ_INT(1, _mk_depth());
                // Closed by an item, by Escape, by the item's code, and by the
                // application before the call.
                for (int way = 0; way < 4; way++) {
                    if (way > 0) ASSERT_EQ_INT(first, _mk_press(&t, keys[k]));
                    if (way == 0 && first == 11) { fs_key(&t, WLX_KEY_ESCAPE); fs_frame(&t); ASSERT_EQ_INT(1, t.ring); continue; }
                    if (way == 0) { t.in.keys_pressed[WLX_KEY_DOWN] = true; fs_frame(&t); fs_key(&t, WLX_KEY_DOWN); ASSERT_EQ_INT(10, t.ring); fs_key(&t, WLX_KEY_ENTER); ASSERT_EQ_INT(10, t.clicked); }
                    if (way == 1) fs_key(&t, WLX_KEY_ESCAPE);
                    if (way == 2) { fs_key(&t, WLX_KEY_UP); ASSERT_EQ_INT(13, t.ring); fs_key(&t, WLX_KEY_ENTER); }
                    if (way == 3) { _mk.shut = true; fs_frame(&t); }
                    ASSERT_EQ_INT(0, _mk_depth());
                    fs_frame(&t);
                    if (form == 3 && way == 3) {
                        // Its begin was not called again: nobody could give it back.
                        ASSERT_EQ_INT(-1, t.ring);
                        _mk_ring_at(&t, 1);
                    }
                    ASSERT_EQ_INT(1, t.ring);
                    fs_frame(&t);
                    ASSERT_EQ_INT(1, t.ring);
                }
            }
            fs_done(&t);
        }
    }
}

TEST(menu_opened_by_mouse_shows_the_ring_with_the_first_arrow) {
    for (int form = 0; form < MK_FORMS; form++) {
        for (int c = 0; c < 3; c++) {
            FS t;
            _mk_init(&t, form, 0);
            if (c == 1) t.off = 10;
            _mk_click_at(&t, -1);
            ASSERT_EQ_INT(1, _mk_depth());
            _mk_settle(&t);
            ASSERT_EQ_INT(-1, t.ring);
            if (c == 2) { t.in.mouse_x = _mk.form ? 50 : 270; t.in.mouse_y = (_mk.form ? 60 : 100) + 50; }
            fs_frame(&t);
            ASSERT_EQ_INT(10 + c, fs_key(&t, WLX_KEY_DOWN));
            ASSERT_FALSE(t.left_over);
            ASSERT_EQ_INT(11 + c, fs_key(&t, WLX_KEY_DOWN));
            fs_done(&t);
        }
        // A choice with the mouse, a press beside the menu, and one on its
        // button: the press took the ring, so nothing goes back.
        for (int c = 0; c < 3; c++) {
            FS t;
            _mk_init(&t, form, 0);
            _mk_ring_at(&t, 1);
            ASSERT_EQ_INT(10, _mk_press(&t, WLX_KEY_ENTER));
            if (c == 0) _mk_click_at(&t, 0);
            if (c == 1) fs_click(&t, 600, 300);
            if (c == 2) { if (form != 1) { fs_done(&t); continue; } _mk_click_at(&t, -1); }
            _mk_settle(&t);
            ASSERT_EQ_INT(0, _mk_depth());
            ASSERT_EQ_INT(-1, t.ring);
            fs_done(&t);
        }
        // Escape gives the ring to the menu's button also after the mouse. A
        // menu without one gives back only what it found.
        FS t;
        _mk_init(&t, form, 0);
        _mk_click_at(&t, -1);
        ASSERT_EQ_INT(form == 1 ? 1 : -1, _mk_press(&t, WLX_KEY_ESCAPE));
        ASSERT_EQ_INT(0, _mk_depth());
        // Enter on the button under the pointer opens it as Enter does.
        t.in.mouse_x = 50; t.in.mouse_y = 45;
        t.ctx.interaction.focus_id = 0;
        fs_frame(&t);
        ASSERT_EQ_INT(form == 2 ? -1 : 10, _mk_press(&t, WLX_KEY_ENTER));
        ASSERT_EQ_INT(1, _mk_depth());
        ASSERT_EQ_INT(form == 1 ? 1 : -1, _mk_press(&t, WLX_KEY_ESCAPE));
        fs_done(&t);
    }
}

TEST(menu_gives_way_to_a_request_of_the_application) {
    for (int form = 0; form < MK_FORMS; form++) {
        for (int to = 0; to < 3; to += 2) {
            for (int when = 0; when < 4; when++) {
                FS t;
                _mk_init(&t, form, 0);
                _mk_ring_at(&t, 1);
                if (when == 0) {
                    t.ask = to;
                    fs_key(&t, WLX_KEY_ENTER);
                } else {
                    ASSERT_EQ_INT(10, _mk_press(&t, WLX_KEY_ENTER));
                    t.ask = to;
                    if (when == 1) fs_key(&t, WLX_KEY_ENTER);
                    if (when == 2) fs_key(&t, WLX_KEY_ESCAPE);
                    if (when == 3) { _mk.shut = true; fs_frame(&t); }
                    ASSERT_EQ_INT(0, _mk_depth());
                }
                fs_frame(&t);
                // Drawn before its button, the menu opens a frame after the
                // key: the application asked first, and the menu was opened
                // with the ring showing.
                ASSERT_EQ_INT(to, t.ring);
                if (!(form == 2 && when == 0)) {
                    _mk_settle(&t);
                    ASSERT_EQ_INT(to, t.ring);
                }
                fs_done(&t);
            }
            // Asked for on an item as the menu opens: that one.
            FS t;
            _mk_init(&t, form, 0);
            _mk_ring_at(&t, 1);
            if (form == 2) fs_key(&t, WLX_KEY_ENTER);
            t.ask = 12;
            if (form == 2) fs_frame(&t); else fs_key(&t, WLX_KEY_ENTER);
            fs_frame(&t);
            ASSERT_EQ_INT(12, t.ring);
            fs_done(&t);
        }
    }
}

// Two keys in frames next to each other: the menu closes and opens again.
TEST(menu_closed_and_opened_at_once_takes_the_ring_again) {
    for (int form = 0; form < MK_FORMS; form++) {
        FS t;
        _mk_init(&t, form, 0);
        _mk_ring_at(&t, 1);
        ASSERT_EQ_INT(10, _mk_press(&t, WLX_KEY_ENTER));
        fs_key(&t, WLX_KEY_ENTER);
        ASSERT_EQ_INT(0, _mk_depth());
        ASSERT_EQ_INT(1, fs_key(&t, WLX_KEY_ENTER));
        _mk_settle(&t);
        ASSERT_EQ_INT(1, _mk_depth());
        ASSERT_EQ_INT(10, t.ring);
        fs_done(&t);
    }
}

// The ring is on the page although the menu is open, for a while (late 0) or
// since this very frame (late 1): when the application closes the menu, it
// stays there.
TEST(menu_closing_leaves_a_ring_on_the_page_alone) {
    for (int form = 0; form < MK_FORMS; form++) {
        for (int to = 0; to < 3; to += 2) {
            for (int late = 0; late < 2; late++) {
                FS t;
                _mk_init(&t, form, 0);
                _mk_ring_at(&t, 1);
                ASSERT_EQ_INT(10, _mk_press(&t, WLX_KEY_ENTER));
                t.ask = to;
                fs_frame(&t);
                if (!late) _mk_settle(&t);
                ASSERT_EQ_INT(1, _mk_depth());
                _mk.shut = true;
                fs_frame(&t);
                ASSERT_EQ_INT(to, t.ring);
                _mk_settle(&t);
                ASSERT_EQ_INT(to, t.ring);
                fs_done(&t);
            }
        }
    }
}

// The first item is the first that can have the ring, not one that is only
// hovered.
TEST(menu_ring_starts_on_an_item_that_can_have_it) {
    for (int form = 0; form < MK_FORMS; form++) {
        FS t;
        _mk_init(&t, form, 0);
        _mk.title = true;
        _mk_ring_at(&t, 1);
        ASSERT_EQ_INT(10, _mk_press(&t, WLX_KEY_ENTER));
        fs_key(&t, WLX_KEY_DOWN);
        ASSERT_EQ_INT(20, _mk_press(&t, WLX_KEY_RIGHT));
        fs_done(&t);
    }
}

// Every key against a model of what it should do: which level is open, where
// the ring is, and whether the application still sees the arrow.
TEST(menu_every_key_against_a_model) {
    static const WLX_Key_Code keys[] = { WLX_KEY_UP, WLX_KEY_DOWN, WLX_KEY_LEFT, WLX_KEY_RIGHT, WLX_KEY_ENTER, WLX_KEY_TAB,
                                         WLX_KEY_RIGHT, WLX_KEY_DOWN, WLX_KEY_ENTER, WLX_KEY_ESCAPE };
    unsigned seed = 7;
    int deepest = 0;
    for (int form = 0; form < MK_FORMS; form++) {
        for (int nest = 0; nest < 3; nest++) {
            for (int variant = 0; variant < 4; variant++) {
                FS t;
                _mk_init(&t, form, nest);
                _mk.own = variant == 1;
                t.off = variant == 2 ? 11 : variant == 3 ? 20 : -1;
                _mk_ring_at(&t, 1);
                int depth = 0, at = 1;
                for (int step = 0; step < 250; step++) {
                    seed = seed * 1103515245u + 12345u;
                    WLX_Key_Code key = keys[(seed >> 16) % 10];
                    if (depth == 0 && key == WLX_KEY_ESCAPE) continue;      // drops the ring, as anywhere
                    int L = depth, i = at % 10, n = depth ? 4 : 3;
                    int was = at, was_depth = depth;
                    int dir = key == WLX_KEY_UP ? -1 : key == WLX_KEY_DOWN || key == WLX_KEY_TAB ? 1 : 0;
                    bool opens = depth == 0 ? at == 1 : i == 1 && L < 3;
                    if (dir != 0) {
                        do { i = (i + dir + n) % n; } while (L * 10 + i == t.off);
                        at = L * 10 + i;
                    } else if (opens && (key == WLX_KEY_ENTER || (key == WLX_KEY_RIGHT && depth > 0))) {
                        depth++;
                        at = depth * 10 == t.off ? depth * 10 + 1 : depth * 10;
                    } else if ((key == WLX_KEY_LEFT && depth > 1) || (key == WLX_KEY_ENTER && depth > 0 && i == 3)) {
                        depth--;
                        at = depth ? depth * 10 + 1 : 1;
                    } else if (key == WLX_KEY_ESCAPE || (key == WLX_KEY_ENTER && depth > 0 && i != 2)) {
                        depth = 0;
                        at = 1;
                    }
                    fs_key(&t, key);
                    bool arrow = key == WLX_KEY_UP || key == WLX_KEY_DOWN || key == WLX_KEY_LEFT || key == WLX_KEY_RIGHT;
                    bool left = t.left_over;
                    int first = t.ring;
                    _mk_settle(&t);
                    if (t.ring != at || _mk_depth() != depth || (arrow && left != (at == was && depth == was_depth))) {
                        fprintf(stderr, "form %d nest %d variant %d step %d key %d from %d: ring %d want %d, depth %d want %d, left over %d (ring in the key's frame %d)\n",
                            form, nest, variant, step, (int)key, was, t.ring, at, _mk_depth(), depth, left, first);
                    }
                    ASSERT_EQ_INT(at, t.ring);
                    ASSERT_EQ_INT(depth, _mk_depth());
                    if (arrow) ASSERT_EQ_INT(at == was && depth == was_depth, left);
                    if (depth > deepest) deepest = depth;
                }
                fs_done(&t);
            }
        }
    }
    ASSERT_EQ_INT(3, deepest);
}

// The key that opens or closes a submenu does it in its own frame, and the
// ring follows a frame later. Held, Left closes one level per repeat.
TEST(submenu_right_and_left) {
    for (int nest = 0; nest < 3; nest++) {
        FS t;
        _mk_init(&t, 1, nest);
        _mk_ring_at(&t, 1);
        _mk_press(&t, WLX_KEY_ENTER);
        ASSERT_EQ_INT(11, fs_key(&t, WLX_KEY_DOWN));
        fs_mod_key(&t, WLX_KEY_RIGHT, WLX_MOD_CTRL);
        ASSERT_EQ_INT(1, _mk_depth());                          // the application's
        ASSERT_TRUE(t.left_over);
        ASSERT_EQ_INT(11, fs_key(&t, WLX_KEY_RIGHT));
        ASSERT_EQ_INT(2, _mk_depth());
        fs_frame(&t);
        ASSERT_EQ_INT(20, t.ring);
        fs_key(&t, WLX_KEY_DOWN);
        _mk_press(&t, WLX_KEY_RIGHT);
        ASSERT_EQ_INT(30, t.ring);
        fs_repeat(&t, WLX_KEY_LEFT);
        ASSERT_EQ_INT(2, _mk_depth());
        fs_frame(&t);
        ASSERT_EQ_INT(21, t.ring);
        fs_repeat(&t, WLX_KEY_LEFT);
        fs_frame(&t);
        ASSERT_EQ_INT(1, _mk_depth());
        ASSERT_EQ_INT(11, t.ring);
        fs_repeat(&t, WLX_KEY_LEFT);
        fs_frame(&t);
        ASSERT_EQ_INT(1, _mk_depth());                          // Left never closes the first
        ASSERT_EQ_INT(11, t.ring);
        // An application that closes a level elsewhere, before its call.
        _mk_press(&t, WLX_KEY_RIGHT);
        ASSERT_EQ_INT(20, t.ring);
        _mk.open[1] = false;
        fs_frame(&t);
        fs_frame(&t);
        ASSERT_EQ_INT(11, t.ring);
        // Opened with the mouse: no ring, then the first arrow, then Left.
        if (nest != 2) {
            _mk_click_at(&t, 1);
            ASSERT_EQ_INT(2, _mk_depth());
            ASSERT_EQ_INT(-1, t.ring);
            ASSERT_EQ_INT(20, fs_key(&t, WLX_KEY_DOWN));
            ASSERT_EQ_INT(11, _mk_press(&t, WLX_KEY_LEFT));
        }
        fs_done(&t);
    }
}

// A second menu right after a submenu, with no item of its own before it: a
// context menu. Right opens the submenu alone, and nothing in that submenu
// opens the other one. It gives the ring back to the item that had it.
TEST(submenu_an_item_opens_one_menu) {
    for (int nest = 0; nest < 2; nest++) {
        FS t;
        _mk_init(&t, 1, nest);
        _mk.extra = true;
        _mk_ring_at(&t, 1);
        _mk_press(&t, WLX_KEY_ENTER);
        fs_key(&t, WLX_KEY_DOWN);
        ASSERT_EQ_INT(20, _mk_press(&t, WLX_KEY_RIGHT));
        ASSERT_FALSE(t.on);
        ASSERT_EQ_INT(23, fs_key(&t, WLX_KEY_UP));              // drawn right before the other menu
        fs_key(&t, WLX_KEY_RIGHT);
        ASSERT_TRUE(t.left_over);
        ASSERT_FALSE(t.on);
        ASSERT_EQ_INT(11, _mk_press(&t, WLX_KEY_LEFT));
        ASSERT_EQ_INT(12, fs_key(&t, WLX_KEY_DOWN));
        t.on = true;
        _mk_settle(&t);
        ASSERT_EQ_INT(40, t.ring);
        ASSERT_EQ_INT(12, _mk_press(&t, WLX_KEY_LEFT));
        ASSERT_FALSE(t.on);
        ASSERT_EQ_INT(1, _mk_depth());
        fs_done(&t);
    }
}

// An item that opens a dialog, in the same frame or in the next, before or
// after the menu's call: the dialog's button has the ring in the end.
static void _mk_dialog(FS *t) {
    WLX_Rect r = { 300, 200, 200, 40 };
    wlx_overlay_begin(&t->ctx, 1, r);
    t->ask = t->on2 ? -1 : 50;
    t->on2 = true;
    fs_button(t, 50, 40);
    wlx_overlay_end(&t->ctx);
}
static void _mk_dialog_body(FS *t) {
    bool ask = t->on;
    if (ask && t->a) _mk_dialog(t);
    _mk_body(t);
    if (t->clicked == 10) t->on = true;
    if (t->on && !t->a) _mk_dialog(t);
}

TEST(menu_item_opens_a_dialog_that_asks_for_the_focus) {
    for (int form = 0; form < MK_FORMS; form++) {
        for (int before = 0; before < 2; before++) {
            FS t;
            _mk_init(&t, form, 0);
            t.body = _mk_dialog_body;
            t.a = before;
            _mk_ring_at(&t, 1);
            ASSERT_EQ_INT(10, _mk_press(&t, WLX_KEY_ENTER));
            fs_key(&t, WLX_KEY_ENTER);
            fs_frame(&t);
            if (before) fs_frame(&t);
            ASSERT_EQ_INT(50, t.ring);
            _mk_settle(&t);
            ASSERT_EQ_INT(50, t.ring);
            fs_done(&t);
        }
    }
}

// ============================================================================
// Under a field that is being typed in
// ============================================================================

// Button 0, a text field, button 2, and a menu of items 10-12 that opens with
// Ctrl+P, or by itself while the field is typed in and holds text.
static struct {
    int    kind;        // the field: 0 inputbox, 1 textarea, 2 editor
    bool   suggests;    // open whenever the field is typed in and holds text
    bool   asks;        // item 10 asks for the focus as the menu opens
    bool   down_enters; // ... or on Down, while the field is typed in
    bool   search;      // the menu starts with a field of its own, which asks as it opens
    int    enter;       // Enter closes the menu: 1 in its body, 2 before its begin
    bool   button;      // it is a menu button's
    bool   grouped;     // the page is an .arrow_nav group
    bool   ask_field;   // the field asks for the focus
    bool   open, was_open, typing, searching;
    char   text[32], find[32];
    size_t length;
} _mt;

static void _mt_menu(FS *t, bool down) {
    WLX_Context *ctx = &t->ctx;
    bool first = _mt.open && !_mt.was_open;
    _mt.was_open = _mt.open;
    _mt.searching = false;
    float row = _mt.search ? 36 : 20;                   // a field needs 34
    if (_mt.button ? wlx_menu_button_begin(ctx, "m", &_mt.open, .height = 20, .row_height = row, .list_width = 100)
                   : wlx_menu_begin(ctx, &_mt.open, 0, 150, .width = 100, .row_height = row)) {
        if (_mt.search) {
            wlx_inputbox(ctx, "", _mt.find, sizeof _mt.find, .font_size = 10, .out_focused = &_mt.searching,
                         .take_focus = first);
        }
        for (int i = 0; i < 3; i++) {
            bool has = false;
            wlx_push_id(ctx, (size_t)i + 1);
            if (wlx_menu_item(ctx, "i", .out_focused = &has,
                    .take_focus = i == 0 && ((_mt.asks && first) || (_mt.down_enters && down)))) t->clicked = 10 + i;
            wlx_pop_id(ctx);
            fs_say(t, 10 + i, has);
        }
        if (_mt.enter == 1 && wlx_is_key_pressed(ctx, WLX_KEY_ENTER)) _mt.open = false;
        wlx_menu_end(ctx);
    }
}

static void _mt_body(FS *t) {
    WLX_Context *ctx = &t->ctx;
    bool down = _mt.open && _mt.typing && wlx_is_key_pressed(ctx, WLX_KEY_DOWN);
    if (_mt.enter == 2 && _mt.open && wlx_is_key_pressed(ctx, WLX_KEY_ENTER)) _mt.open = false;
    wlx_layout_begin_auto(ctx, WLX_VERT, 30, .arrow_nav = _mt.grouped);
    fs_button(t, 0, 30);
    wlx_layout_auto_slot_px(ctx, 60);
    if (_mt.kind == 0) wlx_inputbox(ctx, "", _mt.text, sizeof _mt.text, .height = 60, .out_focused = &_mt.typing, .take_focus = _mt.ask_field);
    if (_mt.kind == 1) wlx_textarea(ctx, "", _mt.text, sizeof _mt.text, .height = 60, .out_focused = &_mt.typing, .take_focus = _mt.ask_field);
    if (_mt.kind == 2) wlx_editor(ctx, NULL, _mt.text, sizeof _mt.text, &_mt.length, .height = 60, .out_focused = &_mt.typing, .take_focus = _mt.ask_field);
    fs_button(t, 2, 30);
    if (_mt.button) _mt_menu(t, down);
    wlx_layout_end(ctx);
    if (_mt.suggests && _mt.typing && _mt.text[0] != '\0') _mt.open = true;
    if (wlx_is_key_pressed(ctx, WLX_KEY_P) && wlx_mod_down(ctx, WLX_MOD_CTRL)) _mt.open = true;
    if (!_mt.button) _mt_menu(t, down);
}

static void _mt_type(FS *t, const char *text) {
    snprintf(t->in.text_input, sizeof t->in.text_input, "%s", text);
    fs_frame(t);
    t->in.text_input[0] = '\0';
    _mk_settle(t);
}
static void _mt_shortcut(FS *t) {
    fs_mod_key(t, WLX_KEY_P, WLX_MOD_CTRL);
    _mk_settle(t);
}

// The field typed in, reached with a click or with Tab, "ab" in it. The rest of
// _mt is set before.
static void _mt_init(FS *t, int kind, bool tab) {
    _mt.kind = kind;
    fs_init(t, _mt_body, 400, 300);
    if (tab) { fs_key(t, WLX_KEY_TAB); fs_key(t, WLX_KEY_TAB); }
    else fs_click(t, 50, 60);
    _mt_type(t, "ab");
}
#define MT_EACH(kind, tab) for (int kind = 0; kind < 3; kind++) for (int tab = 0; tab < 2; tab++)

// It opens while someone types, and the typing goes on. No arrow goes into it:
// the field uses those it needs, and the application hears of all four. Tab
// goes in, but not from the editor, where it types a tab.
TEST(menu_under_a_field_takes_no_arrow_from_it) {
    MT_EACH(kind, tab) for (int grouped = 0; grouped < 2; grouped++) {
        FS t;
        memset(&_mt, 0, sizeof _mt);
        _mt.suggests = true;
        _mt.grouped = grouped != 0;
        _mt_init(&t, kind, tab);
        ASSERT_TRUE(_mt.open);
        static const WLX_Key_Code arrows[] = { WLX_KEY_UP, WLX_KEY_RIGHT, WLX_KEY_DOWN, WLX_KEY_LEFT };
        for (int i = 0; i < 8; i++) {
            if (i < 4) fs_key(&t, arrows[i]); else fs_repeat(&t, arrows[i - 4]);
            ASSERT_TRUE(t.left_over);
            _mk_settle(&t);
            ASSERT_TRUE(_mt.open);
            ASSERT_TRUE(_mt.typing);
            ASSERT_EQ_INT(-1, t.ring);
        }
        fs_key(&t, WLX_KEY_END);
        fs_key(&t, WLX_KEY_LEFT);
        _mt_type(&t, "-");
        ASSERT_EQ_STR("a-b", _mt.text);
        if (kind < 2) {
            ASSERT_EQ_INT(10, _mk_press(&t, WLX_KEY_TAB));
            ASSERT_EQ_INT(11, _mk_press(&t, WLX_KEY_DOWN));
            ASSERT_FALSE(_mt.typing);
        }
        fs_done(&t);
    }
}

// Escape is the field's. It leaves the field and closes the menu, and the menu
// does not start the typing again: an application that shows its list while
// the field holds text would open it anew, and there would be no way out.
TEST(menu_under_a_field_lets_escape_leave_the_field) {
    MT_EACH(kind, tab) for (int button = 0; button < 2; button++) {
        FS t;
        memset(&_mt, 0, sizeof _mt);
        _mt.suggests = true;
        _mt.button = button != 0;
        _mt_init(&t, kind, tab);
        ASSERT_TRUE(_mt.typing && _mt.open);
        // The outline of a field reached with Tab stays, as without a menu, and
        // goes with the next Escape.
        for (int i = 0; i < 3; i++) {
            _mk_press(&t, WLX_KEY_ESCAPE);
            ASSERT_FALSE(_mt.typing || _mt.open);
            ASSERT_TRUE(t.ctx.interaction.active_id == 0);
            ASSERT_EQ_INT(tab && i == 0, t.ctx.interaction.focus_id != 0);
        }
        fs_done(&t);

        // Left with Enter, the menu still open: Escape does not go back to the
        // field either. (In the two others Enter adds a line.)
        if (kind == 0) {
            memset(&_mt, 0, sizeof _mt);
            _mt.button = button != 0;
            _mt_init(&t, kind, tab);
            _mt_shortcut(&t);
            _mk_press(&t, WLX_KEY_ENTER);
            ASSERT_TRUE(_mt.open);
            ASSERT_FALSE(_mt.typing);
            _mk_press(&t, WLX_KEY_ESCAPE);
            ASSERT_FALSE(_mt.open);
            ASSERT_FALSE(_mt.typing);
            fs_done(&t);
        }
        // The field gets the typing under an open menu.
        memset(&_mt, 0, sizeof _mt);
        _mt.button = button != 0;
        _mt_init(&t, kind, tab);
        _mk_press(&t, WLX_KEY_ESCAPE);
        t.ask = 2;
        _mk_settle(&t);
        _mt_shortcut(&t);
        ASSERT_EQ_INT(10, t.ring);
        _mt.ask_field = true;
        _mk_settle(&t);
        _mt.ask_field = false;
        ASSERT_TRUE(_mt.typing && _mt.open);
        _mk_press(&t, WLX_KEY_ESCAPE);
        ASSERT_FALSE(_mt.typing || _mt.open);
        ASSERT_EQ_INT(-1, t.ring);
        fs_done(&t);
    }
}

// Once the focus has been in the menu, the typing goes on when it closes,
// however the field was reached; the editor also keeps its caret.
TEST(menu_gives_the_typing_back) {
    enum { BY_TAB, ASKS, DOWN, WAYS };
    MT_EACH(kind, tab) for (int way = 0; way < WAYS; way++) for (int close = 0; close < 3; close++) {
        if (kind == 2 && way == BY_TAB) continue;
        FS t;
        memset(&_mt, 0, sizeof _mt);
        _mt.asks = way == ASKS;
        _mt.down_enters = way == DOWN;
        _mt_init(&t, kind, tab);
        fs_key(&t, WLX_KEY_LEFT);
        _mt_shortcut(&t);
        if (way == BY_TAB) _mk_press(&t, WLX_KEY_TAB);
        if (way == DOWN) _mk_press(&t, WLX_KEY_DOWN);
        ASSERT_EQ_INT(10, t.ring);
        ASSERT_FALSE(_mt.typing);
        ASSERT_EQ_INT(11, _mk_press(&t, WLX_KEY_DOWN));
        if (close == 0) _mk_press(&t, WLX_KEY_ESCAPE);
        if (close == 1) _mk_press(&t, WLX_KEY_ENTER);
        if (close == 2) { _mt.open = false; _mk_settle(&t); }
        ASSERT_EQ_INT(close == 1 ? 11 : -1, t.clicked);
        ASSERT_FALSE(_mt.open);
        ASSERT_TRUE(_mt.typing);
        _mt_type(&t, "-");
        ASSERT_EQ_STR(kind == 2 && way != DOWN ? "a-b" : "ab-", _mt.text);
        fs_done(&t);
    }
    // After a choice with the mouse, or a press beside the menu, nobody types.
    MT_EACH(kind, tab) for (int beside = 0; beside < 2; beside++) {
        FS t;
        memset(&_mt, 0, sizeof _mt);
        _mt.asks = true;
        _mt_init(&t, kind, tab);
        _mt_shortcut(&t);
        fs_click(&t, beside ? 300 : 50, beside ? 280 : 180);
        _mk_settle(&t);
        ASSERT_EQ_INT(beside ? -1 : 11, t.clicked);
        ASSERT_FALSE(_mt.open || _mt.typing);
        fs_done(&t);
    }
}

// A field in the menu, as in a command palette, has the focus in the menu, with
// an outline or without. Its arrows go on to the items.
TEST(menu_with_a_search_field_gives_the_typing_back) {
    MT_EACH(kind, tab) for (int close = 0; close < 5; close++) {
        FS t;
        memset(&_mt, 0, sizeof _mt);
        _mt.search = true;
        _mt.enter = close == 1 || close == 2 ? close : 0;
        _mt_init(&t, kind, tab);
        _mt_shortcut(&t);
        ASSERT_TRUE(_mt.searching);
        _mt_type(&t, "q");
        ASSERT_EQ_STR("q", _mt.find);
        ASSERT_EQ_STR("ab", _mt.text);
        if (close == 0) _mk_press(&t, WLX_KEY_ESCAPE);
        if (close == 1 || close == 2) _mk_press(&t, WLX_KEY_ENTER);
        if (close == 3) {
            ASSERT_EQ_INT(10, _mk_press(&t, WLX_KEY_DOWN));
            _mk_press(&t, WLX_KEY_ENTER);
        }
        if (close == 4) { fs_click(&t, 300, 280); _mk_settle(&t); }
        ASSERT_FALSE(_mt.open);
        ASSERT_EQ_INT(close != 4, _mt.typing);
        _mt_type(&t, "-");
        ASSERT_EQ_STR(close != 4 ? "ab-" : "ab", _mt.text);
        fs_done(&t);
    }
}

// The documentation's list of words: Down goes in, Enter takes a word and the
// typing goes on behind it, Escape leaves.
#include "fixtures/example_suggestions.h"

static Word _mw;
static void _mw_body(FS *t) {
    wlx_layout_begin_auto(&t->ctx, WLX_VERT, 40);
    word_field(&t->ctx, &_mw);
    wlx_layout_end(&t->ctx);
}

TEST(menu_suggestions_example_of_the_docs) {
    FS t;
    memset(&_mw, 0, sizeof _mw);
    fs_init(&t, _mw_body, 400, 300);
    fs_click(&t, 200, 20);
    _mt_type(&t, "a");
    ASSERT_TRUE(_mw.open && _mw.typing);
    _mk_press(&t, WLX_KEY_DOWN);
    ASSERT_FALSE(_mw.typing);
    _mk_press(&t, WLX_KEY_DOWN);
    _mk_press(&t, WLX_KEY_ENTER);
    ASSERT_EQ_STR("beta", _mw.text);
    ASSERT_TRUE(!_mw.open && _mw.typing);
    _mt_type(&t, "!");
    ASSERT_EQ_STR("beta!", _mw.text);
    ASSERT_TRUE(_mw.open);
    _mk_press(&t, WLX_KEY_ESCAPE);
    ASSERT_FALSE(_mw.open || _mw.typing);
    fs_done(&t);
}

// ============================================================================
// Opened again, side by side, and in neighbouring frames
// ============================================================================

// A context menu's items have the same ids each time it opens. Where the ring
// was, or what was clicked, the last time says nothing about this time.
TEST(menu_opened_again_starts_over) {
    for (int form = 0; form < MK_FORMS; form++) {
        for (int mouse = 0; mouse < 2; mouse++) {
            for (int pointer = 0; pointer < 2; pointer++) {
                FS t;
                _mk_init(&t, form, 0);
                _mk.open[0] = true;                     // by the application, no ring
                _mk_settle(&t);
                if (mouse) {
                    _mk_click_at(&t, 2);
                } else {
                    fs_key(&t, WLX_KEY_DOWN);
                    fs_key(&t, WLX_KEY_DOWN);
                    ASSERT_EQ_INT(12, fs_key(&t, WLX_KEY_DOWN));
                    fs_key(&t, WLX_KEY_ENTER);
                }
                ASSERT_EQ_INT(12, t.clicked);
                _mk.open[0] = false;
                t.in.mouse_clicked = true;              // drops the ring, beside everything
                _mk_settle(&t);
                _mk.open[0] = true;
                if (pointer) { t.in.mouse_x = _mk.form ? 50 : 270; t.in.mouse_y = (_mk.form ? 60 : 100) + 30; }
                _mk_settle(&t);
                ASSERT_EQ_INT(-1, t.ring);
                ASSERT_EQ_INT(pointer ? 11 : 10, fs_key(&t, WLX_KEY_DOWN));
                fs_done(&t);
            }
        }
    }
}

// Two menu buttons, 0 and 1, with items 10, 11 and 20, 21. A Left or Right that
// no menu used goes on to the other one, as a menu bar does it: a = 0 switches
// before the two are drawn, 1 after, 2 opens the one at once and closes the
// other a frame later.
static struct { bool open[2]; int shut; } _mr;
static void _mr_switch(FS *t) {
    if (_mr.shut >= 0) { _mr.open[_mr.shut] = false; _mr.shut = -1; }
    int at = _mr.open[0] ? 0 : _mr.open[1] ? 1 : -1;
    bool left = wlx_is_key_pressed(&t->ctx, WLX_KEY_LEFT), right = wlx_is_key_pressed(&t->ctx, WLX_KEY_RIGHT);
    if (at < 0 || left == right) return;
    if (t->a == 2) _mr.shut = at; else _mr.open[at] = false;
    _mr.open[1 - at] = true;
}
static void _mr_body(FS *t) {
    WLX_Context *ctx = &t->ctx;
    if (t->a != 1) _mr_switch(t);
    wlx_layout_begin_s(ctx, WLX_HORZ, WLX_SIZES(WLX_SLOT_PX(100), WLX_SLOT_PX(100)));
    for (int m = 0; m < 2; m++) {
        bool has = false;
        wlx_push_id(ctx, (size_t)m + 1);
        if (wlx_menu_button_begin(ctx, "m", &_mr.open[m], .height = 30, .row_height = 20, .out_focused = &has)) {
            for (int i = 0; i < 2; i++) {
                bool on = false;
                wlx_push_id(ctx, (size_t)i + 1);
                if (wlx_menu_item(ctx, "i", .out_focused = &on)) t->clicked = 10 * (m + 1) + i;
                wlx_pop_id(ctx);
                fs_say(t, 10 * (m + 1) + i, on);
            }
            wlx_menu_end(ctx);
        }
        fs_say(t, m, has);
        wlx_pop_id(ctx);
    }
    wlx_layout_end(ctx);
    if (t->a == 1) _mr_switch(t);
}

TEST(menu_bar_goes_left_and_right) {
    for (int order = 0; order < 3; order++) {
        FS t;
        memset(&_mr, 0, sizeof _mr);
        _mr.shut = -1;
        fs_init(&t, _mr_body, 400, 300);
        t.a = order;
        fs_key(&t, WLX_KEY_TAB);
        ASSERT_EQ_INT(10, _mk_press(&t, WLX_KEY_ENTER));
        for (int i = 0; i < 6; i++) {
            int now = i & 1;
            ASSERT_EQ_INT(now ? 10 : 20, _mk_press(&t, now ? WLX_KEY_LEFT : WLX_KEY_RIGHT));
            ASSERT_EQ_INT(now, _mr.open[0]);
            ASSERT_EQ_INT(!now, _mr.open[1]);
        }
        fs_key(&t, WLX_KEY_DOWN);
        ASSERT_EQ_INT(0, _mk_press(&t, WLX_KEY_ENTER));     // back on its own button
        ASSERT_EQ_INT(11, t.clicked);
        ASSERT_FALSE(_mr.open[0] || _mr.open[1]);
        fs_done(&t);
    }
}

// Keys in neighbouring frames, as a slow frame leaves them behind: each finds
// the ring where the one before sent it.
TEST(menu_keys_in_neighbouring_frames) {
    for (int form = 0; form < MK_FORMS; form++) {
        for (int nest = 0; nest < 3; nest++) {
            FS t;
            _mk_init(&t, form, nest);
            _mk_ring_at(&t, 1);
            static const WLX_Key_Code keys[] = { WLX_KEY_ENTER, WLX_KEY_DOWN, WLX_KEY_RIGHT, WLX_KEY_LEFT, WLX_KEY_RIGHT,
                WLX_KEY_DOWN, WLX_KEY_LEFT, WLX_KEY_UP };
            for (int i = 0; i < 8; i++) {
                fs_key(&t, keys[i]);
                if (i == 0 && form == 2) fs_frame(&t);  // drawn before its button, it opens a frame later
            }
            _mk_settle(&t);
            ASSERT_EQ_INT(10, t.ring);
            ASSERT_EQ_INT(1, _mk_depth());
            // Escape right after Right: all closed, back on the button.
            fs_key(&t, WLX_KEY_DOWN);
            fs_key(&t, WLX_KEY_RIGHT);
            fs_key(&t, WLX_KEY_ESCAPE);
            _mk_settle(&t);
            ASSERT_EQ_INT(0, _mk_depth());
            ASSERT_EQ_INT(1, t.ring);
            // A key right after the menu closed goes on from the button, not
            // from an item of the menu that is gone. A Tab goes with the move
            // back to the button, as with any request.
            static const WLX_Key_Code after[] = { WLX_KEY_DOWN, WLX_KEY_TAB };
            for (int i = 0; i < 2; i++) {
                for (int escape = 0; escape < 2; escape++) {
                    _mk_ring_at(&t, 1);
                    fs_key(&t, WLX_KEY_ENTER);
                    fs_frame(&t);
                    fs_key(&t, escape ? WLX_KEY_ESCAPE : WLX_KEY_ENTER);
                    fs_key(&t, after[i]);
                    _mk_settle(&t);
                    ASSERT_EQ_INT(0, _mk_depth());
                    ASSERT_EQ_INT(i == 0 ? 2 : 1, t.ring);
                }
            }
            fs_done(&t);
        }
        // The application closes the menu in the frame after a key opened it, or
        // while a key moves the ring in it.
        if (form == 3) continue;                        // its begin is not called then
        for (int down = 0; down < 2; down++) {
            FS t;
            _mk_init(&t, form, 0);
            _mk_ring_at(&t, 1);
            fs_key(&t, WLX_KEY_ENTER);
            if (down) _mk_settle(&t); else if (form == 2) fs_frame(&t);
            _mk.shut = true;
            if (down) fs_key(&t, WLX_KEY_DOWN); else fs_frame(&t);
            _mk_settle(&t);
            ASSERT_EQ_INT(0, _mk_depth());
            ASSERT_EQ_INT(1, t.ring);
            fs_done(&t);
        }
    }
}

// Enter opens the menu, and the application closes it on Enter: it is closed in
// the frame it opened, before the ring got there. The ring stays.
TEST(menu_closed_as_it_opens_leaves_the_ring) {
    FS t;
    memset(&_mt, 0, sizeof _mt);
    _mt.button = true;
    _mt.enter = 1;
    fs_init(&t, _mt_body, 400, 300);
    for (int i = 0; i < 4; i++) fs_key(&t, WLX_KEY_TAB);
    WLX_Id button = t.ctx.interaction.focus_id;
    ASSERT_TRUE(button != 0 && t.ring == -1);
    for (int i = 0; i < 3; i++) {
        _mk_press(&t, WLX_KEY_ENTER);
        ASSERT_FALSE(_mt.open);
        ASSERT_TRUE(t.ctx.interaction.focus_id == button);
    }
    fs_done(&t);
}

// The page with an open menu goes away, and comes back later with the menu
// closed: that is no time to move the focus.
static bool _mg_away;
static void _mg_body(FS *t) {
    if (!_mg_away) { _mk_body(t); return; }
    wlx_layout_begin_auto(&t->ctx, WLX_VERT, 30);
    fs_button(t, 50, 30);
    wlx_layout_end(&t->ctx);
}
TEST(menu_whose_page_went_away_moves_nothing) {
    for (int form = 0; form < 3; form++) {
        FS t;
        _mk_init(&t, form, 0);
        t.body = _mg_body;
        _mg_away = false;
        _mk_ring_at(&t, 1);
        fs_key(&t, WLX_KEY_ENTER);
        _mk_settle(&t);
        ASSERT_EQ_INT(10, t.ring);
        _mg_away = true;
        _mk_settle(&t);
        _mk.open[0] = false;
        _mg_away = false;
        for (int i = 0; i < 4; i++) { fs_frame(&t); ASSERT_EQ_INT(-1, t.ring); }
        fs_done(&t);
    }
}

// In a loop that rests, a key brings exactly the frames in which the ring
// moves, and then the loop rests again.
TEST(menu_ring_moves_in_a_loop_that_rests) {
    static const struct { WLX_Key_Code key; int at; } steps[] = {
        { WLX_KEY_ENTER, 10 }, { WLX_KEY_DOWN, 11 }, { WLX_KEY_RIGHT, 20 }, { WLX_KEY_LEFT, 11 }, { WLX_KEY_RIGHT, 20 },
        { WLX_KEY_ESCAPE, 1 }, { WLX_KEY_ENTER, 10 }, { WLX_KEY_ENTER, 1 },
    };
    for (int form = 0; form < MK_FORMS; form++) {
        FS t;
        _mk_init(&t, form, 0);
        _mk_ring_at(&t, 1);
        for (int i = 0; i < 4; i++) fs_frame(&t);
        ASSERT_TRUE(wlx_frame_delay(&t.ctx) < 0.0f);
        for (int s = 0; s < 8; s++) {
            fs_key(&t, steps[s].key);
            int frames = 0;
            while (wlx_frame_delay(&t.ctx) == 0.0f && frames < 20) { fs_frame(&t); frames++; }
            ASSERT_TRUE(frames < 20);
            ASSERT_EQ_INT(steps[s].at, t.ring);
        }
        fs_done(&t);
    }
}

SUITE(menu) {
    RUN_TEST(menu_item_fires_and_closes);
    RUN_TEST(menu_outside_press_closes);
    RUN_TEST(menu_escape_closes);
    RUN_TEST(menu_submenu_wins_over_parent_and_closes_the_chain);
    RUN_TEST(menu_keep_open_trigger_leaves_parent_open);
    RUN_TEST(menu_chrome_follows_item_count);
    RUN_TEST(menu_button_toggles_open_and_closed);
    RUN_TEST(menu_button_last_rect_is_the_face_while_open);
    RUN_TEST(menu_button_item_fires_and_closes);
    RUN_TEST(menu_button_outside_press_closes);
    RUN_TEST(menu_button_anchors_below_face);
    RUN_TEST(menu_button_list_width_rule_u);
    RUN_TEST(submenu_anchors_beside_trigger_row);
    RUN_TEST(submenu_trigger_toggles_without_flicker);
    RUN_TEST(submenu_item_click_closes_the_whole_chain);
    RUN_TEST(submenu_flag_clears_when_parent_item_closes_chain);
    RUN_TEST(menu_inside_scroll_panel_item_below_viewport_clicks);
    RUN_TEST(menu_button_face_draws_like_a_button);
    RUN_TEST(menu_button_face_draws_like_a_button_in_a_short_slot);
    RUN_TEST(menu_button_face_height_in_content_slot);
    RUN_TEST(menu_stack_allocated_once_and_freed);
    RUN_TEST(menu_opened_by_key_takes_the_ring_and_gives_it_back);
    RUN_TEST(menu_opened_by_mouse_shows_the_ring_with_the_first_arrow);
    RUN_TEST(menu_gives_way_to_a_request_of_the_application);
    RUN_TEST(menu_closed_and_opened_at_once_takes_the_ring_again);
    RUN_TEST(menu_closing_leaves_a_ring_on_the_page_alone);
    RUN_TEST(menu_ring_starts_on_an_item_that_can_have_it);
    RUN_TEST(menu_every_key_against_a_model);
    RUN_TEST(submenu_right_and_left);
    RUN_TEST(submenu_an_item_opens_one_menu);
    RUN_TEST(menu_item_opens_a_dialog_that_asks_for_the_focus);
    RUN_TEST(menu_under_a_field_takes_no_arrow_from_it);
    RUN_TEST(menu_under_a_field_lets_escape_leave_the_field);
    RUN_TEST(menu_gives_the_typing_back);
    RUN_TEST(menu_with_a_search_field_gives_the_typing_back);
    RUN_TEST(menu_suggestions_example_of_the_docs);
    RUN_TEST(menu_opened_again_starts_over);
    RUN_TEST(menu_bar_goes_left_and_right);
    RUN_TEST(menu_keys_in_neighbouring_frames);
    RUN_TEST(menu_closed_as_it_opens_leaves_the_ring);
    RUN_TEST(menu_whose_page_went_away_moves_nothing);
    RUN_TEST(menu_ring_moves_in_a_loop_that_rests);
}
