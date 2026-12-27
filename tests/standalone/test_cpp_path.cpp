// test_cpp_path.cpp - the documented C++ path, compiled as C++11 and linked
// against the implementation compiled as C11 in its own translation unit
// (test_defaults_once_impl.c). Exercises: the headers' C linkage guards,
// every option struct's wlx_<x>_opt_defaults() (through the registry) and
// options with assigned fields, the _impl struct-form entries (the three
// auto begins among them), the v0.9 entries (the v1 shim, the content
// scale, the composition reads, the style transform, the error channel and
// state pruning), the C++ spellings of the literal helper macros
// (WLX_TEXT_STYLE_DEFAULT among them), and a layout with a named sizes
// array in place of WLX_SIZES. Built with -pedantic-errors, so a public
// literal macro without its C++ spelling fails to compile here. Returns non-zero
// on the first failed check.

#include "wollix.h"
#include "wollix_editor.h"
#include "test_mock_backend.h"
#include "option_structs.h"

// The C headers on purpose: this is a C++ caller of a C library and needs
// nothing from the C++ standard library.
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond) do { \
    g_checks++; \
    if (!(cond)) { \
        fprintf(stderr, "test_cpp_path: %s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
        g_failures++; \
    } \
} while (0)

// Every literal helper macro, with int arguments where C++11 narrowing rules
// would reject a bare aggregate, plus a colour from ints.
static void check_literals(void) {
    int lo = 10, hi = 200, px = 44, w = 1, pct = 50, p = 75;
    WLX_Slot_Size s[] = {
        WLX_SLOT_AUTO, WLX_SLOT_PX(px), WLX_SLOT_PCT(pct), WLX_SLOT_FLEX(w),
        WLX_SLOT_PX_MINMAX(px, lo, hi), WLX_SLOT_FLEX_MIN(w, lo), WLX_SLOT_FLEX_MAX(w, hi),
        WLX_SLOT_FLEX_MINMAX(w, lo, hi), WLX_SLOT_AUTO_MIN(lo), WLX_SLOT_AUTO_MAX(hi),
        WLX_SLOT_AUTO_MINMAX(lo, hi), WLX_SLOT_PCT_MINMAX(pct, lo, hi),
        WLX_SLOT_FILL, WLX_SLOT_FILL_PCT(p), WLX_SLOT_FILL_MIN(lo), WLX_SLOT_FILL_MAX(hi),
        WLX_SLOT_FILL_MINMAX(lo, hi), WLX_SLOT_CONTENT, WLX_SLOT_CONTENT_MIN(lo),
        WLX_SLOT_CONTENT_MAX(hi), WLX_SLOT_CONTENT_MINMAX(lo, hi), WLX_SLOT_PX(44.5),
    };
    CHECK(sizeof(s) / sizeof(s[0]) == 22);
    CHECK(s[1].kind == WLX_SIZE_PIXELS && s[1].value == 44.0f);
    CHECK(s[4].min == 10.0f && s[4].max == 200.0f);
    CHECK(s[13].kind == WLX_SIZE_FILL && s[13].value == 0.75f);
    CHECK(s[21].value == 44.5f);

    int r = 255, a = 128;
    WLX_Color c = WLX_RGBA(r, 0, 0, a);
    WLX_Color k = WLX_BLACK;
    CHECK(c.r == 255 && c.g == 0 && c.a == 128);
    CHECK(k.a == 255);

    WLX_Text_Style ts = WLX_TEXT_STYLE_DEFAULT;
    CHECK(ts.font == WLX_FONT_DEFAULT && ts.font_size == 0 && ts.color.a == 0 && ts.spacing == 0);
}

// Defaults functions return the defaults, not zeros, and say so.
static void check_defaults(void) {
    WLX_Button_Opt bo = wlx_button_opt_defaults();
    CHECK(bo.from_defaults);
    CHECK(bo.wrap);
    CHECK(bo.span == 1);
    CHECK(bo.width == WLX_UNSET);

    WLX_Layout_Opt lo = wlx_layout_opt_defaults();
    CHECK(lo.from_defaults);

    WLX_Editor_Opt eo = wlx_editor_opt_defaults();
    CHECK(eo.from_defaults);

    WLX_Button_Opt copy = bo;
    copy.content_align = WLX_CENTER;
    CHECK(copy.from_defaults && copy.content_align == WLX_CENTER);
    CHECK(!copy.disabled && !copy.take_focus);

    // Every defaults function, through the registry.
#define G(group)
#define X(name, type, groups) { type o = wlx_##name##_opt_defaults(); CHECK(o.from_defaults); }
    OPTION_STRUCTS(X)
#undef X
#undef G
}

// The v0.9 entries, each called from C++ once.
static int g_errors_seen = 0;
static void count_error(const WLX_Error *err, void *user) {
    (void)err;
    (*(int *)user)++;
}
static WLX_Color count_back(const WLX_Text_Span_Query *q, size_t *span_end, void *user) {
    (*(int *)user)++;
    *span_end = q->line_next;
    WLX_Color color = { 200, 160, 0, 110 };
    return color;
}
static WLX_Text_Style count_transform(WLX_Text_Style style, void *user) {
    (*(int *)user)++;
    return style;
}

// A field asks for the focus through its assigned option and has it a frame
// later.
static void check_take_focus(void) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char text[16] = "";
    bool focused = false;
    for (int frame = 0; frame < 3; frame++) {
        test_frame_begin(&ctx, 390, 290, false, false);
        wlx_layout_begin_impl(&ctx, 1, WLX_VERT, wlx_layout_opt_defaults(), __FILE__, __LINE__);
        WLX_Inputbox_Opt io = wlx_inputbox_opt_defaults();
        io.take_focus = frame == 1;
        io.out_focused = &focused;
        wlx_inputbox_impl(&ctx, NULL, text, sizeof(text), io, __FILE__, __LINE__);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        CHECK(focused == (frame == 2));
    }
    wlx_context_destroy(&ctx);
}

