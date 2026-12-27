// test_tab_traversal.c - keyboard focus traversal: Tab / Shift-Tab walk the
// previous frame's focusable candidates in declaration order (wrapping at
// both ends, topmost layer only), skipping drag-only queries (a scrollbar
// thumb), disabled and decoration widgets; a slider is a stop whose keys move
// it while it holds the ring; Tab continues from a mouse-focused field and hands it the blur
// edge; a Tab-focused button activates on Enter / Space; Escape and a
// pointer press clear the ring, and a Tab in the same frame as a press
// leaves focus to the press, as a Tab to a text field does while a press is
// held; a focused widget that disappears is GC'd;
// the focus ring is one accent outline at frame end around the focused
// rect, on top of every layer, and absent whenever nothing holds the ring.
//
// Raw wlx_get_interaction queries with fixed rects and stable string ids,
// in the test_focus_release.c style. Every traversal resolves against the
// candidate list of the frame before, so fixtures stage a plain frame first.

// ============================================================================
// Fixture: button / field / drag-only query / button, declared in that
// order. The drag-only query (HOVER | DRAG, no KEYBOARD) stands for a
// scrollbar thumb: not a Tab stop. The slider widget, which adds KEYBOARD,
// is a stop (its tests are further down).
// ============================================================================

static const WLX_Rect tt_b1_rect     = { 0, 0,   100, 40 };
static const WLX_Rect tt_field_rect  = { 0, 60,  100, 40 };
static const WLX_Rect tt_slider_rect = { 0, 120, 100, 40 };
static const WLX_Rect tt_b2_rect     = { 0, 180, 100, 40 };

typedef struct {
    WLX_Interaction b1, field, slider, b2;
} TT_Result;

// One frame with the given pointer state, pressed keys and modifiers. The
// label widget is a decoration query (TAB_SKIP) that must never be a stop.
static TT_Result tt_frame(WLX_Context *ctx, int mx, int my, bool down, bool clicked,
                          WLX_Key_Code key, uint32_t mods, bool b2_disabled) {
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    if (key != WLX_KEY_NONE) keys_pressed[key] = true;
    test_frame_begin_full(ctx, mx, my, down, clicked, 0.0f, NULL,
        key != WLX_KEY_NONE ? keys_pressed : NULL, NULL, mods, NULL);
    TT_Result r;
    r.b1 = wlx_get_interaction_impl(ctx, tt_b1_rect,
        WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD, "tt_b1", 1);
    r.field = wlx_get_interaction_impl(ctx, tt_field_rect,
        WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS, "tt_field", 1);
    (void)wlx_get_interaction_impl(ctx, ((WLX_Rect){ 200, 0, 100, 40 }),
        WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD
            | WLX_INTERACT_TAB_SKIP, "tt_label", 1);
    r.slider = wlx_get_interaction_impl(ctx, tt_slider_rect,
        WLX_INTERACT_HOVER | WLX_INTERACT_DRAG, "tt_slider", 1);
    r.b2 = wlx_get_interaction_for(ctx, tt_b2_rect,
        WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD,
        b2_disabled, "tt_b2", 1);
    test_frame_end(ctx);
    return r;
}

static TT_Result tt_idle(WLX_Context *ctx) {
    return tt_frame(ctx, 300, 300, false, false, WLX_KEY_NONE, 0, false);
}

static TT_Result tt_tab(WLX_Context *ctx) {
    return tt_frame(ctx, 300, 300, false, false, WLX_KEY_TAB, 0, false);
}

static TT_Result tt_shift_tab(WLX_Context *ctx) {
    return tt_frame(ctx, 300, 300, false, false, WLX_KEY_TAB, WLX_MOD_SHIFT, false);
}

// ============================================================================
// Ring order
// ============================================================================

TEST(tab_walks_declaration_order_and_wraps) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    TT_Result r = tt_idle(&ctx);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));

    r = tt_tab(&ctx);                          // none -> first stop: b1
    ASSERT_EQ_ID(r.b1.id, wlx_focused_id(&ctx));

    r = tt_tab(&ctx);                          // b1 -> field (label, drag-only query skipped later)
    ASSERT_EQ_ID(r.field.id, wlx_focused_id(&ctx));
    ASSERT_TRUE(r.field.focused);              // FOCUS-class target is now typing-focused
    ASSERT_TRUE(r.field.just_focused);

    r = tt_tab(&ctx);                          // field -> b2 (label + drag-only query skipped)
    ASSERT_EQ_ID(r.b2.id, wlx_focused_id(&ctx));
    ASSERT_FALSE(r.field.focused);             // field released
    ASSERT_TRUE(r.field.just_unfocused);

    r = tt_tab(&ctx);                          // b2 -> wrap to b1
    ASSERT_EQ_ID(r.b1.id, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

TEST(shift_tab_walks_backward_and_wraps) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_idle(&ctx);
    TT_Result r = tt_shift_tab(&ctx);          // none -> last stop: b2
    ASSERT_EQ_ID(r.b2.id, wlx_focused_id(&ctx));
    r = tt_shift_tab(&ctx);                    // b2 -> field
    ASSERT_EQ_ID(r.field.id, wlx_focused_id(&ctx));
    r = tt_shift_tab(&ctx);                    // field -> b1
    ASSERT_EQ_ID(r.b1.id, wlx_focused_id(&ctx));
    r = tt_shift_tab(&ctx);                    // b1 -> wrap to b2
    ASSERT_EQ_ID(r.b2.id, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

TEST(tab_skips_disabled_widget) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_frame(&ctx, 300, 300, false, false, WLX_KEY_NONE, 0, true);
    TT_Result r = tt_frame(&ctx, 300, 300, false, false, WLX_KEY_TAB, 0, true);
    ASSERT_EQ_ID(r.b1.id, wlx_focused_id(&ctx));
    r = tt_frame(&ctx, 300, 300, false, false, WLX_KEY_TAB, 0, true);
    ASSERT_EQ_ID(r.field.id, wlx_focused_id(&ctx));
    r = tt_frame(&ctx, 300, 300, false, false, WLX_KEY_TAB, 0, true);
    // b2 is disabled (no candidate): the ring wraps straight back to b1.
    ASSERT_EQ_ID(r.b1.id, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

TEST(held_tab_repeats_walk_the_ring) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_idle(&ctx);
    bool rep[WLX_KEY_COUNT] = {0};
    rep[WLX_KEY_TAB] = true;
    // An OS auto-repeat tick (no fresh press) still advances.
    test_frame_begin_full(&ctx, 300, 300, false, false, 0.0f, NULL, NULL, rep, 0, NULL);
    WLX_Interaction b1 = wlx_get_interaction_impl(&ctx, tt_b1_rect,
        WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD, "tt_b1", 1);
    test_frame_end(&ctx);
    ASSERT_EQ_ID(b1.id, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Continuing from a mouse-focused field
// ============================================================================

TEST(tab_continues_from_mouse_focused_field) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_idle(&ctx);
    TT_Result r = tt_frame(&ctx, 50, 80, true, true, WLX_KEY_NONE, 0, false);  // click field
    ASSERT_TRUE(r.field.focused);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));   // pointer focus is not the ring
    tt_frame(&ctx, 50, 80, false, false, WLX_KEY_NONE, 0, false);

    r = tt_tab(&ctx);                                // from the field -> b2
    ASSERT_EQ_ID(r.b2.id, wlx_focused_id(&ctx));
    ASSERT_FALSE(r.field.focused);
    ASSERT_TRUE(r.field.just_unfocused);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Activation
// ============================================================================

TEST(focused_button_activates_on_enter_and_space) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_idle(&ctx);
    tt_tab(&ctx);                                    // b1 focused, pointer far away
    TT_Result r = tt_frame(&ctx, 300, 300, false, false, WLX_KEY_ENTER, 0, false);
    ASSERT_FALSE(r.b1.hover);
    ASSERT_TRUE(r.b1.clicked);
    ASSERT_FALSE(r.b2.clicked);

    r = tt_frame(&ctx, 300, 300, false, false, WLX_KEY_SPACE, 0, false);
    ASSERT_TRUE(r.b1.clicked);
    wlx_context_destroy(&ctx);
}

// With the ring on one button the keys are not the hovered one's as well, not one
// before the holder, nor one after it. Without a ring they are.
TEST(ring_keeps_enter_and_space_from_the_hovered_button) {
    static const WLX_Key_Code keys[] = { WLX_KEY_ENTER, WLX_KEY_SPACE };
    for (int k = 0; k < 2; k++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 400, 300);
        tt_frame(&ctx, 50, 200, false, false, WLX_KEY_NONE, 0, false);
        TT_Result r = tt_frame(&ctx, 50, 200, false, false, keys[k], 0, false);
        ASSERT_TRUE(r.b2.clicked);                   // no ring: the hovered one
        tt_frame(&ctx, 50, 200, false, false, WLX_KEY_TAB, 0, false);
        r = tt_frame(&ctx, 50, 200, false, false, keys[k], 0, false);
        ASSERT_TRUE(r.b2.hover);
        ASSERT_TRUE(r.b1.clicked);
        ASSERT_FALSE(r.b2.clicked);
        tt_frame(&ctx, 50, 20, false, false, WLX_KEY_TAB, WLX_MOD_SHIFT, false);
        r = tt_frame(&ctx, 50, 20, false, false, keys[k], 0, false);
        ASSERT_TRUE(r.b1.hover);
        ASSERT_TRUE(r.b2.clicked);
        ASSERT_FALSE(r.b1.clicked);
        wlx_context_destroy(&ctx);
    }
}

