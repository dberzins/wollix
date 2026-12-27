/*
 * Copyright (c) 2026 Dainis Berzins
 * Licensed under the MIT License. See LICENSE file for full text.
 */

#ifndef WOLLIX_RAYLIB_H_
#define WOLLIX_RAYLIB_H_

// ============================================================================
// Include checks
//
// What must precede this header, and its C-only rule.
// ============================================================================

#if defined(__INTELLISENSE__) && !defined(WOLLIX_H_)
#include "wollix.h"
#endif

#ifndef WOLLIX_H_
#error "Include wollix.h before wollix_raylib.h"
#endif

#ifndef RAYLIB_H
#error "Include raylib.h before wollix.h when using wollix_raylib.h"
#endif

#ifdef __cplusplus
#error "wollix_raylib.h is not includable from C++: include it in the C file that defines WOLLIX_IMPLEMENTATION"
#endif

// ============================================================================
// Perf counters
//
// The adapter's WLX_PERF counters and its scope macros, empty without the
// flag.
// ============================================================================

// Cache key: the core's wlx_cache_key (font handle, size, spacing, byte
// length and wlx_hash_fnv1a64 of the text), without the bytes themselves; a
// hash collision is therefore a false hit. text_cache_collision_rejections
// counts entries of the same style and length but another hash met in a
// probe window.

#ifdef WLX_PERF
typedef struct {
    WLX_PERF_BACKEND_COMMON_FIELDS;
    uint64_t text_cache_lookups;
    uint64_t text_cache_hits;
    uint64_t text_cache_misses;
    uint64_t text_cache_evictions;
    uint64_t text_cache_collision_rejections;
} WLX_Perf_Raylib_Frame;

typedef struct {
    WLX_Perf_Raylib_Frame current;
    WLX_Perf_Raylib_Frame last;
    WLX_Perf_Backend_Clock clock;
} WLX_Perf_Raylib_State;

static WLX_Perf_Raylib_State g_wlx_perf_raylib_state = {0};

static inline uint64_t wlx_perf_raylib_timestamp(void *user) {
    double seconds;
    WLX_UNUSED(user);

    seconds = GetTime();
    if (seconds <= 0.0) return 0;
    return (uint64_t)(seconds * 1000000000.0);
}

static inline void wlx_perf_raylib_install_timer(WLX_Context *ctx) {
    wlx_perf_set_timer(ctx, wlx_perf_raylib_timestamp, NULL);
}

static inline void wlx_perf_raylib_begin_frame(uint64_t frame_index) {
    WLX_Perf_Raylib_State *st = &g_wlx_perf_raylib_state;
    wlx_zero_struct(st->current);
    st->current.frame_index = frame_index;
    st->current.timer_available = true;
    st->clock.timer_available = true;
    st->clock.timestamp = wlx_perf_raylib_timestamp;
    st->clock.timestamp_user = NULL;
    wlx_perf_backend_frame_begin(&st->clock);
}

static inline void wlx_perf_raylib_end_frame(uint64_t frame_index) {
    WLX_Perf_Raylib_State *st = &g_wlx_perf_raylib_state;
    if (!st->clock.capturing) return;
    if (frame_index != 0) st->current.frame_index = frame_index;
    st->last = st->current;
    wlx_perf_backend_frame_end(&st->clock);
}

static inline void wlx_perf_raylib_reset(void) {
    wlx_zero_struct(g_wlx_perf_raylib_state);
}

static inline const WLX_Perf_Raylib_Frame *wlx_perf_raylib_get_last_frame(void) {
    return &g_wlx_perf_raylib_state.last;
}

static inline void wlx_perf_raylib_present_begin(void) {
    wlx_perf_backend_present_begin(&g_wlx_perf_raylib_state.clock);
}

static inline void wlx_perf_raylib_present_end(void) {
    wlx_perf_backend_present_end(&g_wlx_perf_raylib_state.clock,
        &g_wlx_perf_raylib_state.current.present_ns);
}

#define WLX_RAYLIB_PERF_INC(field) \
    wlx_perf_backend_inc(&g_wlx_perf_raylib_state.clock, \
                         &g_wlx_perf_raylib_state.current.field)
#else
#define WLX_RAYLIB_PERF_INC(field) ((void)0)
#endif

// Timed scope of one backend callback body: END (one per exit path)
// accumulates into the named duration field; both are no-ops without
// WLX_PERF.
#define WLX_RAYLIB_SCOPE_BEGIN() \
    WLX_PERF_SCOPE_BEGIN(&g_wlx_perf_raylib_state.clock)
#define WLX_RAYLIB_SCOPE_END(field) \
    WLX_PERF_SCOPE_END(&g_wlx_perf_raylib_state.clock, \
                       &g_wlx_perf_raylib_state.current.field)

// ============================================================================
// Shapes
//
// Textures, rects, rounded rects and their outlines (ring corners on the
// fill's centres), gradients, circles, rings, lines and the scissor pair.
// ============================================================================

static inline void wlx_raylib_draw_texture(WLX_Texture texture, WLX_Rect src, WLX_Rect dst, WLX_Color tint, void *user) {
    WLX_UNUSED(user);
    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(draw_texture_calls);
    DrawTexturePro(
        texture,
        (Rectangle){src.x, src.y, src.w, src.h},
        (Rectangle){dst.x, dst.y, dst.w, dst.h},
        (Vector2){0, 0},
        0.0f,
        tint
    );
    WLX_RAYLIB_SCOPE_END(texture_ns);
}

static inline void wlx_raylib_draw_rect(WLX_Rect rect, WLX_Color color, void *user) {
    WLX_UNUSED(user);
    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(draw_rect_calls);
    WLX_RAYLIB_PERF_INC(geometry_submit_calls);
    DrawRectangleRec((Rectangle){rect.x, rect.y, rect.w, rect.h}, color);
    WLX_RAYLIB_SCOPE_END(geometry_ns);
}

static inline void wlx_raylib_draw_rect_lines(WLX_Rect rect, float thick, WLX_Color color, void *user) {
    WLX_UNUSED(user);
    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(draw_rect_lines_calls);
    WLX_RAYLIB_PERF_INC(geometry_submit_calls);
    // Too thick for its rect, it fills it: Raylib's own sides would overlap, and
    // a translucent outline would be darker there.
    if (rect.w <= 2.0f * thick || rect.h <= 2.0f * thick) {
        DrawRectangleRec((Rectangle){rect.x, rect.y, rect.w, rect.h}, color);
    } else {
        DrawRectangleLinesEx((Rectangle){rect.x, rect.y, rect.w, rect.h}, thick, color);
    }
    WLX_RAYLIB_SCOPE_END(geometry_ns);
}

// Raylib's corner radius for a rounded rect: roundness, clamped to 1, times
// half the shorter side, computed as DrawRectangleRounded does.
static inline float wlx_raylib_corner_radius(WLX_Rect rect, float roundness) {
    if (roundness > 1.0f) roundness = 1.0f;
    return rect.w > rect.h ? (rect.h * roundness) / 2 : (rect.w * roundness) / 2;
}

// The largest distance, in pixels, Raylib lets a corner's chords stray from
// the true arc when it picks a segment count itself (its
// SMOOTH_CIRCLE_ERROR_RATE).
#define WLX_RAYLIB_SMOOTH_CIRCLE_ERROR_RATE 0.5f

// Segments per corner for a rounded fill and its outline. Below 4 Raylib
// picks the count from the radius; the adapter resolves it here, by
// DrawRectangleRounded's formula, and hands the same count to both, so a
// fill and its outline always draw one corner polygon.
static inline int wlx_raylib_corner_segments(int segments, float radius) {
    if (segments >= 4) return segments;
    float th = acosf(2.0f * powf(1.0f - WLX_RAYLIB_SMOOTH_CIRCLE_ERROR_RATE / radius, 2.0f) - 1.0f);
    if (!(th > 0.0f)) return 4;
    int n = (int)(ceilf(2.0f * PI / th) / 4.0f);
    return n > 0 ? n : 4;
}

static inline void wlx_raylib_draw_rect_rounded(WLX_Rect rect, float roundness, int segments, WLX_Color color, void *user) {
    WLX_UNUSED(user);
    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(draw_rect_rounded_calls);
    WLX_RAYLIB_PERF_INC(geometry_submit_calls);
    float r = wlx_raylib_corner_radius(rect, roundness);
    if (r > 0.0f) segments = wlx_raylib_corner_segments(segments, r);
    DrawRectangleRounded((Rectangle){rect.x, rect.y, rect.w, rect.h}, roundness, segments, color);
    WLX_RAYLIB_SCOPE_END(geometry_ns);
}

// The outline of a corner radius no larger than the stroke: sharp inside,
// and outside the fill's own corners still. Quarter discs for those, rects for
// the rest of the stroke, none overlapping.
static inline void wlx_raylib_draw_thick_corners(WLX_Rect rect, float r, int segments, float thick, WLX_Color color) {
    float left = rect.x + r, right = (rect.x + rect.w) - r;
    float top = rect.y + r, bottom = (rect.y + rect.h) - r;
    float rest = thick - r;   // of the upper and the lower side, past the corners
    DrawCircleSector((Vector2){left,  top},    r, 180.0f, 270.0f, segments, color);
    DrawCircleSector((Vector2){right, top},    r, 270.0f, 360.0f, segments, color);
    DrawCircleSector((Vector2){right, bottom}, r,   0.0f,  90.0f, segments, color);
    DrawCircleSector((Vector2){left,  bottom}, r,  90.0f, 180.0f, segments, color);
    DrawRectangleRec((Rectangle){left, rect.y, right - left, r}, color);
    DrawRectangleRec((Rectangle){left, bottom, right - left, r}, color);
    if (rest > 0.0f) {
        DrawRectangleRec((Rectangle){rect.x, top, rect.w, rest}, color);
        DrawRectangleRec((Rectangle){rect.x, bottom - rest, rect.w, rest}, color);
    }
    float inner_top = top + rest, inner_h = (bottom - rest) - inner_top;
    DrawRectangleRec((Rectangle){rect.x, inner_top, thick, inner_h}, color);
    DrawRectangleRec((Rectangle){(rect.x + rect.w) - thick, inner_top, thick, inner_h}, color);
}

