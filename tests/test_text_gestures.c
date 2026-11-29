// test_text_gestures.c - the scroll gestures of the text widgets: a
// scrollbar thumb takes a press only where the pointer belongs to it (not
// through an overlay on a higher layer, not where a container clips the
// thumb out of view), on the inputbox's bar and both editor bars; a held
// thumb keeps the view while the user types; and a drag-select that ends
// with a blur stops its auto-scroll, so the view follows the caret again.
// The shapes are the single-line inputbox, the textarea, and the linear
// and wrapped editors.
//
// Geometry model (mock backend): char width = font_size/2, line height =
// font_size. Every widget here has content_padding 4, border 0 and
// font_size 10, so its scrollbar track is its rect inset by 4 and the bar
// is the theme's 10 px.
// Included from test_main.c (single TU build).
#ifndef WOLLIX_H_
#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#endif
#ifndef TESTS_H_
#include "tests.h"
#endif
#ifndef TEST_MOCK_BACKEND_H_
#include "test_mock_backend.h"
#endif

// ============================================================================
// Fixture
// ============================================================================

#define TG_TEN_LINES "l0\nl1\nl2\nl3\nl4\nl5\nl6\nl7\nl8\nl9"

// A multiline inputbox, called from one source line so every frame
// addresses the same widget.
static void tg_textarea(WLX_Context *ctx, char *buf, size_t cap) {
    (void)wlx_inputbox_impl(ctx, NULL, buf, cap,
        wlx_default_inputbox_opt(.content_padding = 4, .font_size = 10,
            .border_width = 0, .multiline = true),
        __FILE__, __LINE__);
}

static void tg_editor(WLX_Context *ctx, char *buf, size_t cap, size_t *len) {
    (void)wlx_editor_impl(ctx, NULL, buf, cap, len,
        wlx_default_editor_opt(.content_padding = 4, .font_size = 10,
            .border_width = 0),
        __FILE__, __LINE__);
}

// An overlay holding one button over `rect`, on the layer above the base.
static void tg_overlay_button(WLX_Context *ctx, const WLX_Rect *rect) {
    if (rect == NULL) return;
    wlx_overlay_begin(ctx, 1, *rect);
    wlx_button(ctx, "over");
    wlx_overlay_end(ctx);
}

// Each test runs one text widget, so the one state entry of its size is
// that widget's state.
static void *tg_state_of_size(WLX_Context *ctx, size_t size) {
    for (size_t i = 0; i < ctx->states.capacity; i++) {
        WLX_State_Map_Slot *slot = &ctx->states.slots[i];
        if (slot->id != 0 && slot->data_size == size) return slot->data;
    }
    return NULL;
}

// ============================================================================
// Thumb press arbitration
// ============================================================================

// One frame: a textarea filling a 400x60 window, optionally under an
// overlay button. Ten 10 px lines in a 52 px band scroll by up to 48; at
// scroll 0 the thumb spans x 386..396, y 4..31.
static void tg_textarea_frame(WLX_Context *ctx, char *buf, size_t cap,
                              const WLX_Rect *overlay, int mx, int my,
                              bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    tg_textarea(ctx, buf, cap);
    tg_overlay_button(ctx, overlay);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

// Press the textarea's thumb and drag it past the track's end. Returns the
// scroll the drag leaves; *out_took says whether the press started the
// gesture.
static float tg_textarea_thumb_drag(const WLX_Rect *overlay, bool *out_took) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 60);
    char buf[128] = TG_TEN_LINES;
    // The first frame records the candidates the press is arbitrated with.
    tg_textarea_frame(&ctx, buf, sizeof(buf), overlay, 200, 30, false, false);
    tg_textarea_frame(&ctx, buf, sizeof(buf), overlay, 390, 10, true, true);
    WLX_Inputbox_State *st = (WLX_Inputbox_State *)tg_state_of_size(&ctx,
        sizeof(WLX_Inputbox_State));
    *out_took = st != NULL && st->caret.vbar.active;
    tg_textarea_frame(&ctx, buf, sizeof(buf), overlay, 390, 100, true, false);
    float scroll = st != NULL ? st->scroll_y : -1.0f;
    tg_textarea_frame(&ctx, buf, sizeof(buf), overlay, 390, 100, false, false);
    wlx_context_destroy(&ctx);
    return scroll;
}