TEST(enter_that_blurs_field_does_not_activate_next_stop) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_idle(&ctx);
    tt_tab(&ctx);                                    // b1
    tt_tab(&ctx);                                    // field (typing focus)
    // Enter blurs the field; the same press must not click anything, and
    // the ring stays on the field (active_id cleared, focus_id kept).
    TT_Result r = tt_frame(&ctx, 300, 300, false, false, WLX_KEY_ENTER, 0, false);
    ASSERT_TRUE(r.field.just_unfocused);
    ASSERT_FALSE(r.b1.clicked);
    ASSERT_FALSE(r.b2.clicked);
    ASSERT_EQ_ID(r.field.id, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Ring dismissal and GC
// ============================================================================

TEST(escape_clears_ring_when_nothing_active) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_idle(&ctx);
    tt_tab(&ctx);                                    // b1 (not active: click-class)
    tt_frame(&ctx, 300, 300, false, false, WLX_KEY_ESCAPE, 0, false);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

TEST(pointer_press_clears_ring) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_idle(&ctx);
    tt_tab(&ctx);                                    // b1
    tt_frame(&ctx, 300, 300, true, true, WLX_KEY_NONE, 0, false);  // press on nothing
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

TEST(focused_widget_disappearing_is_collected) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_idle(&ctx);
    TT_Result r = tt_tab(&ctx);                      // b1
    ASSERT_EQ_ID(r.b1.id, wlx_focused_id(&ctx));

    // A frame that declares only the field: b1 was not seen, focus drops.
    test_frame_begin(&ctx, 300, 300, false, false);
    (void)wlx_get_interaction_impl(&ctx, tt_field_rect,
        WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS, "tt_field", 1);
    test_frame_end(&ctx);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Layer scoping: an open overlay owns the ring
// ============================================================================

TEST(overlay_open_ring_cycles_top_layer_only) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    WLX_Id base_id = 0, over_a = 0, over_b = 0;
    for (int frame = 0; frame < 4; frame++) {
        bool keys_pressed[WLX_KEY_COUNT] = {0};
        if (frame >= 1) keys_pressed[WLX_KEY_TAB] = true;
        test_frame_begin_ex(&ctx, 300, 300, false, false, 0.0f,
            NULL, frame >= 1 ? keys_pressed : NULL, NULL);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        WLX_Interaction base = wlx_get_interaction_impl(&ctx, tt_b1_rect,
            WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD, "ov_base", 1);
        wlx_overlay_begin(&ctx, 1, ((WLX_Rect){ 150, 0, 100, 100 }));
        WLX_Interaction a = wlx_get_interaction_impl(&ctx, ((WLX_Rect){ 150, 0, 100, 40 }),
            WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD, "ov_a", 1);
        WLX_Interaction b = wlx_get_interaction_impl(&ctx, ((WLX_Rect){ 150, 50, 100, 40 }),
            WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD, "ov_b", 1);
        wlx_overlay_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        base_id = base.id; over_a = a.id; over_b = b.id;
        if (frame == 1) ASSERT_EQ_ID(over_a, wlx_focused_id(&ctx));
        if (frame == 2) ASSERT_EQ_ID(over_b, wlx_focused_id(&ctx));
        if (frame == 3) ASSERT_EQ_ID(over_a, wlx_focused_id(&ctx)); // wraps within the overlay
    }
    ASSERT_TRUE(base_id != wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Editor: Tab stays with a focused editor; Escape-then-Tab leaves it
// ============================================================================

static WLX_Editor_State *tt_editor_state(WLX_Context *ctx) {
    for (size_t i = 0; i < ctx->states.capacity; i++) {
        WLX_State_Map_Slot *slot = &ctx->states.slots[i];
        if (slot->id != 0 && slot->data_size == sizeof(WLX_Editor_State))
            return (WLX_Editor_State *)slot->data;
    }
    return NULL;
}

// A raw button query at y 0..40 (declared first) and a real editor filling
// the rest of a 400x300 context. The editor takes the single layout slot;
// the button rect is fixed and overlaps nothing the editor draws at
// y >= 40 because the editor sits in a 40px-inset slot.
static bool tt_editor_frame(WLX_Context *ctx, char *buf, size_t cap, size_t *len,
                            int mx, int my, bool down, bool clicked, WLX_Key_Code key,
                            WLX_Interaction *out_button) {
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    if (key != WLX_KEY_NONE) keys_pressed[key] = true;
    test_frame_begin_full(ctx, mx, my, down, clicked, 0.0f, NULL,
        key != WLX_KEY_NONE ? keys_pressed : NULL, NULL, 0, NULL);
    WLX_Interaction b = wlx_get_interaction_impl(ctx, tt_b1_rect,
        WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD, "tt_ed_btn", 1);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 40, .gap = 0);
    bool focused = false;
    (void)wlx_editor_impl(ctx, NULL, buf, cap, len,
        wlx_default_editor_opt(.content_padding = 4, .font_size = 10,
            .border_width = 0, .out_focused = &focused),
        __FILE__, __LINE__);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    if (out_button) *out_button = b;
    return focused;
}

TEST(focused_editor_keeps_tab_as_insert) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64];
    memcpy(buf, "ab", 3);
    size_t len = 2;

    tt_editor_frame(&ctx, buf, sizeof(buf), &len, 0, 0, false, false, WLX_KEY_NONE, NULL);
    bool focused = tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, true, true, WLX_KEY_NONE, NULL);
    ASSERT_TRUE(focused);
    tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, false, false, WLX_KEY_NONE, NULL);

    // Tab inserts (the click above parked the caret at the end of the
    // line), focus does not move to the button.
    focused = tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, false, false, WLX_KEY_TAB, NULL);
    ASSERT_TRUE(focused);
    ASSERT_EQ_INT(3, (long)len);
    ASSERT_TRUE(memcmp(buf, "ab\t", 3) == 0);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));

    // Escape blurs the editor; the next Tab traverses (to the button) and
    // does not insert.
    tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, false, false, WLX_KEY_ESCAPE, NULL);
    WLX_Interaction btn;
    focused = tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, false, false, WLX_KEY_TAB, &btn);
    ASSERT_FALSE(focused);
    ASSERT_EQ_INT(3, (long)len);
    ASSERT_EQ_ID(btn.id, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

TEST(tab_into_editor_does_not_insert) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64];
    memcpy(buf, "ab", 3);
    size_t len = 2;

    tt_editor_frame(&ctx, buf, sizeof(buf), &len, 300, 290, false, false, WLX_KEY_NONE, NULL);
    WLX_Interaction btn;
    tt_editor_frame(&ctx, buf, sizeof(buf), &len, 300, 290, false, false, WLX_KEY_TAB, &btn);   // -> button
    ASSERT_EQ_ID(btn.id, wlx_focused_id(&ctx));
    bool focused = tt_editor_frame(&ctx, buf, sizeof(buf), &len, 300, 290, false, false, WLX_KEY_TAB, NULL); // -> editor
    ASSERT_TRUE(focused);
    ASSERT_EQ_INT(2, (long)len);                    // the entering Tab did not insert
    WLX_Editor_State *st = tt_editor_state(&ctx);
    ASSERT_TRUE(st != NULL);

    // Now focused: the next Tab is the editor's (inserts), ring unchanged.
    focused = tt_editor_frame(&ctx, buf, sizeof(buf), &len, 300, 290, false, false, WLX_KEY_TAB, NULL);
    ASSERT_TRUE(focused);
    ASSERT_EQ_INT(3, (long)len);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Focus ring: one accent outline at frame end around the focused rect
