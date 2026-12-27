// test_follow_focus.c - scroll panels that follow the keyboard focus: a widget
// scrolled out of view is a Tab stop, and the panels around it scroll to it in
// the frame the focus arrives, as little as needed and with room for the ring.
// They look once more in the next frame, for content that moved meanwhile. A
// click scrolls nothing, and the wheel may take the widget away again. What no
// scrolling can show stays skipped: cropped by a .clip layout, or in a panel
// with .follow_focus = false.
// Included from test_main.c (single TU build).

#include "fixtures/focus_scene.h"

#define FF_BEFORE 100
#define FF_AFTER  101
#define FF_ROOM   ceilf(WLX_FOCUS_RING_GAP + WLX_FOCUS_RING_THICKNESS)     // for the ring, in whole pixels

// A button, a list of 10 rows of which 3 show, a button. a: the panel's
// content height is given instead of measured. on: the panel stays still.
static void ff_list(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_PX(90), WLX_SLOT_PX(30)));
    fs_button(t, FF_BEFORE, 30);
    if (t->on) wlx_scroll_panel_begin(ctx, t->a ? 300.0f : -1.0f, .id = "list", .follow_focus = false);
    else       wlx_scroll_panel_begin(ctx, t->a ? 300.0f : -1.0f, .id = "list");
    fs_rows(t, 0, 10);
    wlx_scroll_panel_end(ctx);
    fs_button(t, FF_AFTER, 30);
    wlx_layout_end(ctx);
}

// The only panel's scroll offset, read through the holder's record.
static float ff_offset(FS *t) {
    const WLX_Interaction_Candidate *c = fs_holder(t);
    const WLX_Scroll_Panel_State *p = c != NULL ? wlx_scroll_panel_by_id(&t->ctx, c->panel) : NULL;
    return p != NULL ? p->scroll_offset : -1.0f;
}

TEST(follow_focus_tab_visits_every_row) {
    for (int given = 0; given < 2; given++) {
        FS t;
        fs_init(&t, ff_list, 200, 200);
        t.a = given;
        fs_frame(&t);
        ASSERT_EQ_INT(FF_BEFORE, fs_key(&t, WLX_KEY_TAB));
        for (int i = 0; i < 10; i++) {
            ASSERT_EQ_INT(i, fs_key(&t, WLX_KEY_TAB));
            ASSERT_TRUE(fs_whole(&t));                  // in the frame of the key
        }
        ASSERT_EQ_INT(FF_AFTER, fs_key(&t, WLX_KEY_TAB));
        ASSERT_EQ_INT(FF_BEFORE, fs_key(&t, WLX_KEY_TAB));
        ASSERT_EQ_INT(FF_AFTER, fs_shift_tab(&t));
        for (int i = 9; i >= 0; i--) {
            ASSERT_EQ_INT(i, fs_shift_tab(&t));
            ASSERT_TRUE(fs_whole(&t));
        }
        ASSERT_EQ_INT(FF_BEFORE, fs_shift_tab(&t));
        fs_done(&t);
    }
}

// As little as needed: nothing moves while the next row shows with room for
// its ring; then the row stops at the edge it came from, the ring's room away.
TEST(follow_focus_scrolls_as_little_as_needed) {
    const float room = FF_ROOM;
    FS t;
    fs_init(&t, ff_list, 200, 200);
    fs_key(&t, WLX_KEY_TAB);
    fs_key(&t, WLX_KEY_TAB);
    ASSERT_EQ_F(0.0f, ff_offset(&t), 0.01f);
    fs_key(&t, WLX_KEY_TAB);
    ASSERT_EQ_F(0.0f, ff_offset(&t), 0.01f);
    fs_key(&t, WLX_KEY_TAB);                            // row 2 fits, its ring does not
    ASSERT_EQ_F(room, ff_offset(&t), 0.01f);
    fs_key(&t, WLX_KEY_TAB);
    ASSERT_EQ_F(30.0f + room, ff_offset(&t), 0.01f);
    fs_shift_tab(&t);
    ASSERT_EQ_F(30.0f + room, ff_offset(&t), 0.01f);    // row 2 is in the middle now
    fs_shift_tab(&t);
    ASSERT_EQ_F(30.0f - room, ff_offset(&t), 0.01f);
    fs_shift_tab(&t);
    ASSERT_EQ_F(0.0f, ff_offset(&t), 0.01f);            // the first row: nothing above it
    fs_shift_tab(&t);
    fs_shift_tab(&t);
    ASSERT_EQ_INT(9, fs_shift_tab(&t));
    ASSERT_EQ_F(210.0f, ff_offset(&t), 0.01f);          // the last: the end of the content
    fs_done(&t);
}

