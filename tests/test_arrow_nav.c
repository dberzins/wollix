// test_arrow_nav.c - .arrow_nav: the arrow keys move the keyboard focus within
// a marked container. Up and Down go to the nearest row and around at the ends,
// Left and Right stay in the row and stop. The first arrow shows the ring and
// does not move it. A widget keeps the arrows it uses itself, a scroll panel
// stands among the rows as one block, and an overlay is a group of its own. An
// arrow that did something is gone for the application; one that did not is
// still there.
// Included from test_main.c (single TU build).

#include "option_structs.h"
#include "fixtures/example_arrow_nav.h"

#define AN_UP    WLX_KEY_UP
#define AN_DOWN  WLX_KEY_DOWN
#define AN_LEFT  WLX_KEY_LEFT
#define AN_RIGHT WLX_KEY_RIGHT

// The key moves the ring to `to` and is used up, or does nothing and is not.
#define AN_MOVES(t, key, to) do { \
        ASSERT_EQ_INT((to), fs_key((t), (key))); \
        ASSERT_FALSE((t)->left_over); \
    } while (0)
#define AN_STAYS(t, key, at) do { \
        ASSERT_EQ_INT((at), fs_key((t), (key))); \
        ASSERT_TRUE((t)->left_over); \
    } while (0)

// ============================================================================
// Rows
// ============================================================================

static void an_column(FS *t) {
    wlx_layout_begin_auto(&t->ctx, WLX_VERT, 30, .arrow_nav = !t->on);
    for (int i = 0; i < 4; i++) fs_button(t, i, 30);
    wlx_layout_end(&t->ctx);
}

TEST(arrow_nav_goes_through_a_column_and_around) {
    FS t;
    fs_init(&t, an_column, 200, 200);
    AN_MOVES(&t, AN_DOWN, 0);                       // shows the ring
    AN_MOVES(&t, AN_DOWN, 1);
    AN_MOVES(&t, AN_DOWN, 2);
    AN_MOVES(&t, AN_DOWN, 3);
    AN_MOVES(&t, AN_DOWN, 0);
    AN_MOVES(&t, AN_UP, 3);
    AN_MOVES(&t, AN_UP, 2);
    AN_STAYS(&t, AN_LEFT, 2);
    AN_STAYS(&t, AN_RIGHT, 2);
    t.off = 1;                                      // disabled ones are skipped
    fs_frame(&t);
    AN_MOVES(&t, AN_UP, 0);
    AN_MOVES(&t, AN_DOWN, 2);
    fs_key(&t, WLX_KEY_ENTER);
    ASSERT_EQ_INT(2, t.clicked);
    fs_done(&t);
}

TEST(arrow_nav_is_off_by_default) {
    FS t;
    fs_init(&t, an_column, 200, 200);
    t.on = true;
    fs_frame(&t);
    AN_STAYS(&t, AN_DOWN, -1);
    fs_key(&t, WLX_KEY_TAB);
    AN_STAYS(&t, AN_DOWN, 0);
    AN_STAYS(&t, AN_UP, 0);
    fs_done(&t);
}

static void an_grid(FS *t) {        // 0 1 2 / 3 4 5 / 6
    wlx_grid_begin_auto(&t->ctx, 3, 30, .arrow_nav = true);
    for (int i = 0; i < 7; i++) fs_button(t, i, 30);
    wlx_grid_end(&t->ctx);
}

TEST(arrow_nav_in_a_grid_with_a_short_last_row) {
    static const struct { WLX_Key_Code key; int from[7]; } want[4] = {
        { WLX_KEY_DOWN,  { 3, 4, 5, 6, 6, 6, 0 } },
        { WLX_KEY_UP,    { 6, 6, 6, 0, 1, 2, 3 } },
        { WLX_KEY_RIGHT, { 1, 2, 2, 4, 5, 5, 6 } },
        { WLX_KEY_LEFT,  { 0, 0, 1, 3, 3, 4, 6 } },
    };
    for (int k = 0; k < 4; k++) {
        for (int i = 0; i < 7; i++) {
            FS t;
            fs_init(&t, an_grid, 300, 200);
            t.ask = i;
            fs_frame(&t);
            fs_frame(&t);
            ASSERT_EQ_INT(i, t.ring);
            ASSERT_EQ_INT(want[k].from[i], fs_key(&t, want[k].key));
            ASSERT_EQ_INT(want[k].from[i] == i, t.left_over);
            fs_done(&t);
        }
    }
}

// Rows of different widths: the left edges decide, not the centres.
static void an_uneven(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_auto(ctx, WLX_VERT, 30, .arrow_nav = true);
    fs_button(t, 0, 30);                            // 0 .. 300
    wlx_layout_begin(ctx, 3, WLX_HORZ);             // 0, 100, 200
    for (int i = 1; i < 4; i++) fs_button(t, i, 30);
    wlx_layout_end(ctx);
    wlx_layout_begin_s(ctx, WLX_HORZ, WLX_SIZES(WLX_SLOT_PX(180), WLX_SLOT_FLEX(1)));
    fs_button(t, 4, 30);                            // 0, 180
    fs_button(t, 5, 30);
    wlx_layout_end(ctx);
    wlx_layout_end(ctx);
}

TEST(arrow_nav_goes_by_the_left_edge) {
    FS t;
    fs_init(&t, an_uneven, 300, 200);
    AN_MOVES(&t, AN_DOWN, 0);
    AN_MOVES(&t, AN_DOWN, 1);
    AN_MOVES(&t, AN_RIGHT, 2);
    AN_MOVES(&t, AN_DOWN, 5);                       // 100: 80 from 180, 100 from 0
    AN_MOVES(&t, AN_UP, 3);                         // 180: 20 from 200
    AN_MOVES(&t, AN_DOWN, 5);
    AN_MOVES(&t, AN_LEFT, 4);
    AN_MOVES(&t, AN_DOWN, 0);
    AN_MOVES(&t, AN_UP, 4);
    fs_done(&t);
}

// Two columns, a slider with a long label at the top of the left one. The left
// edge of a slider is its label's, not the track's.
static void an_labelled(FS *t) {
    WLX_Context *ctx = &t->ctx;
    bool has = false;
    wlx_grid_begin_auto(ctx, 2, 30, .arrow_nav = true);     // 0, 200
    wlx_slider(ctx, "A label of many letters", &t->value, .font_size = 10, .out_focused = &has);
    fs_say(t, 0, has);
    for (int i = 1; i < 4; i++) fs_button(t, i, 30);
    wlx_grid_end(ctx);
}