// ============================================================================

#define TT_MAX_LINES_ 64
static struct { WLX_Rect rect; float thick; WLX_Color color; } _tt_lines[TT_MAX_LINES_];
static int _tt_line_count = 0;

static void _tt_record_rect_lines(WLX_Rect rect, float thick, WLX_Color color, void *user) {
    (void)user;
    if (_tt_line_count < TT_MAX_LINES_) {
        _tt_lines[_tt_line_count].rect = rect;
        _tt_lines[_tt_line_count].thick = thick;
        _tt_lines[_tt_line_count].color = color;
        _tt_line_count++;
    }
}

static bool _tt_color_eq(WLX_Color a, WLX_Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

// The color and thickness the backend must receive for the ring: the
// configured thickness, or - below one pixel - a 1px line with the accent
// alpha scaled (the core's sub-pixel outline rule).
static WLX_Color _tt_ring_color(const WLX_Context *ctx) {
    WLX_Color c = ctx->theme->accent;
    if (WLX_FOCUS_RING_THICKNESS < 1.0f)
        c = wlx_color_apply_opacity(c, WLX_FOCUS_RING_THICKNESS);
    return c;
}

static float _tt_ring_thick(void) {
    return WLX_FOCUS_RING_THICKNESS < 1.0f ? 1.0f : WLX_FOCUS_RING_THICKNESS;
}

// Count the outlines drawn in the ring color and thickness at exactly r.
static int _tt_lines_at(const WLX_Context *ctx, WLX_Rect r) {
    int n = 0;
    for (int i = 0; i < _tt_line_count; i++) {
        if (!_tt_color_eq(_tt_lines[i].color, _tt_ring_color(ctx))) continue;
        if (fabsf(_tt_lines[i].thick - _tt_ring_thick()) > 0.001f) continue;
        if (fabsf(_tt_lines[i].rect.x - r.x) > 0.01f) continue;
        if (fabsf(_tt_lines[i].rect.y - r.y) > 0.01f) continue;
        if (fabsf(_tt_lines[i].rect.w - r.w) > 0.01f) continue;
        if (fabsf(_tt_lines[i].rect.h - r.h) > 0.01f) continue;
        n++;
    }
    return n;
}

// The ring geometry for rect r: grown by gap + configured thickness on
// every side.
static WLX_Rect _tt_ring_of(WLX_Rect r) {
    float grow = WLX_FOCUS_RING_GAP + WLX_FOCUS_RING_THICKNESS;
    return (WLX_Rect){ r.x - grow, r.y - grow, r.w + 2.0f * grow, r.h + 2.0f * grow };
}

// Count the outlines drawn at exactly the (unclamped) ring geometry of r.
static int _tt_rings_around(const WLX_Context *ctx, WLX_Rect r) {
    return _tt_lines_at(ctx, _tt_ring_of(r));
}

static int _tt_accent_lines(const WLX_Context *ctx) {
    int n = 0;
    for (int i = 0; i < _tt_line_count; i++)
        if (_tt_color_eq(_tt_lines[i].color, _tt_ring_color(ctx))) n++;
    return n;
}

TEST(focus_ring_drawn_around_focused_widget_only) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.draw_rect_lines = _tt_record_rect_lines;

    _tt_line_count = 0;
    tt_idle(&ctx);
    ASSERT_EQ_INT(0, _tt_accent_lines(&ctx));          // nothing focused: no ring

    _tt_line_count = 0;
    tt_tab(&ctx);                                       // b1
    ASSERT_EQ_INT(1, _tt_rings_around(&ctx, tt_b1_rect));
    ASSERT_EQ_INT(1, _tt_accent_lines(&ctx));           // exactly one ring

    _tt_line_count = 0;
    tt_tab(&ctx);                                       // field
    ASSERT_EQ_INT(1, _tt_rings_around(&ctx, tt_field_rect));
    ASSERT_EQ_INT(0, _tt_rings_around(&ctx, tt_b1_rect));
    wlx_context_destroy(&ctx);
}

TEST(focus_ring_gone_after_press_or_escape) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.draw_rect_lines = _tt_record_rect_lines;

    tt_idle(&ctx);
    tt_tab(&ctx);                                       // b1
    _tt_line_count = 0;
    tt_frame(&ctx, 300, 300, false, false, WLX_KEY_ESCAPE, 0, false);
    ASSERT_EQ_INT(0, _tt_accent_lines(&ctx));

    tt_tab(&ctx);                                       // b1 again
    _tt_line_count = 0;
    tt_frame(&ctx, 300, 300, true, true, WLX_KEY_NONE, 0, false);   // pointer press
    ASSERT_EQ_INT(0, _tt_accent_lines(&ctx));
    wlx_context_destroy(&ctx);
}

TEST(focus_ring_follows_top_layer_in_retained_mode) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.draw_rect_lines = _tt_record_rect_lines;

    // Retained mode with an overlay: real widgets record draw commands, the
    // ring must still land once, around the overlay button the ring
    // cycles to, after every layer replayed. The popup's own rect is its
    // layer's clip, so the ring is clamped to it: the button fills the
    // popup and the ring hugs the popup edge.
    WLX_Rect over_rect = { 150, 0, 100, 40 };
    for (int frame = 0; frame < 2; frame++) {
        bool keys_pressed[WLX_KEY_COUNT] = {0};
        if (frame == 1) keys_pressed[WLX_KEY_TAB] = true;
        _tt_line_count = 0;
        test_frame_begin_ex(&ctx, 300, 300, false, false, 0.0f,
            NULL, frame == 1 ? keys_pressed : NULL, NULL);
        wlx_layout_begin_s(&ctx, WLX_VERT,
            WLX_SIZES(WLX_SLOT_PX(40), WLX_SLOT_FLEX(1)), .padding = 0, .gap = 0);
        wlx_button(&ctx, "base");                       // layer 0, y 0..40
        wlx_overlay_begin(&ctx, 1, over_rect);
        wlx_button(&ctx, "over");                       // layer 1, fills over_rect
        wlx_overlay_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }
    ASSERT_TRUE(wlx_focused_id(&ctx) != 0);
    ASSERT_EQ_INT(1, _tt_lines_at(&ctx, wlx_rect_intersect(_tt_ring_of(over_rect), over_rect)));
    ASSERT_EQ_INT(1, _tt_accent_lines(&ctx));
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Suite
// ============================================================================