// The panel rests on a whole device pixel, or every line in it would lie across
// two of them, and the ring has its room all the same.
static float ff_scale;
static float ff_get_scale(void *user) { (void)user; return ff_scale; }

TEST(follow_focus_rests_on_a_whole_device_pixel) {
    static const float scales[] = { 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
    const float room = WLX_FOCUS_RING_GAP + WLX_FOCUS_RING_THICKNESS;
    for (int i = 0; i < 5; i++) {
        FS t;
        fs_init(&t, ff_list, 200, 200);
        ff_scale = scales[i];
        t.ctx.backend.get_content_scale = ff_get_scale;
        fs_frame(&t);
        fs_frame(&t);
        int fractions = 0;
        for (int k = 0; k < 40; k++) {
            if (k < 20) fs_key(&t, WLX_KEY_TAB); else fs_shift_tab(&t);
            if (t.ring >= FF_BEFORE) continue;
            float off = ff_offset(&t), device = off * ff_scale;
            const WLX_Interaction_Candidate *c = fs_holder(&t);
            const WLX_Scroll_Panel_State *panel = wlx_scroll_panel_by_id(&t.ctx, c->panel);
            if (fabsf(device - roundf(device)) > 0.01f) fractions++;
            ASSERT_TRUE(fs_whole(&t));
            ASSERT_TRUE(off < 0.01f || c->full.y - panel->view.y >= room - 0.01f);
            ASSERT_TRUE(t.ring == 9 || panel->view.y + panel->view.h - c->full.y - c->full.h >= room - 0.01f
                || off < 0.01f);
        }
        ASSERT_EQ_INT(0, fractions);
        fs_done(&t);
    }
}

// The content height given leaves out the gaps between the rows, so no
// scrolling brings the last ones into view: they are no stops, as before.
static void ff_too_short(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90), WLX_SLOT_PX(30)));
    wlx_scroll_panel_begin(ctx, t->a ? 300.0f : -1.0f);
    wlx_layout_begin_auto(ctx, WLX_VERT, 30, .gap = 8);
    for (int i = 0; i < 10; i++) fs_button(t, i, 30);
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    fs_button(t, FF_AFTER, 30);
    wlx_layout_end(ctx);
}

TEST(follow_focus_ends_where_the_content_height_does) {
    for (int given = 0; given < 2; given++) {
        FS t;
        fs_init(&t, ff_too_short, 200, 200);
        t.a = given;
        fs_frame(&t);
        // Row 7 starts at 266 of the 300, row 8 at 304.
        for (int i = 0; i < (given ? 8 : 10); i++) {
            ASSERT_EQ_INT(i, fs_key(&t, WLX_KEY_TAB));
            ASSERT_TRUE(fs_shows(&t) > 0.0f);
        }
        ASSERT_EQ_INT(FF_AFTER, fs_key(&t, WLX_KEY_TAB));
        ASSERT_EQ_INT(given ? 7 : 9, fs_shift_tab(&t));
        fs_done(&t);
    }
}

TEST(follow_focus_off_skips_what_is_out_of_view) {
    FS t;
    fs_init(&t, ff_list, 200, 200);
    t.on = true;
    fs_frame(&t);
    static const int want[] = { FF_BEFORE, 0, 1, 2, FF_AFTER, FF_BEFORE };
    for (int i = 0; i < 6; i++) ASSERT_EQ_INT(want[i], fs_key(&t, WLX_KEY_TAB));
    fs_done(&t);
}

// ============================================================================
// .take_focus
// ============================================================================

TEST(follow_focus_shows_the_widget_that_asks) {
    FS t;
    fs_init(&t, ff_list, 200, 200);
    t.ask = 7;
    fs_frame(&t);
    ASSERT_EQ_INT(-1, t.ring);
    fs_frame(&t);
    ASSERT_EQ_INT(7, t.ring);
    ASSERT_TRUE(fs_whole(&t));
    // The wheel takes it away; asking again shows it again, though the focus
    // itself has nowhere to go.
    t.in.mouse_x = 50; t.in.mouse_y = 60;
    t.in.wheel_delta = 20.0f;
    fs_frame(&t);
    fs_frame(&t);
    ASSERT_EQ_INT(7, t.ring);
    ASSERT_EQ_F(0.0f, fs_shows(&t), 0.01f);
    t.ask = 7;
    fs_frame(&t);
    fs_frame(&t);
    ASSERT_TRUE(fs_whole(&t));
    fs_done(&t);
}