// Outlines lie inside the rect. A rounded one is built from rings and
// rects on the fill's own corner centres and outer radius, so its outer
// edge is the edge DrawRectangleRounded draws: rings for the corners
// (inner radius r - thick) and rects for the four sides between them, none
// overlapping, so a translucent outline does not double up. It never uses
// DrawRectangleRoundedLinesEx: where that one strokes differs between
// Raylib versions (master moves it half a pixel in against 5.5), and at a
// stroke of 1 px or less it draws a line centred on the rect's edge. At
// r <= thick there is no inner radius (wlx_raylib_draw_thick_corners). A
// stroke too thick for its rect fills it.
static inline void wlx_raylib_draw_rect_rounded_lines(WLX_Rect rect, float roundness, int segments, float thick, WLX_Color color, void *user) {
    WLX_UNUSED(user);
    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(draw_rect_rounded_lines_calls);
    WLX_RAYLIB_PERF_INC(geometry_submit_calls);
    float r = wlx_raylib_corner_radius(rect, roundness);
    if (r > 0.0f) segments = wlx_raylib_corner_segments(segments, r);
    if (rect.w - 2.0f * thick <= 0.0f || rect.h - 2.0f * thick <= 0.0f) {
        DrawRectangleRounded((Rectangle){rect.x, rect.y, rect.w, rect.h}, roundness, segments, color);
    } else if (!(r > 0.0f)) {
        DrawRectangleLinesEx((Rectangle){rect.x, rect.y, rect.w, rect.h}, thick, color);
    } else if (r <= thick) {
        wlx_raylib_draw_thick_corners(rect, r, segments, thick, color);
    } else {
        float left = rect.x + r, right = (rect.x + rect.w) - r;
        float top = rect.y + r, bottom = (rect.y + rect.h) - r;
        float inner = r - thick;
        DrawRing((Vector2){left,  top},    inner, r, 180.0f, 270.0f, segments, color);
        DrawRing((Vector2){right, top},    inner, r, 270.0f, 360.0f, segments, color);
        DrawRing((Vector2){right, bottom}, inner, r,   0.0f,  90.0f, segments, color);
        DrawRing((Vector2){left,  bottom}, inner, r,  90.0f, 180.0f, segments, color);
        if (right > left) {
            DrawRectangleRec((Rectangle){left, rect.y, right - left, thick}, color);
            DrawRectangleRec((Rectangle){left, (rect.y + rect.h) - thick, right - left, thick}, color);
        }
        if (bottom > top) {
            DrawRectangleRec((Rectangle){rect.x, top, thick, bottom - top}, color);
            DrawRectangleRec((Rectangle){(rect.x + rect.w) - thick, top, thick, bottom - top}, color);
        }
    }
    WLX_RAYLIB_SCOPE_END(geometry_ns);
}

// Native vertical two-stop gradient. Sharp rects use raylib's float-precise
// DrawRectangleGradientEx (top stops on the top corners, bottom stops on the
// bottom corners). Raylib has no rounded gradient, so rounded rects fall back to
// stacked rounded bands (the same approximation the core software fallback uses).
static inline void wlx_raylib_draw_gradient_v(WLX_Rect rect, WLX_Color top, WLX_Color bottom,
                                              float roundness, int rounded_segs, void *user) {
    WLX_UNUSED(user);
    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(geometry_submit_calls);
    if (roundness <= 0.0f) {
        DrawRectangleGradientEx((Rectangle){rect.x, rect.y, rect.w, rect.h},
                                top, bottom, bottom, top);
    } else {
        int bands = (int)(rect.h / WLX_GRADIENT_FALLBACK_BAND_HEIGHT_PX);
        if (bands < 1) bands = 1;
        float band_h = rect.h / (float)bands;
        for (int i = 0; i < bands; i++) {
            float t = (bands == 1) ? 0.0f : (float)i / (float)(bands - 1);
            WLX_Color c = wlx_color_lerp(top, bottom, t);
            DrawRectangleRounded((Rectangle){rect.x, rect.y + (float)i * band_h,
                                             rect.w, band_h + 1.0f}, roundness, rounded_segs, c);
        }
    }
    WLX_RAYLIB_SCOPE_END(geometry_ns);
}

static inline void wlx_raylib_draw_circle(float cx, float cy, float radius, int segments, WLX_Color color, void *user) {
    WLX_UNUSED(user);
    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(draw_circle_calls);
    WLX_RAYLIB_PERF_INC(geometry_submit_calls);
    DrawCircleSector((Vector2){cx, cy}, radius, 0, 360, segments, color);
    WLX_RAYLIB_SCOPE_END(geometry_ns);
}

static inline void wlx_raylib_draw_ring(float cx, float cy, float inner_r, float outer_r, int segments, WLX_Color color, void *user) {
    WLX_UNUSED(user);
    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(draw_ring_calls);
    WLX_RAYLIB_PERF_INC(geometry_submit_calls);
    DrawRing((Vector2){cx, cy}, inner_r, outer_r, 0, 360, segments, color);
    WLX_RAYLIB_SCOPE_END(geometry_ns);
}

static inline void wlx_raylib_draw_line(float x1, float y1, float x2, float y2, float thick, WLX_Color color, void *user) {
    WLX_UNUSED(user);
    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(draw_line_calls);
    WLX_RAYLIB_PERF_INC(geometry_submit_calls);
    DrawLineEx((Vector2){x1, y1}, (Vector2){x2, y2}, thick, color);
    WLX_RAYLIB_SCOPE_END(geometry_ns);
}

static inline void wlx_raylib_begin_scissor(WLX_Rect rect, void *user) {
    WLX_UNUSED(user);
    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(begin_scissor_calls);
    WLX_RAYLIB_PERF_INC(clip_change_calls);
    // Raylib's scissor takes whole screen units, so a boundary on the device
    // grid between units (33.5 at 2x) cannot be expressed exactly; rounding
    // each edge on its own keeps the error to one device pixel and stops it
    // compounding through the width.
    int x0, y0, x1, y1;
    wlx_rect_round_edges(rect, &x0, &y0, &x1, &y1);
    BeginScissorMode(x0, y0, x1 - x0, y1 - y0);
    WLX_RAYLIB_SCOPE_END(scissor_ns);
}

static inline void wlx_raylib_end_scissor(void *user) {
    WLX_UNUSED(user);
    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(end_scissor_calls);
    WLX_RAYLIB_PERF_INC(clip_change_calls);
    EndScissorMode();
    WLX_RAYLIB_SCOPE_END(scissor_ns);
}

// ============================================================================
// Text cache and glyph table
//
// The measured-text cache on the core cache index with its knobs, and the
// per-font glyph table that maps codepoints to Raylib glyph indices.
// ============================================================================

// Capacity of the Raylib backend measurement cache (default 2048).
// Originally suggested 256 from the analysis estimate of 100-300
// unique (font, size, spacing, text) tuples per frame; Validation
// captured ~1700 unique tuples on the warmed Theme Lab Dark workload at
// 1920x1080, mirroring the working-set finding that drove SDL3's default
// cap up (now 4096). The Raylib default has therefore been raised to
// 2048 to keep steady-state hit rate comfortably above the >95% target
// without thrashing. Setting this to 0 disables the cache entirely; lookup
// short-circuits to a forced miss with no counter increments and no table
// is allocated. Mirrors the SDL3 WLX_SDL3_TEXT_CACHE_CAP=0 disable contract.
#ifndef WLX_RAYLIB_TEXT_CACHE_CAP
#define WLX_RAYLIB_TEXT_CACHE_CAP 2048
#endif

// Slots a lookup reads, from the key's home (its text hash mixed with its
// style), before it misses. 8 slots is the locked default. A miss whose
// window holds no free slot evicts the entry used longest ago, so the
// strings a frame repeats survive a table filled by everything measured
// before them.
#ifndef WLX_RAYLIB_TEXT_CACHE_PROBE_LIMIT
#define WLX_RAYLIB_TEXT_CACHE_PROBE_LIMIT 8
#endif

#if WLX_RAYLIB_TEXT_CACHE_CAP > 0
// The table is the core's cache index (WLX_Cache_Index) over these slots,
// with each slot's measured size at the same position. The slot count is
// the smallest power of two above CAP * 5/3, so a table holding CAP entries
// stays under 0.6 load: 4096 slots at the default.
#define WLX_RAYLIB_TEXT_CACHE_SLOTS WLX_CACHE_SLOTS_FOR(WLX_RAYLIB_TEXT_CACHE_CAP)

static WLX_Cache_Slot g_wlx_raylib_text_slots[WLX_RAYLIB_TEXT_CACHE_SLOTS];
static WLX_Cache_Size g_wlx_raylib_text_sizes[WLX_RAYLIB_TEXT_CACHE_SLOTS];
// Frames are counted where the core asks for the frame time
// (wlx_raylib_get_frame_time).
static WLX_Cache_Index g_wlx_raylib_text_cache =
    WLX_CACHE_INDEX_INIT(g_wlx_raylib_text_slots, WLX_RAYLIB_TEXT_CACHE_PROBE_LIMIT);
