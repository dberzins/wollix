// test_text_gestures.c - the scroll gestures of the text widgets: a
// scrollbar thumb takes a press only where the pointer belongs to it (not
// through an overlay on a higher layer, not where a container clips the
// thumb out of view), on the inputbox's bar and both editor bars.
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

SUITE(text_gestures) {
    RUN_TEST(text_gestures_textarea_thumb_under_an_overlay_takes_no_press);
    RUN_TEST(text_gestures_thumb_clipped_out_of_view_takes_no_press);
    RUN_TEST(text_gestures_editor_thumbs_under_an_overlay_take_no_press);
}