// In a panel that does not follow, showing it stays the application's part.
TEST(follow_focus_off_leaves_the_asker_out_of_view) {
    FS t;
    fs_init(&t, ff_list, 200, 200);
    t.on = true;
    t.ask = 7;
    fs_frame(&t);
    fs_frame(&t);
    fs_frame(&t);
    ASSERT_EQ_INT(7, t.ring);
    ASSERT_EQ_F(0.0f, fs_shows(&t), 0.01f);
    ASSERT_EQ_F(0.0f, ff_offset(&t), 0.01f);
    fs_done(&t);
}

// Rows as high as their content, the 30th asking in the very first frame:
// neither the rows' heights nor the panel's content are known yet.
static void ff_content_rows(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90)));
    wlx_scroll_panel_begin(ctx, -1);
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_CONTENT));
    wlx_layout_begin_auto(ctx, WLX_VERT, 0);
    for (int i = 0; i < 40; i++) {
        wlx_push_id(ctx, (size_t)(500 + i));
        wlx_layout_auto_slot(ctx, WLX_SLOT_CONTENT);
        wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_CONTENT, WLX_SLOT_CONTENT));
        wlx_label(ctx, "line", .height = (float)(14 + i % 3));
        fs_button(t, i, 30);
        wlx_layout_end(ctx);
        wlx_pop_id(ctx);
    }
    wlx_layout_end(ctx);
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
}

TEST(follow_focus_asked_for_in_the_first_frame) {
    FS t;
    memset(&t, 0, sizeof t);
    test_ctx_init(&t.ctx, 200, 200);
    t.in.mouse_x = t.in.mouse_y = -50;
    t.in.preedit_cursor = t.in.preedit_sel_len = -1;
    t.body = ff_content_rows;
    t.off = -1;
    t.ask = 30;
    fs_frame(&t);
    fs_frame(&t);
    ASSERT_EQ_INT(30, t.ring);
    fs_frame(&t);                       // the second look, over the measured heights
    ASSERT_EQ_INT(30, t.ring);
    ASSERT_TRUE(fs_whole(&t));
    fs_done(&t);
}

// ============================================================================
// Panels in panels, and what crops them
// ============================================================================

// An outer panel, 150 high: rows 0-5, an inner panel (90 high) with rows
// 10-15, rows 20-22. a: 1 the outer one does not follow, 2 the inner one does
// not, 3 the inner one is in a .clip layout, 4 as 1 with rows 0-2 alone above,
// so that 60 of the inner one show.
static void ff_nested(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(150)));
    wlx_scroll_panel_begin(ctx, -1, .follow_focus = t->a != 1 && t->a != 4);
    wlx_layout_begin_auto(ctx, WLX_VERT, 30);
    for (int i = 0; i < (t->a == 4 ? 3 : 6); i++) fs_button(t, i, 30);
    wlx_layout_auto_slot_px(ctx, 90);
    wlx_layout_begin(ctx, 1, WLX_VERT, .clip = t->a == 3);
    wlx_scroll_panel_begin(ctx, -1, .follow_focus = t->a != 2);
    fs_rows(t, 10, 6);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
    for (int i = 20; i < 23; i++) fs_button(t, i, 30);
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
}

TEST(follow_focus_panels_in_panels_all_scroll) {
    static const int all[] = { 0, 1, 2, 3, 4, 5, 10, 11, 12, 13, 14, 15, 20, 21, 22, 0 };
    static const int still[] = { 0, 1, 2, 3, 4, 0 };                                // the outer one does not follow
    static const int part[] = { 0, 1, 2, 3, 4, 5, 10, 11, 12, 20, 21, 22, 0 };      // the inner one does not
    static const int half[] = { 0, 1, 2, 10, 11, 12, 13, 14, 0 };   // row 15 stops below the 60
    static const struct { const int *want; int n; } cases[5] = {
        { all, 16 }, { still, 6 }, { part, 13 }, { all, 16 }, { half, 9 },
    };
    for (int v = 0; v < 5; v++) {
        FS t;
        fs_init(&t, ff_nested, 200, 200);
        t.a = v;
        fs_frame(&t);
        fs_frame(&t);
        for (int i = 0; i < cases[v].n; i++) {
            ASSERT_EQ_INT(cases[v].want[i], fs_key(&t, WLX_KEY_TAB));
            ASSERT_TRUE(fs_whole(&t));
        }
        for (int i = cases[v].n - 2; i >= 0; i--) {
            ASSERT_EQ_INT(cases[v].want[i], fs_shift_tab(&t));
            ASSERT_TRUE(fs_whole(&t));
        }
        fs_done(&t);
    }
}

