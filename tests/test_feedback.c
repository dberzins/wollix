// test_feedback.c - wlx_feedback: what the user did this frame, in three flags.
// One action sets one flag in one frame: the focus ring moved by a key, a click
// on something, a new value. What the application or the library does by itself
// sets none, and neither do typing, scrolling, Escape and disabled widgets.
// Included from test_main.c (single TU build), after test_focus_request.c, whose
// frq_widget draws every operable widget by its option struct's name.

#include "option_structs.h"
#include "fixtures/example_sounds.h"

// ============================================================================
// A page with one of everything
// ============================================================================

enum {
    FB_BUTTON, FB_CHECK, FB_TOGGLE, FB_RADIO0, FB_RADIO1, FB_SLIDER, FB_DROP, FB_MENU, FB_FIELD,
    FB_CUSTOM, FB_BOX, FB_LABEL, FB_OFF, FB_PANEL, FB_KINDS
};

typedef struct {
    WLX_Context ctx;
    WLX_Input_State in;             // the next frame's; edges last one frame
    bool take[FB_KINDS], on[FB_KINDS];
    WLX_Rect at[FB_KINDS];
    bool check, toggle, menu, sub;
    int radio, drop, clicks;        // clicks: on what is only clicked
    bool drop_returned;
    float slide;
    char text[32];
    int moved, activated, changed;  // frames in which each flag was set
    WLX_Feedback last;
    uint32_t scribble;              // not 0: overwrites the flags between the widgets
} FB;

static uint32_t fb_rand(uint32_t *s) {
    *s = *s * 1664525u + 1013904223u;
    return *s >> 8;
}

// After each widget: its place, and with `scribble` some flags nobody set.
static void fb_mark(FB *t, int kind) {
    if (kind != FB_MENU) t->at[kind] = wlx_last_rect(&t->ctx);
    if (t->scribble == 0) return;
    uint32_t r = fb_rand(&t->scribble);
    t->ctx.feedback = (WLX_Feedback){ (r & 1) != 0, (r & 2) != 0, (r & 4) != 0 };
}

#define FB_T(k) .take_focus = t->take[k], .out_focused = &t->on[k]

static void fb_page(FB *t) {
    static const char *names[] = { "one", "two", "three", "four" };
    WLX_Context *ctx = &t->ctx;
    const uint32_t operable = WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD;
    wlx_layout_begin_auto(ctx, WLX_VERT, 30, .arrow_nav = true);
    t->clicks += wlx_button(ctx, "button", FB_T(FB_BUTTON));
    fb_mark(t, FB_BUTTON);
    wlx_checkbox(ctx, "check", &t->check, FB_T(FB_CHECK));
    fb_mark(t, FB_CHECK);
    wlx_toggle(ctx, "toggle", &t->toggle, FB_T(FB_TOGGLE));
    fb_mark(t, FB_TOGGLE);
    wlx_radio(ctx, "r0", &t->radio, 0, FB_T(FB_RADIO0));
    fb_mark(t, FB_RADIO0);
    wlx_radio(ctx, "r1", &t->radio, 1, FB_T(FB_RADIO1));
    fb_mark(t, FB_RADIO1);
    wlx_slider(ctx, NULL, &t->slide, .show_value = false, FB_T(FB_SLIDER));
    fb_mark(t, FB_SLIDER);
    t->drop_returned = wlx_dropdown(ctx, "drop", &t->drop, names, 4, FB_T(FB_DROP));
    fb_mark(t, FB_DROP);
    t->at[FB_MENU] = wlx_rect(0, t->at[FB_DROP].y + 30, t->at[FB_DROP].w, 30);
    if (wlx_menu_button_begin(ctx, "menu", &t->menu, FB_T(FB_MENU))) {
        t->clicks += wlx_menu_item(ctx, "first");
        wlx_menu_item(ctx, "more", .keep_open = true);
        if (wlx_submenu_begin(ctx, &t->sub)) {
            t->clicks += wlx_menu_item(ctx, "deep");
            wlx_menu_end(ctx);
        }
        wlx_menu_end(ctx);
    }
    fb_mark(t, FB_MENU);
    wlx_inputbox(ctx, NULL, t->text, sizeof t->text, FB_T(FB_FIELD));
    fb_mark(t, FB_FIELD);

    WLX_Rect r = wlx_slot_rect(ctx);
    WLX_Interaction it = wlx_get_interaction(ctx, r,
        operable | (t->take[FB_CUSTOM] ? (uint32_t)WLX_INTERACT_TAKE_FOCUS : 0u));
    t->on[FB_CUSTOM] = it.id == wlx_focused_id(ctx);
    t->clicks += it.clicked;
    fb_mark(t, FB_CUSTOM);
    t->at[FB_CUSTOM] = r;

    wlx_layout_begin(ctx, 1, WLX_VERT, .interact = operable
        | (t->take[FB_BOX] ? (uint32_t)WLX_INTERACT_TAKE_FOCUS : 0u), .interact_out = &it);
    wlx_label(ctx, "in a container");
    fb_mark(t, FB_BOX);
    wlx_layout_end(ctx);
    t->on[FB_BOX] = it.id == wlx_focused_id(ctx);
    t->clicks += it.clicked;

    wlx_label(ctx, "a label alone");
    fb_mark(t, FB_LABEL);
    wlx_button(ctx, "off", .disabled = true);
    fb_mark(t, FB_OFF);
    wlx_layout_auto_slot_px(ctx, 60);
    wlx_scroll_panel_begin(ctx, 600, .scrollbar_width = 20);
    wlx_widget(ctx, .height = 600);
    wlx_scroll_panel_end(ctx);
    t->at[FB_PANEL] = wlx_rect(0, t->at[FB_OFF].y + 30, 300, 60);
    wlx_layout_end(ctx);
}

