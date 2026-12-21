/*
 * Copyright (c) 2026 Dainis Berzins
 * Licensed under the MIT License. See LICENSE file for full text.
 */

#ifndef WOLLIX_WASM_H_
#define WOLLIX_WASM_H_

// ============================================================================
// wollix_wasm.h - Bare-wasm32 backend adapter for wollix
//
// Bridges the WLX_Backend interface to wasm imports implemented by the JS
// host (wollix_wasm.js). Structs (WLX_Rect, WLX_Color) are
// flattened to scalar arguments; WLX_Color is packed as a single uint32_t.
//
// Usage:
//   #define WOLLIX_IMPLEMENTATION
//   #include "wollix.h"
//   #include "wollix_wasm.h"
//
//   WLX_Context ctx = {0};
//   wlx_context_init_wasm(&ctx);
// ============================================================================

// ============================================================================
// Includes and checks
//
// What must precede this header, and its C-only rule.
// ============================================================================

#if defined(__INTELLISENSE__) && !defined(WOLLIX_H_)
#include "wollix.h"
#endif

#ifndef WOLLIX_H_
#error "Include wollix.h before wollix_wasm.h"
#endif

#ifdef __cplusplus
#error "wollix_wasm.h is not includable from C++: include it in the C file that defines WOLLIX_IMPLEMENTATION"
#endif

// ============================================================================
// Colour packing
//
// A WLX_Color packed into the one integer the host imports take.
// ============================================================================

static inline uint32_t wlx_wasm_pack_color(WLX_Color c) {
    return ((uint32_t)c.r << 24) | ((uint32_t)c.g << 16)
         | ((uint32_t)c.b << 8)  | ((uint32_t)c.a);
}

// ============================================================================
// Block pool allocator
//
// A size-class pool over the host's linear memory, with its allocator hooks
// for the frame arenas.
// ============================================================================

// Recycles fixed-size blocks bucketed by power-of-two size class. The bare
// WASM libc shim implements free() as a no-op, so every realloc() leaks the
// old buffer. Routing the WLX_Arena_Pool general group through this pool
// returns shrunk/replaced blocks to a free-list keyed by class, eliminating
// cumulative heap waste.
//
// Sizing constants:
//   - WLX_WASM_POOL_MIN_ORDER: 8  -> 256 byte smallest class
//   - WLX_WASM_POOL_MAX_ORDER: 20 -> 1 MiB largest class
// A request above the largest class (wlx_wasm_pool_oversize) is served by a
// block of exactly its size, outside the classes: malloc'd, never pooled,
// and handed to free() when released. A sub-arena growing past 1 MiB
// therefore takes a fresh block on every growth, and on the bare-WASM
// target (where free() is a no-op) each replaced one stays allocated. The
// general-group buffers (commands, scratch, layouts, stacks) reach that
// size only in frames with tens of thousands of draw commands.

// Both orders are overridable before including this header.
#ifndef WLX_WASM_POOL_MIN_ORDER
#define WLX_WASM_POOL_MIN_ORDER  8
#endif
#ifndef WLX_WASM_POOL_MAX_ORDER
#define WLX_WASM_POOL_MAX_ORDER  20
#endif
#define WLX_WASM_POOL_CLASSES    (WLX_WASM_POOL_MAX_ORDER - WLX_WASM_POOL_MIN_ORDER + 1)

typedef struct WLX_Wasm_Block {
    struct WLX_Wasm_Block *next;
} WLX_Wasm_Block;

typedef struct {
    WLX_Wasm_Block *free_list[WLX_WASM_POOL_CLASSES];
    size_t alloc_count;   // total alloc operations that hit malloc
    size_t reuse_count;   // total alloc operations that reused a free block
    size_t free_count;    // total free operations into the pool
    size_t bytes_in_use;  // bytes currently handed out to callers
    size_t high_water;    // peak bytes_in_use observed
} WLX_Wasm_Pool;

static inline int wlx_wasm_pool_class(size_t size) {
    int order = WLX_WASM_POOL_MIN_ORDER;
    size_t block;
    if (size == 0) size = 1;
    block = (size_t)1 << order;
    while (block < size && order < WLX_WASM_POOL_MAX_ORDER) {
        order++;
        block <<= 1;
    }
    return order - WLX_WASM_POOL_MIN_ORDER;
}

static inline size_t wlx_wasm_pool_class_size(int cls) {
    return (size_t)1 << ((size_t)cls + WLX_WASM_POOL_MIN_ORDER);
}

// True for a request no class can hold: it takes a block of its own size.
static inline bool wlx_wasm_pool_oversize(size_t size) {
    return size > ((size_t)1 << WLX_WASM_POOL_MAX_ORDER);
}

static inline void *wlx_wasm_pool_alloc(size_t size, void *user) {
    WLX_Wasm_Pool *pool = (WLX_Wasm_Pool *)user;
    int cls;
    size_t block_size;
    void *p;

    if (size == 0) size = 1;
    if (wlx_wasm_pool_oversize(size)) {
        cls = -1;
        block_size = size;
    } else {
        cls = wlx_wasm_pool_class(size);
        block_size = wlx_wasm_pool_class_size(cls);
    }

    if (cls >= 0 && pool->free_list[cls] != NULL) {
        WLX_Wasm_Block *blk = pool->free_list[cls];
        pool->free_list[cls] = blk->next;
        pool->reuse_count++;
        pool->bytes_in_use += block_size;
        if (pool->bytes_in_use > pool->high_water) pool->high_water = pool->bytes_in_use;
        return (void *)blk;
    }

    p = malloc(block_size);
    if (p != NULL) {
        pool->alloc_count++;
        pool->bytes_in_use += block_size;
        if (pool->bytes_in_use > pool->high_water) pool->high_water = pool->bytes_in_use;
    }
    return p;
}

static inline void wlx_wasm_pool_free(void *ptr, size_t size, void *user) {
    WLX_Wasm_Pool *pool = (WLX_Wasm_Pool *)user;
    int cls;
    size_t block_size;
    WLX_Wasm_Block *blk;

    if (ptr == NULL) return;
    if (size == 0) size = 1;
    pool->free_count++;
    if (wlx_wasm_pool_oversize(size)) {
        if (pool->bytes_in_use >= size) pool->bytes_in_use -= size;
        free(ptr);
        return;
    }
    cls = wlx_wasm_pool_class(size);
    block_size = wlx_wasm_pool_class_size(cls);
    if (pool->bytes_in_use >= block_size) pool->bytes_in_use -= block_size;

    blk = (WLX_Wasm_Block *)ptr;
    blk->next = pool->free_list[cls];
    pool->free_list[cls] = blk;
}