// Three panels: the outermost stays and shows 40 of the second, which scrolls
// down to the third, at its end. A row of the third has to come into those 40.
static void ff_cropped_nested(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(160)));
    wlx_scroll_panel_begin(ctx, 240, .follow_focus = false);
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(120), WLX_SLOT_PX(120)));
    wlx_label(ctx, "");
    wlx_scroll_panel_begin(ctx, 240);
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(120), WLX_SLOT_PX(120)));
    wlx_label(ctx, "");
    wlx_scroll_panel_begin(ctx, 300);
    fs_rows(t, 0, 10);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
}

TEST(follow_focus_in_a_panel_whose_place_is_half_cut_off) {
    FS t;
    fs_init(&t, ff_cropped_nested, 200, 200);
    // The last offset is 180, so row 7, at 210, comes up to 30 of the 40.
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ_INT(i, fs_key(&t, WLX_KEY_TAB));
        ASSERT_TRUE(i < 7 ? fs_whole(&t) : fs_shows(&t) > 0.0f);
    }
    ASSERT_EQ_INT(0, fs_key(&t, WLX_KEY_TAB));
    ASSERT_TRUE(fs_whole(&t));
    fs_done(&t);
}

// The same with the upper part cut off: 40 of the inner panel's 120 are above
// the outer one's view. Row 0 never comes down into it.
static void ff_cropped_top(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90)));
    wlx_scroll_panel_begin(ctx, 240, .follow_focus = false);
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(120), WLX_SLOT_PX(120)));
    wlx_scroll_panel_begin(ctx, 300);
    wlx_scroll_panel_by_id(ctx, wlx_layer_scroll_panel(ctx)->outer)->scroll_offset = 40.0f;
    fs_rows(t, 0, 10);
    wlx_scroll_panel_end(ctx);
    wlx_label(ctx, "");
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
}

TEST(follow_focus_in_a_panel_whose_top_is_cut_off) {
    FS t;
    fs_init(&t, ff_cropped_top, 200, 200);
    for (int round = 0; round < 2; round++) {
        for (int i = 1; i < 10; i++) {
            ASSERT_EQ_INT(i, fs_key(&t, WLX_KEY_TAB));
            ASSERT_TRUE(i > 1 ? fs_whole(&t) : fs_shows(&t) > 0.0f);
        }
    }
    fs_done(&t);
}

// Panels in panels under one id, as a recursive function without wlx_push_id
// makes them. That is a mistake in the application; the focus still moves on.
static void ff_same_id_level(FS *t, int depth) {
    WLX_Context *ctx = &t->ctx;
    wlx_scroll_panel_begin(ctx, 200);
    wlx_layout_begin_auto(ctx, WLX_VERT, 30);
    fs_button(t, depth * 2, 30);
    fs_button(t, depth * 2 + 1, 30);
    if (depth < 3) {
        wlx_layout_auto_slot_px(ctx, 60);
        ff_same_id_level(t, depth + 1);
    }
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
}
static void ff_same_id(FS *t) {
    wlx_layout_begin_s(&t->ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90)));
    ff_same_id_level(t, 0);
    wlx_layout_end(&t->ctx);
}

TEST(follow_focus_panels_that_share_an_id_do_not_hang) {
    FS t;
    fs_init(&t, ff_same_id, 200, 200);
    for (int i = 0; i < 12; i++) ASSERT_TRUE(fs_key(&t, WLX_KEY_TAB) >= 0);
    for (int i = 0; i < 12; i++) ASSERT_TRUE(fs_shift_tab(&t) >= 0);
    fs_done(&t);
}

// A .clip layout, 60 high, with rows 1-4 inside a panel that follows: rows 3
// and 4 are cropped for good.
static void ff_clip_inside(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90)));
    wlx_scroll_panel_begin(ctx, -1);
    wlx_layout_begin_auto(ctx, WLX_VERT, 30);
    fs_button(t, 0, 30);
    wlx_layout_auto_slot_px(ctx, 60);
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_PX(30), WLX_SLOT_PX(30),
        WLX_SLOT_PX(30)), .clip = true);
    for (int i = 1; i < 5; i++) fs_button(t, i, 30);
    wlx_layout_end(ctx);
    fs_button(t, 5, 30);
    fs_button(t, 6, 30);
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
}