static void fb_frame(FB *t) {
    test_frame_begin_input(&t->ctx, &t->in);
    wlx_layout_begin(&t->ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    fb_page(t);
    wlx_layout_end(&t->ctx);
    WLX_Feedback f = wlx_feedback(&t->ctx);
    test_frame_end(&t->ctx);
    WLX_Feedback again = wlx_feedback(&t->ctx);   // the same after wlx_end, and as often as read
    ASSERT_TRUE(f.focus_moved == again.focus_moved && f.activated == again.activated && f.changed == again.changed);
    t->last = f;
    t->moved += f.focus_moved;
    t->activated += f.activated;
    t->changed += f.changed;
    memset(t->in.keys_pressed, 0, sizeof t->in.keys_pressed);
    memset(t->in.keys_repeated, 0, sizeof t->in.keys_repeated);
    memset(t->in.text_input, 0, sizeof t->in.text_input);
    t->in.mouse_clicked = t->in.mouse_right_clicked = false;
    t->in.wheel_delta = 0;
    t->in.modifiers = 0;
}

static void fb_zero(FB *t) { t->moved = t->activated = t->changed = 0; }

static void fb_rest(FB *t) {
    for (int i = 0; i < 6; i++) fb_frame(t);
}

static void fb_init(FB *t) {
    memset(t, 0, sizeof *t);
    test_ctx_init(&t->ctx, 300, 800);
    t->in.preedit_cursor = t->in.preedit_sel_len = -1;
    t->in.mouse_x = t->in.mouse_y = -50;
    t->slide = 0.5f;
    fb_rest(t);
}

static void fb_key(FB *t, WLX_Key_Code key) {
    t->in.keys_pressed[key] = true;
    fb_frame(t);
}

static void fb_point(FB *t, int kind, float part) {
    t->in.mouse_x = (int)(t->at[kind].x + t->at[kind].w * part);
    t->in.mouse_y = (int)(t->at[kind].y + t->at[kind].h / 2);
    fb_frame(t);
}

static void fb_press(FB *t, int kind, float part) {
    fb_point(t, kind, part);
    t->in.mouse_clicked = t->in.mouse_down = true;
    fb_frame(t);
}

static void fb_release(FB *t) {
    t->in.mouse_down = false;
    fb_frame(t);
}

static void fb_click(FB *t, int kind, float part) {
    fb_press(t, kind, part);
    fb_release(t);
}

// The focus to a widget, by the application, and the counts from there.
static void fb_to(FB *t, int kind) {
    t->in.mouse_x = t->in.mouse_y = -50;
    t->take[kind] = true;
    fb_rest(t);
    t->take[kind] = false;
    fb_rest(t);
    ASSERT_TRUE(t->on[kind]);
    ASSERT_EQ_INT(0, t->moved + t->activated + t->changed);
}

// The action just made, and six frames after it, set the flags in so many frames.
#define FB_SAW(t, moved_, activated_, changed_) do { \
        fb_rest(t); \
        ASSERT_EQ_INT((moved_), (t)->moved); \
        ASSERT_EQ_INT((activated_), (t)->activated); \
        ASSERT_EQ_INT((changed_), (t)->changed); \
        fb_zero(t); \
    } while (0)

// ============================================================================
// The three flags
// ============================================================================

