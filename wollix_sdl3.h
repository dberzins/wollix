/*
 * Copyright (c) 2026 Dainis Berzins
 * Licensed under the MIT License. See LICENSE file for full text.
 */

#ifndef WOLLIX_SDL3_H_
#define WOLLIX_SDL3_H_

// ============================================================================
// Includes and checks
//
// The SDL headers this adapter needs, what must precede it, and its C-only
// rule.
// ============================================================================

#if defined(__INTELLISENSE__) && !defined(WOLLIX_H_)
#include "wollix.h"
#endif

#ifndef WOLLIX_H_
#error "Include wollix.h before wollix_sdl3.h"
#endif

#include <SDL3/SDL.h>

#include <locale.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#error "wollix_sdl3.h is not includable from C++: include it in the C file that defines WOLLIX_IMPLEMENTATION"
#endif

// ============================================================================
// State
//
// The adapter's one state record: renderer, window, scale, input and cursor
// state.
// ============================================================================

// Key presses the event watch keeps for the frames that read them.
#define WLX_SDL3_PRESS_QUEUE 64

// What the adapter keeps for the window and renderer it is bound to. One
// struct with one default: wlx_backend_sdl3 re-binds by assigning the
// default, so a replacement window, or a context initialised after an SDL
// re-init, starts clean, and a field added later cannot outlive the window
// it describes.
typedef struct {
    SDL_Renderer *renderer;
    float scale;        // device pixels per unit this frame (1.0 until a renderer is known)
    bool  scale_fresh;  // read by wlx_sdl3_root_rect this frame; the input handler reuses it
    float wheel_delta;
    float wheel_delta_x;
    char   text_input[WLX_INPUT_TEXT_BYTES];
    size_t text_len;
    bool   text_overflowed;  // this frame's committed text hit the cap: the burst is over
    // Composition state from SDL_EVENT_TEXT_EDITING: the whole current
    // string (replaced on each event, not appended), its codepoint cursor
    // and selected clause; cleared when text input stops or the window
    // loses focus. Copied into every frame's input.
    char    preedit[WLX_INPUT_PREEDIT_BYTES];
    int32_t preedit_cursor;
    int32_t preedit_sel;
    // Text input as the adapter last set it from the core's composition
    // anchor: started while an editable text widget has focus, stopped
    // otherwise.
    bool text_active;
    bool text_multiline;
    bool text_password;
    // The anchor as last handed to SDL (window coordinates), kept so it can
    // be handed over again after the window moves.
    SDL_Rect area_rect;
    int      area_cursor;
    bool     area_moved;
    Uint64 last_counter;
    // OS auto-repeat ticks accumulated by the event watch between frames.
    // SDL only signals repeat via the key.repeat flag on KEY_DOWN events,
    // not through the polled keyboard state, so we record it here and drain
    // it in the pump.
    bool key_repeated[WLX_KEY_COUNT];
    // Key presses as the event watch saw them, each with the modifiers of its
    // own event, in order, until a frame takes them. A frame takes those at
    // the head that share their modifiers, no key twice, and either a run of
    // presses that type text or one press that types no text
    // (wlx_process_sdl3_input), so its modifiers are the ones its presses
    // were made with; the rest wait for the next frame, and the text typed
    // after the first of them waits with them: text_at is how much text had
    // come when the press's event did, and SDL sends a key's press before the
    // text it types. A press that finds the queue full sets press_overflow,
    // and that frame also reports the presses the polled state shows.
    struct { WLX_Key_Code key; uint32_t mods; size_t text_at; } presses[WLX_SDL3_PRESS_QUEUE];
    int  press_count;
    bool press_overflow;
    // Set by the event watch when a quit or a window's close request is
    // queued, and taken by the next wlx_sdl3_wait_frame. Atomic: the watch
    // runs on whichever thread pushes the event.
    SDL_AtomicInt close_pending;
    // The mouse buttons as the previous frame's input saw them, for the
    // press edges.
    bool prev_mouse_down;
    bool prev_right_down;
    bool prev_middle_down;
    // System cursors, each created on its first use. SDL_Quit destroys
    // every cursor, so they go with the window state: a re-bind forgets
    // them, and the next use creates them again. One replaced without an
    // SDL_Quit is left for SDL_Quit to free.
    SDL_Cursor *cursors[WLX_CURSOR_COUNT];
} WLX_SDL3_State;

#define WLX_SDL3_STATE_DEFAULT { .scale = 1.0f, .preedit_cursor = -1, .preedit_sel = -1 }
static const WLX_SDL3_State wlx_sdl3_state_default = WLX_SDL3_STATE_DEFAULT;
static WLX_SDL3_State g_wlx_sdl3 = WLX_SDL3_STATE_DEFAULT;
#undef WLX_SDL3_STATE_DEFAULT

// ============================================================================
// Perf counters
//
// The adapter's WLX_PERF counters and its scope macros, empty without the
// flag.
// ============================================================================

#ifdef WLX_PERF
typedef struct {
    WLX_PERF_BACKEND_COMMON_FIELDS;
    uint64_t ttf_get_string_size_calls;
    uint64_t ttf_render_text_blended_calls;
    uint64_t create_texture_from_surface_calls;
    uint64_t destroy_texture_calls;
    uint64_t destroy_surface_calls;
    uint64_t render_texture_calls;
    uint64_t render_geometry_calls;
    uint64_t render_rect_calls;
    uint64_t render_line_calls;
    uint64_t set_clip_rect_calls;
    uint64_t set_draw_blend_mode_calls;
    uint64_t set_font_size_calls;
    uint64_t content_scale_reads;
    uint64_t text_engine_create_attempts;
    uint64_t text_engine_create_successes;
    uint64_t text_engine_draw_calls;
    uint64_t ttf_text_creates;
    uint64_t ttf_text_destroys;
    uint64_t text_engine_fallback_draw_calls;
    uint64_t font_variant_lookups;
    uint64_t font_variant_hits;
    uint64_t font_variant_misses;
    uint64_t font_variant_creates;
    uint64_t font_variant_evictions;
    uint64_t font_variant_generation_invalidations;
    uint64_t font_variant_fallback_resolutions;
    uint64_t ttf_set_font_char_spacing_calls;
    uint64_t text_cache_lookups;
    // Slots the lookups read: the work of finding an entry or a place for
    // one, at most WLX_SDL3_TEXT_CACHE_PROBE_LIMIT per lookup at any fill.
    uint64_t text_cache_probe_steps;
    uint64_t text_cache_hits;
    uint64_t text_cache_misses;
    uint64_t text_cache_creates;
    uint64_t text_cache_destroys;
    uint64_t text_cache_evictions;
    uint64_t text_cache_collision_rejections;
    uint64_t text_cache_fallback_resolutions;
    uint64_t text_cache_heap_allocs;
    uint64_t text_cache_heap_frees;
    uint64_t text_cache_color_mutations;
    uint64_t text_cache_color_skips;
    uint64_t text_cache_variant_invalidation_evictions;
} WLX_Perf_SDL3_Frame;

typedef struct {
    WLX_Perf_SDL3_Frame current;
    WLX_Perf_SDL3_Frame last;
    WLX_Perf_Backend_Clock clock;
} WLX_Perf_SDL3_State;

static WLX_Perf_SDL3_State g_wlx_perf_sdl3_state = {0};

static inline bool wlx_perf_sdl3_timer_available(void) {
    return SDL_GetPerformanceFrequency() != 0;
}

static inline uint64_t wlx_perf_sdl3_timestamp(void *user) {
    Uint64 frequency;
    Uint64 counter;
    WLX_UNUSED(user);

    frequency = SDL_GetPerformanceFrequency();
    if (frequency == 0) return 0;
    counter = SDL_GetPerformanceCounter();
    return (uint64_t)(((long double)counter * 1000000000.0L) / (long double)frequency);
}

static inline void wlx_perf_sdl3_install_timer(WLX_Context *ctx) {
    wlx_perf_set_timer(ctx, wlx_perf_sdl3_timestamp, NULL);
}

static inline void wlx_perf_sdl3_begin_frame(uint64_t frame_index) {
    WLX_Perf_SDL3_State *st = &g_wlx_perf_sdl3_state;
    wlx_zero_struct(st->current);
    st->current.frame_index = frame_index;
    st->current.timer_available = wlx_perf_sdl3_timer_available();
    st->clock.timer_available = st->current.timer_available;
    st->clock.timestamp = wlx_perf_sdl3_timestamp;
    st->clock.timestamp_user = NULL;
    wlx_perf_backend_frame_begin(&st->clock);
}

static inline void wlx_perf_sdl3_end_frame(uint64_t frame_index) {
    WLX_Perf_SDL3_State *st = &g_wlx_perf_sdl3_state;
    if (!st->clock.capturing) return;
    if (frame_index != 0) st->current.frame_index = frame_index;
    st->last = st->current;
    wlx_perf_backend_frame_end(&st->clock);
}

static inline void wlx_perf_sdl3_reset(void) {
    wlx_zero_struct(g_wlx_perf_sdl3_state);
}

static inline const WLX_Perf_SDL3_Frame *wlx_perf_sdl3_get_last_frame(void) {
    return &g_wlx_perf_sdl3_state.last;
}

static inline void wlx_perf_sdl3_present_begin(void) {
    wlx_perf_backend_present_begin(&g_wlx_perf_sdl3_state.clock);
}

static inline void wlx_perf_sdl3_present_end(void) {
    wlx_perf_backend_present_end(&g_wlx_perf_sdl3_state.clock,
        &g_wlx_perf_sdl3_state.current.present_ns);
}

#define WLX_SDL3_PERF_INC(field) \
    wlx_perf_backend_inc(&g_wlx_perf_sdl3_state.clock, \
                         &g_wlx_perf_sdl3_state.current.field)
#else
#define WLX_SDL3_PERF_INC(field) ((void)0)
#endif

// Timed scope of one backend callback body: END (one per exit path)
// accumulates into the named duration field; both are no-ops without
// WLX_PERF.
#define WLX_SDL3_SCOPE_BEGIN() \
    WLX_PERF_SCOPE_BEGIN(&g_wlx_perf_sdl3_state.clock)
#define WLX_SDL3_SCOPE_END(field) \
    WLX_PERF_SCOPE_END(&g_wlx_perf_sdl3_state.clock, \
                       &g_wlx_perf_sdl3_state.current.field)

// ============================================================================
// Units and conversions
//
// Colours, rects and pixel snapping at the display scale, and textures from
// SDL.
// ============================================================================

// SDL_ttf can show a lower-row smear on tiny text when draw origins land on
// fractional pixels. Snap to integer coordinates to stabilize rasterization,
// and use floor so tight scissors do not clip descenders by shifting text down.
static inline float wlx_sdl3_snap_text_coord(float value) {
    return floorf(value);
}

static inline SDL_Color wlx_sdl3_to_color(WLX_Color c) {
    return (SDL_Color){ c.r, c.g, c.b, c.a };
}

static inline SDL_FRect wlx_sdl3_to_frect(WLX_Rect r) {
    return (SDL_FRect){ r.x, r.y, r.w, r.h };
}

// Units to device pixels. The core works in units; this adapter converts at
// the entry of every geometry callback and draws text at pixel coordinates
// from fonts sized at font_size * scale, so both text paths stay pixel-exact.
// The renderer's own scale is never touched: SDL_SetRenderScale would draw
// the text engine's glyph quads scale times too large.
#define WLX_SDL3_PX(v) ((v) * g_wlx_sdl3.scale)

static inline WLX_Rect wlx_sdl3_px_rect(WLX_Rect r) {
    return (WLX_Rect){ WLX_SDL3_PX(r.x), WLX_SDL3_PX(r.y), WLX_SDL3_PX(r.w), WLX_SDL3_PX(r.h) };
}

// Re-read the renderer's window display scale: SDL's "expected scale for
// displaying content" (pixel density times the display's scale setting),
// updated by SDL when the setting changes or the window moves. 0.0 is SDL's
// failure return and means 1.0 here. Read once per frame: by
// wlx_sdl3_root_rect when the application sizes its root with it (so the
// root and the sample the core receives in wlx_begin agree), otherwise by
// the input handler.
static inline void wlx_sdl3_refresh_scale(void) {
    SDL_Window *window = (g_wlx_sdl3.renderer != NULL) ? SDL_GetRenderWindow(g_wlx_sdl3.renderer) : NULL;
    float scale = (window != NULL) ? SDL_GetWindowDisplayScale(window) : 0.0f;
    g_wlx_sdl3.scale = (scale > 0.0f) ? scale : 1.0f;
    WLX_SDL3_PERF_INC(content_scale_reads);
}

static inline WLX_Texture wlx_texture_from_sdl3(SDL_Texture *texture, int width, int height) {
    WLX_Texture out = {0};
    out.handle = (uintptr_t)texture;
    out.width = width;
    out.height = height;
    return out;
}

// ============================================================================
// Shapes
//
// Textures, rects, rounded rects and outlines from triangle geometry,
// circles, rings, lines and the scissor pair.
// ============================================================================