#endif

// Codepoints below this get a per-font table from codepoint to glyph index,
// so a glyph costs one array read where Raylib's GetGlyphIndex walks
// font.glyphs. The default 512 covers ASCII, Latin-1 and Latin Extended-A.
// A codepoint at or above it takes Raylib's search, and so does every
// codepoint when this or WLX_RAYLIB_GLYPH_TABLE_FONTS is 0.
#ifndef WLX_RAYLIB_GLYPH_TABLE_CODEPOINTS
#define WLX_RAYLIB_GLYPH_TABLE_CODEPOINTS 512
#endif

// Fonts that hold a glyph table at one time (default 8). One font more takes
// the slot that was handed out longest ago. 0 compiles the tables out.
#ifndef WLX_RAYLIB_GLYPH_TABLE_FONTS
#define WLX_RAYLIB_GLYPH_TABLE_FONTS 8
#endif

#if WLX_RAYLIB_GLYPH_TABLE_FONTS > 0 && WLX_RAYLIB_GLYPH_TABLE_CODEPOINTS > 0
#define WLX_RAYLIB__GLYPH_TABLES 1
typedef struct {
    const GlyphInfo *glyphs;    // the font's glyph array; NULL marks a free slot
    int32_t index[WLX_RAYLIB_GLYPH_TABLE_CODEPOINTS];   // -1: not looked up yet
} WLX_Raylib_Glyph_Table;

static WLX_Raylib_Glyph_Table
    g_wlx_raylib_glyph_tables[WLX_RAYLIB_GLYPH_TABLE_FONTS] = {0};
static size_t g_wlx_raylib_glyph_table_next = 0;
#else
#define WLX_RAYLIB__GLYPH_TABLES 0
#endif

// Effective spacing for a text style. Raylib's default bitmap font stores no
// per-glyph advance (advanceX == 0), so DrawTextEx packs its glyph rects edge
// to edge when spacing is 0. The font is designed for a 1px inter-glyph gap
// at its base size, so the natural spacing is that gap scaled with the glyphs:
// font_size / baseSize as a float, min 1 (raylib's own DrawText approximates
// this with integer fontSize/10, which under-spaces sizes between multiples
// of 10; the float form matches it exactly at multiples of 10 and keeps the
// gap proportional in between). This keeps style.spacing on its core
// contract -- 0 means natural backend spacing, nonzero is extra tracking on
// top. Loaded fonts carry real advances, so their natural spacing stays 0.
// The result is a pure function of (font, font_size, spacing), all of which
// are already in the measurement-cache key, so cached sizes stay keyed
// correctly without storing the derived value.
static inline float wlx_raylib_effective_spacing(WLX_Text_Style style) {
    float spacing = (float)style.spacing;
    if (style.font == WLX_FONT_DEFAULT) {
        int base = GetFontDefault().baseSize;
        float natural = (base > 0) ? (float)style.font_size / (float)base : 1.0f;
        if (natural < 1.0f) natural = 1.0f;
        spacing += natural;
    }
    return spacing;
}

// The glyph table of the font whose glyph array is `glyphs` (not NULL). A
// font seen for the first time takes the next slot in turn, with every entry
// unset. NULL when the tables are compiled out.
static inline int32_t *wlx_raylib_glyph_table(const GlyphInfo *glyphs) {
#if WLX_RAYLIB__GLYPH_TABLES
    for (size_t i = 0; i < WLX_RAYLIB_GLYPH_TABLE_FONTS; i++) {
        if (g_wlx_raylib_glyph_tables[i].glyphs == glyphs)
            return g_wlx_raylib_glyph_tables[i].index;
    }
    WLX_Raylib_Glyph_Table *table =
        &g_wlx_raylib_glyph_tables[g_wlx_raylib_glyph_table_next];
    g_wlx_raylib_glyph_table_next =
        (g_wlx_raylib_glyph_table_next + 1) % WLX_RAYLIB_GLYPH_TABLE_FONTS;
    table->glyphs = glyphs;
    memset(table->index, 0xff, sizeof table->index);    // every entry -1
    return table->index;
#else
    WLX_UNUSED(glyphs);
    return NULL;
#endif
}

// The glyph index Raylib's GetGlyphIndex returns for `codepoint`, read from
// `table` when the codepoint is in the table's range. GetGlyphIndex is a
// linear search over font.glyphs; with the glyphs in codepoint order, a
// letter is 33 to 90 entries in.
//
// A cached entry is used only while the font still has a glyph of that
// codepoint at that index, checked on every read. A font unloaded and
// reloaded at the same address therefore never gets a stale index, whether or
// not wlx_raylib_text_cache_clear() was called. A codepoint the font lacks
// never passes that check (its entry holds Raylib's '?' fallback), so it
// searches every time.
static inline int wlx_raylib_glyph_index(Font font, int32_t *table, int codepoint) {
#if WLX_RAYLIB__GLYPH_TABLES
    if (table != NULL && codepoint >= 0 && codepoint < WLX_RAYLIB_GLYPH_TABLE_CODEPOINTS) {
        int32_t cached = table[codepoint];
        if (cached >= 0 && cached < font.glyphCount
                && font.glyphs[cached].value == codepoint) {
            return (int)cached;
        }
        int index = GetGlyphIndex(font, codepoint);
        table[codepoint] = (int32_t)index;
        return index;
    }
#else
    WLX_UNUSED(table);
#endif
    return GetGlyphIndex(font, codepoint);
}

// One line of text, drawn as Raylib's DrawTextEx draws it: the same glyphs,
// quads and advances, in DrawTextEx's and DrawTextCodepoint's own arithmetic.
// The difference is the lookup. DrawTextEx finds every drawn glyph twice,
// once itself and once inside DrawTextCodepoint, and each find is a linear
// search; this loop finds it once, through the font's glyph table.
//
// Two cases go to DrawTextEx itself: text with a line break, whose line
// height uses a spacing Raylib keeps private, and a font Raylib would not
// index (so whatever Raylib does with one stays what happens).
static inline void wlx_raylib_draw_glyph_run(Font font, const char *text,
        Vector2 position, float font_size, float spacing, Color tint) {
    if (text == NULL) return;
    if (font.texture.id == 0) font = GetFontDefault();  // DrawTextEx's own fallback
    if (font.glyphs == NULL || font.recs == NULL || font.glyphCount <= 0
            || font.baseSize <= 0 || strchr(text, '\n') != NULL) {
        DrawTextEx(font, text, position, font_size, spacing, tint);
        return;
    }

    int32_t *table = wlx_raylib_glyph_table(font.glyphs);
    float scale = font_size / font.baseSize;
    float pad = (float)font.glyphPadding;
    float offset_x = 0.0f;
    for (size_t i = 0; text[i] != '\0';) {
        int cp_bytes = 0;
        int codepoint = GetCodepointNext(&text[i], &cp_bytes);
        if (cp_bytes <= 0) cp_bytes = 1;
        int index = wlx_raylib_glyph_index(font, table, codepoint);
        const GlyphInfo *glyph = &font.glyphs[index];
        Rectangle rec = font.recs[index];

        if (codepoint != ' ' && codepoint != '\t') {
            float x = position.x + offset_x;
            Rectangle dst = {
                x + glyph->offsetX * scale - pad * scale,
                position.y + glyph->offsetY * scale - pad * scale,
                (rec.width + 2.0f * font.glyphPadding) * scale,
                (rec.height + 2.0f * font.glyphPadding) * scale,
            };
            Rectangle src = {
                rec.x - pad, rec.y - pad,
                rec.width + 2.0f * font.glyphPadding,
                rec.height + 2.0f * font.glyphPadding,
            };
            DrawTexturePro(font.texture, src, dst, (Vector2){ 0.0f, 0.0f }, 0.0f, tint);
        }

        if (glyph->advanceX == 0) offset_x += rec.width * scale + spacing;
        else offset_x += (float)glyph->advanceX * scale + spacing;
        i += (size_t)cp_bytes;
    }
}

// Look the measurement up. A hit writes (w, h) and returns true; a miss
// returns false and names in *slot where wlx_raylib_text_cache_store puts
// the measurement. With CAP 0 every lookup is a miss and nothing is
// counted.
static inline bool wlx_raylib_text_cache_lookup(const WLX_Cache_Key *key,
        float *out_w, float *out_h, size_t *slot) {
#if WLX_RAYLIB_TEXT_CACHE_CAP > 0
    WLX_Cache_Find f = wlx_cache_find(&g_wlx_raylib_text_cache, key);
    WLX_CACHE_PERF_COUNT(WLX_RAYLIB_PERF_INC, f);
    *slot = f.slot;
    if (!f.hit) return false;
    *out_w = g_wlx_raylib_text_sizes[f.slot].w;
    *out_h = g_wlx_raylib_text_sizes[f.slot].h;
    return true;
#else
    WLX_UNUSED(key); WLX_UNUSED(out_w); WLX_UNUSED(out_h);
    *slot = 0;
    return false;
#endif
}

// Keep a fresh measurement in the slot its lookup's miss named.
static inline void wlx_raylib_text_cache_store(const WLX_Cache_Key *key, size_t slot,
        float w, float h) {
#if WLX_RAYLIB_TEXT_CACHE_CAP > 0
    wlx_cache_fill(&g_wlx_raylib_text_cache, slot, key);
    g_wlx_raylib_text_sizes[slot].w = w;
    g_wlx_raylib_text_sizes[slot].h = h;
#else
    WLX_UNUSED(key); WLX_UNUSED(slot); WLX_UNUSED(w); WLX_UNUSED(h);
#endif
}

