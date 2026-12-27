// game_menu.c - the menus of a game, without a mouse: the arrow keys, Enter
// and Escape, or a gamepad's D-pad or left stick, A and B.
//
// Things to try:
//   - Levels: the panel follows as you go down, and comes back to the level you
//     played last.
//   - Settings: Left and Right turn the volume and choose the ship's color, also
//     while held. Open the difficulty with Enter, choose with the arrows. The
//     focus is back on it when the list closes.
//   - Sounds: a tick for every step and a lower tone for a button, from one place
//     in the loop. They follow the volume.
//   - Play: the game reads the gamepad itself, so that presses no keys here.

#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <math.h>
#include <raylib.h>
#define WLX_FOCUS_RING_THICKNESS 3.0f   // to be seen from a sofa
#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#include "wollix_raylib.h"

#define LEVELS     60
#define PER_ROW    5
#define LEVEL_SIZE 56
#define LEVEL_GAP  8

typedef enum { MENU, PICK_LEVEL, SETTINGS, PLAYING } Screen;

typedef struct {
    Screen  screen;
    int     entry;          // the menu's button to come back to
    int     level, difficulty, color;
    int     volume;         // 0 to 100
    bool    rumble, quit;
    bool    escape;         // pressed in the settings a frame ago
    Vector2 ship;
} Game;

// A button as wide as its column. With `first` it takes the focus when its
// screen appears: .take_focus asks once, however long it stays on.
static bool entry(WLX_Context *ctx, const char *text, bool first) {
    return wlx_button(ctx, text, .font_size = 22, .content_align = WLX_CENTER, .roundness = 0.3f, .take_focus = first);
}

static void main_menu(WLX_Context *ctx, Game *g) {
    static const char *const names[] = { "Play", "Levels", "Settings", "Quit" };
    wlx_layout_begin_auto(ctx, WLX_VERT, 48, .gap = 12, .arrow_nav = true);
        for (int i = 0; i < 4; i++) {
            wlx_push_id(ctx, (size_t)i);
            if (entry(ctx, names[i], g->entry == i)) {
                g->entry = i;
                if (i == 0) g->screen = PLAYING;
                if (i == 1) g->screen = PICK_LEVEL;
                if (i == 2) g->screen = SETTINGS;
                if (i == 3) g->quit = true;
            }
            wlx_pop_id(ctx);
        }
    wlx_layout_end(ctx);
}

static void levels(WLX_Context *ctx, Game *g) {
    float height = LEVEL_GAP + (float)(LEVELS / PER_ROW) * (LEVEL_SIZE + LEVEL_GAP);
    wlx_scroll_panel_begin(ctx, height, .arrow_nav = true);
        wlx_grid_begin_auto(ctx, PER_ROW, LEVEL_SIZE, .gap = LEVEL_GAP, .padding = LEVEL_GAP);
            for (int i = 0; i < LEVELS; i++) {
                char text[8];
                snprintf(text, sizeof(text), "%d", i + 1);
                wlx_push_id(ctx, (size_t)i);
                if (entry(ctx, text, g->level == i)) {
                    g->level = i;
                    g->screen = PLAYING;
                }
                wlx_pop_id(ctx);
            }
        wlx_grid_end(ctx);
    wlx_scroll_panel_end(ctx);
}

// The first of the ship's colors is the theme's.
static const char *const color_names[] = { "Sky", "Mint", "Amber", "Rose" };
static WLX_Color ship_color(WLX_Context *ctx, int i) {
    static const WLX_Color colors[] = { {0}, { 110, 215, 160, 255 }, { 240, 185, 85, 255 }, { 240, 120, 150, 255 } };
    return i == 0 ? ctx->theme->accent : colors[i];
}

static void settings(WLX_Context *ctx, Game *g) {
    static const char *names[] = { "Calm", "Normal", "Hard", "Nightmare" };
    bool difficulty = false;
    wlx_layout_begin_auto(ctx, WLX_VERT, 48, .gap = 12, .arrow_nav = true);
        wlx_stepper_int(ctx, "Volume", &g->volume, .step = 10, .font_size = 20, .content_padding_left = 14,
            .roundness = 0.3f, .take_focus = true);
        wlx_stepper(ctx, "Ship", &g->color, color_names, 4, .font_size = 20, .content_padding_left = 14, .roundness = 0.3f);
        wlx_toggle(ctx, "Rumble", &g->rumble, .font_size = 20, .content_padding_left = 14);
        wlx_dropdown(ctx, "Difficulty", &g->difficulty, names, 4, .font_size = 20, .row_height = 40,
            .content_padding_left = 14, .roundness = 0.2f, .out_focused = &difficulty);
        if (entry(ctx, "Back", false)) g->screen = MENU;
    wlx_layout_end(ctx);
    // Escape goes back, unless it closed the open list. After that the focus is
    // on the difficulty, one frame later, and that is how to tell.
    if (g->escape && !difficulty) g->screen = MENU;
    g->escape = wlx_is_key_pressed(ctx, WLX_KEY_ESCAPE);
}

