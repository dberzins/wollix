// test_decoration.c - who gets the pointer where a label or a wlx_widget lies
// over something that can be operated.
// They ask for the pointer only to brighten their background under it, so on
// their own layer they give way to whatever else asked for it: the clickable
// container they are in, a wlx_get_interaction area, a button. On an overlay and
// in a menu they still stop a click from reaching what is below.
// A random run checks the rule against a small model of it.
// Included from test_main.c (single TU build).

#include "fixtures/example_clickable_row.h"

#define DEC_OPERABLE (WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD)

typedef enum { DEC_LABEL, DEC_WIDGET } DEC_Kind;

typedef struct DEC DEC;
struct DEC {
    WLX_Context ctx;
    WLX_Input_State in;
    void (*body)(DEC *t);
    DEC_Kind kind;             // the decoration in front
    uint32_t flags;            // how the area behind asks, where a body has one
    WLX_Interaction it;        // the container's or the area's result
    WLX_Interaction inner;     // a container inside it
    int clicks, inner_clicks, rights, drags;
    bool open, field_focused, tip;
    char text[32];
    WLX_Color accent;
};

static void dec_frame(DEC *t) {
    rec_reset();
    t->it = t->inner = (WLX_Interaction){0};
    test_frame_begin_input(&t->ctx, &t->in);
    wlx_layout_begin(&t->ctx, 1, WLX_VERT);
    t->body(t);
    wlx_layout_end(&t->ctx);
    test_frame_end(&t->ctx);
    t->clicks += t->it.clicked;
    t->inner_clicks += t->inner.clicked;
    t->rights += t->it.right_clicked;
    t->drags += t->it.active;
    t->in.mouse_clicked = t->in.mouse_right_clicked = false;
    memset(t->in.keys_pressed, 0, sizeof t->in.keys_pressed);
    t->in.text_input[0] = '\0';
}

static void dec_init(DEC *t, void (*body)(DEC *t), DEC_Kind kind) {
    memset(t, 0, sizeof *t);
    t->ctx.backend = rec_backend();
    t->ctx.theme = &wlx_theme_dark;
    t->ctx.rect = wlx_rect(0, 0, 300, 60);
    t->in.preedit_cursor = t->in.preedit_sel_len = -1;
    t->in.mouse_x = 30;
    t->in.mouse_y = 20;
    t->body = body;
    t->kind = kind;
    t->flags = DEC_OPERABLE;
    t->open = true;
    t->accent = (WLX_Color){ 255, 120, 0, 255 };
    dec_frame(t);
    dec_frame(t);
    dec_frame(t);
}

static void dec_click(DEC *t) {
    t->in.mouse_clicked = t->in.mouse_down = true;
    dec_frame(t);
    t->in.mouse_down = false;
    dec_frame(t);
    dec_frame(t);
}

static void dec_right_click(DEC *t) {
    t->in.mouse_right_clicked = t->in.mouse_right_down = true;
    dec_frame(t);
    t->in.mouse_right_down = false;
    dec_frame(t);
}

static void dec_key(DEC *t, WLX_Key_Code key) {
    t->in.keys_pressed[key] = true;
    dec_frame(t);
}

// The decoration, over all of its slot. pos -1 is the next slot.
static void dec_draw(DEC *t, int pos) {
    if (t->kind == DEC_LABEL) wlx_label(&t->ctx, "text", .pos = pos, .height = 60);
    else                      wlx_widget(&t->ctx, .pos = pos, .height = 60);
}

// ============================================================================
// What is behind on the same layer gets the pointer
// ============================================================================

static void dec_in_container(DEC *t) {
    wlx_layout_begin(&t->ctx, 1, WLX_VERT, .interact = t->flags, .interact_out = &t->it);
    dec_draw(t, -1);
    wlx_layout_end(&t->ctx);
}

static void dec_in_layout_in_container(DEC *t) {
    wlx_layout_begin(&t->ctx, 1, WLX_VERT, .interact = t->flags, .interact_out = &t->it);
    wlx_layout_begin(&t->ctx, 1, WLX_HORZ);
    dec_draw(t, -1);
    wlx_layout_end(&t->ctx);
    wlx_layout_end(&t->ctx);
}

static void dec_in_panel_in_container(DEC *t) {
    wlx_layout_begin(&t->ctx, 1, WLX_VERT, .interact = t->flags, .interact_out = &t->it);
    wlx_scroll_panel_begin(&t->ctx, 60);
    dec_draw(t, -1);
    wlx_scroll_panel_end(&t->ctx);
    wlx_layout_end(&t->ctx);
}

