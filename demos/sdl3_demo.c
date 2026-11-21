#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#include "wollix_sdl3.h"

#define FONT_PATH "demos/assets/LiberationSans-Regular.ttf"

#define WINDOW_WIDTH 1024
#define WINDOW_HEIGHT 640

int main(void) {
    wlx_sdl3_ime_hints();   // before SDL_Init: the composition string is drawn inline
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 8);

    SDL_Window *window = SDL_CreateWindow("Wollix SDL3 Demo", WINDOW_WIDTH, WINDOW_HEIGHT,
            SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (window == NULL) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer *renderer = SDL_CreateRenderer(window, NULL);
    if (renderer == NULL) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    if (!TTF_Init()) {
        fprintf(stderr, "TTF_Init failed: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    TTF_Font *font_title = TTF_OpenFont(FONT_PATH, 30);
    TTF_Font *font_body  = TTF_OpenFont(FONT_PATH, 20);
    TTF_Font *font_small = TTF_OpenFont(FONT_PATH, 18);
    if (!font_title || !font_body || !font_small) {
        fprintf(stderr, "TTF_OpenFont failed: %s\n", SDL_GetError());
    }

    WLX_Font wf_title = wlx_font_from_sdl3(font_title);
    WLX_Font wf_body  = wlx_font_from_sdl3(font_body);
    WLX_Font wf_small = wlx_font_from_sdl3(font_small);

    WLX_Context *ctx = malloc(sizeof(*ctx));
    memset(ctx, 0, sizeof(*ctx));
    wlx_context_init_sdl3(ctx, window, renderer);

    float slider_value = 0.42f;
    float roundness = 0.25f;
    bool check_enabled = true;
    bool toggle_a = true;
    bool toggle_b = false;
    int radio_sel = 0;
    int click_count = 0;
    bool running = true;

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            }
        }

        WLX_Rect root = wlx_sdl3_root_rect();   // units: pixels over the display scale

        wlx_begin(ctx, root, wlx_process_sdl3_input);

        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, ctx->theme->background.r, ctx->theme->background.g, ctx->theme->background.b, ctx->theme->background.a);
        SDL_RenderClear(renderer);

        wlx_layout_begin(ctx, 14, WLX_VERT);

        wlx_label(ctx, "SDL3 Backend Demo", .height = 52, .font_size = 30, .font = wf_title, .content_align = WLX_CENTER, .back_color = WLX_RGBA(28, 32, 45, 255));

        char click_label[64];
        snprintf(click_label, sizeof(click_label), "Clicks: %d", click_count);
        wlx_label(ctx, click_label, .height = 40, .font_size = 18, .font = wf_small, .content_align = WLX_CENTER, .back_color = WLX_RGBA(20, 24, 34, 255));

        if (wlx_button(ctx, "Click me", .height = 44, .font_size = 20, .font = wf_body, .content_align = WLX_CENTER, .back_color = WLX_RGBA(55, 70, 95, 255))) {
            click_count++;
        }

        wlx_checkbox(ctx, "Enable feature", &check_enabled, .height = 40, .font_size = 20, .font = wf_body, .content_align = WLX_LEFT);

        wlx_slider(ctx, "Value", &slider_value,
               .height = 44,
               .font_size = 18,
               .font = wf_small,
               .min_value = 0.0f,
               .max_value = 1.0f,
               .track_color = WLX_RGBA(60, 60, 70, 255),
               .thumb_color = WLX_RGBA(120, 180, 255, 255));

        char status[128];
        snprintf(status, sizeof(status), "State: %s  |  value=%.2f", check_enabled ? "ON" : "OFF", slider_value);
        wlx_label(ctx, status, .height = 40, .font_size = 18, .font = wf_small, .content_align = WLX_LEFT, .back_color = WLX_RGBA(20, 24, 34, 255));

        // --- Rounded Shapes Section ---
        wlx_label(ctx, "Rounded Shapes", .height = 48, .font_size = 26, .font = wf_title, .content_align = WLX_CENTER, .back_color = WLX_RGBA(35, 40, 55, 255));

        wlx_slider(ctx, "Roundness", &roundness,
               .height = 44,
               .font_size = 18,
               .font = wf_small,
               .min_value = 0.0f,
               .max_value = 1.0f,
               .track_color = WLX_RGBA(60, 60, 70, 255),
               .thumb_color = WLX_RGBA(180, 120, 255, 255));

        wlx_layout_begin(ctx, 3, WLX_HORZ, .padding = 4);
            if (wlx_button(ctx, "Rounded", .height = 70, .font_size = 20, .font = wf_body,
                    .content_align = WLX_CENTER,
                    .back_color = WLX_RGBA(70, 50, 120, 255),
                    .roundness = roundness)) {
                click_count++;
            }
            if (wlx_button(ctx, "Full Round", .height = 70, .font_size = 20, .font = wf_body,
                    .content_align = WLX_CENTER,
                    .back_color = WLX_RGBA(50, 100, 70, 255),
                    .roundness = 1.0f)) {
                click_count++;
            }
            if (wlx_button(ctx, "Sharp", .height = 70, .font_size = 20, .font = wf_body,
                    .content_align = WLX_CENTER,
                    .back_color = WLX_RGBA(120, 50, 50, 255),
                    .roundness = 0.0f)) {
                click_count++;
            }
        wlx_layout_end(ctx);

        wlx_layout_begin(ctx, 4, WLX_HORZ, .padding = 4);
            wlx_widget(ctx, .height = 70, .back_color = WLX_RGBA(180, 80, 80, 255),
                    .roundness = roundness,
                    .border_color = WLX_RGBA(255, 120, 120, 255), .border_width = 2);
            wlx_widget(ctx, .height = 70, .back_color = WLX_RGBA(80, 140, 180, 255),
                    .roundness = roundness,
                    .border_color = WLX_RGBA(120, 200, 255, 255), .border_width = 2);
            wlx_widget(ctx, .height = 70, .back_color = WLX_RGBA(80, 180, 100, 255),
                    .roundness = roundness,
                    .border_color = WLX_RGBA(120, 255, 140, 255), .border_width = 2);
            wlx_widget(ctx, .height = 70, .width = 70, .back_color = WLX_RGBA(200, 160, 60, 255),
                    .roundness = 1.0f, .slot_align = WLX_CENTER);
        wlx_layout_end(ctx);

        // --- Toggle / Radio / Progress Section ---
        wlx_label(ctx, "Toggle / Radio / Progress", .height = 48, .font_size = 26, .font = wf_title, .content_align = WLX_CENTER, .back_color = WLX_RGBA(35, 40, 55, 255));

        wlx_layout_begin(ctx, 2, WLX_HORZ, .padding = 4);
            wlx_toggle(ctx, "Feature A", &toggle_a, .height = 40);
            wlx_toggle(ctx, "Feature B", &toggle_b, .height = 40);
        wlx_layout_end(ctx);

        wlx_layout_begin(ctx, 3, WLX_HORZ, .padding = 4);
            wlx_radio(ctx, "Low", &radio_sel, 0, .height = 40);
            wlx_radio(ctx, "Medium", &radio_sel, 1, .height = 40);
            wlx_radio(ctx, "High", &radio_sel, 2, .height = 40);
        wlx_layout_end(ctx);

        wlx_progress(ctx, slider_value, .height = 30);

        wlx_layout_end(ctx);

        wlx_end(ctx);
        SDL_RenderPresent(renderer);
        // Nothing here animates: wait for input (or a blinking caret's next
        // edge) instead of drawing the same frame again. A loop that is
        // ending does not wait.
        if (running) wlx_sdl3_wait_frame(ctx);
    }

    wlx_context_destroy(ctx);
    free(ctx);
    wlx_sdl3_text_cache_clear();
    TTF_CloseFont(font_small);
    TTF_CloseFont(font_body);
    TTF_CloseFont(font_title);
    TTF_Quit();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