// Flush backend-owned Raylib measurement-cache state: O(1), the core index's
// generation bump (wlx_cache_clear). Auto-called from wlx_context_init_raylib
// and when the context's text environment changes. Callers must invoke this
// before UnloadFont() on any Raylib Font passed to the backend. The cache
// counters start over.
// The glyph tables are released too. They do not depend on it: every entry
// is checked against its font when it is read.
static inline void wlx_raylib_text_cache_clear(void) {
#if WLX_RAYLIB__GLYPH_TABLES
    for (size_t i = 0; i < WLX_RAYLIB_GLYPH_TABLE_FONTS; i++) {
        g_wlx_raylib_glyph_tables[i].glyphs = NULL;
    }
    g_wlx_raylib_glyph_table_next = 0;
#endif
#if WLX_RAYLIB_TEXT_CACHE_CAP > 0
    wlx_cache_clear(&g_wlx_raylib_text_cache);
#endif
#ifdef WLX_PERF
    WLX_CACHE_PERF_RESET(g_wlx_perf_raylib_state);
#endif
}

// ============================================================================
// Text
//
// The backend's text pair and advances: drawing a span glyph by glyph,
// measuring it through the cache.
// ============================================================================

static inline float wlx_raylib_get_content_scale(void *user);

// The draw_text callback. Raylib's codepoint decoder walks a C string, so
// the span is copied through WLX_CStr_Tmp first: probing text[len] for an
// existing terminator would read past the span. Draws are uncached.
//
// The run starts on a whole device pixel. Raylib draws a glyph wherever it is
// put, and between two pixels a bilinear filter softens it, while a point
// filter can double or drop a row or column of it. Only the start is floored:
// the glyphs after it follow the font's own advances.
static inline void wlx_raylib_draw_text_slice(const char *text, size_t len,
        float x, float y, WLX_Text_Style style, void *user) {
    WLX_UNUSED(user);
    WLX_CStr_Tmp tmp;
    const char *cstr = wlx_cstr_tmp_begin(&tmp, text, len);
    if (cstr == NULL) return;
    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(draw_text_calls);
    Font font = (style.font != WLX_FONT_DEFAULT)
              ? *(Font *)(uintptr_t)style.font
              : GetFontDefault();
    float scale = wlx_raylib_get_content_scale(NULL);
    Vector2 start = { wlx_floor_to_pixel(x * scale) / scale,
                      wlx_floor_to_pixel(y * scale) / scale };
    wlx_raylib_draw_glyph_run(font, cstr, start, (float)style.font_size,
                              wlx_raylib_effective_spacing(style),
                              (Color){style.color.r, style.color.g, style.color.b, style.color.a});
    WLX_RAYLIB_SCOPE_END(text_draw_ns);
    wlx_cstr_tmp_end(&tmp);
}

// The measure_text callback. MeasureTextEx requires a C string, so the span
// is always copied through the core's WLX_CStr_Tmp (stack buffer, heap for
// long spans): probing text[len] for an existing terminator would read one
// byte past the span, and spans may end exactly at the end of an
// allocation.
// Cache lookup happens before the copy so cache hits skip the copy work.
static inline void wlx_raylib_measure_text_slice(const char *text, size_t slice_len,
        WLX_Text_Style style, float *out_w, float *out_h, void *user) {
    WLX_UNUSED(user);
    if (!wlx_measure_args(&text, &slice_len, out_w, out_h)) return;

    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(measure_text_calls);

    WLX_Cache_Key key = wlx_cache_key(style.font, style.font_size, style.spacing,
                                      slice_len, wlx_hash_fnv1a64(text, slice_len));
    size_t slot;
    if (wlx_raylib_text_cache_lookup(&key, out_w, out_h, &slot)) {
        WLX_RAYLIB_SCOPE_END(text_measure_ns);
        return;
    }

    Font font = (style.font != WLX_FONT_DEFAULT)
              ? *(Font *)(uintptr_t)style.font
              : GetFontDefault();

    WLX_CStr_Tmp tmp;
    const char *measure_text = wlx_cstr_tmp_begin(&tmp, text, slice_len);
    if (measure_text == NULL) {
        *out_w = 0.0f;
        *out_h = 0.0f;
        WLX_RAYLIB_SCOPE_END(text_measure_ns);
        return;
    }

    Vector2 size = MeasureTextEx(font, measure_text, (float)style.font_size,
                                 wlx_raylib_effective_spacing(style));
    *out_w = size.x;
    *out_h = size.y;
    wlx_raylib_text_cache_store(&key, slot, *out_w, *out_h);

    wlx_cstr_tmp_end(&tmp);
    WLX_RAYLIB_SCOPE_END(text_measure_ns);
}

// Cumulative glyph advances of one run at each requested unit end,
// accumulated exactly as MeasureTextEx does for a single line (per-glyph
// advanceX at base size, one scale-factor multiply, plus
// (codepoints - 1) * spacing), so callback-built geometry matches the
// whole-prefix slice measures bit-for-bit on Raylib's additive model.
// Codepoint decoding needs NUL-terminated input, so every slice copies
// through the core's WLX_CStr_Tmp like the slice measure (probing text[len]
// for an existing terminator would read one byte past the slice).
static inline size_t wlx_raylib_measure_text_advances(const char *text, size_t len,
        WLX_Text_Style style, const size_t *unit_ends, size_t unit_count,
        float *out_advances, void *user) {
    WLX_UNUSED(user);
    if (text == NULL || unit_ends == NULL || out_advances == NULL || unit_count == 0)
        return 0;

    WLX_RAYLIB_SCOPE_BEGIN();
    WLX_RAYLIB_PERF_INC(measure_text_calls);

    Font font = (style.font != WLX_FONT_DEFAULT)
              ? *(Font *)(uintptr_t)style.font
              : GetFontDefault();
    size_t filled = 0;
    WLX_CStr_Tmp tmp;
    const char *walk_text = NULL;

    if (font.glyphs != NULL && font.baseSize > 0) {
        walk_text = wlx_cstr_tmp_begin(&tmp, text, len);  // NULL on alloc failure
    }

    if (walk_text != NULL) {
        float scale = style.font_size / (float)font.baseSize;
        float eff_spacing = wlx_raylib_effective_spacing(style);
        int32_t *table = wlx_raylib_glyph_table(font.glyphs);
        float raw_w = 0.0f;
        int cp_count = 0;
        size_t i = 0;
        for (size_t u = 0; u < unit_count; u++) {
            while (i < len && i < unit_ends[u]) {
                int cp_bytes = 0;
                int letter = GetCodepointNext(&walk_text[i], &cp_bytes);
                if (cp_bytes <= 0) cp_bytes = 1;
                int index = wlx_raylib_glyph_index(font, table, letter);
                if (font.glyphs[index].advanceX > 0) raw_w += (float)font.glyphs[index].advanceX;
                else raw_w += font.recs[index].width + (float)font.glyphs[index].offsetX;
                cp_count++;
                i += (size_t)cp_bytes;
            }
            out_advances[u] = cp_count > 0
                ? raw_w * scale + (float)(cp_count - 1) * eff_spacing
                : 0.0f;
        }
        filled = unit_count;
    }

    if (walk_text != NULL) wlx_cstr_tmp_end(&tmp);
    WLX_RAYLIB_SCOPE_END(text_measure_ns);
    return filled;
}

// ============================================================================
// Input
//
// Key mapping, the frame's input state, and committed text pushed into the
// input stream.
// ============================================================================