static void dec_on_area(DEC *t) {
    t->it = wlx_get_interaction(&t->ctx, t->ctx.rect, t->flags);
    dec_draw(t, -1);
}

// A label on a wlx_widget on the area.
static void dec_two_on_area(DEC *t) {
    t->it = wlx_get_interaction(&t->ctx, t->ctx.rect, t->flags);
    wlx_widget(&t->ctx, .pos = 0, .height = 60);
    wlx_label(&t->ctx, "text", .pos = 0, .height = 60);
}

static void dec_over_button(DEC *t) {
    t->it.clicked = wlx_button(&t->ctx, "button", .pos = 0, .height = 60);
    dec_draw(t, 0);
}

static void (*const dec_behind[])(DEC *t) = {
    dec_in_container, dec_in_layout_in_container, dec_in_panel_in_container,
    dec_on_area, dec_two_on_area, dec_over_button,
};

TEST(decoration_leaves_clicks_and_enter_to_what_is_behind) {
    for (size_t b = 0; b < sizeof dec_behind / sizeof dec_behind[0]; b++) {
        for (int kind = DEC_LABEL; kind <= DEC_WIDGET; kind++) {
            DEC t;
            dec_init(&t, dec_behind[b], (DEC_Kind)kind);
            dec_click(&t);
            ASSERT_EQ_INT(1, t.clicks);
            dec_key(&t, WLX_KEY_ENTER);
            ASSERT_EQ_INT(2, t.clicks);
            dec_key(&t, WLX_KEY_SPACE);
            ASSERT_EQ_INT(3, t.clicks);
            wlx_context_destroy(&t.ctx);
        }
    }
}

TEST(decoration_leaves_the_hover_and_the_right_button_to_what_is_behind) {
    for (size_t b = 0; b < sizeof dec_behind / sizeof dec_behind[0]; b++) {
        if (dec_behind[b] == dec_over_button) continue;   // a button reports neither
        for (int kind = DEC_LABEL; kind <= DEC_WIDGET; kind++) {
            DEC t;
            dec_init(&t, dec_behind[b], (DEC_Kind)kind);
            ASSERT_TRUE(t.it.hover);
            dec_right_click(&t);
            ASSERT_EQ_INT(1, t.rights);
            t.in.mouse_x = 400;
            dec_frame(&t);
            ASSERT_FALSE(t.it.hover);
            wlx_context_destroy(&t.ctx);
        }
    }
}

// An area that asks only for the hover counts too, and one that is dragged.
TEST(decoration_leaves_hover_only_areas_and_drags_alone) {
    for (int kind = DEC_LABEL; kind <= DEC_WIDGET; kind++) {
        DEC t;
        dec_init(&t, dec_in_container, (DEC_Kind)kind);
        t.flags = WLX_INTERACT_HOVER;
        dec_frame(&t);
        dec_frame(&t);
        ASSERT_TRUE(t.it.hover);
        wlx_context_destroy(&t.ctx);

        dec_init(&t, dec_on_area, (DEC_Kind)kind);
        t.flags = WLX_INTERACT_HOVER | WLX_INTERACT_DRAG;
        dec_frame(&t);
        t.drags = 0;
        t.in.mouse_clicked = t.in.mouse_down = true;
        for (int i = 0; i < 3; i++) {
            dec_frame(&t);
            t.in.mouse_x += 5;
        }
        ASSERT_EQ_INT(3, t.drags);
        wlx_context_destroy(&t.ctx);
    }
}

static void dec_nested(DEC *t) {
    wlx_layout_begin(&t->ctx, 1, WLX_VERT, .interact = t->flags, .interact_out = &t->it);
    wlx_layout_begin(&t->ctx, 1, WLX_VERT, .interact = t->flags, .interact_out = &t->inner);
    dec_draw(t, -1);
    wlx_layout_end(&t->ctx);
    wlx_layout_end(&t->ctx);
}

TEST(decoration_leaves_the_click_to_the_innermost_container) {
    for (int kind = DEC_LABEL; kind <= DEC_WIDGET; kind++) {
        DEC t;
        dec_init(&t, dec_nested, (DEC_Kind)kind);
        ASSERT_TRUE(t.inner.hover);
        ASSERT_FALSE(t.it.hover);
        dec_click(&t);
        ASSERT_EQ_INT(1, t.inner_clicks);
        ASSERT_EQ_INT(0, t.clicks);
        wlx_context_destroy(&t.ctx);
    }
}

