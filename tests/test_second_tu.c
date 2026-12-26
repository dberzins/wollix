// test_second_tu.c - a second translation unit of the test runner. It
// includes wollix.h without WOLLIX_IMPLEMENTATION, as an application's
// other source files do, and calls the public entries a custom widget
// uses: it compiles only if each is declared in the public half, and the
// runner links only if each has external linkage. The main TU's half is
// test_public_reach.c.
//
// It is built with the main TU's configuration, because WLX_Context's
// layout depends on it: WLX_DEBUG here, as test_main.c defines it, and
// WLX_PERF, when set, from the command line for both.
#define WLX_DEBUG
#include "wollix.h"
#include "test_second_tu.h"

void second_tu_measure(WLX_Context *ctx, WLX_Text_Style style,
                       float *out_cstr_w, float *out_cstr_h,
                       float *out_slice_w, float *out_slice_h) {
    wlx_measure_text(ctx, "Hello", style, out_cstr_w, out_cstr_h);
    wlx_measure_text_slice(ctx, "Hello, world", 5, style, out_slice_w, out_slice_h);
}

void second_tu_record(WLX_Context *ctx, WLX_Text_Style style, WLX_Rect r) {
    wlx_draw_text(ctx, "Hello", r.x, r.y, style);
    wlx_draw_text_slice(ctx, "Hello", 2, r.x, r.y + 20.0f, style);
    WLX_Color c = { 10, 20, 30, 255 };
    wlx_cmd_record_shadow(ctx, r, c, 2.0f, 3.0f, 4.0f, 5, 0.25f, 6);
    wlx_cmd_record_glow(ctx, r, c, 7.0f, 8, 0.5f, 9);
    WLX_Color bottom = { 40, 50, 60, 255 };
    wlx_cmd_record_gradient_v(ctx, r, c, bottom, 0.0f, 0);
}

void second_tu_draw(WLX_Context *ctx, WLX_Texture texture, WLX_Rect r) {
    WLX_Color c = { 10, 20, 30, 255 };
    wlx_draw_rect(ctx, r, c);
    wlx_draw_rect_lines(ctx, r, 2.0f, c);
    wlx_draw_rect_rounded(ctx, r, 0.5f, 7, c);
    wlx_draw_rect_rounded_lines(ctx, r, 0.25f, 6, 3.0f, c);
    wlx_draw_line(ctx, r.x, r.y, r.x + r.w, r.y + r.h, 4.0f, c);
    WLX_Rect src = { 0, 0, (float)texture.width, (float)texture.height };
    wlx_draw_texture(ctx, texture, src, r, WLX_WHITE);
    WLX_Text_Style style = { .font_size = 10, .color = c };
    wlx_draw_text_in(ctx, r, "in", style, WLX_LEFT, WLX_TEXT_OVERFLOW_ELLIPSIS);
}

float second_tu_frame_time(const WLX_Context *ctx) {
    return wlx_frame_time(ctx);
}
