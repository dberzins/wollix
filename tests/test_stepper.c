// test_stepper.c - wlx_stepper and wlx_stepper_int: one value between two arrows,
// an entry of a list or a whole number. What the keys and the mouse do, the two
// ends, wrong values and arguments, the width of the value, and the drawing. A
// random run compares both with a small model.
// Included from test_main.c (single TU build).

#include "fixtures/example_stepper.h"

static const char *const st_names[] = { "one", "two", "three", "a longer one", "five" };

typedef struct {
    WLX_Context ctx;
    WLX_Input_State in;             // the next frame's; edges last one frame
    WLX_Stepper_Opt opt;
    const char *label;
    const char *const *options;     // NULL: a number
    size_t count;
    int value;
    int *at;                        // &value, or NULL
    bool content;                   // in a slot as wide as the widget
    bool take, on;
    WLX_Rect r;                     // the widget
    int returned, changed, other;   // frames: returned true, reported changed, another flag
    int errors;
    WLX_Error_Code code;
    char message[128];
} ST;

static void st_error(const WLX_Error *e, void *user) {
    ST *t = user;
    t->errors++;
    t->code = e->code;
    snprintf(t->message, sizeof t->message, "%s", e->message);
}

static void st_frame(ST *t) {
    rec_reset();
    test_frame_begin_input(&t->ctx, &t->in);
    if (t->content) wlx_layout_begin_s(&t->ctx, WLX_HORZ, WLX_SIZES(WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1)));
    else wlx_layout_begin(&t->ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    t->opt.take_focus = t->take;
    t->opt.out_focused = &t->on;
    bool ret = t->options != NULL || t->count > 0
        ? wlx_stepper_impl(&t->ctx, t->label, t->at, t->options, t->count, t->opt, "st", 1)
        : wlx_stepper_int_impl(&t->ctx, t->label, t->at, t->opt, "st", 2);
    t->r = wlx_last_rect(&t->ctx);
    if (t->content) wlx_label(&t->ctx, "");
    wlx_layout_end(&t->ctx);
    test_frame_end(&t->ctx);
    WLX_Feedback f = wlx_feedback(&t->ctx);
    t->returned += ret;
    t->changed += f.changed;
    t->other += f.focus_moved || f.activated;
    memset(t->in.keys_pressed, 0, sizeof t->in.keys_pressed);
    memset(t->in.keys_repeated, 0, sizeof t->in.keys_repeated);
    t->in.mouse_clicked = false;
    t->in.modifiers = 0;
}

static void st_init(ST *t) {
    memset(t, 0, sizeof *t);
    test_ctx_init(&t->ctx, 400, 40);
    t->ctx.backend = rec_backend();
    wlx_set_error_handler(&t->ctx, st_error, t);
    t->in.preedit_cursor = t->in.preedit_sel_len = -1;
    t->in.mouse_x = t->in.mouse_y = -50;
    t->label = "label";
    t->at = &t->value;
}

static void st_list(ST *t, int value) {
    st_init(t);
    t->options = st_names;
    t->count = 5;
    t->value = value;
    t->opt = wlx_stepper_opt_defaults();
    st_frame(t);
    st_frame(t);
}

static void st_number(ST *t, int lo, int hi, int step, int value) {
    st_init(t);
    t->value = value;
    t->opt = wlx_stepper_int_opt_defaults();
    t->opt.min_value = lo;
    t->opt.max_value = hi;
    t->opt.step = step;
    st_frame(t);
    st_frame(t);
}

static void st_zero(ST *t) { t->returned = t->changed = t->other = t->errors = 0; }

static void st_hold(ST *t) {
    t->take = true;
    st_frame(t);
    st_frame(t);
    ASSERT_TRUE(t->on);
    st_zero(t);
}

static int st_key(ST *t, WLX_Key_Code key) {
    t->in.keys_pressed[key] = true;
    st_frame(t);
    return t->value;
}

static int st_repeat(ST *t, WLX_Key_Code key) {
    t->in.keys_repeated[key] = true;
    st_frame(t);
    return t->value;
}

static int st_click(ST *t, float x, float y) {
    t->in.mouse_x = (int)x;
    t->in.mouse_y = (int)y;
    st_frame(t);
    t->in.mouse_clicked = t->in.mouse_down = true;
    st_frame(t);
    t->in.mouse_down = false;
    st_frame(t);
    return t->value;
}

static void st_done(ST *t) { wlx_context_destroy(&t->ctx); }

// The room of an arrow, and the two arrows' centres in a row with a label.
static float st_arrow_w(const ST *t) { (void)t; return (float)wlx_theme_dark.font_size * WLX_STEPPER_ARROW_EM; }
static float st_less(const ST *t) { return t->r.x + t->r.w / 2 + st_arrow_w(t) / 2; }
static float st_more(const ST *t) { return t->r.x + t->r.w - st_arrow_w(t) / 2; }

// ============================================================================
// Keys and mouse
// ============================================================================