static void dec_over_field(DEC *t) {
    wlx_inputbox(&t->ctx, NULL, t->text, sizeof t->text, .pos = 0, .height = 60,
        .out_focused = &t->field_focused);
    dec_draw(t, 0);
}

// A label over an empty field, as its hint: the click puts the caret there.
TEST(decoration_over_a_text_field_lets_it_take_the_focus) {
    for (int kind = DEC_LABEL; kind <= DEC_WIDGET; kind++) {
        DEC t;
        dec_init(&t, dec_over_field, (DEC_Kind)kind);
        ASSERT_EQ_INT(WLX_CURSOR_IBEAM, t.ctx.cursor_applied);
        dec_click(&t);
        ASSERT_TRUE(t.field_focused);
        strcpy(t.in.text_input, "a");
        dec_frame(&t);
        ASSERT_TRUE(strcmp(t.text, "a") == 0);
        wlx_context_destroy(&t.ctx);
    }
}

// ============================================================================
// What is below, on a lower layer, does not
// ============================================================================

static void dec_on_overlay(DEC *t) {
    t->it.clicked = wlx_button(&t->ctx, "button", .height = 60);
    wlx_overlay_begin(&t->ctx, 1, t->ctx.rect);
    dec_draw(t, -1);
    wlx_overlay_end(&t->ctx);
}

static void dec_in_menu(DEC *t) {
    t->it.clicked = wlx_button(&t->ctx, "button", .height = 60);
    if (wlx_menu_begin(&t->ctx, &t->open, 0, 0)) {
        dec_draw(t, -1);
        t->inner.clicked = wlx_menu_item(&t->ctx, "item");
        wlx_menu_end(&t->ctx);
    }
}

TEST(decoration_on_a_higher_layer_stops_the_click) {
    for (int kind = DEC_LABEL; kind <= DEC_WIDGET; kind++) {
        DEC t;
        dec_init(&t, dec_on_overlay, (DEC_Kind)kind);
        dec_click(&t);
        dec_key(&t, WLX_KEY_ENTER);
        ASSERT_EQ_INT(0, t.clicks);
        ASSERT_EQ_INT(1, t.ctx.interaction.pointer_layer);
        wlx_context_destroy(&t.ctx);

        dec_init(&t, dec_in_menu, (DEC_Kind)kind);
        dec_click(&t);
        ASSERT_EQ_INT(0, t.clicks);
        ASSERT_EQ_INT(0, t.inner_clicks);
        ASSERT_TRUE(t.open);
        wlx_context_destroy(&t.ctx);
    }
}

// ============================================================================
// What a label does with the hover itself
// ============================================================================

static const WLX_Color DEC_FILL = { 60, 60, 60, 255 };

static void dec_filled_label(DEC *t) {
    wlx_layout_begin(&t->ctx, 1, WLX_VERT, .interact = t->flags, .interact_out = &t->it);
    wlx_label(&t->ctx, "text", .show_background = true, .back_color = DEC_FILL, .height = 60);
    wlx_layout_end(&t->ctx);
}

static bool dec_fill_as_given(void) {
    return rec_count_color(WLX_CMD_RECT, DEC_FILL) + rec_count_color(WLX_CMD_RECT_ROUNDED, DEC_FILL) > 0;
}

// One of the two shows the hover: the label where it is alone, else the
// container around it.
TEST(decoration_with_a_background_brightens_only_where_it_is_alone) {
    DEC t;
    dec_init(&t, dec_filled_label, DEC_LABEL);
    ASSERT_TRUE(t.it.hover);
    ASSERT_TRUE(dec_fill_as_given());
    t.flags = 0;
    dec_frame(&t);
    dec_frame(&t);
    ASSERT_FALSE(dec_fill_as_given());
    t.in.mouse_x = 400;
    dec_frame(&t);
    ASSERT_TRUE(dec_fill_as_given());
    wlx_context_destroy(&t.ctx);
}

static void dec_tooltip(DEC *t) {
    wlx_layout_begin(&t->ctx, 1, WLX_VERT, .interact = t->flags, .interact_out = &t->it);
    dec_draw(t, -1);
    t->tip = wlx_tooltip_for(&t->ctx, wlx_last_rect(&t->ctx), "tip", .delay = 0.01f);
    wlx_layout_end(&t->ctx);
}