// Raylib key for one WLX key code (0 = unmapped). WLX -> platform like the
// SDL3 table, so the two maps read side by side; the switch has no default,
// so -Wswitch reports any WLX_Key_Code added without a mapping here.
static inline int wlx_raylib_key_for(WLX_Key_Code key) {
    switch (key) {
        case WLX_KEY_NONE: return 0;
        case WLX_KEY_ESCAPE: return KEY_ESCAPE;
        case WLX_KEY_ENTER: return KEY_ENTER;
        case WLX_KEY_BACKSPACE: return KEY_BACKSPACE;
        case WLX_KEY_TAB: return KEY_TAB;
        case WLX_KEY_SPACE: return KEY_SPACE;
        case WLX_KEY_LEFT: return KEY_LEFT;
        case WLX_KEY_RIGHT: return KEY_RIGHT;
        case WLX_KEY_UP: return KEY_UP;
        case WLX_KEY_DOWN: return KEY_DOWN;
        case WLX_KEY_A: return KEY_A;
        case WLX_KEY_B: return KEY_B;
        case WLX_KEY_C: return KEY_C;
        case WLX_KEY_D: return KEY_D;
        case WLX_KEY_E: return KEY_E;
        case WLX_KEY_F: return KEY_F;
        case WLX_KEY_G: return KEY_G;
        case WLX_KEY_H: return KEY_H;
        case WLX_KEY_I: return KEY_I;
        case WLX_KEY_J: return KEY_J;
        case WLX_KEY_K: return KEY_K;
        case WLX_KEY_L: return KEY_L;
        case WLX_KEY_M: return KEY_M;
        case WLX_KEY_N: return KEY_N;
        case WLX_KEY_O: return KEY_O;
        case WLX_KEY_P: return KEY_P;
        case WLX_KEY_Q: return KEY_Q;
        case WLX_KEY_R: return KEY_R;
        case WLX_KEY_S: return KEY_S;
        case WLX_KEY_T: return KEY_T;
        case WLX_KEY_U: return KEY_U;
        case WLX_KEY_V: return KEY_V;
        case WLX_KEY_W: return KEY_W;
        case WLX_KEY_X: return KEY_X;
        case WLX_KEY_Y: return KEY_Y;
        case WLX_KEY_Z: return KEY_Z;
        case WLX_KEY_0: return KEY_ZERO;
        case WLX_KEY_1: return KEY_ONE;
        case WLX_KEY_2: return KEY_TWO;
        case WLX_KEY_3: return KEY_THREE;
        case WLX_KEY_4: return KEY_FOUR;
        case WLX_KEY_5: return KEY_FIVE;
        case WLX_KEY_6: return KEY_SIX;
        case WLX_KEY_7: return KEY_SEVEN;
        case WLX_KEY_8: return KEY_EIGHT;
        case WLX_KEY_9: return KEY_NINE;
        case WLX_KEY_DELETE: return KEY_DELETE;
        case WLX_KEY_HOME: return KEY_HOME;
        case WLX_KEY_END: return KEY_END;
        case WLX_KEY_PAGE_UP: return KEY_PAGE_UP;
        case WLX_KEY_PAGE_DOWN: return KEY_PAGE_DOWN;
        case WLX_KEY_F1: return KEY_F1;
        case WLX_KEY_F2: return KEY_F2;
        case WLX_KEY_F3: return KEY_F3;
        case WLX_KEY_F4: return KEY_F4;
        case WLX_KEY_F5: return KEY_F5;
        case WLX_KEY_F6: return KEY_F6;
        case WLX_KEY_F7: return KEY_F7;
        case WLX_KEY_F8: return KEY_F8;
        case WLX_KEY_F9: return KEY_F9;
        case WLX_KEY_F10: return KEY_F10;
        case WLX_KEY_F11: return KEY_F11;
        case WLX_KEY_F12: return KEY_F12;
        case WLX_KEY_INSERT: return KEY_INSERT;
        case WLX_KEY_COUNT: return 0;
    }
    return 0;
}

// What the adapter carries from wlx_raylib_wait_frame to the next frame.
// One instance; zeroed, it describes a loop that has not called the helper.
typedef struct {
    double frame_clock;  // GetTime() when the frame's input was read
    float  frame_time;   // seconds since the frame before, when frame_timed
    bool   frame_timed;  // this frame's time is frame_time, not GetFrameTime()
    bool   clock_set;    // frame_clock holds a reading
    bool   wait_used;    // the helper has run at least once
    bool   looked;       // the wait helper has looked at the last poll
    bool   seen;         // focused and scale hold a reading
    bool   focused;
    float  scale;
    // Key presses and typed characters taken from Raylib's queues, each press
    // with the modifiers it was made with as far as Raylib tells, in the
    // order the poll had them (wlx_raylib_take_queues), until frames take
    // them (the core's key queue).
    WLX_Key_Queue keys;
    uint32_t held_last;  // the modifiers held after the poll before
    bool     silent_last;  // a key that stops characters was held after it
    // The keys the queue delivered since the frame before. A key Raylib's
    // state reports pressed that is not here was taken from the queue by
    // the application: the frame reads it from the state, as it once did.
    bool     queued[WLX_KEY_COUNT];
} WLX_Raylib_Frame_State;

static WLX_Raylib_Frame_State g_wlx_raylib_frame = {0};

// The modifier bit a Raylib key stands for; 0 for any other key.
static inline uint32_t wlx_raylib_mod_of_key(int key) {
    switch (key) {
        case KEY_LEFT_SHIFT:   case KEY_RIGHT_SHIFT:   return WLX_MOD_SHIFT;
        case KEY_LEFT_CONTROL: case KEY_RIGHT_CONTROL: return WLX_MOD_CTRL;
        case KEY_LEFT_ALT:     case KEY_RIGHT_ALT:     return WLX_MOD_ALT;
        case KEY_LEFT_SUPER:   case KEY_RIGHT_SUPER:   return WLX_MOD_SUPER;
        default: return 0;
    }
}

// The modifiers held now, as the last poll left them.
static inline uint32_t wlx_raylib_held_mods(void) {
    uint32_t m = 0;
    if (IsKeyDown(KEY_LEFT_SHIFT)   || IsKeyDown(KEY_RIGHT_SHIFT))   m |= WLX_MOD_SHIFT;
    if (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) m |= WLX_MOD_CTRL;
    if (IsKeyDown(KEY_LEFT_ALT)     || IsKeyDown(KEY_RIGHT_ALT))     m |= WLX_MOD_ALT;
    if (IsKeyDown(KEY_LEFT_SUPER)   || IsKeyDown(KEY_RIGHT_SUPER))   m |= WLX_MOD_SUPER;
    return m;
}

// A key held with which the platform delivers no character for the keys
// pressed (GLFW's rule): Ctrl, and on Apple Cmd, elsewhere the left Alt. The
// right Alt is taken as AltGr, which types; with a layout that has none, a
// key pressed with it is counted as typing a character it does not type.
static inline bool wlx_raylib_silencing_key(int key) {
    switch (key) {
        case KEY_LEFT_CONTROL: case KEY_RIGHT_CONTROL: return true;
#ifdef __APPLE__
        case KEY_LEFT_SUPER:   case KEY_RIGHT_SUPER:   return true;
#else
        case KEY_LEFT_ALT:                             return true;
#endif
        default: return false;
    }
}

static inline bool wlx_raylib_silenced(void) {
#ifdef __APPLE__
    return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)
        || IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);
#else
    return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL) || IsKeyDown(KEY_LEFT_ALT);
#endif
}

// A key whose press puts a character in Raylib's character queue, unless a
// silencing key is held: the printable keys of the main block, which Raylib
// numbers by their ASCII character, and GLFW's two non-US keys (161, 162:
// the key beside the left Shift on ISO keyboards). Keypad keys type only
// under Num Lock, which Raylib does not expose, so they are not counted.
static inline bool wlx_raylib_types_char(int key) {
    return (key >= KEY_SPACE && key <= KEY_GRAVE) || key == 161 || key == 162;
}

// The Wollix key a Raylib key stands for; WLX_KEY_NONE for one it does not map.
static inline WLX_Key_Code wlx_raylib_key_of(int raylib_key) {
    for (int k = 1; k < WLX_KEY_COUNT; k++) {
        if (wlx_raylib_key_for((WLX_Key_Code)k) == raylib_key) return (WLX_Key_Code)k;
    }
    return WLX_KEY_NONE;
}

// One typed character into the key queue. Raylib's control characters,
// which type nothing, are skipped.
static inline void wlx_raylib_queue_char(WLX_Raylib_Frame_State *st, int codepoint) {
    if (codepoint < 32) return;
    char encoded[4];
    size_t len = wlx_utf8_encode((uint32_t)codepoint, encoded);
    wlx_key_queue_text(&st->keys, encoded, len);
}

// Takes what the last poll put in Raylib's key and character queues, which
// the next poll empties, into the key queue: call it after every poll.
// Raylib queues every key press in order, modifier keys included, but no
// modifiers with them, and no releases. So a press is taken with the
// modifiers held after the poll before, plus those pressed ahead of it in
// this poll; a modifier pressed after it is not its. What Raylib cannot tell:
// a modifier let go within the same poll, before the press, still counts for
// it.
// The two queues do not interleave either, so the characters are put back
// between the presses by counting: each key that types a character
// (wlx_raylib_types_char, with no silencing key held) is followed by the next
// one, and the characters left over come after the poll's last key. A
// character no counted key typed throws the count off for the rest of the
// poll: an auto-repeat tick, a dead key, an input method's commit. True when
// either queue held anything.
static inline bool wlx_raylib_take_queues(void) {
    WLX_Raylib_Frame_State *st = &g_wlx_raylib_frame;
    uint32_t mods = st->held_last;
    bool silent = st->silent_last;
    struct { int key; uint32_t mods; bool types; } polled[WLX_KEY_QUEUE_PRESSES];
    int n = 0;
    bool any = false;
    for (int key = GetKeyPressed(); key > 0; key = GetKeyPressed()) {
        any = true;
        uint32_t mod = wlx_raylib_mod_of_key(key);
        if (mod != 0) {
            mods |= mod;
            if (wlx_raylib_silencing_key(key)) silent = true;
            continue;
        }
        if (n == WLX_KEY_QUEUE_PRESSES) continue;
        polled[n].key = key;
        polled[n].mods = mods;
        polled[n].types = !silent && wlx_raylib_types_char(key);
        n++;
    }
    st->held_last = wlx_raylib_held_mods();
    st->silent_last = wlx_raylib_silenced();
    int chars[WLX_KEY_QUEUE_PRESSES];
    int count = 0;
    for (int codepoint = GetCharPressed(); codepoint > 0; codepoint = GetCharPressed()) {
        any = true;
        if (count < WLX_KEY_QUEUE_PRESSES) chars[count++] = codepoint;
    }
    int next = 0;
    for (int i = 0; i < n; i++) {
        WLX_Key_Code k = wlx_raylib_key_of(polled[i].key);
        if (k != WLX_KEY_NONE) {
            wlx_key_queue_press(&st->keys, k, polled[i].mods);
            st->queued[k] = true;
        }
        if (polled[i].types && next < count) wlx_raylib_queue_char(st, chars[next++]);
    }
    while (next < count) wlx_raylib_queue_char(st, chars[next++]);
    return any;
}