TEST(arrow_nav_goes_by_the_label_of_a_slider) {
    FS t;
    fs_init(&t, an_labelled, 400, 200);
    AN_MOVES(&t, AN_DOWN, 0);
    AN_MOVES(&t, AN_DOWN, 2);
    AN_MOVES(&t, AN_UP, 0);
    fs_done(&t);
}

static void an_one_row(FS *t) {
    wlx_layout_begin_s(&t->ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(30)));
    wlx_layout_begin(&t->ctx, 3, WLX_HORZ, .arrow_nav = true);
    for (int i = 0; i < 3; i++) fs_button(t, i, 30);
    wlx_layout_end(&t->ctx);
    wlx_layout_end(&t->ctx);
}

// Going around a single row comes back to where it is: nothing moves.
TEST(arrow_nav_in_a_single_row) {
    FS t;
    fs_init(&t, an_one_row, 300, 200);
    AN_MOVES(&t, AN_RIGHT, 0);
    AN_MOVES(&t, AN_RIGHT, 1);
    AN_STAYS(&t, AN_DOWN, 1);
    AN_STAYS(&t, AN_UP, 1);
    AN_MOVES(&t, AN_RIGHT, 2);
    AN_STAYS(&t, AN_RIGHT, 2);
    AN_MOVES(&t, AN_LEFT, 1);
    AN_MOVES(&t, AN_LEFT, 0);
    AN_STAYS(&t, AN_LEFT, 0);
    fs_done(&t);
}

// Two groups, and a flag inside a flag. a: 1 the outer layout has the flag too.
static void an_groups(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_auto(ctx, WLX_VERT, 60, .arrow_nav = t->a == 1);
    for (int g = 0; g < 2; g++) {
        wlx_layout_begin(ctx, 2, WLX_VERT, .arrow_nav = true);
        fs_button(t, g * 2, 30);
        fs_button(t, g * 2 + 1, 30);
        wlx_layout_end(ctx);
    }
    wlx_layout_end(ctx);
}

TEST(arrow_nav_stays_in_its_group_and_the_outermost_flag_counts) {
    FS t;
    fs_init(&t, an_groups, 200, 200);
    AN_MOVES(&t, AN_DOWN, 0);
    AN_MOVES(&t, AN_DOWN, 1);
    AN_MOVES(&t, AN_DOWN, 0);                       // around within the first
    fs_key(&t, WLX_KEY_TAB);
    fs_key(&t, WLX_KEY_TAB);                        // Tab goes on into the second
    ASSERT_EQ_INT(2, t.ring);
    AN_MOVES(&t, AN_UP, 3);
    t.a = 1;
    fs_frame(&t);
    AN_MOVES(&t, AN_DOWN, 0);
    AN_MOVES(&t, AN_DOWN, 1);
    AN_MOVES(&t, AN_DOWN, 2);
    fs_done(&t);
}

// ============================================================================
// When an arrow counts
// ============================================================================

TEST(arrow_nav_repeats_and_ignores_modifiers) {
    FS t;
    fs_init(&t, an_column, 200, 200);
    fs_key(&t, AN_DOWN);
    ASSERT_EQ_INT(1, fs_repeat(&t, AN_DOWN));
    ASSERT_FALSE(t.left_over);
    ASSERT_EQ_INT(2, fs_repeat(&t, AN_DOWN));
    static const uint32_t mods[] = { WLX_MOD_SHIFT, WLX_MOD_CTRL, WLX_MOD_ALT, WLX_MOD_SUPER };
    for (int m = 0; m < 4; m++) {
        ASSERT_EQ_INT(2, fs_mod_key(&t, AN_DOWN, mods[m]));
        ASSERT_TRUE(t.left_over);
    }
    // A press goes before the repeat of another key held.
    t.in.keys_repeated[AN_UP] = true;
    ASSERT_EQ_INT(3, fs_key(&t, AN_DOWN));
    fs_done(&t);
}

TEST(arrow_nav_gives_way_to_the_mouse) {
    FS t;
    fs_init(&t, an_column, 200, 200);
    fs_key(&t, AN_DOWN);
    fs_key(&t, AN_DOWN);
    t.in.mouse_x = 50; t.in.mouse_y = 15;
    t.in.mouse_down = t.in.mouse_clicked = true;
    AN_STAYS(&t, AN_DOWN, -1);                      // the click decides
    AN_STAYS(&t, AN_DOWN, -1);                      // the button is held on a widget
    t.in.mouse_down = false;
    AN_STAYS(&t, AN_DOWN, -1);                      // the release is part of it
    ASSERT_EQ_INT(0, t.clicked);
    AN_MOVES(&t, AN_DOWN, 0);
    AN_MOVES(&t, AN_DOWN, 1);
    // Held on nothing, the button is in nobody's way.
    t.in.mouse_x = 50; t.in.mouse_y = 180;
    t.in.mouse_down = t.in.mouse_clicked = true;
    fs_frame(&t);
    AN_MOVES(&t, AN_DOWN, 1);
    fs_done(&t);
}

static char an_text[256];
static size_t an_length;

// A form: 0 a button, 1 a slider, 2 a field, 3 a text area, 4 an editor,
// 5 a checkbox, 6 a button. on: nothing is marked.
static void an_form(FS *t) {
    WLX_Context *ctx = &t->ctx;
    static char field[64], area[64];
    bool has;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_PX(30), WLX_SLOT_PX(30), WLX_SLOT_PX(60),
        WLX_SLOT_PX(60), WLX_SLOT_PX(30), WLX_SLOT_PX(30)), .arrow_nav = !t->on);
    fs_button(t, 0, 30);
    has = false; wlx_slider(ctx, NULL, &t->value, .out_focused = &has, .take_focus = t->ask == 1); fs_say(t, 1, has);
    if (t->a) { strcpy(field, "abc"); strcpy(area, "x\ny\nz"); strcpy(an_text, "x\ny\nz"); an_length = 5; t->a = 0; }
    has = false; wlx_inputbox(ctx, NULL, field, sizeof field, .height = 30, .out_focused = &has, .take_focus = t->ask == 2);
    fs_say(t, 2, has);
    has = false; wlx_textarea(ctx, NULL, area, sizeof area, .height = 60, .out_focused = &has, .take_focus = t->ask == 3);
    fs_say(t, 3, has);
    has = false;
    wlx_editor(ctx, NULL, an_text, sizeof an_text, &an_length, .height = 60, .out_focused = &has, .take_focus = t->ask == 4);
    fs_say(t, 4, has);
    has = false; wlx_checkbox(ctx, "c", &t->on2, .height = 30, .out_focused = &has, .take_focus = t->ask == 5); fs_say(t, 5, has);
    fs_button(t, 6, 30);
    wlx_layout_end(ctx);
}

