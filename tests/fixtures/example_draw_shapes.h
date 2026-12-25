// The example under "Shapes in a slot of your own" in docs/WIDGETS.md, word for
// word: make docs-check compares the two, and test_app_drawing.c runs this one.

// A battery that is `level` full, 0 to 1.
void battery(WLX_Context *ctx, float level) {
    WLX_Rect r = wlx_slot_rect(ctx, .width = 48, .height = 22);
    WLX_Color line = ctx->theme->foreground, fill = ctx->theme->accent;
    line.a = (uint8_t)(line.a * wlx_opacity(ctx));
    fill.a = (uint8_t)(fill.a * wlx_opacity(ctx));

    WLX_Rect body = { r.x, r.y, r.w - 4, r.h };
    WLX_Rect contact = { r.x + r.w - 4, r.y + 7, 4, r.h - 14 };
    WLX_Rect charge = { body.x + 4, body.y + 4, (body.w - 8) * level, body.h - 8 };
    wlx_draw_rect_rounded_lines(ctx, body, 0.4f, 8, 2, line);
    wlx_draw_rect(ctx, contact, line);
    wlx_draw_rect(ctx, charge, fill);
}