// ----------------------------------------------------------------------------
// Gamepad: its buttons and its left stick as key presses, so that a gamepad
// moves the focus ring and presses what it is on.
// ----------------------------------------------------------------------------

typedef struct {
    float repeat_delay;     // [0 unset] seconds a direction is held before it repeats: 0.40
    float repeat_interval;  // [0 unset] seconds between its repeats: 0.12
    float stick_threshold;  // [0 unset] how far the stick must lean to be a direction, 0 to 1: 0.5
    bool  no_shoulders;     // [literal] the shoulder buttons do nothing, not Shift+Tab and Tab
} WLX_Gamepad_Nav_Opt;

// The directions come first: they repeat, and the stick is one of them.
enum {
    WLX_RAYLIB_PAD_UP, WLX_RAYLIB_PAD_DOWN, WLX_RAYLIB_PAD_LEFT, WLX_RAYLIB_PAD_RIGHT, WLX_RAYLIB_PAD_DIRECTIONS,
    WLX_RAYLIB_PAD_ENTER = WLX_RAYLIB_PAD_DIRECTIONS, WLX_RAYLIB_PAD_ESCAPE,
    WLX_RAYLIB_PAD_BACK, WLX_RAYLIB_PAD_FORWARD, WLX_RAYLIB_PAD_COUNT,
};

typedef struct {
    bool   on;
    int    gamepad;
    WLX_Gamepad_Nav_Opt opt;                    // its unset values resolved
    bool   held[WLX_RAYLIB_PAD_COUNT];          // pressed and reported, not let go yet
    bool   muted[WLX_RAYLIB_PAD_COUNT];         // does nothing until it is let go
    int    polls;                               // polls looked at since all of them were muted, up to 2
    int    stick;                               // the direction the stick leans, -1 none
    double next[WLX_RAYLIB_PAD_DIRECTIONS];     // when a held direction repeats
    bool   repeat[WLX_RAYLIB_PAD_DIRECTIONS];   // a repeat waits for its frame
    int    press[2 * WLX_RAYLIB_PAD_COUNT];     // presses that wait for theirs, the oldest first
    int    press_count;
} WLX_Raylib_Gamepad;

static WLX_Raylib_Gamepad g_wlx_raylib_gamepad = {0};

// Whatever is held now counts only once it has been let go. What waits for a
// frame is forgotten.
static inline void wlx_raylib_gamepad_mute(void) {
    WLX_Raylib_Gamepad *p = &g_wlx_raylib_gamepad;
    for (int i = 0; i < WLX_RAYLIB_PAD_COUNT; i++) p->muted[i] = true;
    wlx_zero_struct(p->repeat);
    p->press_count = 0;
    p->stick = -1;
    p->polls = 0;
}

// Lets a gamepad press keys: the D-pad and the left stick are the arrows, the
// lower face button (A on an Xbox gamepad) is Enter, the right one (B) is
// Escape, and the shoulder buttons are Shift+Tab and Tab. It is off until this
// is called, and a negative number switches it off again. Call it at start-up
// or in every frame; only a change starts anything over. Give the containers
// .arrow_nav, or the arrows have nothing to move.
//
// They arrive as the keys do: one press per frame, a held direction as
// repeats, and by_key set for a click made with A. Modifiers held on the
// keyboard do not count for them. What is held as the gamepad is switched on,
// connected, or the window comes to the front does nothing until it is let go,
// and in the background the gamepad does nothing at all. A program that stops
// calling wlx_process_raylib_input for a while, a game without its menu, should
// switch it off meanwhile, or a stick that leans as the menu comes back is a
// press; a button held since then is none.
static inline void wlx_raylib_set_gamepad_nav(int gamepad, WLX_Gamepad_Nav_Opt opt) {
    WLX_Raylib_Gamepad *p = &g_wlx_raylib_gamepad;
    if (!(opt.repeat_delay > 0.0f))    opt.repeat_delay = 0.40f;
    if (!(opt.repeat_interval > 0.0f)) opt.repeat_interval = 0.12f;
    if (!(opt.stick_threshold > 0.0f)) opt.stick_threshold = 0.5f;
    if (opt.stick_threshold > 1.0f)    opt.stick_threshold = 1.0f;
    p->opt = opt;
    if (p->on == (gamepad >= 0) && (!p->on || p->gamepad == gamepad)) return;
    p->on = gamepad >= 0;
    p->gamepad = gamepad;
    wlx_raylib_gamepad_mute();
}

// Raylib reports a gamepad also to a window in the background.
static inline bool wlx_raylib_gamepad_watched(void) {
    const WLX_Raylib_Gamepad *p = &g_wlx_raylib_gamepad;
    return p->on && IsWindowFocused() && IsGamepadAvailable(p->gamepad);
}

// The direction the left stick leans, -1 for none: that of its larger axis.
// Between two directions, and at the threshold, it takes a clear move to
// change what it was, so that a trembling stick is one press.
static inline int wlx_raylib_stick_direction(const WLX_Raylib_Gamepad *p) {
    float x = GetGamepadAxisMovement(p->gamepad, GAMEPAD_AXIS_LEFT_X);
    float y = GetGamepadAxisMovement(p->gamepad, GAMEPAD_AXIS_LEFT_Y);
    float ax = fabsf(x), ay = fabsf(y);
    float needed = p->stick >= 0 ? p->opt.stick_threshold * 0.8f : p->opt.stick_threshold;
    if (!((ax > ay ? ax : ay) >= needed)) return -1;
    bool sideways = ax > ay;
    if (p->stick >= 0 && fabsf(ax - ay) < 0.1f) sideways = p->stick >= WLX_RAYLIB_PAD_LEFT;
    if (sideways) return x < 0.0f ? WLX_RAYLIB_PAD_LEFT : WLX_RAYLIB_PAD_RIGHT;
    return y < 0.0f ? WLX_RAYLIB_PAD_UP : WLX_RAYLIB_PAD_DOWN;
}

static inline WLX_Key_Code wlx_raylib_pad_key(int control) {
    static const WLX_Key_Code keys[WLX_RAYLIB_PAD_COUNT] = {
        WLX_KEY_UP, WLX_KEY_DOWN, WLX_KEY_LEFT, WLX_KEY_RIGHT,
        WLX_KEY_ENTER, WLX_KEY_ESCAPE, WLX_KEY_TAB, WLX_KEY_TAB,
    };
    return keys[control];
}

// Looks at the gamepad: call it after every poll, as wlx_raylib_take_queues;
// again: this poll was looked at before. Presses wait in the state for their
// frames, and so does a repeat, one at most for a direction, so a stall is
// followed by one step. True when it brought either.
//
// A press is a button that went down in this poll; one found down was pressed
// while nobody looked. And Raylib reads the gamepad first in a poll and the
// window's events, for which it may wait, after it: the poll that brings the
// window to the front still tells of the gamepad as it was before. So nothing
// counts as let go before the second poll.
static inline bool wlx_raylib_look_at_gamepad(bool again) {
    static const int buttons[WLX_RAYLIB_PAD_COUNT] = {
        GAMEPAD_BUTTON_LEFT_FACE_UP, GAMEPAD_BUTTON_LEFT_FACE_DOWN,
        GAMEPAD_BUTTON_LEFT_FACE_LEFT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT,
        GAMEPAD_BUTTON_RIGHT_FACE_DOWN, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
        GAMEPAD_BUTTON_LEFT_TRIGGER_1, GAMEPAD_BUTTON_RIGHT_TRIGGER_1,
    };
    WLX_Raylib_Gamepad *p = &g_wlx_raylib_gamepad;
    if (!p->on) return false;
    if (!wlx_raylib_gamepad_watched()) {
        wlx_raylib_gamepad_mute();
        return false;
    }
    if (p->polls < 2 && (!again || p->polls == 0)) p->polls++;
    p->stick = wlx_raylib_stick_direction(p);
    double now = GetTime();
    bool any = false;
    for (int i = 0; i < WLX_RAYLIB_PAD_COUNT; i++) {
        bool direction = i < WLX_RAYLIB_PAD_DIRECTIONS;
        if (i >= WLX_RAYLIB_PAD_BACK && p->opt.no_shoulders) p->muted[i] = true;
        if (!IsGamepadButtonDown(p->gamepad, buttons[i]) && p->stick != i) {
            p->held[i] = false;
            if (p->polls == 2) p->muted[i] = false;
            if (direction) p->repeat[i] = false;   // no step after it was let go
        } else if (p->muted[i]) {
            p->held[i] = false;
        } else if (!p->held[i]) {
            if (p->stick != i && !IsGamepadButtonPressed(p->gamepad, buttons[i])) {
                p->muted[i] = true;
                continue;
            }
            p->held[i] = true;
            if (direction) p->next[i] = now + (double)p->opt.repeat_delay;
            if (p->press_count < 2 * WLX_RAYLIB_PAD_COUNT) p->press[p->press_count++] = i;
            any = true;
        } else if (direction && now >= p->next[i]) {
            p->repeat[i] = true;
            p->next[i] += (double)p->opt.repeat_interval;
            if (p->next[i] <= now) p->next[i] = now + (double)p->opt.repeat_interval;
            any = true;
        }
    }
    return any;
}