static inline void *wlx_wasm_pool_realloc(void *ptr, size_t old_size,
    size_t new_size, void *user)
{
    int old_cls;
    int new_cls;
    void *new_ptr;
    size_t copy;

    if (ptr == NULL) return wlx_wasm_pool_alloc(new_size, user);
    if (new_size == 0) {
        wlx_wasm_pool_free(ptr, old_size, user);
        return NULL;
    }

    // A same-class resize keeps the block; an oversize block is exactly its
    // request, so any resize to or from one moves.
    if (!wlx_wasm_pool_oversize(old_size) && !wlx_wasm_pool_oversize(new_size)) {
        old_cls = wlx_wasm_pool_class(old_size == 0 ? 1 : old_size);
        new_cls = wlx_wasm_pool_class(new_size);
        if (new_cls == old_cls) {
            return ptr;
        }
    }

    new_ptr = wlx_wasm_pool_alloc(new_size, user);
    if (new_ptr != NULL) {
        copy = old_size < new_size ? old_size : new_size;
        if (copy > 0) memcpy(new_ptr, ptr, copy);
    }
    wlx_wasm_pool_free(ptr, old_size, user);
    return new_ptr;
}

static inline WLX_Allocator wlx_wasm_allocator(WLX_Wasm_Pool *pool) {
    return (WLX_Allocator){
        .alloc   = wlx_wasm_pool_alloc,
        .realloc = wlx_wasm_pool_realloc,
        .free    = wlx_wasm_pool_free,
        .user    = pool,
    };
}

// ============================================================================
// Host imports
//
// The functions the JS host provides, one import per backend need.
// ============================================================================

#ifdef __wasm__
#define WLX_WASM_IMPORT(name) \
    __attribute__((import_module("wlx"), import_name(name)))
#else
#define WLX_WASM_IMPORT(name)
#endif

#ifdef __wasm32__
// The host reads size_t and pointer-sized values as 32-bit words (the unit
// ends of measure_text_advances through a Uint32Array, the texture and font
// handles as numbers): wasm32 makes both 4 bytes, and this holds a build to
// it.
_Static_assert(sizeof(size_t) == 4 && sizeof(uintptr_t) == 4,
    "the JS host reads size_t and uintptr_t as 32-bit values");
#endif

WLX_WASM_IMPORT("draw_rect")
extern void wlx_wasm_import_draw_rect(
    float x, float y, float w, float h, uint32_t rgba);

WLX_WASM_IMPORT("draw_rect_lines")
extern void wlx_wasm_import_draw_rect_lines(
    float x, float y, float w, float h, float thick, uint32_t rgba);

WLX_WASM_IMPORT("draw_rect_rounded")
extern void wlx_wasm_import_draw_rect_rounded(
    float x, float y, float w, float h, float roundness, int segments,
    uint32_t rgba);

WLX_WASM_IMPORT("draw_rect_rounded_lines")
extern void wlx_wasm_import_draw_rect_rounded_lines(
    float x, float y, float w, float h, float roundness, int segments,
    float thick, uint32_t rgba);

WLX_WASM_IMPORT("draw_circle")
extern void wlx_wasm_import_draw_circle(
    float cx, float cy, float radius, int segments, uint32_t rgba);

WLX_WASM_IMPORT("draw_ring")
extern void wlx_wasm_import_draw_ring(
    float cx, float cy, float inner_r, float outer_r, int segments,
    uint32_t rgba);

WLX_WASM_IMPORT("draw_line")
extern void wlx_wasm_import_draw_line(
    float x1, float y1, float x2, float y2, float thick, uint32_t rgba);

// The text pair carries the style's spacing in units: the host applies it
// as canvas letterSpacing, one gap between characters, as Raylib's adapter
// does (a measure adds n - 1 gaps for n characters).
WLX_WASM_IMPORT("draw_text_slice")
extern void wlx_wasm_import_draw_text_slice(
    const char *text, uint32_t len, float x, float y, uintptr_t font,
    int font_size, int spacing, uint32_t rgba);

WLX_WASM_IMPORT("measure_text_slice")
extern void wlx_wasm_import_measure_text_slice(
    const char *text, uint32_t len, uintptr_t font, int font_size,
    int spacing, float *out_w, float *out_h);

// Batched cumulative advances: the host fills out[i] with the canvas width
// of the run prefix [0, unit_ends[i]) for each of unit_count strictly
// increasing byte ends (size_t == uint32 on wasm32) and returns the number
// filled - one boundary crossing per chunk instead of one per unit.
WLX_WASM_IMPORT("measure_text_advances")
extern uint32_t wlx_wasm_import_measure_text_advances(
    const char *text, uint32_t len, uintptr_t font, int font_size,
    const size_t *unit_ends, uint32_t unit_count, float *out_advances);

WLX_WASM_IMPORT("draw_texture")
extern void wlx_wasm_import_draw_texture(
    uintptr_t handle, float sx, float sy, float sw, float sh,
    float dx, float dy, float dw, float dh, uint32_t tint);

// Texture authoring imports. The host owns texture storage; C passes RGBA8
// pixel data and receives an opaque nonzero handle (or 0 on failure). Pixels
// are copied during the create call, so the buffer can be freed on return.
WLX_WASM_IMPORT("create_texture")
extern uintptr_t wlx_wasm_import_create_texture(
    const uint8_t *rgba, uint32_t width, uint32_t height);

WLX_WASM_IMPORT("destroy_texture")
extern void wlx_wasm_import_destroy_texture(uintptr_t handle);

WLX_WASM_IMPORT("begin_scissor")
extern void wlx_wasm_import_begin_scissor(
    float x, float y, float w, float h);

WLX_WASM_IMPORT("end_scissor")
extern void wlx_wasm_import_end_scissor(void);

WLX_WASM_IMPORT("get_frame_time")
extern float wlx_wasm_import_get_frame_time(void);

// Fonts (wlx_wasm_font_load). font_load registers a font file, a URL
// relative to the page, and returns its nonzero handle at once (0 refuses
// the request); font_unload removes one; font_generation counts every
// change of a face's metrics: a face loaded, or one removed.
WLX_WASM_IMPORT("font_load")
extern uint32_t wlx_wasm_import_font_load(const char *path, uint32_t len);

WLX_WASM_IMPORT("font_unload")
extern void wlx_wasm_import_font_unload(uint32_t handle);

WLX_WASM_IMPORT("font_generation")
extern uint32_t wlx_wasm_import_font_generation(void);

// Device pixels per CSS pixel: the host answers with window.devicePixelRatio.
WLX_WASM_IMPORT("content_scale")
extern float wlx_wasm_import_content_scale(void);

