// test_widget_chrome.c - one owner for a widget's chrome box
// (WLX_WIDGET_CHROME): every widget that draws a background box honours
// the decorations its border fields carry (the gradient, the corner
// radius), and a disabled widget in a brightening theme keeps its solid
// fill. Included from test_main.c (single TU build).

typedef enum {
    WC_WIDGET, WC_LABEL, WC_BUTTON, WC_DROPDOWN, WC_MENU_BUTTON, WC_CHECKBOX,
    WC_INPUTBOX, WC_TEXTAREA, WC_EDITOR, WC_PROGRESS, WC_SCROLL_PANEL, WC_COUNT
} WC_Kind;

static const char *const wc_names[WC_COUNT] = {
    "widget", "label", "button", "dropdown", "menu button", "checkbox",
    "inputbox", "textarea", "editor", "progress", "scroll panel"
};

// One widget of kind k with a gradient set, from one source line per kind.
static void wc_draw(WLX_Context *ctx, WC_Kind k, WLX_Color top, WLX_Color bottom) {
    static const char *opts[2] = { "a", "b" };
    static char buf[32] = "text";
    static char doc[64] = "line";
    static size_t doc_len = 4;
    static int sel = 0;
    static bool open = false, checked = false;
    switch (k) {
    case WC_WIDGET:   wlx_widget(ctx, .back_color = WLX_RGBA(20, 20, 20, 255),
                          .gradient_top = top, .gradient_bottom = bottom); break;
    case WC_LABEL:    wlx_label(ctx, "label", .gradient_top = top, .gradient_bottom = bottom); break;
    case WC_BUTTON:   (void)wlx_button(ctx, "button", .gradient_top = top, .gradient_bottom = bottom); break;
    case WC_DROPDOWN: (void)wlx_dropdown(ctx, "dd", &sel, opts, 2,
                          .gradient_top = top, .gradient_bottom = bottom); break;
    case WC_MENU_BUTTON:
        if (wlx_menu_button_begin(ctx, "menu", &open, .gradient_top = top, .gradient_bottom = bottom))
            wlx_menu_end(ctx);
        break;
    case WC_CHECKBOX: (void)wlx_checkbox(ctx, "check", &checked,
                          .gradient_top = top, .gradient_bottom = bottom); break;
    case WC_INPUTBOX: (void)wlx_inputbox(ctx, "in", buf, sizeof buf,
                          .gradient_top = top, .gradient_bottom = bottom); break;
    case WC_TEXTAREA: (void)wlx_textarea(ctx, "ta", buf, sizeof buf,
                          .gradient_top = top, .gradient_bottom = bottom); break;
    case WC_EDITOR:   (void)wlx_editor(ctx, "ed", doc, sizeof doc, &doc_len,
                          .gradient_top = top, .gradient_bottom = bottom); break;
    case WC_PROGRESS: wlx_progress(ctx, 0.5f, .gradient_top = top, .gradient_bottom = bottom); break;
    case WC_SCROLL_PANEL:
        wlx_scroll_panel_begin(ctx, 40, .gradient_top = top, .gradient_bottom = bottom);
        wlx_layout_begin(ctx, 1, WLX_VERT);
        wlx_label(ctx, "inside");
        wlx_layout_end(ctx);
        wlx_scroll_panel_end(ctx);
        break;
    default: break;
    }
}

static int wc_count(WLX_Context *ctx, size_t from, size_t to, WLX_Cmd_Type t) {
    int n = 0;
    for (size_t i = from; i < to; i++) if (wlx_pool_commands(ctx)[i].type == t) n++;
    return n;
}