static void check_v09_entries(void) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    int transforms = 0;
    wlx_set_style_transform(&ctx, count_transform, &transforms);
    wlx_set_error_handler(&ctx, count_error, &g_errors_seen);
    test_frame_begin(&ctx, 0, 0, false, false);
    WLX_Layout_Opt lo = wlx_layout_opt_defaults();
    wlx_layout_begin_impl(&ctx, 1, WLX_VERT, lo, __FILE__, __LINE__);
    wlx_label_impl(&ctx, "measured", wlx_label_opt_defaults(), __FILE__, __LINE__);
    wlx_layout_end(&ctx);
    wlx_layout_end(&ctx);   // one too many: reported, then ignored
    test_frame_end(&ctx);
    CHECK(transforms > 0);
    CHECK(g_errors_seen == 1 && wlx_error_count(&ctx) == 1);
    CHECK(wlx_content_scale(&ctx) == 1.0f);
    CHECK(!wlx_text_composing(&ctx));
    CHECK(!wlx_text_input_area(&ctx).active);
    // Frame demand: a context's first frame always asks for the next one,
    // and a request can only bring it sooner.
    CHECK(wlx_frame_delay(&ctx) == 0.0f);
    wlx_request_frame_after(&ctx, 1.0f);
    wlx_request_frame(&ctx);
    CHECK(wlx_frame_delay(&ctx) == 0.0f);
    (void)wlx_state_prune(&ctx, 1);
    wlx_set_style_transform(&ctx, NULL, NULL);
    wlx_set_error_handler(&ctx, NULL, NULL);
    wlx_context_destroy(&ctx);
}

