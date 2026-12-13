// The example under "Focusing a widget from code" in docs/WIDGETS.md, word for
// word: make docs-check compares the two, and test_focus_request.c runs this one.

typedef struct {
    char   query[64], text[4096];
    size_t length;
    bool   searching, focus_search, focus_editor, search_focused;
} Viewer;

void viewer(WLX_Context *ctx, Viewer *v) {
    if (wlx_mod_command_down(ctx) && wlx_is_key_pressed(ctx, WLX_KEY_F)) {
        v->searching = v->focus_search = true;
    }
    if (v->search_focused && wlx_is_key_pressed(ctx, WLX_KEY_ESCAPE)) {
        v->searching = v->search_focused = false;
        v->focus_editor = true;
    }
    wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(
            WLX_SLOT_PX(v->searching ? 32 : 0), WLX_SLOT_FLEX(1)));
        if (v->searching) {
            wlx_inputbox(ctx, NULL, v->query, sizeof v->query,
                .take_focus = v->focus_search, .out_focused = &v->search_focused);
            v->focus_search = false;
        } else {
            wlx_label(ctx, "");
        }
        wlx_editor(ctx, NULL, v->text, sizeof v->text, &v->length,
            .take_focus = v->focus_editor);
        v->focus_editor = false;
    wlx_layout_end(ctx);
}
