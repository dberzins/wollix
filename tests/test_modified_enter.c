// test_modified_enter.c - Enter and Space pressed with Ctrl, Alt or Super are
// the application's: nothing is activated, by the ring or by hover, a
// single-line field keeps the focus, and a textarea or an editor gets no line
// break, from the press or from its auto-repeat. Shift changes nothing.

enum {
    ME_BUTTON, ME_CHECKBOX, ME_TOGGLE, ME_RADIO, ME_DROPDOWN, ME_MENU_BUTTON,
    ME_MENU_ITEM, ME_CUSTOM, ME_WIDGETS
};

static const uint32_t me_plain[] = { 0, WLX_MOD_SHIFT };
static const uint32_t me_chords[] = {
    WLX_MOD_CTRL, WLX_MOD_ALT, WLX_MOD_SUPER,
    WLX_MOD_CTRL | WLX_MOD_ALT, WLX_MOD_CTRL | WLX_MOD_SHIFT,
};
#define ME_COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

typedef struct {
    WLX_Context ctx;
    int  widget;
    bool ring;          // the widget holds the ring; else the pointer rests on it
    bool on, open;
    int  radio, selected;
    bool app_saw;       // the application read the press, with its modifiers
} ME_App;

static bool me_dropdown_open;   // the dropdown drew its second option

static void me_draw_text(const char *text, size_t len, float x, float y,
                         WLX_Text_Style style, void *user) {
    (void)x; (void)y; (void)style; (void)user;
    if (len == 6 && memcmp(text, "second", 6) == 0) me_dropdown_open = true;
}

static bool me_widget(ME_App *a) {
    static const char *items[] = { "first", "second" };
    WLX_Context *ctx = &a->ctx;
    switch (a->widget) {
    case ME_BUTTON:   return wlx_button(ctx, "b", .take_focus = a->ring);
    case ME_CHECKBOX: return wlx_checkbox(ctx, "c", &a->on, .take_focus = a->ring);
    case ME_TOGGLE:   return wlx_toggle(ctx, "t", &a->on, .take_focus = a->ring);
    case ME_RADIO:    return wlx_radio(ctx, "r", &a->radio, 1, .take_focus = a->ring);
    case ME_DROPDOWN:
        me_dropdown_open = false;
        wlx_dropdown(ctx, "d", &a->selected, items, 2, .take_focus = a->ring);
        return false;   // read from what it draws
    case ME_MENU_BUTTON: {
        bool was = a->open;
        if (wlx_menu_button_begin(ctx, "m", &a->open, .take_focus = a->ring)) {
            wlx_menu_item(ctx, "i");
            wlx_menu_end(ctx);
        }
        return a->open != was;
    }
    case ME_CUSTOM: {
        uint32_t flags = WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD;
        if (a->ring) flags |= WLX_INTERACT_TAKE_FOCUS;
        return wlx_get_interaction(ctx, wlx_slot_rect(ctx), flags).clicked;
    }
    }
    return false;
}

static bool me_frame(ME_App *a, WLX_Key_Code key, uint32_t mods) {
    WLX_Context *ctx = &a->ctx;
    WLX_Input_State in = { .mouse_x = -50, .mouse_y = -50, .modifiers = mods };
    if (!a->ring) in.mouse_x = in.mouse_y = 20;
    if (key != WLX_KEY_NONE) in.keys_down[key] = in.keys_pressed[key] = true;
    test_frame_begin_input(ctx, &in);
    if (key != WLX_KEY_NONE) a->app_saw = wlx_is_key_pressed(ctx, key) && wlx_mod_down(ctx, mods);
    bool acted = false;
    wlx_layout_begin(ctx, 1, WLX_VERT);
    if (a->widget == ME_MENU_ITEM) wlx_label(ctx, "under the menu");
    else acted = me_widget(a);
    wlx_layout_end(ctx);
    if (a->widget == ME_MENU_ITEM && wlx_menu_begin(ctx, &a->open, 10, 10)) {
        acted = wlx_menu_item(ctx, "item", .take_focus = a->ring);
        wlx_menu_end(ctx);
    }
    test_frame_end(ctx);
    return acted;
}

