// The example under "Interactive containers" in docs/LAYOUT_MODEL.md and
// docs/API_REFERENCE.md, word for word: make docs-check compares them, and
// test_decoration.c runs this one.

// A row that is one click target, its text included. True when it was clicked.
bool file_link(WLX_Context *ctx, const char *name, WLX_Color accent) {
    WLX_Color wash = accent;
    wash.a = 40;
    WLX_Interaction it;
    wlx_layout_begin(ctx, 1, WLX_VERT, .id = name,
        .interact = WLX_INTERACT_CLICK | WLX_INTERACT_HOVER, .interact_out = &it,
        .back_color = (WLX_Color){0}, .hover_back_color = wash,
        .border_width_left = 2, .border_color_left = (WLX_Color){0},
        .hover_border_color_left = accent);   // the bar appears on hover
        wlx_label(ctx, name, .front_color = it.hover ? accent : ctx->theme->foreground);
    wlx_layout_end(ctx);
    return it.clicked;
}