// Both steppers through their own defaults, on both kinds of array, and the
// feedback of a frame in which the user did nothing.
static void check_steppers(void) {
    static const char *const fixed[] = { "a", "b" };
    const char *plain[] = { "a", "b", "c" };
    int first = 9, second = 1, number = 50;
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_frame_begin(&ctx, 390, 290, false, false);
    wlx_layout_begin_impl(&ctx, 3, WLX_VERT, wlx_layout_opt_defaults(), __FILE__, __LINE__);
    CHECK(wlx_stepper_impl(&ctx, "fixed", &first, fixed, 2, wlx_stepper_opt_defaults(), __FILE__, __LINE__));
    CHECK(!wlx_stepper_impl(&ctx, "plain", &second, plain, 3, wlx_stepper_opt_defaults(), __FILE__, __LINE__));
    WLX_Stepper_Opt so = wlx_stepper_int_opt_defaults();
    CHECK(so.max_value == 100 && so.step == 1 && !so.wrap_around);
    so.max_value = 20;
    CHECK(wlx_stepper_int_impl(&ctx, "number", &number, so, __FILE__, __LINE__));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    CHECK(first == 1 && second == 1 && number == 20);
    WLX_Feedback f = wlx_feedback(&ctx);
    CHECK(!f.focus_moved && !f.activated && !f.changed);
    wlx_context_destroy(&ctx);
}

// The six drawing functions, each from C++ once.
static void check_drawing(void) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);
    WLX_Rect r = { 10, 10, 100, 50 };
    WLX_Rect src = { 0, 0, 8, 8 };
    WLX_Texture texture = { 7, 8, 8 };
    size_t first = ctx.arena.commands.count;
    wlx_draw_rect(&ctx, r, WLX_WHITE);
    wlx_draw_rect_lines(&ctx, r, 2.0f, WLX_WHITE);
    wlx_draw_rect_rounded(&ctx, r, 0.5f, 8, WLX_WHITE);
    wlx_draw_rect_rounded_lines(&ctx, r, 0.5f, 8, 2.0f, WLX_WHITE);
    wlx_draw_line(&ctx, 10, 10, 110, 60, 2.0f, WLX_WHITE);
    wlx_draw_texture(&ctx, texture, src, r, WLX_WHITE);
    CHECK(ctx.arena.commands.count - first == 6);
    // Too long for its box: the text and the mark.
    WLX_Text_Style style = { WLX_FONT_DEFAULT, 10, WLX_WHITE, 0 };
    wlx_draw_text_in(&ctx, r, "longer than twenty bytes", style, WLX_LEFT, WLX_TEXT_OVERFLOW_ELLIPSIS);
    CHECK(ctx.arena.commands.count - first == 8);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// The three auto begins, struct form.
static void check_auto_begins(void) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);
    WLX_Layout_Opt lo = wlx_layout_opt_defaults();
    wlx_layout_begin_impl(&ctx, 3, WLX_VERT, lo, __FILE__, __LINE__);
    {
        wlx_layout_begin_auto_impl(&ctx, WLX_VERT, 20.0f, wlx_layout_opt_defaults(), __FILE__, __LINE__);
        wlx_label_impl(&ctx, "a", wlx_label_opt_defaults(), __FILE__, __LINE__);
        wlx_label_impl(&ctx, "b", wlx_label_opt_defaults(), __FILE__, __LINE__);
        wlx_layout_end(&ctx);

        wlx_grid_begin_auto_impl(&ctx, 2, 20.0f, wlx_grid_auto_opt_defaults(), __FILE__, __LINE__);
        for (int i = 0; i < 3; i++) wlx_label_impl(&ctx, "cell", wlx_label_opt_defaults(), __FILE__, __LINE__);
        wlx_layout_end(&ctx);

        wlx_grid_begin_auto_tile_impl(&ctx, 50.0f, 20.0f, wlx_grid_auto_opt_defaults(), __FILE__, __LINE__);
        for (int i = 0; i < 3; i++) wlx_label_impl(&ctx, "tile", wlx_label_opt_defaults(), __FILE__, __LINE__);
        wlx_layout_end(&ctx);
    }
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    CHECK(wlx_error_count(&ctx) == 0);
    CHECK(ctx.arena.commands.count > 0);
    wlx_context_destroy(&ctx);
}