static void an_form_at(FS *t, int widget) {
    fs_init(t, an_form, 200, 400);
    t->a = 1;
    t->ask = widget;
    fs_frame(t);
    fs_frame(t);
}

TEST(arrow_nav_widgets_keep_the_arrows_they_use) {
    FS t;
    // The slider: Left and Right are its own, Up and Down are not.
    an_form_at(&t, 1);
    t.value = 0.5f;
    AN_STAYS(&t, AN_RIGHT, 1);
    float moved = t.value;
    ASSERT_TRUE(moved > 0.5f);
    AN_STAYS(&t, AN_LEFT, 1);
    ASSERT_EQ_F(0.5f, t.value, 0.0001f);
    AN_MOVES(&t, AN_DOWN, 2);
    AN_MOVES(&t, AN_UP, 1);
    AN_MOVES(&t, AN_UP, 0);
    ASSERT_EQ_F(0.5f, t.value, 0.0001f);
    fs_done(&t);
    // A field being typed in: the caret keeps Left and Right.
    an_form_at(&t, 2);
    AN_STAYS(&t, AN_LEFT, 2);
    AN_STAYS(&t, AN_RIGHT, 2);
    AN_MOVES(&t, AN_DOWN, 3);
    fs_done(&t);
    an_form_at(&t, 2);
    AN_MOVES(&t, AN_UP, 1);
    fs_done(&t);
    // A text area and an editor keep all four.
    for (int w = 3; w < 5; w++) {
        an_form_at(&t, w);
        AN_STAYS(&t, AN_UP, w);
        AN_STAYS(&t, AN_DOWN, w);
        AN_STAYS(&t, AN_LEFT, w);
        AN_STAYS(&t, AN_RIGHT, w);
        fs_done(&t);
        // Escape stops the typing. The ring stays, and the arrows are free.
        an_form_at(&t, w - 1);
        ASSERT_EQ_INT(w, fs_key(&t, WLX_KEY_TAB));
        ASSERT_EQ_INT(-1, fs_key(&t, WLX_KEY_ESCAPE));  // it takes no typing
        ASSERT_TRUE(wlx_focused_id(&t.ctx) != 0);
        AN_MOVES(&t, AN_DOWN, w + 1);
        fs_done(&t);
    }
}

// Outside a group nothing changes for the slider: all four keys are its own.
TEST(arrow_nav_slider_outside_a_group_uses_all_four) {
    FS t;
    fs_init(&t, an_form, 200, 400);
    t.on = true;
    t.ask = 1;
    fs_frame(&t);
    fs_frame(&t);
    static const struct { WLX_Key_Code key; int sign; } k[] = { { AN_UP, 1 }, { AN_RIGHT, 1 }, { AN_DOWN, -1 }, { AN_LEFT, -1 } };
    for (int i = 0; i < 4; i++) {
        t.value = 0.5f;
        AN_STAYS(&t, k[i].key, 1);
        ASSERT_TRUE((t.value - 0.5f) * (float)k[i].sign > 0.0f);
    }
    fs_done(&t);
}

static void an_slider_alone(FS *t) {
    bool has = false;
    wlx_layout_begin(&t->ctx, 1, WLX_VERT, .arrow_nav = true);
    wlx_slider(&t->ctx, NULL, &t->value, .out_focused = &has);
    wlx_layout_end(&t->ctx);
    fs_say(t, 0, has);
}

// In a group it leaves Up and Down alone, also when there is nowhere to go.
TEST(arrow_nav_slider_alone_in_a_group) {
    FS t;
    fs_init(&t, an_slider_alone, 200, 30);
    t.value = 0.5f;
    AN_MOVES(&t, AN_DOWN, 0);
    AN_STAYS(&t, AN_DOWN, 0);
    ASSERT_EQ_F(0.5f, t.value, 0.0001f);
    AN_STAYS(&t, AN_UP, 0);
    ASSERT_EQ_F(0.5f, t.value, 0.0001f);
    AN_STAYS(&t, AN_RIGHT, 0);
    ASSERT_TRUE(t.value > 0.5f);
    fs_done(&t);
}

// A stepper of one's own, 1, between buttons 0 and 2 in a row. on: with the flag.
static void an_custom(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin(ctx, 3, WLX_HORZ, .arrow_nav = true);
    fs_button(t, 0, 30);
    WLX_Rect r = wlx_slot_rect(ctx);
    WLX_Interaction inter = wlx_get_interaction(ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD
        | (t->on ? WLX_INTERACT_HOLD_LEFT_RIGHT : 0));
    bool has = wlx_focused_id(ctx) == inter.id;
    if (has && wlx_is_key_actuated(ctx, WLX_KEY_RIGHT)) t->b++;
    fs_say(t, 1, has);
    fs_button(t, 2, 30);
    wlx_layout_end(ctx);
}

TEST(arrow_nav_custom_widget_with_and_without_the_flag) {
    for (int flag = 0; flag < 2; flag++) {
        FS t;
        fs_init(&t, an_custom, 300, 30);
        t.on = flag;
        fs_key(&t, AN_RIGHT);
        AN_MOVES(&t, AN_RIGHT, 1);
        ASSERT_EQ_INT(0, t.b);                      // the arrow that brought it is used up
        if (flag) {
            AN_STAYS(&t, AN_RIGHT, 1);
            ASSERT_EQ_INT(1, t.b);
            AN_STAYS(&t, AN_LEFT, 1);
        } else {
            AN_MOVES(&t, AN_RIGHT, 2);
            ASSERT_EQ_INT(0, t.b);
        }
        fs_done(&t);
    }
}

// The input method has the keys while it composes.
TEST(arrow_nav_waits_for_a_composition) {
    FS t;
    an_form_at(&t, 2);
    strcpy(t.in.preedit, "ka");
    fs_frame(&t);
    AN_STAYS(&t, AN_DOWN, 2);
    t.in.preedit[0] = 0;
    fs_frame(&t);
    fs_frame(&t);
    AN_MOVES(&t, AN_DOWN, 3);
    fs_done(&t);
}

// ============================================================================
// The first arrow
// ============================================================================