// The game: a dot that the arrow keys or the stick steer.
static void play(WLX_Context *ctx, Game *g) {
    float step = 240.0f * wlx_frame_time(ctx);
    float x = (float)(wlx_is_key_down(ctx, WLX_KEY_RIGHT) - wlx_is_key_down(ctx, WLX_KEY_LEFT));
    float y = (float)(wlx_is_key_down(ctx, WLX_KEY_DOWN) - wlx_is_key_down(ctx, WLX_KEY_UP));
    g->ship.x += step * (x + GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X));
    g->ship.y += step * (y + GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y));
    wlx_draw_rect_rounded(ctx, (WLX_Rect){ g->ship.x - 14, g->ship.y - 14, 28, 28 }, 1.0f, 16, ship_color(ctx, g->color));
    if (wlx_is_key_pressed(ctx, WLX_KEY_ESCAPE) || IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) {
        g->screen = g->entry == 1 ? PICK_LEVEL : MENU;
    }
    wlx_request_frame(ctx);     // it moves by itself: the loop must not rest
}

// A short tone that fades out, computed, so that the demo needs no files.
static Sound tone(float hz, float seconds) {
    enum { RATE = 22050, MOST = RATE / 4 };
    static short samples[MOST];
    int count = (int)(seconds * RATE);
    if (count > MOST) count = MOST;
    for (int i = 0; i < count; i++) {
        float left = 1.0f - (float)i / (float)count;
        samples[i] = (short)(9000.0f * left * left * sinf(2.0f * PI * hz * (float)i / RATE));
    }
    Wave wave = { .frameCount = (unsigned int)count, .sampleRate = RATE, .sampleSize = 16, .channels = 1, .data = samples };
    return LoadSoundFromWave(wave);
}

int main(void) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI);
    InitWindow(720, 520, "Game menu");
    SetExitKey(KEY_NULL);       // Escape goes back here, it does not close the window
    SetTargetFPS(60);
    InitAudioDevice();          // without a device the demo is silent
    Sound tick = tone(880.0f, 0.04f), press = tone(440.0f, 0.12f);
    WLX_Context *ctx = calloc(1, sizeof(*ctx));
    wlx_context_init_raylib(ctx);
    Game g = { .volume = 70, .rumble = true, .difficulty = 1, .ship = { 360, 260 } };

    while (!WindowShouldClose() && !g.quit) {
        // Off while playing, or the stick would press arrow keys too.
        wlx_raylib_set_gamepad_nav(g.screen == PLAYING ? -1 : 0, (WLX_Gamepad_Nav_Opt){0});
        wlx_begin(ctx, wlx_raylib_root_rect(), wlx_process_raylib_input);
        BeginDrawing();
        ClearBackground(ctx->theme->background);

        Screen now = g.screen;
        if (now == PICK_LEVEL && wlx_is_key_pressed(ctx, WLX_KEY_ESCAPE)) g.screen = MENU;

        char title[24];
        snprintf(title, sizeof(title), "Level %d", g.level + 1);
        wlx_layout_begin_s(ctx, WLX_HORZ, WLX_SIZES(WLX_SLOT_FLEX(1), WLX_SLOT_PX(400), WLX_SLOT_FLEX(1)));
            wlx_layout_begin_s(ctx, WLX_VERT, WLX_SIZES(WLX_SLOT_PX(90), WLX_SLOT_FLEX(1), WLX_SLOT_PX(50)), .pos = 1);
                wlx_label(ctx, now == PLAYING ? title : now == MENU ? "Dot in Space" : now == SETTINGS ? "Settings" : "Levels",
                    .font_size = 34, .content_align = WLX_CENTER);
                wlx_layout_begin(ctx, 1, WLX_VERT);
                    // Every screen draws its buttons through entry(), on one line of
                    // the source: this tells the second button from the second level.
                    wlx_push_id(ctx, (size_t)now);
                    if (now == MENU) main_menu(ctx, &g);
                    if (now == PICK_LEVEL) levels(ctx, &g);
                    if (now == SETTINGS) settings(ctx, &g);
                    wlx_pop_id(ctx);
                wlx_layout_end(ctx);
                wlx_label(ctx, IsGamepadAvailable(0) ? "Gamepad: D-pad or stick, A, B" : "Arrow keys, Enter, Escape",
                    .font_size = 16, .content_align = WLX_CENTER);
            wlx_layout_end(ctx);
        wlx_layout_end(ctx);
        if (now == PLAYING) play(ctx, &g);

        // Every widget is drawn: what did the user do? No widget is asked.
        WLX_Feedback did = wlx_feedback(ctx);
        SetMasterVolume((float)g.volume / 100.0f);
        if (did.activated) PlaySound(press);
        else if (did.focus_moved || did.changed) PlaySound(tick);

        wlx_end(ctx);
        EndDrawing();
        wlx_raylib_wait_frame(ctx);
    }

    wlx_context_destroy(ctx);
    free(ctx);
    UnloadSound(tick);
    UnloadSound(press);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