TEST(feedback_when_a_key_moves_the_ring) {
    FB t;
    fb_init(&t);
    FB_SAW(&t, 0, 0, 0);
    fb_key(&t, WLX_KEY_TAB);                    // it appears
    FB_SAW(&t, 1, 0, 0);
    fb_key(&t, WLX_KEY_TAB);
    FB_SAW(&t, 1, 0, 0);
    fb_key(&t, WLX_KEY_DOWN);
    FB_SAW(&t, 1, 0, 0);
    t.in.keys_repeated[WLX_KEY_DOWN] = true;    // each repeat is an action
    fb_frame(&t);
    FB_SAW(&t, 1, 0, 0);
    fb_key(&t, WLX_KEY_RIGHT);                  // a row of one: nowhere to go
    FB_SAW(&t, 0, 0, 0);
    fb_key(&t, WLX_KEY_ESCAPE);                 // it goes away
    FB_SAW(&t, 0, 0, 0);
    fb_key(&t, WLX_KEY_UP);                     // it appears where it was
    FB_SAW(&t, 1, 0, 0);
    wlx_context_destroy(&t.ctx);
}

TEST(feedback_when_the_ring_moves_by_itself) {
    FB t;
    fb_init(&t);
    fb_to(&t, FB_CHECK);                        // .take_focus: asserts no flag
    fb_to(&t, FB_BUTTON);
    fb_click(&t, FB_LABEL, 0.5f);               // a press drops the ring
    FB_SAW(&t, 0, 0, 0);
    wlx_context_destroy(&t.ctx);
}

// Tab with one stop: around to the same widget.
TEST(feedback_when_tab_has_nowhere_to_go) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 200, 60);
    int moved = 0;
    for (int f = 0; f < 4; f++) {
        WLX_Input_State in = { .preedit_cursor = -1, .preedit_sel_len = -1, .mouse_x = -50 };
        in.keys_pressed[WLX_KEY_TAB] = f > 0;
        test_frame_begin_input(&ctx, &in);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        wlx_button(&ctx, "only");
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        moved += wlx_feedback(&ctx).focus_moved;
    }
    ASSERT_EQ_INT(1, moved);
    wlx_context_destroy(&ctx);
}

TEST(feedback_when_something_is_clicked) {
    FB t;
    fb_init(&t);
    static const int kinds[] = { FB_BUTTON, FB_CUSTOM, FB_BOX };
    for (int i = 0; i < 3; i++) {
        fb_press(&t, kinds[i], 0.5f);
        FB_SAW(&t, 0, 0, 0);                    // with the release, as the click
        fb_release(&t);
        FB_SAW(&t, 0, 1, 0);
        fb_to(&t, kinds[i]);
        fb_key(&t, WLX_KEY_ENTER);
        FB_SAW(&t, 0, 1, 0);
        fb_key(&t, WLX_KEY_SPACE);
        FB_SAW(&t, 0, 1, 0);
    }
    ASSERT_EQ_INT(9, t.clicks);
    fb_press(&t, FB_BUTTON, 0.5f);              // let go beside it: no click
    fb_point(&t, FB_LABEL, 0.5f);
    fb_release(&t);
    FB_SAW(&t, 0, 0, 0);
    wlx_context_destroy(&t.ctx);
}

TEST(feedback_when_a_value_changes) {
    FB t;
    fb_init(&t);
    fb_click(&t, FB_CHECK, 0.03f);
    FB_SAW(&t, 0, 0, 1);
    ASSERT_TRUE(t.check);
    fb_to(&t, FB_TOGGLE);
    fb_key(&t, WLX_KEY_SPACE);
    FB_SAW(&t, 0, 0, 1);
    ASSERT_TRUE(t.toggle);
    fb_click(&t, FB_RADIO1, 0.03f);
    FB_SAW(&t, 0, 0, 1);
    ASSERT_EQ_INT(1, t.radio);
    fb_click(&t, FB_RADIO1, 0.03f);             // the one already chosen
    FB_SAW(&t, 0, 0, 0);
    wlx_context_destroy(&t.ctx);
}

TEST(feedback_of_a_slider) {
    FB t;
    fb_init(&t);
    fb_to(&t, FB_SLIDER);
    fb_key(&t, WLX_KEY_RIGHT);
    FB_SAW(&t, 0, 0, 1);
    fb_key(&t, WLX_KEY_END);
    FB_SAW(&t, 0, 0, 1);
    ASSERT_EQ_F(1.0f, t.slide, 0.0001f);
    fb_key(&t, WLX_KEY_RIGHT);                  // at its end
    FB_SAW(&t, 0, 0, 0);
    fb_press(&t, FB_SLIDER, 0.2f);              // the press reports, the drag does not
    ASSERT_EQ_INT(1, t.changed);
    float pressed = t.slide;
    for (int i = 0; i < 20; i++) {
        t.in.mouse_x += 5;
        fb_frame(&t);
    }
    fb_release(&t);
    ASSERT_TRUE(t.slide > pressed + 0.2f);
    FB_SAW(&t, 0, 0, 1);
    t.slide = 7.0f;                             // the application's own mistake, corrected
    fb_frame(&t);
    ASSERT_EQ_F(1.0f, t.slide, 0.0001f);
    FB_SAW(&t, 0, 0, 0);
    wlx_context_destroy(&t.ctx);
}