// When the application needs its next frame, in seconds (wlx_frame_delay's
// value): the host runs a frame at once for 0, after the delay for a
// positive value, and only when input arrives for a negative one. Called
// inside the frame export it is read once the frame returns; called
// anywhere else it acts at once, and only to bring a frame sooner. A module
// that never calls it does not import it, and the host then runs a frame on
// every animation tick.
WLX_WASM_IMPORT("schedule_frame")
extern void wlx_wasm_import_schedule_frame(float seconds);

// Keep a key's shortcuts from the browser (wlx_wasm_keep_shortcut). The host
// answers 1, or 0 for a key it refuses.
WLX_WASM_IMPORT("keep_shortcut")
extern uint32_t wlx_wasm_import_keep_shortcut(uint32_t key);

// Clipboard transport. clipboard_get_into copies the host's cached clipboard
// string into buf (up to cap bytes, UTF-8-boundary safe) and returns the byte
// count. clipboard_set copies a (text, len) span to the host clipboard cache.
WLX_WASM_IMPORT("clipboard_get_into")
extern uint32_t wlx_wasm_import_clipboard_get_into(char *buf, uint32_t cap);

WLX_WASM_IMPORT("clipboard_set")
extern void wlx_wasm_import_clipboard_set(const char *text, uint32_t len);

// Cursor shape: the host maps a WLX_Cursor_Shape value onto the canvas CSS
// cursor. Called by the core only when the shape changes.
WLX_WASM_IMPORT("set_cursor")
extern void wlx_wasm_import_set_cursor(uint32_t shape);

// Composition anchor: the host focuses its hidden text proxy at the caret
// line of the focused editable text widget (or blurs it when active is 0),
// so the browser's input method engages and its candidate window sits at
// the caret. Units are CSS pixels inside the canvas. Called by the core only
// when the anchor changes.
WLX_WASM_IMPORT("set_text_input_area")
extern void wlx_wasm_import_set_text_input_area(int32_t active, float x, float y, float w,
                                                float h, float cursor, int32_t multiline,
                                                int32_t password);

// Input claims (WLX_Input_Claims), as the bits below; the host decodes them
// with its CLAIM_BITS table, which tools/web_check.py --host-tables compares
// with these. A host that shares its page keeps from the page what is claimed
// and leaves the rest. Called by the core only when the claims change.
#define WLX_WASM_CLAIM_TAB         (1u << 0)
#define WLX_WASM_CLAIM_SHIFT_TAB   (1u << 1)
#define WLX_WASM_CLAIM_WHEEL_UP    (1u << 2)
#define WLX_WASM_CLAIM_WHEEL_DOWN  (1u << 3)
#define WLX_WASM_CLAIM_WHEEL_LEFT  (1u << 4)
#define WLX_WASM_CLAIM_WHEEL_RIGHT (1u << 5)
WLX_WASM_IMPORT("set_input_claims")
extern void wlx_wasm_import_set_input_claims(uint32_t bits);

#if defined(WLX_PERF) && defined(WLX_WASM_PERF_TIMESTAMP)
WLX_WASM_IMPORT("perf_now_ns")
extern uint64_t wlx_wasm_import_perf_now_ns(void);
#endif

#undef WLX_WASM_IMPORT

// ============================================================================
// Perf counters
//
// The adapter's WLX_PERF frame and its scope macros, empty without the flag.
// ============================================================================

#ifdef WLX_PERF
typedef struct {
    WLX_PERF_BACKEND_COMMON_FIELDS;
    uint64_t text_cache_lookups;
    uint64_t text_cache_hits;
    uint64_t text_cache_misses;
    uint64_t text_cache_evictions;
    uint64_t text_cache_collision_rejections;
} WLX_Perf_Wasm_Frame;

typedef struct {
    WLX_Perf_Wasm_Frame current;
    WLX_Perf_Wasm_Frame last;
    WLX_Perf_Backend_Clock clock;
} WLX_Perf_Wasm_State;

static WLX_Perf_Wasm_State g_wlx_perf_wasm_state = {0};
#endif

#ifdef WLX_PERF
static inline bool wlx_perf_wasm_timer_available(void) {
#ifdef WLX_WASM_PERF_TIMESTAMP
    return true;
#else
    return false;
#endif
}

static inline uint64_t wlx_perf_wasm_timestamp(void *user) {
    WLX_UNUSED(user);
#ifdef WLX_WASM_PERF_TIMESTAMP
    return wlx_wasm_import_perf_now_ns();
#else
    return 0;
#endif
}

static inline void wlx_perf_wasm_install_timer(WLX_Context *ctx) {
#ifdef WLX_WASM_PERF_TIMESTAMP
    wlx_perf_set_timer(ctx, wlx_perf_wasm_timestamp, NULL);
#else
    WLX_UNUSED(ctx);
#endif
}

static inline void wlx_perf_wasm_begin_frame(uint64_t frame_index) {
    WLX_Perf_Wasm_State *st = &g_wlx_perf_wasm_state;
    wlx_zero_struct(st->current);
    st->current.frame_index = frame_index;
    st->current.timer_available = wlx_perf_wasm_timer_available();
    st->clock.timer_available = st->current.timer_available;
    st->clock.timestamp = wlx_perf_wasm_timestamp;
    st->clock.timestamp_user = NULL;
    wlx_perf_backend_frame_begin(&st->clock);
}

static inline void wlx_perf_wasm_end_frame(uint64_t frame_index) {
    WLX_Perf_Wasm_State *st = &g_wlx_perf_wasm_state;
    if (!st->clock.capturing) return;
    if (frame_index != 0) st->current.frame_index = frame_index;
    st->last = st->current;
    wlx_perf_backend_frame_end(&st->clock);
}

static inline void wlx_perf_wasm_reset(void) {
    wlx_zero_struct(g_wlx_perf_wasm_state);
}

static inline const WLX_Perf_Wasm_Frame *wlx_perf_wasm_get_last_frame(void) {
    return &g_wlx_perf_wasm_state.last;
}

static inline void wlx_perf_wasm_present_begin(void) {
    wlx_perf_backend_present_begin(&g_wlx_perf_wasm_state.clock);
}

static inline void wlx_perf_wasm_present_end(void) {
    wlx_perf_backend_present_end(&g_wlx_perf_wasm_state.clock,
        &g_wlx_perf_wasm_state.current.present_ns);
}

#define WLX_WASM_PERF_INC(field) \
    wlx_perf_backend_inc(&g_wlx_perf_wasm_state.clock, \
                         &g_wlx_perf_wasm_state.current.field)
#else
#define WLX_WASM_PERF_INC(field) ((void)0)
#endif

// Timed scope of one backend callback body: END (one per exit path)
// accumulates into the named duration field; both are no-ops without
// WLX_PERF.
#define WLX_WASM_SCOPE_BEGIN() \
    WLX_PERF_SCOPE_BEGIN(&g_wlx_perf_wasm_state.clock)