// ---------------------------------------------------------------------------
// wlx_focus_next_stop on hand-built candidate lists: the ring is the
// focusable candidates on the highest layer that has any, in array order.
// ---------------------------------------------------------------------------

static WLX_Candidate_List _fns_list(WLX_Interaction_Candidate *items, size_t n) {
    return (WLX_Candidate_List){ .items = items, .count = n, .capacity = n };
}
#define _FNS(id_, layer_, focusable_) \
    (WLX_Interaction_Candidate){ .id = (id_), .layer = (layer_), .focusable = (focusable_) }

TEST(focus_next_stop_forward_and_wrap) {
    WLX_Interaction_Candidate it[] = { _FNS(1,0,true), _FNS(2,0,false), _FNS(3,0,true), _FNS(4,0,true) };
    WLX_Candidate_List l = _fns_list(it, 4);
    ASSERT_TRUE(wlx_focus_next_stop(&l, 0, false) == 1);   // no start: first member
    ASSERT_TRUE(wlx_focus_next_stop(&l, 1, false) == 3);   // skips the non-focusable 2
    ASSERT_TRUE(wlx_focus_next_stop(&l, 3, false) == 4);
    ASSERT_TRUE(wlx_focus_next_stop(&l, 4, false) == 1);   // wraps to the first
}

TEST(focus_next_stop_backward_and_wrap) {
    WLX_Interaction_Candidate it[] = { _FNS(1,0,true), _FNS(2,0,false), _FNS(3,0,true), _FNS(4,0,true) };
    WLX_Candidate_List l = _fns_list(it, 4);
    ASSERT_TRUE(wlx_focus_next_stop(&l, 0, true) == 4);    // no start: last member
    ASSERT_TRUE(wlx_focus_next_stop(&l, 4, true) == 3);
    ASSERT_TRUE(wlx_focus_next_stop(&l, 3, true) == 1);    // skips 2
    ASSERT_TRUE(wlx_focus_next_stop(&l, 1, true) == 4);    // wraps to the last
}

TEST(focus_next_stop_start_not_on_ring) {
    WLX_Interaction_Candidate it[] = { _FNS(1,0,true), _FNS(2,0,true), _FNS(9,0,false) };
    WLX_Candidate_List l = _fns_list(it, 3);
    ASSERT_TRUE(wlx_focus_next_stop(&l, 9, false) == 1);   // start is not focusable: first
    ASSERT_TRUE(wlx_focus_next_stop(&l, 9, true) == 2);    // ...or last, backward
    ASSERT_TRUE(wlx_focus_next_stop(&l, 77, false) == 1);  // start not in the list at all
}

TEST(focus_next_stop_top_layer_only) {
    WLX_Interaction_Candidate it[] = { _FNS(1,0,true), _FNS(2,1,true), _FNS(3,0,true), _FNS(4,1,true) };
    WLX_Candidate_List l = _fns_list(it, 4);
    ASSERT_TRUE(wlx_focus_next_stop(&l, 0, false) == 2);   // layer 1 hides layer 0
    ASSERT_TRUE(wlx_focus_next_stop(&l, 2, false) == 4);
    ASSERT_TRUE(wlx_focus_next_stop(&l, 4, false) == 2);   // wraps within layer 1
    ASSERT_TRUE(wlx_focus_next_stop(&l, 1, false) == 2);   // a layer-0 start is not on the ring
}

TEST(focus_next_stop_ring_of_one_returns_itself) {
    WLX_Interaction_Candidate it[] = { _FNS(5,0,false), _FNS(7,0,true) };
    WLX_Candidate_List l = _fns_list(it, 2);
    ASSERT_TRUE(wlx_focus_next_stop(&l, 7, false) == 7);
    ASSERT_TRUE(wlx_focus_next_stop(&l, 7, true) == 7);
    ASSERT_TRUE(wlx_focus_next_stop(&l, 0, true) == 7);
}

TEST(focus_next_stop_none_focusable_returns_zero) {
    WLX_Interaction_Candidate it[] = { _FNS(1,0,false), _FNS(2,2,false) };
    WLX_Candidate_List l = _fns_list(it, 2);
    ASSERT_TRUE(wlx_focus_next_stop(&l, 0, false) == 0);
    ASSERT_TRUE(wlx_focus_next_stop(&l, 1, true) == 0);
    WLX_Candidate_List empty = _fns_list(it, 0);
    ASSERT_TRUE(wlx_focus_next_stop(&empty, 0, false) == 0);
}

// A press outside a Tab-holding editor releases it at frame begin and the
// release clears its Tab claim with it: active_consumes_tab never outlives
// the holder, so a Tab arriving in the same frame is not inserted into the
// released editor. The press wins the frame, so the Tab does not walk the
// ring either (see the press-and-Tab section below).
TEST(press_outside_field_clears_tab_claim) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64];
    memcpy(buf, "ab", 3);
    size_t len = 2;

    tt_editor_frame(&ctx, buf, sizeof(buf), &len, 0, 0, false, false, WLX_KEY_NONE, NULL);
    bool focused = tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, true, true, WLX_KEY_NONE, NULL);
    ASSERT_TRUE(focused);                            // editor holds typing focus
    tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, false, false, WLX_KEY_NONE, NULL);
    ASSERT_TRUE(ctx.interaction.active_consumes_tab); // ...and the Tab claim

    // Press on empty space (neither editor nor button) with Tab down the
    // same frame: no widget acquires active_id, so nothing recomputes the
    // claim - only the release itself clears it.
    WLX_Interaction btn;
    focused = tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 280, true, true, WLX_KEY_TAB, &btn);
    ASSERT_FALSE(focused);                           // released at frame begin
    ASSERT_FALSE(ctx.interaction.active_consumes_tab); // the claim went with it
    ASSERT_EQ_INT(2, (long)len);                     // the Tab did not insert

    wlx_context_destroy(&ctx);
}