// A drag reports once also when the press changes nothing: where the last drag
// ended, and on the outer half of the thumb at either end. A second slider, drawn
// after or before, makes no difference.
TEST(feedback_of_a_slider_dragged_from_its_value) {
    static const struct { float value; int from, by; bool at_press; } cases[] = {
        { 0.5f, 100, 5, true }, { -1.0f, 260, -5, false }, { 1.0f, 398, -5, false }, { 0.0f, 1, 5, false },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) for (int row = 0; row < 2; row++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 400, 80);
        float v[2] = { 0.5f, 0.5f };
        const bool again = cases[i].value < 0.0f;       // a drag before it leaves the value there
        if (!again) v[row] = cases[i].value;
        int x = cases[i].from, reports = 0, returned = 0, first = -1;
        for (int f = again ? -6 : -2; f < 24; f++) {
            const bool down = (f >= 0 && f < 22) || f == -4 || f == -3;
            if (f == 0) reports = returned = 0;
            if (f > 0 && f < 22) x += cases[i].by;
            test_frame_begin(&ctx, x, 20 + 40 * row, down, f == 0 || f == -4);
            wlx_layout_begin(&ctx, 2, WLX_VERT, .padding = 0, .gap = 0);
            returned += wlx_slider(&ctx, NULL, &v[0], .show_value = false);
            returned += wlx_slider(&ctx, NULL, &v[1], .show_value = false);
            wlx_layout_end(&ctx);
            test_frame_end(&ctx);
            reports += wlx_feedback(&ctx).changed;
            if (f >= 0 && first < 0 && wlx_feedback(&ctx).changed) first = f;
        }
        ASSERT_TRUE(returned > 15);
        ASSERT_EQ_INT(1, reports);
        ASSERT_TRUE(cases[i].at_press ? first == 0 : first > 0);
        ASSERT_EQ_F(0.5f, v[1 - row], 0.0f);
        wlx_context_destroy(&ctx);
    }
}

TEST(feedback_of_a_dropdown) {
    FB t;
    fb_init(&t);
    fb_to(&t, FB_DROP);
    fb_key(&t, WLX_KEY_ENTER);                  // opens; the ring goes in by itself
    FB_SAW(&t, 0, 1, 0);
    fb_key(&t, WLX_KEY_DOWN);
    FB_SAW(&t, 1, 0, 0);
    fb_key(&t, WLX_KEY_ENTER);                  // another one: a new value only
    FB_SAW(&t, 0, 0, 1);
    ASSERT_EQ_INT(1, t.drop);
    fb_key(&t, WLX_KEY_ENTER);
    FB_SAW(&t, 0, 1, 0);
    fb_key(&t, WLX_KEY_ENTER);                  // the one already chosen
    FB_SAW(&t, 0, 1, 0);
    ASSERT_EQ_INT(1, t.drop);
    fb_key(&t, WLX_KEY_ENTER);
    FB_SAW(&t, 0, 1, 0);
    fb_key(&t, WLX_KEY_ESCAPE);                 // closes; the ring goes back by itself
    FB_SAW(&t, 0, 0, 0);
    fb_click(&t, FB_DROP, 0.5f);                // the face opens it and closes it
    FB_SAW(&t, 0, 1, 0);
    fb_click(&t, FB_DROP, 0.5f);
    FB_SAW(&t, 0, 1, 0);
    fb_click(&t, FB_DROP, 0.5f);
    fb_rest(&t);
    fb_zero(&t);
    fb_click(&t, FB_BUTTON, 0.5f);              // a click beside closes it, and is the button's
    FB_SAW(&t, 0, 1, 0);
    fb_click(&t, FB_DROP, 0.5f);
    fb_rest(&t);
    fb_zero(&t);
    fb_click(&t, FB_LABEL, 0.5f);               // ... or nobody's
    FB_SAW(&t, 0, 0, 0);
    wlx_context_destroy(&t.ctx);
}