// Buttons 0-3 in a group, button 4 in none. on2: 2 is not drawn.
static void an_mixed(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_auto(ctx, WLX_VERT, 30);
    wlx_layout_auto_slot_px(ctx, 120);
    wlx_layout_begin(ctx, 4, WLX_VERT, .arrow_nav = true);
    for (int i = 0; i < 4; i++) {
        if (i == 2 && t->on2) wlx_label(ctx, "gone");
        else fs_button(t, i, 30);
    }
    wlx_layout_end(ctx);
    fs_button(t, 4, 30);
    wlx_layout_end(ctx);
}

TEST(arrow_nav_first_arrow_shows_the_ring_where_it_was) {
    FS t;
    fs_init(&t, an_mixed, 200, 200);
    fs_key(&t, AN_DOWN);
    fs_key(&t, AN_DOWN);
    fs_key(&t, AN_DOWN);
    ASSERT_EQ_INT(2, t.ring);
    fs_key(&t, WLX_KEY_ESCAPE);
    ASSERT_EQ_INT(-1, t.ring);
    AN_MOVES(&t, AN_DOWN, 2);
    AN_MOVES(&t, AN_DOWN, 3);
    fs_click(&t, 50, 190);                          // a click beside everything
    ASSERT_EQ_INT(-1, t.ring);
    AN_MOVES(&t, AN_LEFT, 3);                       // any arrow shows it
    fs_click(&t, 50, 45);
    ASSERT_EQ_INT(1, t.clicked);
    AN_MOVES(&t, AN_UP, 1);                         // the one clicked last
    // Gone, it does not count: the first of the group.
    fs_key(&t, AN_DOWN);
    ASSERT_EQ_INT(2, t.ring);
    t.on2 = true;
    fs_frame(&t);
    fs_frame(&t);
    ASSERT_EQ_INT(-1, t.ring);
    AN_MOVES(&t, AN_DOWN, 0);
    fs_done(&t);
}

TEST(arrow_nav_first_arrow_under_the_pointer) {
    FS t;
    fs_init(&t, an_mixed, 200, 200);
    t.in.mouse_x = 50; t.in.mouse_y = 75;
    fs_frame(&t);
    AN_MOVES(&t, AN_DOWN, 2);
    fs_done(&t);
    fs_init(&t, an_mixed, 200, 200);
    t.in.mouse_x = 50; t.in.mouse_y = 135;          // in no group
    fs_frame(&t);
    AN_MOVES(&t, AN_DOWN, 0);
    fs_done(&t);
    fs_init(&t, an_mixed, 200, 200);
    t.in.mouse_x = 50; t.in.mouse_y = 75;
    t.off = 2;                                      // cannot hold the focus
    fs_frame(&t);
    fs_frame(&t);
    AN_MOVES(&t, AN_DOWN, 0);
    fs_done(&t);
}

// Buttons 0 and 1, and a row between them that only answers to the pointer.
static void an_hover_row(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_auto(ctx, WLX_VERT, 30, .arrow_nav = true);
    fs_button(t, 0, 30);
    wlx_layout_begin(ctx, 1, WLX_VERT, .interact = WLX_INTERACT_HOVER);
    wlx_label(ctx, "row");
    wlx_layout_end(ctx);
    fs_button(t, 1, 30);
    wlx_layout_end(ctx);
}

TEST(arrow_nav_first_arrow_not_on_what_only_hovers) {
    FS t;
    fs_init(&t, an_hover_row, 200, 90);
    t.in.mouse_x = 50; t.in.mouse_y = 45;
    fs_frame(&t);
    AN_MOVES(&t, AN_DOWN, 0);
    AN_MOVES(&t, AN_DOWN, 1);
    fs_done(&t);
}

// After a click on something in no group, such as a canvas beside a menu, the
// arrows are the application's until the ring is back in the group.
TEST(arrow_nav_leaves_the_arrows_after_a_click_outside_a_group) {
    FS t;
    fs_init(&t, an_mixed, 200, 200);
    fs_click(&t, 50, 135);
    ASSERT_EQ_INT(4, t.clicked);
    AN_STAYS(&t, AN_DOWN, -1);
    AN_STAYS(&t, AN_UP, -1);
    fs_key(&t, WLX_KEY_TAB);
    ASSERT_EQ_INT(0, t.ring);
    AN_MOVES(&t, AN_DOWN, 1);
    fs_done(&t);
}

// An arrow in the frame where a request lands goes on from the new holder.
TEST(arrow_nav_goes_on_from_where_a_request_lands) {
    FS t;
    fs_init(&t, an_column, 200, 200);
    t.ask = 1;
    fs_frame(&t);
    AN_MOVES(&t, AN_DOWN, 2);
    fs_done(&t);
    an_form_at(&t, 0);
    t.ask = 2;
    fs_frame(&t);
    AN_STAYS(&t, AN_LEFT, 2);                       // the field's own
    t.ask = 3;
    fs_frame(&t);
    AN_STAYS(&t, AN_DOWN, 3);                       // the text area's
    fs_done(&t);
}

// ============================================================================
// Overlays
// ============================================================================

static void an_dialog_box(FS *t);

// A group 0-3, and over it a dialog, begun inside it. a: 0 none, 1 with buttons 10 and 11, 2 with
// a label only, 3 with buttons and the flag, 4 the flag on a layout inside.
static void an_dialog(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_auto(ctx, WLX_VERT, 30, .arrow_nav = true);
    for (int i = 0; i < 4; i++) fs_button(t, i, 30);
    if (t->a != 0) an_dialog_box(t);
    wlx_layout_end(ctx);
}
static void an_dialog_box(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_overlay_begin(ctx, 1, wlx_rect(20, 20, 160, 60), .arrow_nav = t->a == 3);
    if (t->a == 2) {
        wlx_label(ctx, "saved");
    } else {
        wlx_layout_begin(ctx, 2, WLX_VERT, .arrow_nav = t->a == 4);
        fs_button(t, 10, 30);
        fs_button(t, 11, 30);
        wlx_layout_end(ctx);
    }
    wlx_overlay_end(ctx);
}