TEST(decoration_in_a_container_still_has_its_tooltip) {
    for (int kind = DEC_LABEL; kind <= DEC_WIDGET; kind++) {
        DEC t;
        dec_init(&t, dec_tooltip, (DEC_Kind)kind);
        dec_frame(&t);
        ASSERT_TRUE(t.tip);
        ASSERT_TRUE(t.it.hover);
        wlx_context_destroy(&t.ctx);
    }
}

// The title of a titled panel is a label too.
static void dec_panel_title(DEC *t) {
    wlx_panel_begin(&t->ctx, .title = "title", .title_height = 60,
        .interact = t->flags, .interact_out = &t->it);
    wlx_panel_end(&t->ctx);
}

TEST(decoration_the_title_of_a_clickable_panel_is_part_of_it) {
    DEC t;
    dec_init(&t, dec_panel_title, DEC_LABEL);
    ASSERT_TRUE(t.it.hover);
    dec_click(&t);
    ASSERT_EQ_INT(1, t.clicks);
    dec_right_click(&t);
    ASSERT_EQ_INT(1, t.rights);
    dec_key(&t, WLX_KEY_ENTER);
    ASSERT_EQ_INT(2, t.clicks);
    wlx_context_destroy(&t.ctx);
}

static void dec_example(DEC *t) {
    t->it.clicked = file_link(&t->ctx, "report.txt", t->accent);
}

// The example in the docs: clicked on its text, which takes the accent.
TEST(decoration_example_of_the_docs) {
    DEC t;
    dec_init(&t, dec_example, DEC_LABEL);
    t.in.mouse_x = 10;
    t.in.mouse_y = 30;
    dec_frame(&t);
    ASSERT_EQ_INT(1, rec_count_color(WLX_CMD_TEXT, t.accent));
    dec_click(&t);
    ASSERT_EQ_INT(1, t.clicks);
    t.in.mouse_x = 400;
    dec_frame(&t);
    ASSERT_EQ_INT(0, rec_count_color(WLX_CMD_TEXT, t.accent));
    wlx_context_destroy(&t.ctx);
}

// ============================================================================
// A random run against a model
//
// Up to eight things in boxes that overlap, on up to three layers. The model:
// the highest layer with anything under the pointer has it, and there the last
// one that is not a decoration, else the last one.
// ============================================================================

#define DEC_N 8

typedef enum { DEC_R_LABEL, DEC_R_WIDGET, DEC_R_BUTTON, DEC_R_AREA, DEC_R_HOVER_AREA, DEC_R_KINDS } DEC_Random;

typedef struct { DEC_Random kind; int layer; WLX_Rect r; } DEC_Item;

static uint32_t dec_rand(uint32_t *s) {
    *s = *s * 1664525u + 1013904223u;
    return *s >> 16;
}

static bool dec_decorates(DEC_Random kind) {
    return kind == DEC_R_LABEL || kind == DEC_R_WIDGET;
}

static int dec_model_owner(const DEC_Item *items, int n, float x, float y) {
    int best = -1;
    for (int layer = 3; layer >= 1 && best < 0; layer--) {
        for (int pass = 0; pass < 2 && best < 0; pass++) {
            for (int i = 0; i < n; i++) {
                if (items[i].layer != layer || !wlx_rect_contains(items[i].r, x, y)) continue;
                if (pass == 0 && dec_decorates(items[i].kind)) continue;
                best = i;
            }
        }
    }
    return best;
}

// One item in an overlay of its own, that many overlays up.
static void dec_random_item(WLX_Context *ctx, const DEC_Item *item, int index, int *clicked) {
    wlx_push_id(ctx, (WLX_Id)index + 1);
    for (int l = 1; l < item->layer; l++) wlx_overlay_begin(ctx, 1, ctx->rect);
    wlx_overlay_begin(ctx, 1, item->r);
    bool hit = false;
    switch (item->kind) {
        case DEC_R_LABEL:  wlx_label(ctx, "x", .height = item->r.h, .min_height = 0); break;
        case DEC_R_WIDGET: wlx_widget(ctx, .height = item->r.h, .min_height = 0); break;
        case DEC_R_BUTTON: hit = wlx_button(ctx, "x", .height = item->r.h, .min_height = 0); break;
        case DEC_R_AREA:   hit = wlx_get_interaction(ctx, item->r, DEC_OPERABLE).clicked; break;
        default:           (void)wlx_get_interaction(ctx, item->r, WLX_INTERACT_HOVER); break;
    }
    if (hit) *clicked = index;
    wlx_overlay_end(ctx);
    for (int l = 1; l < item->layer; l++) wlx_overlay_end(ctx);
    wlx_pop_id(ctx);
}