// The ring around a Tab-focused editor wraps the full widget rect (gutter
// included), not the gutter-excluded hit zone the editor queries with.
TEST(focus_ring_wraps_editor_including_gutter) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.draw_rect_lines = _tt_record_rect_lines;
    char buf[64];
    memcpy(buf, "ab\ncd\nef", 9);
    size_t len = 8;

    // tt_editor_frame's layout: .padding = 40 -> editor rect {40,40,320,220}.
    WLX_Rect ed_rect = { 40, 40, 320, 220 };

    // Rebuild the harness frame with line numbers on: a local copy of
    // tt_editor_frame's body would drift, so drive the editor directly.
    for (int warm = 0; warm < 2; warm++) {
        test_frame_begin(&ctx, 300, 290, false, false);
        (void)wlx_get_interaction_impl(&ctx, tt_b1_rect,
            WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD, "tt_rg_btn", 1);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 40, .gap = 0);
        (void)wlx_editor_impl(&ctx, NULL, buf, sizeof(buf), &len,
            wlx_default_editor_opt(.content_padding = 4, .font_size = 10,
                .border_width = 0, .line_numbers = true),
            __FILE__, __LINE__);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }

    bool keys[WLX_KEY_COUNT] = {0};
    keys[WLX_KEY_TAB] = true;
    for (int tab = 0; tab < 2; tab++) {                 // button, then editor
        _tt_line_count = 0;
        test_frame_begin_ex(&ctx, 300, 290, false, false, 0.0f, NULL, keys, NULL);
        (void)wlx_get_interaction_impl(&ctx, tt_b1_rect,
            WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD, "tt_rg_btn", 1);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 40, .gap = 0);
        (void)wlx_editor_impl(&ctx, NULL, buf, sizeof(buf), &len,
            wlx_default_editor_opt(.content_padding = 4, .font_size = 10,
                .border_width = 0, .line_numbers = true),
            __FILE__, __LINE__);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }

    WLX_Editor_State *st = tt_editor_state(&ctx);
    ASSERT_TRUE(st != NULL);
    ASSERT_TRUE(st->gutter_end_x > ed_rect.x);          // the gutter exists
    ASSERT_EQ_INT(1, _tt_rings_around(&ctx, ed_rect));  // ring wraps the widget
    WLX_Rect hit_zone = { st->gutter_end_x, ed_rect.y,
                          ed_rect.x + ed_rect.w - st->gutter_end_x, ed_rect.h };
    ASSERT_EQ_INT(0, _tt_rings_around(&ctx, hit_zone)); // not the hit zone
    wlx_context_destroy(&ctx);
}

// The ring goes around a whole slider, its label and value too, and not around
// the track alone, whose end is where the value text begins. The mouse still
// moves the thumb on the track only.
TEST(focus_ring_wraps_the_whole_slider) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.draw_rect_lines = _tt_record_rect_lines;
    const WLX_Rect whole = { 40, 40, 320, 220 };
    float value = 0.5f;
    for (int frame = 0; frame < 4; frame++) {
        bool keys[WLX_KEY_COUNT] = {0};
        keys[WLX_KEY_TAB] = frame == 1;
        bool press = frame == 3;                        // on the label
        _tt_line_count = 0;
        test_frame_begin_ex(&ctx, 50, 150, press, press, 0.0f, NULL, keys, NULL);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 40, .gap = 0);
        wlx_slider(&ctx, "Volume", &value, .font_size = 10, .content_padding = 6);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        bool ring = frame == 1 || frame == 2;
        ASSERT_EQ_INT(ring, _tt_rings_around(&ctx, whole));
        ASSERT_EQ_INT(ring, _tt_accent_lines(&ctx));
    }
    ASSERT_EQ_F(0.5f, value, 0.0001f);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Clipped-away stops and the ring at a clip edge
// ============================================================================

// Slot 0 (0..40) is a clip layout holding b1 (0..30) and a field at
// field_rect; slot 1 (40..240) holds b2. The pointer rests outside every
// rect; `key` and `mods` drive traversal.
typedef struct { WLX_Interaction b1, field, b2; } TC_Result;

static TC_Result tc_frame(WLX_Context *ctx, WLX_Key_Code key, uint32_t mods, WLX_Rect field_rect) {
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    if (key != WLX_KEY_NONE) keys_pressed[key] = true;
    test_frame_begin_full(ctx, 300, 290, false, false, 0.0f, NULL,
        key != WLX_KEY_NONE ? keys_pressed : NULL, NULL, mods, NULL);
    TC_Result r;
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(40), WLX_SLOT_PX(200)),
                       .padding = 0, .gap = 0);
        wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .clip = true);         // clip 0..40
            r.b1 = wlx_get_interaction_impl(ctx, ((WLX_Rect){ 0, 0, 100, 30 }),
                WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD, "tc_b1", 1);
            r.field = wlx_get_interaction_impl(ctx, field_rect,
                WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS, "tc_field", 1);
        wlx_layout_end(ctx);
        r.b2 = wlx_get_interaction_impl(ctx, ((WLX_Rect){ 0, 100, 100, 40 }),
            WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD, "tc_b2", 1);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return r;
}

static const WLX_Rect tc_hidden_field  = { 0, 60, 100, 40 };   // wholly outside the clip
static const WLX_Rect tc_visible_field = { 0, 20, 100, 40 };   // 20..40 visible, 40..60 cropped
static const WLX_Rect tc_clip_rect     = { 0, 0, 400, 40 };

// A field cropped away entirely is not a Tab stop in either direction; a
// partly visible one still is.
TEST(tab_skips_fully_clipped_stop) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    tc_frame(&ctx, WLX_KEY_NONE, 0, tc_hidden_field);                    // warm
    TC_Result r = tc_frame(&ctx, WLX_KEY_TAB, 0, tc_hidden_field);       // none -> b1
    ASSERT_EQ_ID(r.b1.id, wlx_focused_id(&ctx));
    r = tc_frame(&ctx, WLX_KEY_TAB, 0, tc_hidden_field);                 // b1 -> b2, hidden field skipped
    ASSERT_EQ_ID(r.b2.id, wlx_focused_id(&ctx));
    ASSERT_FALSE(r.field.focused);
    r = tc_frame(&ctx, WLX_KEY_TAB, WLX_MOD_SHIFT, tc_hidden_field);     // b2 -> b1, skipped backward too
    ASSERT_EQ_ID(r.b1.id, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);

    test_ctx_init(&ctx, 400, 300);                                       // control: partly visible field
    tc_frame(&ctx, WLX_KEY_NONE, 0, tc_visible_field);
    r = tc_frame(&ctx, WLX_KEY_TAB, 0, tc_visible_field);                // none -> b1
    r = tc_frame(&ctx, WLX_KEY_TAB, 0, tc_visible_field);                // b1 -> field
    ASSERT_EQ_ID(r.field.id, wlx_focused_id(&ctx));
    ASSERT_TRUE(r.field.focused);
    wlx_context_destroy(&ctx);
}

// The ring around a widget cut by the clip stays inside the clip: the
// visible part of the field (20..40) gets a ring whose bottom edge is the
// clip edge instead of a stroke over the sibling below.
TEST(focus_ring_clamped_to_clip) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.draw_rect_lines = _tt_record_rect_lines;

    tc_frame(&ctx, WLX_KEY_NONE, 0, tc_visible_field);
    tc_frame(&ctx, WLX_KEY_TAB, 0, tc_visible_field);                    // b1
    _tt_line_count = 0;
    TC_Result r = tc_frame(&ctx, WLX_KEY_TAB, 0, tc_visible_field);      // field
    ASSERT_EQ_ID(r.field.id, wlx_focused_id(&ctx));

    WLX_Rect visible = wlx_rect_intersect(tc_visible_field, tc_clip_rect);
    WLX_Rect expect  = wlx_rect_intersect(_tt_ring_of(visible), tc_clip_rect);
    ASSERT_EQ_INT(1, _tt_lines_at(&ctx, expect));
    ASSERT_EQ_INT(1, _tt_accent_lines(&ctx));
    ASSERT_EQ_INT(0, _tt_rings_around(&ctx, visible));                   // not the unclamped ring
    wlx_context_destroy(&ctx);
}

// ============================================================================
// A press and a Tab in one frame: the press decides the frame's focus. The
// walk does not run (its target would acquire, then blur on the press in
// its own query, so whichever widget was queried last decided), the ring
// stays dropped, and the Tab is consumed unless a Tab-holding editor the
// press landed on kept focus.
// ============================================================================

static const WLX_Rect tt_f1_rect = { 0, 0,  100, 40 };
static const WLX_Rect tt_f2_rect = { 0, 60, 100, 40 };

typedef struct {
    WLX_Interaction f1, f2;
} TT_Pair;