TEST(feedback_of_a_menu) {
    FB t;
    fb_init(&t);
    fb_to(&t, FB_MENU);
    fb_key(&t, WLX_KEY_ENTER);
    FB_SAW(&t, 0, 1, 0);
    ASSERT_TRUE(t.menu);
    fb_key(&t, WLX_KEY_DOWN);
    FB_SAW(&t, 1, 0, 0);
    fb_key(&t, WLX_KEY_RIGHT);                  // into the submenu, and out of it
    FB_SAW(&t, 1, 0, 0);
    ASSERT_TRUE(t.sub);
    fb_key(&t, WLX_KEY_RIGHT);                  // no further
    FB_SAW(&t, 0, 0, 0);
    fb_key(&t, WLX_KEY_LEFT);
    FB_SAW(&t, 1, 0, 0);
    ASSERT_FALSE(t.sub);
    fb_key(&t, WLX_KEY_LEFT);
    FB_SAW(&t, 0, 0, 0);
    fb_key(&t, WLX_KEY_UP);
    FB_SAW(&t, 1, 0, 0);
    fb_key(&t, WLX_KEY_ENTER);                  // the item; the menu closes, the ring goes back
    FB_SAW(&t, 0, 1, 0);
    ASSERT_FALSE(t.menu);
    fb_click(&t, FB_MENU, 0.5f);
    FB_SAW(&t, 0, 1, 0);
    fb_key(&t, WLX_KEY_ESCAPE);
    FB_SAW(&t, 0, 0, 0);
    wlx_context_destroy(&t.ctx);
}

// ============================================================================
// What sets none
// ============================================================================

TEST(feedback_of_what_is_no_action) {
    FB t;
    fb_init(&t);
    fb_click(&t, FB_OFF, 0.5f);                 // a disabled button, a label
    FB_SAW(&t, 0, 0, 0);
    fb_click(&t, FB_LABEL, 0.1f);
    FB_SAW(&t, 0, 0, 0);
    fb_point(&t, FB_BUTTON, 0.5f);              // the pointer alone, the right button
    t.in.mouse_right_clicked = true;
    fb_frame(&t);
    FB_SAW(&t, 0, 0, 0);

    fb_point(&t, FB_PANEL, 0.3f);               // the wheel
    t.in.wheel_delta = -1;
    fb_frame(&t);
    FB_SAW(&t, 0, 0, 0);
    fb_press(&t, FB_PANEL, 0.97f);              // the scrollbar
    for (int i = 0; i < 5; i++) {
        t.in.mouse_y += 3;
        fb_frame(&t);
    }
    fb_release(&t);
    FB_SAW(&t, 0, 0, 0);

    fb_click(&t, FB_FIELD, 0.5f);               // typing
    FB_SAW(&t, 0, 0, 0);
    ASSERT_TRUE(t.on[FB_FIELD]);
    strcpy(t.in.text_input, "a");
    fb_frame(&t);
    FB_SAW(&t, 0, 0, 0);
    ASSERT_EQ_STR("a", t.text);
    fb_key(&t, WLX_KEY_LEFT);
    FB_SAW(&t, 0, 0, 0);
    fb_key(&t, WLX_KEY_ENTER);
    FB_SAW(&t, 0, 0, 0);
    ASSERT_FALSE(t.on[FB_FIELD]);
    wlx_context_destroy(&t.ctx);
}

TEST(feedback_before_the_first_frame_and_after_a_begin) {
    FB t;
    memset(&t, 0, sizeof t);
    test_ctx_init(&t.ctx, 300, 800);
    WLX_Feedback f = wlx_feedback(&t.ctx);
    ASSERT_FALSE(f.focus_moved || f.activated || f.changed);
    wlx_context_destroy(&t.ctx);

    fb_init(&t);
    fb_click(&t, FB_BUTTON, 0.5f);
    ASSERT_TRUE(t.last.activated);
    test_frame_begin_input(&t.ctx, &t.in);
    f = wlx_feedback(&t.ctx);
    ASSERT_FALSE(f.focus_moved || f.activated || f.changed);
    test_frame_end(&t.ctx);
    wlx_context_destroy(&t.ctx);
}

// Two flags in a frame are two actions.
TEST(feedback_of_two_actions_in_one_frame) {
    FB t;
    fb_init(&t);
    fb_press(&t, FB_BUTTON, 0.5f);
    fb_key(&t, WLX_KEY_TAB);                    // while it is held, the ring goes to the checkbox
    FB_SAW(&t, 1, 0, 0);
    ASSERT_TRUE(t.on[FB_CHECK]);
    t.in.mouse_down = false;                    // let go as Space checks the box
    fb_key(&t, WLX_KEY_SPACE);
    ASSERT_TRUE(t.last.activated && t.last.changed && !t.last.focus_moved);
    ASSERT_TRUE(t.check);
    FB_SAW(&t, 0, 1, 1);
    wlx_context_destroy(&t.ctx);
}

