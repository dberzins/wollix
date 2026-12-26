// The example under "Text in a box of your own" in docs/WIDGETS.md, word for word:
// make docs-check compares the two, and test_text_overflow.c runs this one.

// A row of a file list: the size at the right end, the name in the room it leaves.
void file_row(WLX_Context *ctx, const char *name, const char *size) {
    WLX_Rect r = wlx_slot_rect(ctx, .height = 24);
    WLX_Text_Style style = { .font_size = 16, .color = ctx->theme->foreground };
    style.color.a = (uint8_t)(style.color.a * wlx_opacity(ctx));

    float size_w;
    wlx_measure_text(ctx, size, style, &size_w, NULL);
    WLX_Rect name_box = { r.x, r.y, r.w - size_w - 12, r.h };
    wlx_draw_text_in(ctx, name_box, name, style, WLX_LEFT, WLX_TEXT_OVERFLOW_ELLIPSIS);
    wlx_draw_text_in(ctx, r, size, style, WLX_RIGHT, WLX_TEXT_OVERFLOW_CUT);
}