// Two focus-class fields, f1 above f2, declared in that order: a walk
// target queried after the pressed field is the one that used to clear
// its focus.
static TT_Pair tt_pair_frame(WLX_Context *ctx, int mx, int my, bool clicked,
                             WLX_Key_Code key, uint32_t mods) {
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    if (key != WLX_KEY_NONE) keys_pressed[key] = true;
    test_frame_begin_full(ctx, mx, my, clicked, clicked, 0.0f, NULL,
        key != WLX_KEY_NONE ? keys_pressed : NULL, NULL, mods, NULL);
    TT_Pair r;
    r.f1 = wlx_get_interaction_impl(ctx, tt_f1_rect,
        WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS, "tt_f1", 1);
    r.f2 = wlx_get_interaction_impl(ctx, tt_f2_rect,
        WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS, "tt_f2", 1);
    test_frame_end(ctx);
    return r;
}

// Shift+Tab walks from nothing to the last stop, f2, which is queried
// after f1: with no field focused before, and with f2 focused before (the
// press releases it at frame begin), the pressed f1 ends focused.
TEST(press_with_shift_tab_keeps_the_pressed_field) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_pair_frame(&ctx, 300, 300, false, WLX_KEY_NONE, 0);
    TT_Pair r = tt_pair_frame(&ctx, 50, 20, true, WLX_KEY_TAB, WLX_MOD_SHIFT);
    ASSERT_TRUE(r.f1.focused);
    ASSERT_FALSE(r.f2.just_focused);
    r = tt_pair_frame(&ctx, 50, 20, false, WLX_KEY_NONE, 0);
    ASSERT_TRUE(r.f1.focused);
    ASSERT_FALSE(r.f1.just_unfocused);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));

    tt_pair_frame(&ctx, 50, 80, true, WLX_KEY_NONE, 0);
    r = tt_pair_frame(&ctx, 50, 80, false, WLX_KEY_NONE, 0);
    ASSERT_TRUE(r.f2.focused);
    r = tt_pair_frame(&ctx, 50, 20, true, WLX_KEY_TAB, WLX_MOD_SHIFT);
    ASSERT_TRUE(r.f1.focused);
    ASSERT_TRUE(r.f2.just_unfocused);
    ASSERT_FALSE(r.f2.just_focused);
    r = tt_pair_frame(&ctx, 50, 20, false, WLX_KEY_NONE, 0);
    ASSERT_TRUE(r.f1.focused);
    ASSERT_FALSE(r.f2.focused);
    wlx_context_destroy(&ctx);
}

// A press on the focused field with a Tab: the walk used to release it and
// the press re-acquire it in one query (just_unfocused, just_focused and
// focused at once), and the walk's target f2, queried later, then cleared
// the focus. The field keeps its focus with no edge.
TEST(press_on_the_focused_field_with_tab_keeps_it_without_edges) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_pair_frame(&ctx, 300, 300, false, WLX_KEY_NONE, 0);
    tt_pair_frame(&ctx, 50, 20, true, WLX_KEY_NONE, 0);
    TT_Pair r = tt_pair_frame(&ctx, 50, 20, false, WLX_KEY_NONE, 0);
    ASSERT_TRUE(r.f1.focused);
    r = tt_pair_frame(&ctx, 50, 20, true, WLX_KEY_TAB, 0);
    ASSERT_TRUE(r.f1.focused);
    ASSERT_FALSE(r.f1.just_unfocused);
    ASSERT_FALSE(r.f1.just_focused);
    ASSERT_FALSE(r.f2.just_focused);
    r = tt_pair_frame(&ctx, 50, 20, false, WLX_KEY_NONE, 0);
    ASSERT_TRUE(r.f1.focused);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

// A press on no stop with a Tab: the walk used to land on the first stop,
// a button, and a press never clears a button's ring.
TEST(press_on_nothing_with_tab_leaves_no_ring) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_idle(&ctx);
    TT_Result r = tt_frame(&ctx, 300, 300, true, true, WLX_KEY_TAB, 0, false);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
    ASSERT_FALSE(r.field.focused);
    tt_idle(&ctx);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

// A press on the field with Shift+Tab: the walk used to put the ring on
// the last stop, a button, while the field took typing focus.
TEST(press_on_a_field_with_shift_tab_leaves_no_ring_elsewhere) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    tt_idle(&ctx);
    TT_Result r = tt_frame(&ctx, 50, 80, true, true, WLX_KEY_TAB, WLX_MOD_SHIFT, false);
    ASSERT_TRUE(r.field.focused);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
    r = tt_idle(&ctx);
    ASSERT_TRUE(r.field.focused);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

// A press on an unfocused editor with a Tab: the press focuses it, the Tab
// is not inserted, and the ring does not land on the button declared first.
TEST(press_on_an_unfocused_editor_with_tab_consumes_it) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64];
    memcpy(buf, "ab", 3);
    size_t len = 2;

    tt_editor_frame(&ctx, buf, sizeof(buf), &len, 0, 0, false, false, WLX_KEY_NONE, NULL);
    bool focused = tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, true, true,
        WLX_KEY_TAB, NULL);
    ASSERT_TRUE(focused);
    ASSERT_EQ_INT(2, (long)len);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
    focused = tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, false, false,
        WLX_KEY_NONE, NULL);
    ASSERT_TRUE(focused);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

// A press on the focused editor with a Tab: the editor keeps focus and its
// Tab claim, so no walk would have run, and the Tab is the editor's to
// insert.
TEST(press_on_the_focused_editor_with_tab_inserts_it) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64];
    memcpy(buf, "ab", 3);
    size_t len = 2;

    tt_editor_frame(&ctx, buf, sizeof(buf), &len, 0, 0, false, false, WLX_KEY_NONE, NULL);
    tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, true, true, WLX_KEY_NONE, NULL);
    bool focused = tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, false, false,
        WLX_KEY_NONE, NULL);
    ASSERT_TRUE(focused);
    focused = tt_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, true, true,
        WLX_KEY_TAB, NULL);
    ASSERT_TRUE(focused);
    ASSERT_EQ_INT(3, (long)len);
    ASSERT_TRUE(memchr(buf, '\t', len) != NULL);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

// ============================================================================
// A Tab while the mouse holds a widget
// ============================================================================

// Two widgets in two 40 px slots: the one the mouse holds and the one the Tab
// goes to, in either order. One source line per widget and kind, so each keeps
// its id whichever slot it is in.
enum { TH_BUTTON, TH_CHECKBOX, TH_SLIDER, TH_THUMB, TH_FIELD, TH_EDITOR };
typedef struct {
    int held, other;
    bool other_first, checked, field_focused;
    int clicks, other_got, other_lost;
    float value, thumb_y;
    char text[32];
    size_t len;
} TH_State;

static float th_thumb_y;        // the panel's thumb as drawn: narrow, at the right edge
static void th_draw_rect(WLX_Rect r, WLX_Color c, void *user) {
    (void)c; (void)user;
    if (r.x > 370 && r.w < 30 && r.h < 39) th_thumb_y = r.y;
}
static void th_draw_rect_rounded(WLX_Rect r, float roundness, int segments, WLX_Color c, void *user) {
    (void)roundness; (void)segments;
    th_draw_rect(r, c, user);
}