TEST(decoration_random_run) {
    int over_operable = 0, over_lower = 0, alone = 0, clicks = 0;
    uint32_t s = 20261227u;
    for (int round = 0; round < 1200; round++) {
        WLX_Context ctx;
        memset(&ctx, 0, sizeof ctx);
        ctx.backend = rec_backend();
        ctx.theme = &wlx_theme_dark;
        ctx.rect = wlx_rect(0, 0, 200, 200);
        DEC_Item items[DEC_N];
        int n = 2 + (int)(dec_rand(&s) % (DEC_N - 1));
        for (int i = 0; i < n; i++) {
            items[i].kind = (DEC_Random)(dec_rand(&s) % DEC_R_KINDS);
            items[i].layer = 1 + (int)(dec_rand(&s) % 3);
            items[i].r = wlx_rect((float)(dec_rand(&s) % 100), (float)(dec_rand(&s) % 100),
                (float)(40 + dec_rand(&s) % 60), (float)(40 + dec_rand(&s) % 60));
        }
        for (int step = 0; step < 6; step++) {
            int x = (int)(dec_rand(&s) % 200), y = (int)(dec_rand(&s) % 200), clicked = -1;
            WLX_Id ids[DEC_N];
            // Rest there, press, let go. The first frame leaves the hit
            // records the next one reads, one for each item, in order.
            for (int f = 0; f < 4; f++) {
                rec_reset();
                test_frame_begin(&ctx, x, y, f == 2, f == 2);
                for (int i = 0; i < n; i++) dec_random_item(&ctx, &items[i], i, &clicked);
                const WLX_Candidate_List *now = &ctx.cands[ctx.cand_frame & 1];
                ASSERT_EQ_INT(n, (int)now->count);
                for (int i = 0; i < n; i++) ids[i] = now->items[i].id;
                WLX_Id owner = ctx.interaction.pointer_owner;
                int layer = ctx.interaction.pointer_layer;
                test_frame_end(&ctx);
                if (f == 0) continue;
                int want = dec_model_owner(items, n, (float)x, (float)y);
                ASSERT_EQ_ID(want >= 0 ? ids[want] : 0, owner);
                ASSERT_EQ_INT(want >= 0 ? items[want].layer : 0, layer);
                if (f != 1 || want < 0) continue;
                // How often the run meets each part of the rule.
                bool later = false, below = false;
                for (int i = 0; i < n; i++) {
                    if (!wlx_rect_contains(items[i].r, (float)x, (float)y)) continue;
                    if (items[i].layer == items[want].layer && i > want) later = true;
                    if (items[i].layer < items[want].layer && !dec_decorates(items[i].kind)) below = true;
                }
                over_operable += later;
                over_lower += dec_decorates(items[want].kind) && below;
                alone += dec_decorates(items[want].kind) && !below;
            }
            int want = dec_model_owner(items, n, (float)x, (float)y);
            bool operable = want >= 0 && (items[want].kind == DEC_R_BUTTON || items[want].kind == DEC_R_AREA);
            ASSERT_EQ_INT(operable ? want : -1, clicked);
            clicks += operable;
        }
        wlx_context_destroy(&ctx);
    }
    ASSERT_TRUE(over_operable > 50);
    ASSERT_TRUE(over_lower > 50);
    ASSERT_TRUE(alone > 50);
    ASSERT_TRUE(clicks > 200);
}

SUITE(decoration) {
    RUN_TEST(decoration_leaves_clicks_and_enter_to_what_is_behind);
    RUN_TEST(decoration_leaves_the_hover_and_the_right_button_to_what_is_behind);
    RUN_TEST(decoration_leaves_hover_only_areas_and_drags_alone);
    RUN_TEST(decoration_leaves_the_click_to_the_innermost_container);
    RUN_TEST(decoration_over_a_text_field_lets_it_take_the_focus);
    RUN_TEST(decoration_on_a_higher_layer_stops_the_click);
    RUN_TEST(decoration_with_a_background_brightens_only_where_it_is_alone);
    RUN_TEST(decoration_in_a_container_still_has_its_tooltip);
    RUN_TEST(decoration_the_title_of_a_clickable_panel_is_part_of_it);
    RUN_TEST(decoration_example_of_the_docs);
    RUN_TEST(decoration_random_run);
}