#define WLX_WASM_SCOPE_END(field) \
    WLX_PERF_SCOPE_END(&g_wlx_perf_wasm_state.clock, \
                       &g_wlx_perf_wasm_state.current.field)

// ============================================================================
// Text cache
//
// The measured-text cache on the core cache index, cleared when the host's
// fonts change.
// ============================================================================

//
// Whole-string measures (the measure_text callback) are answered from
// a table when the same bytes were measured before in the same font, size
// and spacing, so a frame that repeats an earlier one makes no measuring
// call into the host. The table is the core's cache index (WLX_Cache_Index)
// over this adapter's slots, with each slot's measured size at the same
// position. The key is the core's wlx_cache_key (font handle, font size,
// spacing, length, wlx_hash_fnv1a64 of the bytes); the bytes are not stored,
// so a hash collision is a false hit. A miss whose probe window is full
// evicts the entry used longest ago, so the strings a frame repeats survive
// a table filled by everything measured earlier (the line numbers of a long
// document paged through, for example). The frame count advances where the
// core asks for the frame time, exactly once per frame. The adapter clears
// the table itself whenever ctx->text_env_generation moves (a font that
// arrived, a style transform, a content-scale change);
// wlx_wasm_text_cache_clear() is for an application that changes something
// the key cannot see. Batched advances are not cached here: the core keeps
// them per line.

// Capacity in entries (default 2048, as on Raylib). 0 compiles the cache
// out, and every measure crosses into the host.
#ifndef WLX_WASM_TEXT_CACHE_CAP
#define WLX_WASM_TEXT_CACHE_CAP 2048
#endif

// Slots a lookup walks, from the key's home (its text hash mixed with its
// style), before it misses.
#ifndef WLX_WASM_TEXT_CACHE_PROBE_LIMIT
#define WLX_WASM_TEXT_CACHE_PROBE_LIMIT 8
#endif

#if WLX_WASM_TEXT_CACHE_CAP > 0
// The smallest power of two above CAP * 5/3, so a full table stays under
// 0.6 load: 4096 slots at the default.
#define WLX_WASM_TEXT_CACHE_SLOTS WLX_CACHE_SLOTS_FOR(WLX_WASM_TEXT_CACHE_CAP)

// Zero-initialised, so the table costs linear memory and not module size.
static WLX_Cache_Slot g_wlx_wasm_text_slots[WLX_WASM_TEXT_CACHE_SLOTS];
static WLX_Cache_Size g_wlx_wasm_text_sizes[WLX_WASM_TEXT_CACHE_SLOTS];
static WLX_Cache_Index g_wlx_wasm_text_cache =
    WLX_CACHE_INDEX_INIT(g_wlx_wasm_text_slots, WLX_WASM_TEXT_CACHE_PROBE_LIMIT);
#endif

// Drop every cached measurement: O(1), the core index's generation bump. An
// application calls it when text measures differently for a reason the key
// does not carry (a font it replaced under the same handle, for example).
// The cache counters start over.
static inline void wlx_wasm_text_cache_clear(void) {
#if WLX_WASM_TEXT_CACHE_CAP > 0
    wlx_cache_clear(&g_wlx_wasm_text_cache);
#endif
#ifdef WLX_PERF
    WLX_CACHE_PERF_RESET(g_wlx_perf_wasm_state);
#endif
}

// On a hit, writes (w, h) and returns true. On a miss, returns false and
// names in *slot where wlx_wasm_text_cache_store keeps the measurement.
static inline bool wlx_wasm_text_cache_lookup(const WLX_Cache_Key *key,
        float *out_w, float *out_h, size_t *slot) {
#if WLX_WASM_TEXT_CACHE_CAP > 0
    WLX_Cache_Find f = wlx_cache_find(&g_wlx_wasm_text_cache, key);
    WLX_CACHE_PERF_COUNT(WLX_WASM_PERF_INC, f);
    *slot = f.slot;
    if (!f.hit) return false;
    *out_w = g_wlx_wasm_text_sizes[f.slot].w;
    *out_h = g_wlx_wasm_text_sizes[f.slot].h;
    return true;
#else
    WLX_UNUSED(key); WLX_UNUSED(out_w); WLX_UNUSED(out_h);
    *slot = 0;
    return false;
#endif
}

// Keeps a fresh measurement in the slot its lookup's miss named.
static inline void wlx_wasm_text_cache_store(const WLX_Cache_Key *key, size_t slot,
        float w, float h) {
#if WLX_WASM_TEXT_CACHE_CAP > 0
    wlx_cache_fill(&g_wlx_wasm_text_cache, slot, key);
    g_wlx_wasm_text_sizes[slot].w = w;
    g_wlx_wasm_text_sizes[slot].h = h;
#else
    WLX_UNUSED(key); WLX_UNUSED(slot); WLX_UNUSED(w); WLX_UNUSED(h);
#endif
}

// ============================================================================
// Shapes and text
//
// Rects, rounded rects, circles, rings and lines, the text pair and advances,
// textures, and the scissor pair, each one host call.
// ============================================================================

static inline void wlx_wasm_draw_rect(WLX_Rect r, WLX_Color c, void *user) {
    WLX_UNUSED(user);
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(draw_rect_calls);
    WLX_WASM_PERF_INC(geometry_submit_calls);
    wlx_wasm_import_draw_rect(r.x, r.y, r.w, r.h, wlx_wasm_pack_color(c));
    WLX_WASM_SCOPE_END(geometry_ns);
}

static inline void wlx_wasm_draw_rect_lines(WLX_Rect r, float thick, WLX_Color c, void *user) {
    WLX_UNUSED(user);
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(draw_rect_lines_calls);
    WLX_WASM_PERF_INC(geometry_submit_calls);
    wlx_wasm_import_draw_rect_lines(
        r.x, r.y, r.w, r.h, thick, wlx_wasm_pack_color(c));
    WLX_WASM_SCOPE_END(geometry_ns);
}

static inline void wlx_wasm_draw_rect_rounded(
        WLX_Rect r, float roundness, int segments, WLX_Color c, void *user) {
    WLX_UNUSED(user);
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(draw_rect_rounded_calls);
    WLX_WASM_PERF_INC(geometry_submit_calls);
    wlx_wasm_import_draw_rect_rounded(
        r.x, r.y, r.w, r.h, roundness, segments, wlx_wasm_pack_color(c));
    WLX_WASM_SCOPE_END(geometry_ns);
}

static inline void wlx_wasm_draw_rect_rounded_lines(
        WLX_Rect r, float roundness, int segments, float thick, WLX_Color c, void *user) {
    WLX_UNUSED(user);
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(draw_rect_rounded_lines_calls);
    WLX_WASM_PERF_INC(geometry_submit_calls);
    wlx_wasm_import_draw_rect_rounded_lines(
        r.x, r.y, r.w, r.h, roundness, segments, thick, wlx_wasm_pack_color(c));
    WLX_WASM_SCOPE_END(geometry_ns);
}