TEST(follow_focus_skips_what_a_clip_layout_crops) {
    FS t;
    fs_init(&t, ff_clip_inside, 200, 200);
    static const int want[] = { 0, 1, 2, 5, 6, 0, 1 };
    for (int i = 0; i < 7; i++) {
        ASSERT_EQ_INT(want[i], fs_key(&t, WLX_KEY_TAB));
        ASSERT_TRUE(fs_whole(&t));
    }
    fs_done(&t);
}

// A panel 200 high in a .clip layout that shows 100 of it, the upper part or
// (on) the lower. The rows have to come into that part. At the far end of the
// scroll range some never can, and they are skipped.
static void ff_cropped_panel(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(100)));
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(200)), .clip = true);
    wlx_scroll_panel_begin(ctx, -1);
    fs_rows(t, 0, 20);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
    wlx_layout_end(ctx);
}

TEST(follow_focus_uses_the_part_of_the_panel_that_shows) {
    FS t;
    fs_init(&t, ff_cropped_panel, 200, 200);
    // 600 of content in 200: the last offset is 400, so row 16, at 480, comes
    // up to 80 and shows; row 17, at 110, never does.
    for (int i = 0; i < 17; i++) {
        ASSERT_EQ_INT(i, fs_key(&t, WLX_KEY_TAB));
        ASSERT_TRUE(i < 16 ? fs_whole(&t) : fs_shows(&t) > 0.0f);
    }
    ASSERT_EQ_INT(0, fs_key(&t, WLX_KEY_TAB));
    ASSERT_EQ_INT(16, fs_shift_tab(&t));
    fs_done(&t);
}

// Queries of a custom widget beside its panel: no scrolling goes sideways.
static void ff_sideways(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90)));
    wlx_scroll_panel_begin(ctx, 300);
    const WLX_Scroll_Panel_State *p = wlx_layer_scroll_panel(ctx);
    static const WLX_Rect at[] = { { 0, 0, 50, 30 }, { 500, 30, 50, 30 }, { 0, 200, 50, 30 }, { 500, 200, 50, 30 } };
    for (int i = 0; i < 4; i++) {
        WLX_Rect r = at[i];
        r.y -= p->scroll_offset;
        wlx_push_id(ctx, (size_t)(i + 1));
        WLX_Interaction inter = wlx_get_interaction(ctx, r,
            WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD);
        wlx_pop_id(ctx);
        fs_say(t, i, wlx_focused_id(ctx) == inter.id);
    }
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
}

TEST(follow_focus_skips_what_is_beside_the_panel) {
    FS t;
    fs_init(&t, ff_sideways, 200, 200);
    ASSERT_EQ_INT(0, fs_key(&t, WLX_KEY_TAB));
    ASSERT_EQ_INT(2, fs_key(&t, WLX_KEY_TAB));
    ASSERT_TRUE(fs_whole(&t));
    ASSERT_EQ_INT(0, fs_key(&t, WLX_KEY_TAB));
    fs_done(&t);
}

// ============================================================================
// Long, tall and built-in content
// ============================================================================

static void ff_clipped_list(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90)));
    wlx_scroll_panel_begin(ctx, wlx_list_clipper_height(1000, 30, NULL));
    WLX_List_Clipper c = wlx_list_clipper_begin(ctx, 1000, 30);
    for (size_t i = c.first; i < c.last; i++) fs_button(t, (int)i, 30);
    wlx_list_clipper_end(ctx, &c);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
}

// Rows that are not built do not exist for Tab. One by one all are reached,
// since the clipper builds more at each end than show.
TEST(follow_focus_reaches_the_rows_of_a_clipped_list_one_by_one) {
    FS t;
    fs_init(&t, ff_clipped_list, 200, 200);
    for (int i = 0; i < 1000; i++) {
        ASSERT_EQ_INT(i, fs_key(&t, WLX_KEY_TAB));
        ASSERT_TRUE(fs_whole(&t));
    }
    for (int i = 998; i > 900; i--) ASSERT_EQ_INT(i, fs_shift_tab(&t));
    fs_done(&t);
}