TEST(text_gestures_textarea_thumb_under_an_overlay_takes_no_press) {
    bool took = false;
    float scroll = tg_textarea_thumb_drag(NULL, &took);
    ASSERT_TRUE(took);
    ASSERT_EQ_F(48.0f, scroll, 0.01f);

    // An overlay button over the bar strip owns the press: the field under
    // it neither starts a drag nor scrolls.
    WLX_Rect strip = { 380, 0, 20, 60 };
    scroll = tg_textarea_thumb_drag(&strip, &took);
    ASSERT_FALSE(took);
    ASSERT_EQ_F(0.0f, scroll, 0.01f);
}

// One frame in a 400x200 window: a scroll panel panel_h tall (no scrollbar
// of its own) whose 120 px content is a 60 px widget and then the textarea,
// over a filler widget. At panel_h 50 the textarea (y 60..120, thumb y
// 64..91 at scroll 0) lies below the viewport, over the filler.
static void tg_clipped_frame(WLX_Context *ctx, char *buf, size_t cap,
                             float panel_h, int mx, int my, bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    wlx_layout_begin(ctx, 2, WLX_VERT, .padding = 0, .gap = 0,
        .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(panel_h), WLX_SLOT_FLEX(1) });
    wlx_scroll_panel_begin(ctx, 120, .padding = 0, .show_scrollbar = false);
    wlx_layout_begin(ctx, 2, WLX_VERT, .padding = 0, .gap = 0);
    wlx_widget(ctx);
    tg_textarea(ctx, buf, cap);
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_widget(ctx);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

static float tg_clipped_thumb_drag(float panel_h, bool *out_took) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 200);
    char buf[128] = TG_TEN_LINES;
    tg_clipped_frame(&ctx, buf, sizeof(buf), panel_h, 200, 150, false, false);
    tg_clipped_frame(&ctx, buf, sizeof(buf), panel_h, 390, 70, true, true);
    WLX_Inputbox_State *st = (WLX_Inputbox_State *)tg_state_of_size(&ctx,
        sizeof(WLX_Inputbox_State));
    *out_took = st != NULL && st->caret.vbar.active;
    tg_clipped_frame(&ctx, buf, sizeof(buf), panel_h, 390, 160, true, false);
    float scroll = st != NULL ? st->scroll_y : -1.0f;
    tg_clipped_frame(&ctx, buf, sizeof(buf), panel_h, 390, 160, false, false);
    wlx_context_destroy(&ctx);
    return scroll;
}

TEST(text_gestures_thumb_clipped_out_of_view_takes_no_press) {
    // A 150 px panel shows the whole textarea: the press drags its thumb.
    bool took = false;
    float scroll = tg_clipped_thumb_drag(150.0f, &took);
    ASSERT_TRUE(took);
    ASSERT_EQ_F(48.0f, scroll, 0.01f);

    // A 50 px panel clips the textarea out of view: the same press lands
    // on the filler below the panel, not on the hidden thumb.
    scroll = tg_clipped_thumb_drag(50.0f, &took);
    ASSERT_FALSE(took);
    ASSERT_EQ_F(0.0f, scroll, 0.01f);
}

// One frame: an editor filling a 400x100 window, optionally under an
// overlay button. Its document is one 200-character line (1000 px) and 39
// short lines, so both bars show. At scroll 0 the vertical thumb holds
// (391, 10) and the horizontal one, along the bottom strip, (16, 91).
static void tg_editor_frame(WLX_Context *ctx, char *buf, size_t cap, size_t *len,
                            const WLX_Rect *overlay, int mx, int my,
                            bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    tg_editor(ctx, buf, cap, len);
    tg_overlay_button(ctx, overlay);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

static size_t tg_fill_editor_doc(char *buf, size_t cap) {
    memset(buf, 'a', 200);
    size_t off = 200;
    for (int i = 1; i < 40 && off + 5 < cap; i++)
        off += (size_t)snprintf(buf + off, cap - off, "\nl%02d", i);
    return off;
}

// Press one editor thumb and drag it 200 px along its axis. Returns the
// view's movement on that axis (lines for the vertical bar, pixels for the
// horizontal one); *out_took says whether the press started the gesture.
static float tg_editor_thumb_drag(const WLX_Rect *overlay, bool vertical, bool *out_took) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 100);
    char buf[512];
    size_t len = tg_fill_editor_doc(buf, sizeof(buf));
    int px = vertical ? 391 : 16, py = vertical ? 10 : 91;
    int dx = vertical ? 0 : 200, dy = vertical ? 200 : 0;
    tg_editor_frame(&ctx, buf, sizeof(buf), &len, overlay, 200, 50, false, false);
    tg_editor_frame(&ctx, buf, sizeof(buf), &len, overlay, 200, 50, false, false);
    tg_editor_frame(&ctx, buf, sizeof(buf), &len, overlay, px, py, true, true);
    WLX_Editor_State *st = (WLX_Editor_State *)tg_state_of_size(&ctx,
        sizeof(WLX_Editor_State));
    *out_took = st != NULL && (vertical ? st->caret.vbar.active : st->hbar.active);
    tg_editor_frame(&ctx, buf, sizeof(buf), &len, overlay, px + dx, py + dy, true, false);
    float moved = st == NULL ? -1.0f
        : vertical ? (float)st->first_line + st->y_frac : st->scroll_x;
    tg_editor_frame(&ctx, buf, sizeof(buf), &len, overlay, px + dx, py + dy, false, false);
    wlx_context_destroy(&ctx);
    return moved;
}