// One waiting press into the frame, or else one repeat, once its keys and its
// mouse are read. The frame then reports the modifiers of that press, so it
// must be one in which nothing else happens that the ones held could belong to.
// What still waits needs no wait helper to know of it: this frame brought
// something, after which the core asks for the next at once.
static inline void wlx_raylib_take_gamepad(WLX_Input_State *in) {
    WLX_Raylib_Gamepad *p = &g_wlx_raylib_gamepad;
    int i = 0;
    while (i < WLX_RAYLIB_PAD_DIRECTIONS && !p->repeat[i]) i++;
    if (p->press_count == 0 && i == WLX_RAYLIB_PAD_DIRECTIONS) return;
    if (in->mouse_clicked || in->mouse_right_clicked || in->mouse_middle_clicked
            || in->wheel_delta != 0.0f || in->wheel_delta_x != 0.0f || in->text_input[0] != '\0') return;
    for (int key = 1; key < WLX_KEY_COUNT; key++) {
        if (in->keys_pressed[key] || in->keys_repeated[key]) return;
    }
    in->modifiers = 0;
    if (p->press_count > 0) {
        int pressed = p->press[0];
        p->press_count--;
        for (int k = 0; k < p->press_count; k++) p->press[k] = p->press[k + 1];
        in->keys_pressed[wlx_raylib_pad_key(pressed)] = true;
        if (pressed == WLX_RAYLIB_PAD_BACK) in->modifiers = WLX_MOD_SHIFT;
        return;
    }
    p->repeat[i] = false;
    in->keys_repeated[wlx_raylib_pad_key(i)] = true;
}

static inline void wlx_process_raylib_input(WLX_Context *ctx) {
    static bool prev_mouse_down = false;
    static bool prev_right_down = false;
    static bool prev_middle_down = false;

#if WLX_RAYLIB_TEXT_CACHE_CAP > 0
    // The measurements were taken in a text environment the context has
    // since left (a style transform, a content-scale change): drop them,
    // as the web adapter does.
    if (wlx_cache_env_changed(&g_wlx_raylib_text_cache, ctx->text_env_generation)) {
        wlx_raylib_text_cache_clear();
    }
#endif

    Vector2 mouse_pos = GetMousePosition();
    ctx->input.mouse_x = (int)mouse_pos.x;
    ctx->input.mouse_y = (int)mouse_pos.y;
    ctx->input.mouse_down = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    ctx->input.mouse_clicked = ctx->input.mouse_down && !prev_mouse_down;
    ctx->input.mouse_right_down = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    ctx->input.mouse_right_clicked = ctx->input.mouse_right_down && !prev_right_down;
    ctx->input.mouse_middle_down = IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
    ctx->input.mouse_middle_clicked = ctx->input.mouse_middle_down && !prev_middle_down;

    // Raw float detents on both axes: the input contract forbids adapter-side
    // quantizing or debouncing, so precision trackpads keep their fractions.
    Vector2 wheel = GetMouseWheelMoveV();
    ctx->input.wheel_delta = wheel.y;
    ctx->input.wheel_delta_x = wheel.x;

    prev_mouse_down = ctx->input.mouse_down;
    prev_right_down = ctx->input.mouse_right_down;
    prev_middle_down = ctx->input.mouse_middle_down;

    // Held keys from Raylib's key state; presses and text from the key queue,
    // which wlx_raylib_take_queues fills after every poll, the frame's batch
    // taken from it below. A pressed key may already be up. A key the state
    // reports pressed that the queue did not deliver was taken from the queue
    // by the application first; it is read from the state, with the modifiers
    // held. A press the key queue had no room for is read from the state's
    // edge.
    WLX_Raylib_Frame_State *st = &g_wlx_raylib_frame;
    (void)wlx_raylib_take_queues();
    (void)wlx_raylib_look_at_gamepad(st->looked);
    st->looked = false;
    wlx_zero_struct(ctx->input.keys_pressed);
    wlx_zero_struct(ctx->input.keys_repeated);
    uint32_t held = wlx_raylib_held_mods();
    for (int key = 1; key < WLX_KEY_COUNT; key++) {
        int raylib_key = wlx_raylib_key_for((WLX_Key_Code)key);
        if (raylib_key == 0) continue;
        ctx->input.keys_down[key] = IsKeyDown(raylib_key);
        if (IsKeyPressedRepeat(raylib_key)) {
            ctx->input.keys_repeated[key] = true;
        }
        if (IsKeyPressed(raylib_key) && !st->queued[key]) {
            wlx_key_queue_press(&st->keys, (WLX_Key_Code)key, held);
        }
    }
    wlx_zero_struct(st->queued);
    if (st->keys.press_overflow) {
        st->keys.press_overflow = false;
        for (int key = 1; key < WLX_KEY_COUNT; key++) {
            int raylib_key = wlx_raylib_key_for((WLX_Key_Code)key);
            if (raylib_key != 0 && IsKeyPressed(raylib_key)) ctx->input.keys_pressed[key] = true;
        }
    }
    wlx_key_queue_take(&st->keys, &ctx->input, held);
    wlx_raylib_take_gamepad(&ctx->input);

    // Once wlx_raylib_wait_frame has run, the frame time is read off the
    // clock here, once a frame, for good. GetFrameTime cannot serve: a wait
    // made after EndDrawing reaches it a frame late, and a wait under
    // Raylib's event waiting reaches it or not depending on the Raylib
    // version. The switch stays on in an iteration that skips the helper:
    // GetFrameTime would then report the previous wait a second time.
    double now = GetTime();
    st->frame_timed = st->wait_used && st->clock_set;
    if (st->frame_timed) st->frame_time = (float)(now - st->frame_clock);
    st->frame_clock = now;
    st->clock_set = true;
}

// ============================================================================
// Frame, clipboard and cursor
//
// Frame time, content scale and the root rect, the frame wait, the clipboard,
// and the cursor shape.
// ============================================================================

// Real time since the previous frame. From the first wlx_raylib_wait_frame
// call on it is the adapter's own reading, the wait included, whether or not
// a later iteration calls the helper; in a loop that never calls the helper
// it is GetFrameTime(), as it always was. The core calls it exactly once per
// frame, whatever input handler the application passes, which makes it this
// adapter's frame hook: it counts the frame for the measurement cache's
// eviction order.
static inline float wlx_raylib_get_frame_time(void *user) {
    WLX_UNUSED(user);
#if WLX_RAYLIB_TEXT_CACHE_CAP > 0
    wlx_cache_next_frame(&g_wlx_raylib_text_cache);
#endif
    return g_wlx_raylib_frame.frame_timed ? g_wlx_raylib_frame.frame_time : GetFrameTime();
}

// The content scale Raylib applies, read the way Raylib's own scissor and
// resize paths read it: the window content scale under FLAG_WINDOW_HIGHDPI,
// 1.0 without the flag (Raylib then draws, clips and reports the mouse in
// screen units and scales to the framebuffer itself). On macOS the
// framebuffer is always the retina one, so the content scale applies whether
// or not the flag is set. Not the render/screen size ratio: after a resize
// Raylib stores the logical size in both, while its scale matrix still
// applies. The application owns text crispness: load the atlas at
// size * GetWindowScaleDPI().x and keep a bilinear filter on it; Raylib's
// built-in bitmap font has no scaled variant.
static inline float wlx_raylib_get_content_scale(void *user) {
    WLX_UNUSED(user);
#if defined(__APPLE__)
    float scale = GetWindowScaleDPI().x;
#else
    float scale = IsWindowState(FLAG_WINDOW_HIGHDPI) ? GetWindowScaleDPI().x : 1.0f;
#endif
    return (scale > 0.0f) ? scale : 1.0f;
}

// The root rect for wlx_begin, in units: the screen size, which is the
// space Raylib draws and reports the mouse in under any scale.
static inline WLX_Rect wlx_raylib_root_rect(void) {
    return (WLX_Rect){ 0, 0, (float)GetScreenWidth(), (float)GetScreenHeight() };
}

// True when the last PollInputEvents brought something a frame should see:
// mouse motion, the wheel, any mouse button or keyboard key going down or
// up, a key repeat, a typed character, a close request, a resize, a focus
// change, a content-scale change, or a press or repeat of the gamepad that
// wlx_raylib_set_gamepad_nav switched on. Every key and button is watched, not
// only the ones Wollix maps, so the application's own IsKeyPressed reads
// survive too. Looking at the character queue empties it, so the characters
// move into the adapter for wlx_process_raylib_input.
static inline bool wlx_raylib_frame_input_arrived(void) {
    WLX_Raylib_Frame_State *st = &g_wlx_raylib_frame;
    bool any = false;

    Vector2 motion = GetMouseDelta();
    Vector2 wheel = GetMouseWheelMoveV();
    if (motion.x != 0.0f || motion.y != 0.0f || wheel.x != 0.0f || wheel.y != 0.0f) any = true;
    for (int button = 0; button <= MOUSE_BUTTON_BACK; button++) {
        if (IsMouseButtonPressed(button) || IsMouseButtonReleased(button)) any = true;
    }
    for (int key = 1; key <= KEY_KB_MENU; key++) {
        if (IsKeyPressed(key) || IsKeyReleased(key) || IsKeyPressedRepeat(key)) any = true;
    }
    // A key pressed and let go within the poll shows only in the queue.
    if (wlx_raylib_take_queues()) any = true;
    if (wlx_raylib_look_at_gamepad(false)) any = true;
    st->looked = true;

    if (WindowShouldClose() || IsWindowResized()) any = true;

    bool focused = IsWindowFocused();
    float scale = wlx_raylib_get_content_scale(NULL);
    if (st->seen && (focused != st->focused || scale != st->scale)) any = true;
    st->seen = true;
    st->focused = focused;
    st->scale = scale;
    return any;
}