// Rows with a margin, a of it above and below their button, a heading or a
// disabled button for every sixth, and heights of their own.
enum { FF_PLAIN, FF_HEADINGS, FF_DISABLED, FF_KINDS };
static bool ff_row_is_stop(const FS *t, int i) { return t->b == FF_PLAIN || i % 6 != 5; }
static void ff_clipped_apart(FS *t) {
    static float offsets[61];
    WLX_Context *ctx = &t->ctx;
    for (int i = 0; i < 60; i++) offsets[i + 1] = offsets[i] + (t->on ? 20.0f + (float)(i % 4) * 9.0f : 32.0f);
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(96), WLX_SLOT_PX(30)));
    wlx_scroll_panel_begin(ctx, offsets[60]);
    WLX_List_Clipper c = wlx_list_clipper_begin(ctx, 60, 32, .item_offsets = t->on ? offsets : NULL);
    for (size_t i = c.first; i < c.last; i++) {
        float h = wlx_list_clipper_item_height(&c, i), margin = (float)t->a;
        wlx_layout_auto_slot_px(ctx, h);
        wlx_push_id(ctx, i + 1);
        wlx_layout_begin(ctx, 1, WLX_VERT, .padding_top = margin, .padding_bottom = margin);
        t->off = t->b == FF_DISABLED && !ff_row_is_stop(t, (int)i) ? (int)i : -1;
        if (t->b == FF_HEADINGS && !ff_row_is_stop(t, (int)i)) wlx_label(ctx, "Heading", .height = h - 2.0f * margin);
        else fs_button(t, (int)i, h - 2.0f * margin);
        wlx_layout_end(ctx);
        wlx_pop_id(ctx);
    }
    t->off = -1;
    wlx_list_clipper_end(ctx, &c);
    wlx_scroll_panel_end(ctx);
    fs_button(t, FF_AFTER, 30);
    wlx_layout_end(ctx);
}

TEST(follow_focus_reaches_the_rows_of_a_clipped_list_that_stand_apart) {
    static const int margins[] = { 0, 1, 2, 4, 8 };
    for (int i = 0; i < 5 * FF_KINDS * 2; i++) {
        FS t;
        fs_init(&t, ff_clipped_apart, 200, 200);
        t.a = margins[i % 5];
        t.b = i / 5 % FF_KINDS;
        t.on = i >= 5 * FF_KINDS;
        fs_frame(&t);
        fs_frame(&t);
        for (int row = 0; row < 60; row++) {
            if (ff_row_is_stop(&t, row)) ASSERT_EQ_INT(row, fs_key(&t, WLX_KEY_TAB));
        }
        for (int row = 58; row > 0; row--) {
            if (ff_row_is_stop(&t, row) && (t.b == FF_PLAIN || row < 58)) ASSERT_EQ_INT(row, fs_shift_tab(&t));
        }
        fs_done(&t);
    }
}

// A text area taller than the panel shows its top, from both sides.
static void ff_tall(FS *t) {
    static char text[64];
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90)));
    wlx_scroll_panel_begin(ctx, -1);
    wlx_layout_begin_auto(ctx, WLX_VERT, 30);
    for (int i = 0; i < 3; i++) fs_button(t, i, 30);
    wlx_layout_auto_slot_px(ctx, 200);
    bool has = false;
    wlx_textarea(ctx, NULL, text, sizeof text, .height = 200, .out_focused = &has);
    fs_say(t, 3, has);
    for (int i = 4; i < 7; i++) fs_button(t, i, 30);
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
}

TEST(follow_focus_shows_the_top_of_a_tall_widget) {
    for (int up = 0; up < 2; up++) {
        FS t;
        fs_init(&t, ff_tall, 200, 200);
        if (up) { fs_shift_tab(&t); fs_shift_tab(&t); fs_shift_tab(&t); fs_shift_tab(&t); }
        else    { for (int i = 0; i < 4; i++) fs_key(&t, WLX_KEY_TAB); }
        ASSERT_EQ_INT(3, t.ring);
        const WLX_Interaction_Candidate *c = fs_holder(&t);
        ASSERT_EQ_F(FF_ROOM, c->full.y, 0.01f);
        for (int i = 0; i < 3; i++) fs_frame(&t);
        ASSERT_TRUE(wlx_frame_delay(&t.ctx) != 0.0f);       // cut off, but there is nothing left to do
        fs_done(&t);
    }
}

static void ff_split(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_split_begin(ctx, .first_size = WLX_SLOT_PX(90));
    fs_rows(t, 0, 8);
    wlx_split_next(ctx);
    fs_rows(t, 10, 8);
    wlx_split_end(ctx);
}

TEST(follow_focus_in_both_panes_of_a_split) {
    FS t;
    fs_init(&t, ff_split, 200, 100);
    for (int i = 0; i < 8; i++) { ASSERT_EQ_INT(i, fs_key(&t, WLX_KEY_TAB)); ASSERT_TRUE(fs_whole(&t)); }
    for (int i = 10; i < 18; i++) { ASSERT_EQ_INT(i, fs_key(&t, WLX_KEY_TAB)); ASSERT_TRUE(fs_whole(&t)); }
    fs_done(&t);
}