TEST(stepper_keys_of_a_list) {
    ST t;
    st_list(&t, 1);
    ASSERT_EQ_INT(1, st_key(&t, WLX_KEY_RIGHT));    // without the focus nothing
    st_hold(&t);
    ASSERT_EQ_INT(2, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(3, st_repeat(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(2, st_key(&t, WLX_KEY_LEFT));
    ASSERT_EQ_INT(1, st_repeat(&t, WLX_KEY_LEFT));
    ASSERT_EQ_INT(2, st_key(&t, WLX_KEY_ENTER));
    ASSERT_EQ_INT(3, st_key(&t, WLX_KEY_SPACE));
    ASSERT_EQ_INT(0, st_key(&t, WLX_KEY_HOME));
    ASSERT_EQ_INT(4, st_key(&t, WLX_KEY_END));
    ASSERT_EQ_INT(8, t.returned);
    ASSERT_EQ_INT(8, t.changed);                    // one flag for each, and no other
    ASSERT_EQ_INT(0, t.other);
    st_key(&t, WLX_KEY_END);                        // it is there already
    st_key(&t, WLX_KEY_UP);
    st_key(&t, WLX_KEY_DOWN);
    st_repeat(&t, WLX_KEY_DOWN);
    st_key(&t, WLX_KEY_PAGE_UP);
    ASSERT_EQ_INT(4, t.value);
    ASSERT_EQ_INT(8, t.returned);
    ASSERT_EQ_INT(8, t.changed);
    st_done(&t);
}

// Ctrl and Shift change nothing about the arrows, Home and End, as in the slider;
// Enter with Ctrl is the application's.
TEST(stepper_keys_with_a_modifier) {
    static const uint32_t mods[] = { WLX_MOD_SHIFT, WLX_MOD_CTRL };
    for (int m = 0; m < 2; m++) {
        ST t;
        st_number(&t, 0, 100, 10, 50);
        st_hold(&t);
        t.in.modifiers = mods[m];
        ASSERT_EQ_INT(60, st_key(&t, WLX_KEY_RIGHT));
        t.in.modifiers = mods[m];
        ASSERT_EQ_INT(100, st_key(&t, WLX_KEY_END));
        t.in.modifiers = mods[m];
        ASSERT_EQ_INT(0, st_key(&t, WLX_KEY_HOME));
        t.in.modifiers = mods[m];
        ASSERT_EQ_INT(m == 0 ? 10 : 0, st_key(&t, WLX_KEY_ENTER));
        st_done(&t);
    }
}

TEST(stepper_mouse_steps_on_the_arrows_only) {
    ST t;
    st_list(&t, 1);
    ASSERT_EQ_F(400, t.r.w, 0.01f);
    ASSERT_EQ_INT(2, st_click(&t, st_more(&t), 20));
    ASSERT_EQ_INT(3, st_click(&t, st_more(&t), 1));       // the row's whole height
    ASSERT_EQ_INT(4, st_click(&t, st_more(&t), 38));
    ASSERT_EQ_INT(3, st_click(&t, st_less(&t), 1));
    ASSERT_EQ_INT(2, st_click(&t, st_less(&t), 38));
    ASSERT_EQ_INT(5, t.returned);
    ASSERT_EQ_INT(5, t.changed);
    ASSERT_EQ_INT(0, t.other);
    // Each arrow's room, to the pixel: 200 to 200 + a, and the last a.
    float a = st_arrow_w(&t);
    ASSERT_EQ_INT(1, st_click(&t, 200, 20));
    ASSERT_EQ_INT(0, st_click(&t, 199 + a, 20));
    ASSERT_EQ_INT(1, st_click(&t, 400 - a, 20));
    ASSERT_EQ_INT(2, st_click(&t, 399, 20));
    st_zero(&t);
    st_click(&t, 10, 20);                                  // the label, and beside the arrows
    st_click(&t, 198, 20);
    st_click(&t, 201 + a, 20);
    st_click(&t, 398 - a, 20);
    ASSERT_EQ_INT(2, t.value);
    ASSERT_EQ_INT(0, t.returned + t.changed + t.other);
    // Pressed on an arrow and let go beside the row: no click.
    t.in.mouse_x = (int)st_more(&t);
    t.in.mouse_y = 20;
    st_frame(&t);
    t.in.mouse_clicked = t.in.mouse_down = true;
    st_frame(&t);
    t.in.mouse_y = 60;
    t.in.mouse_down = false;
    st_frame(&t);
    ASSERT_EQ_INT(2, t.value);
    st_done(&t);
}

static int st_boxes(void) { return (int)(rec_count(WLX_CMD_RECT) + rec_count(WLX_CMD_RECT_ROUNDED)); }

// One frame of two steppers, 40 px each, and how many of them returned true.
static int st_two_rows(WLX_Context *ctx, int v[2], int x, int y, bool down, bool clicked) {
    int returned = 0;
    rec_reset();
    test_frame_begin(ctx, x, y, down, clicked);
    wlx_layout_begin(ctx, 2, WLX_VERT, .padding = 0, .gap = 0);
    returned += wlx_stepper(ctx, "upper", &v[0], st_names, 5);
    returned += wlx_stepper(ctx, "lower", &v[1], st_names, 5);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return returned;
}

// A click on an arrow is pressed and let go there. Sliding off an arrow, or onto
// one, takes it back, and then the arrow is not marked either. With two rows, so
// that the row drawn last cannot decide for the other.
TEST(stepper_click_is_pressed_and_let_go_on_one_arrow) {
    const int less = 200 + 12, more = 400 - 12, label = 50, value = 300;
    const struct { int from, to, step; } cases[] = {
        { less, less, -1 }, { more, more, 1 }, { less - 6, less + 6, -1 },
        { less, more, 0 }, { more, less, 0 }, { label, more, 0 }, { label, less, 0 },
        { more, value, 0 }, { value, more, 0 }, { label, value, 0 },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) for (int row = 0; row < 2; row++) for (int tap = 0; tap < 2; tap++) {
        if (tap && cases[i].from != cases[i].to) continue;
        WLX_Context ctx;
        test_ctx_init(&ctx, 400, 80);
        ctx.backend = rec_backend();
        int v[2] = { 2, 2 }, y = 20 + 40 * row, returned = 0;
        st_two_rows(&ctx, v, cases[i].from, y, false, false);
        st_two_rows(&ctx, v, cases[i].from, y, false, false);
        const int plain = st_boxes();
        if (tap) {                                          // down and up within a frame
            returned += st_two_rows(&ctx, v, cases[i].to, y, false, true);
        } else {
            returned += st_two_rows(&ctx, v, cases[i].from, y, true, true);
            returned += st_two_rows(&ctx, v, cases[i].to, y, true, false);
            if (cases[i].from == label) ASSERT_EQ_INT(plain, st_boxes());
            if (cases[i].from == value) ASSERT_EQ_INT(plain, st_boxes());
            if (cases[i].step != 0) ASSERT_EQ_INT(plain, st_boxes());       // marked before and now
            ASSERT_EQ_INT(0, returned);
            returned += st_two_rows(&ctx, v, cases[i].to, y, false, false);
        }
        ASSERT_EQ_INT(2 + cases[i].step, v[row]);
        ASSERT_EQ_INT(2, v[1 - row]);
        ASSERT_EQ_INT(cases[i].step != 0, returned);
        wlx_context_destroy(&ctx);
    }
}

// The pointer's place is the mouse's alone: Enter steps forward with it on the
// arrow that goes back.
TEST(stepper_enter_does_not_look_at_the_pointer) {
    ST t;
    st_list(&t, 1);
    st_hold(&t);
    t.in.mouse_x = (int)st_less(&t);
    t.in.mouse_y = 20;
    st_frame(&t);
    ASSERT_EQ_INT(2, st_key(&t, WLX_KEY_ENTER));
    ASSERT_EQ_INT(3, st_key(&t, WLX_KEY_SPACE));
    st_done(&t);
}

TEST(stepper_disabled) {
    ST t;
    st_list(&t, 1);
    t.opt.disabled = true;
    st_click(&t, st_more(&t), 20);
    t.take = true;
    st_frame(&t);
    st_frame(&t);
    ASSERT_FALSE(t.on);
    st_key(&t, WLX_KEY_RIGHT);
    ASSERT_EQ_INT(1, t.value);
    ASSERT_EQ_INT(0, t.returned + t.changed);
    st_done(&t);
}

// ============================================================================
// The ends
// ============================================================================

TEST(stepper_at_the_ends) {
    ST t;
    st_list(&t, 3);                                 // a list goes around
    st_hold(&t);
    ASSERT_EQ_INT(4, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(0, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(4, st_key(&t, WLX_KEY_LEFT));
    ASSERT_EQ_INT(0, st_key(&t, WLX_KEY_ENTER));
    ASSERT_EQ_INT(4, st_click(&t, st_less(&t), 20));
    st_done(&t);

    st_list(&t, 3);                                 // ... but not without the option
    t.opt.wrap_around = false;
    st_hold(&t);
    ASSERT_EQ_INT(4, st_key(&t, WLX_KEY_RIGHT));
    st_zero(&t);
    ASSERT_EQ_INT(4, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(4, st_key(&t, WLX_KEY_ENTER));
    ASSERT_EQ_INT(4, st_click(&t, st_more(&t), 20));
    ASSERT_EQ_INT(0, t.returned + t.changed + t.other);
    st_done(&t);

    st_number(&t, 0, 100, 10, 73);                  // a number stops on the end first
    st_hold(&t);
    ASSERT_EQ_INT(83, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(93, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(100, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(100, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(90, st_key(&t, WLX_KEY_LEFT));
    t.value = 7;
    ASSERT_EQ_INT(0, st_key(&t, WLX_KEY_LEFT));
    ASSERT_EQ_INT(0, st_key(&t, WLX_KEY_LEFT));
    t.opt.wrap_around = true;                       // and goes around from there
    ASSERT_EQ_INT(100, st_key(&t, WLX_KEY_LEFT));
    t.value = 93;
    ASSERT_EQ_INT(100, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(0, st_key(&t, WLX_KEY_RIGHT));
    st_done(&t);
}

// A repeat steps to the end and stops there, without a flag; a new press goes
// around, and so do Enter and a click. A key that went around steps on.
TEST(stepper_held_key_stops_at_the_end) {
    for (int back = 0; back < 2; back++) for (int kind = 0; kind < 3; kind++) {
        ST t;
        if (kind == 2) st_number(&t, 0, 100, 40, 50);
        else st_list(&t, 0);
        if (kind == 0) t.count = 2;                     // the kind that would flicker
        t.opt.wrap_around = true;
        st_hold(&t);
        const WLX_Key_Code key = back ? WLX_KEY_LEFT : WLX_KEY_RIGHT;
        const int last = kind == 0 ? 1 : kind == 1 ? 4 : 100, end = back ? 0 : last, far = last - end;
        t.value = kind == 0 ? far : kind == 1 ? 2 : 50;
        st_key(&t, key);
        for (int i = 0; i < 12; i++) st_repeat(&t, key);
        ASSERT_EQ_INT(end, t.value);
        ASSERT_EQ_INT(kind == 0 ? 1 : 2, t.changed);    // and nothing at the end
        ASSERT_EQ_INT(t.changed, t.returned);

        st_zero(&t);
        ASSERT_EQ_INT(far, st_key(&t, key));            // a new press
        for (int i = 0; i < 12; i++) st_repeat(&t, key);
        ASSERT_EQ_INT(end, t.value);
        ASSERT_EQ_INT(kind == 0 ? 2 : kind == 1 ? 5 : 4, t.changed);
        if (!back) {
            ASSERT_EQ_INT(end, st_repeat(&t, WLX_KEY_ENTER));
            ASSERT_EQ_INT(0, st_key(&t, WLX_KEY_ENTER));
            t.value = end;
        }
        ASSERT_EQ_INT(far, st_click(&t, back ? st_less(&t) : st_more(&t), 20));
        ASSERT_EQ_INT(0, t.other);
        st_done(&t);
    }
}

TEST(stepper_with_the_largest_numbers) {
    ST t;
    st_number(&t, INT_MIN, INT_MAX, INT_MAX, 0);
    st_hold(&t);
    ASSERT_EQ_INT(INT_MAX, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(INT_MAX, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(0, st_key(&t, WLX_KEY_LEFT));
    ASSERT_EQ_INT(-INT_MAX, st_key(&t, WLX_KEY_LEFT));
    ASSERT_EQ_INT(INT_MIN, st_key(&t, WLX_KEY_LEFT));
    ASSERT_EQ_STR("-2147483648", rec_last(WLX_CMD_TEXT)->text);
    ASSERT_EQ_INT(INT_MIN, st_key(&t, WLX_KEY_LEFT));
    t.opt.wrap_around = true;
    ASSERT_EQ_INT(INT_MAX, st_key(&t, WLX_KEY_LEFT));
    ASSERT_EQ_INT(INT_MIN, st_key(&t, WLX_KEY_RIGHT));
    st_done(&t);
}

TEST(stepper_with_one_value) {
    for (int number = 0; number < 2; number++) {
        ST t;
        if (number) st_number(&t, 5, 5, 1, 5);
        else st_list(&t, 0);
        t.count = number ? 0 : 1;
        t.opt.wrap_around = true;
        st_hold(&t);
        int v = t.value;
        st_key(&t, WLX_KEY_RIGHT);
        st_key(&t, WLX_KEY_LEFT);
        st_key(&t, WLX_KEY_ENTER);
        st_click(&t, st_more(&t), 20);
        ASSERT_EQ_INT(v, t.value);
        ASSERT_EQ_INT(0, t.returned + t.changed + t.errors);
        st_done(&t);
    }
}

// ============================================================================
// Wrong values and arguments
// ============================================================================

TEST(stepper_puts_a_value_inside_the_range) {
    static const struct { bool number; int value, want; } cases[] = {
        { false, 9, 4 }, { false, 5, 4 }, { false, -1, 0 }, { false, INT_MIN, 0 }, { false, INT_MAX, 4 },
        { true, 150, 100 }, { true, 9, 10 }, { true, INT_MIN, 10 }, { true, INT_MAX, 100 },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) for (int off = 0; off < 2; off++) {
        ST t;
        if (cases[i].number) st_number(&t, 10, 100, 1, 20);
        else st_list(&t, 2);
        t.opt.disabled = off;
        st_zero(&t);
        t.value = cases[i].value;
        st_frame(&t);
        ASSERT_EQ_INT(cases[i].want, t.value);
        ASSERT_EQ_INT(1, t.returned);               // true, but the user did nothing
        ASSERT_EQ_INT(0, t.changed + t.errors);
        st_frame(&t);
        ASSERT_EQ_INT(1, t.returned);
        st_done(&t);
    }
}

TEST(stepper_without_entries) {
    for (int missing = 0; missing < 2; missing++) {
        ST t;
        st_init(&t);
        t.opt = wlx_stepper_opt_defaults();
        t.options = missing ? NULL : st_names;
        t.count = missing ? 5 : 0;
        t.value = 7;                                // kept for the entries to come
        st_frame(&t);
        ASSERT_EQ_INT(missing, t.errors);
        if (missing) ASSERT_TRUE(t.code == WLX_ERR_BAD_ARGUMENT && strstr(t.message, "options is NULL") != NULL);
        t.take = true;
        st_frame(&t);
        st_frame(&t);
        ASSERT_FALSE(t.on);
        st_key(&t, WLX_KEY_RIGHT);
        st_key(&t, WLX_KEY_HOME);
        st_click(&t, st_more(&t), 20);
        ASSERT_EQ_INT(7, t.value);
        ASSERT_EQ_INT(0, t.returned + t.changed);
        ASSERT_EQ_INT(1, rec_count(WLX_CMD_TEXT));  // the label
        ASSERT_EQ_INT(4, rec_count(WLX_CMD_LINE));
        st_done(&t);
    }
    ST t;                                           // no list and no count: nothing to report
    st_init(&t);
    test_frame_begin_input(&t.ctx, &t.in);
    wlx_layout_begin(&t.ctx, 1, WLX_VERT);
    ASSERT_FALSE(wlx_stepper(&t.ctx, "label", &t.value, NULL, 0));
    wlx_layout_end(&t.ctx);
    test_frame_end(&t.ctx);
    ASSERT_EQ_INT(0, t.errors);
    st_done(&t);
}

TEST(stepper_reports_wrong_arguments) {
    ST t;
    for (int number = 0; number < 2; number++) {    // no value: disabled, and false
        if (number) st_number(&t, 10, 100, 1, 20);
        else st_list(&t, 2);
        t.at = NULL;
        t.take = true;
        st_zero(&t);
        st_frame(&t);
        ASSERT_EQ_INT(1, t.errors);
        ASSERT_TRUE(t.code == WLX_ERR_BAD_ARGUMENT && strstr(t.message, "must not be NULL; drawn disabled") != NULL);
        st_frame(&t);
        ASSERT_FALSE(t.on);
        st_click(&t, st_more(&t), 20);
        ASSERT_EQ_INT(0, t.returned + t.changed);
        st_done(&t);
    }

    st_number(&t, 0, 100, 1, 50);                   // the range the wrong way round
    st_hold(&t);
    t.opt.min_value = 80;
    t.opt.max_value = 20;
    st_zero(&t);
    st_frame(&t);
    ASSERT_EQ_INT(1, t.errors);
    ASSERT_TRUE(strstr(t.message, "min_value is greater than max_value") != NULL);
    ASSERT_EQ_INT(20, t.value);
    ASSERT_EQ_INT(1, t.returned);
    ASSERT_EQ_INT(20, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(20, st_key(&t, WLX_KEY_HOME));
    t.opt.wrap_around = true;
    ASSERT_EQ_INT(20, st_key(&t, WLX_KEY_LEFT));
    ASSERT_EQ_INT(1, t.returned);
    ASSERT_EQ_INT(0, t.changed);
    st_done(&t);

    static const int steps[] = { 0, -1, INT_MIN };
    for (int i = 0; i < 3; i++) {
        st_number(&t, 0, 100, 1, 50);
        st_hold(&t);
        t.opt.step = steps[i];
        ASSERT_EQ_INT(51, st_key(&t, WLX_KEY_RIGHT));
        ASSERT_EQ_INT(1, t.errors);
        ASSERT_TRUE(strstr(t.message, "step is below 1") != NULL);
        ASSERT_EQ_INT(50, st_key(&t, WLX_KEY_LEFT));
        st_done(&t);
    }

    st_list(&t, 2);                                 // a list does not read them
    st_hold(&t);
    t.opt.min_value = 80;
    t.opt.max_value = 20;
    t.opt.step = -3;
    ASSERT_EQ_INT(3, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_INT(0, t.errors);
    st_done(&t);
}

TEST(stepper_with_a_missing_entry) {
    static const char *const holes[] = { "one", NULL, "three" };
    ST t;
    st_list(&t, 0);
    t.options = holes;
    t.count = 3;
    t.content = true;
    st_hold(&t);
    ASSERT_EQ_INT(1, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_STR("label", rec_last(WLX_CMD_TEXT)->text);
    ASSERT_EQ_INT(2, st_key(&t, WLX_KEY_RIGHT));
    ASSERT_EQ_STR("three", rec_last(WLX_CMD_TEXT)->text);
    st_done(&t);
}

// ============================================================================
// The width of the value
// ============================================================================

// Where the arrows stand: the left edge of the first one's room, and the right
// edge of the second's.
static void st_arrows(const ST *t, float *left, float *right) {
    ASSERT_EQ_INT(4, rec_count(WLX_CMD_LINE));
    const Rec_Call *less = rec_nth(WLX_CMD_LINE, 0), *more = rec_nth(WLX_CMD_LINE, 2);
    *left  = (less->x1 + less->x2) / 2 - st_arrow_w(t) / 2;
    *right = (more->x1 + more->x2) / 2 + st_arrow_w(t) / 2;
}

TEST(stepper_width_of_the_value) {
    ST t;
    float left, right;
    st_list(&t, 1);                                 // half of the row
    st_arrows(&t, &left, &right);
    ASSERT_EQ_F(200, left, 0.01f);
    ASSERT_EQ_F(400, right, 0.01f);
    t.opt.value_width = 150;
    st_frame(&t);
    st_arrows(&t, &left, &right);
    ASSERT_EQ_F(250, left, 0.01f);
    ASSERT_EQ_F(400, right, 0.01f);
    ASSERT_EQ_INT(0, st_click(&t, 255, 20));        // the arrow's room goes along
    t.opt.value_width = 900;                        // no wider than the row
    st_frame(&t);
    st_arrows(&t, &left, &right);
    ASSERT_EQ_F(0, left, 0.01f);
    ASSERT_EQ_F(400, right, 0.01f);
    t.opt.value_width = 0;
    t.label = NULL;                                 // all of it
    st_frame(&t);
    st_arrows(&t, &left, &right);
    ASSERT_EQ_F(0, left, 0.01f);
    ASSERT_EQ_F(400, right, 0.01f);
    t.label = "label";                              // inside the padding
    t.opt.content_padding_left = 20;
    t.opt.content_padding_right = 40;
    st_frame(&t);
    st_arrows(&t, &left, &right);
    ASSERT_EQ_F(190, left, 0.01f);
    ASSERT_EQ_F(360, right, 0.01f);
    st_done(&t);
}

TEST(stepper_keeps_its_width_in_a_content_slot) {
    for (int label = 0; label < 2; label++) {
        ST t;
        st_list(&t, 0);
        t.ctx.rect.w = 1200;
        t.content = true;
        t.label = label ? "label" : NULL;
        st_frame(&t);
        st_frame(&t);
        float w = t.r.w, longest;
        wlx_measure_text(&t.ctx, st_names[3], (WLX_Text_Style){ .font_size = wlx_theme_dark.font_size }, &longest, NULL);
        ASSERT_TRUE(w >= (float)(1 + label) * (longest + 2 * st_arrow_w(&t)));
        ASSERT_TRUE(w < (float)(1 + label) * (longest + 2 * st_arrow_w(&t)) + 2);
        for (t.value = 0; t.value < 5; t.value++) {
            st_frame(&t);
            st_frame(&t);
            ASSERT_EQ_F(w, t.r.w, 0.0f);
            ASSERT_EQ_STR(st_names[t.value], rec_last(WLX_CMD_TEXT)->text);
        }
        t.value = 0;
        t.label = label ? "a label that is longer than every entry" : NULL;    // then the label decides
        st_frame(&t);
        st_frame(&t);
        ASSERT_TRUE(label ? t.r.w > w : t.r.w == w);
        t.opt.value_width = 100;
        t.label = NULL;
        st_frame(&t);
        st_frame(&t);
        ASSERT_EQ_F(100, t.r.w, 0.01f);
        st_done(&t);
    }
    static const int ranges[][2] = { { 0, 100 }, { -100, 5 }, { -5, 100 }, { INT_MIN, INT_MAX }, { -1, 1 } };
    for (size_t i = 0; i < sizeof ranges / sizeof ranges[0]; i++) {
        ST t;
        int lo = ranges[i][0], hi = ranges[i][1];
        st_number(&t, lo, hi, 1, lo);
        t.content = true;
        st_frame(&t);
        st_frame(&t);
        float w = t.r.w;
        const int values[] = { lo, hi, 0, -1, lo / 2, hi / 2 };
        for (int k = 0; k < 6; k++) {
            t.value = values[k];
            st_frame(&t);
            st_frame(&t);
            char want[16];
            snprintf(want, sizeof want, "%d", t.value);
            ASSERT_EQ_F(w, t.r.w, 0.0f);
            ASSERT_EQ_STR(want, rec_last(WLX_CMD_TEXT)->text);
        }
        st_done(&t);
    }
}

// Fonts whose digits differ: a narrow 1, so that 100 is wider than the 111 at the
// range's end, and digits wider than the 0, as in Public Sans.
static const float *st_digits;
static void st_uneven_digits(const char *text, size_t len, WLX_Text_Style style, float *w, float *h, void *user) {
    (void)user;
    *w = 0;
    for (size_t i = 0; i < len; i++) *w += text[i] >= '0' && text[i] <= '9' ? st_digits[text[i] - '0'] : 5.0f;
    *h = (float)style.font_size;
}

TEST(stepper_width_counts_every_digit_as_the_widest) {
    static const float fonts[][10] = {
        { 9, 3, 9, 9, 9, 9, 9, 9, 9, 9 }, { 9, 6, 8, 9.4f, 11, 9, 9, 8, 9, 9 }, { 9, 9, 9, 9, 9, 9, 9, 9, 9, 12 },
    };
    static const float widest[] = { 9, 11, 12 };
    for (int f = 0; f < 3; f++) for (int minus = 0; minus < 2; minus++) for (int label = 0; label < 2; label++) {
        ST t;
        st_digits = fonts[f];
        if (minus) st_number(&t, -111, 11, 1, -111);
        else st_number(&t, 1, 111, 1, 111);
        t.ctx.backend.measure_text = st_uneven_digits;
        t.ctx.backend.measure_text_advances = NULL;
        t.content = true;
        t.label = label ? "it" : NULL;
        st_frame(&t);
        st_frame(&t);
        float w = t.r.w;
        ASSERT_EQ_F((float)(1 + label) * (3 * widest[f] + 5.0f * (float)minus + 2 * st_arrow_w(&t)), w, 2.0f);
        for (t.value = t.opt.min_value; t.value <= t.opt.max_value; t.value++) {
            st_frame(&t);
            char want[16];
            snprintf(want, sizeof want, "%d", t.value);
            ASSERT_EQ_F(w, t.r.w, 0.0f);
            ASSERT_EQ_STR(want, rec_last(WLX_CMD_TEXT)->text);
            ASSERT_EQ_INT(0, rec_count(WLX_CMD_SCISSOR_BEGIN));
        }
        st_done(&t);
    }
}

// ============================================================================
// The drawing
// ============================================================================

// The two arrows' alphas; each arrow is two lines of one colour.
static void st_alphas(int *less, int *more) {
    ASSERT_EQ_INT(4, rec_count(WLX_CMD_LINE));
    *less = rec_nth(WLX_CMD_LINE, 0)->color.a;
    *more = rec_nth(WLX_CMD_LINE, 2)->color.a;
    ASSERT_EQ_INT(*less, rec_nth(WLX_CMD_LINE, 1)->color.a);
    ASSERT_EQ_INT(*more, rec_nth(WLX_CMD_LINE, 3)->color.a);
}

TEST(stepper_dims_the_arrow_that_can_do_nothing) {
    static const struct { int value; bool around, less, more; } cases[] = {
        { 0, false, false, true }, { 50, false, true, true }, { 100, false, true, false },
        { 0, true, true, true }, { 100, true, true, true },
    };
    const int full = wlx_theme_dark.foreground.a;
    int less, more;
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        ST t;
        st_number(&t, 0, 100, 10, cases[i].value);
        t.opt.wrap_around = cases[i].around;
        st_frame(&t);
        st_alphas(&less, &more);
        ASSERT_EQ_INT(cases[i].less, less == full);
        ASSERT_EQ_INT(cases[i].more, more == full);
        ASSERT_TRUE(less > full / 5 && more > full / 5);
        st_done(&t);
    }
    ST t;
    st_number(&t, 5, 5, 1, 5);                      // one value: neither can
    t.opt.wrap_around = true;
    st_frame(&t);
    st_alphas(&less, &more);
    ASSERT_TRUE(less < full / 2 && more < full / 2);
    st_done(&t);
}

TEST(stepper_marks_the_arrow_under_the_pointer) {
    ST t;
    st_number(&t, 0, 100, 10, 50);
    size_t rects = rec_count(WLX_CMD_RECT) + rec_count(WLX_CMD_RECT_ROUNDED);
    const float a = st_arrow_w(&t);
    const struct { float x; bool less, more; } at[] = {
        { 100, false, false }, { 200 + a / 2, true, false }, { 300, false, false }, { 400 - a / 2, false, true },
    };
    for (int k = 0; k < 4; k++) for (int state = 0; state < 4; state++) {
        t.opt.disabled = state == 3;
        t.value = state == 1 ? 0 : state == 2 ? 100 : 50;
        t.in.mouse_x = (int)at[k].x;
        t.in.mouse_y = 20;
        st_frame(&t);
        st_frame(&t);
        bool marked = (at[k].less && state != 1 && state != 3) || (at[k].more && state != 2 && state != 3);
        ASSERT_EQ_INT((int)(rects + marked), (int)(rec_count(WLX_CMD_RECT) + rec_count(WLX_CMD_RECT_ROUNDED)));
        if (marked) {
            WLX_Rect m = rec_last(WLX_CMD_RECT)->rect;
            ASSERT_TRUE(m.x <= at[k].x && at[k].x < m.x + m.w && m.y >= 0 && m.y + m.h <= 40);
        }
    }
    st_done(&t);
}

// The arrows are level with the value also where the padding is not even, and take
// clicks over the row's whole height all the same.
TEST(stepper_arrows_are_level_with_the_value) {
    static const float pads[][2] = { { 0, 0 }, { 8, 8 }, { 12, 0 }, { 0, 12 }, { 20, 0 } };
    for (size_t i = 0; i < sizeof pads / sizeof pads[0]; i++) {
        ST t;
        st_list(&t, 1);
        t.opt.content_padding_top = pads[i][0];
        t.opt.content_padding_bottom = pads[i][1];
        st_frame(&t);
        const float middle = (pads[i][0] + 40 - pads[i][1]) / 2;
        for (size_t k = 0; k < 4; k += 2) {
            ASSERT_EQ_INT(4, rec_count(WLX_CMD_LINE));
            ASSERT_EQ_F(middle, rec_nth(WLX_CMD_LINE, k)->y2, 0.01f);   // the tip
        }
        const float text = rec_last(WLX_CMD_TEXT)->rect.y + (float)wlx_theme_dark.font_size / 2;
        ASSERT_EQ_F(middle, text, 1.0f);
        ASSERT_EQ_INT(2, st_click(&t, st_more(&t), 1));
        ASSERT_EQ_INT(1, st_click(&t, st_less(&t), 38));
        st_done(&t);
    }
}

TEST(stepper_draws_a_disabled_row_fainter) {
    ST t;
    st_list(&t, 1);
    int on = rec_nth(WLX_CMD_LINE, 0)->color.a, text = rec_last(WLX_CMD_TEXT)->color.a;
    t.opt.disabled = true;
    st_frame(&t);
    ASSERT_TRUE(rec_nth(WLX_CMD_LINE, 0)->color.a < on);
    ASSERT_TRUE(rec_last(WLX_CMD_TEXT)->color.a < text);
    t.opt.disabled = false;                         // no entries: the same
    t.count = 0;
    st_frame(&t);
    ASSERT_TRUE(rec_last(WLX_CMD_TEXT)->color.a < text);
    st_done(&t);
}

// ============================================================================
// Among other widgets
// ============================================================================

static int st_values[8];
static bool st_has[8];
static bool st_menu_open, st_sub_open;

static void st_column(FS *t) {
    wlx_layout_begin(&t->ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    wlx_scroll_panel_begin(&t->ctx, 240, .arrow_nav = true);
    wlx_layout_begin_auto(&t->ctx, WLX_VERT, 30);
    for (int i = 0; i < 8; i++) {
        wlx_push_id(&t->ctx, (size_t)i);
        wlx_stepper_int(&t->ctx, "n", &st_values[i], .out_focused = &st_has[i]);
        wlx_pop_id(&t->ctx);
        fs_say(t, i, st_has[i]);
    }
    wlx_layout_end(&t->ctx);
    wlx_scroll_panel_end(&t->ctx);
    wlx_layout_end(&t->ctx);
}

// Up and Down go through a column of them, which scrolls along; Left and Right
// stay with the one that has the focus, at its ends too.
TEST(stepper_in_an_arrow_group) {
    FS t;
    memset(st_values, 0, sizeof st_values);
    fs_init(&t, st_column, 300, 100);
    ASSERT_EQ_INT(0, fs_key(&t, WLX_KEY_DOWN));
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ_INT(i, t.ring);
        ASSERT_TRUE(fs_whole(&t));
        ASSERT_EQ_INT(i, fs_key(&t, WLX_KEY_LEFT));
        ASSERT_EQ_INT(0, st_values[i]);
        ASSERT_EQ_INT(i, fs_key(&t, WLX_KEY_RIGHT));
        ASSERT_EQ_INT(i, fs_repeat(&t, WLX_KEY_RIGHT));
        ASSERT_EQ_INT(2, st_values[i]);
        ASSERT_EQ_INT((i + 1) % 8, fs_key(&t, WLX_KEY_DOWN));
    }
    ASSERT_EQ_INT(7, fs_key(&t, WLX_KEY_UP));
    // A click beside the arrows changes nothing, and the keys go on from there.
    int before[8];
    memcpy(before, st_values, sizeof before);
    fs_click(&t, 20, 50);
    ASSERT_TRUE(memcmp(before, st_values, sizeof before) == 0);
    int at = fs_key(&t, WLX_KEY_DOWN);
    ASSERT_TRUE(at > 0 && at < 7);
    ASSERT_EQ_INT(at + 1, fs_key(&t, WLX_KEY_DOWN));
    fs_done(&t);
}

static void st_menu(FS *t) {
    if (wlx_menu_begin(&t->ctx, &st_menu_open, 0, 0, .width = 200)) {
        wlx_menu_item(&t->ctx, "more", .keep_open = true, .out_focused = &st_has[0]);
        fs_say(t, 0, st_has[0]);
        if (wlx_submenu_begin(&t->ctx, &st_sub_open)) {
            wlx_stepper_int(&t->ctx, "n", &st_values[0], .out_focused = &st_has[1]);
            fs_say(t, 1, st_has[1]);
            wlx_menu_end(&t->ctx);
        }
        wlx_menu_end(&t->ctx);
    }
}

// In a submenu Left is the stepper's, at its end too, and does not close it.
TEST(stepper_in_a_menu) {
    FS t;
    memset(st_values, 0, sizeof st_values);
    st_menu_open = true;
    st_sub_open = false;
    fs_init(&t, st_menu, 500, 200);
    ASSERT_EQ_INT(0, fs_key(&t, WLX_KEY_DOWN));
    fs_key(&t, WLX_KEY_RIGHT);
    fs_frame(&t);
    ASSERT_TRUE(st_sub_open);
    ASSERT_EQ_INT(1, t.ring);
    fs_key(&t, WLX_KEY_RIGHT);
    ASSERT_EQ_INT(1, st_values[0]);
    fs_key(&t, WLX_KEY_LEFT);
    fs_key(&t, WLX_KEY_LEFT);
    ASSERT_EQ_INT(0, st_values[0]);
    fs_frame(&t);
    ASSERT_TRUE(st_sub_open && st_menu_open);
    ASSERT_EQ_INT(1, t.ring);
    fs_done(&t);
}

// ============================================================================
// Random runs
// ============================================================================

// Random keys, pressed and repeated, and clicks, and now and then a value or a range of the
// application's. The model is the rules: what a step, Home and End do.
TEST(stepper_random_run) {
    static const WLX_Key_Code keys[] = {
        WLX_KEY_LEFT, WLX_KEY_RIGHT, WLX_KEY_HOME, WLX_KEY_END, WLX_KEY_ENTER, WLX_KEY_SPACE, WLX_KEY_UP, WLX_KEY_DOWN,
    };
    static const int extremes[] = { INT_MIN, INT_MIN + 1, -1, 0, 1, INT_MAX - 1, INT_MAX };
    int changes = 0, corrections = 0, clicks = 0, stopped = 0;
    for (uint32_t seed = 1; seed <= 16; seed++) {
        ST t;
        uint32_t s = seed * 15485863u;
        bool number = seed % 2 == 0, around = seed % 4 < 2;
        if (number) st_number(&t, 0, 100, 10, 50);
        else st_list(&t, 0);
        t.opt.wrap_around = around;
        st_hold(&t);
        for (int f = 0; f < 3000; f++) {
            if (frq_rand(&s) % 40 == 0) t.value = frq_rand(&s) % 3 ? (int)(frq_rand(&s) % 300) - 100 : extremes[frq_rand(&s) % 7];
            if (number && frq_rand(&s) % 100 == 0) {
                int a = frq_rand(&s) % 3 ? (int)(frq_rand(&s) % 200) - 100 : extremes[frq_rand(&s) % 7];
                int b = frq_rand(&s) % 3 ? (int)(frq_rand(&s) % 200) - 100 : extremes[frq_rand(&s) % 7];
                t.opt.min_value = a < b ? a : b;
                t.opt.max_value = a < b ? b : a;
                t.opt.step = frq_rand(&s) % 5 == 0 ? INT_MAX : 1 + (int)(frq_rand(&s) % 40);
            }
            if (!number && frq_rand(&s) % 100 == 0) t.count = 1 + frq_rand(&s) % 5;

            long long lo = number ? t.opt.min_value : 0, hi = number ? t.opt.max_value : (long long)t.count - 1;
            long long by = number ? t.opt.step : 1, start = t.value;
            long long v = start < lo ? lo : start > hi ? hi : start;
            bool corrected = v != start;
            bool press = true;
            int dir = 0, end = 0, was_returned = t.returned, was_changed = t.changed;
            if (frq_rand(&s) % 6 == 0) {            // a click, over three frames; the value waits
                float x = frq_rand(&s) % 3 == 0 ? st_less(&t) : frq_rand(&s) % 2 ? st_more(&t) : (float)(frq_rand(&s) % 195);
                dir = x == st_less(&t) ? -1 : x == st_more(&t) ? 1 : 0;
                st_click(&t, x, (float)(frq_rand(&s) % 40));
                clicks++;
                t.take = false;                     // the press dropped the ring: ask again
                st_frame(&t);
                t.take = true;
                st_frame(&t);
                st_frame(&t);
            } else {
                WLX_Key_Code key = keys[frq_rand(&s) % 8];
                dir = key == WLX_KEY_LEFT ? -1 : key == WLX_KEY_RIGHT || key == WLX_KEY_ENTER || key == WLX_KEY_SPACE ? 1 : 0;
                end = key == WLX_KEY_HOME ? -1 : key == WLX_KEY_END ? 1 : 0;
                press = frq_rand(&s) % 3 != 0;
                if (press) st_key(&t, key);
                else st_repeat(&t, key);
                if (!press && (key == WLX_KEY_ENTER || key == WLX_KEY_SPACE)) dir = 0;
                stopped += !press && around && lo < hi && ((dir > 0 && v == hi) || (dir < 0 && v == lo));
            }
            long long want = v;
            if (end != 0) want = end < 0 ? lo : hi;
            else if (dir != 0) {
                want = v + dir * by;
                if (want > hi) want = around && press && v == hi ? lo : hi;
                if (want < lo) want = around && press && v == lo ? hi : lo;
            }
            ASSERT_TRUE(t.on);
            ASSERT_EQ_INT((int)want, t.value);
            ASSERT_EQ_INT(want != v, t.changed - was_changed);
            ASSERT_EQ_INT(want != v || corrected, t.returned > was_returned);
            changes += want != v;
            corrections += corrected;
        }
        ASSERT_EQ_INT(0, t.other + t.errors);
        st_done(&t);
    }
    ASSERT_TRUE(changes > 10000);
    ASSERT_TRUE(corrections > 300);
    ASSERT_TRUE(clicks > 5000);
    ASSERT_TRUE(stopped > 300);
}

// ============================================================================
// The macros and the example of the documentation
// ============================================================================

TEST(stepper_macros_and_their_defaults) {
    WLX_Stepper_Opt list = wlx_stepper_opt_defaults(), number = wlx_stepper_int_opt_defaults();
    ASSERT_TRUE(list.wrap_around && !number.wrap_around);
    ASSERT_TRUE(number.min_value == 0 && number.max_value == 100 && number.step == 1);
    list.wrap_around = false;                       // the only difference
    ASSERT_TRUE(list.min_value == 0 && list.max_value == 100 && list.step == 1 && list.value_width == number.value_width);

    const char *plain[] = { "a", "b" };             // both kinds of array, without a cast
    static const char *const fixed[] = { "a", "b" };
    int a = 5, b = 5, n = 500;
    WLX_Context ctx;
    test_ctx_init(&ctx, 200, 90);
    test_frame_begin(&ctx, -50, -50, false, false);
    wlx_layout_begin(&ctx, 3, WLX_VERT);
    ASSERT_TRUE(wlx_stepper(&ctx, "plain", &a, plain, 2));
    ASSERT_TRUE(wlx_stepper(&ctx, "fixed", &b, fixed, 2, .wrap_around = false));
    ASSERT_TRUE(wlx_stepper_int(&ctx, NULL, &n, .max_value = 200));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    ASSERT_TRUE(a == 1 && b == 1 && n == 200);
    wlx_context_destroy(&ctx);
}

TEST(stepper_example_of_the_docs) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 300, 80);
    Settings s = { .volume = 70, .scale = 3 };
    static const struct { WLX_Key_Code key; int volume, scale; } steps[] = {
        { WLX_KEY_DOWN, 70, 3 }, { WLX_KEY_RIGHT, 80, 3 }, { WLX_KEY_END, 100, 3 }, { WLX_KEY_RIGHT, 100, 3 },
        { WLX_KEY_DOWN, 100, 3 }, { WLX_KEY_RIGHT, 100, 0 }, { WLX_KEY_LEFT, 100, 3 },
    };
    WLX_Input_State in = { .preedit_cursor = -1, .preedit_sel_len = -1, .mouse_x = -50, .mouse_y = -50 };
    test_frame_begin_input(&ctx, &in);
    ASSERT_FALSE(settings_page(&ctx, &s));
    test_frame_end(&ctx);
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; i++) {
        Settings before = s;
        in.keys_pressed[steps[i].key] = true;
        test_frame_begin_input(&ctx, &in);
        bool changed = settings_page(&ctx, &s);
        test_frame_end(&ctx);
        in.keys_pressed[steps[i].key] = false;
        ASSERT_EQ_INT(steps[i].volume, s.volume);
        ASSERT_EQ_INT(steps[i].scale, s.scale);
        ASSERT_EQ_INT(before.volume != s.volume || before.scale != s.scale, changed);
    }
    wlx_context_destroy(&ctx);
}

SUITE(stepper) {
    RUN_TEST(stepper_keys_of_a_list);
    RUN_TEST(stepper_keys_with_a_modifier);
    RUN_TEST(stepper_mouse_steps_on_the_arrows_only);
    RUN_TEST(stepper_click_is_pressed_and_let_go_on_one_arrow);
    RUN_TEST(stepper_enter_does_not_look_at_the_pointer);
    RUN_TEST(stepper_disabled);
    RUN_TEST(stepper_at_the_ends);
    RUN_TEST(stepper_held_key_stops_at_the_end);
    RUN_TEST(stepper_with_the_largest_numbers);
    RUN_TEST(stepper_with_one_value);
    RUN_TEST(stepper_puts_a_value_inside_the_range);
    RUN_TEST(stepper_without_entries);
    RUN_TEST(stepper_reports_wrong_arguments);
    RUN_TEST(stepper_with_a_missing_entry);
    RUN_TEST(stepper_width_of_the_value);
    RUN_TEST(stepper_keeps_its_width_in_a_content_slot);
    RUN_TEST(stepper_width_counts_every_digit_as_the_widest);
    RUN_TEST(stepper_dims_the_arrow_that_can_do_nothing);
    RUN_TEST(stepper_marks_the_arrow_under_the_pointer);
    RUN_TEST(stepper_arrows_are_level_with_the_value);
    RUN_TEST(stepper_draws_a_disabled_row_fainter);
    RUN_TEST(stepper_in_an_arrow_group);
    RUN_TEST(stepper_in_a_menu);
    RUN_TEST(stepper_random_run);
    RUN_TEST(stepper_macros_and_their_defaults);
    RUN_TEST(stepper_example_of_the_docs);
}