TEST(text_gestures_editor_thumbs_under_an_overlay_take_no_press) {
    WLX_Rect right_strip = { 380, 0, 20, 100 };
    WLX_Rect bottom_strip = { 0, 80, 380, 20 };
    bool took = false;

    ASSERT_TRUE(tg_editor_thumb_drag(NULL, true, &took) > 1.0f);
    ASSERT_TRUE(took);
    ASSERT_EQ_F(0.0f, tg_editor_thumb_drag(&right_strip, true, &took), 0.0f);
    ASSERT_FALSE(took);

    ASSERT_TRUE(tg_editor_thumb_drag(NULL, false, &took) > 50.0f);
    ASSERT_TRUE(took);
    ASSERT_EQ_F(0.0f, tg_editor_thumb_drag(&bottom_strip, false, &took), 0.0f);
    ASSERT_FALSE(took);
}

// ============================================================================
// A gesture holds the view
// ============================================================================

// The four text shapes. The single-line inputbox has no thumb; the textarea
// and both editors have a vertical one, and the linear editor a horizontal
// one as well.
typedef enum { TG_INPUTBOX, TG_TEXTAREA, TG_EDITOR, TG_EDITOR_WRAP } TG_Shape;

typedef struct {
    TG_Shape shape;
    char buf[512];
    size_t len;
} TG_Field;

// One frame's input: the pointer, at most one pressed key, the modifiers and
// typed text.
typedef struct {
    int mx, my;
    bool down, clicked;
    WLX_Key_Code key;   // WLX_KEY_NONE: no key
    uint32_t mods;
    const char *text;
} TG_Input;

static void tg_shape_widget(WLX_Context *ctx, TG_Field *fl) {
    switch (fl->shape) {
    case TG_INPUTBOX:
        (void)wlx_inputbox_impl(ctx, NULL, fl->buf, sizeof(fl->buf),
            wlx_default_inputbox_opt(.content_padding = 4, .font_size = 10,
                .border_width = 0),
            __FILE__, __LINE__);
        break;
    case TG_TEXTAREA:
        tg_textarea(ctx, fl->buf, sizeof(fl->buf));
        break;
    case TG_EDITOR:
        tg_editor(ctx, fl->buf, sizeof(fl->buf), &fl->len);
        break;
    case TG_EDITOR_WRAP:
        (void)wlx_editor_impl(ctx, NULL, fl->buf, sizeof(fl->buf), &fl->len,
            wlx_default_editor_opt(.content_padding = 4, .font_size = 10,
                .border_width = 0, .wrap = true),
            __FILE__, __LINE__);
        break;
    }
}