// True when one press of `key` with `mods` activates the widget.
static bool me_press_acts(int widget, bool ring, WLX_Key_Code key, uint32_t mods, bool *app_saw) {
    ME_App a = { .widget = widget, .ring = ring, .open = widget == ME_MENU_ITEM };
    test_ctx_init(&a.ctx, 200, 120);
    a.ctx.backend.draw_text = me_draw_text;
    for (int i = 0; i < 4; i++) me_frame(&a, WLX_KEY_NONE, 0);
    bool acted = me_frame(&a, key, mods);
    acted |= me_frame(&a, WLX_KEY_NONE, 0);
    if (widget == ME_DROPDOWN) acted = me_dropdown_open;
    *app_saw = a.app_saw;
    wlx_context_destroy(&a.ctx);
    return acted;
}

static void me_check_activation(const uint32_t *mods, int count, bool expect) {
    static const WLX_Key_Code keys[] = { WLX_KEY_ENTER, WLX_KEY_SPACE };
    for (int w = 0; w < ME_WIDGETS; w++) {
        for (int ring = 0; ring < 2; ring++) {
            for (int k = 0; k < 2; k++) {
                for (int m = 0; m < count; m++) {
                    bool app_saw = false;
                    bool acted = me_press_acts(w, ring != 0, keys[k], mods[m], &app_saw);
                    if (acted != expect) {
                        fprintf(stderr, "  widget %d, ring %d, key %d, modifiers %u\n",
                                w, ring, k, (unsigned)mods[m]);
                    }
                    ASSERT_EQ_INT(expect, acted);
                    ASSERT_TRUE(app_saw);
                }
            }
        }
    }
}

TEST(enter_and_space_activate_alone_and_with_shift) {
    me_check_activation(me_plain, ME_COUNT(me_plain), true);
}

TEST(enter_and_space_with_a_modifier_activate_nothing) {
    me_check_activation(me_chords, ME_COUNT(me_chords), false);
}

// ============================================================================
// Text widgets
// ============================================================================

enum { ME_FIELD, ME_TEXTAREA, ME_EDITOR };

typedef struct {
    WLX_Context ctx;
    int    widget;
    char   text[64];
    size_t len;
    bool   focused;
    int    clicks;      // of the button the pointer rests on
} ME_Text;

// A text widget with the typing focus, above a button under the pointer.
// Returns what the text widget returned: the text changed.
static bool me_text_frame(ME_Text *t, bool press, bool repeat, uint32_t mods) {
    WLX_Context *ctx = &t->ctx;
    WLX_Input_State in = { .mouse_x = 100, .mouse_y = 180, .modifiers = mods };
    in.keys_pressed[WLX_KEY_ENTER] = press;
    in.keys_repeated[WLX_KEY_ENTER] = repeat;
    in.keys_down[WLX_KEY_ENTER] = press || repeat;
    test_frame_begin_input(ctx, &in);
    bool changed = false;
    wlx_layout_begin(ctx, 2, WLX_VERT);
    if (t->widget == ME_EDITOR) {
        changed = wlx_editor(ctx, NULL, t->text, sizeof(t->text), &t->len,
            .take_focus = true, .out_focused = &t->focused);
    } else {
        changed = wlx_inputbox(ctx, NULL, t->text, sizeof(t->text),
            .multiline = t->widget == ME_TEXTAREA,
            .take_focus = true, .out_focused = &t->focused);
    }
    if (wlx_button(ctx, "b")) t->clicks++;
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return changed;
}

static void me_text_open(ME_Text *t, int widget) {
    memset(t, 0, sizeof(*t));
    t->widget = widget;
    memcpy(t->text, "ab", 3);
    t->len = 2;
    test_ctx_init(&t->ctx, 200, 200);
    for (int i = 0; i < 4; i++) me_text_frame(t, false, false, 0);
}