TEST(arrow_nav_an_overlay_is_a_group_of_its_own) {
    FS t;
    fs_init(&t, an_dialog, 200, 200);
    fs_key(&t, AN_DOWN);
    AN_MOVES(&t, AN_DOWN, 1);
    t.a = 1;                                        // the dialog has no flag: nobody gets them
    fs_frame(&t);
    fs_frame(&t);
    AN_STAYS(&t, AN_DOWN, 1);
    fs_key(&t, WLX_KEY_TAB);
    ASSERT_EQ_INT(10, t.ring);
    AN_STAYS(&t, AN_DOWN, 10);
    t.a = 2;                                        // nothing to hold the focus: the group below
    fs_frame(&t);
    fs_frame(&t);
    AN_MOVES(&t, AN_DOWN, 0);
    for (int flag = 3; flag < 5; flag++) {
        t.a = flag;
        fs_frame(&t);
        fs_frame(&t);
        AN_MOVES(&t, AN_DOWN, 10);                  // first shown there
        AN_MOVES(&t, AN_DOWN, 11);
        AN_MOVES(&t, AN_DOWN, 10);
        t.a = 0;
        fs_frame(&t);
        fs_frame(&t);
        AN_MOVES(&t, AN_DOWN, 0);
    }
    fs_done(&t);
}

// A slider keeps Left and Right, but not from a group that opened above it.
static void an_below(FS *t) {
    WLX_Context *ctx = &t->ctx;
    bool has = false;
    wlx_layout_begin_auto(ctx, WLX_VERT, 30, .arrow_nav = true);
    wlx_slider(ctx, "s", &t->value, .height = 30, .out_focused = &has, .take_focus = t->ask == 0);
    fs_say(t, 0, has);
    wlx_layout_end(ctx);
    if (!t->a) return;
    WLX_Rect r = { 20, 60, 100, 60 };
    wlx_overlay_begin(ctx, 1, r, .arrow_nav = true);
    fs_rows(t, 10, 2);
    wlx_overlay_end(ctx);
}

TEST(arrow_nav_an_overlay_above_a_slider_gets_every_arrow) {
    static const WLX_Key_Code keys[] = { AN_LEFT, AN_RIGHT, AN_UP, AN_DOWN };
    for (int k = 0; k < 4; k++) {
        FS t;
        fs_init(&t, an_below, 200, 200);
        t.value = 0.5f;
        t.ask = 0;
        fs_frame(&t);
        fs_frame(&t);
        ASSERT_EQ_INT(0, t.ring);
        t.a = 1;
        fs_frame(&t);
        fs_frame(&t);
        ASSERT_EQ_INT(0, t.ring);
        AN_MOVES(&t, keys[k], 10);
        ASSERT_TRUE(t.value == 0.5f);
        fs_done(&t);
    }
}

// ============================================================================
// Scroll panels in a group
// ============================================================================

// Button 100, a panel of rows 0-9 showing 3, button 101.
static void an_list(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_PX(90), WLX_SLOT_PX(30)), .arrow_nav = true);
    fs_button(t, 100, 30);
    wlx_scroll_panel_begin(ctx, -1);
    fs_rows(t, 0, 10);
    wlx_scroll_panel_end(ctx);
    fs_button(t, 101, 30);
    wlx_layout_end(ctx);
}

TEST(arrow_nav_enters_a_panel_at_the_end_it_comes_from) {
    FS t;
    fs_init(&t, an_list, 200, 200);
    AN_MOVES(&t, AN_DOWN, 100);
    for (int i = 0; i < 10; i++) {
        AN_MOVES(&t, AN_DOWN, i);
        ASSERT_TRUE(fs_whole(&t));
    }
    AN_MOVES(&t, AN_DOWN, 101);
    AN_MOVES(&t, AN_DOWN, 100);
    // Scrolled to its end, it is entered at its first row all the same.
    AN_MOVES(&t, AN_DOWN, 0);
    AN_MOVES(&t, AN_UP, 100);
    AN_MOVES(&t, AN_UP, 101);
    for (int i = 9; i >= 0; i--) {
        AN_MOVES(&t, AN_UP, i);
        ASSERT_TRUE(fs_whole(&t));
    }
    // The wheel takes the row with the ring away; the arrow goes on from it.
    AN_MOVES(&t, AN_DOWN, 1);
    t.in.mouse_x = 50; t.in.mouse_y = 60;
    t.in.wheel_delta = -10.0f;
    fs_frame(&t);
    fs_frame(&t);
    ASSERT_EQ_F(0.0f, fs_shows(&t), 0.01f);
    AN_MOVES(&t, AN_DOWN, 2);
    ASSERT_TRUE(fs_whole(&t));
    fs_done(&t);
}

// A panel whose only buttons are at its two ends, 170 apart, with text
// between: scrolled to the middle, it shows none of them.
static void an_sparse(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_PX(90), WLX_SLOT_PX(30)), .arrow_nav = true);
    fs_button(t, 100, 30);
    wlx_scroll_panel_begin(ctx, -1);
    wlx_layout_begin_auto(ctx, WLX_VERT, 30);
    fs_button(t, 0, 30);
    for (int i = 0; i < 6; i++) wlx_label(ctx, "text", .height = 30);
    fs_button(t, 1, 30);
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    fs_button(t, 101, 30);
    wlx_layout_end(ctx);
}

TEST(arrow_nav_enters_a_panel_that_shows_no_widget) {
    for (int up = 0; up < 2; up++) {
        FS t;
        fs_init(&t, an_sparse, 200, 200);
        t.in.mouse_x = 50; t.in.mouse_y = 60;
        t.in.wheel_delta = -4.0f;
        fs_frame(&t);
        t.in.mouse_x = -50;
        t.ask = up ? 101 : 100;
        fs_frame(&t);
        fs_frame(&t);
        AN_MOVES(&t, up ? AN_UP : AN_DOWN, up ? 1 : 0);
        ASSERT_TRUE(fs_whole(&t));
        AN_MOVES(&t, up ? AN_UP : AN_DOWN, up ? 0 : 1);
        ASSERT_TRUE(fs_whole(&t));
        AN_MOVES(&t, up ? AN_UP : AN_DOWN, up ? 100 : 101);
        fs_done(&t);
    }
}

static void an_nested(FS *t) {      // ff_nested in a group, with a button before and after
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_PX(150), WLX_SLOT_PX(30)), .arrow_nav = true);
    fs_button(t, 100, 30);
    ff_nested(t);
    fs_button(t, 101, 30);
    wlx_layout_end(ctx);
}

