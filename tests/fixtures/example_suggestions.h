// The example under "Under a text field" in docs/WIDGETS.md, word for word: make
// docs-check compares the two, and test_menu.c runs this one.

typedef struct {
    char text[32];
    bool open, typing;
} Word;

void word_field(WLX_Context *ctx, Word *w) {
    static const char *words[] = { "alpha", "beta", "gamma" };
    bool down = w->open && w->typing && wlx_is_key_pressed(ctx, WLX_KEY_DOWN);
    if (wlx_inputbox(ctx, "Word", w->text, sizeof w->text, .out_focused = &w->typing)) {
        w->open = w->text[0] != '\0';
    }
    WLX_Rect field = wlx_last_rect(ctx);
    if (wlx_menu_begin(ctx, &w->open, field.x, field.y + field.h)) {
        for (int i = 0; i < 3; i++) {
            wlx_push_id(ctx, (size_t)i);
            if (wlx_menu_item(ctx, words[i], .take_focus = down && i == 0)) {
                snprintf(w->text, sizeof w->text, "%s", words[i]);
            }
            wlx_pop_id(ctx);
        }
        wlx_menu_end(ctx);
    }
}