// One frame on the mock backend through the struct-form entries.
static void check_frame(void) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    test_frame_begin(&ctx, 0, 0, false, false);

    // WLX_SIZES is C only; a C++ caller names the array.
    static const WLX_Slot_Size sizes[] = { WLX_SLOT_PX(44), WLX_SLOT_FLEX(1), WLX_SLOT_PX(120) };
    WLX_Layout_Opt lo = wlx_layout_opt_defaults();
    lo.sizes = sizes;
    lo.padding = 4;
    wlx_layout_begin_impl(&ctx, 3, WLX_VERT, lo, __FILE__, __LINE__);
    {
        WLX_Button_Opt bo = wlx_button_opt_defaults();
        bo.content_align = WLX_CENTER;
        bo.slot_align = WLX_CENTER;
        bo.border_width = 0;
        bo.width = 160;
        (void)wlx_button_impl(&ctx, "OK", bo, __FILE__, __LINE__);

        WLX_Panel_Opt po = wlx_panel_opt_defaults();
        po.title = "Panel";
        wlx_panel_begin_impl(&ctx, po, __FILE__, __LINE__);
        {
            WLX_Label_Opt la = wlx_label_opt_defaults();
            la.font_size = 13;
            la.content_align = WLX_LEFT;
            wlx_label_impl(&ctx, "Label", la, __FILE__, __LINE__);

            char text[64] = "typed";
            WLX_Inputbox_Opt io = wlx_inputbox_opt_defaults();
            io.content_padding = 6;
            (void)wlx_inputbox_impl(&ctx, "Name", text, sizeof(text), io, __FILE__, __LINE__);
        }
        wlx_panel_end(&ctx);

        WLX_Scroll_Panel_Opt so = wlx_scroll_panel_opt_defaults();
        so.padding = 0;
        wlx_scroll_panel_begin_impl(&ctx, 400.0f, so, __FILE__, __LINE__);
        {
            char doc[256] = "editor text\nsecond line\n";
            size_t len = strlen(doc);
            WLX_Editor_Opt eo = wlx_editor_opt_defaults();
            eo.wrap = true;
            WLX_Editor_View view = WLX_Editor_View();
            WLX_Editor_Request request = WLX_Editor_Request();
            request.select = true;
            request.anchor = 12;
            request.cursor = 18;
            request.reveal = WLX_EDITOR_REVEAL_NEAREST;
            request.offset = 12;
            request.offset_end = 18;
            eo.out_view = &view;
            eo.request = &request;
            int backs = 0;
            eo.span_back_color = count_back;
            eo.span_back_color_user = &backs;
            (void)wlx_editor_impl(&ctx, "doc", doc, sizeof(doc), &len, eo, __FILE__, __LINE__);
            CHECK(view.anchor == 12 && view.cursor == 18);
            CHECK(view.line == 1 && view.line_start == 12 && view.line_count == 3);
            CHECK(!request.select && request.reveal == WLX_EDITOR_REVEAL_NONE
                && request.offset_end == 0);
            CHECK(backs == 2);
        }
        wlx_scroll_panel_end(&ctx);
    }
    wlx_layout_end(&ctx);

    test_frame_end(&ctx);
    CHECK(ctx.arena.commands.count > 0);
    wlx_context_destroy(&ctx);
}

int main(void) {
    check_literals();
    check_defaults();
    check_v09_entries();
    check_take_focus();
    check_auto_begins();
    check_steppers();
    check_drawing();
    check_frame();
    if (g_failures == 0) {
        printf("test_cpp_path: OK (C++11 caller over a C11 implementation, %d checks)\n", g_checks);
        return 0;
    }
    fprintf(stderr, "test_cpp_path: %d check(s) failed\n", g_failures);
    return 1;
}