TEST(arrow_nav_goes_through_panels_in_panels) {
    static const int all[] = { 0, 1, 2, 3, 4, 5, 10, 11, 12, 13, 14, 15, 20, 21, 22 };
    FS t;
    fs_init(&t, an_nested, 200, 240);
    fs_frame(&t);
    AN_MOVES(&t, AN_DOWN, 100);
    for (int round = 0; round < 2; round++) {
        for (int i = 0; i < 15; i++) {
            AN_MOVES(&t, AN_DOWN, all[i]);
            ASSERT_TRUE(fs_whole(&t));
        }
        AN_MOVES(&t, AN_DOWN, 101);
        AN_MOVES(&t, AN_DOWN, 100);
    }
    AN_MOVES(&t, AN_UP, 101);
    for (int i = 14; i >= 0; i--) {
        AN_MOVES(&t, AN_UP, all[i]);
        ASSERT_TRUE(fs_whole(&t));
    }
    AN_MOVES(&t, AN_UP, 100);
    fs_done(&t);
}

// A panel of rows 0-9 at the left, 90 high, and buttons 100-102 at the right.
static void an_beside(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90)), .arrow_nav = true);
    wlx_layout_begin(ctx, 2, WLX_HORZ);
    wlx_scroll_panel_begin(ctx, -1, .show_scrollbar = false);
    fs_rows(t, 0, 10);
    wlx_scroll_panel_end(ctx);
    fs_rows(t, 100, 3);
    wlx_layout_end(ctx);
    wlx_layout_end(ctx);
}

// Left and Right go to what shows in the same row. Up and Down in the column
// beside the panel stay in that column, and do not fall into the panel.
TEST(arrow_nav_beside_a_panel) {
    FS t;
    fs_init(&t, an_beside, 300, 90);
    AN_MOVES(&t, AN_DOWN, 0);
    AN_MOVES(&t, AN_RIGHT, 100);
    AN_MOVES(&t, AN_DOWN, 101);
    AN_MOVES(&t, AN_DOWN, 102);
    AN_MOVES(&t, AN_DOWN, 100);
    AN_MOVES(&t, AN_UP, 102);
    AN_MOVES(&t, AN_LEFT, 2);
    for (int i = 3; i < 10; i++) AN_MOVES(&t, AN_DOWN, i);
    AN_MOVES(&t, AN_RIGHT, 102);                    // beside the last row, at the bottom
    AN_MOVES(&t, AN_LEFT, 9);
    // Scrolled away, its place in the row says nothing.
    t.in.mouse_x = 50; t.in.mouse_y = 60;
    t.in.wheel_delta = 20.0f;
    fs_frame(&t);
    fs_frame(&t);
    AN_STAYS(&t, AN_RIGHT, 9);
    fs_done(&t);
}

// A panel with two rows in its 90, and beside it buttons 100-102: past its last
// row one is out of the panel, and that is beside all three.
static void an_short(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90), WLX_SLOT_PX(30)), .arrow_nav = true);
    wlx_layout_begin(ctx, 2, WLX_HORZ);
    wlx_scroll_panel_begin(ctx, 60);
    fs_rows(t, 0, 2);
    wlx_scroll_panel_end(ctx);
    fs_rows(t, 100, 3);
    wlx_layout_end(ctx);
    fs_button(t, 200, 30);
    wlx_layout_end(ctx);
}

TEST(arrow_nav_leaves_a_panel_as_a_whole) {
    FS t;
    fs_init(&t, an_short, 300, 120);
    AN_MOVES(&t, AN_DOWN, 0);
    AN_MOVES(&t, AN_DOWN, 1);
    AN_MOVES(&t, AN_DOWN, 200);
    AN_MOVES(&t, AN_UP, 1);
    fs_done(&t);
}

// Above a panel of 10 rows at the left, below it buttons 100-102 at the right.
// The rows out of the panel's view would be beside them.
static void an_stairs(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90), WLX_SLOT_PX(90)), .arrow_nav = true);
    wlx_layout_begin(ctx, 2, WLX_HORZ);
    wlx_scroll_panel_begin(ctx, -1);
    fs_rows(t, 0, 10);
    wlx_scroll_panel_end(ctx);
    wlx_label(ctx, "");
    wlx_layout_end(ctx);
    wlx_layout_begin(ctx, 2, WLX_HORZ);
    wlx_label(ctx, "");
    fs_rows(t, 100, 3);
    wlx_layout_end(ctx);
    wlx_layout_end(ctx);
}

TEST(arrow_nav_left_and_right_go_by_what_shows) {
    FS t;
    fs_init(&t, an_stairs, 300, 180);
    t.ask = 100;
    fs_frame(&t);
    fs_frame(&t);
    AN_STAYS(&t, AN_LEFT, 100);                     // row 3 would be there
    t.ask = 3;
    fs_frame(&t);
    fs_frame(&t);
    ASSERT_EQ_INT(3, t.ring);
    t.in.mouse_x = 50; t.in.mouse_y = 60;
    t.in.wheel_delta = 10.0f;
    fs_frame(&t);
    fs_frame(&t);
    ASSERT_EQ_F(0.0f, fs_shows(&t), 0.01f);
    AN_STAYS(&t, AN_RIGHT, 3);                      // out of view it is beside nothing
    fs_done(&t);
}

// Two columns of rows 0-5 and 100-105, 30 high and 8 apart, the right one b
// lower.
static void an_apart(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin(ctx, 2, WLX_HORZ, .arrow_nav = true);
    for (int side = 0; side < 2; side++) {
        wlx_push_id(ctx, (size_t)side + 1);
        wlx_layout_begin_auto(ctx, WLX_VERT, 30, .gap = 8, .padding_top = side ? (float)t->b : 0.0f);
        for (int i = 0; i < 6; i++) fs_button(t, side * 100 + i, 30);
        wlx_layout_end(ctx);
        wlx_pop_id(ctx);
    }
    wlx_layout_end(ctx);
}

// Wherever the one column stands against the other, Right finds the widget that
// is beside this one the most, and never nothing.
TEST(arrow_nav_left_and_right_half_a_row_apart) {
    for (int lower = 0; lower <= 38; lower++) {
        FS t;
        fs_init(&t, an_apart, 300, 300);
        t.b = lower;
        fs_frame(&t);
        for (int from = 1; from < 5; from++) {
            t.ask = from;
            fs_frame(&t);
            fs_frame(&t);
            ASSERT_EQ_INT(from, t.ring);
            int to = fs_key(&t, AN_RIGHT);
            // 38 a row: up to 19 lower it is the same row, then the one above.
            if (lower != 19) ASSERT_EQ_INT(100 + from - (lower > 19), to);
            else ASSERT_TRUE(to == 100 + from || to == 100 + from - 1);
            ASSERT_FALSE(t.left_over);
            fs_key(&t, AN_LEFT);
            ASSERT_TRUE(t.ring >= from - 1 && t.ring <= from + 1);
        }
        fs_done(&t);
    }
}