static void ff_dropdown(FS *t) {
    static const char *rows[20] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
        "10", "11", "12", "13", "14", "15", "16", "17", "18", "19" };
    wlx_layout_begin_s(&t->ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(30)));
    if (wlx_dropdown(&t->ctx, "d", &t->sel, rows, 20, .height = 30)) t->clicks++;
    wlx_layout_end(&t->ctx);
}

TEST(follow_focus_reaches_every_option_of_a_dropdown) {
    for (int back = 0; back < 2; back++) {
        FS t;
        fs_init(&t, ff_dropdown, 200, 400);
        fs_click(&t, 50, 15);
        for (int i = 0; i < 15; i++) {
            if (back) fs_shift_tab(&t); else fs_key(&t, WLX_KEY_TAB);
            ASSERT_TRUE(fs_whole(&t));
        }
        fs_key(&t, WLX_KEY_ENTER);
        ASSERT_EQ_INT(back ? 5 : 14, t.sel);
        fs_done(&t);
    }
}

// ============================================================================
// Not because of a click; the wheel; the second look
// ============================================================================

TEST(follow_focus_never_scrolls_for_a_click) {
    FS t;
    fs_init(&t, ff_list, 200, 200);
    // Half a row on: rows 0 and 3 are cut in two.
    t.in.mouse_x = 50; t.in.mouse_y = 60;
    t.in.wheel_delta = -0.75f;
    fs_frame(&t);
    fs_key(&t, WLX_KEY_TAB);
    fs_key(&t, WLX_KEY_TAB);
    fs_key(&t, WLX_KEY_TAB);                    // row 1; row 0 pulled the list back to the top
    t.in.wheel_delta = -0.75f;
    fs_frame(&t);
    fs_frame(&t);
    float before = ff_offset(&t);
    ASSERT_EQ_F(15.0f, before, 0.01f);
    fs_click(&t, 50, 115);                      // row 3, of which half shows
    ASSERT_EQ_INT(3, t.clicked);
    ASSERT_EQ_INT(-1, t.ring);
    t.ask = 1;                                  // asks for nothing: a press comes first
    fs_frame(&t);
    t.in.mouse_x = 50; t.in.mouse_y = 115;
    t.in.mouse_down = t.in.mouse_clicked = true;
    fs_frame(&t);
    t.in.mouse_down = false;
    fs_frame(&t);
    fs_key(&t, WLX_KEY_TAB);
    fs_done(&t);

    // The press in the frame of the second look: a row came in above, so the
    // look would scroll, and the press keeps it from doing so.
    for (int press = 0; press < 2; press++) {
        fs_init(&t, ff_list, 200, 200);
        for (int i = 0; i < 6; i++) fs_key(&t, WLX_KEY_TAB);
        ASSERT_EQ_INT(4, t.ring);
        WLX_Scroll_Panel_State *p = wlx_scroll_panel_by_id(&t.ctx, fs_holder(&t)->panel);
        fs_frame(&t);
        fs_key(&t, WLX_KEY_TAB);
        p->scroll_offset = 0.0f;                // as content that moved would leave it
        if (press) {
            t.in.mouse_x = 50; t.in.mouse_y = 60;
            t.in.mouse_down = t.in.mouse_clicked = true;
        }
        fs_frame(&t);
        ASSERT_EQ_F(press ? 0.0f : 90.0f + FF_ROOM, p->scroll_offset, 0.01f);
        fs_done(&t);
    }
}

TEST(follow_focus_the_wheel_takes_the_widget_away) {
    FS t;
    fs_init(&t, ff_list, 200, 200);
    fs_key(&t, WLX_KEY_TAB);
    fs_key(&t, WLX_KEY_TAB);
    t.in.mouse_x = 50; t.in.mouse_y = 60;
    t.in.wheel_delta = -10.0f;
    fs_frame(&t);
    for (int i = 0; i < 5; i++) {
        fs_frame(&t);
        ASSERT_EQ_INT(0, t.ring);
        ASSERT_EQ_F(0.0f, fs_shows(&t), 0.01f);
    }
    ASSERT_TRUE(wlx_frame_delay(&t.ctx) < 0.0f);
    ASSERT_EQ_INT(1, fs_key(&t, WLX_KEY_TAB));  // on from where the ring is
    ASSERT_TRUE(fs_whole(&t));
    // The wheel in the frame of the key, and in the one after it.
    for (int late = 0; late < 2; late++) {
        if (!late) t.in.wheel_delta = -10.0f;
        fs_key(&t, WLX_KEY_TAB);
        if (late) { t.in.wheel_delta = -10.0f; fs_frame(&t); }
        fs_frame(&t);
        fs_frame(&t);
        ASSERT_EQ_F(0.0f, fs_shows(&t), 0.01f);
    }
    fs_done(&t);
}

