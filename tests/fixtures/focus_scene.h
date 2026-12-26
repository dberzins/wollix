// focus_scene.h - a page of numbered widgets and the question "who has the
// focus ring now, and does it show whole?". Shared by the tests of scroll
// panels that follow the focus, the arrow keys and the popups.

#ifndef FOCUS_SCENE_H_
#define FOCUS_SCENE_H_

typedef struct FS {
    WLX_Context ctx;
    WLX_Input_State in;           // the next frame's; keys, the press and the wheel last one frame
    void (*body)(struct FS *t);
    int  ring;                    // the widget that reports the ring; -1 none, -2 more than one
    int  ask;                     // the widget with .take_focus in the next frame, -1 none
    int  clicked, clicks;         // the widget clicked last, and how often any was
    int  off;                     // a disabled widget, -1 none
    bool left_over;               // an arrow was still there for the application
    int  a, b;                    // the scene's own settings
    bool on, on2;
    float value;
    int  sel;
} FS;

static void fs_say(FS *t, int n, bool has) {
    if (has) t->ring = t->ring == -1 ? n : -2;
}

// Button n, h high.
static bool fs_button(FS *t, int n, float h) {
    bool has = false;
    wlx_push_id(&t->ctx, (size_t)(n + 1));
    bool hit = wlx_button(&t->ctx, "b", .height = h, .out_focused = &has,
                          .take_focus = t->ask == n, .disabled = t->off == n);
    wlx_pop_id(&t->ctx);
    fs_say(t, n, has);
    if (hit) { t->clicked = n; t->clicks++; }
    return hit;
}

// Rows first .. first + n - 1, 30 high, in a column of their own.
static void fs_rows(FS *t, int first, int n) {
    wlx_layout_begin_auto(&t->ctx, WLX_VERT, 30);
    for (int i = 0; i < n; i++) fs_button(t, first + i, 30);
    wlx_layout_end(&t->ctx);
}

static void fs_frame(FS *t) {
    t->ring = -1;
    test_frame_begin_input(&t->ctx, &t->in);
    t->body(t);
    t->left_over = wlx_is_key_actuated(&t->ctx, WLX_KEY_UP) || wlx_is_key_actuated(&t->ctx, WLX_KEY_DOWN)
        || wlx_is_key_actuated(&t->ctx, WLX_KEY_LEFT) || wlx_is_key_actuated(&t->ctx, WLX_KEY_RIGHT);
    test_frame_end(&t->ctx);
    t->ask = -1;
    memset(t->in.keys_pressed, 0, sizeof t->in.keys_pressed);
    memset(t->in.keys_repeated, 0, sizeof t->in.keys_repeated);
    t->in.mouse_clicked = false;
    t->in.wheel_delta = 0.0f;
}

static void fs_init(FS *t, void (*body)(FS *), float w, float h) {
    memset(t, 0, sizeof *t);
    test_ctx_init(&t->ctx, w, h);
    t->in.mouse_x = t->in.mouse_y = -50;
    t->in.preedit_cursor = t->in.preedit_sel_len = -1;
    t->body = body;
    t->ask = t->off = t->clicked = t->sel = -1;
    fs_frame(t);
    fs_frame(t);
}

static void fs_done(FS *t) { wlx_context_destroy(&t->ctx); }

// One frame with a key; returns who has the ring in it.
static int fs_key(FS *t, WLX_Key_Code key) {
    t->in.keys_pressed[key] = true;
    fs_frame(t);
    return t->ring;
}
static int fs_mod_key(FS *t, WLX_Key_Code key, uint32_t mods) {
    t->in.modifiers = mods;
    int at = fs_key(t, key);
    t->in.modifiers = 0;
    return at;
}
static int fs_repeat(FS *t, WLX_Key_Code key) {
    t->in.keys_repeated[key] = true;
    fs_frame(t);
    return t->ring;
}
static int fs_shift_tab(FS *t) { return fs_mod_key(t, WLX_KEY_TAB, WLX_MOD_SHIFT); }

// A click: the press, the release, and one quiet frame with the pointer gone.
static void fs_click(FS *t, int x, int y) {
    t->in.mouse_x = x; t->in.mouse_y = y;
    t->in.mouse_down = t->in.mouse_clicked = true;
    fs_frame(t);
    t->in.mouse_down = false;
    fs_frame(t);
    t->in.mouse_x = t->in.mouse_y = -50;
    fs_frame(t);
}

// The record of the widget with the ring, or with the typing focus.
static const WLX_Interaction_Candidate *fs_holder(FS *t) {
    WLX_Id id = t->ctx.interaction.focus_id != 0 ? t->ctx.interaction.focus_id : t->ctx.interaction.active_id;
    return wlx_candidate_find(&t->ctx.cands[t->ctx.cand_frame & 1], id);
}
// Whether that widget shows whole, as this frame drew it.
static bool fs_whole(FS *t) {
    const WLX_Interaction_Candidate *c = fs_holder(t);
    return c != NULL && fabsf(c->rect.h - c->full.h) < 0.01f && fabsf(c->rect.w - c->full.w) < 0.01f;
}
// How much of it shows, in height.
static float fs_shows(FS *t) {
    const WLX_Interaction_Candidate *c = fs_holder(t);
    return c != NULL ? c->rect.h : -1.0f;
}

#endif // FOCUS_SCENE_H_