// How long wlx_raylib_wait_frame sleeps between looks for input while a
// frame is scheduled, in seconds. Raylib has no timed wait that input can
// end, so input that arrives during a slice waits for the slice to end:
// half a slice on average, a whole one at most. Raylib's WaitTime spins
// for the last 5 % of every sleep whatever its length, so a shorter slice
// adds only wakes and polls. At the default a key waits about 2 ms, and a
// blinking caret costs no more processor time than at 1/60 s; at 1/480 s
// the wait halves again and the processor time rises.
#ifndef WLX_RAYLIB_WAIT_SLICE
#define WLX_RAYLIB_WAIT_SLICE (1.0 / 240.0)
#endif

// Wait until the next frame is needed. Call it once per loop iteration,
// after EndDrawing, in a loop that reads its input through
// wlx_process_raylib_input:
//
//     wlx_end(ctx);
//     EndDrawing();
//     wlx_raylib_wait_frame(ctx);
//
// It reads wlx_frame_delay. A frame due now returns at once, and so does
// input that EndDrawing's own poll already brought. With nothing scheduled
// it blocks in one PollInputEvents under Raylib's event waiting and returns
// when a window event ends that. With a frame scheduled it sleeps in short
// slices, WaitTime and then PollInputEvents, until input arrives or the
// delay has passed. It does so with nothing scheduled too while it watches a
// gamepad, for a gamepad does not end Raylib's event waiting, and returns after
// a second at the latest.
//
// A poll erases what the poll before it brought: press edges, repeat flags,
// the wheel, the character queue, a close request, a resize. So the helper
// looks after every poll and returns at the first sign of any of them,
// before a second poll can run. The characters and key presses it takes from
// Raylib's queues while looking reach the next frames through
// wlx_process_raylib_input; an application that reads GetCharPressed or
// GetKeyPressed itself does not see them. While key presses wait for frames
// of their own, it returns at once.
//
// It watches the gamepad of wlx_raylib_set_gamepad_nav, while that is
// connected and the window is in front, for the presses that become keys. It
// watches no other gamepad and no gestures. An application that draws from
// those, from its own animation or from data arriving elsewhere asks with
// wlx_request_frame or wlx_request_frame_after, or does not call the helper.
// It leaves Raylib's event waiting switched off, so it takes the place of
// EnableEventWaiting; the two do not combine.
//
// From its first call on the adapter reports frame time from its own clock,
// the wait included, so timers see real time; that holds in an iteration
// that skips the helper too. GetFrameTime and GetFPS, which are Raylib's
// own, say little in a loop that waits.
//
// It blocks only where Raylib's platform honours event waiting: on the
// desktop GLFW platform, Raylib's default. Raylib 5.5's SDL, RGFW, DRM and
// Android platforms never read the flag, so there the blocking branch
// returns after one poll and the loop does not rest; nothing is lost.
//
// Calling it is the whole opt-in: a loop that never calls it produces every
// frame, as before. In a WLX_FRAME_CHECK build it never waits, and on
// Raylib's web platform, where the browser owns the loop, it returns at once.
static inline void wlx_raylib_wait_frame(WLX_Context *ctx) {
#if defined(WLX_FRAME_CHECK) || defined(PLATFORM_WEB) || defined(__EMSCRIPTEN__)
    WLX_UNUSED(ctx);
#else
    g_wlx_raylib_frame.wait_used = true;
    if (wlx_key_queue_waiting(&g_wlx_raylib_frame.keys)) return;   // presses and text wait for their frames
    float delay = wlx_frame_delay(ctx);
    if (delay == 0.0f) return;                       // due now
    if (wlx_raylib_frame_input_arrived()) return;    // EndDrawing's poll brought it

    if (delay < 0.0f && !wlx_raylib_gamepad_watched()) {
        EnableEventWaiting();
        PollInputEvents();
        DisableEventWaiting();
        (void)wlx_raylib_frame_input_arrived();
    } else {
        const double slice = WLX_RAYLIB_WAIT_SLICE;
        // With nothing scheduled, a second: a window that is uncovered may have
        // to be drawn again. That ends the blocking wait, but Raylib does not
        // tell a wait in slices.
        double end = GetTime() + (delay < 0.0f ? 1.0 : (double)delay);
        for (;;) {
            double left = end - GetTime();
            if (left <= 0.0) break;
            WaitTime(left < slice ? left : slice);
            PollInputEvents();
            if (wlx_raylib_frame_input_arrived()) break;
            // Unplugged: the next call blocks.
            if (delay < 0.0f && !wlx_raylib_gamepad_watched()) break;
        }
    }
#endif
}

// Upper bound for the clipboard transport buffer, both ways; text beyond
// it is truncated at a UTF-8 boundary. Overridable before include.
#ifndef WLX_RAYLIB_CLIPBOARD_MAX
#define WLX_RAYLIB_CLIPBOARD_MAX (16u * 1024u * 1024u)
#endif

static inline const char *wlx_raylib_clipboard_get(void *user) {
    WLX_UNUSED(user);
    // Raylib's string is copied into a grow-and-reuse buffer (process
    // lifetime) under the cap, as the SDL3 and web adapters do, so a paste
    // never hands the core more than the cap; the pointer is valid until
    // the next clipboard call.
    static char *buf = NULL;
    static size_t cap = 0;
    const char *text = GetClipboardText();
    const char *copy = wlx_clipboard_cstr(&buf, &cap, text,
        text != NULL ? strlen(text) : 0, WLX_RAYLIB_CLIPBOARD_MAX);
    return copy != NULL ? copy : "";
}

static inline void wlx_raylib_clipboard_set(const char *text, size_t len, void *user) {
    WLX_UNUSED(user);
    // SetClipboardText needs a NUL-terminated string; the copy lives in a
    // grow-and-reuse buffer (process lifetime) so arbitrarily long spans
    // survive, bounded only by the soft cap.
    static char *buf = NULL;
    static size_t cap = 0;
    if (text == NULL) return;
    const char *copy = wlx_clipboard_cstr(&buf, &cap, text, len, WLX_RAYLIB_CLIPBOARD_MAX);
    if (copy != NULL) SetClipboardText(copy);
}

// The core calls this only when the resolved shape changes. The enum is
// append-only; this build check flags a new shape this mapping ignores.
_Static_assert(WLX_CURSOR_COUNT == 2, "update wlx_raylib_set_cursor for the new WLX_Cursor_Shape");
static inline void wlx_raylib_set_cursor(WLX_Cursor_Shape shape, void *user) {
    WLX_UNUSED(user);
    SetMouseCursor(shape == WLX_CURSOR_IBEAM ? MOUSE_CURSOR_IBEAM : MOUSE_CURSOR_DEFAULT);
}

// ============================================================================
// Backend table and context
//
// The WLX_Backend table this adapter fills, the font handle, and
// wlx_context_init_raylib.
// ============================================================================

static inline WLX_Backend wlx_backend_raylib(void) {
    return (WLX_Backend){
        .contract_version = WLX_BACKEND_CONTRACT_VERSION,
        .user = NULL,
        .draw_rect = wlx_raylib_draw_rect,
        .draw_rect_lines = wlx_raylib_draw_rect_lines,
        .draw_rect_rounded = wlx_raylib_draw_rect_rounded,
        .draw_rect_rounded_lines = wlx_raylib_draw_rect_rounded_lines,
        .draw_circle = wlx_raylib_draw_circle,
        .draw_ring = wlx_raylib_draw_ring,
        .draw_gradient_v = wlx_raylib_draw_gradient_v,
        .draw_line = wlx_raylib_draw_line,
        .draw_text = wlx_raylib_draw_text_slice,
        .measure_text = wlx_raylib_measure_text_slice,
        .measure_text_advances = wlx_raylib_measure_text_advances,
        .draw_texture = wlx_raylib_draw_texture,
        .begin_scissor = wlx_raylib_begin_scissor,
        .end_scissor = wlx_raylib_end_scissor,
        .get_frame_time = wlx_raylib_get_frame_time,
        .clipboard_get = wlx_raylib_clipboard_get,
        .clipboard_set = wlx_raylib_clipboard_set,
        .set_cursor = wlx_raylib_set_cursor,
        .get_content_scale = wlx_raylib_get_content_scale,
    };
}

static inline WLX_Font wlx_font_from_raylib(Font *font) {
    return (WLX_Font)(uintptr_t)font;
}

static inline void wlx_context_init_raylib(WLX_Context *ctx) {
    WLX_HARD_ASSERT(ctx != NULL, "wlx_context_init_raylib requires a non-NULL context");
    ctx->backend = wlx_backend_raylib();
    wlx_backend_bound(ctx);
    // Key presses and text taken for a context bound before are not this
    // one's.
    wlx_key_queue_clear(&g_wlx_raylib_frame.keys);
    wlx_zero_struct(g_wlx_raylib_frame.queued);
    g_wlx_raylib_frame.held_last = wlx_raylib_held_mods();
    g_wlx_raylib_frame.silent_last = wlx_raylib_silenced();
    wlx_raylib_gamepad_mute();
    wlx_raylib_text_cache_clear();
#if WLX_RAYLIB_TEXT_CACHE_CAP > 0
    (void)wlx_cache_env_changed(&g_wlx_raylib_text_cache, ctx->text_env_generation);
#endif
#ifdef WLX_PERF
    wlx_perf_raylib_install_timer(ctx);
#endif
}

#undef WLX_RAYLIB_PERF_INC
#undef WLX_RAYLIB_SCOPE_BEGIN
#undef WLX_RAYLIB_SCOPE_END

#endif // WOLLIX_RAYLIB_H_