// The wheel moves the content after it was laid out. A Tab in the very next
// frame goes by where the rows were, not by where the wheel put them.
TEST(follow_focus_right_after_the_wheel) {
    FS t;
    fs_init(&t, ff_list, 200, 200);
    for (int i = 0; i < 5; i++) fs_key(&t, WLX_KEY_TAB);
    ASSERT_EQ_INT(3, t.ring);
    fs_frame(&t);
    t.in.mouse_x = 50; t.in.mouse_y = 60;
    t.in.wheel_delta = -1.0f;                   // 20 further than the row needs
    fs_frame(&t);
    fs_key(&t, WLX_KEY_TAB);
    ASSERT_EQ_INT(4, t.ring);
    ASSERT_TRUE(fs_whole(&t));
    ASSERT_EQ_F(60.0f + FF_ROOM, ff_offset(&t), 0.01f);
    fs_done(&t);
}

// b rows more above the others, from the frame of the key on.
static void ff_growing(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90)));
    wlx_scroll_panel_begin(ctx, -1);
    fs_rows(t, 10 - t->b, 10 + t->b);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
}

TEST(follow_focus_looks_again_when_rows_came_in_above) {
    FS t;
    fs_init(&t, ff_growing, 200, 200);
    for (int i = 0; i < 4; i++) fs_key(&t, WLX_KEY_TAB);
    ASSERT_EQ_INT(13, t.ring);
    t.b = 1;
    ASSERT_EQ_INT(14, fs_key(&t, WLX_KEY_TAB));
    ASSERT_FALSE(fs_whole(&t));                             // the row pushed it down
    ASSERT_TRUE(wlx_frame_delay(&t.ctx) == 0.0f);
    fs_frame(&t);
    ASSERT_EQ_INT(14, t.ring);
    ASSERT_TRUE(fs_whole(&t));
    // Only once: a row that comes in later moves it, and nothing follows.
    fs_frame(&t);
    fs_frame(&t);
    ASSERT_TRUE(wlx_frame_delay(&t.ctx) < 0.0f);
    t.b = 2;
    fs_frame(&t);
    fs_frame(&t);
    fs_frame(&t);
    ASSERT_FALSE(fs_whole(&t));
    ASSERT_TRUE(wlx_frame_delay(&t.ctx) < 0.0f);
    fs_done(&t);
}

SUITE(follow_focus) {
    RUN_TEST(follow_focus_tab_visits_every_row);
    RUN_TEST(follow_focus_scrolls_as_little_as_needed);
    RUN_TEST(follow_focus_rests_on_a_whole_device_pixel);
    RUN_TEST(follow_focus_ends_where_the_content_height_does);
    RUN_TEST(follow_focus_off_skips_what_is_out_of_view);
    RUN_TEST(follow_focus_shows_the_widget_that_asks);
    RUN_TEST(follow_focus_off_leaves_the_asker_out_of_view);
    RUN_TEST(follow_focus_asked_for_in_the_first_frame);
    RUN_TEST(follow_focus_panels_in_panels_all_scroll);
    RUN_TEST(follow_focus_in_a_panel_whose_place_is_half_cut_off);
    RUN_TEST(follow_focus_in_a_panel_whose_top_is_cut_off);
    RUN_TEST(follow_focus_panels_that_share_an_id_do_not_hang);
    RUN_TEST(follow_focus_skips_what_a_clip_layout_crops);
    RUN_TEST(follow_focus_uses_the_part_of_the_panel_that_shows);
    RUN_TEST(follow_focus_skips_what_is_beside_the_panel);
    RUN_TEST(follow_focus_reaches_the_rows_of_a_clipped_list_one_by_one);
    RUN_TEST(follow_focus_reaches_the_rows_of_a_clipped_list_that_stand_apart);
    RUN_TEST(follow_focus_shows_the_top_of_a_tall_widget);
    RUN_TEST(follow_focus_in_both_panes_of_a_split);
    RUN_TEST(follow_focus_reaches_every_option_of_a_dropdown);
    RUN_TEST(follow_focus_never_scrolls_for_a_click);
    RUN_TEST(follow_focus_the_wheel_takes_the_widget_away);
    RUN_TEST(follow_focus_right_after_the_wheel);
    RUN_TEST(follow_focus_looks_again_when_rows_came_in_above);
}