static void tg_shape_frame(WLX_Context *ctx, TG_Field *fl, TG_Input in) {
    bool keys[WLX_KEY_COUNT] = {0};
    if (in.key != WLX_KEY_NONE) keys[in.key] = true;
    test_frame_begin_full(ctx, in.mx, in.my, in.down, in.clicked, in.down, 0.0f,
                          NULL, keys, NULL, in.mods, in.text);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    tg_shape_widget(ctx, fl);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

static WLX_Text_Edit_State *tg_shape_caret(WLX_Context *ctx, const TG_Field *fl) {
    if (fl->shape == TG_INPUTBOX || fl->shape == TG_TEXTAREA) {
        WLX_Inputbox_State *st = (WLX_Inputbox_State *)tg_state_of_size(ctx,
            sizeof(WLX_Inputbox_State));
        return st != NULL ? &st->caret : NULL;
    }
    WLX_Editor_State *st = (WLX_Editor_State *)tg_state_of_size(ctx, sizeof(WLX_Editor_State));
    return st != NULL ? &st->caret : NULL;
}

// The view's position on one axis: the inputbox's pixel scroll, the
// editor's anchor in lines (vertical) or pixels (horizontal).
static float tg_shape_view(WLX_Context *ctx, const TG_Field *fl, bool vertical) {
    if (fl->shape == TG_INPUTBOX || fl->shape == TG_TEXTAREA) {
        WLX_Inputbox_State *st = (WLX_Inputbox_State *)tg_state_of_size(ctx,
            sizeof(WLX_Inputbox_State));
        if (st == NULL) return -1.0f;
        return vertical ? st->scroll_y : st->scroll_x;
    }
    WLX_Editor_State *st = (WLX_Editor_State *)tg_state_of_size(ctx, sizeof(WLX_Editor_State));
    if (st == NULL) return -1.0f;
    return vertical ? (float)st->first_line + st->y_frac : st->scroll_x;
}

// Window and document per shape: the textarea is the 400x60 ten-line field
// above; the editors are 400x100 over the long-line document; the inputbox
// is one 120-character row (600 px) in a 400x30 window.
static void tg_shape_init(WLX_Context *ctx, TG_Field *fl, TG_Shape shape) {
    memset(fl, 0, sizeof(*fl));
    fl->shape = shape;
    switch (shape) {
    case TG_INPUTBOX:
        test_ctx_init(ctx, 400, 30);
        memset(fl->buf, 'a', 120);
        fl->len = 120;
        break;
    case TG_TEXTAREA:
        test_ctx_init(ctx, 400, 60);
        memcpy(fl->buf, TG_TEN_LINES, sizeof(TG_TEN_LINES));
        fl->len = sizeof(TG_TEN_LINES) - 1;
        break;
    case TG_EDITOR:
    case TG_EDITOR_WRAP:
        test_ctx_init(ctx, 400, 100);
        fl->len = tg_fill_editor_doc(fl->buf, sizeof(fl->buf));
        break;
    }
}

#define TG_IN(...) ((TG_Input){ .key = WLX_KEY_NONE, __VA_ARGS__ })

// Focus a field with a click at (cx, cy), drag one of its thumbs from
// (px, py) by (dx, dy), then type one character while the thumb is held.
// Returns the view before and after the typed frame on the drag's axis.
static void tg_type_with_thumb_held(TG_Shape shape, int cx, int cy, int px, int py,
                                    int dx, int dy, float *out_before, float *out_after) {
    WLX_Context ctx;
    TG_Field fl;
    tg_shape_init(&ctx, &fl, shape);
    bool vertical = dy != 0;
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = cx, .my = cy));
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = cx, .my = cy));
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = cx, .my = cy, .down = true, .clicked = true));
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = cx, .my = cy));
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = px, .my = py, .down = true, .clicked = true));
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = px + dx, .my = py + dy, .down = true));
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = px + dx, .my = py + dy, .down = true));
    *out_before = tg_shape_view(&ctx, &fl, vertical);
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = px + dx, .my = py + dy, .down = true, .text = "x"));
    *out_after = tg_shape_view(&ctx, &fl, vertical);
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = px + dx, .my = py + dy));
    wlx_context_destroy(&ctx);
}

TEST(text_gestures_typing_with_the_vertical_thumb_held_keeps_the_view) {
    // Each field is focused near its top, so once the thumb has dragged
    // the view to the end the caret line is out of view; the typed frame
    // must not pull the view back to it.
    float before = 0.0f, after = 0.0f;
    tg_type_with_thumb_held(TG_TEXTAREA, 100, 20, 390, 10, 0, 200, &before, &after);
    ASSERT_EQ_F(48.0f, before, 0.01f);
    ASSERT_EQ_F(before, after, 0.0f);

    tg_type_with_thumb_held(TG_EDITOR, 100, 20, 391, 10, 0, 200, &before, &after);
    ASSERT_TRUE(before > 20.0f);
    ASSERT_EQ_F(before, after, 0.0f);

    tg_type_with_thumb_held(TG_EDITOR_WRAP, 100, 20, 391, 10, 0, 200, &before, &after);
    ASSERT_TRUE(before > 20.0f);
    ASSERT_EQ_F(before, after, 0.0f);
}