static inline void wlx_sdl3_draw_texture(WLX_Texture texture, WLX_Rect src, WLX_Rect dst, WLX_Color tint, void *user) {
    WLX_UNUSED(user);
    assert(g_wlx_sdl3.renderer != NULL && "SDL3 renderer is not set");

    SDL_Texture *tex = (SDL_Texture *)(uintptr_t)texture.handle;
    assert(tex != NULL && "WLX_Texture.handle must contain SDL_Texture*");

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(draw_texture_calls);

    SDL_SetTextureColorMod(tex, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(tex, tint.a);

    SDL_FRect s = wlx_sdl3_to_frect(src);
    SDL_FRect d = wlx_sdl3_to_frect(wlx_sdl3_px_rect(dst));   // src stays in texture pixels
    WLX_SDL3_PERF_INC(render_texture_calls);
    SDL_RenderTexture(g_wlx_sdl3.renderer, tex, &s, &d);
    WLX_SDL3_SCOPE_END(texture_ns);
}

#define WLX_SDL3_MAX_CORNER_SEGMENTS 32
#define WLX_SDL3_PI 3.14159265358979323846f

static inline SDL_FColor wlx_sdl3_to_fcolor(WLX_Color c) {
    return (SDL_FColor){
        c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f
    };
}

static inline int wlx_sdl3_clamp_segments(int segments) {
    if (segments < 16) return 16;
    if (segments > WLX_SDL3_MAX_CORNER_SEGMENTS) return WLX_SDL3_MAX_CORNER_SEGMENTS;
    return segments;
}

// Tessellation helpers - geometry building blocks shared by shape-drawing functions.

static inline float wlx_sdl3_corner_radius(WLX_Rect rect, float roundness) {
    float min_dim = (rect.w < rect.h) ? rect.w : rect.h;
    float r = roundness * min_dim * 0.5f;
    if (r > min_dim * 0.5f) r = min_dim * 0.5f;
    return r;
}

static inline SDL_FColor wlx_sdl3_setup_blend_color(WLX_Color color) {
    WLX_SDL3_PERF_INC(set_draw_blend_mode_calls);
    SDL_SetRenderDrawBlendMode(g_wlx_sdl3.renderer, SDL_BLENDMODE_BLEND);
    return wlx_sdl3_to_fcolor(color);
}

typedef struct {
    float cx, cy, start, end;
} WLX_SDL3_Corner;

static inline void wlx_sdl3_build_rect_corners(WLX_Rect rect, float r, WLX_SDL3_Corner corners[4]) {
    float w = rect.w, h = rect.h;
    corners[0] = (WLX_SDL3_Corner){ rect.x + w - r, rect.y + r,     -WLX_SDL3_PI * 0.5f, 0.0f };
    corners[1] = (WLX_SDL3_Corner){ rect.x + w - r, rect.y + h - r,  0.0f,                WLX_SDL3_PI * 0.5f };
    corners[2] = (WLX_SDL3_Corner){ rect.x + r,     rect.y + h - r,  WLX_SDL3_PI * 0.5f,  WLX_SDL3_PI };
    corners[3] = (WLX_SDL3_Corner){ rect.x + r,     rect.y + r,      WLX_SDL3_PI,          WLX_SDL3_PI * 1.5f };
}

static inline void wlx_sdl3_emit_perimeter_verts(SDL_Vertex *verts, int *vi,
    const WLX_SDL3_Corner corners[4], int segments, float r, SDL_FColor fc)
{
    for (int c = 0; c < 4; c++) {
        for (int i = 0; i <= segments; i++) {
            float t = (float)i / (float)segments;
            float angle = corners[c].start + t * (corners[c].end - corners[c].start);
            verts[(*vi)++] = (SDL_Vertex){
                {corners[c].cx + cosf(angle) * r, corners[c].cy + sinf(angle) * r}, fc, {0, 0}
            };
        }
    }
}

static inline void wlx_sdl3_emit_dual_perimeter_verts(SDL_Vertex *verts, int *vi,
    const WLX_SDL3_Corner corners[4], int segments, float r_outer, float r_inner, SDL_FColor fc)
{
    for (int c = 0; c < 4; c++) {
        for (int i = 0; i <= segments; i++) {
            float t = (float)i / (float)segments;
            float angle = corners[c].start + t * (corners[c].end - corners[c].start);
            float cs = cosf(angle), sn = sinf(angle);
            verts[(*vi)++] = (SDL_Vertex){
                {corners[c].cx + cs * r_outer, corners[c].cy + sn * r_outer}, fc, {0, 0}
            };
            verts[(*vi)++] = (SDL_Vertex){
                {corners[c].cx + cs * r_inner, corners[c].cy + sn * r_inner}, fc, {0, 0}
            };
        }
    }
}

static inline void wlx_sdl3_emit_fan_indices(int *indices, int perimeter_count) {
    for (int i = 0; i < perimeter_count; i++) {
        indices[i * 3 + 0] = 0;
        indices[i * 3 + 1] = 1 + i;
        indices[i * 3 + 2] = 1 + (i + 1) % perimeter_count;
    }
}

static inline void wlx_sdl3_emit_strip_indices(int *indices, int segment_count) {
    for (int i = 0; i < segment_count; i++) {
        int next = (i + 1) % segment_count;
        int o0 = i * 2, i0 = i * 2 + 1;
        int o1 = next * 2, i1 = next * 2 + 1;
        indices[i * 6 + 0] = o0;
        indices[i * 6 + 1] = o1;
        indices[i * 6 + 2] = i0;
        indices[i * 6 + 3] = i0;
        indices[i * 6 + 4] = o1;
        indices[i * 6 + 5] = i1;
    }
}

static inline void wlx_sdl3_emit_circle_fan_verts(
    SDL_Vertex *verts, float cx, float cy, float radius, int segments, SDL_FColor fc)
{
    verts[0] = (SDL_Vertex){ {cx, cy}, fc, {0, 0} };
    for (int i = 0; i < segments; i++) {
        float angle = (float)i / (float)segments * 2.0f * WLX_SDL3_PI;
        verts[i + 1] = (SDL_Vertex){
            {cx + cosf(angle) * radius, cy + sinf(angle) * radius}, fc, {0, 0}
        };
    }
}

static inline void wlx_sdl3_emit_ring_strip_verts(
    SDL_Vertex *verts, float cx, float cy, float outer_r, float inner_r, int segments, SDL_FColor fc)
{
    for (int i = 0; i < segments; i++) {
        float angle = (float)i / (float)segments * 2.0f * WLX_SDL3_PI;
        float cs = cosf(angle), sn = sinf(angle);
        verts[i * 2]     = (SDL_Vertex){ {cx + cs * outer_r, cy + sn * outer_r}, fc, {0, 0} };
        verts[i * 2 + 1] = (SDL_Vertex){ {cx + cs * inner_r, cy + sn * inner_r}, fc, {0, 0} };
    }
}

static inline void wlx_sdl3_draw_rect_impl(WLX_Rect rect, WLX_Color color) {
    WLX_SDL3_PERF_INC(set_draw_blend_mode_calls);
    SDL_SetRenderDrawBlendMode(g_wlx_sdl3.renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(g_wlx_sdl3.renderer, color.r, color.g, color.b, color.a);

    SDL_FRect r = wlx_sdl3_to_frect(rect);
    WLX_SDL3_PERF_INC(render_rect_calls);
    SDL_RenderFillRect(g_wlx_sdl3.renderer, &r);
}

static inline void wlx_sdl3_draw_rect(WLX_Rect rect, WLX_Color color, void *user) {
    WLX_UNUSED(user);
    assert(g_wlx_sdl3.renderer != NULL && "SDL3 renderer is not set");

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(draw_rect_calls);
    wlx_sdl3_draw_rect_impl(wlx_sdl3_px_rect(rect), color);
    WLX_SDL3_SCOPE_END(geometry_ns);
}

// The outline lies inside the rect, as the rounded outline's does: four
// bands `thick` wide, clamped to half the smaller side. SDL_RenderRect is
// always one pixel wide, so it serves only a thickness of one or less.
static inline void wlx_sdl3_draw_rect_lines_impl(WLX_Rect rect, float thick, WLX_Color color) {
    WLX_SDL3_PERF_INC(set_draw_blend_mode_calls);
    SDL_SetRenderDrawBlendMode(g_wlx_sdl3.renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(g_wlx_sdl3.renderer, color.r, color.g, color.b, color.a);

    SDL_FRect r = wlx_sdl3_to_frect(rect);
    if (thick <= 1.0f) {
        WLX_SDL3_PERF_INC(render_rect_calls);
        SDL_RenderRect(g_wlx_sdl3.renderer, &r);
        return;
    }
    float half = (r.w < r.h ? r.w : r.h) * 0.5f;
    float t = thick < half ? thick : half;
    SDL_FRect bands[4] = {
        { r.x,             r.y,             r.w, t             },
        { r.x,             r.y + r.h - t,   r.w, t             },
        { r.x,             r.y + t,         t,   r.h - 2.0f * t },
        { r.x + r.w - t,   r.y + t,         t,   r.h - 2.0f * t },
    };
    WLX_SDL3_PERF_INC(render_rect_calls);
    SDL_RenderFillRects(g_wlx_sdl3.renderer, bands, 4);
}

static inline void wlx_sdl3_draw_rect_lines(WLX_Rect rect, float thick, WLX_Color color, void *user) {
    WLX_UNUSED(user);
    assert(g_wlx_sdl3.renderer != NULL && "SDL3 renderer is not set");

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(draw_rect_lines_calls);
    wlx_sdl3_draw_rect_lines_impl(wlx_sdl3_px_rect(rect), WLX_SDL3_PX(thick), color);
    WLX_SDL3_SCOPE_END(geometry_ns);
}

static inline void wlx_sdl3_draw_rect_rounded(
    WLX_Rect rect, float roundness, int segments, WLX_Color color, void *user)
{
    WLX_UNUSED(user);
    rect = wlx_sdl3_px_rect(rect);   // roundness is a ratio: the radius follows
    assert(g_wlx_sdl3.renderer != NULL && "SDL3 renderer is not set");

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(draw_rect_rounded_calls);

    float r = wlx_sdl3_corner_radius(rect, roundness);
    if (r < 0.5f) {
        wlx_sdl3_draw_rect_impl(rect, color);
        WLX_SDL3_SCOPE_END(geometry_ns);
        return;
    }

    segments = wlx_sdl3_clamp_segments(segments);
    SDL_FColor fc = wlx_sdl3_setup_blend_color(color);

    WLX_SDL3_Corner corners[4];
    wlx_sdl3_build_rect_corners(rect, r, corners);

    int perimeter_count = 4 * (segments + 1);
    int nv = perimeter_count + 1;
    SDL_Vertex verts[4 * (WLX_SDL3_MAX_CORNER_SEGMENTS + 1) + 1];
    float cx = rect.x + rect.w * 0.5f, cy = rect.y + rect.h * 0.5f;
    verts[0] = (SDL_Vertex){ {cx, cy}, fc, {0, 0} };
    int vi = 1;
    wlx_sdl3_emit_perimeter_verts(verts, &vi, corners, segments, r, fc);

    int indices[4 * (WLX_SDL3_MAX_CORNER_SEGMENTS + 1) * 3];
    wlx_sdl3_emit_fan_indices(indices, perimeter_count);

    WLX_SDL3_PERF_INC(geometry_submit_calls);
    WLX_SDL3_PERF_INC(render_geometry_calls);
    SDL_RenderGeometry(g_wlx_sdl3.renderer, NULL, verts, nv, indices, perimeter_count * 3);
    WLX_SDL3_SCOPE_END(geometry_ns);
}

static inline void wlx_sdl3_draw_rect_rounded_lines(
    WLX_Rect rect, float roundness, int segments, float thick, WLX_Color color, void *user)
{
    WLX_UNUSED(user);
    rect = wlx_sdl3_px_rect(rect);
    thick = WLX_SDL3_PX(thick);
    assert(g_wlx_sdl3.renderer != NULL && "SDL3 renderer is not set");

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(draw_rect_rounded_lines_calls);

    float r = wlx_sdl3_corner_radius(rect, roundness);
    if (r < 0.5f) {
        wlx_sdl3_draw_rect_lines_impl(rect, thick, color);
        WLX_SDL3_SCOPE_END(geometry_ns);
        return;
    }

    segments = wlx_sdl3_clamp_segments(segments);
    SDL_FColor fc = wlx_sdl3_setup_blend_color(color);

    float r_inner = r - thick;
    if (r_inner < 0.0f) r_inner = 0.0f;

    WLX_SDL3_Corner corners[4];
    wlx_sdl3_build_rect_corners(rect, r, corners);

    int perimeter_count = 4 * (segments + 1);
    int nv = perimeter_count * 2;
    SDL_Vertex verts[2 * 4 * (WLX_SDL3_MAX_CORNER_SEGMENTS + 1)];
    int vi = 0;
    wlx_sdl3_emit_dual_perimeter_verts(verts, &vi, corners, segments, r, r_inner, fc);

    int indices[4 * (WLX_SDL3_MAX_CORNER_SEGMENTS + 1) * 6];
    wlx_sdl3_emit_strip_indices(indices, perimeter_count);

    WLX_SDL3_PERF_INC(geometry_submit_calls);
    WLX_SDL3_PERF_INC(render_geometry_calls);
    SDL_RenderGeometry(g_wlx_sdl3.renderer, NULL, verts, nv, indices, perimeter_count * 6);
    WLX_SDL3_SCOPE_END(geometry_ns);
}

static inline void wlx_sdl3_draw_circle(float cx, float cy, float radius, int segments, WLX_Color color, void *user) {
    WLX_UNUSED(user);
    cx = WLX_SDL3_PX(cx); cy = WLX_SDL3_PX(cy); radius = WLX_SDL3_PX(radius);
    assert(g_wlx_sdl3.renderer != NULL && "SDL3 renderer is not set");

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(draw_circle_calls);

    segments = wlx_sdl3_clamp_segments(segments);
    SDL_FColor fc = wlx_sdl3_setup_blend_color(color);

    SDL_Vertex verts[WLX_SDL3_MAX_CORNER_SEGMENTS + 1];
    wlx_sdl3_emit_circle_fan_verts(verts, cx, cy, radius, segments, fc);

    int indices[WLX_SDL3_MAX_CORNER_SEGMENTS * 3];
    wlx_sdl3_emit_fan_indices(indices, segments);

    WLX_SDL3_PERF_INC(geometry_submit_calls);
    WLX_SDL3_PERF_INC(render_geometry_calls);
    SDL_RenderGeometry(g_wlx_sdl3.renderer, NULL, verts, segments + 1, indices, segments * 3);
    WLX_SDL3_SCOPE_END(geometry_ns);
}

static inline void wlx_sdl3_draw_ring(float cx, float cy, float inner_r, float outer_r,
        int segments, WLX_Color color, void *user) {
    WLX_UNUSED(user);
    cx = WLX_SDL3_PX(cx); cy = WLX_SDL3_PX(cy);
    inner_r = WLX_SDL3_PX(inner_r); outer_r = WLX_SDL3_PX(outer_r);
    assert(g_wlx_sdl3.renderer != NULL && "SDL3 renderer is not set");

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(draw_ring_calls);

    segments = wlx_sdl3_clamp_segments(segments);
    SDL_FColor fc = wlx_sdl3_setup_blend_color(color);

    SDL_Vertex verts[WLX_SDL3_MAX_CORNER_SEGMENTS * 2];
    wlx_sdl3_emit_ring_strip_verts(verts, cx, cy, outer_r, inner_r, segments, fc);

    int indices[WLX_SDL3_MAX_CORNER_SEGMENTS * 6];
    wlx_sdl3_emit_strip_indices(indices, segments);

    WLX_SDL3_PERF_INC(geometry_submit_calls);
    WLX_SDL3_PERF_INC(render_geometry_calls);
    SDL_RenderGeometry(g_wlx_sdl3.renderer, NULL, verts, segments * 2, indices, segments * 6);
    WLX_SDL3_SCOPE_END(geometry_ns);
}

static inline void wlx_sdl3_draw_line(float x1, float y1, float x2, float y2, float thick, WLX_Color color, void *user) {
    WLX_UNUSED(user);
    x1 = WLX_SDL3_PX(x1); y1 = WLX_SDL3_PX(y1);
    x2 = WLX_SDL3_PX(x2); y2 = WLX_SDL3_PX(y2);
    thick = WLX_SDL3_PX(thick);
    assert(g_wlx_sdl3.renderer != NULL && "SDL3 renderer is not set");

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(draw_line_calls);

    WLX_SDL3_PERF_INC(set_draw_blend_mode_calls);
    SDL_SetRenderDrawBlendMode(g_wlx_sdl3.renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(g_wlx_sdl3.renderer, color.r, color.g, color.b, color.a);
    if (thick > 1.0f && (x1 == x2 || y1 == y2)) {
        // Axis-aligned thick line: a fill rect centered on the segment,
        // matching the Raylib backend's DrawLineEx semantics (text carets,
        // dividers). SDL_RenderLine is always one pixel wide, which
        // dropped the requested thickness on the floor.
        float half = thick * 0.5f;
        SDL_FRect r;
        if (x1 == x2) {
            float top = y1 < y2 ? y1 : y2;
            r = (SDL_FRect){ x1 - half, top, thick, (y1 < y2 ? y2 - y1 : y1 - y2) };
        } else {
            float left = x1 < x2 ? x1 : x2;
            r = (SDL_FRect){ left, y1 - half, (x1 < x2 ? x2 - x1 : x1 - x2), thick };
        }
        WLX_SDL3_PERF_INC(render_rect_calls);
        SDL_RenderFillRect(g_wlx_sdl3.renderer, &r);
    } else if (thick > 1.0f && (x1 != x2 || y1 != y2)) {
        // Thick diagonal line (checkbox check mark): one quad, the segment
        // pushed out by half the thickness along its normal.
        float dx = x2 - x1, dy = y2 - y1;
        float k = thick * 0.5f / sqrtf(dx * dx + dy * dy);
        float nx = -dy * k, ny = dx * k;
        SDL_FColor fc = wlx_sdl3_to_fcolor(color);
        SDL_Vertex verts[4] = {
            { { x1 + nx, y1 + ny }, fc, { 0, 0 } },
            { { x1 - nx, y1 - ny }, fc, { 0, 0 } },
            { { x2 - nx, y2 - ny }, fc, { 0, 0 } },
            { { x2 + nx, y2 + ny }, fc, { 0, 0 } },
        };
        static const int indices[6] = { 0, 1, 2, 0, 2, 3 };
        WLX_SDL3_PERF_INC(geometry_submit_calls);
        WLX_SDL3_PERF_INC(render_geometry_calls);
        SDL_RenderGeometry(g_wlx_sdl3.renderer, NULL, verts, 4, indices, 6);
    } else {
        // Thin lines keep SDL_RenderLine.
        WLX_SDL3_PERF_INC(render_line_calls);
        SDL_RenderLine(g_wlx_sdl3.renderer, x1, y1, x2, y2);
    }
    WLX_SDL3_SCOPE_END(geometry_ns);
}

static inline void wlx_sdl3_begin_scissor(WLX_Rect rect, void *user) {
    WLX_UNUSED(user);
    rect = wlx_sdl3_px_rect(rect);
    assert(g_wlx_sdl3.renderer != NULL && "SDL3 renderer is not set");

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(begin_scissor_calls);
    WLX_SDL3_PERF_INC(clip_change_calls);

    int x0, y0, x1, y1;
    wlx_rect_round_edges(rect, &x0, &y0, &x1, &y1);
    SDL_Rect r = { .x = x0, .y = y0, .w = x1 - x0, .h = y1 - y0 };
    WLX_SDL3_PERF_INC(set_clip_rect_calls);
    SDL_SetRenderClipRect(g_wlx_sdl3.renderer, &r);
    WLX_SDL3_SCOPE_END(scissor_ns);
}

static inline void wlx_sdl3_end_scissor(void *user) {
    WLX_UNUSED(user);
    assert(g_wlx_sdl3.renderer != NULL && "SDL3 renderer is not set");

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(end_scissor_calls);
    WLX_SDL3_PERF_INC(clip_change_calls);
    WLX_SDL3_PERF_INC(set_clip_rect_calls);
    SDL_SetRenderClipRect(g_wlx_sdl3.renderer, NULL);
    WLX_SDL3_SCOPE_END(scissor_ns);
}

// ============================================================================
// Text
//
// The SDL_ttf tiers (the text engine; from 3.3, font variants and the
// retained text cache), then the backend's text pair and advances, with the
// SDL debug-text fallback when SDL_ttf is absent.
// ============================================================================

#ifdef SDL_TTF_VERSION

// ----------------------------------------------------------------------------
// SDL_ttf: font variant knobs and state
//
// Whether this SDL_ttf has font variants (3.3 and later): the variant cap,
// the flag, and the variant table.
// ----------------------------------------------------------------------------

// Backend-owned effective font variants.
// One entry per (base_font, font_size, spacing, scale) tuple. The variant is a
// TTF_CopyFont-derived TTF_Font* with size and char spacing applied once at
// publish time, so the hot path can stop mutating the shared base font with
// TTF_SetFontSize. base_generation snapshots TTF_GetFontGeneration(base_font)
// at create time; a mismatch on lookup forces eviction. last_use is a
// monotonically increasing LRU stamp from g_wlx_sdl3_font_variant_cursor.
//
// Variants are not renderer-bound, but they are released alongside renderer-
// bound state by wlx_sdl3_text_cache_clear() to keep teardown a single call.
// A content-scale change keys new variants; the old scale's entries age out
// through the LRU rather than being evicted eagerly.
#ifndef WLX_SDL3_FONT_VARIANT_CAP
#define WLX_SDL3_FONT_VARIANT_CAP 32
#endif

#if WLX_SDL3_FONT_VARIANT_CAP > 0 && defined(SDL_TTF_VERSION_ATLEAST)
#if SDL_TTF_VERSION_ATLEAST(3, 3, 0)
#define WLX_SDL3_HAS_FONT_VARIANTS 1
#else
#define WLX_SDL3_HAS_FONT_VARIANTS 0
#endif
#else
#define WLX_SDL3_HAS_FONT_VARIANTS 0
#endif

#if WLX_SDL3_HAS_FONT_VARIANTS
typedef struct {
    TTF_Font *base_font;
    TTF_Font *variant;
    int       font_size;
    int       spacing;
    Uint32    base_generation;
    uint64_t  last_use;
    float     scale;           // device pixels per unit the variant was sized for
} WLX_SDL3_Font_Variant;

static WLX_SDL3_Font_Variant g_wlx_sdl3_font_variants[WLX_SDL3_FONT_VARIANT_CAP] = {0};
static uint64_t g_wlx_sdl3_font_variant_cursor = 0;
#endif

// ----------------------------------------------------------------------------
// SDL_ttf 3.3+: the retained text cache
//
// TTF_Text objects kept across frames on the core cache index, with their
// knobs, lookup, destroy, per-variant eviction and store.
// ----------------------------------------------------------------------------

// Backend-owned retained TTF_Text cache.
// One entry per (font_variant, text bytes) pair. Color is not part of the key;
// TTF_SetTextColor is applied per draw with a last_color_rgba32 redundancy.
// The table is the core's cache index (WLX_Cache_Index): its slots hold the
// key (the resolved variant, never the base font, the byte length and the
// core's FNV-1a 64 of the bytes), and each slot's entry, at the same
// position, holds the font generation the text was shaped under, the owned
// bytes (inline up to WLX_SDL3_TEXT_INLINE_CAP, heap-allocated otherwise) for
// collision-rejecting hit verification, the retained TTF_Text * and the
// dimensions TTF_GetTextSize returned at create time.
//
// A lookup reads a window of WLX_SDL3_TEXT_CACHE_PROBE_LIMIT slots and never
// scans the table. A miss takes the first empty slot of the window, else the
// one used longest ago, counted in frames by wlx_sdl3_get_frame_time, so the
// strings a frame repeats survive a table every earlier page filled.
//
// Retained TTF_Text * objects are renderer-bound through the text engine and
// variant-bound through the variant pointer. Eviction rules
// destroy entries before the renderer text engine, before variants, and on
// renderer change.
// Sized to hold one frame's distinct text strings with headroom. Text-field
// widgets measure growing per-unit prefixes of every visible line each
// frame, so a text-heavy 1280x800 scene runs a working set of ~2,000
// distinct strings per frame (gallery editor section ~1,940, inputbox
// section ~1,425, measured 2026-07-12); the set scales with window height
// and line length. A cap below the working set turns the LRU into a
// per-frame full-thrash cycle - 1024 measured 5x slower frames (12 -> 58 ms
// offscreen) with ~1,700 evictions per frame on the editor section.
#ifndef WLX_SDL3_TEXT_CACHE_CAP
#define WLX_SDL3_TEXT_CACHE_CAP 4096
#endif

#ifndef WLX_SDL3_TEXT_INLINE_CAP
#define WLX_SDL3_TEXT_INLINE_CAP 64
#endif

// Slots a lookup reads, from the one the text hash names, before it misses
// (8, as on Raylib and the web).
#ifndef WLX_SDL3_TEXT_CACHE_PROBE_LIMIT
#define WLX_SDL3_TEXT_CACHE_PROBE_LIMIT 8
#endif

#if WLX_SDL3_TEXT_CACHE_CAP > 0 && WLX_SDL3_HAS_FONT_VARIANTS
#define WLX_SDL3_HAS_TEXT_CACHE 1
#else
#define WLX_SDL3_HAS_TEXT_CACHE 0
#endif

#if WLX_SDL3_HAS_TEXT_CACHE
// The slot count: the smallest power of two above CAP * 5/3, the sizing the
// Raylib and web caches use, so CAP entries keep the table under 0.6 load.
#define WLX_SDL3_TEXT_CACHE_SLOTS WLX_CACHE_SLOTS_FOR(WLX_SDL3_TEXT_CACHE_CAP)

// A slot's payload. An entry holds a TTF_Text exactly while its slot is
// live in the index.
typedef struct {
    Uint32    font_generation;
    char      inline_bytes[WLX_SDL3_TEXT_INLINE_CAP];
    char     *heap_bytes;
    TTF_Text *text;
    float     cached_w;
    float     cached_h;
    Uint32    last_color_rgba32;
    bool      last_color_set;
} WLX_SDL3_Text_Cache_Entry;

static WLX_Cache_Slot g_wlx_sdl3_text_slots[WLX_SDL3_TEXT_CACHE_SLOTS];
static WLX_SDL3_Text_Cache_Entry g_wlx_sdl3_text_cache[WLX_SDL3_TEXT_CACHE_SLOTS];
static WLX_Cache_Index g_wlx_sdl3_text_index =
    WLX_CACHE_INDEX_INIT(g_wlx_sdl3_text_slots, WLX_SDL3_TEXT_CACHE_PROBE_LIMIT);

#endif

#if WLX_SDL3_HAS_TEXT_CACHE
// Bytes accessor: inline buffer when text fits, heap allocation otherwise.
static inline const char *wlx_sdl3_text_cache_entry_bytes(const WLX_SDL3_Text_Cache_Entry *e) {
    return (e->heap_bytes != NULL) ? e->heap_bytes : e->inline_bytes;
}

// Release any heap-owned bytes for an entry without zeroing the entry.
static inline void wlx_sdl3_text_cache_release_bytes(WLX_SDL3_Text_Cache_Entry *e) {
    if (e->heap_bytes != NULL) {
        WLX_SDL3_PERF_INC(text_cache_heap_frees);
        wlx_free(e->heap_bytes);
        e->heap_bytes = NULL;
    }
}

// Destroy the retained TTF_Text and any heap-owned bytes of the entry at
// `pos`, zero it and empty its slot. Bumps both text_cache_destroys counter
// and the ttf_text_destroys counter so totals stay consistent. Callers that
// need eviction or invalidation accounting must increment the appropriate
// counter before calling.
static inline void wlx_sdl3_text_cache_destroy_entry(size_t pos) {
    WLX_SDL3_Text_Cache_Entry *e = &g_wlx_sdl3_text_cache[pos];
    if (e->text != NULL) {
        WLX_SDL3_PERF_INC(text_cache_destroys);
        WLX_SDL3_PERF_INC(ttf_text_destroys);
        TTF_DestroyText(e->text);
    }
    wlx_sdl3_text_cache_release_bytes(e);
    wlx_zero_struct(*e);
    wlx_cache_drop(&g_wlx_sdl3_text_index, pos);
}
#endif

// Destroy every retained TTF_Text in the cache, free any heap-owned text
// bytes, and empty the index. Safe before first use and idempotent across
// repeated calls. When WLX_SDL3_HAS_TEXT_CACHE is 0 this is a no-op so
// callers and the public flush remain link-compatible.
static inline void wlx_sdl3_destroy_text_cache(void) {
#if WLX_SDL3_HAS_TEXT_CACHE
    for (size_t i = 0; i < (size_t)WLX_SDL3_TEXT_CACHE_SLOTS; ++i) {
        WLX_SDL3_Text_Cache_Entry *e = &g_wlx_sdl3_text_cache[i];
        if (e->text != NULL || e->heap_bytes != NULL) wlx_sdl3_text_cache_destroy_entry(i);
    }
    wlx_cache_clear(&g_wlx_sdl3_text_index);
#endif
}

// Cascade-evict every retained TTF_Text whose key holds the supplied
// `variant`. Called by the font-variant resolver before TTF_CloseFont
// releases a variant, so retained entries cannot dangle past the lifetime of
// the underlying TTF_Font *. Increments the
// text_cache_variant_invalidation_evictions counter once per evicted entry.
// No-op when WLX_SDL3_HAS_TEXT_CACHE is 0.
static inline void wlx_sdl3_evict_text_cache_for_variant(TTF_Font *variant) {
#if WLX_SDL3_HAS_TEXT_CACHE
    if (variant == NULL) return;
    for (size_t i = 0; i < (size_t)WLX_SDL3_TEXT_CACHE_SLOTS; ++i) {
        if (g_wlx_sdl3_text_cache[i].text != NULL
                && g_wlx_sdl3_text_slots[i].key.font == (uintptr_t)variant) {
            WLX_SDL3_PERF_INC(text_cache_variant_invalidation_evictions);
            wlx_sdl3_text_cache_destroy_entry(i);
        }
    }
#else
    WLX_UNUSED(variant);
#endif
}

// Resolve a retained TTF_Text * for (variant, text, len). Returns the cache
// entry on success; the caller may read entry->text, entry->cached_w,
// entry->cached_h, and mutate entry->last_color_rgba32 / entry->last_color_set
// when applying TTF_SetTextColor immediately before draw. Returns NULL when
// the caller must fall back to the per-call path: NULL inputs, an empty
// span, TTF_CreateText failure, owned-bytes allocation failure, or
// compile-time disable (WLX_SDL3_HAS_TEXT_CACHE = 0).
//
// A hit is verified against the stored bytes (collision-rejecting) and
// TTF_GetFontGeneration of the variant; a mismatch destroys the entry and
// the string takes its slot. A miss takes the slot the core index names (an
// empty one, else the one used longest ago, whose entry is evicted) and
// publishes a new retained entry with the font generation, owned bytes,
// TTF_GetTextSize dimensions, and a forced-color state so the next draw
// sets TTF_SetTextColor.
#if WLX_SDL3_HAS_TEXT_CACHE
static inline WLX_SDL3_Text_Cache_Entry *wlx_sdl3_get_text_cache_entry(
        TTF_TextEngine *engine, TTF_Font *variant, const char *text, size_t len)
{
    if (engine == NULL || variant == NULL || text == NULL || len == 0) {
        WLX_SDL3_PERF_INC(text_cache_fallback_resolutions);
        return NULL;
    }

    WLX_SDL3_PERF_INC(text_cache_lookups);

    // The variant is the effective font: size, spacing and scale are in it.
    WLX_Cache_Key key = wlx_cache_key((uintptr_t)variant, 0, 0, len,
                                      wlx_hash_fnv1a64(text, len));
    Uint32 variant_gen = TTF_GetFontGeneration(variant);
    WLX_Cache_Find f = wlx_cache_find(&g_wlx_sdl3_text_index, &key);
    for (uint32_t i = 0; i < f.steps; ++i) WLX_SDL3_PERF_INC(text_cache_probe_steps);

    if (f.hit) {
        // A match whose bytes differ (a hash collision) or whose font
        // generation moved on is destroyed; the string takes its slot.
        WLX_SDL3_Text_Cache_Entry *e = &g_wlx_sdl3_text_cache[f.slot];
        if (memcmp(wlx_sdl3_text_cache_entry_bytes(e), text, len) != 0) {
            WLX_SDL3_PERF_INC(text_cache_collision_rejections);
            wlx_sdl3_text_cache_destroy_entry(f.slot);
        } else if (e->font_generation != variant_gen) {
            wlx_sdl3_text_cache_destroy_entry(f.slot);
        } else {
            WLX_SDL3_PERF_INC(text_cache_hits);
            return e;
        }
    } else if (f.evicts) {
        WLX_SDL3_PERF_INC(text_cache_evictions);
        wlx_sdl3_text_cache_destroy_entry(f.slot);
    }

    WLX_SDL3_PERF_INC(text_cache_misses);
    WLX_SDL3_Text_Cache_Entry *e = &g_wlx_sdl3_text_cache[f.slot];

    WLX_SDL3_PERF_INC(text_cache_creates);
    WLX_SDL3_PERF_INC(ttf_text_creates);
    TTF_Text *ttext = TTF_CreateText(engine, variant, text, len);
    if (ttext == NULL) {
        WLX_SDL3_PERF_INC(text_cache_fallback_resolutions);
        return NULL;
    }

    int w = 0, h = 0;
    TTF_GetTextSize(ttext, &w, &h);

    char *bytes_dst;
    if (len <= (size_t)WLX_SDL3_TEXT_INLINE_CAP) {
        bytes_dst     = e->inline_bytes;
        e->heap_bytes = NULL;
    } else {
        WLX_SDL3_PERF_INC(text_cache_heap_allocs);
        e->heap_bytes = (char *)wlx_alloc(len);
        if (e->heap_bytes == NULL) {
            WLX_SDL3_PERF_INC(ttf_text_destroys);
            TTF_DestroyText(ttext);
            WLX_SDL3_PERF_INC(text_cache_fallback_resolutions);
            return NULL;
        }
        bytes_dst = e->heap_bytes;
    }
    memcpy(bytes_dst, text, len);

    e->font_generation   = variant_gen;
    e->text              = ttext;
    e->cached_w          = (float)w / g_wlx_sdl3.scale;   // units; the variant fixes the scale
    e->cached_h          = (float)h / g_wlx_sdl3.scale;
    e->last_color_rgba32 = 0;
    e->last_color_set    = false;
    wlx_cache_fill(&g_wlx_sdl3_text_index, f.slot, &key);
    return e;
}
#endif

// ----------------------------------------------------------------------------
// SDL_ttf: the text engine
//
// The renderer text engine, bound to the renderer and rebuilt when it
// changes.
// ----------------------------------------------------------------------------

// Backend-owned renderer text engine. Bound to g_wlx_sdl3.renderer;
// invalidated when the renderer pointer changes or via the public flush.
static TTF_TextEngine *g_wlx_sdl3_text_engine = NULL;
static SDL_Renderer *g_wlx_sdl3_text_engine_renderer = NULL;
static bool g_wlx_sdl3_text_engine_failed = false;

static inline void wlx_sdl3_destroy_text_engine(void) {
    if (g_wlx_sdl3_text_engine != NULL) {
        TTF_DestroyRendererTextEngine(g_wlx_sdl3_text_engine);
        g_wlx_sdl3_text_engine = NULL;
    }
    g_wlx_sdl3_text_engine_renderer = NULL;
    g_wlx_sdl3_text_engine_failed = false;
}

static inline TTF_TextEngine *wlx_sdl3_get_text_engine(void) {
    if (g_wlx_sdl3.renderer == NULL) return NULL;

    if (g_wlx_sdl3_text_engine_renderer != g_wlx_sdl3.renderer) {
        // Retained TTF_Text objects are renderer-bound through the old
        // engine; destroy them before the engine they depend on goes away.
        wlx_sdl3_destroy_text_cache();
        if (g_wlx_sdl3_text_engine != NULL) {
            TTF_DestroyRendererTextEngine(g_wlx_sdl3_text_engine);
            g_wlx_sdl3_text_engine = NULL;
        }
        g_wlx_sdl3_text_engine_renderer = g_wlx_sdl3.renderer;
        g_wlx_sdl3_text_engine_failed = false;
    }

    if (g_wlx_sdl3_text_engine != NULL) return g_wlx_sdl3_text_engine;
    if (g_wlx_sdl3_text_engine_failed) return NULL;

    WLX_SDL3_PERF_INC(text_engine_create_attempts);
    g_wlx_sdl3_text_engine = TTF_CreateRendererTextEngine(g_wlx_sdl3.renderer);
    if (g_wlx_sdl3_text_engine == NULL) {
        g_wlx_sdl3_text_engine_failed = true;
    } else {
        WLX_SDL3_PERF_INC(text_engine_create_successes);
    }
    return g_wlx_sdl3_text_engine;
}

// ----------------------------------------------------------------------------
// SDL_ttf: resolving a font variant
//
// The TTF_Font for a style's size and spacing: a variant from the table, or
// the base font resized.
// ----------------------------------------------------------------------------

// Resolve a stable TTF_Font* for (base_font, font_size, spacing, scale) -
// the size and spacing in units, scaled to device pixels by the content
// scale - without mutating the shared base font on the hot path. Returns NULL when the
// caller must fall back to wlx_sdl3_set_font_size on the shared base font
// (TTF_CopyFont failure, TTF_SetFontSize/TTF_SetFontCharSpacing failure,
// or invalid inputs).
//
// On hit, refreshes the LRU stamp and returns the published variant if its
// snapshotted base_generation still matches TTF_GetFontGeneration(base_font);
// otherwise the entry is evicted and treated as miss. On miss, evicts the
// LRU entry if the table is full, calls TTF_CopyFont, applies the size and
// spacing once, and publishes the entry.
static inline TTF_Font *wlx_sdl3_get_font_variant(TTF_Font *base_font, int font_size, int spacing, float scale) {

    if (base_font == NULL || font_size <= 0) {
        WLX_SDL3_PERF_INC(font_variant_fallback_resolutions);
        return NULL;
    }

    WLX_SDL3_PERF_INC(font_variant_lookups);

#if WLX_SDL3_HAS_FONT_VARIANTS
    Uint32 base_gen = TTF_GetFontGeneration(base_font);

    int      free_slot = -1;
    int      lru_slot = 0;
    uint64_t lru_stamp = g_wlx_sdl3_font_variants[0].last_use;

    for (int i = 0; i < WLX_SDL3_FONT_VARIANT_CAP; ++i) {
        WLX_SDL3_Font_Variant *e = &g_wlx_sdl3_font_variants[i];

        if (e->base_font == base_font
                && e->font_size == font_size
                && e->spacing == spacing
                && e->scale == scale) {
            if (e->base_generation != base_gen) {
                // Stale variant; evict and treat as miss. Retained TTF_Text
                // entries reference this variant pointer and must be
                // destroyed before TTF_CloseFont releases the variant.
                WLX_SDL3_PERF_INC(font_variant_generation_invalidations);
                if (e->variant != NULL) {
                    wlx_sdl3_evict_text_cache_for_variant(e->variant);
                    TTF_CloseFont(e->variant);
                }
                wlx_zero_struct(*e);
                if (free_slot < 0) free_slot = i;
                continue;
            }
            WLX_SDL3_PERF_INC(font_variant_hits);
            e->last_use = ++g_wlx_sdl3_font_variant_cursor;
            return e->variant;
        }

        if (e->base_font == NULL) {
            if (free_slot < 0) free_slot = i;
        } else if (e->last_use < lru_stamp) {
            lru_stamp = e->last_use;
            lru_slot = i;
        }
    }

    WLX_SDL3_PERF_INC(font_variant_misses);

    int slot = (free_slot >= 0) ? free_slot : lru_slot;
    WLX_SDL3_Font_Variant *e = &g_wlx_sdl3_font_variants[slot];
    if (e->variant != NULL) {
        // LRU eviction: evict any retained TTF_Text dependents before
        // releasing the variant they reference.
        WLX_SDL3_PERF_INC(font_variant_evictions);
        wlx_sdl3_evict_text_cache_for_variant(e->variant);
        TTF_CloseFont(e->variant);
        wlx_zero_struct(*e);
    }

    TTF_Font *variant = TTF_CopyFont(base_font);
    if (variant == NULL) {
        WLX_SDL3_PERF_INC(font_variant_fallback_resolutions);
        return NULL;
    }
    if (!TTF_SetFontSize(variant, (float)font_size * scale)) {
        TTF_CloseFont(variant);
        WLX_SDL3_PERF_INC(font_variant_fallback_resolutions);
        return NULL;
    }
    WLX_SDL3_PERF_INC(ttf_set_font_char_spacing_calls);
    if (!TTF_SetFontCharSpacing(variant, (int)floorf((float)spacing * scale + 0.5f))) {
        TTF_CloseFont(variant);
        WLX_SDL3_PERF_INC(font_variant_fallback_resolutions);
        return NULL;
    }

    WLX_SDL3_PERF_INC(font_variant_creates);
    e->base_font       = base_font;
    e->variant         = variant;
    e->font_size       = font_size;
    e->spacing         = spacing;
    e->scale           = scale;
    e->base_generation = base_gen;
    e->last_use        = ++g_wlx_sdl3_font_variant_cursor;
    return variant;
#else
    WLX_UNUSED(spacing);
    WLX_UNUSED(scale);
    WLX_SDL3_PERF_INC(font_variant_fallback_resolutions);
    return NULL;
#endif
}

// ----------------------------------------------------------------------------
// SDL_ttf: drawing and measuring
//
// Setting the font size, and drawing and measuring a span through SDL_ttf.
// ----------------------------------------------------------------------------

static inline void wlx_sdl3_set_font_size(TTF_Font *font, int font_size) {
    if (font == NULL || font_size <= 0) return;

    float target = (float)font_size * g_wlx_sdl3.scale;
    float current = TTF_GetFontSize(font);
    if (current < target - 0.01f || current > target + 0.01f) {
        WLX_SDL3_PERF_INC(set_font_size_calls);
        TTF_SetFontSize(font, target);
    }
}

// Custom-font draw for wlx_sdl3_draw_text_slice, which never passes an
// empty span.
// Resolves a stable effective-font variant first; when the variant is
// available and a retained TTF_Text is in the cache, draws from the cached
// object with TTF_SetTextColor applied per draw under a redundancy skip. On
// retained-cache miss/failure falls through to the per-call
// TTF_CreateText path, then to the surface-to-texture path.
static inline void wlx_sdl3_draw_ttf_text(
        TTF_Font *base_font, const char *text, size_t slice_len,
        float x, float y, WLX_Text_Style style)
{
    float draw_x = wlx_sdl3_snap_text_coord(WLX_SDL3_PX(x));
    float draw_y = wlx_sdl3_snap_text_coord(WLX_SDL3_PX(y));
    TTF_Font *variant = wlx_sdl3_get_font_variant(base_font, style.font_size, style.spacing, g_wlx_sdl3.scale);
    TTF_Font *font = (variant != NULL) ? variant : base_font;
    if (variant == NULL) {
        wlx_sdl3_set_font_size(font, style.font_size);
    }

    TTF_TextEngine *engine = wlx_sdl3_get_text_engine();
    if (engine != NULL) {
#if WLX_SDL3_HAS_TEXT_CACHE
        if (variant != NULL) {
            WLX_SDL3_Text_Cache_Entry *entry = wlx_sdl3_get_text_cache_entry(
                    engine, variant, text, slice_len);

            if (entry != NULL) {

                Uint32 packed_color =
                    ((Uint32)style.color.r << 24)
                    | ((Uint32)style.color.g << 16)
                    | ((Uint32)style.color.b << 8)
                    | (Uint32)style.color.a;

                if (!entry->last_color_set || entry->last_color_rgba32 != packed_color) {
                    TTF_SetTextColor(entry->text,
                        style.color.r, style.color.g,
                        style.color.b, style.color.a);
                    entry->last_color_rgba32 = packed_color;
                    entry->last_color_set    = true;
                    WLX_SDL3_PERF_INC(text_cache_color_mutations);
                } else {
                    WLX_SDL3_PERF_INC(text_cache_color_skips);
                }
                WLX_SDL3_PERF_INC(text_engine_draw_calls);
                if (TTF_DrawRendererText(entry->text, draw_x, draw_y)) {
                    return;
                }
            }
        }
#endif
        WLX_SDL3_PERF_INC(ttf_text_creates);
        TTF_Text *ttext = TTF_CreateText(engine, font, text, slice_len);
        if (ttext != NULL) {
            TTF_SetTextColor(ttext,
                style.color.r, style.color.g, style.color.b, style.color.a);
            WLX_SDL3_PERF_INC(text_engine_draw_calls);
            bool drew = TTF_DrawRendererText(ttext, draw_x, draw_y);
            WLX_SDL3_PERF_INC(ttf_text_destroys);
            TTF_DestroyText(ttext);
            if (drew) return;
        }
    }

    WLX_SDL3_PERF_INC(text_engine_fallback_draw_calls);
    SDL_Color fg = wlx_sdl3_to_color(style.color);
    WLX_SDL3_PERF_INC(ttf_render_text_blended_calls);
    SDL_Surface *surf = TTF_RenderText_Blended(font, text, slice_len, fg);
    if (surf) {
        WLX_SDL3_PERF_INC(create_texture_from_surface_calls);
        SDL_Texture *tex = SDL_CreateTextureFromSurface(g_wlx_sdl3.renderer, surf);
        if (tex) {
            SDL_FRect dst = { draw_x, draw_y, (float)surf->w, (float)surf->h };
            WLX_SDL3_PERF_INC(render_texture_calls);
            SDL_RenderTexture(g_wlx_sdl3.renderer, tex, NULL, &dst);
            WLX_SDL3_PERF_INC(destroy_texture_calls);
            SDL_DestroyTexture(tex);
        }
        WLX_SDL3_PERF_INC(destroy_surface_calls);
        SDL_DestroySurface(surf);
    }
}

// Custom-font measure for wlx_sdl3_measure_text_slice, which passes an empty
// span as "" (SDL_ttf's length 0 would otherwise mean the whole
// NUL-terminated string). Resolves a stable effective-font
// variant first; when the variant is available and the retained text cache
// returns an entry, returns its TTF_GetTextSize dimensions (warming the draw
// cache during build phase). On retained-cache miss/failure falls through to
// TTF_GetStringSize on the variant, or to the shared base font with
// wlx_sdl3_set_font_size when the variant itself is unavailable (spacing
// ignored on that path).
static inline void wlx_sdl3_measure_ttf_text(
        TTF_Font *base_font, const char *text, size_t slice_len,
        WLX_Text_Style style, float *out_w, float *out_h)
{
    TTF_Font *variant = wlx_sdl3_get_font_variant(base_font, style.font_size, style.spacing, g_wlx_sdl3.scale);
    TTF_Font *font = (variant != NULL) ? variant : base_font;
    if (variant == NULL) {
        wlx_sdl3_set_font_size(font, style.font_size);
    }

#if WLX_SDL3_HAS_TEXT_CACHE
    if (variant != NULL) {
        TTF_TextEngine *engine = wlx_sdl3_get_text_engine();
        if (engine != NULL) {
            WLX_SDL3_Text_Cache_Entry *entry = wlx_sdl3_get_text_cache_entry(
                    engine, variant, text, slice_len);

            if (entry != NULL) {
                *out_w = entry->cached_w;
                *out_h = entry->cached_h;
                return;
            }
        }
    }
#endif

    int w = 0, h = 0;
    WLX_SDL3_PERF_INC(ttf_get_string_size_calls);
    TTF_GetStringSize(font, text, slice_len, &w, &h);
    *out_w = (float)w / g_wlx_sdl3.scale;
    *out_h = (float)h / g_wlx_sdl3.scale;
}
#endif

#ifdef SDL_TTF_VERSION
// Close every live variant in the table and reset bookkeeping. Safe before
// first use and idempotent across repeated calls. Variants are not
// renderer-bound, so this does not depend on g_wlx_sdl3.renderer.
static inline void wlx_sdl3_destroy_font_variants(void) {
#if WLX_SDL3_HAS_FONT_VARIANTS
    for (int i = 0; i < WLX_SDL3_FONT_VARIANT_CAP; ++i) {
        WLX_SDL3_Font_Variant *e = &g_wlx_sdl3_font_variants[i];
        if (e->variant != NULL) TTF_CloseFont(e->variant);
        wlx_zero_struct(*e);
    }
    g_wlx_sdl3_font_variant_cursor = 0;
#endif
}
#endif

// Public flush for backend-owned SDL3 text state. Safe to call before first
// draw and around renderer replacement. Teardown order:
//   1. Retained TTF_Text cache (depends on the renderer text engine and on
//      backend-owned variants).
//   2. Backend-owned font variants (depend on user-owned base fonts).
//   3. Renderer text engine (depends on the active SDL renderer).
// Callers must invoke this before TTF_CloseFont() on any base font handle
// previously passed to the SDL3 backend, since variants share the underlying
// font file with the base and retained TTF_Text entries reference variants.
static inline void wlx_sdl3_text_cache_clear(void) {
#ifdef SDL_TTF_VERSION
    wlx_sdl3_destroy_text_cache();
    wlx_sdl3_destroy_font_variants();
    wlx_sdl3_destroy_text_engine();
#endif
}

// The draw_text callback: an explicit byte span.
// Uses SDL3_ttf with exact length for custom fonts; falls back to a
// null-terminated copy for the debug font path.
static inline void wlx_sdl3_draw_text_slice(
        const char *text, size_t slice_len, float x, float y, WLX_Text_Style style, void *user) {
    WLX_UNUSED(user);
    assert(g_wlx_sdl3.renderer != NULL && "SDL3 renderer is not set");
    if (text == NULL || slice_len == 0) return;

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(draw_text_calls);

#ifdef SDL_TTF_VERSION
    if (style.font != WLX_FONT_DEFAULT) {
        TTF_Font *font = (TTF_Font *)(uintptr_t)style.font;
        wlx_sdl3_draw_ttf_text(font, text, slice_len, x, y, style);
        WLX_SDL3_SCOPE_END(text_draw_ns);
        return;
    }
#endif

    // Fallback: debug font (SDL_RenderDebugText requires null-terminated).
    // Always copy, through the core's WLX_CStr_Tmp: probing text[slice_len]
    // for an existing terminator would read one byte past the slice, and
    // spans may end exactly at the end of an allocation.
    {
        WLX_CStr_Tmp tmp;
        const char *cstr = wlx_cstr_tmp_begin(&tmp, text, slice_len);
        if (cstr == NULL) {
            WLX_SDL3_SCOPE_END(text_draw_ns);
            return;
        }
        SDL_Color sc = wlx_sdl3_to_color(style.color);
        WLX_SDL3_PERF_INC(set_draw_blend_mode_calls);
        SDL_SetRenderDrawBlendMode(g_wlx_sdl3.renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(g_wlx_sdl3.renderer, sc.r, sc.g, sc.b, sc.a);
        SDL_RenderDebugText(g_wlx_sdl3.renderer,
            wlx_sdl3_snap_text_coord(WLX_SDL3_PX(x)), wlx_sdl3_snap_text_coord(WLX_SDL3_PX(y)), cstr);
        wlx_cstr_tmp_end(&tmp);
    }
    WLX_SDL3_SCOPE_END(text_draw_ns);
}

// The measure_text callback: an explicit byte span.
// Uses SDL3_ttf with exact length for custom fonts; falls back to codepoint
// estimation for the debug font path.
static inline void wlx_sdl3_measure_text_slice(
        const char *text, size_t slice_len, WLX_Text_Style style,
        float *out_w, float *out_h, void *user) {
    WLX_UNUSED(user);
    if (out_w == NULL || out_h == NULL) return;
    // Wollix slices treat length 0 as an empty span (zero width, line
    // height), but the TTF paths below inherit SDL_ttf's "0 means
    // NUL-terminated" convention and would measure everything up to the
    // next NUL - for a widget's empty caret prefix that is the rest of
    // the document. Point the whole-string convention at an empty string.
    if (text == NULL || slice_len == 0) text = "";

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(measure_text_calls);

#ifdef SDL_TTF_VERSION
    if (style.font != WLX_FONT_DEFAULT) {
        TTF_Font *base_font = (TTF_Font *)(uintptr_t)style.font;
        wlx_sdl3_measure_ttf_text(base_font, text, slice_len, style, out_w, out_h);
        WLX_SDL3_SCOPE_END(text_measure_ns);
        return;
    }
#endif

    // Fallback: debug font estimation using codepoint count in the span.
    float glyph_w = (style.font_size > 0) ? (style.font_size * 0.5f) : 8.0f;
    float glyph_h = (style.font_size > 0) ? (float)style.font_size : 8.0f;

    size_t codepoints = wlx_utf8_slicelen(text, slice_len);

    if (codepoints == 0) {
        *out_w = glyph_w;
        *out_h = glyph_h;
    } else {
        *out_w = (float)codepoints * glyph_w;
        *out_h = glyph_h;
    }
    WLX_SDL3_SCOPE_END(text_measure_ns);
}

#ifdef SDL_TTF_VERSION
// The shaped run's cluster pens at the unit ends, filled until a cluster
// the pen rule cannot place (see wlx_sdl3_measure_text_advances); returns
// the units filled.
static inline size_t wlx_sdl3_fill_cluster_advances(TTF_Text *ttext, TTF_Font *variant,
        const char *text, size_t len, const size_t *unit_ends, size_t unit_count,
        float *out_advances) {
    size_t filled = 0;
    // Walk the shaped clusters once: TTF_GetTextSubString(0)
    // finds the first cluster, TTF_GetNextTextSubString steps
    // by cluster_index. (TTF_GetTextSubStringsForRange is a
    // per-line merge, not per-cluster, so it cannot serve
    // intra-line advances.)
    int run_w = 0, run_h = 0;
    int outline = TTF_GetFontOutline(variant);
    TTF_SubString cluster;
    if (TTF_GetTextSize(ttext, &run_w, &run_h)
        && TTF_GetTextSubString(ttext, 0, &cluster)) {
        float prev = 0.0f;
        for (size_t u = 0; u < unit_count; u++) {
            size_t e = unit_ends[u];
            bool walk_ok = true;
            while (!(cluster.flags & TTF_SUBSTRING_TEXT_END)
                && (size_t)cluster.offset < e) {
                TTF_SubString next;
                if (!TTF_GetNextTextSubString(ttext, &cluster, &next)
                    || next.cluster_index == cluster.cluster_index) {
                    walk_ok = false;
                    break;
                }
                cluster = next;
            }
            if (!walk_ok) break;
            float pen = (float)run_w;
            if (!(cluster.flags & TTF_SUBSTRING_TEXT_END) && (size_t)cluster.offset < len) {
                if ((cluster.flags & TTF_SUBSTRING_DIRECTION_MASK) == TTF_DIRECTION_RTL) break;
                // The cluster's first codepoint, decoded from a
                // zero-padded copy: the run is not terminated.
                char cp_bytes[5] = {0};
                size_t avail = len - (size_t)cluster.offset;
                memcpy(cp_bytes, text + cluster.offset, avail < 4 ? avail : 4);
                uint32_t cp = 0;
                (void)wlx_utf8_decode(cp_bytes, &cp);
                int minx = 0, maxx = 0;
                if (!TTF_GetGlyphMetrics(variant, cp, &minx, &maxx, NULL, NULL, NULL)) break;
                // An inked glyph must be the codepoint's own:
                // the same ink width (a blank glyph's rect is
                // its advance box instead).
                if (maxx > minx && cluster.rect.w + 2 * outline != maxx - minx) break;
                pen = (float)(cluster.rect.x - minx);
            }
            float advance = pen / g_wlx_sdl3.scale;
            if (advance < prev) break;
            out_advances[u] = advance;
            prev = advance;
            filled = u + 1;
        }
    }
    return filled;
}
#endif

// Cumulative advances at each requested unit end of one run, read from the
// shaped TTF_Text cluster geometry (requires SDL_ttf >= 3.3.0, the same
// floor as the font-variant machinery this reuses). The run resolves one
// TTF_Text - the retained draw-cache entry when available, a transient
// otherwise - and walks its clusters once. A cluster's rect is the ink box
// of its glyphs, not its advance cell: rect.x is the shaped pen position
// plus the glyph's left bearing (SDL_ttf's sz_left, which
// TTF_GetGlyphMetrics reports as minx), and a blank glyph carries its
// advance box. So a unit end reports the pen position of the first cluster
// starting at or after it - rect.x minus the bearing of the glyph the
// cluster's first codepoint maps to - which puts carets and colour-span
// edges on the cell boundaries the shaped draw used rather than on the
// next glyph's ink. A unit end inside a cluster (ligature/combining
// sequence) snaps to the cluster's trailing edge, the next cluster's pen,
// and the run end reports the run's TTF_GetTextSize width, the value the
// slice measure gives for the whole run. The bearing is known only for
// the codepoint's own glyph, so a cluster whose ink width differs from it
// (a contextual alternate or ligature glyph, a mark joined to its base)
// ends the fill early, as do a right-to-left cluster and a decreasing
// position: the core measures the rest of the run by prefix.
// The debug-font path mirrors the slice measure's codepoint estimation.
// Returns 0 (core falls back to per-unit prefix measures) when the TTF
// machinery is unavailable.
static inline size_t wlx_sdl3_measure_text_advances(const char *text, size_t len,
        WLX_Text_Style style, const size_t *unit_ends, size_t unit_count,
        float *out_advances, void *user) {
    WLX_UNUSED(user);
    if (text == NULL || unit_ends == NULL || out_advances == NULL || unit_count == 0)
        return 0;

    WLX_SDL3_SCOPE_BEGIN();
    WLX_SDL3_PERF_INC(measure_text_calls);

#ifdef SDL_TTF_VERSION
    if (style.font != WLX_FONT_DEFAULT) {
        size_t filled = 0;
        TTF_Font *base_font = (TTF_Font *)(uintptr_t)style.font;
        TTF_Font *variant = wlx_sdl3_get_font_variant(base_font, style.font_size, style.spacing, g_wlx_sdl3.scale);
        TTF_TextEngine *engine = wlx_sdl3_get_text_engine();
        if (variant != NULL && engine != NULL) {
            TTF_Text *ttext = NULL;
            bool transient = false;
#if WLX_SDL3_HAS_TEXT_CACHE
            WLX_SDL3_Text_Cache_Entry *entry = wlx_sdl3_get_text_cache_entry(
                engine, variant, text, len);
            if (entry != NULL) ttext = entry->text;
#endif
            if (ttext == NULL) {
                ttext = TTF_CreateText(engine, variant, text, len);
                transient = true;
            }
            if (ttext != NULL) {
                filled = wlx_sdl3_fill_cluster_advances(ttext, variant, text, len,
                    unit_ends, unit_count, out_advances);
                if (transient) TTF_DestroyText(ttext);
            }
        }
        WLX_SDL3_SCOPE_END(text_measure_ns);
        return filled;
    }
#endif

    // Debug-font estimation: the slice measure's codepoint model,
    // accumulated per unit span.
    float glyph_w = (style.font_size > 0) ? (style.font_size * 0.5f) : 8.0f;
    size_t codepoints = 0;
    size_t prev = 0;
    for (size_t u = 0; u < unit_count; u++) {
        size_t e = unit_ends[u];
        if (e > prev && e <= len) {
            codepoints += wlx_utf8_slicelen(text + prev, e - prev);
            prev = e;
        }
        out_advances[u] = (float)codepoints * glyph_w;
    }
    WLX_SDL3_SCOPE_END(text_measure_ns);
    return unit_count;
}

#ifdef SDL_TTF_VERSION
static inline WLX_Font wlx_font_from_sdl3(TTF_Font *font) {
    return (WLX_Font)(uintptr_t)font;
}
#endif

// ============================================================================
// Input
//
// The event watch and the frame's input: keys, mouse, wheel, committed text
// and the composition, and the text input area and IME hints pushed to SDL.
// ============================================================================

static inline SDL_Scancode wlx_sdl3_to_scancode(WLX_Key_Code key) {
    switch (key) {
        case WLX_KEY_NONE: return SDL_SCANCODE_UNKNOWN;
        case WLX_KEY_ESCAPE: return SDL_SCANCODE_ESCAPE;
        case WLX_KEY_ENTER: return SDL_SCANCODE_RETURN;
        case WLX_KEY_BACKSPACE: return SDL_SCANCODE_BACKSPACE;
        case WLX_KEY_TAB: return SDL_SCANCODE_TAB;
        case WLX_KEY_SPACE: return SDL_SCANCODE_SPACE;
        case WLX_KEY_LEFT: return SDL_SCANCODE_LEFT;
        case WLX_KEY_RIGHT: return SDL_SCANCODE_RIGHT;
        case WLX_KEY_UP: return SDL_SCANCODE_UP;
        case WLX_KEY_DOWN: return SDL_SCANCODE_DOWN;
        case WLX_KEY_A: return SDL_SCANCODE_A;
        case WLX_KEY_B: return SDL_SCANCODE_B;
        case WLX_KEY_C: return SDL_SCANCODE_C;
        case WLX_KEY_D: return SDL_SCANCODE_D;
        case WLX_KEY_E: return SDL_SCANCODE_E;
        case WLX_KEY_F: return SDL_SCANCODE_F;
        case WLX_KEY_G: return SDL_SCANCODE_G;
        case WLX_KEY_H: return SDL_SCANCODE_H;
        case WLX_KEY_I: return SDL_SCANCODE_I;
        case WLX_KEY_J: return SDL_SCANCODE_J;
        case WLX_KEY_K: return SDL_SCANCODE_K;
        case WLX_KEY_L: return SDL_SCANCODE_L;
        case WLX_KEY_M: return SDL_SCANCODE_M;
        case WLX_KEY_N: return SDL_SCANCODE_N;
        case WLX_KEY_O: return SDL_SCANCODE_O;
        case WLX_KEY_P: return SDL_SCANCODE_P;
        case WLX_KEY_Q: return SDL_SCANCODE_Q;
        case WLX_KEY_R: return SDL_SCANCODE_R;
        case WLX_KEY_S: return SDL_SCANCODE_S;
        case WLX_KEY_T: return SDL_SCANCODE_T;
        case WLX_KEY_U: return SDL_SCANCODE_U;
        case WLX_KEY_V: return SDL_SCANCODE_V;
        case WLX_KEY_W: return SDL_SCANCODE_W;
        case WLX_KEY_X: return SDL_SCANCODE_X;
        case WLX_KEY_Y: return SDL_SCANCODE_Y;
        case WLX_KEY_Z: return SDL_SCANCODE_Z;
        case WLX_KEY_0: return SDL_SCANCODE_0;
        case WLX_KEY_1: return SDL_SCANCODE_1;
        case WLX_KEY_2: return SDL_SCANCODE_2;
        case WLX_KEY_3: return SDL_SCANCODE_3;
        case WLX_KEY_4: return SDL_SCANCODE_4;
        case WLX_KEY_5: return SDL_SCANCODE_5;
        case WLX_KEY_6: return SDL_SCANCODE_6;
        case WLX_KEY_7: return SDL_SCANCODE_7;
        case WLX_KEY_8: return SDL_SCANCODE_8;
        case WLX_KEY_9: return SDL_SCANCODE_9;
        case WLX_KEY_DELETE: return SDL_SCANCODE_DELETE;
        case WLX_KEY_HOME: return SDL_SCANCODE_HOME;
        case WLX_KEY_END: return SDL_SCANCODE_END;
        case WLX_KEY_PAGE_UP: return SDL_SCANCODE_PAGEUP;
        case WLX_KEY_PAGE_DOWN: return SDL_SCANCODE_PAGEDOWN;
        case WLX_KEY_F1: return SDL_SCANCODE_F1;
        case WLX_KEY_F2: return SDL_SCANCODE_F2;
        case WLX_KEY_F3: return SDL_SCANCODE_F3;
        case WLX_KEY_F4: return SDL_SCANCODE_F4;
        case WLX_KEY_F5: return SDL_SCANCODE_F5;
        case WLX_KEY_F6: return SDL_SCANCODE_F6;
        case WLX_KEY_F7: return SDL_SCANCODE_F7;
        case WLX_KEY_F8: return SDL_SCANCODE_F8;
        case WLX_KEY_F9: return SDL_SCANCODE_F9;
        case WLX_KEY_F10: return SDL_SCANCODE_F10;
        case WLX_KEY_F11: return SDL_SCANCODE_F11;
        case WLX_KEY_F12: return SDL_SCANCODE_F12;
        case WLX_KEY_INSERT: return SDL_SCANCODE_INSERT;
        case WLX_KEY_COUNT: return SDL_SCANCODE_UNKNOWN;
    }
    return SDL_SCANCODE_UNKNOWN;
}

// The Wollix key an SDL scancode stands for; WLX_KEY_NONE for one it does not
// map.
static inline WLX_Key_Code wlx_sdl3_key_of(SDL_Scancode scancode) {
    if (scancode == SDL_SCANCODE_UNKNOWN) return WLX_KEY_NONE;
    for (int k = 1; k < WLX_KEY_COUNT; k++) {
        if (wlx_sdl3_to_scancode((WLX_Key_Code)k) == scancode) return (WLX_Key_Code)k;
    }
    return WLX_KEY_NONE;
}

// A press that types text: a letter, a digit or Space, with neither Ctrl nor
// Super held. Every other press has a frame of its own (wlx_process_sdl3_input).
static inline bool wlx_sdl3_types_text(WLX_Key_Code key, uint32_t mods) {
    if (mods & (WLX_MOD_CTRL | WLX_MOD_SUPER)) return false;
    return key == WLX_KEY_SPACE || (key >= WLX_KEY_A && key <= WLX_KEY_Z)
        || (key >= WLX_KEY_0 && key <= WLX_KEY_9);
}

// SDL's modifier state as WLX_Key_Mod bits.
static inline uint32_t wlx_sdl3_mods(SDL_Keymod mod) {
    uint32_t m = 0;
    if (mod & SDL_KMOD_SHIFT) m |= WLX_MOD_SHIFT;
    if (mod & SDL_KMOD_CTRL)  m |= WLX_MOD_CTRL;
    if (mod & SDL_KMOD_ALT)   m |= WLX_MOD_ALT;
    if (mod & SDL_KMOD_GUI)   m |= WLX_MOD_SUPER;
    return m;
}
// The composition is over: the next frame's input carries no string, so the
// focused widget drops its tentative span.
static void wlx_sdl3_clear_preedit(void) {
    g_wlx_sdl3.preedit[0] = '\0';
    g_wlx_sdl3.preedit_cursor = -1;
    g_wlx_sdl3.preedit_sel = -1;
}

// Hand SDL the stored anchor again after the window moved. SDL's X11
// driver forwards the caret position only when its window coordinates
// change, and the input method turned them into a screen position when it
// received them, so its candidate window would stay where the window was
// until the caret next moves. The one-pixel detour makes SDL forward the
// unchanged position. Other video drivers anchor relative to the window.
static void wlx_sdl3_resend_text_input_area(void) {
    if (!g_wlx_sdl3.text_active || g_wlx_sdl3.renderer == NULL) return;
    const char *driver = SDL_GetCurrentVideoDriver();
    if (driver == NULL || strcmp(driver, "x11") != 0) return;
    SDL_Window *window = SDL_GetRenderWindow(g_wlx_sdl3.renderer);
    if (window == NULL) return;
    SDL_Rect nudged = g_wlx_sdl3.area_rect;
    nudged.h += 1;
    SDL_SetTextInputArea(window, &nudged, g_wlx_sdl3.area_cursor);
    SDL_SetTextInputArea(window, &g_wlx_sdl3.area_rect, g_wlx_sdl3.area_cursor);
}

static bool wlx_sdl3_event_watch(void *userdata, SDL_Event *event) {
    WLX_UNUSED(userdata);

    if (event == NULL) return true;

    switch (event->type) {
        case SDL_EVENT_MOUSE_WHEEL: {
            // Raw float detents on both axes: the input contract forbids
            // adapter-side quantizing, so precision trackpads keep their
            // fractions. Flipped ("natural") scrolling reports inverted
            // values; undo it so positive stays up.
            float wy = event->wheel.y;
            float wx = event->wheel.x;
            if (event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
                wy = -wy;
                wx = -wx;
            }
            g_wlx_sdl3.wheel_delta   += wy;
            g_wlx_sdl3.wheel_delta_x += wx;
            break;
        }
        case SDL_EVENT_TEXT_INPUT: {
            // Committed text accumulates across the frame's events, until
            // the first codepoint that does not fit: that ends the frame's
            // burst, so a later short event cannot land after a gap.
            if (g_wlx_sdl3.text_overflowed || event->text.text == NULL) break;
            size_t src_len = strlen(event->text.text);
            size_t len = wlx_utf8_append_whole(g_wlx_sdl3.text_input,
                sizeof(g_wlx_sdl3.text_input), g_wlx_sdl3.text_len, event->text.text, src_len);
            g_wlx_sdl3.text_overflowed = len - g_wlx_sdl3.text_len < src_len;
            g_wlx_sdl3.text_len = len;
            break;
        }
        case SDL_EVENT_TEXT_EDITING: {
            // The composition string is state: each event carries the whole
            // current string, an empty one ends the composition. Ignored
            // while text input is off (a stale event after a stop).
            if (!g_wlx_sdl3.text_active) break;
            const char *edit = event->edit.text != NULL ? event->edit.text : "";
            (void)wlx_utf8_append_whole(g_wlx_sdl3.preedit, sizeof(g_wlx_sdl3.preedit), 0,
                edit, strlen(edit));
            g_wlx_sdl3.preedit_cursor = (int32_t)event->edit.start;
            g_wlx_sdl3.preedit_sel = (int32_t)event->edit.length;
            break;
        }
        case SDL_EVENT_WINDOW_FOCUS_LOST: {
            // The input method ends or abandons its composition when the
            // window loses focus, and an unfocused window is sent no editing
            // event to say so. Without this the string would stay in the
            // widget while the next key press is no longer the method's.
            wlx_sdl3_clear_preedit();
            break;
        }
        case SDL_EVENT_WINDOW_MOVED: {
            // Acted on in the pump, once per frame however many arrive.
            g_wlx_sdl3.area_moved = true;
            break;
        }
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED: {
            // The loop stops for these without its picture changing, so the
            // frame it draws on the way out schedules nothing; the wait
            // after it must not block (wlx_sdl3_wait_frame).
            SDL_SetAtomicInt(&g_wlx_sdl3.close_pending, 1);
            break;
        }
        case SDL_EVENT_KEY_DOWN: {
            // OS auto-repeat ticks, and each initial press with the modifiers
            // of its own event: the polled state would miss a key that went
            // down and up between two frames, and the modifiers held when the
            // frame runs need not be the ones the key was pressed with.
            WLX_Key_Code key = wlx_sdl3_key_of(event->key.scancode);
            if (key == WLX_KEY_NONE) break;
            if (event->key.repeat) {
                g_wlx_sdl3.key_repeated[key] = true;
            } else if (g_wlx_sdl3.press_count < WLX_SDL3_PRESS_QUEUE) {
                g_wlx_sdl3.presses[g_wlx_sdl3.press_count].key = key;
                g_wlx_sdl3.presses[g_wlx_sdl3.press_count].mods = wlx_sdl3_mods(event->key.mod);
                g_wlx_sdl3.presses[g_wlx_sdl3.press_count].text_at = g_wlx_sdl3.text_len;
                g_wlx_sdl3.press_count++;
            } else {
                g_wlx_sdl3.press_overflow = true;
            }
            break;
        }
        default:
            break;
    }

    return true;
}

static inline void wlx_process_sdl3_input(WLX_Context *ctx) {
    if (!g_wlx_sdl3.scale_fresh) wlx_sdl3_refresh_scale();
    g_wlx_sdl3.scale_fresh = false;

    SDL_PumpEvents();

    if (g_wlx_sdl3.area_moved) {
        g_wlx_sdl3.area_moved = false;
        wlx_sdl3_resend_text_input_area();
    }

    // Touch arrives through the same mouse state: SDL3 synthesizes mouse
    // events for single-finger touch by default (SDL_TOUCH_MOUSEID), so no
    // finger-event handling is needed here.
    float mx = 0.0f;
    float my = 0.0f;
    SDL_MouseButtonFlags mouse = SDL_GetMouseState(&mx, &my);
    // Window coordinates -> render pixels (the window's pixel density) ->
    // units. The adapter assumes the renderer's own scale and logical
    // presentation are left at their defaults: its geometry and root rect
    // are in raw output pixels.
    float rx = mx, ry = my;
    if (g_wlx_sdl3.renderer != NULL) {
        SDL_RenderCoordinatesFromWindow(g_wlx_sdl3.renderer, mx, my, &rx, &ry);
    }
    ctx->input.mouse_x = (int)(rx / g_wlx_sdl3.scale);
    ctx->input.mouse_y = (int)(ry / g_wlx_sdl3.scale);
    ctx->input.mouse_down = (mouse & SDL_BUTTON_LMASK) != 0;
    ctx->input.mouse_clicked = ctx->input.mouse_down && !g_wlx_sdl3.prev_mouse_down;
    g_wlx_sdl3.prev_mouse_down = ctx->input.mouse_down;
    ctx->input.mouse_right_down = (mouse & SDL_BUTTON_RMASK) != 0;
    ctx->input.mouse_right_clicked = ctx->input.mouse_right_down && !g_wlx_sdl3.prev_right_down;
    g_wlx_sdl3.prev_right_down = ctx->input.mouse_right_down;
    ctx->input.mouse_middle_down = (mouse & SDL_BUTTON_MMASK) != 0;
    ctx->input.mouse_middle_clicked = ctx->input.mouse_middle_down && !g_wlx_sdl3.prev_middle_down;
    g_wlx_sdl3.prev_middle_down = ctx->input.mouse_middle_down;

    // Held keys from the polled state; presses from the event watch's queue
    // (g_wlx_sdl3.presses), a batch from its head, whose modifiers become the
    // frame's. A pressed key may already be up.
    const bool *state = SDL_GetKeyboardState(NULL);
    bool overflow = g_wlx_sdl3.press_overflow;
    g_wlx_sdl3.press_overflow = false;
    for (int k = 0; k < WLX_KEY_COUNT; k++) {
        bool was_down = ctx->input.keys_down[k];
        bool is_down = false;

        SDL_Scancode scancode = wlx_sdl3_to_scancode((WLX_Key_Code)k);
        if (scancode != SDL_SCANCODE_UNKNOWN) {
            is_down = state[scancode];
        }

        ctx->input.keys_down[k] = is_down;
        ctx->input.keys_pressed[k] = overflow && is_down && !was_down;
        ctx->input.keys_repeated[k] = g_wlx_sdl3.key_repeated[k];
    }
    wlx_zero_struct(g_wlx_sdl3.key_repeated);

    // A frame carries one flag per key and one text, which the core applies
    // in its own order (the command chords before the text, the text before
    // Backspace and the arrows). So the frame takes the presses at the head
    // that share their modifiers, no key twice, and either a run of presses
    // that type text, with their text, or one press that types no text, with
    // none: the text that came before that press has a frame of its own
    // first, and the text after it waits for the frame after it. The rest
    // wait for the next frames, in order.
    bool no_text = false;   // the frame carries a press that types no text
    bool text_first = g_wlx_sdl3.press_count > 0
        && !wlx_sdl3_types_text(g_wlx_sdl3.presses[0].key, g_wlx_sdl3.presses[0].mods)
        && g_wlx_sdl3.presses[0].text_at > 0;   // this frame has the text before it
    if (g_wlx_sdl3.press_count > 0 && !text_first) {
        uint32_t mods = g_wlx_sdl3.presses[0].mods;
        bool typing = wlx_sdl3_types_text(g_wlx_sdl3.presses[0].key, mods);
        no_text = !typing;
        int taken = 0;
        while (taken < g_wlx_sdl3.press_count
                && g_wlx_sdl3.presses[taken].mods == mods
                && !ctx->input.keys_pressed[g_wlx_sdl3.presses[taken].key]
                && (taken == 0
                    || (typing && wlx_sdl3_types_text(g_wlx_sdl3.presses[taken].key, mods)))) {
            ctx->input.keys_pressed[g_wlx_sdl3.presses[taken].key] = true;
            taken++;
        }
        if (taken == 0) taken = 1;   // an overflow edge already reported it
        g_wlx_sdl3.press_count -= taken;
        memmove(g_wlx_sdl3.presses, g_wlx_sdl3.presses + taken,
                (size_t)g_wlx_sdl3.press_count * sizeof(g_wlx_sdl3.presses[0]));
        ctx->input.modifiers = mods;
    } else {
        ctx->input.modifiers = wlx_sdl3_mods(SDL_GetModState());
    }

    ctx->input.wheel_delta = g_wlx_sdl3.wheel_delta;
    g_wlx_sdl3.wheel_delta = 0.0f;
    ctx->input.wheel_delta_x = g_wlx_sdl3.wheel_delta_x;
    g_wlx_sdl3.wheel_delta_x = 0.0f;

    // The frame's text is what came before the first press still waiting;
    // the text typed after it waits with it, so a frame never applies text
    // typed after a key it does not report. A frame with a press that types
    // no text takes none.
    size_t text_take = g_wlx_sdl3.text_len;
    if (g_wlx_sdl3.press_count > 0 && g_wlx_sdl3.presses[0].text_at < text_take) {
        text_take = g_wlx_sdl3.presses[0].text_at;
    }
    if (no_text) text_take = 0;
    wlx_zero_struct(ctx->input.text_input);
    if (text_take > 0) {
        size_t copy_len = text_take;
        if (copy_len > sizeof(ctx->input.text_input) - 1) {
            copy_len = sizeof(ctx->input.text_input) - 1;
        }
        memcpy(ctx->input.text_input, g_wlx_sdl3.text_input, copy_len);
    }
    size_t text_rest = g_wlx_sdl3.text_len - text_take;
    memmove(g_wlx_sdl3.text_input, g_wlx_sdl3.text_input + text_take, text_rest);
    memset(g_wlx_sdl3.text_input + text_rest, 0, sizeof(g_wlx_sdl3.text_input) - text_rest);
    g_wlx_sdl3.text_len = text_rest;
    for (int i = 0; i < g_wlx_sdl3.press_count; i++) {
        size_t at = g_wlx_sdl3.presses[i].text_at;
        g_wlx_sdl3.presses[i].text_at = at > text_take ? at - text_take : 0;
    }
    // A burst that hit the cap stays over while its text still waits.
    if (text_rest == 0) g_wlx_sdl3.text_overflowed = false;

    // The composition string persists between frames until the input
    // method replaces or ends it; it is state, not a per-frame stream.
    memcpy(ctx->input.preedit, g_wlx_sdl3.preedit, sizeof(ctx->input.preedit));
    ctx->input.preedit_cursor = g_wlx_sdl3.preedit_cursor;
    ctx->input.preedit_sel_len = g_wlx_sdl3.preedit_sel;
}

// The core's composition anchor: start text input (engaging the platform's
// input method and, on mobile, its keyboard) while an editable text widget
// has focus, stop it otherwise, and anchor the candidate window at the
// caret line. Units convert to render coordinates (WLX_SDL3_PX) and then
// to window coordinates, the reverse of the pump's mouse path. A change of
// field kind (multiline, password) while active restarts text input, since
// SDL takes those as start-time properties.
static inline void wlx_sdl3_set_text_input_area(const WLX_Text_Input_Area *area, void *user) {
    WLX_UNUSED(user);
    SDL_Window *window = (g_wlx_sdl3.renderer != NULL)
        ? SDL_GetRenderWindow(g_wlx_sdl3.renderer) : NULL;
    if (window == NULL || area == NULL) return;
    if (!area->active) {
        if (g_wlx_sdl3.text_active) {
            SDL_StopTextInput(window);
            g_wlx_sdl3.text_active = false;
        }
        // Whatever the input method still held is gone with the session.
        wlx_sdl3_clear_preedit();
        return;
    }
    if (!g_wlx_sdl3.text_active || g_wlx_sdl3.text_multiline != area->multiline
            || g_wlx_sdl3.text_password != area->password) {
        if (g_wlx_sdl3.text_active) SDL_StopTextInput(window);
        SDL_PropertiesID props = SDL_CreateProperties();
        if (props != 0) {
            SDL_SetNumberProperty(props, SDL_PROP_TEXTINPUT_TYPE_NUMBER,
                area->password ? SDL_TEXTINPUT_TYPE_TEXT_PASSWORD_HIDDEN : SDL_TEXTINPUT_TYPE_TEXT);
            SDL_SetBooleanProperty(props, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, area->multiline);
            SDL_StartTextInputWithProperties(window, props);
            SDL_DestroyProperties(props);
        } else {
            SDL_StartTextInput(window);
        }
        g_wlx_sdl3.text_active = true;
        g_wlx_sdl3.text_multiline = area->multiline;
        g_wlx_sdl3.text_password = area->password;
    }
    float x0, y0, x1, y1, cx, cy;
    SDL_RenderCoordinatesToWindow(g_wlx_sdl3.renderer,
        WLX_SDL3_PX(area->line.x), WLX_SDL3_PX(area->line.y), &x0, &y0);
    SDL_RenderCoordinatesToWindow(g_wlx_sdl3.renderer,
        WLX_SDL3_PX(area->line.x + area->line.w), WLX_SDL3_PX(area->line.y + area->line.h), &x1, &y1);
    SDL_RenderCoordinatesToWindow(g_wlx_sdl3.renderer,
        WLX_SDL3_PX(area->line.x + area->cursor), WLX_SDL3_PX(area->line.y), &cx, &cy);
    SDL_Rect rect = { (int)x0, (int)y0, (int)(x1 - x0), (int)(y1 - y0) };
    if (rect.w < 1) rect.w = 1;
    if (rect.h < 1) rect.h = 1;
    g_wlx_sdl3.area_rect = rect;
    g_wlx_sdl3.area_cursor = (int)(cx - x0);
    SDL_SetTextInputArea(window, &g_wlx_sdl3.area_rect, g_wlx_sdl3.area_cursor);
}

// Call before SDL_Init: Wollix draws the composition string inline in its
// text widgets, so the platform must not draw its own composition window
// (SDL_HINT_IME_IMPLEMENTED_UI is read at initialisation). Candidate lists
// stay the platform's.
//
// On X11 platforms the process also takes the environment's character type
// (LC_CTYPE alone) when it still has the "C" default; a host that already
// chose a locale keeps it. Inline composition makes Xlib walk every
// composition string with mblen() and no error check: under "C" a string
// with an ASCII character before a non-ASCII one never ends that walk and
// the application hangs inside the event pump. SDL selects the environment
// locale only while it opens the input method and then restores the old
// one, so the process has to hold it itself. Where no other character type
// is available the hint is left unset and the platform draws the
// composition.
static inline void wlx_sdl3_ime_hints(void) {
#if defined(SDL_PLATFORM_UNIX) && !defined(SDL_PLATFORM_APPLE) \
    && !defined(SDL_PLATFORM_ANDROID) && !defined(SDL_PLATFORM_EMSCRIPTEN)
    const char *ctype = setlocale(LC_CTYPE, NULL);
    if (ctype == NULL || strcmp(ctype, "C") == 0 || strcmp(ctype, "POSIX") == 0) {
        ctype = setlocale(LC_CTYPE, "");
        if (ctype == NULL || strcmp(ctype, "C") == 0 || strcmp(ctype, "POSIX") == 0) return;
    }
#endif
    SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "composition");
}

// ============================================================================
// Frame, clipboard and cursor
//
// Content scale, the root rect, the frame wait and frame time, the clipboard,
// and the cursor shape.
// ============================================================================

static inline float wlx_sdl3_get_content_scale(void *user) {
    WLX_UNUSED(user);
    return g_wlx_sdl3.scale;
}

// The root rect for wlx_begin, in units: the renderer's output size in pixels
// over the current display scale, which this call re-reads.
static inline WLX_Rect wlx_sdl3_root_rect(void) {
    assert(g_wlx_sdl3.renderer != NULL && "SDL3 renderer is not set");
    wlx_sdl3_refresh_scale();
    g_wlx_sdl3.scale_fresh = true;
    int pw = 0, ph = 0;
    SDL_GetRenderOutputSize(g_wlx_sdl3.renderer, &pw, &ph);
    return (WLX_Rect){ 0, 0, (float)pw / g_wlx_sdl3.scale, (float)ph / g_wlx_sdl3.scale };
}

// Wait until the next frame is needed. Call it once per loop iteration,
// after SDL_RenderPresent and before the application polls its events, on
// the thread that runs the event loop:
//
//     wlx_end(ctx);
//     SDL_RenderPresent(renderer);
//     wlx_sdl3_wait_frame(ctx);
//
// It reads wlx_frame_delay: it returns at once when a frame is due now,
// waits for an event when nothing is scheduled, and otherwise waits for an
// event no longer than the delay. The event that ends the wait stays in the
// queue for the application's own SDL_PollEvent loop, and the adapter's
// event watch sees it as it arrives, so no input is lost.
//
// Key presses still waiting for frames of their own (a press made with other
// modifiers than the presses a frame took) make it return at once too.
//
// A quit or a window's close request queued since its previous call makes
// it return at once. A loop told to stop draws an unchanged frame on the way
// out, which schedules nothing, so without this an idle application would
// sit in the wait until some other event came. The note is used up by the
// call that returns for it: a loop that cancels the quit waits normally
// from the next call on.
//
// Calling it is the whole opt-in: a loop that never calls it produces every
// frame, as before. An application whose picture changes for a reason
// Wollix cannot see (its own animation, data arriving from elsewhere) asks
// with wlx_request_frame or wlx_request_frame_after, or pushes an SDL event
// to end the wait. In a WLX_FRAME_CHECK build it never waits, and under
// Emscripten, where the browser owns the loop, it returns at once.
static inline void wlx_sdl3_wait_frame(WLX_Context *ctx) {
#if defined(WLX_FRAME_CHECK) || defined(__EMSCRIPTEN__)
    WLX_UNUSED(ctx);
#else
    if (SDL_SetAtomicInt(&g_wlx_sdl3.close_pending, 0) != 0) return;
    // Presses, and text held back after a press that types no text, wait
    // for their frames.
    if (g_wlx_sdl3.press_count > 0 || g_wlx_sdl3.text_len > 0) return;
    float delay = wlx_frame_delay(ctx);
    if (delay < 0.0f) {
        (void)SDL_WaitEvent(NULL);
        return;
    }
    if (!(delay > 0.0f)) return;   // due now
    // Rounded up to a whole millisecond and kept inside the timeout's type.
    float ms = ceilf(delay * 1000.0f);
    Sint32 timeout = ms >= 2147483000.0f ? SDL_MAX_SINT32 : (Sint32)ms;
    if (timeout < 1) timeout = 1;
    (void)SDL_WaitEventTimeout(NULL, timeout);
#endif
}

// The core calls it exactly once per frame, whatever input handler the
// application passes, which makes it this adapter's frame hook: it counts
// the frame for the retained-text cache's eviction order.
static inline float wlx_sdl3_get_frame_time(void *user) {
    WLX_UNUSED(user);
#if WLX_SDL3_HAS_TEXT_CACHE
    wlx_cache_next_frame(&g_wlx_sdl3_text_index);
#endif
    Uint64 counter = SDL_GetPerformanceCounter();
    Uint64 frequency = SDL_GetPerformanceFrequency();

    if (g_wlx_sdl3.last_counter == 0 || frequency == 0) {
        g_wlx_sdl3.last_counter = counter;
        return 0.0f;
    }

    float frame_time = (float)(counter - g_wlx_sdl3.last_counter) / (float)frequency;
    g_wlx_sdl3.last_counter = counter;
    return frame_time;
}

// Upper bound for the clipboard transport buffers; text beyond it is
// truncated at a UTF-8 boundary. Overridable before include.
#ifndef WLX_SDL3_CLIPBOARD_MAX
#define WLX_SDL3_CLIPBOARD_MAX (16u * 1024u * 1024u)
#endif

static inline const char *wlx_sdl3_clipboard_get(void *user) {
    WLX_UNUSED(user);
    // SDL_GetClipboardText returns a heap string the caller must free. Copy
    // it into the reused buffer and free immediately so the returned pointer
    // is borrowed and valid until the next clipboard call (per the backend
    // contract), without capping the text at the transport.
    static char *buf = NULL;
    static size_t cap = 0;
    char *text = SDL_GetClipboardText();
    const char *copy = wlx_clipboard_cstr(&buf, &cap, text,
        text != NULL ? strlen(text) : 0, WLX_SDL3_CLIPBOARD_MAX);
    if (text != NULL) SDL_free(text);
    return copy != NULL ? copy : "";
}

static inline void wlx_sdl3_clipboard_set(const char *text, size_t len, void *user) {
    WLX_UNUSED(user);
    // SDL_SetClipboardText needs a NUL-terminated string; the same
    // grow-and-reuse copy as the get side.
    static char *buf = NULL;
    static size_t cap = 0;
    if (text == NULL) return;
    const char *copy = wlx_clipboard_cstr(&buf, &cap, text, len, WLX_SDL3_CLIPBOARD_MAX);
    if (copy != NULL) SDL_SetClipboardText(copy);
}

// SDL cursors are objects: each system cursor is created on its first use
// and kept in the window state (g_wlx_sdl3.cursors), which a re-bind resets,
// since SDL_Quit destroys every cursor. The core calls this only when the
// shape changes. The enum is append-only; this build check flags a new
// shape the map ignores.
_Static_assert(WLX_CURSOR_COUNT == 2, "update wlx_sdl3_set_cursor for the new WLX_Cursor_Shape");
static inline void wlx_sdl3_set_cursor(WLX_Cursor_Shape shape, void *user) {
    WLX_UNUSED(user);
    if ((int)shape < 0 || (int)shape >= WLX_CURSOR_COUNT) shape = WLX_CURSOR_ARROW;
    SDL_Cursor **slot = &g_wlx_sdl3.cursors[shape];
    if (*slot == NULL) {
        SDL_SystemCursor sys = (shape == WLX_CURSOR_IBEAM)
            ? SDL_SYSTEM_CURSOR_TEXT : SDL_SYSTEM_CURSOR_DEFAULT;
        *slot = SDL_CreateSystemCursor(sys);
        if (*slot == NULL) return;
    }
    SDL_SetCursor(*slot);
}

// ============================================================================
// Backend table and context
//
// The WLX_Backend table this adapter fills and wlx_context_init_sdl3.
// ============================================================================

static inline WLX_Backend wlx_backend_sdl3(SDL_Renderer *renderer) {
    g_wlx_sdl3 = wlx_sdl3_state_default;
    g_wlx_sdl3.renderer = renderer;

    WLX_Backend backend = (WLX_Backend){
        .contract_version = WLX_BACKEND_CONTRACT_VERSION,
        .user = NULL,
        .draw_rect = wlx_sdl3_draw_rect,
        .draw_rect_lines = wlx_sdl3_draw_rect_lines,
        .draw_rect_rounded = wlx_sdl3_draw_rect_rounded,
        .draw_rect_rounded_lines = wlx_sdl3_draw_rect_rounded_lines,
        .draw_circle = wlx_sdl3_draw_circle,
        .draw_ring = wlx_sdl3_draw_ring,
        .draw_line = wlx_sdl3_draw_line,
        .draw_text = wlx_sdl3_draw_text_slice,
        .measure_text = wlx_sdl3_measure_text_slice,
        .draw_texture = wlx_sdl3_draw_texture,
        .begin_scissor = wlx_sdl3_begin_scissor,
        .end_scissor = wlx_sdl3_end_scissor,
        .get_frame_time = wlx_sdl3_get_frame_time,
        .clipboard_get = wlx_sdl3_clipboard_get,
        .clipboard_set = wlx_sdl3_clipboard_set,
        .set_cursor = wlx_sdl3_set_cursor,
        .get_content_scale = wlx_sdl3_get_content_scale,
        .set_text_input_area = wlx_sdl3_set_text_input_area,
    };
    // Registered only where it can actually fill: cluster geometry needs
    // the font-variant machinery (SDL_ttf >= 3.3.0); a TTF build without
    // it stays on the per-unit fallback rather than paying a callback
    // that always declines. Without SDL_ttf every font resolves to the
    // debug estimation, which the callback mirrors exactly.
#if !defined(SDL_TTF_VERSION) || WLX_SDL3_HAS_FONT_VARIANTS
    backend.measure_text_advances = wlx_sdl3_measure_text_advances;
#endif
    return backend;
}

static inline void wlx_context_init_sdl3(WLX_Context *ctx, SDL_Window *window, SDL_Renderer *renderer) {
    WLX_HARD_ASSERT(ctx != NULL, "wlx_context_init_sdl3 requires a non-NULL context");
    assert(window != NULL);
    assert(renderer != NULL);
    WLX_UNUSED(window);   // read by the assert only; the window comes from the renderer

    // Removed first so a second init does not install it twice; added
    // every time because SDL_Quit drops it.
    SDL_RemoveEventWatch(wlx_sdl3_event_watch, NULL);
    SDL_AddEventWatch(wlx_sdl3_event_watch, NULL);

    // Text input is not started here: the core's composition anchor starts
    // it when an editable text widget takes focus and stops it when focus
    // leaves (wlx_sdl3_set_text_input_area), so the input method and any
    // on-screen keyboard follow the focused field.
    ctx->backend = wlx_backend_sdl3(renderer);
#ifdef SDL_TTF_VERSION
    // Retained text was made for the renderer before: drop it, as the
    // Raylib and web adapters drop their caches at init.
    wlx_sdl3_destroy_text_cache();
#endif
    // The core pushes the anchor only when it changes, and the adapter has
    // just forgotten it: clear the last pushed one so a field that keeps
    // its focus across the re-bind starts text input on this window.
    wlx_zero_struct(ctx->text_entry.applied);
    ctx->text_entry.applied_owner = 0;
    wlx_sdl3_refresh_scale();
#ifdef WLX_PERF
    wlx_perf_sdl3_install_timer(ctx);
#endif
}

#undef WLX_SDL3_PERF_INC
#undef WLX_SDL3_SCOPE_BEGIN
#undef WLX_SDL3_SCOPE_END

#endif // WOLLIX_SDL3_H_
