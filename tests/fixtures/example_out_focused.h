// The example under "Which widget has the focus" in docs/WIDGETS.md, word for
// word: make docs-check compares the two, and test_focus_request.c runs this one.

typedef struct {
    bool on_play, on_quit;
    int  last;                  // the button to focus on the next visit
} Start_Menu;

// Returns 1 for Play, 2 for Quit, 0 for neither.
int start_menu(WLX_Context *ctx, Start_Menu *m) {
    int chosen = 0;
    WLX_Color plain = {0}, accent = ctx->theme->accent;
    wlx_layout_begin(ctx, 2, WLX_VERT);
        if (wlx_button(ctx, "Play", .out_focused = &m->on_play,
                .back_color = m->on_play ? accent : plain)) chosen = 1;
        if (wlx_button(ctx, "Quit", .out_focused = &m->on_quit,
                .back_color = m->on_quit ? accent : plain)) chosen = 2;
    wlx_layout_end(ctx);
    if (m->on_play) m->last = 1;
    if (m->on_quit) m->last = 2;
    return chosen;
}