static void th_widget(WLX_Context *ctx, TH_State *t, int kind, bool held) {
    static float other_value;
    bool was = t->field_focused;
    switch (kind) {
    case TH_BUTTON:
        if (held) t->clicks += wlx_button(ctx, "held");
        else (void)wlx_button(ctx, "other");
        break;
    case TH_CHECKBOX:
        t->clicks += wlx_checkbox(ctx, "held", &t->checked);
        break;
    case TH_SLIDER:
        (void)wlx_slider(ctx, NULL, held ? &t->value : &other_value,
            .min_value = 0.0f, .max_value = 100.0f, .show_value = false);
        break;
    case TH_THUMB:
        wlx_scroll_panel_begin(ctx, 400);
        wlx_label(ctx, "x", .height = 400);
        wlx_scroll_panel_end(ctx);
        t->thumb_y = th_thumb_y;
        break;
    case TH_FIELD:
        (void)wlx_inputbox(ctx, NULL, t->text, sizeof(t->text), .font_size = 10, .height = 40,
            .out_focused = &t->field_focused);
        break;
    case TH_EDITOR:
        (void)wlx_editor(ctx, NULL, t->text, sizeof(t->text), &t->len, .font_size = 10, .height = 40,
            .out_focused = &t->field_focused);
        break;
    }
    t->other_got  += !was && t->field_focused;
    t->other_lost += was && !t->field_focused;
}