// Beside only a corner of it is not beside it.
static void an_corner(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin(ctx, 2, WLX_HORZ, .arrow_nav = true);
    fs_rows(t, 0, 1);
    wlx_layout_begin_auto(ctx, WLX_VERT, 30, .padding_top = (float)t->b);
    fs_button(t, 100, 30);
    wlx_layout_end(ctx);
    wlx_layout_end(ctx);
}

TEST(arrow_nav_right_ends_at_a_corner) {
    for (int lower = 0; lower <= 30; lower++) {
        FS t;
        fs_init(&t, an_corner, 300, 300);
        t.b = lower;
        fs_frame(&t);
        AN_MOVES(&t, AN_DOWN, 0);
        if (lower < 22) AN_MOVES(&t, AN_RIGHT, 100);        // 30 - 22 is a quarter and a bit
        else if (lower > 23) AN_STAYS(&t, AN_RIGHT, 0);
        fs_done(&t);
    }
}

static void an_clipped(FS *t) {
    WLX_Context *ctx = &t->ctx;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90)), .arrow_nav = true);
    wlx_scroll_panel_begin(ctx, wlx_list_clipper_height(200, 30, NULL));
    WLX_List_Clipper c = wlx_list_clipper_begin(ctx, 200, 30);
    for (size_t i = c.first; i < c.last; i++) fs_button(t, (int)i, 30);
    wlx_list_clipper_end(ctx, &c);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
}

TEST(arrow_nav_in_a_clipped_list) {
    FS t;
    fs_init(&t, an_clipped, 200, 200);
    for (int i = 0; i < 200; i++) AN_MOVES(&t, AN_DOWN, i);
    int first = fs_key(&t, AN_DOWN);                // around: the first row that is built
    ASSERT_TRUE(first > 190 && first < 199);
    for (int i = first - 1; i >= 0; i--) AN_MOVES(&t, AN_UP, i);
    int last = fs_key(&t, AN_UP);
    ASSERT_TRUE(last > 1 && last < 6);
    fs_done(&t);
}

// ============================================================================
// Every container that has the option
// ============================================================================

#define AN_CONTAINERS 9

static void an_container(FS *t) {
    WLX_Context *ctx = &t->ctx;
    bool nav = t->on;
    wlx_layout_begin(ctx, 1, WLX_VERT);
    switch (t->a) {
    case 0: wlx_layout_begin(ctx, 2, WLX_VERT, .arrow_nav = nav); break;
    case 1: wlx_layout_begin_auto(ctx, WLX_VERT, 30, .arrow_nav = nav); break;
    case 2: wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_PX(30)), .arrow_nav = nav); break;
    case 3: wlx_grid_begin(ctx, 2, 1, .arrow_nav = nav); break;
    case 4: wlx_grid_begin_auto(ctx, 1, 30, .arrow_nav = nav); break;
    case 5: wlx_grid_begin_auto_tile(ctx, 150, 30, .arrow_nav = nav); break;
    case 6: wlx_scroll_panel_begin(ctx, 60, .arrow_nav = nav); wlx_layout_begin(ctx, 2, WLX_VERT); break;
    case 7: wlx_panel_begin(ctx, .title = "p", .arrow_nav = nav); break;
    default: wlx_overlay_begin(ctx, 2, wlx_rect(0, 0, 200, 60), .arrow_nav = nav); break;
    }
    fs_button(t, 0, 30);
    fs_button(t, 1, 30);
    switch (t->a) {
    case 3: case 4: case 5: wlx_grid_end(ctx); break;
    case 6: wlx_layout_end(ctx); wlx_scroll_panel_end(ctx); break;
    case 7: wlx_panel_end(ctx); break;
    case 8: wlx_overlay_end(ctx); break;
    default: wlx_layout_end(ctx); break;
    }
    wlx_layout_end(ctx);
}

TEST(arrow_nav_on_every_container) {
    // The structs with the option, from the registry. The nine begins above
    // take their options in these six.
    int structs = 0;
#define G(group) structs += strcmp(#group, "ARROW_NAV") == 0;
#define X(name, type, groups) groups
    OPTION_STRUCTS(X)
#undef X
#undef G
    ASSERT_EQ_INT(6, structs);
    for (int c = 0; c < AN_CONTAINERS; c++) {
        for (int nav = 0; nav < 2; nav++) {
            FS t;
            fs_init(&t, an_container, 200, 200);
            t.a = c;
            t.on = nav;
            for (int i = 0; i < 3; i++) fs_frame(&t);
            fs_key(&t, WLX_KEY_TAB);
            if (nav) AN_MOVES(&t, AN_DOWN, 1);
            else     AN_STAYS(&t, AN_DOWN, 0);
            fs_done(&t);
        }
    }
}

// ============================================================================
// The documentation's example
// ============================================================================

TEST(arrow_nav_example_works_without_a_mouse) {
    WLX_Context ctx;
    Game g = { .volume = 0.5f };
    test_ctx_init(&ctx, 300, 300);
    static const int keys[] = { -1, -1, WLX_KEY_DOWN, WLX_KEY_ENTER, -1, -1, WLX_KEY_RIGHT, WLX_KEY_DOWN,
        WLX_KEY_ENTER, WLX_KEY_DOWN, WLX_KEY_ENTER, -1, -1, WLX_KEY_ENTER };
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        bool pressed[WLX_KEY_COUNT] = {0};
        if (keys[i] >= 0) pressed[keys[i]] = true;
        test_frame_begin_ex(&ctx, -50, -50, false, false, 0.0f, NULL, pressed, NULL);
        game_menu(&ctx, &g);
        test_frame_end(&ctx);
        if (i == 3)  ASSERT_TRUE(g.settings);
        if (i == 6)  ASSERT_TRUE(g.volume > 0.5f);
        if (i == 8)  ASSERT_TRUE(g.fullscreen);
        if (i == 10) ASSERT_FALSE(g.settings);
    }
    ASSERT_TRUE(g.playing);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// At random
// ============================================================================

#define AN_NODES 24

typedef struct {
    unsigned seed;
    int plan[AN_NODES][3];          // kind, flag, size of each container
    int node, widget, depth;
} AN_Rand;

static AN_Rand an_r;

static int an_rand(int n) {
    an_r.seed = an_r.seed * 1103515245u + 12345u;
    return (int)((an_r.seed >> 16) % (unsigned)n);
}

