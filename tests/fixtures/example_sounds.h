// The example under "Sounds" in docs/WIDGETS.md, word for word: make docs-check
// compares the two, and test_feedback.c runs this one.

typedef struct {
    bool  fullscreen, quit;
    float volume;
    int   test_tones;
} Options_Screen;

typedef enum { SOUND_NONE, SOUND_MOVE, SOUND_SELECT } Sound_Id;

// Draws the screen and returns the sound to play.
Sound_Id options_screen(WLX_Context *ctx, Options_Screen *o) {
    bool quiet = false;
    wlx_layout_begin(ctx, 4, WLX_VERT, .arrow_nav = true);
        wlx_toggle(ctx, "Fullscreen", &o->fullscreen);
        wlx_slider(ctx, "Volume", &o->volume);
        if (wlx_button(ctx, "Test tone")) {
            o->test_tones++;
            quiet = true;               // the tone is its sound
        }
        if (wlx_button(ctx, "Quit")) o->quit = true;
    wlx_layout_end(ctx);

    WLX_Feedback f = wlx_feedback(ctx);
    if (quiet)                      return SOUND_NONE;
    if (f.activated)                return SOUND_SELECT;
    if (f.focus_moved || f.changed) return SOUND_MOVE;
    return SOUND_NONE;
}