static inline void wlx_wasm_draw_circle(
        float cx, float cy, float radius, int segments, WLX_Color c, void *user) {
    WLX_UNUSED(user);
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(draw_circle_calls);
    WLX_WASM_PERF_INC(geometry_submit_calls);
    wlx_wasm_import_draw_circle(
        cx, cy, radius, segments, wlx_wasm_pack_color(c));
    WLX_WASM_SCOPE_END(geometry_ns);
}

static inline void wlx_wasm_draw_ring(
        float cx, float cy, float inner_r, float outer_r, int segments,
        WLX_Color c, void *user) {
    WLX_UNUSED(user);
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(draw_ring_calls);
    WLX_WASM_PERF_INC(geometry_submit_calls);
    wlx_wasm_import_draw_ring(
        cx, cy, inner_r, outer_r, segments, wlx_wasm_pack_color(c));
    WLX_WASM_SCOPE_END(geometry_ns);
}

static inline void wlx_wasm_draw_line(
        float x1, float y1, float x2, float y2, float thick, WLX_Color c, void *user) {
    WLX_UNUSED(user);
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(draw_line_calls);
    WLX_WASM_PERF_INC(geometry_submit_calls);
    wlx_wasm_import_draw_line(x1, y1, x2, y2, thick, wlx_wasm_pack_color(c));
    WLX_WASM_SCOPE_END(geometry_ns);
}

static inline void wlx_wasm_draw_text_slice(
        const char *text, size_t len, float x, float y, WLX_Text_Style style, void *user) {
    WLX_UNUSED(user);
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(draw_text_calls);
    wlx_wasm_import_draw_text_slice(
        text, (uint32_t)len, x, y, style.font, style.font_size, style.spacing,
        wlx_wasm_pack_color(style.color));
    WLX_WASM_SCOPE_END(text_draw_ns);
}

// A cached measurement makes no call into the host (see "Measurement cache").
static inline void wlx_wasm_measure_text_slice(
        const char *text, size_t len, WLX_Text_Style style,
        float *out_w, float *out_h, void *user) {
    WLX_UNUSED(user);
    if (!wlx_measure_args(&text, &len, out_w, out_h)) return;
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(measure_text_calls);
    WLX_Cache_Key key = wlx_cache_key(style.font, style.font_size, style.spacing,
                                      len, wlx_hash_fnv1a64(text, len));
    size_t slot;
    if (wlx_wasm_text_cache_lookup(&key, out_w, out_h, &slot)) {
        WLX_WASM_SCOPE_END(text_measure_ns);
        return;
    }
    wlx_wasm_import_measure_text_slice(
        text, (uint32_t)len, style.font, style.font_size, style.spacing,
        out_w, out_h);
    wlx_wasm_text_cache_store(&key, slot, *out_w, *out_h);
    WLX_WASM_SCOPE_END(text_measure_ns);
}

// Text with nonzero spacing fills no advances and makes no call into the
// host: the core then measures each prefix whole through measure_text, which
// applies the spacing, so the advances and the measures cannot disagree. The
// host's batched answer (width tables, word splits) is for spacing 0.
static inline size_t wlx_wasm_measure_text_advances(
        const char *text, size_t len, WLX_Text_Style style,
        const size_t *unit_ends, size_t unit_count, float *out_advances, void *user) {
    WLX_UNUSED(user);
    if (text == NULL || unit_ends == NULL || out_advances == NULL || unit_count == 0)
        return 0;
    if (style.spacing != 0) return 0;
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(measure_text_calls);
    uint32_t filled = wlx_wasm_import_measure_text_advances(
        text, (uint32_t)len, style.font, style.font_size,
        unit_ends, (uint32_t)unit_count, out_advances);
    WLX_WASM_SCOPE_END(text_measure_ns);
    return (size_t)filled;
}

static inline void wlx_wasm_draw_texture(
        WLX_Texture tex, WLX_Rect src, WLX_Rect dst, WLX_Color tint, void *user) {
    WLX_UNUSED(user);
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(draw_texture_calls);
    wlx_wasm_import_draw_texture(
        tex.handle,
        src.x, src.y, src.w, src.h,
        dst.x, dst.y, dst.w, dst.h,
        wlx_wasm_pack_color(tint));
    WLX_WASM_SCOPE_END(texture_ns);
}

static inline WLX_Texture wlx_wasm_texture_create(
        const uint8_t *rgba, int width, int height) {
    WLX_Texture tex = {0};
    if (rgba == NULL || width <= 0 || height <= 0) return tex;
    tex.handle = wlx_wasm_import_create_texture(
        rgba, (uint32_t)width, (uint32_t)height);
    if (tex.handle == 0) return (WLX_Texture){0};
    tex.width  = width;
    tex.height = height;
    return tex;
}

static inline void wlx_wasm_texture_destroy(WLX_Texture tex) {
    if (tex.handle == 0) return;
    wlx_wasm_import_destroy_texture(tex.handle);
}

static inline void wlx_wasm_begin_scissor(WLX_Rect r, void *user) {
    WLX_UNUSED(user);
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(begin_scissor_calls);
    WLX_WASM_PERF_INC(clip_change_calls);
    wlx_wasm_import_begin_scissor(r.x, r.y, r.w, r.h);
    WLX_WASM_SCOPE_END(scissor_ns);
}

static inline void wlx_wasm_end_scissor(void *user) {
    WLX_UNUSED(user);
    WLX_WASM_SCOPE_BEGIN();
    WLX_WASM_PERF_INC(end_scissor_calls);
    WLX_WASM_PERF_INC(clip_change_calls);
    wlx_wasm_import_end_scissor();
    WLX_WASM_SCOPE_END(scissor_ns);
}

// ============================================================================
// Frame, clipboard, cursor and the input area
//
// Frame time and content scale, the clipboard, the cursor shape, and the
// composition anchor.
// ============================================================================

// The core calls it exactly once per frame, whatever input handler the
// application passes, which makes it this adapter's frame hook: it counts
// the frame for the measurement cache's eviction order.
static inline float wlx_wasm_get_frame_time(void *user) {
    WLX_UNUSED(user);
#if WLX_WASM_TEXT_CACHE_CAP > 0
    wlx_cache_next_frame(&g_wlx_wasm_text_cache);
#endif
    return wlx_wasm_import_get_frame_time();
}

static inline float wlx_wasm_get_content_scale(void *user) {
    WLX_UNUSED(user);
    return wlx_wasm_import_content_scale();
}