// ============================================================================
// Every operable widget
// ============================================================================

typedef struct {
    const char *name;
    WLX_Key_Code key;               // what operates it
    int activated, changed;
    float part;                     // where along its width a click does; 0: in the middle
} FB_Expect;

// One row for each option struct with the state fields; a new widget without one
// fails the test below.
static const FB_Expect fb_expect[] = {
    { "button",      WLX_KEY_SPACE, 1, 0, 0 },
    { "menu_button", WLX_KEY_SPACE, 1, 0, 0 },
    { "menu_item",   WLX_KEY_SPACE, 1, 0, 0 },
    { "dropdown",    WLX_KEY_SPACE, 1, 0, 0 },
    { "container",   WLX_KEY_SPACE, 1, 0, 0 },
    { "checkbox",    WLX_KEY_SPACE, 0, 1, 0 },
    { "toggle",      WLX_KEY_SPACE, 0, 1, 0 },
    { "radio",       WLX_KEY_SPACE, 0, 1, 0 },
    { "slider",      WLX_KEY_RIGHT, 0, 1, 0 },
    { "stepper",     WLX_KEY_RIGHT, 0, 1, 0.98f },
    { "stepper_int", WLX_KEY_RIGHT, 0, 1, 0.98f },
    { "inputbox",    WLX_KEY_SPACE, 0, 0, 0 },
    { "textarea",    WLX_KEY_SPACE, 0, 0, 0 },
    { "editor",      WLX_KEY_SPACE, 0, 0, 0 },
};

// Operates the widget once, by key or with the mouse.
static void fb_operate(const FB_Expect *e, bool by_mouse) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    FRQ_Widget w = {0};
    WLX_Rect zone = {0};
    int moved = 0, activated = 0, changed = 0;
    for (int f = 0; f < 10; f++) {
        WLX_Input_State in = {0};
        in.preedit_cursor = in.preedit_sel_len = -1;
        in.mouse_x = in.mouse_y = -50;
        if (by_mouse && f >= 5) {
            in.mouse_x = (int)(zone.x + zone.w * (e->part > 0 ? e->part : 0.5f));
            in.mouse_y = (int)(zone.y + zone.h / 2);
            in.mouse_down = in.mouse_clicked = f == 6;
        } else if (!by_mouse && f == 6) {
            in.keys_pressed[e->key] = true;
        }
        test_frame_begin_input(&ctx, &in);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0,
            .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(60) });
        ASSERT_TRUE(frq_widget(&ctx, e->name, f == 2, &w));
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        WLX_Feedback now = wlx_feedback(&ctx);
        moved += now.focus_moved;
        activated += now.activated;
        changed += now.changed;
        const WLX_Candidate_List *c = &ctx.cands[ctx.cand_frame & 1];
        for (size_t i = 0; f == 4 && i < c->count; i++) {
            if (c->items[i].focusable && (c->items[i].id == ctx.interaction.focus_id || c->items[i].field)) zone = c->items[i].rect;
        }
    }
    if (activated != e->activated || changed != e->changed) {
        printf("    %s by %s: activated %d, changed %d\n", e->name, by_mouse ? "mouse" : "key", activated, changed);
    }
    ASSERT_TRUE(zone.w > 0);
    ASSERT_EQ_INT(0, moved);
    ASSERT_EQ_INT(e->activated, activated);
    ASSERT_EQ_INT(e->changed, changed);
    wlx_context_destroy(&ctx);
}

TEST(feedback_of_every_operable_widget) {
#define G(group) #group " "
#define X(name, type, groups) { #name, "" groups },
    static const struct { const char *name, *groups; } all[] = {
        OPTION_STRUCTS(X)
        { "textarea", "WIDGET_STATE " }, { "container", "WIDGET_STATE " },
    };
#undef X
#undef G
    size_t widgets = 0, rows = sizeof fb_expect / sizeof fb_expect[0];
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) {
        if (strstr(all[i].groups, "WIDGET_STATE ") == NULL) continue;
        widgets++;
        size_t k = 0;
        while (k < rows && strcmp(fb_expect[k].name, all[i].name) != 0) k++;
        if (k == rows) printf("    %s: no row in fb_expect\n", all[i].name);
        ASSERT_TRUE(k < rows);
        fb_operate(&fb_expect[k], false);
        fb_operate(&fb_expect[k], true);
    }
    ASSERT_EQ_INT((int)rows, (int)widgets);
}

