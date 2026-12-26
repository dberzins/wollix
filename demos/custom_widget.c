// custom_widget.c - widgets of your own: wlx_slot_rect gives the box,
// wlx_get_interaction the mouse and the keyboard, wlx_draw_* the looks.
//
// Things to try:
//   - Make the window narrow: a text that no longer fits ends in "...".
//   - Click the two ends of the stepper, then Tab to it and press Enter. A click
//     has a place and picks an end. A key has none and counts up (by_key).
//   - Tab on to the button: it colours itself through its own .out_focused.
//   - Untick the first item. The picture is a render texture, whose rows OpenGL
//     stores bottom up, and .flip_y is what turns it.

#include <stddef.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <raylib.h>
#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#include "wollix_raylib.h"

#define OPERABLE (WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD)

// The drawing functions take a colour as it is: the opacity is the caller's.
static WLX_Color faded(WLX_Context *ctx, WLX_Color c) {
    c.a = (unsigned char)((float)c.a * wlx_opacity(ctx));
    return c;
}

// A row with a tick, a name and a key. True when it is picked.
static bool menu_item(WLX_Context *ctx, const char *name, const char *key, bool ticked) {
    WLX_Rect r = wlx_slot_rect(ctx);
    WLX_Interaction it = wlx_get_interaction(ctx, r, OPERABLE);
    WLX_Text_Style style = { .font_size = 20, .color = faded(ctx, ctx->theme->foreground) };

    if (it.hover) wlx_draw_rect_rounded(ctx, r, 0.3f, 6, faded(ctx, ctx->theme->surface));
    if (ticked) {
        WLX_Color accent = faded(ctx, ctx->theme->accent);
        float x = r.x + 10, y = r.y + r.h / 2;
        wlx_draw_line(ctx, x, y, x + 5, y + 5, 3, accent);
        wlx_draw_line(ctx, x + 5, y + 5, x + 14, y - 6, 3, accent);
    }

    float key_w;
    wlx_measure_text(ctx, key, style, &key_w, NULL);
    WLX_Rect text = { r.x + 34, r.y, r.w - 44, r.h };
    WLX_Rect name_box = { text.x, text.y, text.w - key_w - 12, text.h };
    wlx_draw_text_in(ctx, name_box, name, style, WLX_LEFT, WLX_TEXT_OVERFLOW_ELLIPSIS);
    wlx_draw_text_in(ctx, text, key, style, WLX_RIGHT, WLX_TEXT_OVERFLOW_CUT);
    return it.clicked;
}

// [ - | text | + ]. Returns the step: -1, 0 or 1.
static int stepper(WLX_Context *ctx, const char *text) {
    WLX_Rect r = wlx_slot_rect(ctx);
    WLX_Interaction it = wlx_get_interaction(ctx, r, OPERABLE);
    WLX_Color line = faded(ctx, ctx->theme->foreground);
    float end = r.h, y = r.y + r.h / 2, minus = r.x + end / 2, plus = r.x + r.w - end / 2;

    if (it.pressed) wlx_draw_rect_rounded(ctx, r, 0.4f, 8, faded(ctx, ctx->theme->surface));
    wlx_draw_rect_rounded_lines(ctx, r, 0.4f, 8, 1.5f, line);
    wlx_draw_line(ctx, r.x + end, r.y, r.x + end, r.y + r.h, 1, line);
    wlx_draw_line(ctx, r.x + r.w - end, r.y, r.x + r.w - end, r.y + r.h, 1, line);
    wlx_draw_line(ctx, minus - 6, y, minus + 6, y, 2, line);
    wlx_draw_line(ctx, plus - 6, y, plus + 6, y, 2, line);
    wlx_draw_line(ctx, plus, y - 6, plus, y + 6, 2, line);
    wlx_draw_text_in(ctx, (WLX_Rect){ r.x + end + 8, r.y, r.w - 2 * end - 16, r.h }, text,
        (WLX_Text_Style){ .font_size = 20, .color = line }, WLX_CENTER, WLX_TEXT_OVERFLOW_ELLIPSIS);

    if (!it.clicked) return 0;
    if (it.by_key) return 1;
    float x = (float)ctx->input.mouse_x;
    return x < r.x + end ? -1 : x >= r.x + r.w - end ? 1 : 0;
}

int main(void) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI);
    InitWindow(860, 360, "Custom widgets");
    SetTargetFPS(60);
    WLX_Context *ctx = calloc(1, sizeof(*ctx));
    wlx_context_init_raylib(ctx);

    RenderTexture2D scene = LoadRenderTexture(320, 240);
    // For a picture at any size: smooth, or a row that falls between two of the
    // picture's comes out dashed, and clamped, or one edge shows at the other.
    SetTextureFilter(scene.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(scene.texture, TEXTURE_WRAP_CLAMP);
    BeginTextureMode(scene);
    ClearBackground(SKYBLUE);
    DrawCircle(250, 60, 28, GOLD);
    DrawRectangle(0, 180, 320, 60, DARKGREEN);
    DrawText("this way up", 60, 100, 32, DARKBLUE);
    EndTextureMode();

    static const char *const names[] = { "Show the picture the right way up", "Fill the box with the picture", "Dim everything" };
    static const char *const keys[] = { "U", "F", "D" };
    static const WLX_Key_Code codes[] = { WLX_KEY_U, WLX_KEY_F, WLX_KEY_D };
    bool on[] = { true, false, false }, reset_focused = false;
    int count = 3;

    while (!WindowShouldClose()) {
        wlx_begin(ctx, wlx_raylib_root_rect(), wlx_process_raylib_input);
        BeginDrawing();
        ClearBackground(ctx->theme->background);
        wlx_push_opacity(ctx, on[2] ? 0.5f : 1.0f);
        // U is a shortcut here, Ctrl+U is not.
        bool chord = (ctx->input.modifiers & (WLX_MOD_CTRL | WLX_MOD_ALT | WLX_MOD_SUPER)) != 0;

        wlx_layout_begin(ctx, 2, WLX_HORZ, .padding = 24, .gap = 24);
            wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(36), WLX_SLOT_PX(36), WLX_SLOT_PX(36),
                WLX_SLOT_PX(40), WLX_SLOT_PX(40), WLX_SLOT_FLEX(1)), .gap = 12);
                for (int i = 0; i < 3; i++) {
                    wlx_push_id(ctx, i);
                    bool key = !chord && wlx_is_key_pressed(ctx, codes[i]);
                    if (menu_item(ctx, names[i], keys[i], on[i]) || key) on[i] = !on[i];
                    wlx_pop_id(ctx);
                }
                char text[48];
                snprintf(text, sizeof(text), "%d sheep in the meadow", count);
                count += stepper(ctx, text);
                if (wlx_button(ctx, "Send all of the sheep home", .font_size = 20, .content_align = WLX_CENTER,
                        .text_overflow = WLX_TEXT_OVERFLOW_ELLIPSIS, .out_focused = &reset_focused,
                        .back_color = reset_focused ? ctx->theme->accent : ctx->theme->surface)) count = 0;
            wlx_layout_end(ctx);
            wlx_image(ctx, scene.texture, .flip_y = on[0], .scale = on[1] ? WLX_IMAGE_SCALE_FILL : WLX_IMAGE_SCALE_FIT);
        wlx_layout_end(ctx);

        wlx_pop_opacity(ctx);
        wlx_end(ctx);
        EndDrawing();
    }

    wlx_context_destroy(ctx);
    free(ctx);
    UnloadRenderTexture(scene);
    CloseWindow();
    return 0;
}