// Upper bound for the clipboard receive buffer. Overridable before include.
#ifndef WLX_WASM_CLIPBOARD_MAX
#define WLX_WASM_CLIPBOARD_MAX (16u * 1024u * 1024u)
#endif

// Grow-and-reuse receive buffer. The host writes at most `cap` bytes (never
// splitting a UTF-8 sequence) and returns the count, so a count within the
// 3-byte backoff window of the cap may mean truncation: grow and re-fetch
// until the text provably fit or the soft cap is reached. Growth is
// geometric, so the no-op-free libc shim leaks at most ~1x the final size.
static char *g_wlx_wasm_clipboard_buf = NULL;
static uint32_t g_wlx_wasm_clipboard_cap = 0;

static inline const char *wlx_wasm_clipboard_get(void *user) {
    WLX_UNUSED(user);
    if (g_wlx_wasm_clipboard_buf == NULL) {
        // First fetch: start small, but never above the (overridable) soft
        // cap plus its terminator byte.
        g_wlx_wasm_clipboard_cap = 4096 < WLX_WASM_CLIPBOARD_MAX + 1
            ? 4096 : WLX_WASM_CLIPBOARD_MAX + 1;
        g_wlx_wasm_clipboard_buf = (char *)wlx_alloc(g_wlx_wasm_clipboard_cap);
        if (g_wlx_wasm_clipboard_buf == NULL) {
            g_wlx_wasm_clipboard_cap = 0;
            return "";
        }
    }
    for (;;) {
        uint32_t room = g_wlx_wasm_clipboard_cap - 1;
        uint32_t n = wlx_wasm_import_clipboard_get_into(g_wlx_wasm_clipboard_buf, room);
        if (n > room) n = room;
        if (n + 4 <= room || room >= WLX_WASM_CLIPBOARD_MAX) {
            g_wlx_wasm_clipboard_buf[n] = '\0';
            return g_wlx_wasm_clipboard_buf;
        }
        uint32_t new_cap = g_wlx_wasm_clipboard_cap * 2;
        if (new_cap > WLX_WASM_CLIPBOARD_MAX + 1) new_cap = WLX_WASM_CLIPBOARD_MAX + 1;
        char *new_buf = (char *)wlx_alloc(new_cap);
        if (new_buf == NULL) {
            g_wlx_wasm_clipboard_buf[n] = '\0';
            return g_wlx_wasm_clipboard_buf;
        }
        wlx_free(g_wlx_wasm_clipboard_buf);
        g_wlx_wasm_clipboard_buf = new_buf;
        g_wlx_wasm_clipboard_cap = new_cap;
    }
}

static inline void wlx_wasm_clipboard_set(const char *text, size_t len, void *user) {
    WLX_UNUSED(user);
    wlx_wasm_import_clipboard_set(text, (uint32_t)len);
}

// The host's set_cursor (web/wollix_wasm.js) maps the shape onto the canvas
// CSS cursor. The enum is append-only; this build check flags a new shape
// the JS map must learn about.
_Static_assert(WLX_CURSOR_COUNT == 2, "update the JS set_cursor map for the new WLX_Cursor_Shape");
static inline void wlx_wasm_set_cursor(WLX_Cursor_Shape shape, void *user) {
    WLX_UNUSED(user);
    wlx_wasm_import_set_cursor((uint32_t)shape);
}

static inline void wlx_wasm_set_text_input_area(const WLX_Text_Input_Area *area, void *user) {
    WLX_UNUSED(user);
    if (area == NULL) return;
    wlx_wasm_import_set_text_input_area(area->active ? 1 : 0,
        area->line.x, area->line.y, area->line.w, area->line.h, area->cursor,
        area->multiline ? 1 : 0, area->password ? 1 : 0);
}

static inline void wlx_wasm_set_input_claims(const WLX_Input_Claims *claims, void *user) {
    WLX_UNUSED(user);
    if (claims == NULL) return;
    wlx_wasm_import_set_input_claims(
          (claims->tab         ? WLX_WASM_CLAIM_TAB         : 0u)
        | (claims->shift_tab   ? WLX_WASM_CLAIM_SHIFT_TAB   : 0u)
        | (claims->wheel_up    ? WLX_WASM_CLAIM_WHEEL_UP    : 0u)
        | (claims->wheel_down  ? WLX_WASM_CLAIM_WHEEL_DOWN  : 0u)
        | (claims->wheel_left  ? WLX_WASM_CLAIM_WHEEL_LEFT  : 0u)
        | (claims->wheel_right ? WLX_WASM_CLAIM_WHEEL_RIGHT : 0u));
}

// ============================================================================
// Fonts
//
// Registering font files with the host and polling for their arrival.
// ============================================================================

//
// wlx_wasm_font_load registers a font file with the host and returns its
// handle at once, for the theme's font or an option's .font. The host
// fetches the file (a URL relative to the page), builds the face from its
// bytes and works out how its widths add up. Text in a face that has not
// loaded yet, or whose load failed, draws in the default face, the
// browser's sans-serif; a failure is reported once on the console.
//
// The host holds the first frame until the faces requested inside
// wlx_wasm_init have loaded or failed, for at most three seconds. A face
// that arrives later swaps in at the next frame, which the host wakes for:
// the first load installs a poll that wlx_process_wasm_input runs each
// frame, and when the host's font count moved it bumps the context's text
// environment, so retained text geometry and the measurement cache are
// measured again once. A module that never loads a font imports none of the
// font imports.

// The host's font count as of the last poll, and the poll itself: set by
// the first load, so it is reachable only from wlx_wasm_font_load.
static uint32_t g_wlx_wasm_font_generation = 0;
static void (*g_wlx_wasm_font_poll)(WLX_Context *ctx) = NULL;

static inline void wlx_wasm_font_poll(WLX_Context *ctx) {
    uint32_t generation = wlx_wasm_import_font_generation();
    if (generation != g_wlx_wasm_font_generation) {
        g_wlx_wasm_font_generation = generation;
        ctx->text_env_generation++;
    }
}

// Register the font file at `path` and return its handle; WLX_FONT_DEFAULT
// for a NULL or empty path.
static inline WLX_Font wlx_wasm_font_load(const char *path) {
    if (path == NULL || path[0] == '\0') return WLX_FONT_DEFAULT;
    uint32_t handle = wlx_wasm_import_font_load(path, (uint32_t)strlen(path));
    if (handle == 0) return WLX_FONT_DEFAULT;
    g_wlx_wasm_font_poll = wlx_wasm_font_poll;
    return (WLX_Font)handle;
}

// Remove a face. Text still drawn with its handle draws in the default
// face. WLX_FONT_DEFAULT is ignored.
static inline void wlx_wasm_font_unload(WLX_Font font) {
    if (font == WLX_FONT_DEFAULT) return;
    wlx_wasm_import_font_unload((uint32_t)font);
}