// ============================================================================
// Random runs
// ============================================================================

static void fb_random_input(FB *t, uint32_t *s, int *actions) {
    static const WLX_Key_Code keys[] = {
        WLX_KEY_TAB, WLX_KEY_UP, WLX_KEY_DOWN, WLX_KEY_LEFT, WLX_KEY_RIGHT, WLX_KEY_ENTER,
        WLX_KEY_SPACE, WLX_KEY_ESCAPE, WLX_KEY_HOME, WLX_KEY_END,
    };
    *actions = 0;
    if (fb_rand(s) % 3 == 0) {
        t->in.mouse_x = (int)(fb_rand(s) % 300);
        t->in.mouse_y = (int)(fb_rand(s) % 480);
    }
    if (t->in.mouse_down) {
        if (fb_rand(s) % 3 == 0) {
            t->in.mouse_down = false;
            ++*actions;
        }
    } else if (fb_rand(s) % 8 == 0) {
        t->in.mouse_down = t->in.mouse_clicked = true;
        ++*actions;
    }
    if (fb_rand(s) % 4 == 0) {
        WLX_Key_Code key = keys[fb_rand(s) % (sizeof keys / sizeof keys[0])];
        if (fb_rand(s) % 4 == 0) t->in.keys_repeated[key] = true;
        else t->in.keys_pressed[key] = true;
        ++*actions;
    }
}

// The flags against what can be seen from outside: the values, the clicks the
// widgets returned and where the ring is. Without a key, a press or a release no
// flag is set, but for a drag's first new value, and one of them sets one flag at
// most.
TEST(feedback_random_run) {
    int moved = 0, activated = 0, changed = 0, quiet = 0, corrected = 0, late = 0;
    for (uint32_t seed = 1; seed <= 8; seed++) {
        FB t;
        fb_init(&t);
        uint32_t s = seed * 7919u;
        bool reported = false;          // this press's drag
        for (int f = 0; f < 3000; f++) {
            int actions = 0;
            fb_random_input(&t, &s, &actions);
            if (fb_rand(&s) % 50 == 0) t.take[fb_rand(&s) % FB_KINDS] ^= true;   // the application moves the ring
            bool app = fb_rand(&s) % 60 == 0;
            if (app) t.slide = fb_rand(&s) % 2 ? 1.5f : -0.5f;                     // ... and sets a value outside the range
            bool pressed = t.in.mouse_clicked, tab_or_arrow = false;
            for (int k = 0; k < WLX_KEY_COUNT; k++) {
                if (!t.in.keys_pressed[k] && !t.in.keys_repeated[k]) continue;
                tab_or_arrow = k == WLX_KEY_TAB || k == WLX_KEY_UP || k == WLX_KEY_DOWN || k == WLX_KEY_LEFT || k == WLX_KEY_RIGHT;
            }

            bool check = t.check, toggle = t.toggle, menu = t.menu, sub = t.sub;
            int radio = t.radio, drop = t.drop, clicks = t.clicks;
            float slide = wlx_clampf(t.slide, 0.0f, 1.0f);
            WLX_Id ring = wlx_focused_id(&t.ctx);
            bool asked = t.ctx.interaction.focus_request_id != 0;
            bool dragged = t.ctx.interaction.active_id != 0 && !pressed;
            fb_frame(&t);

            bool value = t.check != check || t.toggle != toggle || t.radio != radio || t.drop != drop;
            bool slid = t.slide != slide;
            if (value) ASSERT_TRUE(t.last.changed);
            if (pressed) reported = false;
            const bool first = slid && dragged && !reported;
            if (slid && (!dragged || first)) ASSERT_TRUE(t.last.changed);
            if (slid && reported && t.in.mouse_down && !value) ASSERT_FALSE(t.last.changed);
            reported |= slid;
            late += first;
            if (!value && !slid) ASSERT_FALSE(t.last.changed);
            corrected += app && !slid;

            if (t.clicks != clicks || (t.menu && !menu)) ASSERT_TRUE(t.last.activated);
            if (t.drop_returned) ASSERT_TRUE(t.last.changed || t.last.activated);

            WLX_Id ring_now = wlx_focused_id(&t.ctx);
            if (!tab_or_arrow) ASSERT_FALSE(t.last.focus_moved);
            else if (!asked && ring_now != 0 && ring_now != ring) ASSERT_TRUE(t.last.focus_moved);
            if (t.last.focus_moved && t.sub == sub) ASSERT_TRUE(ring_now != ring);

            int flags = t.last.focus_moved + t.last.activated + t.last.changed;
            ASSERT_TRUE(flags <= actions + first);
            quiet += actions == 0;
            moved += t.last.focus_moved;
            activated += t.last.activated;
            changed += t.last.changed;
        }
        wlx_context_destroy(&t.ctx);
    }
    ASSERT_TRUE(moved > 500);
    ASSERT_TRUE(activated > 300);
    ASSERT_TRUE(changed > 200);
    ASSERT_TRUE(quiet > 5000);
    ASSERT_TRUE(corrected > 100);
    ASSERT_TRUE(late > 0);
}