static void th_frame(WLX_Context *ctx, TH_State *t, int x, int y, bool down, bool clicked,
                     bool tab, bool shift) {
    bool keys[WLX_KEY_COUNT] = {0};
    keys[WLX_KEY_TAB] = tab;
    test_frame_begin_full(ctx, x, y, down, clicked, 0.0f, tab ? keys : NULL,
        tab ? keys : NULL, NULL, shift ? (uint32_t)WLX_MOD_SHIFT : 0u, NULL);
    wlx_layout_begin(ctx, 2, WLX_VERT, .padding = 0, .gap = 0);
    th_widget(ctx, t, t->other_first ? t->other : t->held, !t->other_first);
    th_widget(ctx, t, t->other_first ? t->held : t->other, t->other_first);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

// The mouse holds a widget and Tab, or Shift+Tab, would go to a text field: the
// press goes on and does its work, and the field hears nothing. Both orders of
// declaration, in the middle of the hold and in the frame of the release. The
// Tab after the release moves the focus as always.
TEST(tab_to_a_field_leaves_a_held_press_alone) {
    for (int held = TH_BUTTON; held <= TH_THUMB; held++)
    for (int other = TH_FIELD; other <= TH_EDITOR; other++)
    for (int shape = 0; shape < 8; shape++) {
        bool shift = (shape & 2) != 0, on_release = (shape & 4) != 0;
        TH_State t = { .held = held, .other = other, .other_first = (shape & 1) != 0 };
        WLX_Context ctx;
        test_ctx_init(&ctx, 400, 80);
        ctx.backend.draw_rect = th_draw_rect;
        ctx.backend.draw_rect_rounded = th_draw_rect_rounded;
        int x = held == TH_THUMB ? 396 : 60;
        int y = (t.other_first ? 40 : 0) + (held == TH_THUMB ? 4 : 20);

        th_frame(&ctx, &t, x, y, false, false, false, false);
        th_frame(&ctx, &t, x, y, true, true, false, false);
        th_frame(&ctx, &t, x, y, true, false, !on_release, shift);
        ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
        float value = t.value, thumb_y = t.thumb_y;
        if (held == TH_THUMB) y += 8; else x += 40;
        th_frame(&ctx, &t, x, y, true, false, false, false);
        th_frame(&ctx, &t, x, y, true, false, false, false);
        if (held == TH_SLIDER) ASSERT_TRUE(t.value > value);
        if (held == TH_THUMB) ASSERT_TRUE(t.thumb_y > thumb_y);
        ASSERT_EQ_INT(0, t.clicks);
        th_frame(&ctx, &t, x, y, false, false, on_release, shift);
        ASSERT_EQ_INT(held <= TH_CHECKBOX ? 1 : 0, t.clicks);
        th_frame(&ctx, &t, x, y, false, false, false, false);
        ASSERT_EQ_INT(0, t.other_got);
        ASSERT_EQ_ID(0, wlx_focused_id(&ctx));

        // Nothing is held any more: Tab reaches the field, at the second press
        // when the other widget is a stop too and is declared first.
        th_frame(&ctx, &t, x, y, false, false, true, false);
        if (!t.field_focused) th_frame(&ctx, &t, x, y, false, false, true, false);
        ASSERT_TRUE(t.field_focused);
        ASSERT_EQ_INT(1, t.other_got);
        ASSERT_EQ_INT(0, t.other_lost);
        ASSERT_EQ_STR("", t.text);      // neither Tab was typed
        wlx_context_destroy(&ctx);
    }
}

// A stop that is not a text field takes nothing from the press: the outline
// moves while the drag goes on.
TEST(tab_to_a_button_moves_the_ring_during_a_drag) {
    for (int shape = 0; shape < 4; shape++) {
        TH_State t = { .held = TH_SLIDER, .other = TH_BUTTON, .other_first = (shape & 1) != 0 };
        WLX_Context ctx;
        test_ctx_init(&ctx, 400, 80);
        int y = t.other_first ? 60 : 20;
        th_frame(&ctx, &t, 60, y, false, false, false, false);
        th_frame(&ctx, &t, 60, y, true, true, false, false);
        float value = t.value;
        th_frame(&ctx, &t, 60, y, true, false, true, (shape & 2) != 0);
        WLX_Id first = wlx_focused_id(&ctx);
        ASSERT_TRUE(first != 0);
        th_frame(&ctx, &t, 60, y, true, false, true, (shape & 2) != 0);
        ASSERT_TRUE(wlx_focused_id(&ctx) != 0 && wlx_focused_id(&ctx) != first);
        th_frame(&ctx, &t, 100, y, true, false, false, false);
        ASSERT_TRUE(t.value > value);
        wlx_context_destroy(&ctx);
    }
}

// ============================================================================
// The slider: a Tab stop whose keys move it while it holds the ring
// ============================================================================

// A button, a slider over [0, 100] (the default step is 1), and a second
// slider that is disabled when asked. Each widget fills a 40 px slot:
// button 0..40, slider 40..80, second slider 80..120. Keys are pressed, or
// repeated (held), this frame; the pointer rests at (mx, my).
static float ts_value, ts_value2;
static float ts_step;            // 0: the default step
static bool ts_button_clicked;
static bool ts_frame(WLX_Context *ctx, int mx, int my, WLX_Key_Code key, bool repeated,
                     bool second_disabled) {
    bool keys[WLX_KEY_COUNT] = {0};
    if (key != WLX_KEY_NONE) keys[key] = true;
    const bool *pressed = (key != WLX_KEY_NONE && !repeated) ? keys : NULL;
    const bool *held    = (key != WLX_KEY_NONE && repeated) ? keys : NULL;
    test_frame_begin_full(ctx, mx, my, false, false, 0.0f,
        key != WLX_KEY_NONE ? keys : NULL, pressed, held, 0, NULL);
    wlx_layout_begin(ctx, 3, WLX_VERT, .padding = 0, .gap = 0);
    ts_button_clicked = wlx_button(ctx, "b");
    bool changed = wlx_slider(ctx, NULL, &ts_value, .show_value = false,
                              .min_value = 0.0f, .max_value = 100.0f, .step = ts_step);
    (void)wlx_slider(ctx, NULL, &ts_value2, .show_value = false, .disabled = second_disabled,
                     .min_value = 0.0f, .max_value = 100.0f);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return changed;
}

static void ts_reset(WLX_Context *ctx) {
    test_ctx_init(ctx, 200, 120);
    ts_value = 50.0f;
    ts_value2 = 50.0f;
    ts_step = 0.0f;
    (void)ts_frame(ctx, 300, 300, WLX_KEY_NONE, false, true);
}

// Tab reaches the slider after the button, and each key moves the focused
// slider by its amount, returning true: arrows one step, PageUp/PageDown
// ten, Home/End to the ends. A key at an end moves nothing and returns
// false. Before the ring reaches it, its keys do nothing.
TEST(tab_reaches_slider_and_its_keys_move_it) {
    WLX_Context ctx;
    ts_reset(&ctx);
    (void)ts_frame(&ctx, 300, 300, WLX_KEY_TAB, false, true);     // ring: the button
    ASSERT_FALSE(ts_frame(&ctx, 300, 300, WLX_KEY_RIGHT, false, true));
    ASSERT_EQ_F(50.0f, ts_value, 0.0f);
    (void)ts_frame(&ctx, 300, 300, WLX_KEY_TAB, false, true);     // ring: the slider
    ASSERT_TRUE(wlx_focused_id(&ctx) != 0);

    struct { WLX_Key_Code key; float expect; } seq[] = {
        { WLX_KEY_RIGHT, 51.0f }, { WLX_KEY_UP, 52.0f }, { WLX_KEY_LEFT, 51.0f },
        { WLX_KEY_DOWN, 50.0f }, { WLX_KEY_PAGE_UP, 60.0f }, { WLX_KEY_PAGE_DOWN, 50.0f },
        { WLX_KEY_END, 100.0f }, { WLX_KEY_HOME, 0.0f },
    };
    for (size_t i = 0; i < sizeof seq / sizeof seq[0]; i++) {
        ASSERT_TRUE(ts_frame(&ctx, 300, 300, seq[i].key, false, true));
        ASSERT_EQ_F(seq[i].expect, ts_value, 1e-4f);
    }
    ASSERT_FALSE(ts_frame(&ctx, 300, 300, WLX_KEY_LEFT, false, true));   // at min
    ASSERT_EQ_F(0.0f, ts_value, 0.0f);

    ts_step = 5.0f;                                               // an explicit step
    ASSERT_TRUE(ts_frame(&ctx, 300, 300, WLX_KEY_RIGHT, false, true));
    ASSERT_EQ_F(5.0f, ts_value, 1e-4f);
    ASSERT_TRUE(ts_frame(&ctx, 300, 300, WLX_KEY_PAGE_UP, false, true));
    ASSERT_EQ_F(55.0f, ts_value, 1e-4f);
    wlx_context_destroy(&ctx);
}

// Hovering a slider that does not hold the ring: its keys move nothing.
TEST(hovered_slider_ignores_keys) {
    WLX_Context ctx;
    ts_reset(&ctx);
    (void)ts_frame(&ctx, 100, 60, WLX_KEY_NONE, false, true);     // hover settles
    ASSERT_FALSE(ts_frame(&ctx, 100, 60, WLX_KEY_RIGHT, false, true));
    ASSERT_FALSE(ts_frame(&ctx, 100, 60, WLX_KEY_END, false, true));
    ASSERT_EQ_F(50.0f, ts_value, 0.0f);
    ASSERT_EQ_ID(0, wlx_focused_id(&ctx));
    wlx_context_destroy(&ctx);
}

// A disabled slider is not a stop: from the enabled slider, Tab wraps to
// the button, which then activates on Enter.
TEST(tab_skips_disabled_slider) {
    WLX_Context ctx;
    ts_reset(&ctx);
    (void)ts_frame(&ctx, 300, 300, WLX_KEY_TAB, false, true);     // the button
    (void)ts_frame(&ctx, 300, 300, WLX_KEY_TAB, false, true);     // the slider
    (void)ts_frame(&ctx, 300, 300, WLX_KEY_TAB, false, true);     // skips the disabled one
    (void)ts_frame(&ctx, 300, 300, WLX_KEY_ENTER, false, true);
    ASSERT_TRUE(ts_button_clicked);
    ASSERT_FALSE(ts_frame(&ctx, 300, 300, WLX_KEY_RIGHT, false, true));
    ASSERT_EQ_F(50.0f, ts_value2, 0.0f);
    wlx_context_destroy(&ctx);
}

// A held key repeats: each repeat moves the focused slider one more step.
TEST(held_key_repeats_on_a_focused_slider) {
    WLX_Context ctx;
    ts_reset(&ctx);
    (void)ts_frame(&ctx, 300, 300, WLX_KEY_TAB, false, true);
    (void)ts_frame(&ctx, 300, 300, WLX_KEY_TAB, false, true);     // the slider
    ASSERT_TRUE(ts_frame(&ctx, 300, 300, WLX_KEY_RIGHT, false, true));
    for (int i = 0; i < 3; i++) ASSERT_TRUE(ts_frame(&ctx, 300, 300, WLX_KEY_RIGHT, true, true));
    ASSERT_EQ_F(54.0f, ts_value, 1e-4f);
    wlx_context_destroy(&ctx);
}

SUITE(tab_traversal) {
    RUN_TEST(tab_walks_declaration_order_and_wraps);
    RUN_TEST(shift_tab_walks_backward_and_wraps);
    RUN_TEST(tab_skips_disabled_widget);
    RUN_TEST(held_tab_repeats_walk_the_ring);
    RUN_TEST(tab_continues_from_mouse_focused_field);
    RUN_TEST(focused_button_activates_on_enter_and_space);
    RUN_TEST(ring_keeps_enter_and_space_from_the_hovered_button);
    RUN_TEST(enter_that_blurs_field_does_not_activate_next_stop);
    RUN_TEST(escape_clears_ring_when_nothing_active);
    RUN_TEST(pointer_press_clears_ring);
    RUN_TEST(focused_widget_disappearing_is_collected);
    RUN_TEST(overlay_open_ring_cycles_top_layer_only);
    RUN_TEST(focused_editor_keeps_tab_as_insert);
    RUN_TEST(tab_into_editor_does_not_insert);
    RUN_TEST(focus_ring_drawn_around_focused_widget_only);
    RUN_TEST(focus_ring_gone_after_press_or_escape);
    RUN_TEST(focus_ring_follows_top_layer_in_retained_mode);
    RUN_TEST(focus_next_stop_forward_and_wrap);
    RUN_TEST(focus_next_stop_backward_and_wrap);
    RUN_TEST(focus_next_stop_start_not_on_ring);
    RUN_TEST(focus_next_stop_top_layer_only);
    RUN_TEST(focus_next_stop_ring_of_one_returns_itself);
    RUN_TEST(focus_next_stop_none_focusable_returns_zero);
    RUN_TEST(press_outside_field_clears_tab_claim);
    RUN_TEST(focus_ring_wraps_editor_including_gutter);
    RUN_TEST(focus_ring_wraps_the_whole_slider);
    RUN_TEST(tab_skips_fully_clipped_stop);
    RUN_TEST(focus_ring_clamped_to_clip);
    RUN_TEST(press_with_shift_tab_keeps_the_pressed_field);
    RUN_TEST(press_on_the_focused_field_with_tab_keeps_it_without_edges);
    RUN_TEST(press_on_nothing_with_tab_leaves_no_ring);
    RUN_TEST(press_on_a_field_with_shift_tab_leaves_no_ring_elsewhere);
    RUN_TEST(press_on_an_unfocused_editor_with_tab_consumes_it);
    RUN_TEST(press_on_the_focused_editor_with_tab_inserts_it);
    RUN_TEST(tab_to_a_field_leaves_a_held_press_alone);
    RUN_TEST(tab_to_a_button_moves_the_ring_during_a_drag);
    RUN_TEST(tab_reaches_slider_and_its_keys_move_it);
    RUN_TEST(hovered_slider_ignores_keys);
    RUN_TEST(tab_skips_disabled_slider);
    RUN_TEST(held_key_repeats_on_a_focused_slider);
}