// ============================================================================
// Input and the host's frame
//
// The input state the host writes (its layout pinned by static asserts), the
// key presses and text it hands over, the frame's input, the shortcuts kept
// from the browser, and frame scheduling.
// ============================================================================

//
// The JS host writes input state directly into wasm memory each frame before
// calling wlx_wasm_frame(). The application defines wlx_wasm_input_state,
// and the build exports it (-Wl,--export=wlx_wasm_input_state): the host
// reads its address from that export once, at init.

extern WLX_Input_State wlx_wasm_input_state;

// The JS host (web/wollix_wasm.js INPUT_OFFSETS) writes input fields at these
// fixed byte offsets. Lock them here so any change to WLX_Input_State or
// WLX_KEY_COUNT fails the build until the JS table is updated to match.
_Static_assert(offsetof(WLX_Input_State, mouse_x)              == 0,   "WASM INPUT_OFFSETS.mouse_x out of sync");
_Static_assert(offsetof(WLX_Input_State, mouse_y)              == 4,   "WASM INPUT_OFFSETS.mouse_y out of sync");
_Static_assert(offsetof(WLX_Input_State, mouse_down)           == 8,   "WASM INPUT_OFFSETS.mouse_down out of sync");
_Static_assert(offsetof(WLX_Input_State, mouse_clicked)        == 9,   "WASM INPUT_OFFSETS.mouse_clicked out of sync");
_Static_assert(offsetof(WLX_Input_State, mouse_right_down)     == 10,  "WASM INPUT_OFFSETS.mouse_right_down out of sync");
_Static_assert(offsetof(WLX_Input_State, mouse_right_clicked)  == 11,  "WASM INPUT_OFFSETS.mouse_right_clicked out of sync");
_Static_assert(offsetof(WLX_Input_State, mouse_middle_down)    == 12,  "WASM INPUT_OFFSETS.mouse_middle_down out of sync");
_Static_assert(offsetof(WLX_Input_State, mouse_middle_clicked) == 13,  "WASM INPUT_OFFSETS.mouse_middle_clicked out of sync");
_Static_assert(offsetof(WLX_Input_State, command_is_super)     == 14,  "WASM INPUT_OFFSETS.command_is_super out of sync");
_Static_assert(offsetof(WLX_Input_State, keyboard_away)        == 15,  "WASM INPUT_OFFSETS.keyboard_away out of sync");
_Static_assert(offsetof(WLX_Input_State, wheel_delta)          == 16,  "WASM INPUT_OFFSETS.wheel_delta out of sync");
_Static_assert(offsetof(WLX_Input_State, wheel_delta_x)        == 20,  "WASM INPUT_OFFSETS.wheel_delta_x out of sync");
_Static_assert(offsetof(WLX_Input_State, keys_down)            == 24,  "WASM INPUT_OFFSETS.keys_down out of sync");
_Static_assert(offsetof(WLX_Input_State, keys_pressed)         == 88,  "WASM INPUT_OFFSETS.keys_pressed out of sync");
_Static_assert(offsetof(WLX_Input_State, keys_repeated)        == 152, "WASM INPUT_OFFSETS.keys_repeated out of sync");
_Static_assert(offsetof(WLX_Input_State, modifiers)            == 216, "WASM INPUT_OFFSETS.modifiers out of sync");
_Static_assert(offsetof(WLX_Input_State, text_input)           == 220, "WASM INPUT_OFFSETS.text_input out of sync");
_Static_assert(offsetof(WLX_Input_State, preedit)              == 348, "WASM INPUT_OFFSETS.preedit out of sync");
_Static_assert(offsetof(WLX_Input_State, preedit_cursor) == 476, "WASM INPUT_OFFSETS.preedit_cursor out of sync");
_Static_assert(offsetof(WLX_Input_State, preedit_sel_len) == 480, "WASM INPUT_OFFSETS.preedit_sel_len out of sync");
_Static_assert(WLX_INPUT_TEXT_BYTES == 128 && WLX_INPUT_PREEDIT_BYTES == 128, "WASM INPUT_TEXT_BYTES / INPUT_PREEDIT_BYTES out of sync");
_Static_assert(sizeof(WLX_Input_State)                  == 484, "WASM WLX_Input_State size out of sync");
// The host mirrors WLX_Key_Code (WLX_KEY, every value spelled out) and
// WLX_Key_Mod (WLX_MOD) by value: a renumbering moves one of these anchors.
_Static_assert(WLX_KEY_ESCAPE == 1 && WLX_KEY_A == 10 && WLX_KEY_0 == 36
    && WLX_KEY_DELETE == 46 && WLX_KEY_F1 == 51 && WLX_KEY_INSERT == 63 && WLX_KEY_COUNT == 64
    && WLX_MOD_SHIFT == 1 && WLX_MOD_CTRL == 2 && WLX_MOD_ALT == 4 && WLX_MOD_SUPER == 8,
    "WASM WLX_KEY / WLX_MOD tables out of sync");

// Key presses and text, from the host to the core's key queue. The host hands
// over each press, with its own event's modifiers, and each piece of text as
// the browser delivers them, in that order; each frame takes its batch
// (wlx_process_wasm_input). The host writes a piece of text, UTF-8, into the
// buffer wlx_wasm_key_text_buffer() points at, then calls wlx_wasm_key_text.
// Exported for the host by the module itself (no application build flag);
// off wasm they are plain functions, for the tests.
#ifdef __wasm__
#define WLX_WASM_EXPORT(name) __attribute__((export_name(name)))
#else
#define WLX_WASM_EXPORT(name) static inline
#endif

static WLX_Key_Queue g_wlx_wasm_keys;
static char g_wlx_wasm_key_text[WLX_INPUT_TEXT_BYTES];

WLX_WASM_EXPORT("wlx_wasm_key_press")
void wlx_wasm_key_press(uint32_t key, uint32_t mods) {
    if (key == 0 || key >= (uint32_t)WLX_KEY_COUNT) return;
    wlx_key_queue_press(&g_wlx_wasm_keys, (WLX_Key_Code)key, mods);
}

WLX_WASM_EXPORT("wlx_wasm_key_text_buffer")
char *wlx_wasm_key_text_buffer(void) {
    return g_wlx_wasm_key_text;
}

WLX_WASM_EXPORT("wlx_wasm_key_text")
void wlx_wasm_key_text(uint32_t len) {
    if (len > sizeof(g_wlx_wasm_key_text)) len = sizeof(g_wlx_wasm_key_text);
    wlx_key_queue_text(&g_wlx_wasm_keys, g_wlx_wasm_key_text, len);
}