// The flags are only an output: with others written over them between the widgets,
// every frame has the same input, state and drawing.
TEST(feedback_changes_nothing) {
    for (uint32_t seed = 1; seed <= 4; seed++) {
        FB a, b;
        fb_init(&a);
        fb_init(&b);
        b.scribble = seed * 31u;
        uint32_t sa = seed * 104729u, sb = sa;
        for (int f = 0; f < 2000; f++) {
            int actions;
            fb_random_input(&a, &sa, &actions);
            fb_random_input(&b, &sb, &actions);
            fb_frame(&a);
            fb_frame(&b);
            ASSERT_TRUE(a.ctx.frame_digest == b.ctx.frame_digest);
            ASSERT_EQ_INT(a.clicks, b.clicks);
            ASSERT_EQ_INT(a.drop, b.drop);
            ASSERT_EQ_ID(wlx_focused_id(&a.ctx), wlx_focused_id(&b.ctx));
        }
        wlx_context_destroy(&a.ctx);
        wlx_context_destroy(&b.ctx);
    }
}

// ============================================================================
// The example of the documentation
// ============================================================================

static Sound_Id fb_example_frame(WLX_Context *ctx, Options_Screen *o, WLX_Input_State *in) {
    test_frame_begin_input(ctx, in);
    Sound_Id sound = options_screen(ctx, o);
    test_frame_end(ctx);
    memset(in->keys_pressed, 0, sizeof in->keys_pressed);
    return sound;
}

TEST(feedback_example_of_the_docs) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 300, 200);
    Options_Screen o = { .volume = 0.5f };
    WLX_Input_State in = { .preedit_cursor = -1, .preedit_sel_len = -1, .mouse_x = -50, .mouse_y = -50 };
    static const struct { WLX_Key_Code key; Sound_Id sound; } steps[] = {
        { WLX_KEY_DOWN,  SOUND_MOVE },          // the toggle
        { WLX_KEY_ENTER, SOUND_MOVE },          // a new value
        { WLX_KEY_DOWN,  SOUND_MOVE },          // the slider
        { WLX_KEY_RIGHT, SOUND_MOVE },
        { WLX_KEY_ENTER, SOUND_NONE },
        { WLX_KEY_DOWN,  SOUND_MOVE },          // the test tone
        { WLX_KEY_ENTER, SOUND_NONE },
        { WLX_KEY_DOWN,  SOUND_MOVE },          // Quit
        { WLX_KEY_ENTER, SOUND_SELECT },
    };
    ASSERT_EQ_INT(SOUND_NONE, fb_example_frame(&ctx, &o, &in));
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; i++) {
        in.keys_pressed[steps[i].key] = true;
        ASSERT_EQ_INT(steps[i].sound, fb_example_frame(&ctx, &o, &in));
        ASSERT_EQ_INT(SOUND_NONE, fb_example_frame(&ctx, &o, &in));
    }
    ASSERT_TRUE(o.fullscreen && o.quit && o.test_tones == 1 && o.volume > 0.5f);
    wlx_context_destroy(&ctx);
}

SUITE(feedback) {
    RUN_TEST(feedback_when_a_key_moves_the_ring);
    RUN_TEST(feedback_when_the_ring_moves_by_itself);
    RUN_TEST(feedback_when_tab_has_nowhere_to_go);
    RUN_TEST(feedback_when_something_is_clicked);
    RUN_TEST(feedback_when_a_value_changes);
    RUN_TEST(feedback_of_a_slider);
    RUN_TEST(feedback_of_a_slider_dragged_from_its_value);
    RUN_TEST(feedback_of_a_dropdown);
    RUN_TEST(feedback_of_a_menu);
    RUN_TEST(feedback_of_what_is_no_action);
    RUN_TEST(feedback_before_the_first_frame_and_after_a_begin);
    RUN_TEST(feedback_of_two_actions_in_one_frame);
    RUN_TEST(feedback_of_every_operable_widget);
    RUN_TEST(feedback_random_run);
    RUN_TEST(feedback_changes_nothing);
    RUN_TEST(feedback_example_of_the_docs);
}
