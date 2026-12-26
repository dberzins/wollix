// The example under "Moving with the arrow keys" in docs/WIDGETS.md, word for
// word: make docs-check compares the two, and test_arrow_nav.c runs this one.

typedef struct {
    bool  settings, fullscreen, playing;
    float volume;
} Game;

void game_menu(WLX_Context *ctx, Game *g) {
    wlx_layout_begin_auto(ctx, WLX_VERT, 40, .gap = 6, .arrow_nav = true);
        if (!g->settings) {
            if (wlx_button(ctx, "Play", .take_focus = true)) g->playing = true;
            if (wlx_button(ctx, "Settings")) g->settings = true;
        } else {
            wlx_slider(ctx, "Volume", &g->volume, .take_focus = true);
            wlx_toggle(ctx, "Full screen", &g->fullscreen);
            if (wlx_button(ctx, "Back")) g->settings = false;
        }
    wlx_layout_end(ctx);
}