// A tree of containers read off the plan, so that every frame builds the same.
static void an_tree(FS *t) {
    WLX_Context *ctx = &t->ctx;
    if (an_r.node >= AN_NODES || an_r.depth >= 5) { fs_button(t, an_r.widget++, 30); return; }
    int *p = an_r.plan[an_r.node];
    wlx_push_id(ctx, (size_t)(1000 + an_r.node++));
    an_r.depth++;
    bool nav = p[1] == 0;
    if (p[0] < 2) {
        wlx_layout_begin(ctx, (size_t)p[2], p[0] ? WLX_HORZ : WLX_VERT, .arrow_nav = nav, .clip = p[1] == 1);
        for (int i = 0; i < p[2]; i++) an_tree(t);
        wlx_layout_end(ctx);
    } else if (p[0] < 4) {
        wlx_scroll_panel_begin(ctx, 240, .arrow_nav = nav, .follow_focus = p[1] != 1);
        wlx_layout_begin(ctx, (size_t)p[2], WLX_VERT);
        for (int i = 0; i < p[2]; i++) an_tree(t);
        wlx_layout_end(ctx);
        wlx_scroll_panel_end(ctx);
    } else {
        fs_button(t, an_r.widget++, 30);
    }
    an_r.depth--;
    wlx_pop_id(ctx);
}
static void an_random(FS *t) {
    an_r.node = an_r.widget = an_r.depth = 0;
    wlx_layout_begin(&t->ctx, 2, WLX_HORZ, .arrow_nav = t->a != 0);
    an_tree(t);
    an_tree(t);
    wlx_layout_end(&t->ctx);
}

// Whatever the tree: at most one widget has the ring, an arrow moves it or is
// left over, never both, it stays in its group, and the widget shows, unless
// the wheel has taken it away.
TEST(arrow_nav_random_trees) {
    static const WLX_Key_Code keys[] = { WLX_KEY_UP, WLX_KEY_DOWN, WLX_KEY_LEFT, WLX_KEY_RIGHT, WLX_KEY_TAB };
    int moved = 0, stayed = 0;
    for (unsigned seed = 1; seed <= 300; seed++) {
        an_r.seed = seed * 7919u;
        for (int i = 0; i < AN_NODES; i++) {
            an_r.plan[i][0] = an_rand(6);
            an_r.plan[i][1] = an_rand(5);
            an_r.plan[i][2] = 1 + an_rand(4);
        }
        FS t;
        fs_init(&t, an_random, 400, 300);
        t.a = an_rand(2);
        fs_frame(&t);
        for (int step = 0; step < 40; step++) {
            int what = an_rand(12);
            int was = t.ring;
            const WLX_Interaction_Candidate *before = fs_holder(&t);
            int group = before != NULL ? before->arrow_group : -1;
            if (what == 0) {
                fs_click(&t, an_rand(400), an_rand(300));
            } else if (what == 1) {
                t.in.mouse_x = an_rand(400); t.in.mouse_y = an_rand(300);
                t.in.wheel_delta = (float)(an_rand(9) - 4);
                fs_frame(&t);
                t.in.mouse_x = -50;
                fs_frame(&t);                   // a panel that stays draws the row it lost
            } else {
                WLX_Key_Code key = keys[an_rand(5)];
                fs_key(&t, key);
                ASSERT_TRUE(t.ring != -2);
                if (key != WLX_KEY_TAB) {
                    ASSERT_EQ_INT(t.ring == was, t.left_over);
                    if (was >= 0 && t.ring != was) ASSERT_TRUE(group > 0);
                    if (t.ring != was) moved++; else stayed++;
                }
                if (t.ring != was && t.ring >= 0) {
                    ASSERT_TRUE(fs_shows(&t) > 0.0f);
                    if (key != WLX_KEY_TAB && was >= 0) ASSERT_EQ_INT(group, fs_holder(&t)->arrow_group);
                }
            }
        }
        fs_done(&t);
    }
    ASSERT_TRUE(moved > 2000);
    ASSERT_TRUE(stayed > 1000);
}

SUITE(arrow_nav) {
    RUN_TEST(arrow_nav_goes_through_a_column_and_around);
    RUN_TEST(arrow_nav_is_off_by_default);
    RUN_TEST(arrow_nav_in_a_grid_with_a_short_last_row);
    RUN_TEST(arrow_nav_goes_by_the_left_edge);
    RUN_TEST(arrow_nav_goes_by_the_label_of_a_slider);
    RUN_TEST(arrow_nav_in_a_single_row);
    RUN_TEST(arrow_nav_stays_in_its_group_and_the_outermost_flag_counts);
    RUN_TEST(arrow_nav_repeats_and_ignores_modifiers);
    RUN_TEST(arrow_nav_gives_way_to_the_mouse);
    RUN_TEST(arrow_nav_widgets_keep_the_arrows_they_use);
    RUN_TEST(arrow_nav_slider_outside_a_group_uses_all_four);
    RUN_TEST(arrow_nav_slider_alone_in_a_group);
    RUN_TEST(arrow_nav_custom_widget_with_and_without_the_flag);
    RUN_TEST(arrow_nav_waits_for_a_composition);
    RUN_TEST(arrow_nav_first_arrow_shows_the_ring_where_it_was);
    RUN_TEST(arrow_nav_first_arrow_under_the_pointer);
    RUN_TEST(arrow_nav_first_arrow_not_on_what_only_hovers);
    RUN_TEST(arrow_nav_leaves_the_arrows_after_a_click_outside_a_group);
    RUN_TEST(arrow_nav_goes_on_from_where_a_request_lands);
    RUN_TEST(arrow_nav_an_overlay_is_a_group_of_its_own);
    RUN_TEST(arrow_nav_an_overlay_above_a_slider_gets_every_arrow);
    RUN_TEST(arrow_nav_enters_a_panel_at_the_end_it_comes_from);
    RUN_TEST(arrow_nav_enters_a_panel_that_shows_no_widget);
    RUN_TEST(arrow_nav_goes_through_panels_in_panels);
    RUN_TEST(arrow_nav_beside_a_panel);
    RUN_TEST(arrow_nav_leaves_a_panel_as_a_whole);
    RUN_TEST(arrow_nav_left_and_right_go_by_what_shows);
    RUN_TEST(arrow_nav_left_and_right_half_a_row_apart);
    RUN_TEST(arrow_nav_right_ends_at_a_corner);
    RUN_TEST(arrow_nav_in_a_clipped_list);
    RUN_TEST(arrow_nav_on_every_container);
    RUN_TEST(arrow_nav_example_works_without_a_mouse);
    RUN_TEST(arrow_nav_random_trees);
}