// Every widget that draws a background box draws the gradient its options
// ask for, in place of its solid fill: one vertical gradient each (before,
// only wlx_widget did).
TEST(every_chrome_widget_draws_its_gradient) {
    for (int k = 0; k < WC_COUNT; k++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 300, 120);
        test_frame_begin(&ctx, -100, -100, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        size_t from = ctx.arena.commands.count;
        wc_draw(&ctx, (WC_Kind)k, WLX_RGBA(200, 40, 40, 255), WLX_RGBA(40, 40, 200, 255));
        size_t to = ctx.arena.commands.count;
        int n = wc_count(&ctx, from, to, WLX_CMD_GRADIENT_V);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        if (n != 1) printf("    %s: %d gradients\n", wc_names[k], n);
        ASSERT_EQ_INT(1, n);
        wlx_context_destroy(&ctx);
    }
}

// The radius a rounded command draws, in px.
static float wc_radius(const WLX_Cmd *c) {
    WLX_Rect r = c->type == WLX_CMD_RECT_ROUNDED ? c->data.rect_rounded.rect
                                                 : c->data.rect_rounded_lines.rect;
    float ro = c->type == WLX_CMD_RECT_ROUNDED ? c->data.rect_rounded.roundness
                                               : c->data.rect_rounded_lines.roundness;
    return ro * (r.w < r.h ? r.w : r.h) * 0.5f;
}

// corner_radius reaches the checkbox's box and the progress track: their
// border's corner is the radius asked for, whatever the theme's roundness.
TEST(corner_radius_reaches_checkbox_and_progress) {
    for (int k = 0; k < 2; k++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 300, 40);
        test_frame_begin(&ctx, -100, -100, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        size_t from = ctx.arena.commands.count;
        static bool checked = false;
        if (k == 0) (void)wlx_checkbox(&ctx, "check", &checked, .corner_radius = 3.0f,
                                       .border_width = 1, .border_color = WLX_RGBA(1, 2, 3, 255));
        else        wlx_progress(&ctx, 0.5f, .corner_radius = 3.0f,
                                 .border_width = 1, .border_color = WLX_RGBA(1, 2, 3, 255));
        size_t to = ctx.arena.commands.count;
        float radius = -1.0f;
        for (size_t i = from; i < to && radius < 0.0f; i++) {
            const WLX_Cmd *c = &wlx_pool_commands(&ctx)[i];
            if (c->type == WLX_CMD_RECT_ROUNDED_LINES) radius = wc_radius(c);
        }
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        if (radius != 3.0f) printf("    %s: border radius %.2f\n", k == 0 ? "checkbox" : "progress", radius);
        ASSERT_EQ_F(3.0f, radius, 0.01f);
        wlx_context_destroy(&ctx);
    }
}

// A disabled widget in a theme that brightens disabled colours keeps its
// solid fill: an unset gradient stays unset through the disabled treatment
// (brightened, it became a transparent gradient in place of the fill).
TEST(disabled_widget_in_a_brightening_theme_keeps_its_fill) {
    WLX_Theme theme = wlx_theme_light;
    ASSERT_TRUE(theme.disabled_brightness > 0.0f);
    WLX_Context ctx;
    test_ctx_init(&ctx, 300, 40);
    ctx.theme = &theme;
    test_frame_begin(&ctx, -100, -100, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    size_t from = ctx.arena.commands.count;
    (void)wlx_button(&ctx, "off", .disabled = true);
    size_t to = ctx.arena.commands.count;
    ASSERT_EQ_INT(0, wc_count(&ctx, from, to, WLX_CMD_GRADIENT_V));
    ASSERT_TRUE(wc_count(&ctx, from, to, WLX_CMD_RECT) + wc_count(&ctx, from, to, WLX_CMD_RECT_ROUNDED) >= 1);
    ASSERT_EQ_INT(0, wc_count(&ctx, from, to, WLX_CMD_SHADOW));
    ASSERT_EQ_INT(0, wc_count(&ctx, from, to, WLX_CMD_GLOW));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

SUITE(widget_chrome) {
    RUN_TEST(every_chrome_widget_draws_its_gradient);
    RUN_TEST(corner_radius_reaches_checkbox_and_progress);
    RUN_TEST(disabled_widget_in_a_brightening_theme_keeps_its_fill);
}