static int me_breaks(const ME_Text *t) {
    int n = 0;
    for (const char *p = t->text; *p != '\0'; p++) n += *p == '\n';
    return n;
}

TEST(enter_with_a_modifier_keeps_a_field_focused) {
    for (int m = 0; m < ME_COUNT(me_chords); m++) {
        ME_Text t;
        me_text_open(&t, ME_FIELD);
        ASSERT_TRUE(t.focused);
        me_text_frame(&t, true, false, me_chords[m]);
        me_text_frame(&t, false, false, 0);
        ASSERT_TRUE(t.focused);
        ASSERT_EQ_STR(t.text, "ab");
        ASSERT_EQ_INT(0, t.clicks);
        wlx_context_destroy(&t.ctx);
    }
    for (int m = 0; m < ME_COUNT(me_plain); m++) {
        ME_Text t;
        me_text_open(&t, ME_FIELD);
        me_text_frame(&t, true, false, me_plain[m]);
        ASSERT_FALSE(t.focused);
        ASSERT_EQ_INT(0, t.clicks);
        wlx_context_destroy(&t.ctx);
    }
}

TEST(enter_with_a_modifier_inserts_no_line_break) {
    for (int w = ME_TEXTAREA; w <= ME_EDITOR; w++) {
        for (int m = 0; m < ME_COUNT(me_chords); m++) {
            ME_Text t;
            me_text_open(&t, w);
            ASSERT_TRUE(t.focused);
            ASSERT_FALSE(me_text_frame(&t, true, false, me_chords[m]));
            ASSERT_EQ_STR(t.text, "ab");
            ASSERT_TRUE(t.focused);
            ASSERT_EQ_INT(0, t.clicks);
            wlx_context_destroy(&t.ctx);
        }
        for (int m = 0; m < ME_COUNT(me_plain); m++) {
            ME_Text t;
            me_text_open(&t, w);
            ASSERT_TRUE(me_text_frame(&t, true, false, me_plain[m]));
            ASSERT_EQ_INT(1, me_breaks(&t));
            ASSERT_EQ_INT(0, t.clicks);
            wlx_context_destroy(&t.ctx);
        }
    }
}

// The repeat ticks carry the modifiers held at the tick, and people let go of
// Ctrl before Enter: what counts is how the key was pressed.
TEST(held_enter_repeats_as_it_was_pressed) {
    for (int w = ME_TEXTAREA; w <= ME_EDITOR; w++) {
        ME_Text t;
        me_text_open(&t, w);
        me_text_frame(&t, true, false, WLX_MOD_CTRL);
        me_text_frame(&t, false, true, WLX_MOD_CTRL);
        me_text_frame(&t, false, false, 0);             // Ctrl up, no tick
        me_text_frame(&t, false, true, 0);
        me_text_frame(&t, false, true, 0);
        ASSERT_EQ_STR(t.text, "ab");

        me_text_frame(&t, false, false, 0);
        me_text_frame(&t, true, false, 0);              // a plain Enter, held
        me_text_frame(&t, false, true, 0);
        me_text_frame(&t, false, true, WLX_MOD_CTRL);   // Ctrl pressed later
        ASSERT_EQ_INT(3, me_breaks(&t));
        ASSERT_TRUE(t.focused);
        wlx_context_destroy(&t.ctx);
    }
}

SUITE(modified_enter) {
    RUN_TEST(enter_and_space_activate_alone_and_with_shift);
    RUN_TEST(enter_and_space_with_a_modifier_activate_nothing);
    RUN_TEST(enter_with_a_modifier_keeps_a_field_focused);
    RUN_TEST(enter_with_a_modifier_inserts_no_line_break);
    RUN_TEST(held_enter_repeats_as_it_was_pressed);
}