// Whether presses or text wait for frames of their own: the host runs them
// before it shows the tick, and before a decision that reads a frame's
// result inside a key event.
WLX_WASM_EXPORT("wlx_wasm_keys_waiting")
uint32_t wlx_wasm_keys_waiting(void) {
    return wlx_key_queue_waiting(&g_wlx_wasm_keys) ? 1u : 0u;
}

// Copies the host's input block into the context and takes the frame's batch
// of presses and text from the key queue; a frame that takes no press reads
// the modifiers the block holds. It also polls the host's font count once a
// font was loaded (a face that arrived bumps the text environment), and drops
// the measurement cache when the text environment changed since the last
// frame (a font, a style transform, a content-scale change).
static inline void wlx_process_wasm_input(WLX_Context *ctx) {
    ctx->input = wlx_wasm_input_state;
    wlx_key_queue_take(&g_wlx_wasm_keys, &ctx->input, ctx->input.modifiers);
    if (g_wlx_wasm_font_poll != NULL) g_wlx_wasm_font_poll(ctx);
#if WLX_WASM_TEXT_CACHE_CAP > 0
    if (wlx_cache_env_changed(&g_wlx_wasm_text_cache, ctx->text_env_generation)) {
        wlx_wasm_text_cache_clear();
    }
#endif
}

// Keep the shortcuts of one key from the browser, which would act on them too:
// on Ctrl+F its find bar opens and takes what is typed next. Name each key the
// application uses, once, in wlx_wasm_init:
//
//     wlx_wasm_keep_shortcut(WLX_KEY_F);     // Ctrl+F, Cmd+F on a Mac
//     wlx_wasm_keep_shortcut(WLX_KEY_F3);    // F3
//
// A letter, a digit or Space is kept with the command key (the one
// wlx_mod_command_down reads), any other key alone and with the command key.
// Shift makes no difference. Alt alone and Ctrl+Alt are never kept by an entry:
// they type characters. The application reads every key as before, and typing is
// not affected.
//
// False, with a line on the browser's console, for a key that cannot be kept:
// C, X and V, whose shortcuts are the browser's way to the system clipboard, and
// a value that is no key. An entry stays until the page is closed; naming a key
// again changes nothing. A tab never passes on Ctrl+N, Ctrl+T and Ctrl+W.
static inline bool wlx_wasm_keep_shortcut(WLX_Key_Code key) {
    return wlx_wasm_import_keep_shortcut((uint32_t)key) != 0;
}

// Tell the host when the next frame is needed. Call it once per frame,
// after wlx_end, inside the exported frame function:
//
//     wlx_end(ctx);
//     wlx_wasm_schedule_frame(ctx);
//
// It passes wlx_frame_delay to the host, which then runs the next frame at
// once, after the delay, or only when input arrives; the host wakes for
// pointer, wheel, keyboard, composition and clipboard events, a resized
// canvas, a changed pixel ratio and a page shown again. Nothing waits here:
// on the web the host owns the loop, so this returns immediately.
//
// Calling it is the whole opt-in: a module that never calls it gets a frame
// on every animation tick, as before. An application whose picture changes
// for a reason Wollix cannot see (its own animation, data arriving from
// elsewhere) asks with wlx_request_frame or wlx_request_frame_after before
// this call. Data that arrives between frames, in another export, is the
// same: request, then call this there; outside the frame export the host
// acts on the value at once, so a resting loop wakes. In a WLX_FRAME_CHECK
// build it always asks for the next frame.
static inline void wlx_wasm_schedule_frame(WLX_Context *ctx) {
#ifdef WLX_FRAME_CHECK
    WLX_UNUSED(ctx);
    wlx_wasm_import_schedule_frame(0.0f);
#else
    wlx_wasm_import_schedule_frame(wlx_frame_delay(ctx));
#endif
}

// ============================================================================
// Backend table and context
//
// The WLX_Backend table this adapter fills and wlx_context_init_wasm.
// ============================================================================

static inline WLX_Backend wlx_backend_wasm(void) {
    return (WLX_Backend){
        .contract_version  = WLX_BACKEND_CONTRACT_VERSION,
        .user              = NULL,
        .draw_rect         = wlx_wasm_draw_rect,
        .draw_rect_lines   = wlx_wasm_draw_rect_lines,
        .draw_rect_rounded       = wlx_wasm_draw_rect_rounded,
        .draw_rect_rounded_lines = wlx_wasm_draw_rect_rounded_lines,
        .draw_circle             = wlx_wasm_draw_circle,
        .draw_ring               = wlx_wasm_draw_ring,
        .draw_line               = wlx_wasm_draw_line,
        .draw_text         = wlx_wasm_draw_text_slice,
        .measure_text      = wlx_wasm_measure_text_slice,
        .draw_texture      = wlx_wasm_draw_texture,
        .begin_scissor     = wlx_wasm_begin_scissor,
        .end_scissor       = wlx_wasm_end_scissor,
        .get_frame_time    = wlx_wasm_get_frame_time,
        .measure_text_advances = wlx_wasm_measure_text_advances,
        .clipboard_get     = wlx_wasm_clipboard_get,
        .clipboard_set     = wlx_wasm_clipboard_set,
        .set_cursor        = wlx_wasm_set_cursor,
        .get_content_scale = wlx_wasm_get_content_scale,
        .set_text_input_area = wlx_wasm_set_text_input_area,
        .set_input_claims  = wlx_wasm_set_input_claims,
    };
}

static inline void wlx_context_init_wasm(WLX_Context *ctx) {
    // Every build: on wasm32 a NULL context writes over static data
    // instead of faulting (wlx_begin carries the same check).
    WLX_HARD_ASSERT(ctx != NULL, "wlx_context_init_wasm requires a non-NULL context");
    ctx->backend = wlx_backend_wasm();
    // The page outlives the binding: a context bound here and the host both
    // go back to no text-input anchor and no claims, so they agree and the
    // next change is pushed. A host left with the anchor or the claims of a
    // context bound before would keep its text proxy engaged, or keys from
    // the page, while the new context has no field and claims nothing.
    wlx_backend_bound(ctx);
    wlx_wasm_import_set_text_input_area(0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0);
    wlx_wasm_import_set_input_claims(0u);
    // Presses and text handed over for a context bound before are not this
    // one's.
    wlx_key_queue_clear(&g_wlx_wasm_keys);
    wlx_wasm_text_cache_clear();
#if WLX_WASM_TEXT_CACHE_CAP > 0
    (void)wlx_cache_env_changed(&g_wlx_wasm_text_cache, ctx->text_env_generation);
#endif
#ifdef WLX_PERF
    wlx_perf_wasm_install_timer(ctx);
#endif
}

#undef WLX_WASM_PERF_INC
#undef WLX_WASM_SCOPE_BEGIN
#undef WLX_WASM_SCOPE_END

#endif // WOLLIX_WASM_H_