TEST(text_gestures_typing_with_the_horizontal_thumb_held_keeps_the_view) {
    float before = 0.0f, after = 0.0f;
    tg_type_with_thumb_held(TG_EDITOR, 30, 19, 16, 91, 200, 0, &before, &after);
    ASSERT_TRUE(before > 50.0f);
    ASSERT_EQ_F(before, after, 0.0f);
}

// Drag a selection from (cx, cy) to (ox, oy), past the band edge, until the
// view auto-scrolls; press Escape with the button still held (the field
// blurs), release, Tab back, then jump to the document start. The caret and
// the view must agree: the view returns to its start.
static void tg_escape_mid_drag_scroll(TG_Shape shape, int cx, int cy, int ox, int oy,
                                      bool vertical, float *out_scrolled,
                                      float *out_after_jump, bool *out_drag_scrolling) {
    WLX_Context ctx;
    TG_Field fl;
    tg_shape_init(&ctx, &fl, shape);
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = cx, .my = cy));
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = cx, .my = cy));
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = cx, .my = cy, .down = true, .clicked = true));
    for (int f = 0; f < 6; f++)
        tg_shape_frame(&ctx, &fl, TG_IN(.mx = ox, .my = oy, .down = true));
    *out_scrolled = tg_shape_view(&ctx, &fl, vertical);
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = ox, .my = oy, .down = true, .key = WLX_KEY_ESCAPE));
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = ox, .my = oy));
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = ox, .my = oy, .key = WLX_KEY_TAB));
    tg_shape_frame(&ctx, &fl, TG_IN(.mx = ox, .my = oy, .key = WLX_KEY_HOME,
                                    .mods = test_command_mod()));
    *out_after_jump = tg_shape_view(&ctx, &fl, vertical);
    WLX_Text_Edit_State *caret = tg_shape_caret(&ctx, &fl);
    *out_drag_scrolling = caret == NULL || caret->drag_scrolling;
    wlx_context_destroy(&ctx);
}

TEST(text_gestures_escape_mid_drag_scroll_leaves_the_view_free) {
    float scrolled = 0.0f, after = 0.0f;
    bool drag_scrolling = true;

    // The single-line inputbox drags past its right edge.
    tg_escape_mid_drag_scroll(TG_INPUTBOX, 100, 15, 450, 15, false,
                              &scrolled, &after, &drag_scrolling);
    ASSERT_TRUE(scrolled > 0.0f);
    ASSERT_FALSE(drag_scrolling);
    ASSERT_EQ_F(0.0f, after, 0.0f);

    tg_escape_mid_drag_scroll(TG_TEXTAREA, 100, 20, 100, 90, true,
                              &scrolled, &after, &drag_scrolling);
    ASSERT_TRUE(scrolled > 0.0f);
    ASSERT_FALSE(drag_scrolling);
    ASSERT_EQ_F(0.0f, after, 0.0f);

    tg_escape_mid_drag_scroll(TG_EDITOR, 100, 50, 100, 150, true,
                              &scrolled, &after, &drag_scrolling);
    ASSERT_TRUE(scrolled > 0.0f);
    ASSERT_FALSE(drag_scrolling);
    ASSERT_EQ_F(0.0f, after, 0.0f);

    tg_escape_mid_drag_scroll(TG_EDITOR_WRAP, 100, 50, 100, 150, true,
                              &scrolled, &after, &drag_scrolling);
    ASSERT_TRUE(scrolled > 0.0f);
    ASSERT_FALSE(drag_scrolling);
    ASSERT_EQ_F(0.0f, after, 0.0f);
}

SUITE(text_gestures) {
    RUN_TEST(text_gestures_textarea_thumb_under_an_overlay_takes_no_press);
    RUN_TEST(text_gestures_thumb_clipped_out_of_view_takes_no_press);
    RUN_TEST(text_gestures_editor_thumbs_under_an_overlay_take_no_press);
    RUN_TEST(text_gestures_typing_with_the_vertical_thumb_held_keeps_the_view);
    RUN_TEST(text_gestures_typing_with_the_horizontal_thumb_held_keeps_the_view);
    RUN_TEST(text_gestures_escape_mid_drag_scroll_leaves_the_view_free);
}
