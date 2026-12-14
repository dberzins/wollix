/*
 * wollix.h - Woven UI for C.
 *
 * Version: 0.11.0  (WOLLIX_VERSION / WLX_VERSION)
 *
 * Copyright (c) 2026 Dainis Berzins
 * Licensed under the MIT License. See LICENSE file for full text.
 *
 * Repository:  https://github.com/dberzins/wollix
 *
 * ---------------------------------------------------------------------------
 * WHAT IS THIS?
 * ---------------------------------------------------------------------------
 * Wollix is a header-only, immediate-mode UI toolkit for C11 that includes
 * a text editor, with backends for Raylib, SDL3 and the web. It lets you
 * compose rows, columns, grids, and nested panels that interlock widgets
 * into place. The core has zero external dependencies; rendering is
 * delegated to thin backend adapters:
 *
 *   - wollix_raylib.h   (Raylib backend)
 *   - wollix_sdl3.h     (SDL3 backend)
 *   - wollix_wasm.h     (Bare WASM32 backend)
 *
 * Built-in widgets and compound helpers include labels, buttons, checkboxes
 * (including textured checkboxes), input boxes and textareas, sliders,
 * progress bars, toggles, radio buttons, images, separators, scroll panels,
 * panels, split layouts, the list clipper, and the popup family on overlay
 * layers (dropdown, tooltip, menu / submenu / menu button, wlx_overlay).
 * Input covers three mouse buttons, float wheel axes, F-keys, keyboard
 * focus traversal with a focus ring, and an optional cursor-shape callback.
 *
 * The text editor (wlx_editor) is a companion header, wollix_editor.h,
 * included after wollix.h in every translation unit that uses it.
 *
 * ---------------------------------------------------------------------------
 * USAGE
 * ---------------------------------------------------------------------------
 * This is a single-header library. In exactly ONE translation unit, define
 * the implementation macro before including the header:
 *
 *   #define WOLLIX_IMPLEMENTATION
 *   #include "wollix.h"
 *
 * All other files that need the API can simply #include "wollix.h".
 *
 * A matching backend header must be included AFTER wollix.h:
 *
 *   #include <raylib.h>             // must come first so RAYLIB_H is defined
 *   #define WOLLIX_IMPLEMENTATION
 *   #include "wollix.h"
 *   #include "wollix_raylib.h"
 *
 * Quick start:
 *
 *   WLX_Context ctx = {0};
 *   wlx_context_init_raylib(&ctx);  // or wlx_context_init_sdl3(...)
 *                                  // or wlx_context_init_wasm(...)
 *
 *   wlx_begin(&ctx, root_rect, wlx_process_raylib_input);
 *     wlx_layout_begin(&ctx, 2, WLX_VERT, .padding = 8);
 *       wlx_label(&ctx, "Hello!", .font_size = 24);
 *       if (wlx_button(&ctx, "OK")) { ... }
 *     wlx_layout_end(&ctx);
 *   wlx_end(&ctx);
 *
 * ---------------------------------------------------------------------------
 * COMPILER FLAGS
 * ---------------------------------------------------------------------------
 * The options-struct call style (library defaults first, then your
 * designated-initializer overrides) intentionally repeats initializers,
 * which compilers can warn about. Build with the matching suppression:
 *
 *   clang:  -Wno-initializer-overrides   (clang warns even without -Wextra)
 *   gcc:    -Wno-override-init -Wno-override-init-side-effects
 *           (the first is needed with -Wextra; the second is on by default
 *           and fires when a default that is itself a literal, a split
 *           size, is overridden)
 *   MSVC:   /std:c11 /Zc:preprocessor   (no override warning; the
 *           conforming preprocessor is required)
 * The CMake target wollix::wollix carries all of these.
 *
 * The header also relies on one widely supported C11 extension: empty
 * __VA_ARGS__ in the option macros (standard C23). GCC, Clang (including
 * Apple clang) and MSVC (Visual Studio 2019 16.8 or later) are the
 * supported compilers; CI tests all three.
 *
 * ---------------------------------------------------------------------------
 * IMPORTANT COMPILE-TIME MACROS (define BEFORE including wollix.h)
 * ---------------------------------------------------------------------------
 *
 * WOLLIX_IMPLEMENTATION
 *     Required in exactly one .c file to emit the function bodies. The
 *     bodies expand once in that file: including the header there again
 *     adds nothing.
 *
 * WLXDEF
 *     Linkage qualifier prepended to every public function. Defaults to
 *     nothing (normal external linkage). Define as `static` before including
 *     to make all functions file-local for single translation-unit builds:
 *       #define WLXDEF static
 *
 * WLX_SLOT_SINGLE_PASS_CLAMP
 *     Opt out of iterative freeze-and-redistribute and use the simpler O(n)
 *     single-pass clamp for slot min/max constraints. When defined, surplus
 *     or deficit from a clamped slot is NOT handed back to its siblings, so
 *     a clamped slot may leave a small gap or overflow when min/max fires.
 *     Default (undefined): redistribute, so offsets stay consistent.
 *
 * ---------------------------------------------------------------------------
 * LIMITS, DEFAULTS, AND HOOK MACROS
 * ---------------------------------------------------------------------------
 *
 * WLX_CONTENT_SLOTS_MAX, WLX_SCISSOR_STACK_MAX and WLX_ERROR_SITES_MAX size
 * arrays inside public structs: every translation unit that includes
 * wollix.h must see the same value.
 *
 * WLX_MAX_SLOT_COUNT  (default 100000)
 *     Upper-bound sanity check for slot/row/column counts.
 *
 * WLX_CONTENT_SLOTS_MAX  (default 32)
 *     Maximum number of WLX_SIZE_CONTENT slots tracked per layout frame:
 *     the slot count of a linear layout with a CONTENT slot, the row count
 *     of a grid with a CONTENT row, the column count of a grid with a
 *     CONTENT column.
 *
 * WLX_OFFSET_STACK_LIMIT  (default 64)
 *     Stack scratch limit for min/max redistribution; larger layouts take
 *     the frame scratch arena (the heap only without a context).
 *
 * WLX_DA_INIT_CAP  (default 256)
 *     Initial capacity for internal dynamic arrays.
 *
 * WLX_OVERLAY_MAX_LAYERS  (default 8)
 *     Maximum overlay nesting depth (command replay passes). Content past
 *     the cap draws on the top layer.
 *
 * WLX_MENU_STACK_MAX  (default 4)
 *     Maximum depth of open wlx_menu_begin / wlx_submenu_begin pairs.
 *
 * WLX_DROPDOWN_MAX_LIST_HEIGHT  (default 240.0f)
 *     Default cap for a dropdown's open list height; taller lists scroll.
 *
 * WLX_FOCUS_RING_THICKNESS  (default 0.4f)  /  WLX_FOCUS_RING_GAP  (default 1.0f)
 *     Keyboard focus ring outline thickness and gap outside the widget rect.
 *
 * WLX_SCISSOR_STACK_MAX  (default 64)
 *     Maximum depth of explicit scissor scopes.
 *
 * WLX_INPUTBOX_MASK_MAX  (default 256)
 *     Maximum rendered mask glyphs for password inputboxes; longer text
 *     keeps editing correctly but the visible mask stops growing.
 *
 * WLX_TEXT_RANGE_STACK_CAP  (default 1024)
 *     Stack buffer for temporary NUL-terminated span copies on fallback
 *     paths; longer spans are heap-allocated.
 *
 * WLX_TEXT_RUN_MAX_UNITS  (default 512)
 *     Maximum text units (grapheme clusters; a malformed byte is its own
 *     unit) processed in a single text-layout run.
 *
 * WLX_TEXT_RUN_MAX_LINES  (default 128)
 *     Maximum visual lines produced by a single text-layout run.
 *
 * WLX_TEXT_LINE_MAX_UNITS  (default 1024)
 *     Per-record text-unit budget for truncate-and-continue line builds.
 *     A safety cap on the units any single window record measures, not a
 *     horizontal reach limit: the editor's no-wrap geometry re-enters a
 *     line longer than the budget at a measure origin near the view, so
 *     caret, view, and edits reach every byte of every line. Wrapped
 *     lines have WLX_EDITOR_WRAP_PIECE_BYTES instead.
 *
 * WLX_INPUTBOX_MULTILINE_MAX_UNITS  (default 4096)
 * WLX_INPUTBOX_MULTILINE_MAX_LINES  (default 512)
 *     Text-run budget for multiline inputbox geometry (caret, hit-test,
 *     selection, scroll, draw). Content beyond the budget stays in the
 *     buffer but drops out of geometry.
 *
 * WLX_EDITOR_ORIGIN_BACKSCAN  (default 64)
 *     How far (bytes) a no-wrap re-entry origin scans backward to prefer
 *     the boundary just after a space over an arbitrary unit boundary.
 *
 * WLX_EDITOR_OVERSCAN_LINES  (default 2; wollix_editor.h)
 *     Line records the editor builds past the visible band, so a line
 *     partly revealed at the bottom edge is already positioned.
 *
 * WLX_EDITOR_WRAP_PIECE_BYTES  (default 3072; wollix_editor.h)
 *     A wrapped editor line longer than this is laid out in pieces of about
 *     this length, cut after a space where there is one, so a frame costs
 *     the same however long the line is. The last row of a piece can end
 *     early. Larger than 128.
 *
 * WLX_TEXT_UNDO_ENTRIES  (default 512)  /  WLX_TEXT_UNDO_BYTES  (default 262144)
 *     Undo journal bounds per text widget (inputbox, textarea, editor) and
 *     per direction: retained undo entries and bytes of removed text. Whole
 *     oldest undo steps are evicted first; a single step larger than either
 *     cap is admitted and evicts everything older. Password fields keep no
 *     journal. WLX_TEXT_UNDO_ENTRIES 0 compiles the journal out.
 *
 * WLX_TEXT_ADVANCES_CHUNK  (default 256)
 *     Maximum text units filled per WLX_Backend.measure_text_advances
 *     call. Consecutive chunks splice by adding the running base advance.
 *
 * WLX_CONTENT_SCALE_MIN  (default 0.25f)  /  WLX_CONTENT_SCALE_MAX  (default 8.0f)
 *     Accepted WLX_Backend.get_content_scale range (device pixels per
 *     unit); outside it wlx_begin makes a contract report and the frame
 *     runs at 1.0.
 *
 * WLX_ERROR_PRINT(msg)  (default: fputs to stderr plus a newline)
 *     Sink for every diagnostic line (unhandled contract errors, hard
 *     asserts, WLX_UNREACHABLE); define it where stderr is unusable.
 *
 * WLX_ERROR_SITES_MAX  (default 32)
 *     Distinct contract-error sites the default handler prints before it
 *     goes quiet; installed handlers and wlx_error_count are not throttled.
 *
 * WLX_STATE_EVICT_THRESHOLD  (default 4096)
 *     Persistent-state entries above which wlx_begin sweeps stale state;
 *     0 disables the automatic sweep (wlx_state_prune still works).
 *
 * WLX_STATE_MIN_AGE  (default 300)
 *     Sweep age in frames: state requested at least once every N frames
 *     survives. Must be at least 1.
 *
 * WLX_STATE_RECYCLE  (default 1; 0 under an address sanitizer)
 *     1 keeps reclaimed state blocks on a free list and reuses them zeroed;
 *     0 frees them, so a sanitizer reports a use after reclamation.
 *
 * wlx_alloc(size)  /  wlx_calloc(count, size)  /  wlx_realloc(ptr, size)  /  wlx_free(ptr)
 *     Internal allocation macros used by the implementation. They currently
 *     forward to malloc/calloc/realloc/free.
 *
 * WLX_TEXT_SPAN_ASSERT(cond)  (default: assert under WLX_DEBUG, else no-op)
 *     Checks an answer of a span callback (the editor's .span_color and
 *     .span_back_color) that does not advance or points past the document;
 *     the answer is clamped either way. Read by wollix_editor.h.
 *
 * ---------------------------------------------------------------------------
 * DEBUG MACROS
 * ---------------------------------------------------------------------------
 *
 * WLX_DEBUG
 *     When defined, enables debug instrumentation: call-site duplicate
 *     detection, FLEX/FILL unbounded-height warnings, CONTENT-slot
 *     oscillation detection, split widget pairing reports, and widget
 *     clipping warnings. All debug state is isolated in a separate context
 *     (WLX_Debug_Context) - production structs are not affected.
 *     Warnings print once per site through WLX_ERROR_PRINT, or go to the
 *     receiver wlx_set_debug_warn_handler installs. Warnings are heuristics
 *     and debug-only; contract errors are a separate channel that exists in
 *     every build (wlx_set_error_handler).
 *
 * WLX_PERF
 *     When defined, the core counts each frame's commands, text traffic,
 *     arena use and allocations, and times the frame's phases through a
 *     timer the application installs (wlx_perf_set_timer); the adapters
 *     add their own counters. Read with wlx_perf_get_last_frame. It adds
 *     members to WLX_Context, so like WLX_DEBUG it is defined the same way
 *     in every translation unit of a program.
 *
 * WLX_FRAME_CHECK
 *     When defined, checks the frame requests behind wlx_frame_delay. A
 *     loop that waits on that value only produces a frame when input
 *     arrives or a request comes due, so anything that changes what is
 *     drawn at another time is never shown. With this defined the core
 *     keeps what each frame drew and reports, through WLX_ERROR_PRINT and
 *     once per place, a frame that drew something new although no input
 *     arrived and no request was due; the report names the first draw call
 *     that differs. The usual cause is a timer or an animation that does
 *     not call wlx_request_frame or wlx_request_frame_after on every frame
 *     it is pending. Run the application with frames produced
 *     continuously while checking: the adapters' frame-wait helpers return
 *     at once in such a build. Independent of WLX_DEBUG and WLX_PERF; the
 *     records are allocated only in such a build. Like those two, it is
 *     defined the same way in every translation unit of a program.
 *
 * ---------------------------------------------------------------------------
 * ASSERTION POLICY
 * ---------------------------------------------------------------------------
 * Three tiers.
 *
 * WLX_CONTRACT / WLX_CONTRACT_AT diagnose caller-contract violations (more
 *     children than slots, a grid cell outside the grid, an end without a
 *     begin or of the wrong kind, a widget with no layout open, a count of
 *     zero, a required NULL)
 *     in every build: the violation is reported through the context's error
 *     handler (wlx_set_error_handler; the default prints once per site via
 *     WLX_ERROR_PRINT and aborts only outside NDEBUG) and the call then
 *     degrades the way its documentation states. Any new caller-facing check
 *     uses WLX_CONTRACT.
 * Plain assert() is for library invariants only (state the library itself
 *     established) and compiles out under NDEBUG.
 * WLX_HARD_ASSERT stays active in release builds and is reserved for guards
 *     whose failure would corrupt memory and that have no sound degraded
 *     result: out-of-bounds writes, failed allocation results, persistent-
 *     state size collisions. Any new guard whose failure mode is writing
 *     memory must use WLX_HARD_ASSERT, never plain assert(). Its text goes
 *     through WLX_ERROR_PRINT before abort().
 *
 * ---------------------------------------------------------------------------
 * BACKEND AUTO-DETECTION
 * ---------------------------------------------------------------------------
 * If <raylib.h> is included before wollix.h (i.e. RAYLIB_H is defined),
 * WLX_Color maps to Raylib's Color and WLX_Texture maps to Texture2D.
 * Otherwise, standalone struct types are provided so the core compiles
 * without any graphics library.
 *
 * ---------------------------------------------------------------------------
 * CONTENTS
 * ---------------------------------------------------------------------------
 * Every section opens with a banner naming it and what it holds; search for
 * the title. The public part, read by every translation unit:
 *
 *   Configuration                     limits an application may override
 *   Types: colors, geometry and the backend interface
 *   Types: slot sizes, alignment and input
 *   Types: ids, allocators, theme, interaction and errors
 *   Frame lifecycle and context settings
 *   Input queries
 *   Identity, state and interaction
 *   Geometry queries
 *   Text and effects from application code
 *   Option field groups               shared by the option structs
 *   Layout
 *   Widgets                           in the order the implementation holds
 *   Popups
 *   Compound widgets
 *   Option defaults as values
 *   Internal: types WLX_Context embeds (may change in any release)
 *   Performance counters (WLX_PERF)
 *   Context queries
 *
 * The implementation follows under WOLLIX_IMPLEMENTATION, expanded in one
 * translation unit. Its core sections run callee before caller:
 *
 *   Utility
 *   Identity and hashing
 *   Layout record views
 *   Contract errors
 *   Frame arenas
 *   Persistent state
 *   Geometry
 *   Clip queries
 *   Command recording
 *   Backend wrappers
 *   Scissor scopes
 *   Box drawing
 *   Slot solver
 *   Layout fetch and child report
 *   Input and clipboard
 *   Interaction and focus
 *   Content padding
 *   Layout containers
 *   Widget prologue
 *   Frame lifecycle
 *   Adapter toolkit
 *
 * Then Text, the text pipeline, in nine sub-sections:
 *
 *   T1 UTF-8
 *   T2 Units and line grammar
 *   T3 Records and build types
 *   T4 Measurement
 *   T5 Retained geometry
 *   T6 Build kernel
 *   T7 Record consumers
 *   T8 Emission
 *   T9 Text editing
 *
 * Then Widgets, in eight sub-sections:
 *
 *   W1 Resolve and chrome helpers
 *   W2 Image content
 *   W3 Leaf widgets
 *   W4 Text-field shared code
 *   W5 Inputbox
 *   W6 Scroll panels
 *   W7 Popups
 *   W8 Compound widgets
 *
 * Then the WLX_PERF, WLX_DEBUG and WLX_FRAME_CHECK implementations and the
 * option defaults as values.
 */

#ifndef WOLLIX_H_
#define WOLLIX_H_

#define WOLLIX_VERSION "0.11.0"
#define WLX_VERSION WOLLIX_VERSION

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#include <limits.h>

// The public half is a C surface with C linkage. A C++ translation unit
// includes it as-is and links against the implementation compiled as C11
// in one C translation unit; see "Calling from C++" in docs/API_REFERENCE.md
// and wlx_<x>_opt_defaults().
#ifdef __cplusplus
extern "C" {
#endif

// Linkage qualifier prepended to every public function declaration and definition.
//
// By default, WLXDEF expands to nothing (normal external linkage).
// To make all functions file-local (single translation-unit builds):
//   #define WLXDEF static
#ifndef WLXDEF
#define WLXDEF
#endif

// Core helpers whose only callers live in an extension header (e.g.
// wollix_editor.h) compile unused in translation units that include the
// core alone; the attribute keeps those TUs warning-clean without
// weakening -Wunused-function for genuinely dead code.
#if defined(__GNUC__) || defined(__clang__)
#define WLX_EXTENSION_USED __attribute__((unused))
#else
#define WLX_EXTENSION_USED
#endif

// ============================================================================
// Configuration
//
// The limits and defaults an application may define before including the
// header; each is #ifndef-guarded.
// ============================================================================

// Sane upper bound for slot / row / column counts.
// Catches accidental negative -> size_t wraparound (e.g. passing -1).
// Overridable before include.
#ifndef WLX_MAX_SLOT_COUNT
#define WLX_MAX_SLOT_COUNT 100000
#endif

// Maximum number of slots that can use WLX_SIZE_CONTENT in a single layout.
// Stores per-slot measured main-axis extents from the previous frame (128
// bytes at the default). Overridable before include.
#ifndef WLX_CONTENT_SLOTS_MAX
#define WLX_CONTENT_SLOTS_MAX 32
#endif

// Stack-allocated working array limit for min/max redistribution in wlx_compute_offsets.
// Counts above this take the frame scratch arena (the heap only when there is
// no context). Overridable before include.
#ifndef WLX_OFFSET_STACK_LIMIT
#define WLX_OFFSET_STACK_LIMIT 64
#endif

// Maximum depth of explicit scissor scopes (the context's scissor stack).
// Overridable before include.
#ifndef WLX_SCISSOR_STACK_MAX
#define WLX_SCISSOR_STACK_MAX 64
#endif

// Keyboard focus ring: an accent outline drawn at frame end around the
// Tab-focused widget, this thick and this far outside its rect (pixels).
// Overridable before include.
#ifndef WLX_FOCUS_RING_THICKNESS
#define WLX_FOCUS_RING_THICKNESS 0.4f
#endif
#ifndef WLX_FOCUS_RING_GAP
#define WLX_FOCUS_RING_GAP 1.0f
#endif

// Maximum overlay nesting depth (command replay passes). Content past the
// cap draws on the top layer. Overridable before include.
#ifndef WLX_OVERLAY_MAX_LAYERS
#define WLX_OVERLAY_MAX_LAYERS 8
#endif

// Stack buffer capacity for temporary null-terminated span copies in fallback
// paths. Spans larger than this are heap-allocated. Overridable before include.
#ifndef WLX_TEXT_RANGE_STACK_CAP
#define WLX_TEXT_RANGE_STACK_CAP 1024
#endif

// Where diagnostic text goes: one NUL-terminated line per call, no trailing
// newline in the argument. Contract errors with no handler installed, hard
// asserts and WLX_UNREACHABLE all print through it. Overridable before
// include; targets without a usable stderr (the bare-WASM shim maps it to
// puts, which the host logs to the console) define their own.
#ifndef WLX_ERROR_PRINT
#define WLX_ERROR_PRINT(msg) do { fputs((msg), stderr); fputc('\n', stderr); } while (0)
#endif

#ifndef WLX_ERROR_SITES_MAX
#define WLX_ERROR_SITES_MAX 32
#endif

// Accepted range for WLX_Backend.get_content_scale (device pixels per unit).
// A value outside it reports WLX_ERR_BACKEND_ANSWER in wlx_begin and the frame
// runs at 1.0. Overridable before include.
#ifndef WLX_CONTENT_SCALE_MIN
#define WLX_CONTENT_SCALE_MIN 0.25f
#endif
#ifndef WLX_CONTENT_SCALE_MAX
#define WLX_CONTENT_SCALE_MAX 8.0f
#endif

// Initial capacity for growable internal buffers (see wlx_sub_arena_reserve).
// Overridable before include.
#ifndef WLX_DA_INIT_CAP
#define WLX_DA_INIT_CAP 256
#endif

// Persistent state reclamation. An entry a widget has not requested for
// WLX_STATE_MIN_AGE complete frames (at least 1) is reclaimed at wlx_begin
// once the map holds more than WLX_STATE_EVICT_THRESHOLD entries (0
// disables the automatic sweep; wlx_state_prune still works), never below
// that, and never an entry requested in the current frame. Reclaimed data blocks are kept on a free
// list by requested size and reused zeroed, so churn at a stable live count
// allocates nothing and bare-WASM builds, whose free is a no-op, reclaim
// too. WLX_STATE_RECYCLE 0 frees them instead; it defaults to 0 under an
// address sanitizer so a use after reclamation is reported, not hidden.
#ifndef WLX_STATE_EVICT_THRESHOLD
#define WLX_STATE_EVICT_THRESHOLD 4096
#endif
#ifndef WLX_STATE_MIN_AGE
#define WLX_STATE_MIN_AGE 300
#endif
#if WLX_STATE_MIN_AGE < 1
#error "WLX_STATE_MIN_AGE must be at least 1: it counts complete frames of absence"
#endif
#ifndef WLX_STATE_RECYCLE
#if defined(__SANITIZE_ADDRESS__)
#define WLX_STATE_RECYCLE 0
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define WLX_STATE_RECYCLE 0
#else
#define WLX_STATE_RECYCLE 1
#endif
#else
#define WLX_STATE_RECYCLE 1
#endif
#endif

#ifndef WLX_MENU_STACK_MAX
#define WLX_MENU_STACK_MAX 4
#endif

// Default cap for the open list's height; taller lists scroll.
#ifndef WLX_DROPDOWN_MAX_LIST_HEIGHT
#define WLX_DROPDOWN_MAX_LIST_HEIGHT 240.0f
#endif

// ============================================================================
// Types: colors, geometry and the backend interface
//
// The context handle, colors and textures, rects, fonts and text style, the
// WLX_Backend callback table and the types its callbacks exchange.
// ============================================================================

// Typed views into the pool sub-arenas. Each helper re-derives the typed
// pointer from the current sub-arena `items` field, so callers must not
// cache the result across operations that may grow the underlying buffer
// (wlx_sub_arena_reserve / _alloc / _alloc_bytes).
typedef struct WLX_Context WLX_Context;

#ifdef RAYLIB_H
typedef Color WLX_Color;
typedef Texture2D WLX_Texture;

#define WLX_WHITE WHITE
#define WLX_BLACK BLACK
#define WLX_LIGHTGRAY LIGHTGRAY

#else
typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} WLX_Color;

typedef struct {
    uintptr_t handle;
    int width;
    int height;
} WLX_Texture;

#define WLX_WHITE WLX_RGBA(255, 255, 255, 255)
#define WLX_BLACK WLX_RGBA(0, 0, 0, 255)
#define WLX_LIGHTGRAY WLX_RGBA(200, 200, 200, 255)

#endif // RAYLIB_H

// Colour literal. C spells it as a compound literal; C++ (which has none)
// as a brace-initialised WLX_Color prvalue, with the casts C++11
// list-initialisation needs to accept int arguments without narrowing.
#ifdef __cplusplus
#define WLX_RGBA(r, g, b, a) (WLX_Color{ (uint8_t)(r), (uint8_t)(g), (uint8_t)(b), (uint8_t)(a) })
#else
#define WLX_RGBA(r, g, b, a) ((WLX_Color){ (r), (g), (b), (a) })
#endif

// Coordinate unit. One unit is a logical pixel: every rect, length, font
// size, thickness, radius, the root rect passed to wlx_begin and the mouse
// position are in units. The backend maps units to device pixels by its
// content scale (WLX_Backend.get_content_scale, 1.0 when absent); at 1.0 a
// unit is a device pixel. Slot boundaries snap to the device-pixel grid,
// measured from their layout's origin; origins (padding, alignment, the
// scroll offset) are not snapped.
typedef struct {
    float x;
    float y;
    float w;
    float h;
} WLX_Rect;

// Opaque font identifier.  0 = default / unset.
typedef uintptr_t WLX_Font;
#define WLX_FONT_DEFAULT ((WLX_Font)0)

// Bundled text rendering parameters - replaces loose
// (font_size, color) arguments in backend callbacks and text helpers.
typedef struct {
    WLX_Font  font;      // 0 -> backend default font
    int      font_size;  // 0 -> resolve from theme
    WLX_Color color;     // {0,0,0,0} -> resolve from theme foreground
    int      spacing;    // 0 -> natural backend spacing; nonzero = opt-in extra tracking
} WLX_Text_Style;

// The default text style. In C++ (no compound literals or C99 designated
// initialisers before C++20) it is a brace-initialised prvalue.
#ifdef __cplusplus
#define WLX_TEXT_STYLE_DEFAULT \
    (WLX_Text_Style{ WLX_FONT_DEFAULT, 0, WLX_Color{ 0, 0, 0, 0 }, 0 })
#else
#define WLX_TEXT_STYLE_DEFAULT \
    ((WLX_Text_Style){ .font = WLX_FONT_DEFAULT, .font_size = 0, .color = {0}, .spacing = 0 })
#endif

// Mouse cursor shape the core asks the backend to show. ARROW is 0 so a
// zero-initialized context matches every platform's default cursor. The
// enum is append-only; new shapes are added when a widget needs them.
typedef enum {
    WLX_CURSOR_ARROW = 0,
    WLX_CURSOR_IBEAM,
    WLX_CURSOR_COUNT
} WLX_Cursor_Shape;

// Where the platform's input method should anchor itself: the caret line
// of the editable text widget that holds focus this frame. The core
// assembles it from the focused widget's caret geometry and pushes it
// through WLX_Backend.set_text_input_area from wlx_end, only when it
// changed. active is false when no editable text widget has focus, and
// the other members are then zero. Focus moving straight from one text
// widget to another is pushed as a loss first: one inactive frame, then
// the new widget's line on the next.
typedef struct {
    bool     active;     // an editable text widget holds focus this frame
    WLX_Rect line;       // the caret's visual line, kept inside the widget's text band (units;
                         // a caret outside the band pins to the nearer edge)
    float    cursor;     // caret x offset from line.x (units)
    bool     multiline;  // textarea / editor (the platform may show a return key)
    bool     password;   // masked field (the platform may disable prediction)
} WLX_Text_Input_Area;

// Backend contract version. A table must carry WLX_BACKEND_CONTRACT_VERSION
// in `contract_version`; wlx_begin refuses any other value in every build,
// since calling a table of the wrong shape through these signatures is
// memory-unsafe. In version 3, every callback takes a trailing
// `void *user`, the table's own `user` member, so an adapter reaches
// per-instance state instead of file-scope globals, and the one text
// pair, draw_text / measure_text, takes (text, len) byte spans.
#define WLX_BACKEND_CONTRACT_VERSION 3u

typedef struct {
    uint32_t contract_version;  // WLX_BACKEND_CONTRACT_VERSION
    void    *user;              // passed as the last argument of every callback; the core never reads it

    // ---- Required: wlx_begin refuses a table that leaves any of these NULL.

    void (*draw_rect)(WLX_Rect rect, WLX_Color color, void *user);
    // The two outline callbacks stroke inside the rect: the stroke's outer
    // edge is the rect's edge. A rounded stroke keeps the corner's outer
    // radius (roundness * the shorter side / 2), its inner radius that less
    // thick, never below 0. A stroke too thick for its rect (rect.w or
    // rect.h at most 2 * thick) fills the rect. The core draws a fill under
    // an opaque border only to the border's centre line, so a fill and its
    // outline never share an edge.
    void (*draw_rect_lines)(WLX_Rect rect, float thick, WLX_Color color, void *user);
    void (*draw_rect_rounded)(WLX_Rect rect, float roundness, int segments, WLX_Color color, void *user);
    void (*draw_rect_rounded_lines)(WLX_Rect rect, float roundness, int segments, float thick, WLX_Color color, void *user);
    void (*draw_line)(float x1, float y1, float x2, float y2, float thick, WLX_Color color, void *user);
    // Text callbacks: (text, len) byte spans, never NUL-terminated at len,
    // so a backend reads exactly len bytes. text is never NULL (an empty
    // span is ("", 0)). measure_text always receives non-NULL out_w and
    // out_h.
    //
    // Every text callback receives the style after the context's style
    // transform (wlx_set_style_transform), the one place an application
    // reshapes text styles: draw, measure and advances therefore always
    // agree. An application that still overrides individual callbacks of an
    // adapter-installed table must forward `user` unchanged and must not
    // repoint `backend.user`, which every other callback of the table reads.
    void (*draw_text)(const char *text, size_t len, float x, float y, WLX_Text_Style style, void *user);
    void (*measure_text)(const char *text, size_t len, WLX_Text_Style style, float *out_w, float *out_h, void *user);
    void (*draw_texture)(WLX_Texture texture, WLX_Rect src, WLX_Rect dst, WLX_Color tint, void *user);
    // Scissor contract: begin_scissor installs rect as the current clip.
    // Core code explicitly restores parent clipping after ending nested child
    // regions, so backends must not rely on implicit push/pop clip stacks.
    void (*begin_scissor)(WLX_Rect rect, void *user);
    void (*end_scissor)(void *user);
    // Frame delta seconds. The core calls this exactly once per frame (in
    // wlx_begin) and caches the value for every wlx_frame_time read, so
    // an adapter may measure elapsed time since its own previous call.
    float (*get_frame_time)(void *user);

    // ---- Optional: NULL takes the fallback each comment names.

    void (*draw_circle)(float cx, float cy, float radius, int segments, WLX_Color color, void *user); /* optional: NULL falls back to draw_rect_rounded */
    void (*draw_ring)(float cx, float cy, float inner_r, float outer_r, int segments, WLX_Color color, void *user); /* optional: NULL falls back to draw_rect_rounded_lines */
    // Optional batched advance measurement: fill out_advances[i] with the
    // cumulative advance width in units of the prefix [0, unit_ends[i]) of
    // one text run, for every i < unit_count, and return the number of
    // leading entries filled (a partial fill is valid; the core falls back
    // to per-unit prefix measures for the rest). NULL -> the core measures
    // per-unit prefixes through measure_text.
    //
    // The run (text, len) is a single-style, single-line span with no tabs
    // when tab expansion is active (the core splits at tabs and applies
    // next-tab-stop rounding between segments itself). unit_ends is
    // strictly increasing with unit_ends[unit_count - 1] == len; the core
    // derives the unit policy (approximated grapheme clusters: combining
    // marks, ZWJ sequences, variation selectors and regional-indicator
    // pairs; malformed bytes as one-byte units), so backends never
    // re-implement it - they walk their own glyph/cluster geometry and
    // report the advance at (or snapped to the nearest cluster edge after)
    // each requested byte end. Reported
    // advances should be non-decreasing; the core clamps regardless.
    //
    // Runs are capped at WLX_TEXT_ADVANCES_CHUNK units. Consecutive chunks
    // of one line are spliced by adding the previous chunk's final advance,
    // so shaping context does not carry across a chunk boundary - the same
    // documented approximation class as a tab stop inside a line. Its
    // results are retained as caret, hit-test and fit geometry against text
    // drawn through draw_text, which is why both see the transformed
    // style.
    size_t (*measure_text_advances)(const char *text, size_t len, WLX_Text_Style style,
                                    const size_t *unit_ends, size_t unit_count,
                                    float *out_advances, void *user); /* optional */
    // Optional soft-effect callbacks: NULL -> software fallback (layered rects /
    // concentric rings). rect is the element rect (not grown); color already has
    // effective opacity applied; roundness and rounded_segs come from the element.
    void (*draw_shadow)(WLX_Rect rect, WLX_Color color, float offset_x, float offset_y,
                        float blur, int layers, float roundness, int rounded_segs, void *user); /* optional */
    void (*draw_glow)(WLX_Rect rect, WLX_Color color, float spread, int rings,
                      float roundness, int rounded_segs, void *user); /* optional */
    // Optional vertical two-stop gradient: NULL -> software fallback (stacked
    // solid bands). top/bottom already have effective opacity applied;
    // roundness = 0 means sharp rect, > 0 with rounded_segs for rounding.
    void (*draw_gradient_v)(WLX_Rect rect, WLX_Color top, WLX_Color bottom,
                            float roundness, int rounded_segs, void *user); /* optional */
    // Optional clipboard transport. clipboard_get returns the current system
    // clipboard text as a borrowed, NUL-terminated UTF-8 string owned by the
    // backend and valid only until the next clipboard call or end of frame; the
    // core copies out immediately. clipboard_set copies the (text, len) span to
    // the system clipboard and must not retain the pointer. Either NULL ->
    // clipboard operations are safe no-ops.
    const char *(*clipboard_get)(void *user); /* optional */
    void (*clipboard_set)(const char *text, size_t len, void *user); /* optional */
    // Optional cursor shape. The core resolves the shape from the widget
    // under the pointer once per frame in wlx_begin and calls this only when
    // the shape changes, so implementations stay stateless. NULL -> the
    // platform cursor is never touched.
    void (*set_cursor)(WLX_Cursor_Shape shape, void *user); /* optional */
    // Optional content scale: the device pixels per unit the backend applies
    // to this frame's commands (2.0 on a 2x display, 1.5 at a 150% setting).
    // The core calls it exactly once per frame from wlx_begin, after the
    // input handler, and uses it only to snap slot boundaries to the device
    // grid and to serve wlx_content_scale. NULL -> 1.0. The value must lie in
    // [WLX_CONTENT_SCALE_MIN, WLX_CONTENT_SCALE_MAX]; anything else reports
    // WLX_ERR_BACKEND_ANSWER and the frame runs at 1.0.
    float (*get_content_scale)(void *user); /* optional */
    // Optional composition anchor. The core pushes the focused editable
    // text widget's caret line (WLX_Text_Input_Area) once per frame from
    // wlx_end and only when it changed: start or stop the platform's text
    // input on the active edge and re-anchor its candidate window on every
    // call. The inactive edge ends any composition in flight: drop the
    // string, so the next frame's preedit is empty. An implementation keeps
    // only what its platform needs between pushes (whether text input is
    // started, the anchor to hand over again after a window move) and
    // forgets it when bound to a new window; binding a context to it also
    // clears ctx->text_entry.applied, the last pushed anchor, so the next
    // frame pushes again. NULL -> the platform is never told.
    void (*set_text_input_area)(const WLX_Text_Input_Area *area, void *user); /* optional */
} WLX_Backend;

// Context-level style transform: the one place an application reshapes
// text styles (a font-size scale for one backend, a face substitution).
// The core applies it to the WLX_Text_Style immediately before every text
// callback - draw, measure and advances alike - and nowhere else, so
// widget options, the command buffer and retained geometry hold nominal
// styles while the backend sees only transformed ones. The function must
// be pure in (style, user) and return a style the backend can render.
typedef WLX_Text_Style (*WLX_Style_Transform_Fn)(WLX_Text_Style style, void *user);

// Per-span colour (syntax highlighting, search hits): one span of a text
// widget's document and where it starts, asked by the widget at draw time for
// the visible records only. Within a record the offsets increase, each where
// the last answer ended; how much of a record is asked about is up to the
// option the callback is set on. offset lies inside the hard line
// [line_start, line_next).
typedef struct {
    const char *text;    // the document
    size_t length;       // its length
    size_t line;         // hard line index of the span, 0-based
    size_t line_start;   // the hard line's first byte
    size_t line_next;    // the next hard line's first byte, or length
    size_t offset;       // the span starts here
    size_t limit;        // the visible record's end; nothing past it draws this call
} WLX_Text_Span_Query;

// Return the colour of the bytes from q->offset and set *span_end past the
// span's last byte (greater than q->offset, at most q->length; it arrives
// preset to q->limit). The core clips *span_end to q->limit; an end that does
// not advance is an application bug (asserted under WLX_DEBUG, advanced one
// text unit in release). What a zero colour means, and what happens to an end
// inside a grapheme cluster, is up to the option the callback is set on.
// Colours are asked every frame and never retained: the application owns the
// tokenizer, or the list of hits, and its state.
typedef WLX_Color (*WLX_Text_Span_Color_Fn)(const WLX_Text_Span_Query *q,
                                            size_t *span_end, void *user);

// ============================================================================
// Types: slot sizes, alignment and input
//
// Slot size kinds and the WLX_SLOT_* literals, alignment, the key and
// modifier codes, and WLX_Input_State, which a backend fills each frame.
// ============================================================================

typedef enum {
    WLX_HORZ,
    WLX_VERT,
} WLX_Orient;

typedef enum {
    WLX_SIZE_AUTO,
    WLX_SIZE_PIXELS,
    WLX_SIZE_PERCENT,
    WLX_SIZE_FLEX,
    WLX_SIZE_FILL,
    WLX_SIZE_CONTENT,
} WLX_Size_Kind;

typedef struct {
    WLX_Size_Kind kind;
    float value;
    float min;   // 0 = unconstrained
    float max;   // 0 = unconstrained
} WLX_Slot_Size;

// Slot size literal, spelled per language: C as a compound literal, C++
// (which has none) as a brace-initialised WLX_Slot_Size prvalue with the
// casts C++11 list-initialisation needs to accept int arguments without
// narrowing. Every WLX_SLOT_* macro below expands through it, so the two
// languages share one vocabulary.
#ifdef __cplusplus
#define WLX_SLOT_LIT(kind, v, lo, hi) (WLX_Slot_Size{ (kind), (float)(v), (float)(lo), (float)(hi) })
#else
#define WLX_SLOT_LIT(kind, v, lo, hi) ((WLX_Slot_Size){ (kind), (v), (lo), (hi) })
#endif

#define WLX_SLOT_AUTO WLX_SLOT_LIT(WLX_SIZE_AUTO, 0, 0, 0)
#define WLX_SLOT_PX(px) WLX_SLOT_LIT(WLX_SIZE_PIXELS, (px), 0, 0)
#define WLX_SLOT_PCT(pct) WLX_SLOT_LIT(WLX_SIZE_PERCENT, (pct), 0, 0)
#define WLX_SLOT_FLEX(w) WLX_SLOT_LIT(WLX_SIZE_FLEX, (w), 0, 0)

// Constrained slot size variants
#define WLX_SLOT_PX_MINMAX(px, lo, hi) WLX_SLOT_LIT(WLX_SIZE_PIXELS, (px), (lo), (hi))
#define WLX_SLOT_FLEX_MIN(w, lo)        WLX_SLOT_LIT(WLX_SIZE_FLEX, (w), (lo), 0)
#define WLX_SLOT_FLEX_MAX(w, hi)        WLX_SLOT_LIT(WLX_SIZE_FLEX, (w), 0, (hi))
#define WLX_SLOT_FLEX_MINMAX(w, lo, hi) WLX_SLOT_LIT(WLX_SIZE_FLEX, (w), (lo), (hi))
#define WLX_SLOT_AUTO_MIN(lo)           WLX_SLOT_LIT(WLX_SIZE_AUTO, 0, (lo), 0)
#define WLX_SLOT_AUTO_MAX(hi)           WLX_SLOT_LIT(WLX_SIZE_AUTO, 0, 0, (hi))
#define WLX_SLOT_AUTO_MINMAX(lo, hi)    WLX_SLOT_LIT(WLX_SIZE_AUTO, 0, (lo), (hi))
#define WLX_SLOT_PCT_MINMAX(pct, lo, hi) WLX_SLOT_LIT(WLX_SIZE_PERCENT, (pct), (lo), (hi))

// Viewport-fill: resolve against the innermost scroll panel viewport
// (or root rect if no scroll panel). value = fraction (1.0 = full viewport).
#define WLX_SLOT_FILL                  WLX_SLOT_LIT(WLX_SIZE_FILL, 1.0f, 0, 0)
#define WLX_SLOT_FILL_PCT(p)           WLX_SLOT_LIT(WLX_SIZE_FILL, (p) / 100.0f, 0, 0)
#define WLX_SLOT_FILL_MIN(lo)          WLX_SLOT_LIT(WLX_SIZE_FILL, 1.0f, (lo), 0)
#define WLX_SLOT_FILL_MAX(hi)          WLX_SLOT_LIT(WLX_SIZE_FILL, 1.0f, 0, (hi))
#define WLX_SLOT_FILL_MINMAX(lo, hi)   WLX_SLOT_LIT(WLX_SIZE_FILL, 1.0f, (lo), (hi))

// Content-fit: slot height is determined by the child's preferred height
// (measured from the previous frame). min/max constrain the measured value.
#define WLX_SLOT_CONTENT                WLX_SLOT_LIT(WLX_SIZE_CONTENT, 0, 0, 0)
#define WLX_SLOT_CONTENT_MIN(lo)        WLX_SLOT_LIT(WLX_SIZE_CONTENT, 0, (lo), 0)
#define WLX_SLOT_CONTENT_MAX(hi)        WLX_SLOT_LIT(WLX_SIZE_CONTENT, 0, 0, (hi))
#define WLX_SLOT_CONTENT_MINMAX(lo, hi) WLX_SLOT_LIT(WLX_SIZE_CONTENT, 0, (lo), (hi))

// Auto-counting sizes helper. Expands to two comma-separated arguments:
// the element count (size_t) and a WLX_Slot_Size[] compound literal pointer.
// Use with wlx_layout_begin_s():
//
//   wlx_layout_begin_s(ctx, WLX_VERT,
//       WLX_SIZES(WLX_SLOT_PX(44), WLX_SLOT_FLEX(1), WLX_SLOT_PX(24)));
//
// NOTE: arguments are evaluated twice (sizeof + literal). Only use with
// side-effect-free expressions (all WLX_SLOT_* macros are safe).
// The outer (()) around the compound literal protects internal commas from
// the preprocessor when passed through variadic macro arguments.
// C only: an array compound literal has no C++ expression form. A C++
// caller names the array and passes its count and pointer:
//
//   static const WLX_Slot_Size sizes[] = { WLX_SLOT_PX(44), WLX_SLOT_FLEX(1) };
//   WLX_Layout_Opt lo = wlx_layout_opt_defaults();
//   lo.sizes = sizes;
//   wlx_layout_begin_impl(ctx, 2, WLX_VERT, lo, __FILE__, __LINE__);
#define WLX_SIZES(...) \
    (sizeof((WLX_Slot_Size[]){ __VA_ARGS__ }) / sizeof(WLX_Slot_Size)), \
    ((WLX_Slot_Size[]){ __VA_ARGS__ })

typedef enum {
    WLX_ALIGN_NONE,
    WLX_TOP,
    WLX_BOTTOM,
    WLX_LEFT,
    WLX_RIGHT,
    WLX_CENTER,
    WLX_TOP_LEFT,
    WLX_TOP_RIGHT,
    WLX_TOP_CENTER,
    WLX_BOTTOM_LEFT,
    WLX_BOTTOM_RIGHT,
    WLX_BOTTOM_CENTER,
} WLX_Align;

// Basis used by widgets when vertically centering text within a rect.
// LINE_HEIGHT (default) uses the backend-measured line height; FONT_SIZE
// uses the typographic em size for cross-backend cap-height parity.
typedef enum {
    WLX_VMETRIC_LINE_HEIGHT = 0,
    WLX_VMETRIC_FONT_SIZE,
} WLX_Vertical_Metric;

typedef enum {
    WLX_KEY_NONE = 0,
    WLX_KEY_ESCAPE,
    WLX_KEY_ENTER,
    WLX_KEY_BACKSPACE,
    WLX_KEY_TAB,
    WLX_KEY_SPACE,
    WLX_KEY_LEFT,
    WLX_KEY_RIGHT,
    WLX_KEY_UP,
    WLX_KEY_DOWN,
    WLX_KEY_A, WLX_KEY_B, WLX_KEY_C, WLX_KEY_D, WLX_KEY_E, WLX_KEY_F, WLX_KEY_G, WLX_KEY_H,
    WLX_KEY_I, WLX_KEY_J, WLX_KEY_K, WLX_KEY_L, WLX_KEY_M, WLX_KEY_N, WLX_KEY_O, WLX_KEY_P,
    WLX_KEY_Q, WLX_KEY_R, WLX_KEY_S, WLX_KEY_T, WLX_KEY_U, WLX_KEY_V, WLX_KEY_W, WLX_KEY_X,
    WLX_KEY_Y, WLX_KEY_Z,
    WLX_KEY_0, WLX_KEY_1, WLX_KEY_2, WLX_KEY_3, WLX_KEY_4, WLX_KEY_5, WLX_KEY_6, WLX_KEY_7, WLX_KEY_8, WLX_KEY_9,
    WLX_KEY_DELETE,
    WLX_KEY_HOME,
    WLX_KEY_END,
    WLX_KEY_PAGE_UP,
    WLX_KEY_PAGE_DOWN,
    WLX_KEY_F1, WLX_KEY_F2, WLX_KEY_F3, WLX_KEY_F4, WLX_KEY_F5, WLX_KEY_F6,
    WLX_KEY_F7, WLX_KEY_F8, WLX_KEY_F9, WLX_KEY_F10, WLX_KEY_F11, WLX_KEY_F12,
    WLX_KEY_INSERT,
    WLX_KEY_COUNT
} WLX_Key_Code;

// Modifier-key state as an orthogonal bitfield (not WLX_Key_Code entries):
// modifiers qualify other keys rather than acting as glyph/navigation
// actuations. Backends set WLX_Input_State.modifiers fresh each frame; query
// with wlx_mod_down(). Editing shortcuts use wlx_mod_command_down(), which
// resolves to SUPER (Cmd) on Apple platforms, in a browser there as well, and
// to CTRL with ALT up elsewhere.
typedef enum {
    WLX_MOD_SHIFT = 1 << 0,
    WLX_MOD_CTRL  = 1 << 1,
    WLX_MOD_ALT   = 1 << 2,
    WLX_MOD_SUPER = 1 << 3,
} WLX_Key_Mod;

// Byte capacities of the two text channels on WLX_Input_State, NUL
// included. Fixed rather than configurable: the WASM host asserts the
// struct layout at build time, so a per-build size would break that
// lockstep.
#define WLX_INPUT_TEXT_BYTES    128
#define WLX_INPUT_PREEDIT_BYTES 128

// A field added here goes on one of two sides of wlx_frame_input_digest.
// Held state (a position, a button or key held, the composition) is folded
// to decide whether a frame's input differs from the one before. A
// one-frame event (a press edge, wheel motion, committed text) only raises
// the input event, so the frame after it does not read as changed. The
// tests of that function name every field on its side.
//
// The layout is grouped: mouse, wheel, keys, committed text, composition;
// command_is_super fills padding before the wheel.
// The web host writes these fields at fixed byte offsets (web/wollix_wasm.js
// INPUT_OFFSETS), and wollix_wasm.h asserts the same offsets, so a field
// added to a group, or WLX_KEY_COUNT growing, moves the offsets after it:
// the struct, the asserts and the host table change in one commit.
typedef struct {
    // Mouse: position in units, the three buttons' states and presses.
    int mouse_x;
    int mouse_y;
    bool mouse_down;
    bool mouse_clicked;         // true for one frame when clicked
    bool mouse_right_down;
    bool mouse_right_clicked;   // true for one frame on right press
    bool mouse_middle_down;
    bool mouse_middle_clicked;  // true for one frame on middle press

    // The platform's command key is Super (Cmd). Set by a backend that learns
    // it only at run time (the web host); an Apple build knows it without, and
    // every other backend leaves it false. Ask wlx_command_is_super(), which
    // combines the two.
    bool command_is_super;

    // Wheel.
    float wheel_delta;      // vertical wheel detents this frame (positive = up; 1.0 = one
                            // notch, fractional allowed from precision devices - backends
                            // must not quantize or debounce)
    float wheel_delta_x;    // horizontal wheel detents this frame; polarity mirrors
                            // wheel_delta (positive scrolls the offset back toward 0)
                            // so consumers reuse the same value - delta * speed form

    // Key edges and states. A backend does not report a key the platform's
    // input method consumed (one that confirms, edits or cancels a
    // composition): it belongs to the composition, not to the widget.
    bool keys_down[WLX_KEY_COUNT];     // current key states (held down)
    bool keys_pressed[WLX_KEY_COUNT];  // true for one frame when key pressed
    bool keys_repeated[WLX_KEY_COUNT]; // true on each OS auto-repeat tick (in addition to keys_pressed on first press)
    uint32_t modifiers;                // active WLX_Key_Mod bits this frame

    // Committed text this frame: a stream the backend accumulates across
    // the frame's events, NUL terminated, whole UTF-8 sequences only - a
    // codepoint that does not fit is dropped with the rest of the burst,
    // never split at the cap.
    char text_input[WLX_INPUT_TEXT_BYTES];

    // Composition (input method) state. Unlike text_input, preedit is not a
    // stream: it holds the whole composition string as of the end of the
    // frame's event pump, replaced by each update, empty when no
    // composition is in flight; NUL terminated, whole UTF-8 sequences only
    // under the same drop-at-cap rule. preedit_cursor is the caret inside
    // the composition and preedit_sel_len the selected clause after it,
    // both in codepoints from the start of preedit, -1 when unknown.
    // Committed text keeps arriving through text_input.
    char    preedit[WLX_INPUT_PREEDIT_BYTES];
    int32_t preedit_cursor;
    int32_t preedit_sel_len;
} WLX_Input_State;

// ============================================================================
// Types: ids, allocators, theme, interaction and errors
//
// Widget ids, the frame-arena allocator hooks, persistent state handles, the
// unset sentinels, WLX_Theme and its presets, interaction results, and the
// error record.
// ============================================================================

// Widget id: the key of interaction and persistent state, 64-bit on every
// target. 0 is reserved for "no widget" and the empty slot. Values are not
// stable across builds (the call site is part of the hash).
typedef uint64_t WLX_Id;

// Optional runtime allocator for frame-managed buffers. When omitted, callers
// continue using the compile-time wlx_alloc/wlx_realloc/wlx_free overrides.
typedef struct WLX_Allocator {
    void *(*alloc)(size_t size, void *user);
    void *(*realloc)(void *ptr, size_t old_size, size_t new_size, void *user);
    void  (*free)(void *ptr, size_t size, void *user);
    void *user;
} WLX_Allocator;

typedef struct {
    WLX_Allocator *contiguous;  // backs flat float offset arrays
    WLX_Allocator *general;     // backs scratch, commands, layouts, stacks
} WLX_Arena_Pool_Config;

// Handle returned by wlx_get_state() - gives access to both the ID and the data pointer
typedef struct {
    WLX_Id id;
    void *data;
} WLX_State;

// Option-field unset rules (the full taxonomy is docs/SENTINEL.md):
//   - Rule Z: zero is unset. Only for fields where zero can never be a
//     meaningful explicit value: colors ({0}), fonts, pointers and ids,
//     and numbers whose domain excludes zero (font_size, track_height,
//     shadow_blur, min/max sizes, ...).
//   - Rule U: WLX_UNSET is unset. For every numeric field where zero is a
//     meaningful explicit value (border widths, roundness, opacity, width
//     and height, content padding, brightness shifts, container gaps, ...).
//     The option macro installs WLX_UNSET (container gaps: 0, which is also
//     their fallback); the resolver replaces it with the field's documented
//     fallback and passes every value >= 0 through unchanged.
//     Brightness shifts are the one signed-domain Rule U family: their
//     domain is -1 < b <= 1 and -1 is the sentinel.
//   - Five fields with no usable literal zero read 0 as unset as well:
//     rounded_segments (the theme's count), wheel_scroll_speed (20 px a
//     notch), the editor's tab_columns (4), and the scroll panel's
//     roundness / rounded_segments (ignored: its fill is square).
//   - Everything else is a literal default installed by the macro and used
//     as written (span, the flags, the align fields, container chrome,
//     knobs). A span of 0 takes one slot.
// Each option field's comment opens with its rule: [Z], [U], [U signed]
// (the brightness shifts), [gap] (a container gap: Rule U, unset 0),
// [0 unset] or [literal]. A group field whose rule differs in one struct
// names it: [literal; U in WLX_Panel_Opt]. A designator follows the same
// rule in every option struct. New fields must follow these rules and
// carry their tag; the request tokens below are explicit values, not
// unset markers.
#define WLX_UNSET (-1)

// Request token for WLX_CONTENT_PADDING_FIELDS uniform `content_padding`.
// Pass `.content_padding = WLX_PADDING_USE_THEME` to opt a widget into the
// project-wide inner padding knob, WLX_Theme.padding (0 in the three
// bundled presets). Numerically distinct from WLX_UNSET so the resolver can
// tell "unset" apart from "explicit theme request".
#define WLX_PADDING_USE_THEME (-2.0f)

// Sentinel for WLX_Parent_Contribution slot_index / grid_row: skips the
// per-slot CONTENT or per-row grid bucket update in the parent layout
// while still contributing to accumulated_content_height.
#define WLX_SLOT_SKIP SIZE_MAX

typedef struct {
    // --- Global colors ---
    WLX_Color background;        // window / panel clear color
    WLX_Color foreground;        // default text color (front_color)
    WLX_Color surface;           // widget background (back_color for buttons, etc.)
    WLX_Color border;            // default border color
    float     border_width;      // default border width (0 = no border)
    WLX_Color accent;            // active / focused accent (fill bar, focus ring)

    // --- Text ---
    WLX_Font font;               // default font for all widgets (0 = backend default)
    int   font_size;            // default font size for all widgets

    // --- Geometry ---
    float padding;              // content padding for a widget that asks for it
                                // (.content_padding = WLX_PADDING_USE_THEME)
    float roundness;            // default corner roundness (0 = sharp)
    int   rounded_segments;     // segment count for rounded drawing
    int   min_rounded_segments; // minimum segment floor for fully-round widgets (0 = no minimum)

    // --- Interaction feedback ---
    float hover_brightness;     // brightness shift on hover
    float disabled_brightness;  // brightness shift applied when a widget is disabled (WLX_UNSET = no shift)

    // --- Opacity ---
    float opacity;              // global opacity multiplier (<0 = unset sentinel, 0.0-1.0 = explicit)
    float disabled_opacity;     // alpha multiplier applied when a widget is disabled (<0 = unset sentinel, 0.0-1.0 = explicit)

    // --- Widget-specific overrides ---
    // Each field's comment names what a zero value (or, for a border width,
    // a negative one) falls back to.
    struct {
        WLX_Color border_focus;  // {0} -> accent
        WLX_Color cursor;        // {0} -> foreground
        WLX_Color selection;     // {0} -> accent at alpha 90
        float     border_width;  // < 0 -> global border_width; 0 -> no border
    } input;

    struct {
        WLX_Color track;         // {0} -> midway between surface and border
        WLX_Color thumb;         // {0} -> foreground
        WLX_Color label;         // {0} -> foreground
        float    track_height;  // <= 0 -> 6
        float    thumb_width;   // <= 0 -> 14; also the default visual height
    } slider;

    struct {
        WLX_Color check;         // {0} -> foreground
        WLX_Color border;        // {0} -> border
        float     border_width;  // < 0 -> global border_width; 0 -> no border
    } checkbox;

    struct {
        WLX_Color track;              // {0} -> slider.track (and its fallback)
        WLX_Color track_active;       // {0} -> accent
        WLX_Color thumb;              // {0} -> foreground
        float     track_to_height_ratio; // <= 0 -> 2.0
        float     thumb_inset_ratio;  // <= 0 -> 0.15
    } toggle;

    struct {
        WLX_Color ring;               // {0} -> border
        WLX_Color fill;               // {0} -> accent
        WLX_Color label;              // {0} -> foreground
        float     border_width;       // < 0 -> global border_width; 0 -> no border
        float     selected_inset_ratio; // <= 0 -> 0.25
    } radio;

    struct {
        WLX_Color track;         // {0} -> slider.track (and its fallback)
        WLX_Color fill;          // {0} -> accent
        float     track_height;  // <= 0 -> slider.track_height (and its fallback)
        float     segment_gap;   // default inter-cell gap; 0 -> 2px fallback (segmented mode)
    } progress;

    struct {
        WLX_Color bar;           // scrollbar thumb color
        float    width;         // scrollbar width (<= 0 -> 10)
    } scrollbar;

    struct {
        float blur;   // 0 -> 8px fallback
        int   layers; // 0 -> 4 fallback
    } shadow;

    struct {
        float spread; // 0 -> 4px fallback
        int   rings;  // 0 -> 3 fallback
    } glow;
} WLX_Theme;

// Built-in theme presets (defined in WOLLIX_IMPLEMENTATION section)
extern const WLX_Theme wlx_theme_dark;
extern const WLX_Theme wlx_theme_light;
extern const WLX_Theme wlx_theme_glass;

// Helper: check if a color is the sentinel (all-zero = "use theme default")
static inline bool wlx_color_is_zero(WLX_Color c) {
    return c.r == 0 && c.g == 0 && c.b == 0 && c.a == 0;
}

// Helper: exact component-wise color equality.
static inline bool wlx_color_eq(WLX_Color a, WLX_Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

// Returns true when x carries WLX_UNSET on a Rule U field whose domain is
// non-negative (border_width, roundness, scrollbar_width, opacity, padding,
// etc.): any negative value is unset, and so is a NaN, so a NaN option
// takes the field's default rather than reaching the geometry. The one
// spelling of every Rule U read on a float field.
static inline bool wlx_is_negative_unset(float x) {
    return !(x >= 0.0f);
}

// Returns true when x carries WLX_UNSET on a signed-domain Rule U field
// (hover_brightness, thumb_hover_brightness, scrollbar_hover_brightness,
// disabled_brightness): -1 and anything below it.
static inline bool wlx_is_float_unset(float x) {
    return x <= -1.0f;
}

static inline WLX_Color wlx_color_or(WLX_Color a, WLX_Color b) {
    return wlx_color_is_zero(a) ? b : a;
}

// Contract errors: a caller broke a documented rule (more children than
// slots, a grid cell outside the grid, an end without a begin, a widget with
// no layout open, a count of zero, a required pointer that is NULL). Every
// build reports the violation through the context's handler before the
// call degrades in the way its documentation states; library invariants
// stay plain asserts and memory guards stay WLX_HARD_ASSERT.
typedef enum {
    WLX_ERR_NONE = 0,
    WLX_ERR_SLOT_OVERRUN,     // more children than slots in a linear layout
    WLX_ERR_GRID_BOUNDS,      // cell or span outside rows x cols
    WLX_ERR_UNBALANCED_END,   // end or pop without a matching begin or push, an end of
                              // the wrong kind, or an id still pushed at wlx_end
    WLX_ERR_NO_LAYOUT,        // widget placed with no layout open, or a menu
                              // item or submenu outside a menu body
    WLX_ERR_BAD_ARGUMENT,     // count 0 or negative, px <= 0, required NULL
    WLX_ERR_LIMIT,            // a documented limit exceeded (WLX_CONTENT_SLOTS_MAX ...)
    WLX_ERR_BACKEND,          // backend table not ready at wlx_begin
    WLX_ERR_BACKEND_ANSWER,   // a backend callback answered outside its contract; the call degrades
    WLX_ERR_COUNT
} WLX_Error_Code;

// One report. The record is a struct so it can grow without changing the
// handler signature. `file`/`line` are the caller's site when the entry
// records one (widgets, the begin forms), else NULL/0; `layout_file`/
// `layout_line` are the begin site of the innermost open layout, else NULL/0.
typedef struct WLX_Error {
    WLX_Error_Code code;
    const char *message;      // static, human readable
    const char *file;
    int         line;
    const char *layout_file;
    int         layout_line;
} WLX_Error;

// Handler contract: runs on the calling thread inside the misusing call,
// before the degradation; may abort or exit; must not call any wlx_
// function on the same context (a WLX_DEBUG build asserts when a handler
// causes a second report); must not longjmp past the frame. It sees every
// occurrence, at frame rate if the misuse recurs each frame.
typedef void (*WLX_Error_Fn)(const WLX_Error *err, void *user);

// Interaction flags for wlx_get_interaction()
// Combine with bitwise OR to specify desired interaction behavior.
typedef enum {
    WLX_INTERACT_HOVER       = 1 << 0,  // Hover detection (sets hot_id)
    WLX_INTERACT_CLICK       = 1 << 1,  // Click-to-activate (button-like: press, release while hovering = clicked)
    WLX_INTERACT_FOCUS       = 1 << 2,  // Click-to-focus (input-like: stays focused until click elsewhere, Escape, or Enter (unless FOCUS_HOLD_ENTER))
    WLX_INTERACT_DRAG        = 1 << 3,  // Click-to-drag (slider-like: active while mouse held after click)
    WLX_INTERACT_KEYBOARD    = 1 << 4,  // Keyboard operation: Space/Enter triggers clicked while the widget has the focus ring, or is hot and no ring shows; with CLICK or DRAG, a Tab stop
    WLX_INTERACT_FOCUS_HOLD_ENTER = 1 << 5,  // Modifies FOCUS: Enter does not blur (multiline input); inert without FOCUS
    WLX_INTERACT_TEXT_CURSOR = 1 << 6,  // Show the I-beam while this rect owns the pointer (text-editing surfaces)
    WLX_INTERACT_FOCUS_HOLD_TAB = 1 << 7,  // Modifies FOCUS: while focused, Tab stays with the widget (editor indent) instead of traversing
    WLX_INTERACT_TAB_SKIP = 1 << 8,  // Never a Tab stop (decoration widgets that query interaction but are not operable)
    WLX_INTERACT_TAKE_FOCUS = 1 << 9,  // Ask for the keyboard focus, once each time the flag turns on; it moves here at the start of the next frame
} WLX_Interact_Flags;

typedef struct {
    WLX_Id id;
    bool hover;          // Mouse is over widget
    bool pressed;        // Mouse is currently down on this widget
    bool clicked;        // Click completed (CLICK mode) or keyboard activated
    bool right_clicked;  // Right press landed here this frame (press-frame edge, topmost-wins)
    bool focused;        // Has focus (FOCUS mode)
    bool active;         // Is the active widget (being pressed, dragged, or focused)
    bool just_focused;   // Became focused this frame
    bool just_unfocused; // Lost focus this frame
    bool disabled;       // Widget was queried with the disabled gate; clicked/pressed/focused/active are forced false
} WLX_Interaction;

typedef void (*WLX_Input_Handler)(WLX_Context *ctx);
// The mouse buttons the input state carries.
typedef enum {
    WLX_MOUSE_LEFT,
    WLX_MOUSE_RIGHT,
    WLX_MOUSE_MIDDLE,
} WLX_Mouse_Button;

// ============================================================================
// Frame lifecycle and context settings
//
// Begin and end a frame, frame demand and timing, the composition anchor,
// allocators, and the context's error, debug, culling and style hooks.
// ============================================================================

WLXDEF void wlx_begin(WLX_Context *ctx, WLX_Rect r, WLX_Input_Handler input_handler);
WLXDEF void wlx_end(WLX_Context *ctx);
// This frame's device pixels per unit (1.0 before the first frame, when the
// backend has no get_content_scale, or when its value was unusable). Read it
// to pick a scaled asset or to size drawing the application does itself.
WLXDEF float wlx_content_scale(const WLX_Context *ctx);
// When the next frame is needed, read after wlx_end:
//   0          produce the next frame now;
//   > 0        no frame is needed for that many seconds unless input arrives;
//   < 0        (WLX_UNSET) nothing is scheduled: only input needs a frame.
// It reads 0 before the first wlx_end. The value is advice for the
// application's loop: producing a frame sooner is always correct, and the
// library itself never waits. It is 0 when this frame's input differs from
// the previous frame's or carries an event (a press, wheel motion, a key
// press or repeat, committed text), when this frame's backend draw calls
// differ from the previous frame's, and when a frame was requested for now.
// What the comparison cannot see needs a
// request: pixels that change behind an unchanged texture handle, anything
// the application draws itself, and data that will change the next frame.
WLXDEF float wlx_frame_delay(const WLX_Context *ctx);
// Seconds since the previous frame: the backend's frame time, sampled once
// in wlx_begin, so every read in a frame agrees. A loop that rests between
// frames gets the whole rest here, so a timer that adds it up stays on the
// clock.
WLXDEF float wlx_frame_time(const WLX_Context *ctx);
// Ask for the next frame now (wlx_request_frame) or no later than `seconds`
// from now (wlx_request_frame_after; a non-positive or not-a-number value
// means now). A request can only bring the next frame sooner: the earliest
// wins. Callable at any time on the context's thread; wlx_begin clears the
// requests of the frame before. A widget with its own timer, and an
// application that animates, call these so a loop that waits on
// wlx_frame_delay wakes for them.
WLXDEF void wlx_request_frame(WLX_Context *ctx);
WLXDEF void wlx_request_frame_after(WLX_Context *ctx, float seconds);
// The composition anchor last pushed to the backend (see
// WLX_Text_Input_Area): active with the focused editable text widget's
// caret line, or inactive. Hosts without a set_text_input_area callback
// read it after wlx_end to drive the platform themselves.
WLXDEF WLX_Text_Input_Area wlx_text_input_area(const WLX_Context *ctx);
// True while a text widget holds a composition string as a tentative span
// in its buffer (this frame, once the widget ran). Callers that mirror a
// buffer on every change can wait for the commit instead.
WLXDEF bool wlx_text_composing(const WLX_Context *ctx);
// Set the frame arenas' allocators (a NULL cfg, or a NULL member, takes the
// wlx_realloc / wlx_free macros). A context starts zeroed; this does not
// zero it, so it runs before or after a backend's init. Once the arenas hold
// memory (after the first frame) a change would strand it: the call is
// reported (WLX_ERR_BAD_ARGUMENT) and ignored.
WLXDEF void wlx_context_set_allocators(WLX_Context *ctx, const WLX_Arena_Pool_Config *cfg);
WLXDEF void wlx_context_destroy(WLX_Context *ctx);

// Opt-in (default off): when enabled, the deferred recorder skips rect-bounded
// draw commands that lie fully outside the active clip, trimming command-buffer
// size and backend replay for over-drawn lists/panels. Output is unchanged
// because only provably-invisible commands are dropped.
WLXDEF void wlx_set_cull_offscreen(WLX_Context *ctx, bool enabled);

// Install (or clear, with NULL) the context's style transform. Every call
// counts as a measurement-environment change: retained text geometry
// measured under the previous transform is rebuilt. Change the transform's
// behaviour only through this call; mutating `user` behind it leaves
// retained geometry stale.
WLXDEF void wlx_set_style_transform(WLX_Context *ctx, WLX_Style_Transform_Fn fn, void *user);

// Install (or clear, with NULL) the context's contract-error handler. See
// WLX_Error_Fn for the handler's contract and WLX_Error for what it gets.
// Without one, the default prints each distinct site once through
// WLX_ERROR_PRINT and then aborts in a build without NDEBUG or returns in a
// build with it, so release builds degrade as each entry documents.
WLXDEF void wlx_set_error_handler(WLX_Context *ctx, WLX_Error_Fn fn, void *user);

// Contract errors reported on this context since it was zeroed, in every
// build, with or without a handler, never throttled.
WLXDEF size_t wlx_error_count(const WLX_Context *ctx);

// A WLX_DEBUG build's warnings: heuristics (a widget hit twice without an
// id push, a clipped widget, an option struct not built from its defaults)
// that are not contract errors. `file`/`line` name the site, or are
// NULL/0 for a message with no site; `msg` is valid only during the call.
typedef void (*WLX_Debug_Warn_Fn)(const char *file, int line, const char *msg, void *user);

// Install (or clear, with NULL) the receiver of the context's debug
// warnings. Without one, each prints as one line through WLX_ERROR_PRINT.
// Callable any time after the context is zeroed or initialised, the first
// frame included. A build without WLX_DEBUG has no warnings, and this does
// nothing.
WLXDEF void wlx_set_debug_warn_handler(WLX_Context *ctx, WLX_Debug_Warn_Fn fn, void *user);

// ============================================================================
// Input queries
//
// Keys, modifiers, the mouse buttons, keyboard focus and the clipboard, read
// during a frame.
// ============================================================================

WLXDEF bool wlx_is_key_down(WLX_Context *ctx, WLX_Key_Code key);
WLXDEF bool wlx_is_key_pressed(WLX_Context *ctx, WLX_Key_Code key);
// True when the key edged this frame OR fired an OS auto-repeat tick. Edit and
// navigation widgets use this so held keys (backspace, delete, arrows) repeat.
WLXDEF bool wlx_is_key_actuated(WLX_Context *ctx, WLX_Key_Code key);
// True when all WLX_Key_Mod bits in mask are active this frame.
WLXDEF bool wlx_mod_down(WLX_Context *ctx, uint32_t mask);
// True when the platform "command" modifier for editing shortcuts is down:
// SUPER (Cmd) where wlx_command_is_super(), CTRL with ALT up elsewhere
// (Ctrl+Alt is AltGr on Windows and types a character).
WLXDEF bool wlx_mod_command_down(WLX_Context *ctx);
// True when the command key is Cmd: in an Apple build, and in a web build that
// runs in a browser on a Mac, an iPad or an iPhone. For showing a shortcut to
// the user ("Cmd+F" or "Ctrl+F"); whether the key is down is
// wlx_mod_command_down(). Ask during a frame: a web build does not know it
// before the first one.
WLXDEF bool wlx_command_is_super(WLX_Context *ctx);
// Id of the keyboard-focused widget (Tab traversal), 0 when none. Compare
// against WLX_Interaction.id. Independent of hot (hover) and active (press /
// drag / typing focus): a Tab-focused inputbox is both focused and active; a
// Tab-focused button is focused only and activates on Enter/Space.
WLXDEF WLX_Id wlx_focused_id(WLX_Context *ctx);
// A button's state this frame (down) and its one-frame press edge
// (pressed), set by the backend on the frame the button goes down; they
// mirror wlx_is_key_down / wlx_is_key_pressed. WLX_Interaction.clicked is
// another event: a completed click on a widget, press and release. Any
// other button value reads false.
WLXDEF bool wlx_is_mouse_down(WLX_Context *ctx, WLX_Mouse_Button button);
WLXDEF bool wlx_is_mouse_pressed(WLX_Context *ctx, WLX_Mouse_Button button);
// Set the system clipboard to a UTF-8 byte span. No-op when the backend
// installs no clipboard_set hook. The hook copies the bytes; it never retains
// the caller's pointer.
WLXDEF void wlx_clipboard_set_text(WLX_Context *ctx, const char *text, size_t len);
// Copy the system clipboard text into out (NUL-terminated), truncated to
// out_size on a UTF-8 codepoint boundary. Returns the number of bytes written
// (excluding the NUL). Zero when no clipboard_get hook is installed or the
// clipboard is empty. The hook returns a borrowed pointer; this copies out of
// it immediately.
WLXDEF size_t wlx_clipboard_get_copy(WLX_Context *ctx, char *out, size_t out_size);

// ============================================================================
// Identity, state and interaction
//
// The id stack and its hash, the opacity stack, wlx_get_interaction, and
// persistent per-widget state.
// ============================================================================

// ---------------------------------------------------------------------------
// Identity model
// ---------------------------------------------------------------------------
// Wollix uses one shared hash formula for all identity purposes:
//
//   id = mix(hash(file, line) ^ id_stack_hash)
//
// Three conceptual roles map onto this single formula:
//
//   Widget ID  - uniquely identifies a single immediate-mode call site.
//                Derived automatically from __FILE__ / __LINE__ inside every
//                widget macro.  No caller action required unless the same
//                source line is reached more than once per frame (see below).
//
//   State ID   - key for persistent state returned by wlx_get_state().
//                Same formula as Widget ID; call-site stability keeps state
//                alive across frames without explicit keys.
//
//   Scope ID   - a container-level id that pushes onto the id stack for the
//                entire container body, disambiguating all descendant Widget
//                IDs and State IDs.  Set via the `.id` field on container
//                option structs (WLX_Layout_Opt, WLX_Grid_Opt,
//                WLX_Grid_Auto_Opt, WLX_Panel_Opt, WLX_Split_Opt, and
//                WLX_Scroll_Panel_Opt).  When set, the hashed id is pushed
//                at begin and popped at end automatically.
//
//   v0.x rule  - container `.id` acts as both Scope ID and State ID for the
//                container itself.  A separate `.state_id` field is deferred
//                until state and scope need to diverge in practice.
//
// Use wlx_push_id()/wlx_pop_id() directly only when you need loop-level or
// reusable-function-level disambiguation that container `.id` does not cover.
WLXDEF void wlx_push_id(WLX_Context *ctx, WLX_Id id);
WLXDEF void wlx_pop_id(WLX_Context *ctx);

// Opacity stack - push region-level opacity that multiplies with theme and per-widget opacity.
// The effective opacity is: widget.opacity * theme.opacity * ctx_stack_opacity.
WLXDEF void  wlx_push_opacity(WLX_Context *ctx, float opacity);
WLXDEF void  wlx_pop_opacity(WLX_Context *ctx);
WLXDEF float wlx_opacity(const WLX_Context *ctx);

// Unified interaction handler - replaces get_widget_state/get_input_state/inline state
// Use `WLX_Interact_Flags` to specify desired behavior. Only use ONE of CLICK/FOCUS/DRAG.
// Widget IDs are mix(hash(file, line) ^ id_stack_hash).  The id stack is modified
// automatically by container `.id` (Scope ID) and manually by wlx_push_id()/wlx_pop_id()
// when the same source line is reached multiple times (loops, reusable widget functions).
// The macro supplies the call site; the _impl form takes one explicitly (a
// custom widget passes its own caller's site, as the built-in widgets do).
WLXDEF WLX_Interaction wlx_get_interaction_impl(WLX_Context *ctx, WLX_Rect rect, uint32_t flags, const char *file, int line);
#define wlx_get_interaction(ctx, rect, flags) \
    wlx_get_interaction_impl((ctx), (rect), (flags), __FILE__, __LINE__)

// Generic persistent state - returns a handle with the state's ID and a pointer
// to zero-initialized persistent data. The pointer is valid through this
// frame; the data survives across frames while the id is requested at least
// once every WLX_STATE_MIN_AGE frames, and past that may be reclaimed (see
// "Persistent state reclamation" above) and come back zeroed. State must
// therefore own no resources.
// State IDs are mix(hash(file, line) ^ id_stack_hash) - the same formula as Widget IDs.
// The id stack is modified automatically by container `.id` (Scope ID) and manually
// by wlx_push_id()/wlx_pop_id() when the same source line is reached multiple times.
// One request per id per frame: a second returns the same block, and WLX_DEBUG
// builds report it once per call site.
WLXDEF WLX_State wlx_get_state_impl(WLX_Context *ctx, size_t state_size, const char *file, int line);
#define wlx_get_state(ctx, type) wlx_get_state_impl((ctx), sizeof(type), __FILE__, __LINE__)

// Reclaim persistent state not requested for `max_age` frames (clamped to at
// least 1: an entry requested in the current frame always survives) and
// return the number of entries reclaimed. The automatic sweep at wlx_begin
// does the same with WLX_STATE_MIN_AGE once the map holds more than
// WLX_STATE_EVICT_THRESHOLD entries; this call is the deterministic release
// point an application may use instead (after a route change, say).
// Between frames, `max_age` counts the frames since the one that just
// ended (1 keeps exactly that frame's entries); inside a frame the current
// frame counts, so call it after the widgets whose state it must keep have
// run. Reclaimed state comes back zeroed on its next request.
WLXDEF size_t wlx_state_prune(WLX_Context *ctx, uint32_t max_age);

// ============================================================================
// Geometry queries
//
// Rect construction and tests, alignment, and the current container's and
// last widget's rects.
// ============================================================================

WLXDEF WLX_Rect wlx_rect(float x, float y, float w, float h);
WLXDEF WLX_Rect wlx_rect_intersect(WLX_Rect a, WLX_Rect b);

WLXDEF WLX_Rect wlx_align_rect(WLX_Rect parent_rect, float width, float height, WLX_Align align);

// Parent rect queries - non-consuming peeks at the current layout container.
WLXDEF WLX_Rect wlx_parent_rect(WLX_Context *ctx);
WLXDEF WLX_Rect wlx_scroll_panel_viewport(WLX_Context *ctx);
// Current vertical scroll offset of the innermost active scroll panel, in
// pixels (0 when no panel is active). Pairs with wlx_scroll_panel_viewport
// so callers can compute which rows of a long list are on screen.
WLXDEF float wlx_scroll_panel_offset(WLX_Context *ctx);
// Rect of the most recent widget placed this frame - the natural
// wlx_tooltip_for anchor right after a widget call. {0} before the first
// widget of a frame; a dropdown and a menu_button block report their face,
// inside an open menu body it reports the latest item (see the definition).
WLXDEF WLX_Rect wlx_last_rect(WLX_Context *ctx);
// Float-precision point-in-rect test on a WLX_Rect; the canonical geometry
// query.
WLXDEF bool wlx_rect_contains(WLX_Rect r, float px, float py);

// ============================================================================
// Text and effects from application code
//
// Measuring and drawing text spans, and recording the shadow, glow and
// gradient effects, as the widgets do.
// ============================================================================

// Text for custom widgets. The _slice entries measure and draw an explicit
// byte span; the C-string entries call strlen once and forward to them. NULL
// text is an empty span. A measure asks the backend through the style
// transform; a draw goes into the frame's command buffer for the replay.
WLXDEF void wlx_measure_text_slice(WLX_Context *ctx, const char *text, size_t len,
    WLX_Text_Style style, float *out_w, float *out_h);
WLXDEF void wlx_draw_text_slice(WLX_Context *ctx, const char *text, size_t len,
    float x, float y, WLX_Text_Style style);
WLXDEF void wlx_measure_text(WLX_Context *ctx, const char *text, WLX_Text_Style style,
    float *out_w, float *out_h);
WLXDEF void wlx_draw_text(WLX_Context *ctx, const char *text, float x, float y,
    WLX_Text_Style style);

// Effect recorders for custom widgets: a soft drop shadow, an outer glow
// and a vertical two-stop gradient fill. Each replays at wlx_end through
// the backend's optional callback, or a software fallback without one.
// Colours carry their effective opacity already.
WLXDEF void wlx_cmd_record_shadow(WLX_Context *ctx, WLX_Rect rect,
    WLX_Color color, float offset_x, float offset_y, float blur,
    int layers, float roundness, int rounded_segs);
WLXDEF void wlx_cmd_record_glow(WLX_Context *ctx, WLX_Rect rect,
    WLX_Color color, float spread, int rings, float roundness, int rounded_segs);
WLXDEF void wlx_cmd_record_gradient_v(WLX_Context *ctx, WLX_Rect rect,
    WLX_Color top, WLX_Color bottom, float roundness, int rounded_segs);

// ============================================================================
// Option field groups
//
// The field groups the option structs share (slot placement, effects,
// container and slot decoration, content padding, sizing, state, typography,
// wrap, color, border, stroke), each with its defaults and copy macros.
// ============================================================================

// Shared placement fields used by layout and widget option structs:
// - `pos`: target child slot index within the current parent layout.
//   `WLX_UNSET` (any negative value) consumes the next slot sequentially.
// - `span`: number of consecutive slots to occupy starting at `pos` (or the
//   next sequential slot when `pos` is unset).
// - `overflow`: when true, allow the resolved widget rect to use explicit
//   width/height directly from the slot origin instead of aligning within the
//   slot bounds.
// - `padding`: uniform inset applied to the resolved slot before the widget or
//   nested layout uses it.

#define WLX_LAYOUT_SLOT_FIELDS \
    int pos; /* [U] */ \
    size_t span; /* [literal] */ \
    float padding; /* [literal] */ \
    float padding_top; /* [U] */ \
    float padding_right; /* [U] */ \
    float padding_bottom; /* [U] */ \
    float padding_left /* [U] */

#define WLX_LAYOUT_SLOT_DEFAULTS \
    .pos = WLX_UNSET, .span = 1, .padding = 0, \
    .padding_top = WLX_UNSET, .padding_right = WLX_UNSET, \
    .padding_bottom = WLX_UNSET, .padding_left = WLX_UNSET

// Field-group copy initializers: `WLX_*_COPY(src)` expands to the designated
// initializers that copy one field group from `src` (any option struct that
// declares the group) into another option struct. Kept beside each group's
// FIELDS / DEFAULTS so a new field is added in all three places at once.
// Used where a compound widget hands part of its options to an inner widget
// (the dropdown and menu-button faces build the WLX_Button_Opt their shared
// face draws).
#define WLX_LAYOUT_SLOT_COPY(src) \
    .pos = (src).pos, .span = (src).span, \
    .padding = (src).padding, \
    .padding_top = (src).padding_top, .padding_right = (src).padding_right, \
    .padding_bottom = (src).padding_bottom, .padding_left = (src).padding_left

// Soft drop-shadow decoration fields, shared by widgets and containers. A
// zero shadow_color disables the effect; the numeric knobs fall back to theme
// defaults (and then hard-coded fallbacks) when left at 0 / <= 0, so a
// zero-initialized option emits no shadow.
#define WLX_SHADOW_FIELDS \
    WLX_Color shadow_color;    /* [Z] {0} -> no shadow (disabled) */ \
    float     shadow_offset_x; /* [literal] px right; literal 0 = no horizontal shift */ \
    float     shadow_offset_y; /* [literal] px down;  literal 0 = no vertical shift */ \
    float     shadow_blur;     /* [Z] approx blur radius px; <= 0 -> theme default */ \
    int       shadow_layers    /* [Z] fallback layer count; 0 -> theme default */
#define WLX_SHADOW_DEFAULTS \
    .shadow_color = {0}, .shadow_offset_x = 0, .shadow_offset_y = 0, \
    .shadow_blur = 0, .shadow_layers = 0
#define WLX_SHADOW_COPY(src) \
    .shadow_color = (src).shadow_color, .shadow_offset_x = (src).shadow_offset_x, \
    .shadow_offset_y = (src).shadow_offset_y, .shadow_blur = (src).shadow_blur, \
    .shadow_layers = (src).shadow_layers

// Soft outer-glow (halo) decoration fields, shared by widgets and containers.
// A zero glow_color disables the effect; spread / rings fall back to theme
// defaults when 0 / <= 0.
#define WLX_GLOW_FIELDS \
    WLX_Color glow_color;  /* [Z] {0} -> no glow (disabled) */ \
    float     glow_spread; /* [Z] outward growth per ring px; <= 0 -> theme default */ \
    int       glow_rings   /* [Z] fallback ring count; 0 -> theme default */
#define WLX_GLOW_DEFAULTS \
    .glow_color = {0}, .glow_spread = 0, .glow_rings = 0
#define WLX_GLOW_COPY(src) \
    .glow_color = (src).glow_color, .glow_spread = (src).glow_spread, \
    .glow_rings = (src).glow_rings

// Vertical two-stop gradient fill fields, shared by widgets and containers.
// A zero gradient_top disables the gradient (the element renders its solid
// fill); a zero gradient_bottom is treated as equal to gradient_top (uniform
// fill). The gradient replaces the solid fill, never the border.
#define WLX_GRADIENT_FIELDS \
    WLX_Color gradient_top;    /* [Z] {0} -> no gradient; fall back to solid fill */ \
    WLX_Color gradient_bottom  /* [Z] {0} -> treated as gradient_top (solid)       */
#define WLX_GRADIENT_DEFAULTS \
    .gradient_top = {0}, .gradient_bottom = {0}
#define WLX_GRADIENT_COPY(src) \
    .gradient_top = (src).gradient_top, .gradient_bottom = (src).gradient_bottom

// Software-fallback band height for vertical gradients: the rect is sliced into
// max(1, rect.h / this) solid bands interpolating the two stops. Compile-time
// constant; not a theme knob in v1.
#define WLX_GRADIENT_FALLBACK_BAND_HEIGHT_PX 4.0f

// Corner selection mask for per-corner rounding. The radius comes from
// corner_radius / roundness; this mask selects which corners use it. A zero
// (unset) mask is treated as WLX_CORNERS_ALL, so a zero-initialised option
// rounds all four corners. Corners absent from the mask are squared off.
typedef enum {
    WLX_CORNER_TOP_LEFT     = 1 << 0,
    WLX_CORNER_TOP_RIGHT    = 1 << 1,
    WLX_CORNER_BOTTOM_RIGHT = 1 << 2,
    WLX_CORNER_BOTTOM_LEFT  = 1 << 3,
} WLX_Corner;

#define WLX_CORNERS_ALL    (WLX_CORNER_TOP_LEFT | WLX_CORNER_TOP_RIGHT | \
                            WLX_CORNER_BOTTOM_RIGHT | WLX_CORNER_BOTTOM_LEFT)
#define WLX_CORNERS_TOP    (WLX_CORNER_TOP_LEFT | WLX_CORNER_TOP_RIGHT)
#define WLX_CORNERS_BOTTOM (WLX_CORNER_BOTTOM_LEFT | WLX_CORNER_BOTTOM_RIGHT)
#define WLX_CORNERS_LEFT   (WLX_CORNER_TOP_LEFT | WLX_CORNER_BOTTOM_LEFT)
#define WLX_CORNERS_RIGHT  (WLX_CORNER_TOP_RIGHT | WLX_CORNER_BOTTOM_RIGHT)

#define WLX_CONTAINER_DECOR_FIELDS \
    WLX_Color back_color; /* [Z] */ \
    WLX_Color border_color; /* [Z] */ \
    float     border_width; /* [literal; U in WLX_Panel_Opt] */ \
    float     roundness; /* [literal; U in WLX_Panel_Opt] */ \
    float     corner_radius;   /* [Z] > 0 -> absolute px radius, overrides roundness; 0 -> unset */ \
    int       rounded_segments; /* [0 unset] */ \
    int       rounded_corners; /* [Z] WLX_CORNERS_* mask; 0 -> all corners rounded */ \
    float     gap; /* [gap] */ \
    WLX_Color border_color_top;    WLX_Color border_color_right; /* [Z] */ \
    WLX_Color border_color_bottom; WLX_Color border_color_left; /* [Z] */ \
    float     border_width_top;    float     border_width_right; /* [U] */ \
    float     border_width_bottom; float     border_width_left; /* [U] */ \
    WLX_SHADOW_FIELDS; \
    WLX_GLOW_FIELDS; \
    WLX_GRADIENT_FIELDS; \
    /* Interaction opt-in + hover-variant chrome (color-only, replace */ \
    /* semantics). interact == 0 keeps the container non-interactive with no */ \
    /* overhead. When interact != 0, begin computes the interaction on the */ \
    /* container rect and, if interact_out is non-NULL, writes the result. */ \
    /* Each non-zero hover_* color replaces its base color while hovered; a */ \
    /* {0} twin leaves the base color unchanged. Widths/gradient/shadow/glow */ \
    /* have no hover variant. */ \
    uint32_t         interact;       /* [literal] WLX_Interact_Flags; 0 -> non-interactive */ \
    WLX_Interaction *interact_out;   /* [Z] non-NULL -> begin writes the result here */ \
    WLX_Color hover_back_color; /* [Z] */ \
    WLX_Color hover_border_color; /* [Z] */ \
    WLX_Color hover_border_color_top;    WLX_Color hover_border_color_right; /* [Z] */ \
    WLX_Color hover_border_color_bottom; WLX_Color hover_border_color_left /* [Z] */

// Container chrome defaults. Layouts, grids and slot styles have no theme
// chrome, so their border width, roundness and segment count are literal
// zeros; a panel is a widget with theme chrome and installs WLX_UNSET for
// the same three fields through WLX_CONTAINER_DECOR_DEFAULTS_CHROME.
#define WLX_CONTAINER_DECOR_DEFAULTS \
    WLX_CONTAINER_DECOR_DEFAULTS_CHROME(0, 0, 0)
#define WLX_CONTAINER_DECOR_DEFAULTS_CHROME(bw, rn, rs) \
    .back_color = {0}, .border_color = {0}, \
    .border_width = (bw), .roundness = (rn), .corner_radius = 0, .rounded_segments = (rs), \
    .rounded_corners = 0, \
    .gap = 0, \
    .border_color_top = {0}, .border_color_right = {0}, \
    .border_color_bottom = {0}, .border_color_left = {0}, \
    .border_width_top = WLX_UNSET, .border_width_right = WLX_UNSET, \
    .border_width_bottom = WLX_UNSET, .border_width_left = WLX_UNSET, \
    WLX_SHADOW_DEFAULTS, \
    WLX_GLOW_DEFAULTS, \
    WLX_GRADIENT_DEFAULTS, \
    .interact = 0, .interact_out = NULL, \
    .hover_back_color = {0}, .hover_border_color = {0}, \
    .hover_border_color_top = {0}, .hover_border_color_right = {0}, \
    .hover_border_color_bottom = {0}, .hover_border_color_left = {0}

#define WLX_SLOT_DECOR_FIELDS \
    WLX_Color slot_back_color; /* [Z] */ \
    WLX_Color slot_border_color; /* [Z] */ \
    float     slot_border_width /* [literal] */

#define WLX_SLOT_DECOR_DEFAULTS \
    .slot_back_color = {0}, .slot_border_color = {0}, .slot_border_width = 0

#define WLX_CONTAINER_DECOR_COPY(src) \
    .back_color = (src).back_color, .border_color = (src).border_color, \
    .border_width = (src).border_width, .roundness = (src).roundness, \
    .corner_radius = (src).corner_radius, .rounded_segments = (src).rounded_segments, \
    .rounded_corners = (src).rounded_corners, \
    .gap = (src).gap, \
    .border_color_top = (src).border_color_top, .border_color_right = (src).border_color_right, \
    .border_color_bottom = (src).border_color_bottom, .border_color_left = (src).border_color_left, \
    .border_width_top = (src).border_width_top, .border_width_right = (src).border_width_right, \
    .border_width_bottom = (src).border_width_bottom, .border_width_left = (src).border_width_left, \
    WLX_SHADOW_COPY(src), \
    WLX_GLOW_COPY(src), \
    WLX_GRADIENT_COPY(src), \
    .interact = (src).interact, .interact_out = (src).interact_out, \
    .hover_back_color = (src).hover_back_color, .hover_border_color = (src).hover_border_color, \
    .hover_border_color_top = (src).hover_border_color_top, \
    .hover_border_color_right = (src).hover_border_color_right, \
    .hover_border_color_bottom = (src).hover_border_color_bottom, \
    .hover_border_color_left = (src).hover_border_color_left

#define WLX_SLOT_DECOR_COPY(src) \
    .slot_back_color = (src).slot_back_color, .slot_border_color = (src).slot_border_color, \
    .slot_border_width = (src).slot_border_width

// Content padding: inset applied around a widget's content (text + image)
// while the chrome (background, border) and hit rect remain at the full
// widget rect. Field names are `content_padding*` so widgets that also
// embed WLX_LAYOUT_SLOT_FIELDS (where the slot's own `padding*` is the
// outer-margin knob) can carry both without name collision. Embedded by
// every widget with chrome: wlx_label, wlx_button, wlx_inputbox,
// wlx_editor, wlx_tooltip_for, wlx_split (compound), wlx_panel (compound).
// Per-side fields >= 0 win over the uniform; an unset uniform (WLX_UNSET)
// resolves to the widget's own default inset - 0 for leaf widgets, the
// constants below for the text fields and the compound ones - so writing
// WLX_UNSET means the same as
// omitting the field; a uniform of WLX_PADDING_USE_THEME opts in to the
// theme's `padding` knob (0 in the bundled presets). The resolver
// clamps the resolved inset proportionally so the content rect never has
// negative dimensions.
// The text fields' default inset, shared by wlx_inputbox and wlx_editor.
#define WLX_TEXT_FIELD_CONTENT_PADDING 10.0f
#define WLX_SPLIT_CONTENT_PADDING       4.0f
#define WLX_PANEL_CONTENT_PADDING       2.0f
#define WLX_TOOLTIP_CONTENT_PADDING   6.0f
#define WLX_CONTENT_PADDING_FIELDS \
    float content_padding; /* [U] */ \
    float content_padding_top; /* [U] */ \
    float content_padding_right; /* [U] */ \
    float content_padding_bottom; /* [U] */ \
    float content_padding_left /* [U] */

#define WLX_CONTENT_PADDING_DEFAULTS \
    .content_padding = WLX_UNSET, \
    .content_padding_top = WLX_UNSET, \
    .content_padding_right = WLX_UNSET, \
    .content_padding_bottom = WLX_UNSET, \
    .content_padding_left = WLX_UNSET
#define WLX_CONTENT_PADDING_COPY(src) \
    .content_padding = (src).content_padding, \
    .content_padding_top = (src).content_padding_top, \
    .content_padding_right = (src).content_padding_right, \
    .content_padding_bottom = (src).content_padding_bottom, \
    .content_padding_left = (src).content_padding_left

// See https://x.com/vkrajacic/status/1749816169736073295 for more info on how to use such macros.
//
// Two alignment fields sit on most widgets and name what they align:
//   - `slot_align` places the widget rect inside its layout slot (used when
//     `width` / `height` make the rect smaller than the slot);
//   - `content_align` (WLX_TEXT_TYPOGRAPHY_FIELDS) places the text or image
//     content inside the widget rect.
// They pair with `padding` (the slot inset) and `content_padding` (the
// content inset).
#define WLX_WIDGET_SIZING_FIELDS \
    bool overflow;    /* [literal] the widget may exceed its slot instead of being clamped */ \
    WLX_Align slot_align; /* [literal] */ \
    float width;      /* [U] WLX_UNSET: use parent width  */ \
    float height;     /* [U] WLX_UNSET: use parent height */ \
    float min_width;  /* [Z] 0 = unconstrained */ \
    float min_height; /* [Z] 0 = unconstrained */ \
    float max_width;  /* [Z] 0 = unconstrained */ \
    float max_height; /* [Z] 0 = unconstrained */ \
    float opacity       /* [U] <0 = unset (sentinel), 0.0-1.0 = explicit */

#define WLX_WIDGET_SIZING_DEFAULTS \
    .overflow = false, .slot_align = WLX_LEFT, .width = WLX_UNSET, .height = WLX_UNSET, \
    .min_width = 0, .min_height = 0, .max_width = 0, .max_height = 0, \
    .opacity = WLX_UNSET
#define WLX_WIDGET_SIZING_COPY(src) \
    .overflow = (src).overflow, \
    .slot_align = (src).slot_align, .width = (src).width, .height = (src).height, \
    .min_width = (src).min_width, .min_height = (src).min_height, \
    .max_width = (src).max_width, .max_height = (src).max_height, \
    .opacity = (src).opacity

// Per-widget interaction-state fields.
// `disabled`: the widget skips active-state interaction (click/press/focus/drag)
// and the visual treatment is shifted by `theme->disabled_brightness` and
// `theme->disabled_opacity`. Hover arbitration is preserved (tooltip anchor).
// `take_focus`: the widget asks for the keyboard focus, once each time the
// option turns on (see WLX_INTERACT_TAKE_FOCUS, which its query has to carry).
#define WLX_WIDGET_STATE_FIELDS \
    bool disabled; /* [literal] */ \
    bool take_focus /* [literal] */

#define WLX_WIDGET_STATE_DEFAULTS \
    .disabled = false, .take_focus = false
#define WLX_WIDGET_STATE_COPY(src) \
    .disabled = (src).disabled, .take_focus = (src).take_focus

#define WLX_TEXT_TYPOGRAPHY_FIELDS \
    WLX_Font font; /* [Z] */ \
    int font_size; /* [Z] */ \
    WLX_Align content_align; /* [literal] */ \
    int spacing /* [literal] */

#define WLX_TEXT_TYPOGRAPHY_DEFAULTS \
    .font = WLX_FONT_DEFAULT, .font_size = 0, .content_align = WLX_LEFT, .spacing = 0
#define WLX_TEXT_TYPOGRAPHY_COPY(src) \
    .font = (src).font, .font_size = (src).font_size, \
    .content_align = (src).content_align, .spacing = (src).spacing

// Paragraph-wrap toggle: separated from WLX_TEXT_TYPOGRAPHY_FIELDS so widgets
// can opt in independently. Embed alongside the typography macro when the
// widget renders multi-line text; omit (e.g. on slider) when wrap is meaningless.
#define WLX_TEXT_WRAP_FIELDS \
    bool wrap /* [literal] */

#define WLX_TEXT_WRAP_DEFAULTS \
    .wrap = false

#define WLX_TEXT_COLOR_FIELDS \
    WLX_Color front_color; /* [Z] */ \
    WLX_Color back_color /* [Z] */

#define WLX_TEXT_COLOR_DEFAULTS \
    .front_color = {0}, .back_color = {0}
#define WLX_TEXT_COLOR_COPY(src) \
    .front_color = (src).front_color, .back_color = (src).back_color

#define WLX_BORDER_FIELDS \
    WLX_Color border_color; /* [Z] */ \
    float     border_width; /* [U] */ \
    float     roundness; /* [U] */ \
    float     corner_radius;   /* [Z] > 0 -> absolute px radius, overrides roundness; 0 -> unset */ \
    int       rounded_segments; /* [0 unset] */ \
    int       rounded_corners; /* [Z] WLX_CORNERS_* mask; 0 -> all corners rounded */ \
    WLX_Color border_color_top;    WLX_Color border_color_right; /* [Z] */ \
    WLX_Color border_color_bottom; WLX_Color border_color_left; /* [Z] */ \
    float     border_width_top;    float     border_width_right; /* [U] */ \
    float     border_width_bottom; float     border_width_left; /* [U] */ \
    WLX_SHADOW_FIELDS; \
    WLX_GLOW_FIELDS; \
    WLX_GRADIENT_FIELDS

#define WLX_BORDER_DEFAULTS \
    .border_color = {0}, .border_width = WLX_UNSET, \
    .roundness = WLX_UNSET, .corner_radius = 0, .rounded_segments = WLX_UNSET, \
    .rounded_corners = 0, \
    .border_color_top = {0}, .border_color_right = {0}, \
    .border_color_bottom = {0}, .border_color_left = {0}, \
    .border_width_top = WLX_UNSET, .border_width_right = WLX_UNSET, \
    .border_width_bottom = WLX_UNSET, .border_width_left = WLX_UNSET, \
    WLX_SHADOW_DEFAULTS, \
    WLX_GLOW_DEFAULTS, \
    WLX_GRADIENT_DEFAULTS
#define WLX_BORDER_COPY(src) \
    .border_color = (src).border_color, .border_width = (src).border_width, \
    .roundness = (src).roundness, .corner_radius = (src).corner_radius, \
    .rounded_segments = (src).rounded_segments, \
    .rounded_corners = (src).rounded_corners, \
    .border_color_top = (src).border_color_top, .border_color_right = (src).border_color_right, \
    .border_color_bottom = (src).border_color_bottom, .border_color_left = (src).border_color_left, \
    .border_width_top = (src).border_width_top, .border_width_right = (src).border_width_right, \
    .border_width_bottom = (src).border_width_bottom, .border_width_left = (src).border_width_left, \
    WLX_SHADOW_COPY(src), \
    WLX_GLOW_COPY(src), \
    WLX_GRADIENT_COPY(src)

// The stroke group: a border's colour, width and corners plus the soft
// effects, for a widget whose shape is fixed (a track, a thumb) and so
// takes no per-side border, corner radius, corner mask or gradient.
#define WLX_STROKE_FIELDS \
    WLX_Color border_color; /* [Z] */ \
    float     border_width; /* [U] */ \
    float     roundness; /* [U] */ \
    int       rounded_segments; /* [0 unset] */ \
    WLX_SHADOW_FIELDS; \
    WLX_GLOW_FIELDS

#define WLX_STROKE_DEFAULTS \
    .border_color = {0}, .border_width = WLX_UNSET, \
    .roundness = WLX_UNSET, .rounded_segments = WLX_UNSET, \
    WLX_SHADOW_DEFAULTS, \
    WLX_GLOW_DEFAULTS
#define WLX_STROKE_COPY(src) \
    .border_color = (src).border_color, .border_width = (src).border_width, \
    .roundness = (src).roundness, .rounded_segments = (src).rounded_segments, \
    WLX_SHADOW_COPY(src), \
    WLX_GLOW_COPY(src)

// ============================================================================
// Layout
//
// Linear, grid, auto and overlay layouts, slot styles, and the begin/end
// macros and option structs that open them.
// ============================================================================

typedef struct {
    WLX_LAYOUT_SLOT_FIELDS;
    const WLX_Slot_Size *sizes;  // [Z]
    WLX_CONTAINER_DECOR_FIELDS;
    WLX_SLOT_DECOR_FIELDS;
    // Scope ID: when non-NULL, scopes all descendants for the layout body.
    const char *id;  // [Z]
    // Clip: when true, children draw clipped to this layout's content rect.
    // A scissor is begun at layout begin (after the chrome is recorded) and
    // released at layout end. Container chrome is outside the clip; a child's
    // own glow/shadow is inside it. The clip rect also bounds the pointer: a
    // child's hit zone is intersected with it, as with a scroll panel
    // viewport. Defaults false.
    bool clip;  // [literal]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Layout_Opt;

typedef struct {
    size_t    row_span;  // [literal]
    size_t    col_span;  // [literal]
    WLX_Color back_color;  // [Z]
    WLX_Color border_color;  // [Z]
    float     border_width;  // [literal]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Slot_Style_Opt;

#define wlx_default_slot_style_opt(...) \
    (WLX_Slot_Style_Opt){ .from_defaults = true, .row_span = 1, .col_span = 1, \
        .back_color = {0}, .border_color = {0}, .border_width = 0, \
        __VA_ARGS__ }

typedef struct {
    WLX_LAYOUT_SLOT_FIELDS;
    const WLX_Slot_Size *row_sizes;  // [Z]
    const WLX_Slot_Size *col_sizes;  // [Z]
    WLX_CONTAINER_DECOR_FIELDS;
    WLX_SLOT_DECOR_FIELDS;
    // Scope ID: when non-NULL, scopes all descendants for the grid body.
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Grid_Opt;

#define wlx_default_grid_opt(...) \
    (WLX_Grid_Opt){ .from_defaults = true, \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        .row_sizes = NULL, .col_sizes = NULL, \
        WLX_CONTAINER_DECOR_DEFAULTS, \
        WLX_SLOT_DECOR_DEFAULTS, \
        __VA_ARGS__ \
    }

typedef struct {
    WLX_LAYOUT_SLOT_FIELDS;
    const WLX_Slot_Size *col_sizes;  // [Z]
    WLX_CONTAINER_DECOR_FIELDS;
    WLX_SLOT_DECOR_FIELDS;
    // Scope ID: when non-NULL, scopes all descendants for the grid body.
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Grid_Auto_Opt;

#define wlx_default_grid_auto_opt(...) \
    (WLX_Grid_Auto_Opt){ .from_defaults = true, \
        WLX_LAYOUT_SLOT_DEFAULTS, .col_sizes = NULL, \
        WLX_CONTAINER_DECOR_DEFAULTS, \
        WLX_SLOT_DECOR_DEFAULTS, \
        __VA_ARGS__ \
    }

#define wlx_default_layout_opt(...) \
    (WLX_Layout_Opt) { .from_defaults = true, \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        .sizes = NULL, \
        WLX_CONTAINER_DECOR_DEFAULTS, \
        WLX_SLOT_DECOR_DEFAULTS, \
        .clip = false, \
        __VA_ARGS__ \
    }

WLXDEF void wlx_layout_begin_impl(WLX_Context *ctx, size_t count, WLX_Orient orient, WLX_Layout_Opt opt,
                                   const char *file, int line);
#define wlx_layout_begin(ctx, count, orient, ...) \
    wlx_layout_begin_impl((ctx), (count), (orient), wlx_default_layout_opt(__VA_ARGS__), __FILE__, __LINE__)

// Options for wlx_overlay_begin. The overlay body is a linear layout of
// `count` slots rooted at an absolute window-space rect on the next layer.
typedef struct {
    const char *id;              // [Z] scope id for the overlay body
    const WLX_Slot_Size *sizes;  // [Z] per-slot sizes (NULL = equal split); CONTENT is unsupported here
    WLX_Orient orient;           // [literal] body orientation (default WLX_VERT)
    float gap;  // [gap]
    bool clip;                   // [literal] scissor body content to the rect (default true)
    WLX_Color back_color;        // [Z] panel fill ({0} = none)
    WLX_Color border_color;  // [Z]
    float border_width;  // [literal]
    float roundness;  // [literal]
    int rounded_segments;  // [0 unset]
    WLX_CONTENT_PADDING_FIELDS;  // body inset
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Overlay_Opt;

#define wlx_default_overlay_opt(...) \
    (WLX_Overlay_Opt) { .from_defaults = true, \
        .orient = WLX_VERT, \
        .clip = true, \
        WLX_CONTENT_PADDING_DEFAULTS, \
        __VA_ARGS__ \
    }

// Begin an overlay: an absolutely positioned subtree at a window-space rect,
// drawn on the next layer (over everything on lower layers this frame) and
// owning press/hover on top per the arbitration model. It consumes no parent
// slot and contributes nothing to parent content tracking. Close with
// wlx_overlay_end.
WLXDEF void wlx_overlay_begin_impl(WLX_Context *ctx, size_t count, WLX_Rect rect,
    WLX_Overlay_Opt opt, const char *file, int line);
#define wlx_overlay_begin(ctx, count, rect, ...) \
    wlx_overlay_begin_impl((ctx), (count), (rect), \
        wlx_default_overlay_opt(__VA_ARGS__), __FILE__, __LINE__)

WLXDEF void wlx_overlay_end(WLX_Context *ctx);

// Layout with auto-counted sizes - no manual count parameter needed.
// Pass WLX_SIZES(...) which expands to (count, sizes_ptr):
//
//   wlx_layout_begin_s(ctx, WLX_VERT,
//       WLX_SIZES(WLX_SLOT_PX(44), WLX_SLOT_FLEX(1), WLX_SLOT_PX(24)),
//       .padding = 4);
//
// Uses double-expansion so WLX_SIZES is expanded before argument counting.
#define wlx_layout_begin_s(ctx, orient, ...) \
    WLX_LAYOUT_BEGIN_S_EXPAND(ctx, orient, __VA_ARGS__)
#define WLX_LAYOUT_BEGIN_S_EXPAND(ctx, orient, count_val, sizes_ptr, ...) \
    wlx_layout_begin_impl((ctx), (count_val), (orient), \
        wlx_default_layout_opt(.sizes = (sizes_ptr), __VA_ARGS__), __FILE__, __LINE__)

WLXDEF void wlx_layout_begin_auto_impl(WLX_Context *ctx, WLX_Orient orient, float slot_px, WLX_Layout_Opt opt,
                                       const char *file, int line);
// Dynamic layout: slot count grows as children are added.
//   slot_px > 0  - fixed pixel size for every slot (height for `WLX_VERT`, width for `WLX_HORZ`).
//   slot_px = 0  - variable-size mode: each child must call `wlx_layout_auto_slot_px()` before it.
// Use two-pass counting for equal-division when count is unknown.
#define wlx_layout_begin_auto(ctx, orient, slot_px, ...) \
    wlx_layout_begin_auto_impl((ctx), (orient), (slot_px), wlx_default_layout_opt(__VA_ARGS__), __FILE__, __LINE__)

// Set the size for the *next* slot in the enclosing dynamic layout.
// Accepts any WLX_Slot_Size - PX, PCT, FLEX, FILL, CONTENT (with min/max).
// Non-PX types are resolved to pixels immediately:
//   PX      -> exact value
//   PCT     -> percentage of layout total
//   FILL    -> fraction of viewport
//   FLEX    -> all remaining space (greedy; last FLEX wins if multiple used)
//   AUTO    -> all remaining space (greedy, same as FLEX(1))
//   CONTENT -> uses size.value as pre-resolved px (0 if not set)
// Call immediately before the widget whose slot size you want to control.
WLXDEF void wlx_layout_auto_slot(WLX_Context *ctx, WLX_Slot_Size size);

// Convenience: set the next slot to a fixed pixel size.
// Equivalent to `wlx_layout_auto_slot(ctx, WLX_SLOT_PX(px))`.
WLXDEF void wlx_layout_auto_slot_px(WLX_Context *ctx, float px);

// Override the pixel height for the *next* row in the enclosing dynamic grid.
// Call this immediately before the first widget of the row whose height differs
// from the grid's default row_px.  The override is consumed and cleared
// automatically when the new row is created.
WLXDEF void wlx_grid_auto_row_px(WLX_Context *ctx, float px);

WLXDEF void wlx_grid_cell_impl(WLX_Context *ctx, int row, int col, WLX_Slot_Style_Opt opt,
                               const char *file, int line);
#define wlx_grid_cell(ctx, row, col, ...) \
    wlx_grid_cell_impl((ctx), (row), (col), wlx_default_slot_style_opt(__VA_ARGS__), __FILE__, __LINE__)

WLXDEF void wlx_slot_style_impl(WLX_Context *ctx, WLX_Slot_Style_Opt opt, const char *file, int line);
#define wlx_slot_style(ctx, ...) \
    wlx_slot_style_impl((ctx), wlx_default_slot_style_opt(__VA_ARGS__), __FILE__, __LINE__)

WLXDEF void wlx_layout_end(WLX_Context *ctx);

WLXDEF void wlx_grid_begin_impl(WLX_Context *ctx, size_t rows, size_t cols, WLX_Grid_Opt opt,
                                const char *file, int line);
#define wlx_grid_begin(ctx, rows, cols, ...) \
    wlx_grid_begin_impl((ctx), (rows), (cols), wlx_default_grid_opt(__VA_ARGS__), __FILE__, __LINE__)

WLXDEF void wlx_grid_begin_auto_impl(WLX_Context *ctx, size_t cols, float row_px, WLX_Grid_Auto_Opt opt,
                                     const char *file, int line);
#define wlx_grid_begin_auto(ctx, cols, row_px, ...) \
    wlx_grid_begin_auto_impl((ctx), (cols), (row_px), wlx_default_grid_auto_opt(__VA_ARGS__), __FILE__, __LINE__)

// Convenience: tile grid where column count is derived from tile width.
// Equivalent to computing cols = floor(available_width / tile_w), then
// calling `wlx_grid_begin_auto(ctx, cols, tile_h, ...)`.
WLXDEF void wlx_grid_begin_auto_tile_impl(WLX_Context *ctx, float tile_w, float tile_h, WLX_Grid_Auto_Opt opt,
                                          const char *file, int line);
#define wlx_grid_begin_auto_tile(ctx, tile_w, tile_h, ...) \
    wlx_grid_begin_auto_tile_impl((ctx), (tile_w), (tile_h), wlx_default_grid_auto_opt(__VA_ARGS__), __FILE__, __LINE__)

#define wlx_grid_end(ctx) wlx_layout_end(ctx)

// ============================================================================
// Widgets
//
// The generic widget and slot rect, then each widget's option struct,
// defaults macro and entry: label, button, checkbox, toggle, radio, slider,
// progress, separator, image, inputbox and textarea, scroll panel.
// ============================================================================

// wlx_widget is a decoration primitive: it draws a rect and exposes hover
// for tooltip anchoring but does not return a click/focus/active result.
// It therefore does not carry .disabled.
typedef struct {
    // Placement
    WLX_LAYOUT_SLOT_FIELDS;

    // Sizing
    WLX_WIDGET_SIZING_FIELDS;

    // Fill
    WLX_Color back_color;  // [Z]

    // Border
    WLX_BORDER_FIELDS;

    // Explicit string ID (NULL = auto from call-site)
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Widget_Opt;

#define wlx_default_widget_opt(...) \
    (WLX_Widget_Opt) { .from_defaults = true, \
        /* Placement */ \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        /* Sizing */ \
        WLX_WIDGET_SIZING_DEFAULTS, \
        /* Fill */ \
        .back_color = {0}, \
        /* Border */ \
        WLX_BORDER_DEFAULTS, \
        __VA_ARGS__ \
    }

WLXDEF void wlx_widget_impl(WLX_Context *ctx, WLX_Widget_Opt opt, const char *file, int line);
#define wlx_widget(ctx, ...) wlx_widget_impl((ctx), wlx_default_widget_opt(__VA_ARGS__), __FILE__, __LINE__)

// The next slot's rect, for drawing an application does itself: the slot is
// taken as a widget takes it (pos, span and the slot padding apply, and a
// size is reported to the parent layout), and nothing is drawn. width and
// height (Rule U) place a sized rect inside the slot as a widget's are
// placed, and are the size a CONTENT slot receives; in a CONTENT slot an
// unset one reports nothing, so the slot holds only what the caller gives.
typedef struct {
    WLX_LAYOUT_SLOT_FIELDS;
    float width;    // [U] WLX_UNSET: the slot's width
    float height;   // [U] WLX_UNSET: the slot's height
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Slot_Rect_Opt;

#define wlx_default_slot_rect_opt(...) \
    (WLX_Slot_Rect_Opt){ .from_defaults = true, \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        .width = WLX_UNSET, .height = WLX_UNSET, \
        __VA_ARGS__ \
    }

WLXDEF WLX_Rect wlx_slot_rect_impl(WLX_Context *ctx, WLX_Slot_Rect_Opt opt, const char *file, int line);
#define wlx_slot_rect(ctx, ...) \
    wlx_slot_rect_impl((ctx), wlx_default_slot_rect_opt(__VA_ARGS__), __FILE__, __LINE__)

// Divide a rect into `count` slots along `orient`, as a layout of the same
// slots divides its own: PX, PERCENT, FLEX and min / max resolve as there,
// with `gap` between slots (negative reads as 0). CONTENT and FILL resolve
// as FLEX(1), since there is no content to measure and no viewport;
// `sizes == NULL` divides equally. Boundaries land on whole units (a layout's
// at content scale 1). No context and no frame buffer: the rects go to the
// caller's `out` (count of them). Pure and safe to call any time; above
// WLX_OFFSET_STACK_LIMIT sized slots it takes one heap buffer, freed before
// it returns.
WLXDEF void wlx_rect_divide(WLX_Rect r, WLX_Orient orient, size_t count,
    const WLX_Slot_Size *sizes, float gap, WLX_Rect *out);

// Shared image public types. Used by image-capable widgets such as wlx_image,
// wlx_button, and wlx_label. STRETCH matches the raw draw_texture behavior;
// FIT preserves aspect with letterbox/pillarbox; FILL preserves aspect by
// cropping the source rect; NONE renders 1:1 pixels anchored by `align`.
typedef enum {
    WLX_IMAGE_SCALE_STRETCH = 0,
    WLX_IMAGE_SCALE_FIT,
    WLX_IMAGE_SCALE_FILL,
    WLX_IMAGE_SCALE_NONE,
} WLX_Image_Scale;

// Where an image sits relative to text inside an image-capable widget.
typedef enum {
    WLX_IMAGE_PLACEMENT_LEFT = 0,
    WLX_IMAGE_PLACEMENT_RIGHT,
    WLX_IMAGE_PLACEMENT_TOP,
    WLX_IMAGE_PLACEMENT_BOTTOM,
} WLX_Image_Placement;

// wlx_label is a non-interactive text widget: it exposes hover for tooltip
// anchoring but does not return a click/focus/active result. It therefore
// does not carry .disabled.
typedef struct {
    // Placement
    WLX_LAYOUT_SLOT_FIELDS;

    // Sizing
    WLX_WIDGET_SIZING_FIELDS;

    // Typography
    WLX_TEXT_TYPOGRAPHY_FIELDS;
    WLX_TEXT_WRAP_FIELDS;

    // Optional aggregate text style. When .style.font_size > 0 it overrides
    // the individual font / font_size / front_color / spacing fields.
    WLX_Text_Style       style;  // [Z]

    // Vertical centering basis for the text block. LINE_HEIGHT (the
    // default) centres the line box; FONT_SIZE pins centering to the
    // typographic em size for cross-backend cap-height parity.
    WLX_Vertical_Metric  vertical_metric;  // [literal]

    // Styles
    WLX_TEXT_COLOR_FIELDS;
    bool show_background;  // [literal]

    // Border
    WLX_BORDER_FIELDS;

    // Content padding: inset around text + image only. Chrome (background,
    // border) and the hit rect stay at the full widget rect. Defaults
    // resolve to 0 (no inset); pass
    // `.content_padding = WLX_PADDING_USE_THEME` to opt into the theme's
    // `padding` value.
    WLX_CONTENT_PADDING_FIELDS;

    // Optional image content. .texture = {0} means text-only.
    WLX_Texture         texture;  // [Z]
    WLX_Rect            texture_src;     // [Z] src.w <= 0 -> full texture
    WLX_Image_Scale     texture_scale;   // [literal] default WLX_IMAGE_SCALE_FIT
    WLX_Color           texture_tint;    // [Z] {0} -> WLX_WHITE
    WLX_Image_Placement image_placement; // [literal] default WLX_IMAGE_PLACEMENT_LEFT
    float               image_size;      // [Z] <= 0 -> automatic
    float               image_text_gap;  // [U] < 0 -> font-derived

    // Explicit string ID (NULL = auto from call-site)
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Label_Opt;

#define wlx_default_label_opt(...) \
    (WLX_Label_Opt) { .from_defaults = true, \
        /* Placement */ \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        /* Sizing */ \
        WLX_WIDGET_SIZING_DEFAULTS, \
        /* Typography */ \
        WLX_TEXT_TYPOGRAPHY_DEFAULTS, \
        .wrap = true, \
        .style = WLX_TEXT_STYLE_DEFAULT, \
        .vertical_metric = WLX_VMETRIC_LINE_HEIGHT, \
        /* Styles */ \
        WLX_TEXT_COLOR_DEFAULTS, \
        .show_background = false, \
        /* Border */ \
        WLX_BORDER_DEFAULTS, \
        /* Content padding */ \
        WLX_CONTENT_PADDING_DEFAULTS, \
        /* Image content (inert by default) */ \
        .texture = {0}, \
        .texture_src = {0}, \
        .texture_scale = WLX_IMAGE_SCALE_FIT, \
        .texture_tint = {0}, \
        .image_placement = WLX_IMAGE_PLACEMENT_LEFT, \
        .image_size = 0, \
        .image_text_gap = WLX_UNSET, \
        __VA_ARGS__ \
    }

WLXDEF void wlx_label_impl(WLX_Context *ctx, const char *text, WLX_Label_Opt opt, const char *file, int line);
#define wlx_label(ctx, text, ...) wlx_label_impl((ctx), (text), wlx_default_label_opt(__VA_ARGS__), __FILE__, __LINE__)

typedef struct {
    // Placement
    WLX_LAYOUT_SLOT_FIELDS;

    // Sizing
    WLX_WIDGET_SIZING_FIELDS;

    // State
    WLX_WIDGET_STATE_FIELDS;

    // Typography
    WLX_TEXT_TYPOGRAPHY_FIELDS;
    WLX_TEXT_WRAP_FIELDS;

    // Styles
    WLX_TEXT_COLOR_FIELDS;

    // Border
    WLX_BORDER_FIELDS;

    // Content padding: inset around text + image only. Chrome (background,
    // border) and the hit rect stay at the full widget rect. Defaults
    // resolve to 0 (no inset); pass
    // `.content_padding = WLX_PADDING_USE_THEME` to opt into the theme's
    // `padding` value.
    WLX_CONTENT_PADDING_FIELDS;

    // Optional image content. .texture = {0} means text-only.
    WLX_Texture         texture;  // [Z]
    WLX_Rect            texture_src;     // [Z] src.w <= 0 -> full texture
    WLX_Image_Scale     texture_scale;   // [literal] default WLX_IMAGE_SCALE_FIT
    WLX_Color           texture_tint;    // [Z] {0} -> WLX_WHITE
    WLX_Image_Placement image_placement; // [literal] default WLX_IMAGE_PLACEMENT_LEFT
    float               image_size;      // [Z] <= 0 -> automatic
    float               image_text_gap;  // [U] < 0 -> font-derived

    // Per-call hover override for the fill, mirroring wlx_toggle/wlx_radio/
    // wlx_slider. hover_brightness defaults to WLX_UNSET (use
    // theme->hover_brightness); a negative value darkens. hover_back_color
    // defaults to {0} (use the brightness path); when set it replaces the
    // fill while hovered.
    float     hover_brightness;  // [U signed]
    WLX_Color hover_back_color;  // [Z]

    // Explicit string ID (NULL = auto from call-site)
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Button_Opt;

#define wlx_default_button_opt(...) \
    (WLX_Button_Opt) { .from_defaults = true, \
        /* Placement */ \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        /* Sizing */ \
        WLX_WIDGET_SIZING_DEFAULTS, \
        /* State */ \
        WLX_WIDGET_STATE_DEFAULTS, \
        /* Typography */ \
        WLX_TEXT_TYPOGRAPHY_DEFAULTS, \
        .wrap = true, \
        /* Styles */ \
        WLX_TEXT_COLOR_DEFAULTS, \
        /* Border */ \
        WLX_BORDER_DEFAULTS, \
        /* Hover override (inert by default) */ \
        .hover_brightness = WLX_UNSET, \
        .hover_back_color = {0}, \
        /* Content padding */ \
        WLX_CONTENT_PADDING_DEFAULTS, \
        /* Image content (inert by default) */ \
        .texture = {0}, \
        .texture_src = {0}, \
        .texture_scale = WLX_IMAGE_SCALE_FIT, \
        .texture_tint = {0}, \
        .image_placement = WLX_IMAGE_PLACEMENT_LEFT, \
        .image_size = 0, \
        .image_text_gap = WLX_UNSET, \
        __VA_ARGS__ \
    }

WLXDEF bool wlx_button_impl(WLX_Context *ctx, const char *text, WLX_Button_Opt opt, const char *file, int line);
#define wlx_button(ctx, text, ...) wlx_button_impl((ctx), (text), wlx_default_button_opt(__VA_ARGS__), __FILE__, __LINE__)

typedef struct {
    // Placement
    WLX_LAYOUT_SLOT_FIELDS;

    // Sizing
    WLX_WIDGET_SIZING_FIELDS;

    // State
    WLX_WIDGET_STATE_FIELDS;

    // Typography
    WLX_TEXT_TYPOGRAPHY_FIELDS;
    WLX_TEXT_WRAP_FIELDS;

    // Styles
    WLX_TEXT_COLOR_FIELDS;
    bool full_slot_hit;  // [literal]
    WLX_BORDER_FIELDS;
    WLX_Color check_color;  // [Z]
    float     hover_brightness;   // [U signed] the box's hover tint; unset -> the theme's

    // Content padding: inset around the compound content (checkbox glyph +
    // label) only. Chrome and hit rect stay at the full widget rect.
    // Defaults resolve to 0; pass
    // `.content_padding = WLX_PADDING_USE_THEME` to opt into the theme's
    // `padding` value.
    WLX_CONTENT_PADDING_FIELDS;

    // Texture mode: active only when both tex_checked and tex_unchecked
    // are drawable. Each state has its own source rect and tint, matching
    // the image-capable label/button/image contract.
    //   tex_*_src  {0} -> full selected texture
    //   tex_*_tint {0} -> WLX_WHITE
    WLX_Texture tex_checked;  // [Z]
    WLX_Texture tex_unchecked;  // [Z]
    WLX_Rect    tex_checked_src;  // [Z]
    WLX_Rect    tex_unchecked_src;  // [Z]
    WLX_Color   tex_checked_tint;  // [Z]
    WLX_Color   tex_unchecked_tint;  // [Z]

    // Explicit string ID (NULL = auto from call-site)
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Checkbox_Opt;

#define wlx_default_checkbox_opt(...) \
    (WLX_Checkbox_Opt) { .from_defaults = true, \
        /* Placement */ \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        /* Sizing */ \
        WLX_WIDGET_SIZING_DEFAULTS, \
        /* State */ \
        WLX_WIDGET_STATE_DEFAULTS, \
        /* Typography */ \
        WLX_TEXT_TYPOGRAPHY_DEFAULTS, \
        WLX_TEXT_WRAP_DEFAULTS, \
        /* Styles */ \
        WLX_TEXT_COLOR_DEFAULTS, \
        .full_slot_hit = true, \
        WLX_BORDER_DEFAULTS, \
        .check_color = {0}, \
        .hover_brightness = WLX_UNSET, \
        /* Content padding */ \
        WLX_CONTENT_PADDING_DEFAULTS, \
        .tex_checked_src = {0}, \
        .tex_unchecked_src = {0}, \
        .tex_checked_tint = {0}, \
        .tex_unchecked_tint = {0}, \
        __VA_ARGS__ \
    }

WLXDEF bool wlx_checkbox_impl(WLX_Context *ctx, const char *text, bool *checked, WLX_Checkbox_Opt opt, const char *file, int line);
#define wlx_checkbox(ctx, text, checked, ...) wlx_checkbox_impl((ctx), (text), (checked), wlx_default_checkbox_opt(__VA_ARGS__), __FILE__, __LINE__)

typedef struct {
    WLX_LAYOUT_SLOT_FIELDS;
    WLX_WIDGET_SIZING_FIELDS;
    WLX_WIDGET_STATE_FIELDS;
    WLX_TEXT_TYPOGRAPHY_FIELDS;
    WLX_TEXT_WRAP_FIELDS;
    WLX_Color front_color;   // [Z] the label; {0} -> theme foreground

    WLX_Color track_color;  // [Z]
    WLX_Color track_active_color;  // [Z]
    WLX_Color thumb_color;  // [Z]
    float     hover_brightness;  // [U signed]
    // The track's border and corners; the thumb takes the same roundness.
    // An unset roundness is 1.0 (a pill), not the theme's.
    WLX_STROKE_FIELDS;

    // Content padding: inset around the compound content (track + label).
    // Chrome and the click/hover hit rect stay at the full widget rect.
    // Defaults resolve to 0; pass
    // `.content_padding = WLX_PADDING_USE_THEME` for the theme value.
    WLX_CONTENT_PADDING_FIELDS;

    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Toggle_Opt;

#define wlx_default_toggle_opt(...) \
    (WLX_Toggle_Opt) { .from_defaults = true, \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        WLX_WIDGET_SIZING_DEFAULTS, \
        WLX_WIDGET_STATE_DEFAULTS, \
        WLX_TEXT_TYPOGRAPHY_DEFAULTS, \
        WLX_TEXT_WRAP_DEFAULTS, \
        .front_color = {0}, \
        .track_color = {0}, \
        .track_active_color = {0}, \
        .thumb_color = {0}, \
        .hover_brightness = WLX_UNSET, \
        WLX_STROKE_DEFAULTS, \
        /* Content padding */ \
        WLX_CONTENT_PADDING_DEFAULTS, \
        __VA_ARGS__ \
    }

WLXDEF bool wlx_toggle_impl(WLX_Context *ctx, const char *label, bool *value, WLX_Toggle_Opt opt, const char *file, int line);
#define wlx_toggle(ctx, label, value, ...) wlx_toggle_impl((ctx), (label), (value), wlx_default_toggle_opt(__VA_ARGS__), __FILE__, __LINE__)

typedef struct {
    WLX_LAYOUT_SLOT_FIELDS;
    WLX_WIDGET_SIZING_FIELDS;
    WLX_WIDGET_STATE_FIELDS;
    WLX_TEXT_TYPOGRAPHY_FIELDS;
    WLX_TEXT_WRAP_FIELDS;
    WLX_Color front_color;   // [Z] the label; {0} -> the theme's radio label colour

    WLX_Color ring_color;  // [Z]
    WLX_Color fill_color;  // [Z]
    float     ring_border_width;  // [U]
    float     hover_brightness;  // [U signed]

    // Content padding: inset around the compound content (ring + label).
    // Chrome and the click/hover hit rect stay at the full widget rect.
    // Defaults resolve to 0; pass
    // `.content_padding = WLX_PADDING_USE_THEME` for the theme value.
    WLX_CONTENT_PADDING_FIELDS;

    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Radio_Opt;

#define wlx_default_radio_opt(...) \
    (WLX_Radio_Opt) { .from_defaults = true, \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        WLX_WIDGET_SIZING_DEFAULTS, \
        WLX_WIDGET_STATE_DEFAULTS, \
        WLX_TEXT_TYPOGRAPHY_DEFAULTS, \
        WLX_TEXT_WRAP_DEFAULTS, \
        .front_color = {0}, \
        .ring_color = {0}, \
        .fill_color = {0}, \
        .ring_border_width = WLX_UNSET, \
        .hover_brightness = WLX_UNSET, \
        /* Content padding */ \
        WLX_CONTENT_PADDING_DEFAULTS, \
        __VA_ARGS__ \
    }

WLXDEF bool wlx_radio_impl(WLX_Context *ctx, const char *label, int *active, int index, WLX_Radio_Opt opt, const char *file, int line);
#define wlx_radio(ctx, label, active, index, ...) wlx_radio_impl((ctx), (label), (active), (index), wlx_default_radio_opt(__VA_ARGS__), __FILE__, __LINE__)

typedef struct {
    // Placement
    WLX_LAYOUT_SLOT_FIELDS;

    // Sizing
    WLX_WIDGET_SIZING_FIELDS;

    // State
    WLX_WIDGET_STATE_FIELDS;

    // Typography (no wrap: slider renders single-line label + value text)
    WLX_TEXT_TYPOGRAPHY_FIELDS;
    // Show the numeric value readout next to the track (the label text
    // always shows).
    bool show_value;  // [literal]

    // Styles
    WLX_Color track_color;  // [Z]
    WLX_Color thumb_color;  // [Z]
    WLX_Color label_color;  // [Z]
    float track_height;   // [Z] height of the track bar
    float thumb_width;    // [Z] width of the thumb handle; also its default visual height
    float hover_brightness;  // [U signed]
    float thumb_hover_brightness;  // [U signed]
    float fill_inactive_brightness;  // [literal]
    float min_value;  // [literal]
    float max_value;  // [literal]
    // The keys' step while the slider holds the focus ring (arrows move one
    // step, PageUp/PageDown ten). <= 0 -> (max_value - min_value) / 100.
    // Dragging stays continuous.
    float step;  // [Z]

    // The track's border and corners
    WLX_STROKE_FIELDS;

    // Content padding: inset around the label / track / value content. Slot
    // contribution and the track-region hit rect are derived from the inset
    // rect, so a padded slider stays interactive only inside the inset.
    // Defaults resolve to 0; pass
    // `.content_padding = WLX_PADDING_USE_THEME` for the theme value.
    WLX_CONTENT_PADDING_FIELDS;

    // Explicit string ID (NULL = auto from call-site)
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Slider_Opt;

#define wlx_default_slider_opt(...) \
    (WLX_Slider_Opt) { .from_defaults = true, \
        /* Placement */ \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        /* Sizing */ \
        WLX_WIDGET_SIZING_DEFAULTS, \
        /* State */ \
        WLX_WIDGET_STATE_DEFAULTS, \
        /* Typography */ \
        WLX_TEXT_TYPOGRAPHY_DEFAULTS, \
        .show_value = true, \
        /* Styles */ \
        .track_color = {0}, \
        .thumb_color = {0}, \
        .label_color = {0}, \
        .track_height = 0, \
        .thumb_width = 0, \
        .hover_brightness = WLX_UNSET, \
        .thumb_hover_brightness = WLX_UNSET, \
        .fill_inactive_brightness = -0.3f, \
        .min_value = 0.0f, \
        .max_value = 1.0f, \
        .step = 0.0f, \
        /* Border */ \
        WLX_STROKE_DEFAULTS, \
        /* Content padding */ \
        WLX_CONTENT_PADDING_DEFAULTS, \
        __VA_ARGS__ \
    }

WLXDEF bool wlx_slider_impl(WLX_Context *ctx, const char *label, float *value, WLX_Slider_Opt opt, const char *file, int line);
#define wlx_slider(ctx, label, value, ...) wlx_slider_impl((ctx), (label), (value), wlx_default_slider_opt(__VA_ARGS__), __FILE__, __LINE__)

typedef struct {
    WLX_LAYOUT_SLOT_FIELDS;
    WLX_WIDGET_SIZING_FIELDS;

    WLX_Color track_color;  // [Z]
    WLX_Color fill_color;  // [Z]
    float     track_height;       // [Z] 0 -> the content rect's height; clamped to it
    int       segments;           // [literal] 0 -> one continuous bar; > 0 -> discrete cells
    float     segment_gap;        // [Z] px gap between cells; <= 0 -> theme default
    WLX_BORDER_FIELDS;

    // Content padding: inset around the track. Slot contribution stays
    // unchanged. Defaults resolve to 0; pass
    // `.content_padding = WLX_PADDING_USE_THEME` for the theme value.
    WLX_CONTENT_PADDING_FIELDS;

    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Progress_Opt;

#define wlx_default_progress_opt(...) \
    (WLX_Progress_Opt) { .from_defaults = true, \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        WLX_WIDGET_SIZING_DEFAULTS, \
        .track_color = {0}, \
        .fill_color = {0}, \
        .track_height = 0, \
        .segments = 0, \
        .segment_gap = 0, \
        WLX_BORDER_DEFAULTS, \
        /* Content padding */ \
        WLX_CONTENT_PADDING_DEFAULTS, \
        __VA_ARGS__ \
    }

WLXDEF void wlx_progress_impl(WLX_Context *ctx, float value, WLX_Progress_Opt opt, const char *file, int line);
#define wlx_progress(ctx, value, ...) wlx_progress_impl((ctx), (value), wlx_default_progress_opt(__VA_ARGS__), __FILE__, __LINE__)

typedef struct {
    WLX_LAYOUT_SLOT_FIELDS;
    WLX_WIDGET_SIZING_FIELDS;
    // Line color
    WLX_Color back_color;  // [Z]
    float     thickness;  // [literal]
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Separator_Opt;

#define wlx_default_separator_opt(...) \
    (WLX_Separator_Opt) { .from_defaults = true, \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        WLX_WIDGET_SIZING_DEFAULTS, \
        .back_color = {0}, \
        .thickness = 1.0f, \
        __VA_ARGS__ \
    }

WLXDEF void wlx_separator_impl(WLX_Context *ctx, WLX_Separator_Opt opt, const char *file, int line);
#define wlx_separator(ctx, ...) wlx_separator_impl((ctx), wlx_default_separator_opt(__VA_ARGS__), __FILE__, __LINE__)

typedef struct {
    WLX_LAYOUT_SLOT_FIELDS;
    WLX_WIDGET_SIZING_FIELDS;

    WLX_Image_Scale scale;   // [literal] default WLX_IMAGE_SCALE_STRETCH
    // Positions/crops the image inside the widget rect; default WLX_CENTER.
    WLX_Align content_align;  // [literal]
    WLX_Color       tint;    // [Z] {0} -> WLX_WHITE
    WLX_Rect        src;     // [Z] src.w <= 0 -> full texture

    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Image_Opt;

#define wlx_default_image_opt(...) \
    (WLX_Image_Opt) { .from_defaults = true, \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        WLX_WIDGET_SIZING_DEFAULTS, \
        .scale = WLX_IMAGE_SCALE_STRETCH, \
        .content_align = WLX_CENTER, \
        .tint  = {0}, \
        .src   = {0}, \
        __VA_ARGS__ \
    }

WLXDEF void wlx_image_impl(WLX_Context *ctx, WLX_Texture texture, WLX_Image_Opt opt, const char *file, int line);
#define wlx_image(ctx, texture, ...) \
    wlx_image_impl((ctx), (texture), wlx_default_image_opt(__VA_ARGS__), __FILE__, __LINE__)

typedef struct {
    // Placement
    WLX_LAYOUT_SLOT_FIELDS;

    // Sizing
    WLX_WIDGET_SIZING_FIELDS;
    WLX_CONTENT_PADDING_FIELDS;       // outer gutter around label/input rect (default: 10)

    // State
    WLX_WIDGET_STATE_FIELDS;

    // Typography. .wrap wraps the body into field-wide rows; it applies to a
    // multiline field only (a single-line or password field is one row and
    // ignores it). .label_wrap wraps the leading label. Both default off;
    // wlx_textarea presets both on.
    WLX_TEXT_TYPOGRAPHY_FIELDS;
    WLX_TEXT_WRAP_FIELDS;
    bool label_wrap;  // [literal]

    // Styles
    WLX_TEXT_COLOR_FIELDS;
    WLX_BORDER_FIELDS;
    WLX_Color border_focus_color;  // [Z]
    WLX_Color cursor_color;  // [Z]
    WLX_Color selection_color;   // [Z] {0} -> theme->input.selection

    // Optional icon rendered INSIDE the field frame, on the leading or
    // trailing interior edge. .texture = {0} means text-only (inert; existing
    // callers are unaffected). The reserved icon band insets the text and
    // caret so they never overlap the glyph.
    //   texture_src   w/h <= 0 -> full texture
    //   texture_tint  {0}      -> WLX_WHITE
    //   image_placement        -> WLX_IMAGE_PLACEMENT_LEFT (default) or RIGHT;
    //                             TOP/BOTTOM are treated as LEFT (a single-line
    //                             field has no vertical band).
    //   image_size    <= 0     -> auto from font_size, clamped to field interior
    //   image_text_gap < 0     -> font-derived (font_size * 0.5)
    WLX_Texture         texture;  // [Z]
    WLX_Rect            texture_src;  // [Z]
    WLX_Color           texture_tint;  // [Z]
    WLX_Image_Placement image_placement;  // [literal]
    float               image_size;  // [Z]
    float               image_text_gap;  // [U]

    // Optional out-param: receives this frame's focus state. NULL = not
    // reported.
    bool *out_focused;  // [Z]

    // Password mode: renders one mask character per text unit (grapheme
    // cluster) while the buffer keeps the plaintext. Forces single-line (wrap off) and
    // suppresses copy/cut so the plaintext cannot leave the field.
    bool password;  // [literal]

    // Read-only mode: the field stays focusable, selectable, and copyable,
    // but every mutation (typing, delete, cut, paste) is rejected. Distinct
    // from .disabled: no interaction lockout and no dimmed rendering.
    bool read_only;  // [literal]

    // Multiline mode: Enter inserts a newline at the caret and keeps focus;
    // Escape or a click elsewhere blurs. Excluded by .password (masked
    // fields are always single-line). Composes with .read_only: the field
    // keeps focus on Enter but the insert is rejected.
    bool multiline;  // [literal]

    // Multiline scrollbar: draw a draggable vertical scrollbar while the
    // content overflows the field (multiline only; inert otherwise).
    // false keeps wheel and caret-follow scrolling without the affordance.
    bool show_scrollbar;  // [literal]

    // External-mutation guard: bump after mutating the buffer outside the
    // widget (same length included); the widget drops its undo history when
    // the revision or the buffer length changes.
    uint32_t revision;  // [literal]

    // Explicit string ID (NULL = auto from call-site)
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Inputbox_Opt;

#define wlx_default_inputbox_opt(...) \
    (WLX_Inputbox_Opt) { .from_defaults = true, \
        /* Placement */ \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        /* Sizing */ \
        WLX_WIDGET_SIZING_DEFAULTS, \
        WLX_CONTENT_PADDING_DEFAULTS, \
        /* State */ \
        WLX_WIDGET_STATE_DEFAULTS, \
        /* Typography */ \
        WLX_TEXT_TYPOGRAPHY_DEFAULTS, \
        WLX_TEXT_WRAP_DEFAULTS, \
        .label_wrap = false, \
        /* Styles */ \
        WLX_TEXT_COLOR_DEFAULTS, \
        WLX_BORDER_DEFAULTS, \
        .border_focus_color = {0}, \
        .cursor_color = {0}, \
        .selection_color = {0}, \
        /* Icon content (inert by default) */ \
        .texture = {0}, \
        .texture_src = {0}, \
        .texture_tint = {0}, \
        .image_placement = WLX_IMAGE_PLACEMENT_LEFT, \
        .image_size = 0, \
        .image_text_gap = WLX_UNSET, \
        .out_focused = NULL, \
        .password = false, \
        .read_only = false, \
        .multiline = false, \
        .show_scrollbar = true, \
        .revision = 0, \
        __VA_ARGS__ \
    }

WLXDEF bool wlx_inputbox_impl(WLX_Context *ctx, const char *label, char *buffer, size_t buffer_size, WLX_Inputbox_Opt opt, const char *file, int line);
#define wlx_inputbox(ctx, label, buffer, buffer_size, ...) wlx_inputbox_impl((ctx), (label), (buffer), (buffer_size), wlx_default_inputbox_opt(__VA_ARGS__), __FILE__, __LINE__)

// Multiline sugar over wlx_inputbox: presets .multiline, body and label
// wrapping, and a top-left text anchor (the natural reading origin for a tall
// note field); the presets sit before the caller's options so any of them can
// still be overridden.
#define wlx_textarea(ctx, label, buffer, buffer_size, ...) \
    wlx_inputbox_impl((ctx), (label), (buffer), (buffer_size), \
        wlx_default_inputbox_opt(.multiline = true, .wrap = true, .label_wrap = true, \
            .content_align = WLX_TOP_LEFT, __VA_ARGS__), __FILE__, __LINE__)

typedef struct {
    // Placement
    WLX_LAYOUT_SLOT_FIELDS;

    // Sizing
    WLX_WIDGET_SIZING_FIELDS;

    // Styles
    WLX_Color back_color;  // [Z]
    bool transparent_background; // [literal] true -> draw no panel fill; let the container show through
    WLX_Color scrollbar_color;  // [Z]
    float scrollbar_hover_brightness;  // [U signed]
    float scrollbar_width;  // [U]
    float wheel_scroll_speed;  // [0 unset]
    bool show_scrollbar;  // [literal]

    // Border
    WLX_BORDER_FIELDS;

    // Explicit string ID (NULL = auto from call-site)
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Scroll_Panel_Opt;

// Wheel-scroll units per delta unit: the scroll panel's default
// .wheel_scroll_speed, and the speed the multiline inputbox and the editor
// use, so all three feel identical under the same wheel.
#define WLX_WHEEL_SCROLL_SPEED 20.0f

#define wlx_default_scroll_panel_opt(...) \
    (WLX_Scroll_Panel_Opt) { .from_defaults = true, \
        /* Placement */ \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        /* Sizing */ \
        WLX_WIDGET_SIZING_DEFAULTS, \
        /* Styles */ \
        .back_color = {0}, \
        .transparent_background = false, \
        .scrollbar_color = {0}, \
        .scrollbar_hover_brightness = WLX_UNSET, \
        .scrollbar_width = WLX_UNSET, \
        .wheel_scroll_speed = WLX_WHEEL_SCROLL_SPEED, \
        .show_scrollbar = true, \
        /* Border */ \
        WLX_BORDER_DEFAULTS, \
        __VA_ARGS__ \
    }

// content_height sentinel: measure the content during the frame instead of
// passing a fixed pixel height.
#define WLX_SCROLL_AUTO_HEIGHT (-1.0f)

WLXDEF void wlx_scroll_panel_begin_impl(WLX_Context *ctx, float content_height, WLX_Scroll_Panel_Opt opt, const char *file, int line);
#define wlx_scroll_panel_begin(ctx, content_height, ...) wlx_scroll_panel_begin_impl((ctx), (content_height), wlx_default_scroll_panel_opt(__VA_ARGS__), __FILE__, __LINE__)
WLXDEF void wlx_scroll_panel_end(WLX_Context *ctx);

// ============================================================================
// Popups
//
// Widgets drawn on overlay layers: dropdown, tooltip, menu and submenu, menu
// button.
// ============================================================================

// Options for wlx_dropdown. The closed face styles like a button; the
// list_* fields style the overlay row list anchored below the face.
typedef struct {
    // Placement
    WLX_LAYOUT_SLOT_FIELDS;

    // Sizing
    WLX_WIDGET_SIZING_FIELDS;

    // State
    WLX_WIDGET_STATE_FIELDS;

    // Typography (face and rows; rows never wrap)
    WLX_TEXT_TYPOGRAPHY_FIELDS;

    // Styles
    WLX_TEXT_COLOR_FIELDS;

    // Border
    WLX_BORDER_FIELDS;

    // Hover override (inert by default), face and rows
    float     hover_brightness;  // [U signed]
    WLX_Color hover_back_color;  // [Z]

    // Content padding (face text inset; rows inherit)
    WLX_CONTENT_PADDING_FIELDS;

    // List
    float row_height;             // [Z] <= 0 -> font_size + 12
    float max_list_height;        // [Z] <= 0 -> WLX_DROPDOWN_MAX_LIST_HEIGHT
    WLX_Color list_back_color;    // [Z] {0} -> theme background
    WLX_Color list_border_color;  // [Z] {0} -> face border color
    float list_border_width;      // [U] < 0 -> face border width

    // Explicit string ID (NULL = auto from call-site)
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Dropdown_Opt;

#define wlx_default_dropdown_opt(...) \
    (WLX_Dropdown_Opt) { .from_defaults = true, \
        /* Placement */ \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        /* Sizing */ \
        WLX_WIDGET_SIZING_DEFAULTS, \
        /* State */ \
        WLX_WIDGET_STATE_DEFAULTS, \
        /* Typography */ \
        WLX_TEXT_TYPOGRAPHY_DEFAULTS, \
        /* Styles */ \
        WLX_TEXT_COLOR_DEFAULTS, \
        /* Border */ \
        WLX_BORDER_DEFAULTS, \
        /* Hover override (inert by default) */ \
        .hover_brightness = WLX_UNSET, \
        .hover_back_color = {0}, \
        /* Content padding */ \
        WLX_CONTENT_PADDING_DEFAULTS, \
        /* List */ \
        .row_height = 0, \
        .max_list_height = 0, \
        .list_back_color = {0}, \
        .list_border_color = {0}, \
        .list_border_width = WLX_UNSET, \
        __VA_ARGS__ \
    }

// Closed-face dropdown. The face shows options[*selected] (or `label` when
// *selected is out of range); clicking it toggles an overlay list anchored
// below at face width, capped at max_list_height and scrollable beyond it.
// Choosing an option writes *selected, closes, and returns true. The list
// closes on Escape or on a press whose owner lies outside the dropdown.
WLXDEF bool wlx_dropdown_impl(WLX_Context *ctx, const char *label,
    int *selected, const char **options, size_t count,
    WLX_Dropdown_Opt opt, const char *file, int line);
#define wlx_dropdown(ctx, label, selected, options, count, ...) \
    wlx_dropdown_impl((ctx), (label), (selected), (options), (count), \
        wlx_default_dropdown_opt(__VA_ARGS__), __FILE__, __LINE__)

// Options for wlx_tooltip_for. The tip is a single-line label on the next
// layer; it draws only and never takes part in input.
typedef struct {
    float delay;      // [U] seconds of hover before showing; WLX_UNSET -> 0.5
    float offset_x;   // [literal] tip origin relative to the pointer
    float offset_y;  // [literal]

    // Content padding around the tip text. Unset resolves to
    // WLX_TOOLTIP_CONTENT_PADDING.
    WLX_CONTENT_PADDING_FIELDS;

    // Typography (the tip text is laid out by the tooltip itself, so it
    // takes no alignment)
    WLX_Font font;           // [Z] 0 -> theme font
    int font_size;           // [Z] 0 -> theme font size
    int spacing;             // [literal] extra tracking; 0 -> the font's own

    // Styles
    WLX_Color front_color;   // [Z] {0} -> theme foreground
    WLX_Color back_color;    // [Z] {0} -> theme background
    WLX_Color border_color;  // [Z] {0} -> theme border
    float border_width;      // [U] < 0 -> theme border width
    float roundness;         // [U] < 0 -> theme roundness
    int rounded_segments;  // [0 unset]

    // Explicit string ID (NULL = auto from call-site)
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Tooltip_Opt;

#define wlx_default_tooltip_opt(...) \
    (WLX_Tooltip_Opt) { .from_defaults = true, \
        .delay = WLX_UNSET, \
        .offset_x = 12, \
        .offset_y = 18, \
        WLX_CONTENT_PADDING_DEFAULTS, \
        .font = WLX_FONT_DEFAULT, .font_size = 0, .spacing = 0, \
        .front_color = {0}, \
        .back_color = {0}, \
        .border_color = {0}, \
        .border_width = WLX_UNSET, \
        .roundness = WLX_UNSET, \
        .rounded_segments = WLX_UNSET, \
        __VA_ARGS__ \
    }

// Pointer-anchored tooltip for an anchor rect. While the pointer rests over
// the anchor (on the anchor's layer, button up), a per-id timer accumulates
// frame time; past the delay the tip draws near the pointer on the next
// layer, clamped to the window. Draw-only: it appends no interaction
// candidates, so it can never steal hover or the press. Returns whether the
// tip is showing this frame.
WLXDEF bool wlx_tooltip_for_impl(WLX_Context *ctx, WLX_Rect anchor,
    const char *text, WLX_Tooltip_Opt opt, const char *file, int line);
#define wlx_tooltip_for(ctx, anchor, text, ...) \
    wlx_tooltip_for_impl((ctx), (anchor), (text), \
        wlx_default_tooltip_opt(__VA_ARGS__), __FILE__, __LINE__)

// Options for wlx_menu_begin. Rows style like flat buttons on the menu's
// back_color; the menu panel chrome takes the border fields.
typedef struct {
    float width;         // [U] WLX_UNSET -> 180
    float row_height;    // [Z] <= 0 -> font_size + 12
    float item_padding;  // [U] left/right text inset on rows; < 0 -> 8

    // Typography (rows never wrap)
    WLX_TEXT_TYPOGRAPHY_FIELDS;

    // Styles
    WLX_Color front_color;   // [Z] {0} -> theme foreground
    WLX_Color back_color;    // [Z] {0} -> theme background
    WLX_Color border_color;  // [Z] {0} -> theme border
    float border_width;      // [U] < 0 -> theme border width
    float roundness;         // [U] < 0 -> theme roundness
    int rounded_segments;  // [0 unset]

    // Hover override for rows (inert by default)
    float     hover_brightness;  // [U signed]
    WLX_Color hover_back_color;  // [Z]

    // Explicit string ID (NULL = auto from call-site)
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Menu_Opt;

#define wlx_default_menu_opt(...) \
    (WLX_Menu_Opt) { .from_defaults = true, \
        .width = WLX_UNSET, \
        .row_height = 0, \
        .item_padding = WLX_UNSET, \
        WLX_TEXT_TYPOGRAPHY_DEFAULTS, \
        .front_color = {0}, \
        .back_color = {0}, \
        .border_color = {0}, \
        .border_width = WLX_UNSET, \
        .roundness = WLX_UNSET, \
        .rounded_segments = WLX_UNSET, \
        .hover_brightness = WLX_UNSET, \
        .hover_back_color = {0}, \
        __VA_ARGS__ \
    }

// Options for wlx_menu_item.
typedef struct {
    WLX_WIDGET_STATE_FIELDS;
    WLX_Color front_color;   // [Z] {0} -> menu front_color
    bool keep_open;          // [literal] clicking does not close the menu (submenu triggers, checkable items)
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Menu_Item_Opt;

#define wlx_default_menu_item_opt(...) \
    (WLX_Menu_Item_Opt) { .from_defaults = true, \
        WLX_WIDGET_STATE_DEFAULTS, \
        .front_color = {0}, \
        .keep_open = false, \
        __VA_ARGS__ \
    }

// Point-anchored overlay menu. Opening is caller-triggered: any caller
// event sets *open, and wlx_menu_begin builds the menu while it stays true.
// Returns whether the menu is open - add items and call wlx_menu_end ONLY
// when it returned true:
//
//   if (wlx_menu_begin(&ctx, &open, x, y)) {
//       if (wlx_menu_item(&ctx, "Copy"))  { ... }
//       if (wlx_menu_item(&ctx, "Paste")) { ... }
//       wlx_menu_end(&ctx);
//   }
//
// An item click, Escape, or a press whose owner lies outside the menu
// clears *open. One nested wlx_menu_begin inside the body opens a submenu
// on the next layer. The chrome height follows the previous frame's item
// count (one-frame adaptation on first open or item changes).
WLXDEF bool wlx_menu_begin_impl(WLX_Context *ctx, bool *open, float x, float y,
    WLX_Menu_Opt opt, const char *file, int line);
#define wlx_menu_begin(ctx, open, x, y, ...) \
    wlx_menu_begin_impl((ctx), (open), (x), (y), \
        wlx_default_menu_opt(__VA_ARGS__), __FILE__, __LINE__)

// One menu row; returns true when clicked, which also dismisses the whole
// open menu chain at the wlx_menu_end calls (a .keep_open item does not
// close anything). Loop-generated items need wlx_push_id like any widget.
WLXDEF bool wlx_menu_item_impl(WLX_Context *ctx, const char *text,
    WLX_Menu_Item_Opt opt, const char *file, int line);
#define wlx_menu_item(ctx, text, ...) \
    wlx_menu_item_impl((ctx), (text), \
        wlx_default_menu_item_opt(__VA_ARGS__), __FILE__, __LINE__)

WLXDEF void wlx_menu_end(WLX_Context *ctx);

// Options for wlx_menu_button_begin. The face styles like a button (the
// shared `width` sizing field is the face's); the list_* fields style the
// menu list anchored below it, `list_width` its width (unset -> the face's
// resolved width; 0 is a zero-width list).
typedef struct {
    // Placement
    WLX_LAYOUT_SLOT_FIELDS;

    // Sizing
    WLX_WIDGET_SIZING_FIELDS;

    // State
    WLX_WIDGET_STATE_FIELDS;

    // Typography (face and items; items never wrap)
    WLX_TEXT_TYPOGRAPHY_FIELDS;

    // Styles
    WLX_TEXT_COLOR_FIELDS;

    // Border
    WLX_BORDER_FIELDS;

    // Hover override (inert by default), face and items
    float     hover_brightness;  // [U signed]
    WLX_Color hover_back_color;  // [Z]

    // Content padding (face text inset)
    WLX_CONTENT_PADDING_FIELDS;

    // List
    float list_width;             // [U] < 0 (WLX_UNSET) -> face width
    float row_height;             // [Z] <= 0 -> font_size + 12
    float item_padding;           // [U] item text left/right inset; < 0 -> 8
    WLX_Color list_back_color;    // [Z] {0} -> theme background
    WLX_Color list_border_color;  // [Z] {0} -> face border color
    float list_border_width;      // [U] < 0 -> face border width

    // Explicit string ID (NULL = auto from call-site)
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Menu_Button_Opt;

#define wlx_default_menu_button_opt(...) \
    (WLX_Menu_Button_Opt) { .from_defaults = true, \
        /* Placement */ \
        WLX_LAYOUT_SLOT_DEFAULTS, \
        /* Sizing */ \
        WLX_WIDGET_SIZING_DEFAULTS, \
        /* State */ \
        WLX_WIDGET_STATE_DEFAULTS, \
        /* Typography */ \
        WLX_TEXT_TYPOGRAPHY_DEFAULTS, \
        /* Styles */ \
        WLX_TEXT_COLOR_DEFAULTS, \
        /* Border */ \
        WLX_BORDER_DEFAULTS, \
        /* Hover override (inert by default) */ \
        .hover_brightness = WLX_UNSET, \
        .hover_back_color = {0}, \
        /* Content padding */ \
        WLX_CONTENT_PADDING_DEFAULTS, \
        /* List */ \
        .list_width = WLX_UNSET, \
        .row_height = 0, \
        .item_padding = WLX_UNSET, \
        .list_back_color = {0}, \
        .list_border_color = {0}, \
        .list_border_width = WLX_UNSET, \
        __VA_ARGS__ \
    }

// Button-anchored menu: a face button (drawn every frame, consuming a
// layout slot) that toggles *open like a dropdown face - the first click
// opens, the second closes, with no outside-press fight because the face
// belongs to the menu's press scope. The list anchors below the face.
// Body contract matches wlx_menu_begin: add items and call wlx_menu_end
// ONLY when it returned true. Use this for menu-bar / toolbar menus;
// wlx_menu_begin stays the point-anchored entry for context menus and
// submenus, where reopening at a new position on the summoning press is
// the intended behavior.
WLXDEF bool wlx_menu_button_begin_impl(WLX_Context *ctx, const char *label,
    bool *open, WLX_Menu_Button_Opt opt, const char *file, int line);
#define wlx_menu_button_begin(ctx, label, open, ...) \
    wlx_menu_button_begin_impl((ctx), (label), (open), \
        wlx_default_menu_button_opt(__VA_ARGS__), __FILE__, __LINE__)

// Submenu, valid only inside a menu body (between wlx_menu_begin /
// wlx_menu_button_begin and wlx_menu_end). It takes no position: the list
// anchors flush to the parent panel's right edge at the row of the last
// emitted item - the trigger, which should be a `.keep_open` item that
// toggles *open. Unset options inherit the parent's resolved styling
// (width, row height, colors, border), so a submenu matches its parent by
// default. It also shares the parent's press scope: pressing anything in
// the parent (the trigger included) is an inside press, so the trigger
// toggles cleanly. Body contract matches wlx_menu_begin - items and
// wlx_menu_end ONLY when it returned true:
//
//   if (wlx_menu_item(&ctx, "More...", .keep_open = true))
//       sub_open = !sub_open;
//   if (wlx_submenu_begin(&ctx, &sub_open)) {
//       if (wlx_menu_item(&ctx, "Rename")) { ... }
//       wlx_menu_end(&ctx);
//   }
WLXDEF bool wlx_submenu_begin_impl(WLX_Context *ctx, bool *open,
    WLX_Menu_Opt opt, const char *file, int line);
#define wlx_submenu_begin(ctx, open, ...) \
    wlx_submenu_begin_impl((ctx), (open), \
        wlx_default_menu_opt(__VA_ARGS__), __FILE__, __LINE__)

// ============================================================================
// Compound widgets
//
// Widgets built from layouts and scroll panels: the list clipper, the split
// panel and the titled panel.
// ============================================================================

// Builds only the rows of a long list that fall within the enclosing scroll
// panel's viewport, reserving the off-screen extent with spacers so the
// scrollbar stays correct. Drive the panel with an explicit content_height
// (wlx_list_clipper_height), not WLX_SCROLL_AUTO_HEIGHT. Rows outside the
// returned [first, last) range are not produced, so they receive no ids,
// interactions, or persistent state that frame - keep stateful or interactive
// widgets out of virtualized rows, or widen the range with opt.overscan.
//
//   float h = wlx_list_clipper_height(count, row_h, NULL);
//   wlx_scroll_panel_begin(ctx, h, ...);
//     WLX_List_Clipper c = wlx_list_clipper_begin(ctx, count, row_h, .id = "rows");
//     for (int i = c.first; i < c.last; i++) { build row i }
//     wlx_list_clipper_end(ctx, &c);
//   wlx_scroll_panel_end(ctx);

typedef struct {
    const char  *id;            // [Z] stable id for the content layout (NULL = call-site)
    const float *item_offsets;  // [Z] variable height: prefix sums, length item_count+1,
                                // monotonic with [0]==0. NULL selects fixed pitch.
    float        overscan;      // [literal] extra pixels built above/below the viewport
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_List_Clipper_Opt;

typedef struct {
    size_t       first;         // first visible item index (inclusive)
    size_t       last;          // one-past-last visible item index (exclusive)
    // Internal bookkeeping - do not rely on these fields.
    size_t       count;
    float        row_height;
    const float *offsets;
    float        before;
    float        after;
} WLX_List_Clipper;

#define wlx_default_list_clipper_opt(...) \
    (WLX_List_Clipper_Opt){ .from_defaults = true, .id = NULL, .item_offsets = NULL, .overscan = 0.0f, __VA_ARGS__ }

// Total content height for a list. Pass the result to wlx_scroll_panel_begin so
// the panel height and the clipper spacers agree exactly. item_offsets may be
// NULL for fixed pitch (returns item_count * row_height). A count past
// PTRDIFF_MAX (a negative int converted) is an empty list: 0 here, and a
// report and no rows from wlx_list_clipper_begin.
WLXDEF float wlx_list_clipper_height(size_t item_count, float row_height, const float *item_offsets);

WLXDEF WLX_List_Clipper wlx_list_clipper_begin_impl(WLX_Context *ctx, size_t item_count,
    float row_height, WLX_List_Clipper_Opt opt, const char *file, int line);
#define wlx_list_clipper_begin(ctx, item_count, row_height, ...) \
    wlx_list_clipper_begin_impl((ctx), (item_count), (row_height), \
        wlx_default_list_clipper_opt(__VA_ARGS__), __FILE__, __LINE__)
WLXDEF void wlx_list_clipper_end(WLX_Context *ctx, WLX_List_Clipper *clip);

// Height of item i: in variable mode offsets[i+1]-offsets[i], else row_height.
// In variable mode call wlx_layout_auto_slot_px(ctx, wlx_list_clipper_item_height(&c, i))
// before building row i so its slot matches its offset span.
WLXDEF float wlx_list_clipper_item_height(const WLX_List_Clipper *clip, size_t i);

typedef struct {
    WLX_Slot_Size first_size;       // [literal] default: WLX_SLOT_PX(280)
    WLX_Slot_Size second_size;      // [literal] default: WLX_SLOT_FLEX(1)
    WLX_Slot_Size fill_size;        // [literal] default: WLX_SLOT_FLEX(1) (fills parent slot)
    WLX_CONTENT_PADDING_FIELDS;     // inner padding around panes (default: 4)
    float gap;                      // [gap] inter-pane spacing (literal, default 0)
    WLX_Color first_back_color;     // [Z] first pane scroll panel bg (default: theme); the
                                    // second pane takes wlx_split_next(.back_color)
    // Scope ID: when non-NULL, scopes all descendants for the split body.
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Split_Opt;

#define wlx_default_split_opt(...) \
    (WLX_Split_Opt){ .from_defaults = true, \
        .first_size       = WLX_SLOT_PX(280), \
        .second_size      = WLX_SLOT_FLEX(1), \
        .fill_size        = WLX_SLOT_FLEX(1), \
        WLX_CONTENT_PADDING_DEFAULTS, \
        .gap              = 0, \
        .first_back_color = {0}, \
        __VA_ARGS__ \
    }

typedef struct {
    WLX_Color back_color;  // [Z] override second pane bg color
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Split_Next_Opt;

#define wlx_default_split_next_opt(...) \
    (WLX_Split_Next_Opt){ .from_defaults = true, \
        .back_color = {0}, \
        __VA_ARGS__ \
    }

WLXDEF void wlx_split_begin_impl(WLX_Context *ctx, WLX_Split_Opt opt, const char *file, int line);
WLXDEF void wlx_split_next_impl(WLX_Context *ctx, WLX_Split_Next_Opt opt, const char *file, int line);
WLXDEF void wlx_split_end(WLX_Context *ctx);

#define wlx_split_begin(ctx, ...) \
    wlx_split_begin_impl((ctx), wlx_default_split_opt(__VA_ARGS__), __FILE__, __LINE__)
#define wlx_split_next(ctx, ...) \
    wlx_split_next_impl((ctx), wlx_default_split_next_opt(__VA_ARGS__), __FILE__, __LINE__)

typedef struct {
    // Title text. NULL = emit no heading, skip title slot.
    const char *title;  // [Z]

    // Title styling (resolved to defaults if 0/{0})
    int       title_font_size;       // [Z] default: WLX_PANEL_DEFAULT_TITLE_FONT_SIZE (18)
    float     title_height;          // [Z] default: WLX_PANEL_DEFAULT_TITLE_HEIGHT (32)
    WLX_Align title_align;           // [literal] default: WLX_CENTER
    WLX_Color title_back_color;      // [Z] default: {0} (theme surface)

    // Body decor: the shared container decor set (background, uniform and
    // per-side border, roundness/segments, gap, shadow/glow/gradient) plus
    // per-slot decor, forwarded to the panel's body layout. By default the
    // body draws no fill, shadow, glow or gradient. border_width and
    // roundness follow Rule U: unset inherits the theme's, and a {0}
    // border_color inherits theme->border, matching every widget; pass an
    // explicit `.border_width = 0` for a borderless panel under a theme
    // with a non-zero border width.
    WLX_CONTAINER_DECOR_FIELDS;
    WLX_SLOT_DECOR_FIELDS;
    bool clip;                       // [literal] clip body content and pointer hit zones to panel bounds. false = no clip

    // Layout options
    WLX_CONTENT_PADDING_FIELDS;      // inner padding around panel body (default: 2)
    int   capacity;                  // [Z] max child count (default: WLX_PANEL_DEFAULT_CAPACITY, 32)

    // Scope ID: when non-NULL, scopes all descendants for the panel body.
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Panel_Opt;

#define wlx_default_panel_opt(...) \
    (WLX_Panel_Opt){ .from_defaults = true, \
        .title            = NULL, \
        .title_font_size  = 0, \
        .title_height     = 0, \
        .title_align      = WLX_CENTER, \
        .title_back_color = {0}, \
        WLX_CONTAINER_DECOR_DEFAULTS_CHROME(WLX_UNSET, WLX_UNSET, WLX_UNSET), \
        WLX_SLOT_DECOR_DEFAULTS, \
        .clip             = false, \
        WLX_CONTENT_PADDING_DEFAULTS, \
        .capacity         = 0, \
        __VA_ARGS__ \
    }

WLXDEF void wlx_panel_begin_impl(WLX_Context *ctx, WLX_Panel_Opt opt, const char *file, int line);
WLXDEF void wlx_panel_end(WLX_Context *ctx);

#define wlx_panel_begin(ctx, ...) \
    wlx_panel_begin_impl((ctx), wlx_default_panel_opt(__VA_ARGS__), __FILE__, __LINE__)

// ============================================================================
// Option defaults as values
//
// One wlx_<x>_opt_defaults() per option struct, returning its defaults.
// ============================================================================

// Every option struct's defaults, exactly as its wlx_default_*_opt macro
// installs them, returned by value. The macros are the C11 call surface
// (defaults first, the caller's designators override); these functions are
// the surface for callers that cannot repeat designators - a C++ caller
// takes the defaults, assigns, and calls the _impl function. A macro and its
// function can never disagree: each function returns the macro's expansion.

WLXDEF WLX_Slot_Style_Opt   wlx_slot_style_opt_defaults(void);
WLXDEF WLX_Slot_Rect_Opt    wlx_slot_rect_opt_defaults(void);
WLXDEF WLX_Grid_Opt         wlx_grid_opt_defaults(void);
WLXDEF WLX_Grid_Auto_Opt    wlx_grid_auto_opt_defaults(void);
WLXDEF WLX_Layout_Opt       wlx_layout_opt_defaults(void);
WLXDEF WLX_Overlay_Opt      wlx_overlay_opt_defaults(void);
WLXDEF WLX_Widget_Opt       wlx_widget_opt_defaults(void);
WLXDEF WLX_Label_Opt        wlx_label_opt_defaults(void);
WLXDEF WLX_Button_Opt       wlx_button_opt_defaults(void);
WLXDEF WLX_Dropdown_Opt     wlx_dropdown_opt_defaults(void);
WLXDEF WLX_Tooltip_Opt      wlx_tooltip_opt_defaults(void);
WLXDEF WLX_Menu_Opt         wlx_menu_opt_defaults(void);
WLXDEF WLX_Menu_Item_Opt    wlx_menu_item_opt_defaults(void);
WLXDEF WLX_Menu_Button_Opt  wlx_menu_button_opt_defaults(void);
WLXDEF WLX_Checkbox_Opt     wlx_checkbox_opt_defaults(void);
WLXDEF WLX_Inputbox_Opt     wlx_inputbox_opt_defaults(void);
WLXDEF WLX_Slider_Opt       wlx_slider_opt_defaults(void);
WLXDEF WLX_Separator_Opt    wlx_separator_opt_defaults(void);
WLXDEF WLX_Progress_Opt     wlx_progress_opt_defaults(void);
WLXDEF WLX_Image_Opt        wlx_image_opt_defaults(void);
WLXDEF WLX_Toggle_Opt       wlx_toggle_opt_defaults(void);
WLXDEF WLX_Radio_Opt        wlx_radio_opt_defaults(void);
WLXDEF WLX_Scroll_Panel_Opt wlx_scroll_panel_opt_defaults(void);
WLXDEF WLX_List_Clipper_Opt wlx_list_clipper_opt_defaults(void);
WLXDEF WLX_Split_Opt        wlx_split_opt_defaults(void);
WLXDEF WLX_Split_Next_Opt   wlx_split_next_opt_defaults(void);
WLXDEF WLX_Panel_Opt        wlx_panel_opt_defaults(void);

// ============================================================================
// Internal: types WLX_Context embeds (may change in any release)
//
// The allocation counters WLX_PERF adds, the helpers the companion headers
// and the test backend share (assertions, the allocation wrappers, capacity
// growth, UTF-8 copies), then layout records, the frame arenas (the sub-arena
// list and their typed views), recorded draw commands, the state map,
// retained text geometry, the editor line index and the undo journal, then
// WLX_Context itself. Applications allocate a WLX_Context and pass its
// address; they never read these fields.
// ============================================================================

#ifdef WLX_PERF
typedef uint64_t (*WLX_Perf_Timestamp_Fn)(void *user);

typedef struct {
    uint64_t alloc_calls;
    uint64_t calloc_calls;
    uint64_t realloc_calls;
    uint64_t free_calls;
    uint64_t alloc_bytes;
    uint64_t calloc_bytes;
    uint64_t realloc_bytes;
} WLX_Perf_Allocator_Stats;

static WLX_Perf_Allocator_Stats *wlx_perf_allocator_sink = NULL;

static inline void wlx_perf_note_alloc(size_t size) {
    if (!wlx_perf_allocator_sink) return;
    wlx_perf_allocator_sink->alloc_calls++;
    wlx_perf_allocator_sink->alloc_bytes += (uint64_t)size;
}

static inline void wlx_perf_note_calloc(size_t count, size_t size) {
    if (!wlx_perf_allocator_sink) return;
    wlx_perf_allocator_sink->calloc_calls++;
    wlx_perf_allocator_sink->calloc_bytes += (uint64_t)(count * size);
}

static inline void wlx_perf_note_realloc(size_t size) {
    if (!wlx_perf_allocator_sink) return;
    wlx_perf_allocator_sink->realloc_calls++;
    wlx_perf_allocator_sink->realloc_bytes += (uint64_t)size;
}

static inline void wlx_perf_note_free(void *ptr) {
    if (!wlx_perf_allocator_sink || ptr == NULL) return;
    wlx_perf_allocator_sink->free_calls++;
}
#endif

#define WLX_UNUSED(value) (void)(value)

// Capacity of one formatted diagnostic line (the fatal print and the
// default error handler). Internal, not a knob.
#define WLX_DIAG_LINE_CAP 320

// Formats "file:line: kind: msg" and emits it through WLX_ERROR_PRINT.
static inline void wlx_fatal_print(const char *file, int line, const char *kind, const char *msg) {
    char buf[WLX_DIAG_LINE_CAP];
    snprintf(buf, sizeof buf, "%s:%d: %s: %s", file, line, kind, msg);
    WLX_ERROR_PRINT(buf);
}

#define WLX_UNREACHABLE(message) do { wlx_fatal_print(__FILE__, __LINE__, "UNREACHABLE", (message)); abort(); } while(0)

// Memory-safety guard that stays active in release (NDEBUG) builds. Reserved
// for conditions whose failure would write out of bounds, dereference a failed
// allocation, or hand out a wrongly-sized persistent-state buffer, and that
// have no sound degraded result. Caller-contract violations use WLX_CONTRACT
// instead. See the ASSERTION POLICY section in the header preamble.
#define WLX_HARD_ASSERT(cond, msg) \
    do { if (!(cond)) { wlx_fatal_print(__FILE__, __LINE__, "wollix fatal", (msg)); abort(); } } while (0)

#define wlx_array_len(array) (sizeof(array)/sizeof(array[0]))
#define wlx_zero_struct(instance) memset(&(instance), 0, sizeof(instance))
#define wlx_zero_array(count, pointer) memset((pointer), 0, (count) * sizeof((pointer)[0]))

// The allocation wrappers every internal allocation goes through; under
// WLX_PERF they count, for the allocator tests and the perf snapshot.
#define wlx_alloc(size) wlx_alloc_impl(size)
static inline void* wlx_alloc_impl(size_t size) {
    void *ptr = malloc(size);
    #ifdef WLX_PERF
        wlx_perf_note_alloc(size);
    #endif
    return ptr;
}

#define wlx_calloc(count, size) wlx_calloc_impl(count, size)
static inline void* wlx_calloc_impl(size_t count, size_t size) {
    void *ptr = calloc(count, size);
    #ifdef WLX_PERF
        wlx_perf_note_calloc(count, size);
    #endif
    return ptr;
}

#define wlx_realloc(pointer, size) wlx_realloc_impl(pointer, size)
static inline void* wlx_realloc_impl(void* ptr, size_t size) {
    void *new_ptr = realloc(ptr, size);
    #ifdef WLX_PERF
        if (new_ptr) wlx_perf_note_realloc(size);
    #endif
    return new_ptr;
}

#define wlx_free(pointer) wlx_free_impl(pointer)
static inline void wlx_free_impl(void* ptr) {
    #ifdef WLX_PERF
        wlx_perf_note_free(ptr);
    #endif
    free(ptr);
}

// Geometric capacity growth: double from cap (from seed when cap is 0)
// until need fits. A need past SIZE_MAX / 2 is fatal, never a wrapped,
// undersized capacity; overflow_msg names the grower.
static inline size_t wlx_grow_cap(size_t cap, size_t seed, size_t need, const char *overflow_msg) {
    size_t new_cap = cap == 0 ? seed : cap;
    while (new_cap < need) {
        WLX_HARD_ASSERT(new_cap <= SIZE_MAX / 2, overflow_msg);
        new_cap *= 2;
    }
    return new_cap;
}

// Grow-and-reuse byte buffer (process- or context-lifetime): ensure room
// for `needed` bytes, geometric growth from 1024, old buffer kept intact on
// allocation failure (the only case that returns false). Shared by the
// backend clipboard transports and any other lazily grown flat buffer.
static inline bool wlx_buf_reserve(char **buf, size_t *cap, size_t needed) {
    if (needed <= *cap) return true;
    size_t new_cap = wlx_grow_cap(*cap, 1024, needed, "size_t overflow in wlx_buf_reserve");
    char *new_buf = (char *)wlx_realloc(*buf, new_cap);
    if (new_buf == NULL) return false;
    *buf = new_buf;
    *cap = new_cap;
    return true;
}

// Largest offset <= pos that does not point at a UTF-8 continuation byte
// (a boundary floor; offset 0 is always a boundary). The caller guarantees
// pos indexes readable bytes of s. Bounded back-offs (a floor above 0)
// keep their own loops.
static inline size_t wlx_utf8_floor(const char *s, size_t pos) {
    while (pos > 0 && ((unsigned char)s[pos] & 0xC0) == 0x80) pos--;
    return pos;
}

// Append src_len bytes of UTF-8 to a NUL-terminated buffer of cap bytes
// holding len (len < cap), whole sequences only: the first codepoint that
// does not fit is dropped with the rest of src, never split at the cap.
// Returns the new length; one short of len + src_len means src overflowed,
// which ends the frame's burst for an adapter filling WLX_Input_State's
// text_input (the commit-stream rule).
static inline size_t wlx_utf8_append_whole(char *dst, size_t cap, size_t len,
                                           const char *src, size_t src_len) {
    size_t room = cap - 1 - len;
    size_t take = src_len <= room ? src_len : wlx_utf8_floor(src, room);
    memcpy(dst + len, src, take);
    len += take;
    dst[len] = '\0';
    return len;
}

// Seed capacity of the doubling growers outside the arenas (interaction
// candidate list, text-geometry unit arrays). Internal, not a knob.
#define WLX_GROW_INIT_CAP 64

// Persistent state for layouts that contain WLX_SIZE_CONTENT slots.
// Stores each slot's measured MAIN-AXIS extent from the previous frame:
// child heights for VERT layouts, child widths for HORZ layouts (a layout
// has one orientation, so one array serves both).
typedef struct {
    float measured[WLX_CONTENT_SLOTS_MAX];
} WLX_Content_Slot_State;

typedef enum {
    WLX_LAYOUT_LINEAR,
    WLX_LAYOUT_GRID,
} WLX_Layout_Kind;

// What decides the size of the slot a layout's last fetch served, along the
// layout's main axis (a grid: the row). The slot fetch writes it; the child
// that fetched reads it to know what it reports to its parent.
//   NONE     no slot fetched yet (zero, so a fresh record reads as nothing)
//   FIXED    the size depends neither on the child nor on the layout's own
//            size: a pixel slot, a linear FILL slot (it resolves against the
//            visible rect), an auto slot sized in pixels, by its CONTENT
//            value or by the layout's slot size, a pixel row, an auto grid row
//   CONTENT  a CONTENT slot or row: the size is the child's measure
//   FOLLOWS  a share of the layout's own size: PERCENT, FLEX, AUTO, a grid
//            share or flexible row, or slots that divide the layout equally
//   SPAN     the child covers more than one slot (a grid: more than one row;
//            a cell over columns only takes its row's class)
typedef enum {
    WLX_SLOT_CLASS_NONE,
    WLX_SLOT_CLASS_FIXED,
    WLX_SLOT_CLASS_CONTENT,
    WLX_SLOT_CLASS_FOLLOWS,
    WLX_SLOT_CLASS_SPAN,
} WLX_Slot_Class;

// Which end call closes a layout record: the plain layout end (zero, so every
// begin and wlx_create_* constructor gets it by default), wlx_overlay_end for
// an overlay root, or wlx_scroll_panel_end for a scroll panel's content
// wrapper.
typedef enum {
    WLX_OWNER_LAYOUT = 0,
    WLX_OWNER_OVERLAY,
    WLX_OWNER_SCROLL_PANEL,
} WLX_Layout_Owner;

// Start indices into the frame's open scroll panels, layouts and scissor
// scopes from which the current layer's clip walkers iterate (all zero on
// the base layer). Snapshotted on the overlay root at wlx_overlay_begin.
typedef struct {
    size_t panels_from;    // index into arena.scroll_panels
    size_t layouts_from;   // index into arena.layouts
    size_t scissor_from;   // index into scissor_stack
} WLX_Clip_Base;

// The kind-specific halves of a layout record, named so the union in
// WLX_Layout declares no type of its own (C++ allows an anonymous union
// to hold only members of named types).
typedef struct {
    WLX_Orient orient;
    // auto-sizing / dynamic append
    bool   dynamic;
    float  slot_size;
    size_t slot_size_offsets_base;
    float  next_slot_size;
    WLX_Size_Kind next_slot_kind;  // the kind wlx_layout_auto_slot resolved next_slot_size from
} WLX_Layout_Linear;

typedef struct {
    size_t rows;
    size_t cols;
    // auto-advance cursor
    size_t cursor_row;
    size_t cursor_col;
    // per-cell override (consumed by next child)
    bool   cell_set;
    size_t next_row;
    size_t next_col;
    size_t next_row_span;
    size_t next_col_span;
    // dynamic (auto-sizing) grid: rows grow on demand
    bool   dynamic;
    float  row_size;            // fixed px per row
    size_t row_offsets_base;    // index in scratch buffer where row_offsets starts
    size_t col_offsets_base;    // index in scratch buffer where col_offsets starts
    float  next_row_size;       // per-row override
    bool   rows_equal;          // no row sizes: the rows divide the grid's height
    // The most recently placed cell: its first row and column, and its
    // spans. A child reads them to credit this grid's content tracking.
    size_t last_placed_row;
    size_t last_placed_col;
    size_t last_placed_row_span;
    size_t last_placed_col_span;
} WLX_Layout_Grid;

// A one-shot style for the next slot or cell (wlx_slot_style,
// wlx_grid_cell): taken, and cleared, by the next
// slot fetch, which draws it in place of the layout's slot decor.
typedef struct {
    WLX_Color back_color;
    WLX_Color border_color;
    float     border_width;
} WLX_Pending_Slot_Style;

typedef struct WLX_Layout {
    WLX_Layout_Kind kind;
    WLX_Rect rect;
    size_t count;
    size_t index;
    // First slot the last successful fetch served (WLX_SLOT_SKIP before
    // any). The child that fetched reads it to credit its parent's
    // CONTENT bucket; an overrun fetch leaves it alone (slot_clamped), as
    // it leaves the three fields after it.
    size_t fetch_first;
    size_t fetch_span;          // slots that fetch served (a grid: the columns of its cell)
    size_t placed;              // children placed so far: successful fetches
    WLX_Slot_Class fetch_class; // what sizes that fetch's slot (WLX_Slot_Class)
    // Call site of the begin that opened this layout; NULL/0 for a layout
    // built through wlx_create_* directly. Contract-error reports name it.
    const char *file;
    int         line;
    // Set by a slot fetch that reported an overrun and returned the collapsed
    // rect. The consumer (widget prologue or nested begin) skips its parent
    // contribution; the next fetch clears it.
    bool slot_clamped;
    float accumulated_content_height;
    float padding_top;     // resolved top padding (for content-height propagation)
    float padding_bottom;  // resolved bottom padding (for content-height propagation)
    float gap;             // inter-slot spacing (stored for dynamic append + content-height)
    WLX_Color slot_back_color;
    WLX_Color slot_border_color;
    float     slot_border_width;
    float viewport;  // viewport dimension along orient axis (for WLX_SIZE_FILL)
    int cmd_range_idx;     // command range table index for this layout (-1 = none)
    bool pushed_scope;  // true when a scope id was pushed at begin and must be popped at end
    // A clip scissor this layout holds: released by wlx_layout_close, or
    // for an overlay root (its body scissor) by wlx_overlay_close.
    bool clip_active;
    uint8_t owner;         // WLX_Layout_Owner: the end that closes this record; an overlay root
                           // contributes nothing to parent content tracking
    WLX_Rect clip_rect;    // rect this layout clips to while clip_active
    WLX_Clip_Base overlay_saved_base;  // overlay root only: enclosing clip context, saved at begin / restored at end

    // Content-fit tracking (content_state NULL when no CONTENT slots)
    bool   has_slot_sizes;                  // a slot-size array was retained in the byte scratch
    size_t slot_sizes_scratch_off;          // byte offset into ctx->scratch of that array;
                                            // read only via wlx_layout_slot_sizes
    WLX_Content_Slot_State *content_state;  // persistent state pointer
#ifdef WLX_DEBUG
    WLX_Id content_state_id;                // that state's id (keys the debug oscillation check)
#endif
    size_t content_slot_measures_off;        // index into slot_size_offsets for the content measure buffer
    bool has_content_slot_measures;          // true when content_slot_measures_off is valid
    size_t grid_row_content_heights_off;    // index into slot_size_offsets for grid_row_content_heights
    bool has_grid_row_content_heights;      // true when grid_row_content_heights_off is valid

    // Grid CONTENT columns: the per-column maximum width over the cells
    // that span one column, which sizes a CONTENT column on the next
    // frame. Present only with a tracked CONTENT column. The row side is
    // grid_row_content_heights above: the per-row maximum height over the
    // cells that span one row, read for CONTENT rows and for the grid's
    // own content height. A spanning cell is in neither buffer.
    size_t grid_col_content_widths_off;     // index into slot_size_offsets, one float per column
    bool   has_grid_col_content_widths;
    size_t grid_col_sizes_scratch_off;      // byte offset into ctx->scratch of the col_sizes copy;
                                            // read only via wlx_grid_col_content_sizes
    WLX_Content_Slot_State *grid_col_content_state;  // persistent column widths
#ifdef WLX_DEBUG
    WLX_Id grid_col_content_state_id;       // that state's id (keys the debug oscillation check)
#endif

    // A grid with a row that resolves from the grid's own height (PERCENT,
    // FILL, FLEX or AUTO): one byte per row naming its kind (pixels, a
    // share of the grid, or flexible), which wlx_layout_close reads to
    // count the grid's content height. Absent for every other grid.
    size_t grid_row_kinds_off;              // byte offset into ctx->scratch
    bool   has_grid_row_kinds;
    bool   grid_has_flexible_row;           // a FLEX or AUTO row

    WLX_Pending_Slot_Style pending_style;

    union {
        WLX_Layout_Linear linear;
        WLX_Layout_Grid   grid;
    };
} WLX_Layout;

// A growable array, one per frame pool (layouts, commands, ranges, the byte
// scratch). Count/capacity are in elements, except when item_size == 1 and
// alloc_bytes is used.
typedef struct {
    void *items;
    size_t count;
    size_t capacity;
    size_t item_size;
    size_t high_water;
    size_t grows;           // times the buffer grew since init (one per reallocation)
    WLX_Allocator *allocator;
} WLX_Sub_Arena;

// Frame-arena pool: owns every per-frame buffer on WLX_Context. The pool
// groups sub-arenas by allocator strategy (contiguous vs general). When
// either group is configured with a NULL allocator, the underlying sub-arenas
// fall back to the compile-time wlx_realloc / wlx_free macros.

// Forward declarations for sub-arena element types defined later.
typedef struct WLX_Layout WLX_Layout;
typedef struct WLX_Cmd WLX_Cmd;
typedef struct WLX_Cmd_Range WLX_Cmd_Range;
typedef struct WLX_Scroll_Panel_State WLX_Scroll_Panel_State;

// X-macro enumerating all nine sub-arenas in WLX_Arena_Pool.
// Columns: (name, group, item_size, alloc_group)
//   name        - field on WLX_Arena_Pool; accessed as pool->name / ctx->arena.name
//   group       - its WLX_Arena_Group under WLX_PERF, as WLX_ARENA_<group>
//   item_size   - byte size per element passed to wlx_sub_arena_init
//   alloc_group - name of a local WLX_Allocator * variable in wlx_arena_pool_init
//                 (contig = contiguous group, gen = general group)
#define WLX_ARENA_POOL_FIELDS(X) \
    X(slot_size_offsets, SLOT_SIZE_OFFSETS, sizeof(float),                    contig) \
    X(dyn_offsets,       DYN_OFFSETS,       sizeof(float),                    contig) \
    X(scratch,           SCRATCH,           1,                                gen)    \
    X(commands,          COMMANDS,          sizeof(WLX_Cmd),                  gen)    \
    X(cmd_ranges,        CMD_RANGES,        sizeof(WLX_Cmd_Range),            gen)    \
    X(layouts,           LAYOUTS,           sizeof(WLX_Layout),               gen)    \
    X(scroll_panels,     SCROLL_PANELS,     sizeof(WLX_Scroll_Panel_State *), gen)    \
    X(id_stack,          ID_STACK,          sizeof(WLX_Id),                   gen)    \
    X(opacity_stack,     OPACITY_STACK,     sizeof(float),                    gen)

typedef struct {
#define WLX_ARENA_FIELD(name, group, item_size, alloc_group) WLX_Sub_Arena name;
    WLX_ARENA_POOL_FIELDS(WLX_ARENA_FIELD)
#undef WLX_ARENA_FIELD
} WLX_Arena_Pool;

#define wlx_pool_layouts(ctx)        ((WLX_Layout *)(ctx)->arena.layouts.items)
#define wlx_pool_commands(ctx)       ((WLX_Cmd *)(ctx)->arena.commands.items)
#define wlx_pool_cmd_ranges(ctx)     ((WLX_Cmd_Range *)(ctx)->arena.cmd_ranges.items)
#define wlx_pool_scratch(ctx)        ((uint8_t *)(ctx)->arena.scratch.items)
#define wlx_pool_slot_size_offsets(ctx)   ((float *)(ctx)->arena.slot_size_offsets.items)
#define wlx_pool_dyn_offsets(ctx)        ((float *)(ctx)->arena.dyn_offsets.items)
#define wlx_pool_scroll_panels(ctx)  ((WLX_Scroll_Panel_State **)(ctx)->arena.scroll_panels.items)
#define wlx_pool_id_stack(ctx)       ((WLX_Id *)(ctx)->arena.id_stack.items)
#define wlx_pool_opacity_stack(ctx)  ((float *)(ctx)->arena.opacity_stack.items)

#define wlx_pool_push(sa, type, item) do { \
    size_t _wlx_idx = wlx_sub_arena_alloc((sa), 1); \
    *wlx_sub_arena_at((sa), type, _wlx_idx) = (item); \
} while (0)

typedef enum {
    WLX_CMD_RECT,
    WLX_CMD_RECT_LINES,
    WLX_CMD_RECT_ROUNDED,
    WLX_CMD_RECT_ROUNDED_LINES,
    WLX_CMD_CIRCLE,
    WLX_CMD_RING,
    WLX_CMD_LINE,
    WLX_CMD_TEXT,
    WLX_CMD_TEXTURE,
    WLX_CMD_SCISSOR_BEGIN,
    WLX_CMD_SCISSOR_END,
    WLX_CMD_SHADOW,   // deferred soft drop-shadow: draw_shadow callback or fallback
    WLX_CMD_GLOW,     // deferred outer glow: draw_glow callback or fallback
    WLX_CMD_GRADIENT_V, // deferred vertical two-stop gradient: draw_gradient_v callback or fallback
    WLX_CMD_TYPE_COUNT,
} WLX_Cmd_Type;

typedef struct WLX_Cmd {
    WLX_Cmd_Type type;
    union {
        struct { WLX_Rect rect; WLX_Color color; } rect;
        struct { WLX_Rect rect; float thick; WLX_Color color; } rect_lines;
        struct { WLX_Rect rect; float roundness; int segments; WLX_Color color; } rect_rounded;
        struct { WLX_Rect rect; float roundness; int segments; float thick; WLX_Color color; } rect_rounded_lines;
        struct { float cx; float cy; float radius; int segments; WLX_Color color; } circle;
        struct { float cx; float cy; float inner_r; float outer_r; int segments; WLX_Color color; } ring;
        struct { float x1; float y1; float x2; float y2; float thick; WLX_Color color; } line;
        struct { size_t text_off; size_t text_len; float x; float y; WLX_Text_Style style; } text;
        struct { WLX_Texture texture; WLX_Rect src; WLX_Rect dst; WLX_Color tint; } texture;
        struct { WLX_Rect rect; } scissor_begin;
        struct { WLX_Rect rect; WLX_Color color; float offset_x; float offset_y;
                 float blur; int layers; float roundness; int rounded_segs; } shadow;
        struct { WLX_Rect rect; WLX_Color color; float spread; int rings;
                 float roundness; int rounded_segs; } glow;
        struct { WLX_Rect rect; WLX_Color top; WLX_Color bottom;
                 float roundness; int rounded_segs; } gradient_v;
    } data;
} WLX_Cmd;

#define WLX_NO_RANGE (-1)

typedef struct WLX_Cmd_Range {
    size_t start_idx;
    size_t end_idx;
    float  dy_offset;
    float  dx_offset;
    int    layer;              // replay pass; higher layers draw over lower
    int    parent_range_idx;   // WLX_NO_RANGE for root
} WLX_Cmd_Range;

// Generic persistent state map (open-addressing hashmap, power-of-2 sized)
#define WLX_STATE_MAP_INIT_CAP  64
#define WLX_STATE_MAP_MAX_LOAD  0.7f

typedef struct {
    WLX_Id id;          // 0 = empty slot
    void *data;
    size_t data_size;   // bytes the widget asked for (the block may be larger)
    uint32_t last_seen; // frame index of the last request
} WLX_State_Map_Slot;

// Reclaimed data blocks of one requested size, linked through their first
// pointer-sized bytes and handed out zeroed to the next insert of that size.
typedef struct {
    size_t size;
    void *head;
} WLX_State_Free_Class;

typedef struct {
    WLX_State_Map_Slot *slots;
    size_t count;     // number of occupied slots
    size_t capacity;  // always power of 2 (slot array length)
    size_t trigger;   // count above which wlx_begin sweeps; 0 = the threshold
    WLX_State_Free_Class *free_classes;
    size_t free_class_count;
    size_t free_class_cap;
} WLX_State_Map;

// Retained line-geometry entry: the per-unit prefix advances one hard
// line's build measured, kept across frames so unchanged lines rebuild
// their window records without backend measure calls. Keyed by the
// line's absolute byte span; offsets inside the entry are relative to
// line_start, so a widget edit shifts the key without touching the
// arrays. A key that no longer matches the live line index is a miss:
// the entry is dropped and rebuilt, never trusted. A long wrapped line
// has an entry for each piece it is laid out in, and "line" here then
// means the piece.
typedef struct {
    size_t line_start;      // absolute hard line start (key)
    size_t line_next;       // absolute start of the next hard line, or the
                            // document length for the last line (key)
    uint32_t lru;           // last-touch stamp for eviction
    bool used;
    // No-wrap measure origin: the byte the stored advances are measured
    // from (0 = the line start), and the frozen content-space x of that
    // byte. On a line wider than the unit budget can reach, the origin
    // re-anchors near the view instead of the line start; tab stops
    // restart at the origin, the rule wrapped rows already apply at row
    // starts. origin_x is exact at 0, carried exactly across stitched
    // origin moves, and an average-advance estimate only after a far
    // jump onto unmeasured content - the documented x-space
    // approximation (byte offsets stay exact everywhere).
    uint32_t origin_rel;
    float origin_x;
    // Measured units in scan order. unit_ends[i] is the byte end of unit i
    // relative to line_start; advances[i] the measured prefix width from
    // the owning record's start (the origin unwrapped, the row start
    // wrapped); heights[i] the measured prefix height.
    size_t units;
    size_t unit_cap;
    uint32_t *unit_ends;
    float *advances;
    float *heights;
    uint32_t scan_rel;      // next unmeasured byte, relative to line_start
    uint32_t first_tab_rel; // first '\t' in [origin_rel, scan_rel);
                            // UINT32_MAX = none
    bool complete;          // the scan reached the line's separator or EOF
    // Wrapped-row table: row r spans units [row_units[r], row_units[r+1])
    // (the last row ends at units). Unused in no-wrap mode.
    size_t rows;
    size_t row_cap;
    uint32_t *row_units;
} WLX_Text_Geom_Entry;

// Measurement environment the retained geometry is valid for; any change
// clears the store (entries are cheap to rebuild, wrong geometry is not).
// Horizontal reach is deliberately not part of the key: no-wrap entries
// extend in place as the view scrolls deeper into a line.
typedef struct {
    WLX_Font font;
    int font_size;
    int spacing;
    float tab_advance;
    float band_w;
    float line_h;
    bool wrap;
    uint32_t env_generation;  // ctx->text_env_generation the entries were measured under
} WLX_Text_Geom_Env;

// Per-editor retained geometry store: a bounded, LRU-evicted set of line
// entries sized from the viewport. Allocations grow and are reused; an entry
// is freed only to hold the store to its ceiling, and never one the frame
// uses, so steady-state frames allocate nothing.
typedef struct {
    WLX_Text_Geom_Entry *entries;
    size_t count;        // allocated slots in entries
    size_t want_cap;     // sizing target from the current viewport
    uint32_t lru_clock;
    uint32_t frame_clock;  // lru_clock at the frame's start: entries past it are in use
    WLX_Text_Geom_Env env;
    bool env_seen;
    // Last measured average unit advance across all entries (sticky,
    // survives clears): the far-jump origin estimate needs a unit width
    // before any unit of the target span is measured.
    float avg_advance;
} WLX_Text_Geom_Store;

// Line index: byte offsets of every hard line start of one editor's
// document, keyed by widget id. offsets[0] is always 0; a document ending in
// a newline separator owns a trailing empty line starting at the document
// length; count is the document line count (an empty document is one empty
// line). Context-owned: built by a newline scan on the widget's first
// frame and rebuilt by one whenever the per-frame guard detects a document
// change it cannot attribute; a widget-applied edit instead patches the
// index from its edit span, exactly. Freed with the context. Also home of
// the retained line-geometry store, which follows the index's document
// identity.
typedef struct {
    WLX_Id id;        // widget id
    size_t *offsets;  // hard line start offsets, count entries
    size_t count;
    size_t cap;
    uint32_t rebuilds; // full newline-scan rebuilds (guard/idle instrumentation)
    uint32_t patches;  // widget edits applied by span patch (edit-frame instrumentation)
    WLX_Text_Geom_Store geom;
} WLX_Line_Index;

typedef struct {
    WLX_Line_Index *items;
    size_t count;
    size_t capacity;
} WLX_Editor_Line_Index_Cache;

// Text undo journal: per-widget history of the buffer mutations made
// through the shared text-edit primitives, keyed by widget id and owned by
// the context. Each entry is one exact contiguous replace: the removed_len
// original bytes at start (kept in the stack's arena) were replaced by the
// inserted_len bytes now at start. Entries push in edit order and revert
// last-in-first-out, so an entry's coordinates are valid at the moment it
// is reverted. Entries sharing a group id form one undo step. Inserted
// bytes are never stored: reverting an insert is a delete, and that
// delete's own recording keeps the bytes for redo.
typedef enum {
    WLX_TEXT_UNDO_CLS_NONE = 0,
    WLX_TEXT_UNDO_CLS_TYPING,       // text-input inserts (and the selection they replace)
    WLX_TEXT_UNDO_CLS_BACKSPACE,    // Backspace over one text unit
    WLX_TEXT_UNDO_CLS_DELETE,       // forward Delete of one text unit
    WLX_TEXT_UNDO_CLS_SELECTION,    // selection delete under Backspace/Delete
    WLX_TEXT_UNDO_CLS_WORD_DELETE,  // word-granularity Backspace/Delete
    WLX_TEXT_UNDO_CLS_NEWLINE,
    WLX_TEXT_UNDO_CLS_TAB,
    WLX_TEXT_UNDO_CLS_PASTE,
    WLX_TEXT_UNDO_CLS_CUT,
    WLX_TEXT_UNDO_CLS_REPLAY,       // recorded while an undo or redo replays
    WLX_TEXT_UNDO_CLS_COMPOSE       // a composition commit: one step per committed clause
} WLX_Text_Undo_Class;

typedef struct {
    uint32_t group;        // undo step id; equal ids revert together
    uint8_t cls;           // WLX_Text_Undo_Class of the recording path
    size_t start;          // byte offset of the replaced range
    size_t removed_len;    // original bytes removed, stored in the arena
    size_t inserted_len;   // bytes inserted at start, live in the document
    size_t arena_off;      // offset of the removed bytes in the arena
    size_t caret_before;   // caret pair before the edit
    size_t anchor_before;
    size_t caret_after;    // caret pair after the edit
    size_t anchor_after;
} WLX_Text_Undo_Entry;

// One direction's history: entries and their removed bytes in push order
// (the newest entry's bytes end the arena, so a pop is O(1) and the newest
// entry can grow at either end). Bounded by WLX_TEXT_UNDO_ENTRIES and
// WLX_TEXT_UNDO_BYTES with whole oldest steps evicted first; a single step
// larger than either cap is admitted and the arrays grow to hold it.
// Neither array shrinks before destroy.
typedef struct {
    WLX_Text_Undo_Entry *entries;
    size_t count;
    size_t cap;
    char *arena;
    size_t arena_used;
    size_t arena_cap;
} WLX_Text_Undo_Stack;

// A widget's history, kept across frames. What one key-handler invocation
// needs while it records (the transaction) lives on that invocation's
// stack instead (WLX_Text_Undo_Txn), so nothing here can go stale between
// frames.
typedef struct {
    WLX_Id id;              // widget id
    WLX_Text_Undo_Stack undo;
    WLX_Text_Undo_Stack redo;
    uint32_t next_group;    // last step id handed out
    // Staleness guard: the document length after the last recorded or
    // replayed mutation and the caller revision seen with it. A mismatch
    // at lookup means the buffer changed outside the widget: the history
    // is dropped rather than applied to bytes it never saw.
    size_t expected_len;
    uint32_t revision_seen;
    bool guard_seen;
    // The newest step was a replay: the next edit opens a step of its own
    // rather than coalescing into it.
    bool last_was_replay;
} WLX_Text_Undo_Journal;

typedef struct {
    WLX_Text_Undo_Journal *items;
    size_t count;
    size_t capacity;
} WLX_Text_Undo_Cache;

// One interactive query's hit candidate. The previous frame's candidates
// arbitrate this frame's press/hover ownership: the highest layer wins,
// then the latest query (array order). rect is container-clipped at record
// time (scroll panel viewports, .clip layouts, a popup's own rect) so
// scrolled-away or clipped-away widgets cannot own the pointer.
typedef struct {
    WLX_Id   id;
    WLX_Rect rect;
    int      layer;
    uint8_t  cursor;    // WLX_Cursor_Shape the widget wants while it owns the pointer
    bool     focusable; // a Tab stop: FOCUS-class, CLICK+KEYBOARD or DRAG+KEYBOARD, and not TAB_SKIP
    bool     asks_focus; // queried with TAKE_FOCUS by a widget that can hold the focus
    bool     field;      // FOCUS-class (inputbox, editor): the focus landing here takes active_id
} WLX_Interaction_Candidate;

typedef struct {
    WLX_Interaction_Candidate *items;
    size_t count;
    size_t capacity;
} WLX_Candidate_List;

// Frame-transient bookkeeping for one open wlx_menu_begin/end pair. Defined
// with the menu implementation (it embeds WLX_Menu_Opt, which is declared
// with the menu API); the context holds a heap-backed stack of them.
typedef struct WLX_Menu_Call WLX_Menu_Call;

// Distinct contract-error sites the default handler prints before it goes
// quiet (a site is the error code plus the caller and layout locations).
// Installed handlers and wlx_error_count are never throttled. Overridable
// before include.
// Split nesting depth whose second-pane call the pairing check follows;
// deeper splits are counted and pass unchecked.
#define WLX_SPLIT_TRACK_DEPTH_MAX 8

typedef struct WLX_Context {
    WLX_Rect rect;
    WLX_Backend backend;
    // Style transform (wlx_set_style_transform); NULL = identity. The
    // generation counts every set so retained text geometry measured
    // under an earlier transform is dropped.
    WLX_Style_Transform_Fn style_transform;
    void    *style_transform_user;
    uint32_t text_env_generation;  // bumped by wlx_set_style_transform and by a content-scale change
    WLX_Input_State input;

    // Frame delta seconds, sampled from backend.get_frame_time exactly once
    // per frame in wlx_begin; every wlx_frame_time read serves this.
    float frame_dt;

    // Frame demand (wlx_frame_delay). frame_delay is the earliest frame
    // request in seconds, negative when none: wlx_begin clears it, requests
    // lower it, and wlx_end sets it to 0 when the frame's input or its draw
    // calls differ from the previous frame's. The digests are compared, never
    // stored beyond one frame: frame_digest folds the backend draw calls in
    // replay order with their resolved arguments, input_digest the input
    // the handler delivered. input_event marks an input that carries a
    // per-frame event; frame_seen is false until the first wlx_end.
    float    frame_delay;
    uint64_t frame_digest;
    uint64_t prev_frame_digest;
    uint64_t input_digest;
    uint64_t prev_input_digest;
    bool     input_event;
    bool     frame_seen;

    // Device pixels per unit this frame, sampled from
    // backend.get_content_scale exactly once per frame in wlx_begin (1.0
    // when the callback is absent or its value is unusable). Read by the
    // slot-boundary snap and wlx_content_scale only. prev_content_scale is
    // the previous frame's value (1.0 before the first frame): a change bumps
    // text_env_generation so retained text geometry measured under the
    // old scale is dropped.
    float content_scale;
    float prev_content_scale;

    // Widget interaction state (hot = hovered, active = pressed/focused)
    struct {
        WLX_Id hot_id;
        WLX_Id active_id;
        bool   active_id_seen; // true if any widget matched active_id this frame
        bool   enter_consumed; // Enter already used this frame (focus blur or newline insert); blocks keyboard activation
        // Frame-begin ownership arbitration (computed from the previous
        // frame's candidate list): press_owner is the topmost candidate
        // under a fresh press, latched until mouse release; hot_id holds
        // the hover owner. arbitrate is false only when the previous frame
        // recorded no candidates (first frame of a context) - acquisition
        // then falls back to query-time capture.
        bool     arbitrate;
        WLX_Id   press_owner;
        WLX_Id   right_press_owner; // topmost candidate under a fresh right press; read on the press frame (right_clicked), latched until release so a right-drag could own it; never touches focus or hot
        int      pointer_layer;     // layer of the pointer's topmost candidate (0 when none): the wheel belongs to this layer
        WLX_Id   pointer_owner;     // that candidate, also while another widget is active and hot_id is 0; 0 = none
        bool     press_claimed;     // set when this frame's press owner's own query runs; popups snapshot it around their subtree to detect outside presses
        bool     active_is_focus;   // active_id holder is focus-class (inputbox/editor)
        WLX_Id   focus_released_id; // holder released at frame begin; it still reports just_unfocused
        // Keyboard (Tab) focus - a third identity beside hot and active.
        // Traversal runs at frame begin over the previous frame's focusable
        // candidates; FOCUS-class targets bridge into active_id through
        // focus_gained_id so Tab into a field focuses it for typing. A
        // widget's own request (TAKE_FOCUS) moves the focus the same way.
        WLX_Id   focus_id;            // keyboard-focused widget; 0 = none
        WLX_Id   focus_gained_id;     // one-shot: traversal or a request landed here this frame
        WLX_Id   focus_request_id;    // the widget that asked for the focus last and has not got it yet; 0 = none
        bool     focus_request_field; // that widget is FOCUS-class
        bool     focus_request_ring;  // the ring was showing when it asked
        bool     focus_id_seen;       // focus_id holder was queried this frame (GC mirror of active_id_seen)
        bool     active_consumes_tab; // active_id holder was queried with FOCUS_HOLD_TAB (editor): Tab inserts, no traversal
        bool     tab_consumed;        // one-shot: traversal, a press or a request ate this frame's Tab; text edit must not also insert
        WLX_Rect focus_rect;          // clipped rect recorded at the focused widget's query (focus ring geometry)
        WLX_Rect focus_clip;          // container clip at that query; the ring is clamped to it
        bool     focus_clip_active;   // focus_clip holds a clip (false when no container clips the widget)
    } interaction;

    // Text entry: the composition anchor and the composition's owners.
    // wlx_text_entry_frame_begin (wlx_begin) clears the frame's half and
    // rolls the owner; wlx_text_entry_frame_flush (wlx_end) pushes the
    // anchor.
    struct {
        // The anchor: the focused editable text widget records its caret
        // line in area during the frame; the flush compares it with
        // applied, the value last pushed through
        // backend.set_text_input_area, and pushes on change.
        WLX_Text_Input_Area area;
        WLX_Text_Input_Area applied;
        // The widgets behind the recorded and the pushed anchor: a change
        // of owner is pushed as a loss of focus first.
        WLX_Id owner;
        WLX_Id applied_owner;
        // The widget that applied this frame's composition string (0 =
        // none) and the one that applied the previous frame's: a string
        // the backend still carries after focus moved belongs to that
        // widget's composition and reaches no other, and that widget
        // focused again keeps its span (wlx_text_edit_preedit_on_focus).
        WLX_Id composing_id;
        WLX_Id composing_prev_id;
    } text_entry;

    // Double-buffered interaction candidates: cands[cand_frame & 1] collects
    // this frame's queries; the other buffer holds the previous frame's list
    // for ownership arbitration. Grow-and-reuse; freed in
    // wlx_context_destroy.
    WLX_Candidate_List cands[2];
    int cand_frame;

    // Open wlx_menu_begin/end pairs (innermost last): WLX_MENU_STACK_MAX
    // entries, allocated on the first menu push (never reallocated, so
    // frame pointers stay valid for the frame) and freed in
    // wlx_context_destroy. NULL until a menu opens.
    WLX_Menu_Call *menu_stack;
    int menu_stack_count;

    // Open wlx_split_begin/end pairs this frame, and per level whether its
    // second pane was opened (levels past WLX_SPLIT_TRACK_DEPTH_MAX are
    // counted, not tracked). Every build checks the pairing.
    int split_depth;
    bool split_next_called[WLX_SPLIT_TRACK_DEPTH_MAX];

    // Rect of the most recent widget placed this frame (see wlx_last_rect).
    WLX_Rect last_widget_rect;

    // Cursor shape last pushed to backend.set_cursor (zero = ARROW = the
    // platform default, so no first-frame push is needed).
    uint8_t cursor_applied;

    // Per-frame buffer pool. Owns layouts, commands, cmd_ranges, scratch,
    // slot offsets, scroll-panel stack, id stack, and opacity stack.
    WLX_Arena_Pool arena;

    WLX_State_Map states;
    uint32_t frame_index;  // advanced by wlx_begin; ages state map entries

    // Text line-record scratch: one context-owned, lazily grown buffer that
    // the inputbox geometry build borrows each frame instead of stacking its
    // own array. Single borrower at a time (never lend it across a nested
    // text-layout call). Freed in wlx_context_destroy.
    struct WLX_Text_Line_Record *text_line_scratch;
    size_t text_line_scratch_cap;  // capacity in records

    // Per-editor line indices (one entry per editor widget id). Freed in
    // wlx_context_destroy.
    WLX_Editor_Line_Index_Cache editor_indices;

    // Per-widget text undo journals (inputbox, textarea, editor), keyed by
    // widget id. Freed in wlx_context_destroy.
    WLX_Text_Undo_Cache text_undo;

    int current_range_idx;     // active range during recording, -1 when none
    int current_layer;         // layer stamped onto newly opened ranges (0 = base)
    bool cull_offscreen;       // true = skip recording rect-bounded draw commands
                               // fully outside the active clip (deferred path only)

    WLX_Rect scissor_stack[WLX_SCISSOR_STACK_MAX];
    size_t scissor_stack_count;

    // The clip context of the current layer. Base-layer content sees every
    // scroll panel, clip layout and scissor scope opened so far; an overlay
    // starts a fresh context at its own rect (escaping the base clips is the
    // point of an overlay) and wlx_overlay_end restores the enclosing one.
    // Every walker that intersects "all active clips" - for drawing or for
    // hit-testing - iterates from this base (wlx_enclosing_clip).
    WLX_Clip_Base clip_base;

    // Contract-error reporting (wlx_set_error_handler). With no handler the
    // default prints once per site through WLX_ERROR_PRINT and, outside
    // NDEBUG, aborts; under NDEBUG it returns and the call degrades.
    WLX_Error_Fn error_handler;
    void        *error_user;
    size_t       error_count;                       // reports since the context was zeroed
    WLX_Id       error_sites[WLX_ERROR_SITES_MAX];  // sites the default sink has printed
    int          error_sites_count;
    bool         error_sites_full;                  // the suppression line went out
    // Caller site of the entry in progress, set around the slot fetch a
    // widget or nested begin makes, so a report from the site-less fetch
    // names the caller; NULL between entries.
    const char  *site_file;
    int          site_line;

    // Theme - NULL means use &wlx_theme_dark (set automatically in wlx_begin)
    const WLX_Theme *theme;

    // Debug context - heap-allocated under WLX_DEBUG, NULL in release builds.
    // See the debug implementation section at the end of this file.
    struct WLX_Debug_Context *dbg;

    // Perf context - heap-allocated under WLX_PERF, NULL otherwise.
    // See the perf implementation section at the end of this file.
    struct WLX_Perf_Context *perf;

    // Frame check context - heap-allocated under WLX_FRAME_CHECK, NULL
    // otherwise. See the frame check implementation section at the end of
    // this file.
    struct WLX_Frame_Check_Context *frame_check;
} WLX_Context;

// ============================================================================
// Performance counters (WLX_PERF)
//
// The per-frame perf record, its timer and the arena and command tallies it
// keeps; compiled in only under WLX_PERF. It follows the internals because it
// counts them.
// ============================================================================

#ifdef WLX_PERF
// The perf frame's index for each sub-arena: WLX_ARENA_SLOT_SIZE_OFFSETS,
// WLX_ARENA_DYN_OFFSETS, ... in the X-macro's order.
typedef enum {
#define WLX_ARENA_GROUP_NAME(name, group, item_size, alloc_group) WLX_ARENA_##group,
    WLX_ARENA_POOL_FIELDS(WLX_ARENA_GROUP_NAME)
#undef WLX_ARENA_GROUP_NAME
    WLX_ARENA_GROUP_COUNT,
} WLX_Arena_Group;
#endif

#ifdef WLX_PERF
typedef struct {
    uint64_t total_ns;
    uint64_t begin_ns;
    uint64_t input_ns;
    uint64_t user_build_ns;
    uint64_t end_ns;
    uint64_t range_accum_ns;
    uint64_t offset_lookup_ns;
    uint64_t dispatch_ns;
    uint64_t backend_callback_ns;
} WLX_Perf_Phase_Timings;

typedef struct {
    uint64_t total_commands;
    uint64_t command_ranges;
    uint64_t by_type[WLX_CMD_TYPE_COUNT];
} WLX_Perf_Command_Stats;

typedef struct {
    // Every backend text call the core makes, at the one place each is
    // dispatched: measure_text (the widgets' and the layout pipeline's
    // prefix measures alike) and measure_text_advances.
    uint64_t measure_calls;
    uint64_t measured_bytes;
    uint64_t advances_calls;
    uint64_t advances_bytes;    // the runs those calls were asked to fill
    uint64_t emitted_text_commands;
    uint64_t emitted_text_bytes;
    uint64_t fitted_text_runs;
} WLX_Perf_Text_Stats;

typedef struct {
    size_t count;
    size_t capacity;
    size_t high_water;
    size_t grow_count;
    size_t bytes_used;
    size_t bytes_capacity;
} WLX_Perf_Arena_Stats;

// Persistent per-id storage the context holds at frame end: state map
// entries and slot capacity, live editor line indices and text undo journals
// (a reclaimed widget's item, retired in place for reuse, is not counted).
typedef struct {
    size_t entries;
    size_t capacity;
    size_t editor_indices;
    size_t undo_journals;
} WLX_Perf_State_Stats;

typedef struct {
    uint64_t frame_index;
    bool timer_available;
    WLX_Perf_Phase_Timings timings;
    WLX_Perf_Command_Stats commands;
    WLX_Perf_Text_Stats text;
    WLX_Perf_Arena_Stats arena[WLX_ARENA_GROUP_COUNT];
    WLX_Perf_Allocator_Stats allocator;
    WLX_Perf_State_Stats state;
} WLX_Perf_Frame;
#endif

#ifdef WLX_PERF
WLXDEF void wlx_perf_set_timer(WLX_Context *ctx, WLX_Perf_Timestamp_Fn timestamp_fn, void *user);
WLXDEF const WLX_Perf_Frame *wlx_perf_get_last_frame(const WLX_Context *ctx);
WLXDEF void wlx_perf_reset(WLX_Context *ctx);
#endif

// ============================================================================
// Context queries
//
// Inline queries that read the complete WLX_Context.
// ============================================================================

// The required callbacks, the first group of WLX_Backend. The optional ones
// (draw_circle, draw_ring and the rest of the second group) are excluded: a
// NULL there takes its fallback.
static inline bool wlx_backend_is_ready(const WLX_Context *ctx) {
    return ctx != NULL &&
        ctx->backend.draw_rect != NULL &&
        ctx->backend.draw_rect_lines != NULL &&
        ctx->backend.draw_rect_rounded != NULL &&
        ctx->backend.draw_rect_rounded_lines != NULL &&
        ctx->backend.draw_line != NULL &&
        ctx->backend.draw_text != NULL &&
        ctx->backend.measure_text != NULL &&
        ctx->backend.draw_texture != NULL &&
        ctx->backend.begin_scissor != NULL &&
        ctx->backend.end_scissor != NULL &&
        ctx->backend.get_frame_time != NULL;
    }

#ifdef __cplusplus
} // extern "C"
#endif

#endif // WOLLIX_H_


////////////////////////////////////////////////////////////////////////////
// IMPLEMENTATION
#ifdef WOLLIX_IMPLEMENTATION
// Expanded once per translation unit: a second include of the header in
// the file that defines WOLLIX_IMPLEMENTATION adds nothing.
#ifndef WOLLIX_IMPLEMENTATION_DONE
#define WOLLIX_IMPLEMENTATION_DONE
#include <math.h>

// ============================================================================
// Utility
//
// Colour arithmetic, the diagnostic hook macros, and the entry points of the
// optional WLX_DEBUG, WLX_PERF and WLX_FRAME_CHECK implementations at the end
// of the file.
// ============================================================================

// Debug hook macros - expand to helper calls under WLX_DEBUG, no-ops otherwise.
// Defined here so core implementation functions can use them unconditionally.
// The actual helper functions are defined in the debug implementation section
// at the end of the file.
#ifdef WLX_DEBUG
  #define WLX_DBG(fn, ...) wlx_dbg_##fn(__VA_ARGS__)
#else
  #define WLX_DBG(fn, ...) ((void)0)
#endif

// Option structs built from their defaults macro or defaults function carry
// from_defaults = true. A zero-initialised struct reaching a widget entry
// holds zeros where the defaults are non-zero; under WLX_DEBUG the entry
// warns once per call site (entries without a call site key on their name).
#ifdef WLX_DEBUG
  #define WLX_DBG_OPT_DEFAULTS(ctx, opt, entry, defaults_fn, file, line) \
      wlx_dbg_opt_defaults((ctx), (opt).from_defaults, (entry), (defaults_fn), (file), (line))
#else
  #define WLX_DBG_OPT_DEFAULTS(ctx, opt, entry, defaults_fn, file, line) ((void)0)
#endif

#ifdef WLX_PERF
    #define WLX_PERF_HOOK(fn, ...) wlx_perf_##fn(__VA_ARGS__)
#else
    #define WLX_PERF_HOOK(fn, ...) ((void)0)
#endif

// Frame check hooks (WLX_FRAME_CHECK): called unconditionally by the core,
// compiled away otherwise, their arguments never evaluated. The functions
// are in the frame check implementation section at the end of the file.
#ifdef WLX_FRAME_CHECK
    #define WLX_FRAME_CHECK_HOOK(fn, ...) wlx_frame_check_##fn(__VA_ARGS__)
#else
    #define WLX_FRAME_CHECK_HOOK(fn, ...) ((void)0)
#endif

// Wrap one backend callback body in a timed scope against an adapter's
// WLX_Perf_Backend_Clock: BEGIN declares the start sample, END (one per
// exit path) accumulates into the given duration field. Outside WLX_PERF
// both expand to no-ops and their arguments are never evaluated, so call
// sites may name perf-only symbols unconditionally. A perf build that
// opens a scope and never closes one leaves the start sample unused and
// -Wall reports it.
#ifdef WLX_PERF
    #define WLX_PERF_SCOPE_BEGIN(clock) \
        uint64_t wlx_perf_scope_start_ns_ = wlx_perf_backend_time_begin(clock)
    #define WLX_PERF_SCOPE_END(clock, total_ptr) \
        wlx_perf_backend_time_end((clock), wlx_perf_scope_start_ns_, (total_ptr))
#else
    #define WLX_PERF_SCOPE_BEGIN(clock) ((void)0)
    #define WLX_PERF_SCOPE_END(clock, total_ptr) ((void)0)
#endif

// Forward declarations for the frame check hooks (defined at end of file).
#ifdef WLX_FRAME_CHECK
static void wlx_frame_check_begin(WLX_Context *ctx);
static void wlx_frame_check_replay_begin(WLX_Context *ctx);
static void wlx_frame_check_record(WLX_Context *ctx, int kind, uint64_t digest, WLX_Rect where);
static void wlx_frame_check_finish(WLX_Context *ctx, bool output_changed, bool input_active);
static void wlx_frame_check_destroy(WLX_Context *ctx);
static WLX_Rect wlx_frame_check_cmd_rect(const WLX_Cmd *c);
#endif

// Forward declarations for debug hook functions (defined at end of file).
#ifdef WLX_DEBUG
static inline void wlx_dbg_init(WLX_Context *ctx);
static inline void wlx_dbg_destroy(WLX_Context *ctx);
static inline void wlx_dbg_error_handler_enter(WLX_Context *ctx);
static inline void wlx_dbg_error_handler_leave(WLX_Context *ctx);
static inline void wlx_dbg_warn(WLX_Context *ctx, const char *file, int line, const char *fmt, ...);
static inline bool wlx_dbg_warn_once(WLX_Context *ctx, const char *file, int line, const char *fmt, ...);
static inline void wlx_dbg_opt_defaults(WLX_Context *ctx, bool from_defaults, const char *entry,
    const char *defaults_fn, const char *file, int line);
static inline void wlx_dbg_frame_begin(WLX_Context *ctx);
static inline void wlx_dbg_interaction_id(WLX_Context *ctx, WLX_Id base, const char *file, int line);
static inline void wlx_dbg_layout_begin(WLX_Context *ctx, int vb_force,
    const WLX_Slot_Size *sizes, size_t count, int orient, const char *file, int line);
static inline void wlx_dbg_layout_end(WLX_Context *ctx);
static inline void wlx_dbg_auto_slot(WLX_Context *ctx, float px, int kind, float total, float used);
static inline void wlx_dbg_slot_overflow(WLX_Context *ctx, const WLX_Layout *l, const char *file, int line);
static inline void wlx_dbg_widget_begin(WLX_Context *ctx, WLX_Rect cell, float height, bool overflow, const char *file, int line);
static inline void wlx_dbg_split_begin(WLX_Context *ctx);
static inline void wlx_dbg_split_suppress_warn(WLX_Context *ctx, bool suppress);
static inline void wlx_dbg_companions_retire(WLX_Context *ctx);
#endif // WLX_DEBUG

#ifdef WLX_PERF
static inline void wlx_perf_frame_begin(WLX_Context *ctx);
static inline void wlx_perf_input_begin(WLX_Context *ctx);
static inline void wlx_perf_input_end(WLX_Context *ctx);
static inline void wlx_perf_begin_end(WLX_Context *ctx);
static inline void wlx_perf_end_begin(WLX_Context *ctx);
static inline void wlx_perf_range_begin(WLX_Context *ctx);
static inline void wlx_perf_range_end(WLX_Context *ctx);
static inline void wlx_perf_offset_begin(WLX_Context *ctx);
static inline void wlx_perf_offset_end(WLX_Context *ctx);
static inline void wlx_perf_dispatch_begin(WLX_Context *ctx);
static inline void wlx_perf_dispatch_end(WLX_Context *ctx);
static inline void wlx_perf_backend_callback_begin(WLX_Context *ctx, WLX_Cmd_Type type);
static inline void wlx_perf_backend_callback_end(WLX_Context *ctx, WLX_Cmd_Type type);
static inline void wlx_perf_command_record(WLX_Context *ctx, WLX_Cmd_Type type);
static inline void wlx_perf_text_measure(WLX_Context *ctx, size_t bytes);
static inline void wlx_perf_text_advances(WLX_Context *ctx, size_t bytes);
static inline void wlx_perf_text_command(WLX_Context *ctx, size_t bytes);
static inline void wlx_perf_text_run(WLX_Context *ctx, size_t bytes);
static inline void wlx_perf_frame_publish(WLX_Context *ctx);
static inline void wlx_perf_destroy(WLX_Context *ctx);
#endif

static inline uint8_t wlx_clamp_u8(int value) {
    if (value < 0) return 0;
    if (value > 255) return 255;
    return (uint8_t)value;
}

// Adjust color brightness by factor in [-1.0, 1.0].
// Positive: lerp toward white  (0.0 = unchanged, 1.0 = white).
// Negative: scale toward black (0.0 = unchanged, -1.0 = black).
static inline WLX_Color wlx_color_brightness(WLX_Color color, float factor) {
    if (factor < -1.0f) factor = -1.0f;
    if (factor > 1.0f) factor = 1.0f;

    WLX_Color result = color;

    if (factor < 0.0f) {
        float scale = 1.0f + factor;
        result.r = wlx_clamp_u8((int)roundf((float)color.r * scale));
        result.g = wlx_clamp_u8((int)roundf((float)color.g * scale));
        result.b = wlx_clamp_u8((int)roundf((float)color.b * scale));
    } else {
        result.r = wlx_clamp_u8((int)roundf((float)color.r + (255.0f - (float)color.r) * factor));
        result.g = wlx_clamp_u8((int)roundf((float)color.g + (255.0f - (float)color.g) * factor));
        result.b = wlx_clamp_u8((int)roundf((float)color.b + (255.0f - (float)color.b) * factor));
    }

    return result;
}

static inline WLX_Color wlx_color_apply_opacity(WLX_Color c, float opacity) {
    if (opacity >= 1.0f) return c;
    if (opacity <= 0.0f) return (WLX_Color){ c.r, c.g, c.b, 0 };
    c.a = wlx_clamp_u8((int)roundf((float)c.a * opacity));
    return c;
}

// Linear interpolate every channel of two colors. t clamps to [0, 1].
static inline WLX_Color wlx_color_lerp(WLX_Color a, WLX_Color b, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    WLX_Color r;
    r.r = wlx_clamp_u8((int)((float)a.r + ((float)b.r - (float)a.r) * t + 0.5f));
    r.g = wlx_clamp_u8((int)((float)a.g + ((float)b.g - (float)a.g) * t + 0.5f));
    r.b = wlx_clamp_u8((int)((float)a.b + ((float)b.b - (float)a.b) * t + 0.5f));
    r.a = wlx_clamp_u8((int)((float)a.a + ((float)b.a - (float)a.a) * t + 0.5f));
    return r;
}

// Hover-state brightness tint. Returns the input color unchanged when hover
// is false or disabled is true; otherwise returns wlx_color_brightness(c,
// brightness). Centralizes the (hover && !disabled) gate so it stays in
// sync across widgets when future visual states (pressed, focus) join.
static inline WLX_Color wlx_color_hover_tint(
    WLX_Color c, bool hover, bool disabled, float brightness)
{
    return (hover && !disabled) ? wlx_color_brightness(c, brightness) : c;
}

static inline float wlx_clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

// ============================================================================
// Identity and hashing
//
// The hashes ids are made of (FNV-1a, the id mix, the id stack hash), and the
// digest primitives the frame-demand comparison folds values with.
// ============================================================================

// Full-avalanche mix (the splitmix64 finalizer). Every widget id passes
// through it at the combine and the id stack applies it per push, so ids
// that differ by one call-site line or one pushed value differ in every bit.
static inline WLX_Id wlx_id_mix(WLX_Id x) {
    x ^= x >> 30;
    x *= 0xbf58476d1ce4e5b9ull;
    x ^= x >> 27;
    x *= 0x94d049bb133111ebull;
    x ^= x >> 31;
    return x;
}

// FNV-1a 64: the offset basis and the step for one byte, shared by the
// call-site walk below (to the NUL, in one pass) and wlx_hash_fnv1a64.
#define WLX_FNV1A64_BASIS 0xcbf29ce484222325ull
static inline uint64_t wlx_fnv1a64_step(uint64_t h, unsigned char byte) {
    return (h ^ byte) * 0x100000001b3ull;
}

// Call-site hash: FNV-1a 64 over the path (walked to the NUL), mixed, then
// the line added. The mix comes before the
// line: a fold that stays linear in both lets two paths that differ in one
// character meet a fixed number of lines apart (a .c and its .h, 165 lines
// under djb2). FNV-1a rather than djb2 for the walk: djb2 maps paths of
// equal length such as "ab" and "bA" to one value, and then every line.
static WLX_Id wlx_hash_id(const char *file, int line) {
    WLX_Id hash = WLX_FNV1A64_BASIS;
    for (; *file; file++) hash = wlx_fnv1a64_step(hash, (unsigned char)*file);
    return wlx_id_mix(hash) + (WLX_Id)line;
}

// FNV-1a 64-bit over [bytes, bytes + len): the byte-content hash the backend
// measurement caches key their text with.
static inline uint64_t wlx_hash_fnv1a64(const char *bytes, size_t len) {
    uint64_t h = WLX_FNV1A64_BASIS;
    for (size_t i = 0; i < len; ++i) h = wlx_fnv1a64_step(h, (unsigned char)bytes[i]);
    return h;
}

// Digest folding for the frame-demand comparison: each value is combined
// into a running 64-bit digest through the id mixer, so two streams that
// differ in one value, or in the order of two values, differ in the result.
// Values are folded by name, never as struct memory: padding and inactive
// union members are not part of what a frame draws.
#define WLX_FRAME_DIGEST_SEED 0x243f6a8885a308d3ull
static inline uint64_t wlx_digest_u64(uint64_t h, uint64_t v) {
    return wlx_id_mix(h ^ (v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2)));
}
static inline uint64_t wlx_digest_i32(uint64_t h, int v) {
    return wlx_digest_u64(h, (uint64_t)(uint32_t)v);
}
// By bit pattern, with the two zeroes folded as one.
static inline uint64_t wlx_digest_f32(uint64_t h, float f) {
    uint32_t bits;
    if (f == 0.0f) f = 0.0f;
    memcpy(&bits, &f, sizeof bits);
    return wlx_digest_u64(h, (uint64_t)bits);
}
static inline uint64_t wlx_digest_rect(uint64_t h, WLX_Rect r) {
    h = wlx_digest_f32(h, r.x);
    h = wlx_digest_f32(h, r.y);
    h = wlx_digest_f32(h, r.w);
    return wlx_digest_f32(h, r.h);
}
static inline uint64_t wlx_digest_color(uint64_t h, WLX_Color c) {
    return wlx_digest_u64(h, ((uint64_t)c.r << 24) | ((uint64_t)c.g << 16)
                           | ((uint64_t)c.b << 8) | (uint64_t)c.a);
}
static inline uint64_t wlx_digest_bytes(uint64_t h, const char *bytes, size_t len) {
    h = wlx_digest_u64(h, (uint64_t)len);
    return wlx_digest_u64(h, wlx_hash_fnv1a64(bytes, len));
}
// A flag array, eight flags at a time: only a word with a flag set is
// folded, together with where it sits, so an array at rest (no key down,
// the usual case) costs a scan and one fold.
static inline uint64_t wlx_digest_bools(uint64_t h, const bool *flags, size_t count) {
    _Static_assert(sizeof(bool) == 1, "the flag arrays are read a word at a time");
    for (size_t i = 0; i < count; i += 8) {
        size_t n = count - i < 8 ? count - i : 8;
        uint64_t word = 0;
        memcpy(&word, flags + i, n);
        if (word == 0) continue;
        h = wlx_digest_u64(wlx_digest_u64(h, (uint64_t)i), word);
    }
    return wlx_digest_u64(h, (uint64_t)count);
}
// Whether any flag of an array is set, eight at a time: the one-frame key
// arrays raise the input event without entering the input digest.
static inline bool wlx_bools_any(const bool *flags, size_t count) {
    for (size_t i = 0; i < count; i += 8) {
        size_t n = count - i < 8 ? count - i : 8;
        uint64_t word = 0;
        memcpy(&word, flags + i, n);
        if (word != 0) return true;
    }
    return false;
}
// A NUL-terminated string inside a fixed array: its content up to the NUL.
static inline uint64_t wlx_digest_cstr(uint64_t h, const char *s, size_t cap) {
    size_t len = 0;
    while (len < cap && s[len] != '\0') len++;
    return wlx_digest_bytes(h, s, len);
}

// Hash for user-supplied string IDs (container `.id`, or a value for
// wlx_push_id): FNV-1a 64; NULL hashes to 0. Not djb2, which gives "ab" and
// "bA", and most short strings, the value of another string. No mix here:
// wlx_push_id mixes every value it pushes.
static inline WLX_Id wlx_hash_string(const char *s) {
    if (!s) return 0;
    return wlx_hash_fnv1a64(s, strlen(s));
}

// ---------------------------------------------------------------------------
// ID stack for loop disambiguation
// ---------------------------------------------------------------------------
// The stack stores running hashes, not the pushed values: each push folds
// its value into the hash below it through wlx_id_mix, so the hash of the
// whole stack is its top entry and reading it is O(1). The nonzero seed
// makes a push of 0 differ from no push, and the per-push mix makes stacks
// of different depth differ even when they share a suffix ([0, b] vs [b]).
#define WLX_ID_STACK_SEED 0x9e3779b97f4a7c15ull

static inline WLX_Id wlx_id_stack_hash(WLX_Context *ctx) {
    size_t n = ctx->arena.id_stack.count;
    return n > 0 ? wlx_pool_id_stack(ctx)[n - 1] : (WLX_Id)WLX_ID_STACK_SEED;
}

// Combine a call-site hash with the id stack hash. The final mix removes the
// structure of both inputs (the site hash puts adjacent lines one apart; an
// unmixed combine let a line step be undone by a pushed value about 64
// lower), so no relation between a line step and a pushed value makes two
// sites meet.
static inline WLX_Id wlx_combine_id_hash(WLX_Id base, WLX_Id stack) {
    return wlx_id_mix(base ^ stack);
}

// ============================================================================
// Layout record views
//
// The open layout records as the frame arenas hold them: the top and parent
// record, typed views of a record's offsets and content measures, its axis
// and slot predicates, and its pending slot style.
// ============================================================================

// The innermost open layout record, and the one enclosing it; NULL when the
// stack holds fewer layouts. Records live in the frame's layout pool, which
// grows by reallocation: a pointer from here is valid until the next layout
// push.
static inline WLX_Layout *wlx_layout_top(const WLX_Context *ctx) {
    size_t n = ctx->arena.layouts.count;
    return n > 0 ? &wlx_pool_layouts(ctx)[n - 1] : NULL;
}
static inline WLX_Layout *wlx_layout_parent(const WLX_Context *ctx) {
    size_t n = ctx->arena.layouts.count;
    return n > 1 ? &wlx_pool_layouts(ctx)[n - 2] : NULL;
}

// Accessors that derive WLX_Layout offset pointers from the slot_size_offsets
// sub-arena on demand. These replace cached pointer fields on WLX_Layout so
// the layout record does not have to be repaired after a sub-arena realloc.
static inline float *wlx_layout_offsets(const WLX_Context *ctx, const WLX_Layout *l) {
    if (l->linear.dynamic)
        return wlx_pool_dyn_offsets(ctx) + l->linear.slot_size_offsets_base;
    return wlx_pool_slot_size_offsets(ctx) + l->linear.slot_size_offsets_base;
}

static inline float *wlx_grid_row_offsets(const WLX_Context *ctx, const WLX_Layout *l) {
    if (l->grid.dynamic)
        return wlx_pool_dyn_offsets(ctx) + l->grid.row_offsets_base;
    return wlx_pool_slot_size_offsets(ctx) + l->grid.row_offsets_base;
}

static inline float *wlx_grid_col_offsets(const WLX_Context *ctx, const WLX_Layout *l) {
    return wlx_pool_slot_size_offsets(ctx) + l->grid.col_offsets_base;
}

static inline float *wlx_layout_content_measures(const WLX_Context *ctx, const WLX_Layout *l) {
    return wlx_pool_slot_size_offsets(ctx) + l->content_slot_measures_off;
}

static inline float *wlx_grid_row_content_heights(const WLX_Context *ctx, const WLX_Layout *l) {
    return wlx_pool_slot_size_offsets(ctx) + l->grid_row_content_heights_off;
}

// The buffer that sizes a grid's CONTENT columns; valid when
// has_grid_col_content_widths is set.
static inline float *wlx_grid_col_content_widths(const WLX_Context *ctx, const WLX_Layout *l) {
    return wlx_pool_slot_size_offsets(ctx) + l->grid_col_content_widths_off;
}

// Slot-size array a layout retained at begin (CONTENT pre-resolution or the
// fixed-kind retention path), re-derived from its byte-scratch offset on
// every read: the scratch sub-arena is realloc-grown, so any pointer taken
// at layout_begin may be stale by the time a child reads it. NULL when the
// layout retained no array. This is the only read path.
static inline const WLX_Slot_Size *wlx_layout_slot_sizes(const WLX_Context *ctx, const WLX_Layout *l) {
    if (!l->has_slot_sizes) return NULL;
    return (const WLX_Slot_Size *)&wlx_pool_scratch(ctx)[l->slot_sizes_scratch_off];
}

// Axis predicates for the "linear and HORZ / VERT" tests the layout core
// repeats; a grid answers false to both.
static inline bool wlx_layout_is_horz(const WLX_Layout *l) {
    return l->kind == WLX_LAYOUT_LINEAR && l->linear.orient == WLX_HORZ;
}
static inline bool wlx_layout_is_vert(const WLX_Layout *l) {
    return l->kind == WLX_LAYOUT_LINEAR && l->linear.orient == WLX_VERT;
}

// A linear layout's extent along its main axis.
static inline float wlx_layout_main_extent(const WLX_Layout *l) {
    assert(l->kind == WLX_LAYOUT_LINEAR && "main extent is a linear-layout notion");
    return (l->linear.orient == WLX_HORZ) ? l->rect.w : l->rect.h;
}

// True when slot `slot` of linear layout l is a tracked CONTENT slot:
// content sizes recorded, the slot inside both the layout and the measure
// table, and declared CONTENT.
static inline bool wlx_layout_slot_is_content(const WLX_Context *ctx, const WLX_Layout *l, size_t slot) {
    if (!l->has_content_slot_measures || slot >= l->count || slot >= WLX_CONTENT_SLOTS_MAX) return false;
    const WLX_Slot_Size *sizes = wlx_layout_slot_sizes(ctx, l);
    return sizes != NULL && sizes[slot].kind == WLX_SIZE_CONTENT;
}

// The col_sizes array a grid with a tracked CONTENT column retained at
// begin, re-derived from its byte-scratch offset on every read (as
// wlx_layout_slot_sizes is). NULL for every other layout.
static inline const WLX_Slot_Size *wlx_grid_col_content_sizes(const WLX_Context *ctx, const WLX_Layout *l) {
    if (!l->has_grid_col_content_widths) return NULL;
    return (const WLX_Slot_Size *)&wlx_pool_scratch(ctx)[l->grid_col_sizes_scratch_off];
}

// True when column `col` of grid l is a tracked CONTENT column.
static inline bool wlx_grid_col_is_content(const WLX_Context *ctx, const WLX_Layout *l, size_t col) {
    if (l->kind != WLX_LAYOUT_GRID || !l->has_grid_col_content_widths) return false;
    if (col >= l->grid.cols || col >= WLX_CONTENT_SLOTS_MAX) return false;
    return wlx_grid_col_content_sizes(ctx, l)[col].kind == WLX_SIZE_CONTENT;
}

// True when row `row` of grid l is a tracked CONTENT row (a grid retains
// its row sizes only when it tracks one).
static inline bool wlx_grid_row_is_content(const WLX_Context *ctx, const WLX_Layout *l, size_t row) {
    if (l->kind != WLX_LAYOUT_GRID || l->content_state == NULL) return false;
    if (row >= l->grid.rows || row >= WLX_CONTENT_SLOTS_MAX) return false;
    const WLX_Slot_Size *sizes = wlx_layout_slot_sizes(ctx, l);
    return sizes != NULL && sizes[row].kind == WLX_SIZE_CONTENT;
}

// The layout's pending slot style, cleared: each slot fetch takes it once,
// whether the slot is placed or refused.
static inline WLX_Pending_Slot_Style wlx_layout_take_pending(WLX_Layout *l) {
    WLX_Pending_Slot_Style p = l->pending_style;
    wlx_zero_struct(l->pending_style);
    return p;
}

// ============================================================================
// Contract errors
//
// The error surface: WLX_CONTRACT, the per-site report record, the default
// handler, the handler setters, and the argument checks the entries share.
// ============================================================================


// Caller-contract check. Yields the condition, reporting on failure first,
// so a site degrades in the same statement:
//   if (!WLX_CONTRACT(ctx, count > 0, WLX_ERR_UNBALANCED_END, "...")) return;
// The _AT form carries the caller's site when the entry records one.
#define WLX_CONTRACT(ctx, cond, code, msg) \
    ((cond) ? true : (wlx_error_report((ctx), (code), (msg), NULL, 0), false))
#define WLX_CONTRACT_AT(ctx, cond, code, msg, file, line) \
    ((cond) ? true : (wlx_error_report((ctx), (code), (msg), (file), (line)), false))

// Default sink dedup: true the first time this (code, message, caller site,
// layout site) is seen on the context. Once the table is full one suppression line
// goes out and every further new site is silent; the count and an installed
// handler are unaffected.
static bool wlx_error_site_first_seen(WLX_Context *ctx, const WLX_Error *e) {
    // Messages are static strings, so the pointer identifies the violation;
    // two different violations at one site and code print one line each.
    WLX_Id key = wlx_id_mix((WLX_Id)e->code
        ^ wlx_id_mix((WLX_Id)(uintptr_t)e->message)
        ^ wlx_id_mix(wlx_hash_id(e->file != NULL ? e->file : "", e->line))
        ^ (wlx_id_mix(wlx_hash_id(e->layout_file != NULL ? e->layout_file : "", e->layout_line)) << 1));
    for (int i = 0; i < ctx->error_sites_count; i++) {
        if (ctx->error_sites[i] == key) return false;
    }
    if (ctx->error_sites_count < WLX_ERROR_SITES_MAX) {
        ctx->error_sites[ctx->error_sites_count++] = key;
        return true;
    }
    if (!ctx->error_sites_full) {
        ctx->error_sites_full = true;
        WLX_ERROR_PRINT("wollix error: further error sites suppressed (WLX_ERROR_SITES_MAX reached)");
    }
    return false;
}

// The default handler: one line naming the caller site when known, the
// message, and the layout's begin site when known. A build without NDEBUG
// then stops at the site, as assert() did; a build with NDEBUG returns and
// the call degrades.
static void wlx_error_default_handler(const WLX_Error *e, void *user) {
    char buf[WLX_DIAG_LINE_CAP];
    int n;
    WLX_UNUSED(user);
    if (e->file != NULL) {
        n = snprintf(buf, sizeof buf, "%s:%d: wollix error: %s", e->file, e->line, e->message);
    } else {
        n = snprintf(buf, sizeof buf, "wollix error: %s", e->message);
    }
    if (n < 0) n = 0;
    if ((size_t)n >= sizeof buf) n = (int)sizeof buf - 1;
    if (e->layout_file != NULL) {
        snprintf(buf + n, sizeof buf - (size_t)n, " (layout begun at %s:%d)",
                 e->layout_file, e->layout_line);
    }
    WLX_ERROR_PRINT(buf);
#ifndef NDEBUG
    abort();
#endif
}

static void wlx_error_report(WLX_Context *ctx, WLX_Error_Code code, const char *msg,
                             const char *file, int line)
{
    WLX_Error e;
    e.code        = code;
    e.message     = msg;
    e.file        = (file != NULL) ? file : ctx->site_file;
    e.line        = (file != NULL) ? line : ctx->site_line;
    e.layout_file = NULL;
    e.layout_line = 0;
    if (ctx->arena.layouts.count > 0 && ctx->arena.layouts.items != NULL) {
        const WLX_Layout *l = wlx_layout_top(ctx);
        e.layout_file = l->file;
        e.layout_line = l->line;
    }
    ctx->error_count++;
    if (ctx->error_handler != NULL) {
        WLX_DBG(error_handler_enter, ctx);
        ctx->error_handler(&e, ctx->error_user);
        WLX_DBG(error_handler_leave, ctx);
    } else if (wlx_error_site_first_seen(ctx, &e)) {
        wlx_error_default_handler(&e, NULL);
    }
}

// A slot, row or column count is at least 1 and at most WLX_MAX_SLOT_COUNT
// (a negative int arrives here as a huge size_t). A bad count is reported
// and clamped to 1, the smallest shape every downstream path accepts.
static inline size_t wlx_contract_count(WLX_Context *ctx, size_t count, const char *msg,
                                        const char *file, int line) {
    if (!WLX_CONTRACT_AT(ctx, count > 0 && count <= WLX_MAX_SLOT_COUNT, WLX_ERR_BAD_ARGUMENT,
            msg, file, line))
        return 1;
    return count;
}

// A pixel size that must be positive is reported and clamped to 1 px.
static inline float wlx_contract_positive_px(WLX_Context *ctx, float px, const char *msg,
                                             const char *file, int line) {
    if (!WLX_CONTRACT_AT(ctx, px > 0.0f, WLX_ERR_BAD_ARGUMENT, msg, file, line))
        return 1.0f;
    return px;
}

// A pixel size that must not be negative (0 means something, as the auto
// layout's variable-size mode) is reported and clamped to 1 px.
static inline float wlx_contract_nonneg_px(WLX_Context *ctx, float px, const char *msg,
                                           const char *file, int line) {
    if (!WLX_CONTRACT_AT(ctx, px >= 0.0f, WLX_ERR_BAD_ARGUMENT, msg, file, line))
        return 1.0f;
    return px;
}

// The open layout of `kind` for an entry valid only inside one. No layout
// open is reported as WLX_ERR_NO_LAYOUT; another kind, or a fixed layout
// where need_dynamic asks for an auto one, as WLX_ERR_BAD_ARGUMENT; either
// at file / line (NULL, 0 for an entry that records no site). NULL after
// the report.
static WLX_Layout *wlx_contract_layout(WLX_Context *ctx, WLX_Layout_Kind kind, bool need_dynamic,
    const char *msg_none, const char *msg_kind, const char *file, int line)
{
    WLX_Layout *l = wlx_layout_top(ctx);
    if (!WLX_CONTRACT_AT(ctx, l != NULL, WLX_ERR_NO_LAYOUT, msg_none, file, line))
        return NULL;
    bool fits = l->kind == kind && (!need_dynamic
        || (kind == WLX_LAYOUT_GRID ? l->grid.dynamic : l->linear.dynamic));
    if (!WLX_CONTRACT_AT(ctx, fits, WLX_ERR_BAD_ARGUMENT, msg_kind, file, line))
        return NULL;
    return l;
}

WLXDEF void wlx_set_error_handler(WLX_Context *ctx, WLX_Error_Fn fn, void *user) {
    ctx->error_handler = fn;
    ctx->error_user    = user;
}

WLXDEF size_t wlx_error_count(const WLX_Context *ctx) {
    return ctx->error_count;
}

// ============================================================================
// Frame arenas
//
// The sub-arena (a growable typed buffer) and the pool of them a context
// owns: init, growth, reset and destroy, and the frame scratch carved from
// it.
// ============================================================================

#define wlx_sub_arena_at(sa, type, index) \
    (&((type *)((sa)->items))[(index)])

#define wlx_sub_arena_bytes_at(sa, type, byte_off) \
    ((type *)((uint8_t *)((sa)->items) + (byte_off)))

static inline void wlx_sub_arena_init(WLX_Sub_Arena *sa, size_t item_size,
    WLX_Allocator *allocator)
{
    assert(sa != NULL);
    assert(item_size > 0 && "WLX_Sub_Arena item_size must be > 0");
    sa->items = NULL;
    sa->count = 0;
    sa->capacity = 0;
    sa->item_size = item_size;
    sa->high_water = 0;
    sa->grows = 0;
    sa->allocator = allocator;
}

static inline void wlx_sub_arena_reserve(WLX_Sub_Arena *sa, size_t needed) {
    size_t new_capacity;
    size_t old_bytes;
    size_t new_bytes;
    void *new_items = NULL;

    assert(sa != NULL);
    assert(sa->item_size > 0 && "WLX_Sub_Arena item_size must be > 0");

    if (needed <= sa->capacity) return;

    new_capacity = wlx_grow_cap(sa->capacity, WLX_DA_INIT_CAP, needed,
        "size_t overflow in sub-arena reserve");

    WLX_HARD_ASSERT(new_capacity <= SIZE_MAX / sa->item_size,
        "size_t overflow in sub-arena bytes");
    old_bytes = sa->capacity * sa->item_size;
    new_bytes = new_capacity * sa->item_size;

    if (sa->allocator != NULL) {
        if (sa->items == NULL && sa->allocator->alloc != NULL) {
            new_items = sa->allocator->alloc(new_bytes, sa->allocator->user);
            #ifdef WLX_PERF
                if (new_items != NULL) wlx_perf_note_alloc(new_bytes);
            #endif
        } else if (sa->allocator->realloc != NULL) {
            new_items = sa->allocator->realloc(sa->items, old_bytes, new_bytes,
                sa->allocator->user);
            #ifdef WLX_PERF
                if (new_items != NULL) wlx_perf_note_realloc(new_bytes);
            #endif
        } else if (sa->allocator->alloc != NULL) {
            new_items = sa->allocator->alloc(new_bytes, sa->allocator->user);
            #ifdef WLX_PERF
                if (new_items != NULL) wlx_perf_note_alloc(new_bytes);
            #endif
            if (new_items != NULL && sa->items != NULL && old_bytes > 0) {
                memcpy(new_items, sa->items, old_bytes);
                if (sa->allocator->free != NULL) {
                    #ifdef WLX_PERF
                        wlx_perf_note_free(sa->items);
                    #endif
                    sa->allocator->free(sa->items, old_bytes, sa->allocator->user);
                }
            }
        }
    } else {
        new_items = wlx_realloc(sa->items, new_bytes);
    }

    WLX_HARD_ASSERT(new_items != NULL, "Unable to allocate more RAM");
    sa->items = new_items;
    sa->capacity = new_capacity;
    sa->grows++;
}

static inline size_t wlx_sub_arena_alloc(WLX_Sub_Arena *sa, size_t n) {
    size_t base;

    assert(sa != NULL);
    WLX_HARD_ASSERT(n == 0 || sa->count <= SIZE_MAX - n,
        "size_t overflow in sub-arena alloc count");

    base = sa->count;
    wlx_sub_arena_reserve(sa, sa->count + n);
    sa->count += n;
    if (sa->count > sa->high_water) sa->high_water = sa->count;
    return base;
}

static inline size_t wlx_sub_arena_alloc_bytes(WLX_Sub_Arena *sa,
    size_t size, size_t align)
{
    size_t mask;
    size_t aligned;
    size_t needed;

    assert(sa != NULL);
    assert(sa->item_size == 1 && "wlx_sub_arena_alloc_bytes requires item_size == 1");

    if (align == 0) align = 1;
    assert((align & (align - 1)) == 0 && "align must be a power of two");

    mask = align - 1;
    WLX_HARD_ASSERT(sa->count <= SIZE_MAX - mask,
        "size_t overflow aligning sub-arena byte offset");
    aligned = (sa->count + mask) & ~mask;
    WLX_HARD_ASSERT(size <= SIZE_MAX - aligned,
        "size_t overflow in sub-arena byte size");
    needed = aligned + size;

    wlx_sub_arena_reserve(sa, needed);
    sa->count = needed;
    if (sa->count > sa->high_water) sa->high_water = sa->count;
    return aligned;
}

// Grow the arena so elements [0, needed) are live: reserves capacity,
// advances count to `needed` (never shrinks), and updates the high-water
// mark. For dynamic layouts that append at absolute offsets instead of
// bump-allocating from the current end.
static inline void wlx_sub_arena_extend_to(WLX_Sub_Arena *sa, size_t needed) {
    assert(sa != NULL);
    wlx_sub_arena_reserve(sa, needed);
    if (needed > sa->count) sa->count = needed;
    if (sa->count > sa->high_water) sa->high_water = sa->count;
}

static inline void wlx_sub_arena_reset(WLX_Sub_Arena *sa) {
    assert(sa != NULL);
    sa->count = 0;
}

static inline void wlx_sub_arena_destroy(WLX_Sub_Arena *sa) {
    assert(sa != NULL);
    if (sa->items != NULL) {
        size_t bytes = sa->capacity * sa->item_size;
        if (sa->allocator != NULL) {
            if (sa->allocator->free != NULL) {
                sa->allocator->free(sa->items, bytes, sa->allocator->user);
            }
        } else {
            wlx_free(sa->items);
        }
    }
    wlx_zero_struct(*sa);
}

static inline void wlx_arena_pool_init(WLX_Arena_Pool *pool,
    const WLX_Arena_Pool_Config *cfg)
{
    WLX_Allocator *contig = cfg ? cfg->contiguous : NULL;
    WLX_Allocator *gen    = cfg ? cfg->general    : NULL;
    assert(pool != NULL);
#define WLX_ARENA_INIT(name, group, item_size, alloc_group) wlx_sub_arena_init(&pool->name, (item_size), (alloc_group));
    WLX_ARENA_POOL_FIELDS(WLX_ARENA_INIT)
#undef WLX_ARENA_INIT
}

static inline void wlx_arena_pool_reset(WLX_Arena_Pool *pool) {
    assert(pool != NULL);
#define WLX_ARENA_RESET(name, group, item_size, alloc_group) wlx_sub_arena_reset(&pool->name);
    WLX_ARENA_POOL_FIELDS(WLX_ARENA_RESET)
#undef WLX_ARENA_RESET
}

static inline void wlx_arena_pool_destroy(WLX_Arena_Pool *pool) {
    assert(pool != NULL);
#define WLX_ARENA_DESTROY(name, group, item_size, alloc_group) wlx_sub_arena_destroy(&pool->name);
    WLX_ARENA_POOL_FIELDS(WLX_ARENA_DESTROY)
#undef WLX_ARENA_DESTROY
}


// Reserve `n` floats from the slot-size-offsets sub-arena and return the
// index of the first. Only the index leaves: the arena is realloc-grown,
// so a pointer taken here dangles after the next reservation. Re-derive
// with wlx_pool_slot_size_offsets(ctx) + index at each use. The arena is
// never freed - it is reset (count = 0) each frame in wlx_begin().
static inline size_t wlx_scratch_reserve(WLX_Context *ctx, size_t n) {
    assert(ctx != NULL);
    assert(n > 0 && n <= WLX_MAX_SLOT_COUNT && "unreasonable scratch reserve - did you pass a negative count?");
    return wlx_sub_arena_alloc(&ctx->arena.slot_size_offsets, n);
}

// Reserve `size` bytes (with `align` alignment) from the generic byte scratch
// arena, reset each frame in wlx_begin() like the slot-size-offsets arena.
// The pointer is valid until the next byte-scratch allocation.
static inline void *wlx_scratch_alloc_bytes(WLX_Context *ctx, size_t size, size_t align) {
    assert(ctx != NULL);
    assert(size > 0);
    size_t off = wlx_sub_arena_alloc_bytes(&ctx->arena.scratch, size, align);
    return &wlx_pool_scratch(ctx)[off];
}

// ============================================================================
// Persistent state
//
// The records widgets keep between frames, the container scope ids, the id
// and opacity stacks, a call site's widget id, and the state map: lookup,
// growth, block recycling, the per-frame sweep and eviction, and
// wlx_get_state.
// ============================================================================

// Widget state: the persistent records the widgets keep between frames
// (wlx_get_state). They are internal: no public signature takes one.

// One scrollbar thumb's drag gesture, embedded by every thumb owner (the
// text widgets' vertical bar, the editor's horizontal bar, scroll panels).
// POD; the zero value is idle, and a release returns it to zero.
typedef struct {
    bool active;         // a press on the thumb is held
    float offset;        // pointer offset from the thumb start at the press
    float from;          // where the pointer was at the press, along the track
    bool moved;          // it has been elsewhere since
    // Content length the drag maps through, frozen at the press by an owner
    // whose live range follows the drag's own output; 0 = the live range.
    float frozen_range;
} WLX_Thumb_Drag;

// Shared caret/selection/gesture state for text-editing widgets. POD; the
// zero value is the default state. Embedded FIRST in each widget state so
// the zero-fill contract of wlx_get_state_impl covers it unchanged.
typedef struct {
    // Selection covers [min(anchor, cursor_pos), max(anchor, cursor_pos));
    // empty when both are equal. The anchor is the fixed end, the cursor the
    // moving end. Both are byte offsets into the widget's plain text.
    size_t cursor_pos;
    size_t selection_anchor;
    float cursor_blink_time;
    // Mouse selection: true while the press that started inside the field is
    // still held, so dragging keeps extending the selection.
    bool mouse_selecting;
    // The previous frame of the drag was past the band edge with room to
    // scroll: this frame's step follows the frame time. False on the first
    // such frame, which steps nothing.
    bool drag_scrolling;
    // Multi-click detection: seconds accumulated since the previous click,
    // the text offset it landed on, and the running click count (1 = caret,
    // 2 = word, 3 = select all).
    float last_click_time;
    size_t last_click_pos;
    int click_count;
    // Sticky column for UP/DOWN caret motion: the x position the caret aims
    // for on vertical moves, so traversing a shorter line does not lose the
    // column. Valid until the next horizontal caret change; the
    // vertical-motion path is the only setter.
    float preferred_x;
    bool preferred_x_valid;
    // Previous frame's caret offset: caret-follow compares against it to
    // detect motion and keep the caret inside the view.
    size_t prev_cursor_pos;
    // Vertical scrollbar thumb drag gesture.
    WLX_Thumb_Drag vbar;
    // Composition: the tentative span the input method's current string
    // occupies in the buffer. Ordinary bytes to every consumer, never
    // journaled; dropped and re-applied by the key handler on a frame that
    // changes the string or commits, kept in place while the string is
    // held, adopted as typed text by a widget that holds one without focus.
    // preedit_doc_len is the document length right after the span was
    // applied and preedit_revision the caller's revision then: a different
    // length or revision next frame means the buffer changed outside the
    // widget, and the span is forgotten rather than deleted. preedit_len 0
    // = no composition; while it is not 0 the keys and the mouse belong to
    // the input method (wlx_text_edit_composing).
    size_t preedit_start;
    size_t preedit_len;
    size_t preedit_doc_len;
    uint32_t preedit_revision;
} WLX_Text_Edit_State;

typedef struct {
    WLX_Text_Edit_State caret;
    // Vertical scroll (multiline): pixels of content hidden above the text
    // band, clamped to [0, content_h - band_h]. Wheel scrolling moves the
    // view alone; caret-follow drags it back to the caret line.
    float scroll_y;
    // Horizontal scroll (single-line): pixels of content hidden left of
    // the band, clamped to [0, content_w - band_w]; 0 while the field is
    // not focused. Caret-follow keeps the caret inside the band.
    float scroll_x;
    // Scrollbar visibility of the previous frame: seeds the wrap-mode
    // probe-width prediction for the line build, so a steadily overflowing
    // field pays one build per frame instead of two.
    bool sb_was_visible;
} WLX_Inputbox_State;

typedef struct WLX_Scroll_Panel_State {
    float scroll_offset;
    float content_height;
    bool auto_height;
    WLX_Rect panel_rect;
    WLX_Thumb_Drag vbar;      // scrollbar thumb drag gesture
    bool hovered;            // mouse is over this panel's rect this frame
    float wheel_scroll_speed;
    bool pushed_scope;        // true when a scope id was pushed at begin; popped in wlx_scroll_panel_end

} WLX_Scroll_Panel_State;

// Persistent per-id menu state. item_count is last frame's item tally; it
// sizes the menu chrome, which therefore adapts one frame after the item
// list changes.
typedef struct {
    int  item_count;
    bool was_open;   // menu body was built last frame (guards the open-press frame)
} WLX_Menu_State;

// Persistent per-id dropdown state.
typedef struct {
    bool open;   // the option list overlay is showing
} WLX_Dropdown_State;

// Persistent per-id tooltip state.
typedef struct {
    float    hover_time;   // seconds the pointer has been over the anchor
    bool     hovering;     // the pointer was over the anchor at the previous call
    uint32_t last_frame;   // the frame index of the previous call
} WLX_Tooltip_State;

// Scope-id push/pop helpers: convert an optional string `id` into an id-stack
// push, and remember whether a push happened so the matching pop can be a
// single-condition branch. Used by every frame helper that supports a `.id`
// scope (widget, layout, scroll-panel). The returned bool is the only state
// the caller must retain.
static inline bool wlx_scope_push(WLX_Context *ctx, const char *id) {
    if (!id) return false;
    wlx_push_id(ctx, wlx_hash_string(id));
    return true;
}

static inline void wlx_scope_pop(WLX_Context *ctx, bool was_pushed) {
    if (was_pushed) wlx_pop_id(ctx);
}

WLXDEF void wlx_push_id(WLX_Context *ctx, WLX_Id id) {
    // Read the top first: the push grows the stack before it evaluates
    // the value.
    WLX_Id top = wlx_id_stack_hash(ctx);
    wlx_pool_push(&ctx->arena.id_stack, WLX_Id, wlx_combine_id_hash(id, top));
}

WLXDEF void wlx_pop_id(WLX_Context *ctx) {
    if (!WLX_CONTRACT(ctx, ctx->arena.id_stack.count > 0, WLX_ERR_UNBALANCED_END,
            "wlx_pop_id without a matching wlx_push_id"))
        return;
    ctx->arena.id_stack.count--;
}

WLXDEF void wlx_push_opacity(WLX_Context *ctx, float opacity) {
    float parent = wlx_opacity(ctx);
    wlx_pool_push(&ctx->arena.opacity_stack, float, parent * opacity);
}

WLXDEF void wlx_pop_opacity(WLX_Context *ctx) {
    if (!WLX_CONTRACT(ctx, ctx->arena.opacity_stack.count > 0, WLX_ERR_UNBALANCED_END,
            "wlx_pop_opacity without a matching wlx_push_opacity"))
        return;
    ctx->arena.opacity_stack.count--;
}

WLXDEF float wlx_opacity(const WLX_Context *ctx) {
    if (ctx->arena.opacity_stack.count == 0) return 1.0f;
    return wlx_pool_opacity_stack(ctx)[ctx->arena.opacity_stack.count - 1];
}

// ---------------------------------------------------------------------------
// Unified interaction handler
// ---------------------------------------------------------------------------
// Handles all common widget interaction patterns through composable flags.
// Use exactly ONE of WLX_INTERACT_CLICK, WLX_INTERACT_FOCUS, or WLX_INTERACT_DRAG
// to select the primary interaction mode. Combine with WLX_INTERACT_HOVER and
// WLX_INTERACT_KEYBOARD as needed.
//
// ID model:
//   Both interaction IDs and persistent state IDs = mix(hash(file, line) ^ id_stack_hash).
//   Use wlx_push_id()/wlx_pop_id() when the same source line is reached
//   multiple times (loops, reusable widget functions).
//
// Modes:
//   CLICK - Button-like: activate on mouse click, fire "clicked" on release while hovering.
//   FOCUS - Input-like: click to focus, click elsewhere or press Enter to unfocus.
//   DRAG  - Slider-like: activate on mouse down, stay active while held, deactivate on release.
//
// The site half of a widget id. A NULL file (a struct-form caller that
// passed no site) is reported and hashed as an empty path, so the call goes
// on with a fixed id instead of dereferencing NULL.
static inline WLX_Id wlx_site_hash(WLX_Context *ctx, const char *file, int line) {
    if (!WLX_CONTRACT(ctx, file != NULL, WLX_ERR_BAD_ARGUMENT,
            "a NULL call site reached an id derivation: pass __FILE__, __LINE__ to the _impl entry"))
        file = "";
    return wlx_hash_id(file, line);
}

// A widget's id, for its interaction and its persistent state alike: the
// call site mixed with the id stack.
static inline WLX_Id wlx_widget_id(WLX_Context *ctx, const char *file, int line) {
    WLX_Id id = wlx_combine_id_hash(wlx_site_hash(ctx, file, line), wlx_id_stack_hash(ctx));
    return (id == 0) ? 1 : id;  // reserve 0 for "no widget"
}


// Defined with the retained-geometry store tier; destruction is its
// terminal lifecycle exit.
static void wlx_text_geom_store_free(WLX_Text_Geom_Store *s);
static void wlx_text_undo_stack_free(WLX_Text_Undo_Stack *s);

// Release an editor line index's buffers and zero the item in place: id 0
// marks it free for the next widget. An item keeps its index in the cache
// (the array itself moves when it grows).
static void wlx_editor_index_release(WLX_Line_Index *idx) {
    wlx_free(idx->offsets);
    wlx_text_geom_store_free(&idx->geom);
    wlx_zero_struct(*idx);
}

// Release an undo journal's two stacks and zero the item in place, as
// above.
static void wlx_text_undo_journal_release(WLX_Text_Undo_Journal *j) {
    wlx_text_undo_stack_free(&j->undo);
    wlx_text_undo_stack_free(&j->redo);
    wlx_zero_struct(*j);
}


// ---------------------------------------------------------------------------
// State map helpers (open-addressing hashmap)
// ---------------------------------------------------------------------------

// Find slot for `id` - returns pointer to the slot (empty or matching)
static WLX_State_Map_Slot *wlx_state_map_find(WLX_State_Map *map, WLX_Id id) {
    size_t mask = map->capacity - 1;
    size_t idx = id & mask;
    for (;;) {
        WLX_State_Map_Slot *slot = &map->slots[idx];
        if (slot->id == 0 || slot->id == id) return slot;
        idx = (idx + 1) & mask;
    }
}

// The live entry for `id`, or NULL when the map holds none (an empty map,
// which find cannot probe, included).
static WLX_State_Map_Slot *wlx_state_map_lookup(WLX_State_Map *map, WLX_Id id) {
    if (map->capacity == 0 || id == 0) return NULL;
    WLX_State_Map_Slot *slot = wlx_state_map_find(map, id);
    return slot->id == id ? slot : NULL;
}

// Free every entry's data block, the reclaimed blocks kept for reuse and
// the tables themselves, leaving the map empty.
static void wlx_state_map_destroy(WLX_State_Map *map) {
    for (size_t i = 0; i < map->capacity; i++) {
        if (map->slots[i].id != 0) wlx_free(map->slots[i].data);
    }
    for (size_t i = 0; i < map->free_class_count; i++) {
        void *block = map->free_classes[i].head;
        while (block != NULL) {
            void *next;
            memcpy(&next, block, sizeof(void *));
            wlx_free(block);
            block = next;
        }
    }
    wlx_free(map->free_classes);
    wlx_free(map->slots);
    wlx_zero_struct(*map);
}

// Grow and rehash when load factor exceeded
static void wlx_state_map_grow(WLX_State_Map *map) {
    size_t old_cap = map->capacity;
    WLX_State_Map_Slot *old_slots = map->slots;

    map->capacity = (old_cap == 0) ? WLX_STATE_MAP_INIT_CAP : old_cap * 2;
    map->slots = (WLX_State_Map_Slot *)wlx_calloc(map->capacity, sizeof(WLX_State_Map_Slot));
    WLX_HARD_ASSERT(map->slots != NULL, "Unable to allocate more RAM");
    // count stays the same

    for (size_t i = 0; i < old_cap; i++) {
        if (old_slots[i].id != 0) {
            WLX_State_Map_Slot *dst = wlx_state_map_find(map, old_slots[i].id);
            *dst = old_slots[i];
        }
    }
    wlx_free(old_slots);
}

// Every data block is at least pointer-sized so a reclaimed one can carry
// its free-list link; nothing observes the block's true size.
static inline size_t wlx_state_block_bytes(size_t data_size) {
    return data_size < sizeof(void *) ? sizeof(void *) : data_size;
}

// A zeroed reclaimed block of the requested size, or NULL when none is kept.
static void *wlx_state_block_take(WLX_State_Map *map, size_t data_size) {
#if WLX_STATE_RECYCLE
    for (size_t i = 0; i < map->free_class_count; i++) {
        WLX_State_Free_Class *c = &map->free_classes[i];
        if (c->size != data_size || c->head == NULL) continue;
        void *block = c->head;
        memcpy(&c->head, block, sizeof(void *));
        memset(block, 0, wlx_state_block_bytes(data_size));
        return block;
    }
#else
    WLX_UNUSED(map); WLX_UNUSED(data_size);
#endif
    return NULL;
}

// Keep a reclaimed block for the next insert of its size (or free it when
// recycling is off, or when the class table cannot grow).
static void wlx_state_block_give(WLX_State_Map *map, void *block, size_t data_size) {
#if WLX_STATE_RECYCLE
    WLX_State_Free_Class *c = NULL;
    for (size_t i = 0; i < map->free_class_count; i++) {
        if (map->free_classes[i].size == data_size) { c = &map->free_classes[i]; break; }
    }
    if (c == NULL) {
        if (map->free_class_count == map->free_class_cap) {
            size_t new_cap = map->free_class_cap == 0 ? 8 : map->free_class_cap * 2;
            WLX_State_Free_Class *grown = (WLX_State_Free_Class *)wlx_realloc(
                map->free_classes, new_cap * sizeof(WLX_State_Free_Class));
            if (grown == NULL) { wlx_free(block); return; }
            map->free_classes = grown;
            map->free_class_cap = new_cap;
        }
        c = &map->free_classes[map->free_class_count++];
        c->size = data_size;
        c->head = NULL;
    }
    memcpy(block, &c->head, sizeof(void *));
    c->head = block;
#else
    WLX_UNUSED(map); WLX_UNUSED(data_size);
    wlx_free(block);
#endif
}

// Insert-or-find: returns pointer to the slot
static WLX_State_Map_Slot *wlx_state_map_get(WLX_State_Map *map, WLX_Id id, size_t data_size) {
    if (map->capacity == 0 || (float)(map->count + 1) > (float)map->capacity * WLX_STATE_MAP_MAX_LOAD) {
        wlx_state_map_grow(map);
    }
    WLX_State_Map_Slot *slot = wlx_state_map_find(map, id);
    if (slot->id == 0) {
        // New entry
        slot->id = id;
        slot->data = wlx_state_block_take(map, data_size);
        if (slot->data == NULL) slot->data = wlx_calloc(1, wlx_state_block_bytes(data_size));
        WLX_HARD_ASSERT(slot->data != NULL, "Unable to allocate more RAM");
        slot->data_size = data_size;
        map->count++;
    }
    return slot;
}

// Reclaim every entry whose age (frames since its last request, modulo
// 2^32) is at least min_age. Deletion is by backward shift: the hole is
// filled from later members of its probe cluster whose home slot lies at
// or before the hole, so no tombstone is left and find is unchanged. The
// walk starts just past an empty slot, so no cluster wraps across its
// starting point, and re-examines a slot after a shift into it. Data
// blocks never move; only slots do. Returns the number reclaimed.
static size_t wlx_state_map_sweep(WLX_State_Map *map, uint32_t frame_index, uint32_t min_age) {
    size_t cap = map->capacity;
    if (cap == 0 || map->count == 0) return 0;
    size_t mask = cap - 1;
    size_t start = 0;
    while (map->slots[start].id != 0) start++;  // the load factor keeps one empty
    size_t evicted = 0;
    size_t visited = 0;
    size_t i = (start + 1) & mask;
    while (visited < cap) {
        WLX_State_Map_Slot *s = &map->slots[i];
        if (s->id == 0 || (uint32_t)(frame_index - s->last_seen) < min_age) {
            i = (i + 1) & mask;
            visited++;
            continue;
        }
        wlx_state_block_give(map, s->data, s->data_size);
        map->count--;
        evicted++;
        size_t hole = i;
        for (size_t j = (i + 1) & mask; map->slots[j].id != 0; j = (j + 1) & mask) {
            size_t home = (size_t)(map->slots[j].id & mask);
            // Movable when the hole lies on the probe path from home to j.
            if (((hole - home) & mask) <= ((j - home) & mask)) {
                map->slots[hole] = map->slots[j];
                hole = j;
            }
        }
        wlx_zero_struct(map->slots[hole]);
        // Slot i is re-examined: a later entry may have shifted into it.
    }
    return evicted;
}

// Retire every editor line index and undo journal whose widget no longer
// has a state entry: the buffers are freed and the item zeroed in place
// (id 0 marks it free for the next widget), so nothing moves and no pointer
// taken earlier in the frame moves either. Under WLX_DEBUG the content
// oscillation companions of reclaimed layouts go too. A cache item can lose
// its entry only through the sweep, so this runs only after one that evicted.
static void wlx_state_caches_retire(WLX_Context *ctx) {
    for (size_t i = 0; i < ctx->editor_indices.count; i++) {
        WLX_Line_Index *idx = &ctx->editor_indices.items[i];
        if (idx->id != 0 && wlx_state_map_lookup(&ctx->states, idx->id) == NULL)
            wlx_editor_index_release(idx);
    }
    for (size_t i = 0; i < ctx->text_undo.count; i++) {
        WLX_Text_Undo_Journal *j = &ctx->text_undo.items[i];
        if (j->id != 0 && wlx_state_map_lookup(&ctx->states, j->id) == NULL)
            wlx_text_undo_journal_release(j);
    }
    WLX_DBG(companions_retire, ctx);
}

// The sweep plus what follows it: the trigger re-armed to twice the
// survivors (never below the threshold), so a live set above the threshold
// does not sweep every frame and each sweep is paid for by as many inserts.
static size_t wlx_state_reclaim(WLX_Context *ctx, uint32_t min_age) {
    size_t evicted = wlx_state_map_sweep(&ctx->states, ctx->frame_index, min_age);
    size_t twice = ctx->states.count * 2;
    size_t floor = (size_t)WLX_STATE_EVICT_THRESHOLD;
    ctx->states.trigger = twice > floor ? twice : floor;
    if (evicted != 0) wlx_state_caches_retire(ctx);
    return evicted;
}

WLXDEF size_t wlx_state_prune(WLX_Context *ctx, uint32_t max_age) {
    if (max_age == 0) max_age = 1;
    return wlx_state_reclaim(ctx, max_age);
}

// The automatic sweep, at wlx_begin before any widget of the frame (nothing
// is live to point into the map) and before the frame index advances, and
// only under pressure: the map holds more than its trigger (the threshold,
// or twice the survivors of the last sweep).
static void wlx_state_frame_sweep(WLX_Context *ctx) {
#if WLX_STATE_EVICT_THRESHOLD != 0
    size_t trigger = ctx->states.trigger != 0
        ? ctx->states.trigger : (size_t)WLX_STATE_EVICT_THRESHOLD;
    if (ctx->states.count > trigger) wlx_state_reclaim(ctx, WLX_STATE_MIN_AGE);
#else
    (void)ctx;
#endif
}

// ---------------------------------------------------------------------------
// Generic persistent state
// ---------------------------------------------------------------------------
// Uses wlx_hash_id(file, line) combined with the ID stack - no sequential counter.
// This makes state IDs fully stable across frames. The ID stack (wlx_push_id/
// wlx_pop_id) provides disambiguation when the same source line is hit multiple
// times (e.g. widgets generated in a loop). Interaction IDs use the same
// derivation, so the same rule applies to them.
static WLX_State wlx_get_state_for_id(WLX_Context *ctx, WLX_Id id, size_t state_size,
                                      const char *file, int line) {
#ifdef WLX_DEBUG
    size_t count_before = ctx->states.count;
#else
    WLX_UNUSED(file); WLX_UNUSED(line);
#endif
    WLX_State_Map_Slot *slot = wlx_state_map_get(&ctx->states, id, state_size);
    WLX_HARD_ASSERT(slot->data_size == state_size,
        "state id collision: two call sites resolved to the same id with different state sizes");
#ifdef WLX_DEBUG
    // A new slot's last_seen is not set, so only a slot that existed before
    // this request can carry an earlier request of this frame.
    if (ctx->states.count == count_before && slot->last_seen == ctx->frame_index) {
        wlx_dbg_warn_once(ctx, file, line,
            "wollix: state requested twice in one frame for one id; both "
            "requests share one block\n"
            "  hint: wrap each repeat in wlx_push_id(ctx, i) / wlx_pop_id(ctx), "
            "or give its container an .id");
    }
#endif
    slot->last_seen = ctx->frame_index;
    return (WLX_State){ .id = id, .data = slot->data };
}


WLXDEF WLX_State wlx_get_state_impl(WLX_Context *ctx, size_t state_size, const char *file, int line) {
    return wlx_get_state_for_id(ctx, wlx_widget_id(ctx, file, line), state_size, file, line);
}

// A second persistent block for the same call site: the site's id mixed
// with a salt, so it never meets the block wlx_get_state_impl hands out
// there. It ages and is reclaimed like any other state.
static WLX_State wlx_get_state_salted(WLX_Context *ctx, size_t state_size, WLX_Id salt,
                                      const char *file, int line) {
    WLX_Id id = wlx_id_mix(wlx_widget_id(ctx, file, line) ^ salt);
    if (id == 0) id = 1;  // 0 is "no widget"
    return wlx_get_state_for_id(ctx, id, state_size, file, line);
}

// ============================================================================
// Geometry
//
// Rect construction, intersection, insets, rounding, offsets and alignment.
// ============================================================================

static inline WLX_Rect wlx_rect_inset(WLX_Rect rect, float inset) {
    if (inset <= 0.0f) {
        return rect;
    }

    rect.x += inset;
    rect.y += inset;
    rect.w -= inset * 2.0f;
    rect.h -= inset * 2.0f;

    if (rect.w < 0.0f) {
        rect.w = 0.0f;
    }

    if (rect.h < 0.0f) {
        rect.h = 0.0f;
    }

    return rect;
}

static inline WLX_Rect wlx_rect_inset_sides(WLX_Rect r,
    float top, float right, float bottom, float left) {
    r.x += left;
    r.y += top;
    r.w -= left + right;
    r.h -= top + bottom;
    if (r.w < 0.0f) r.w = 0.0f;
    if (r.h < 0.0f) r.h = 0.0f;
    return r;
}

// A clip rect in whole numbers, for a backend scissor: each edge rounded on
// its own. Rounding x and w separately would let their errors add (a
// device-grid edge times the scale, 33.333 * 1.5 = 49.99999, truncated to
// 49 plus a truncated width drops a column).
static inline void wlx_rect_round_edges(WLX_Rect r, int *x0, int *y0, int *x1, int *y1) {
    *x0 = (int)floorf(r.x + 0.5f);
    *y0 = (int)floorf(r.y + 0.5f);
    *x1 = (int)floorf(r.x + r.w + 0.5f);
    *y1 = (int)floorf(r.y + r.h + 0.5f);
}

WLXDEF WLX_Rect wlx_rect(float x, float y, float w, float h)
{
    WLX_Rect r = {0};
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return r;
}

WLXDEF WLX_Rect wlx_rect_intersect(WLX_Rect a, WLX_Rect b) {
    float x1 = a.x > b.x ? a.x : b.x;
    float y1 = a.y > b.y ? a.y : b.y;
    float x2 = (a.x + a.w) < (b.x + b.w) ? (a.x + a.w) : (b.x + b.w);
    float y2 = (a.y + a.h) < (b.y + b.h) ? (a.y + a.h) : (b.y + b.h);
    return (WLX_Rect){
        .x = x1,
        .y = y1,
        .w = (x2 > x1) ? (x2 - x1) : 0,
        .h = (y2 > y1) ? (y2 - y1) : 0,
    };
}

WLXDEF bool wlx_rect_contains(WLX_Rect r, float px, float py) {
    return px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h;
}

// A recorded rect moved by the replay offset of its range.
static inline WLX_Rect wlx_rect_offset(WLX_Rect r, float dx, float dy) {
    return (WLX_Rect){ r.x + dx, r.y + dy, r.w, r.h };
}

WLXDEF WLX_Rect wlx_align_rect(WLX_Rect parent_rect, float width, float height, WLX_Align align) {
    if (wlx_is_negative_unset(width) && wlx_is_negative_unset(height))
        return parent_rect;

    WLX_Rect r = parent_rect;

    if (!wlx_is_negative_unset(width) && parent_rect.w > width)
        r.w = width;
    if (!wlx_is_negative_unset(height) && parent_rect.h > height)
        r.h = height;

    // Compute horizontal position
    switch (align) {
        // center horizontally
        case WLX_CENTER: case WLX_TOP: case WLX_BOTTOM:
        case WLX_TOP_CENTER: case WLX_BOTTOM_CENTER:
            if (width > 0 && parent_rect.w > width)
                r.x = parent_rect.x + (parent_rect.w - width) / 2.0f;
            break;
        // align right
        case WLX_RIGHT: case WLX_TOP_RIGHT: case WLX_BOTTOM_RIGHT:
            if (width > 0 && parent_rect.w > width)
                r.x = parent_rect.x + (parent_rect.w - width);
            break;
        // align left (or no alignment) - r.x already equals parent_rect.x
        default:
            break;
    }

    // Compute vertical position
    switch (align) {
        // center vertically
        case WLX_CENTER: case WLX_LEFT: case WLX_RIGHT:
            if (height > 0 && parent_rect.h > height)
                r.y = parent_rect.y + (parent_rect.h - height) / 2.0f;
            break;
        // align bottom
        case WLX_BOTTOM: case WLX_BOTTOM_LEFT: case WLX_BOTTOM_RIGHT:
        case WLX_BOTTOM_CENTER:
            if (height > 0 && parent_rect.h > height)
                r.y = parent_rect.y + (parent_rect.h - height);
            break;
        // align top (or no alignment) - r.y already equals parent_rect.y
        default:
            break;
    }

    return r;
}

// ============================================================================
// Clip queries
//
// The clip a draw or a hit test sees: the layer's viewport, the enclosing
// scroll panel or clipped layout, and the active scissor.
// ============================================================================


// The one walker over the current layer's clip context (wollix.h keeps two
// flavors of "all active clips", both bounded by ctx->clip_base):
//   WLX_CLIP_DRAW       - what the backend scissor is: an explicit scissor
//                         scope when one is open (already intersected with
//                         its parent at push), else every scroll panel
//                         viewport, clip layout and overlay-root clip rect
//                         of this layer intersected. Every drawing walker
//                         uses it: layout and overlay clips, scroll-panel
//                         scissors and their re-arm.
//   WLX_CLIP_CONTAINERS - the same containers without the scissor-scope
//                         short-circuit: what hit-testing uses, so hit zones
//                         stop where the drawing stops. Explicit scissor
//                         scopes wrap primitive draws and never gate the
//                         pointer.
// An overlay root with opt.clip contributes its own rect on both flavors, so
// popup content is clipped, culled and hit-tested against the popup itself
// and never against the base panels it floats over.
typedef enum { WLX_CLIP_DRAW, WLX_CLIP_CONTAINERS } WLX_Clip_Query;

// The innermost scroll panel of the current layer, or NULL. An overlay
// starts a fresh layer (clip_base), so a base-layer panel it floats over is
// not its viewport.
static inline WLX_Scroll_Panel_State *wlx_layer_scroll_panel(const WLX_Context *ctx) {
    if (ctx->arena.scroll_panels.count > ctx->clip_base.panels_from)
        return wlx_pool_scroll_panels(ctx)[ctx->arena.scroll_panels.count - 1];
    return NULL;
}

// The viewport FILL resolves against: the layer's innermost scroll panel,
// else the layer's root - the overlay's body inside an overlay, the
// context rect in the base layer.
static inline WLX_Rect wlx_layer_viewport(const WLX_Context *ctx) {
    const WLX_Scroll_Panel_State *sp = wlx_layer_scroll_panel(ctx);
    if (sp != NULL) return sp->panel_rect;
    size_t root = ctx->clip_base.layouts_from;
    if (root < ctx->arena.layouts.count
            && wlx_pool_layouts(ctx)[root].owner == WLX_OWNER_OVERLAY)
        return wlx_pool_layouts(ctx)[root].rect;
    return ctx->rect;
}

static inline bool wlx_enclosing_clip(const WLX_Context *ctx, WLX_Clip_Query query, WLX_Rect *out_rect) {
    bool active = false;
    WLX_Rect clip = {0};

    if (query == WLX_CLIP_DRAW && ctx->scissor_stack_count > ctx->clip_base.scissor_from) {
        if (out_rect != NULL) *out_rect = ctx->scissor_stack[ctx->scissor_stack_count - 1];
        return true;
    }

    for (size_t i = ctx->clip_base.panels_from; i < ctx->arena.scroll_panels.count; i++) {
        WLX_Scroll_Panel_State *state = wlx_pool_scroll_panels(ctx)[i];
        if (state == NULL) continue;
        clip = active ? wlx_rect_intersect(clip, state->panel_rect) : state->panel_rect;
        active = true;
    }

    for (size_t i = ctx->clip_base.layouts_from; i < ctx->arena.layouts.count; i++) {
        const WLX_Layout *layout = &wlx_pool_layouts(ctx)[i];
        if (!layout->clip_active) continue;
        clip = active ? wlx_rect_intersect(clip, layout->clip_rect) : layout->clip_rect;
        active = true;
    }

    if (active && out_rect != NULL) *out_rect = clip;
    return active;
}

// The active clip rect and whether one is set; the returned rect is always a
// superset of the true clip, so a rect fully outside it is certainly invisible.
static inline bool wlx_active_scissor_rect(const WLX_Context *ctx, WLX_Rect *out_rect) {
    return wlx_enclosing_clip(ctx, WLX_CLIP_DRAW, out_rect);
}

// ============================================================================
// Command recording
//
// Recording draw commands into the frame's command arena: culling, one
// recorder per primitive and effect, and the sibling ranges a layer replays.
// ============================================================================

// Opt-in cull predicate: true when ctx->cull_offscreen is set, a clip is active,
// and `rect` does not overlap it. Only rect-bounded primitives use this; text,
// shadow, glow, line, circle, and ring draw outside or independent of a single
// rect and are never culled.
static inline bool wlx_cmd_rect_culled(WLX_Context *ctx, WLX_Rect rect) {
    if (!ctx->cull_offscreen) return false;
    // wlx_active_scissor_rect answers for the current layer's clip context:
    // on a popup layer that is the overlay's own rect (or nothing), never a
    // base-layer clip the overlay escapes, so culling is safe on every layer.
    WLX_Rect clip;
    if (!wlx_active_scissor_rect(ctx, &clip)) return false;
    WLX_Rect it = wlx_rect_intersect(rect, clip);
    return it.w <= 0.0f || it.h <= 0.0f;
}

// Internal: build and push a typed draw command in one step.
// payload_field is the union member name; variadic args are the payload initializers.
#define WLX_CMD_RECORD(ctx, cmd_type, payload_field, ...) do {                     \
    WLX_Cmd _cmd = { .type = (cmd_type), .data.payload_field = { __VA_ARGS__ } }; \
    wlx_pool_push(&(ctx)->arena.commands, WLX_Cmd, _cmd);                         \
    WLX_PERF_HOOK(command_record, (ctx), (cmd_type));                              \
} while (0)

// Variant for commands that carry no payload data (e.g. WLX_CMD_SCISSOR_END).
#define WLX_CMD_RECORD_BARE(ctx, cmd_type) do {               \
    WLX_Cmd _cmd = { .type = (cmd_type) };                    \
    wlx_pool_push(&(ctx)->arena.commands, WLX_Cmd, _cmd);     \
    WLX_PERF_HOOK(command_record, (ctx), (cmd_type));          \
} while (0)

static inline void wlx_cmd_record_rect(WLX_Context *ctx, WLX_Rect rect, WLX_Color color) {
    if (wlx_cmd_rect_culled(ctx, rect)) return;
    WLX_CMD_RECORD(ctx, WLX_CMD_RECT, rect, rect, color);
}

static inline void wlx_cmd_record_rect_lines(WLX_Context *ctx, WLX_Rect rect, float thick, WLX_Color color) {
    if (wlx_cmd_rect_culled(ctx, rect)) return;
    WLX_CMD_RECORD(ctx, WLX_CMD_RECT_LINES, rect_lines, rect, thick, color);
}

static inline void wlx_cmd_record_rect_rounded(WLX_Context *ctx, WLX_Rect rect, float roundness, int segments, WLX_Color color) {
    if (wlx_cmd_rect_culled(ctx, rect)) return;
    WLX_CMD_RECORD(ctx, WLX_CMD_RECT_ROUNDED, rect_rounded, rect, roundness, segments, color);
}

static inline void wlx_cmd_record_rect_rounded_lines(WLX_Context *ctx, WLX_Rect rect, float roundness, int segments, float thick, WLX_Color color) {
    if (wlx_cmd_rect_culled(ctx, rect)) return;
    WLX_CMD_RECORD(ctx, WLX_CMD_RECT_ROUNDED_LINES, rect_rounded_lines, rect, roundness, segments, thick, color);
}

static inline void wlx_cmd_record_circle(WLX_Context *ctx, float cx, float cy, float radius, int segments, WLX_Color color) {
    WLX_CMD_RECORD(ctx, WLX_CMD_CIRCLE, circle, cx, cy, radius, segments, color);
}

static inline void wlx_cmd_record_ring(WLX_Context *ctx, float cx, float cy, float inner_r, float outer_r, int segments, WLX_Color color) {
    WLX_CMD_RECORD(ctx, WLX_CMD_RING, ring, cx, cy, inner_r, outer_r, segments, color);
}

// Record a deferred soft drop-shadow. color carries effective opacity already.
// At replay the dispatcher calls backend.draw_shadow when set, else the
// software fallback (layered offset rounded rects).
WLXDEF void wlx_cmd_record_shadow(WLX_Context *ctx, WLX_Rect rect,
        WLX_Color color, float offset_x, float offset_y, float blur,
        int layers, float roundness, int rounded_segs) {
    WLX_CMD_RECORD(ctx, WLX_CMD_SHADOW, shadow,
                   rect, color, offset_x, offset_y, blur, layers,
                   roundness, rounded_segs);
}

// Record a deferred outer glow. color carries effective opacity already. At
// replay the dispatcher calls backend.draw_glow when set, else the software
// fallback (concentric expanding rounded outline rings).
WLXDEF void wlx_cmd_record_glow(WLX_Context *ctx, WLX_Rect rect,
        WLX_Color color, float spread, int rings,
        float roundness, int rounded_segs) {
    WLX_CMD_RECORD(ctx, WLX_CMD_GLOW, glow,
                   rect, color, spread, rings, roundness, rounded_segs);
}

// Record a deferred vertical two-stop gradient. top/bottom carry effective
// opacity already. At replay the dispatcher calls backend.draw_gradient_v when
// set, else the software fallback (stacked solid bands).
WLXDEF void wlx_cmd_record_gradient_v(WLX_Context *ctx, WLX_Rect rect,
        WLX_Color top, WLX_Color bottom, float roundness, int rounded_segs) {
    if (wlx_cmd_rect_culled(ctx, rect)) return;
    WLX_CMD_RECORD(ctx, WLX_CMD_GRADIENT_V, gradient_v,
                   rect, top, bottom, roundness, rounded_segs);
}

static inline void wlx_cmd_record_line(WLX_Context *ctx, float x1, float y1, float x2, float y2, float thick, WLX_Color color) {
    WLX_CMD_RECORD(ctx, WLX_CMD_LINE, line, x1, y1, x2, y2, thick, color);
}

static inline void wlx_cmd_record_text_span(WLX_Context *ctx, const char *text, size_t len, float x, float y, WLX_Text_Style style) {
    size_t off = 0;
    if (len > 0) {
        char *copy = (char *)wlx_scratch_alloc_bytes(ctx, len, 1);
        memcpy(copy, text, len);
        off = (size_t)(copy - (char *)wlx_pool_scratch(ctx));
    }
    WLX_PERF_HOOK(text_command, ctx, len);
    WLX_CMD_RECORD(ctx, WLX_CMD_TEXT, text, off, len, x, y, style);
}

static inline void wlx_cmd_record_text(WLX_Context *ctx, const char *text, float x, float y, WLX_Text_Style style) {
    if (text == NULL) text = "";
    wlx_cmd_record_text_span(ctx, text, strlen(text), x, y, style);
}

static inline void wlx_cmd_record_texture(WLX_Context *ctx, WLX_Texture texture, WLX_Rect src, WLX_Rect dst, WLX_Color tint) {
    if (wlx_cmd_rect_culled(ctx, dst)) return;
    WLX_CMD_RECORD(ctx, WLX_CMD_TEXTURE, texture, texture, src, dst, tint);
}

static inline void wlx_cmd_record_scissor_begin(WLX_Context *ctx, WLX_Rect rect) {
    WLX_CMD_RECORD(ctx, WLX_CMD_SCISSOR_BEGIN, scissor_begin, rect);
}

static inline void wlx_cmd_record_scissor_end(WLX_Context *ctx) {
    WLX_CMD_RECORD_BARE(ctx, WLX_CMD_SCISSOR_END);
}

// Close the most recently opened sibling range in the current layout.
// A "sibling" is a range whose parent is the current layout's range.
// Does nothing if the current range IS the layout range or if no layout is active.
static inline void wlx_cmd_close_sibling_range(WLX_Context *ctx) {
    if (ctx->arena.layouts.count > 0 && ctx->current_range_idx >= 0) {
        WLX_Layout *parent = wlx_layout_top(ctx);
        if (parent->cmd_range_idx >= 0 && ctx->current_range_idx != parent->cmd_range_idx) {
            wlx_pool_cmd_ranges(ctx)[ctx->current_range_idx].end_idx = ctx->arena.commands.count;
            ctx->current_range_idx = wlx_pool_cmd_ranges(ctx)[ctx->current_range_idx].parent_range_idx;
        }
    }
}

// Open a new range entry and push it as the current range.
// Returns the index of the newly created range.
static inline int wlx_cmd_open_range(WLX_Context *ctx) {
    int layer = ctx->current_layer;
    if (layer >= WLX_OVERLAY_MAX_LAYERS) layer = WLX_OVERLAY_MAX_LAYERS - 1;
    WLX_Cmd_Range range = {
        .start_idx = ctx->arena.commands.count,
        .end_idx = 0,
        .dy_offset = 0.0f,
        .dx_offset = 0.0f,
        .layer = layer,
        .parent_range_idx = ctx->current_range_idx,
    };
    wlx_pool_push(&ctx->arena.cmd_ranges, WLX_Cmd_Range, range);
    assert(ctx->arena.cmd_ranges.count <= (size_t)INT_MAX && "cmd_range count exceeds int range");
    int idx = (int)(ctx->arena.cmd_ranges.count - 1);
    ctx->current_range_idx = idx;
    return idx;
}

// ============================================================================
// Backend wrappers
//
// The calls that reach the backend: text measure and draw with the style
// transform applied, the primitive draws, the frame time, and the scissor
// pair.
// ============================================================================

// The style a text callback receives: the context's style transform
// applied to the nominal style, at the backend boundary only.
static inline WLX_Text_Style wlx_style_at_boundary(const WLX_Context *ctx, WLX_Text_Style style) {
    return ctx->style_transform != NULL
        ? ctx->style_transform(style, ctx->style_transform_user) : style;
}

// Draw a recorded byte span through the backend: the one place the core
// calls draw_text, from the replay. The text is never NULL. The recorded
// style is nominal; the transform applies here, at the boundary, exactly as
// for the measure that placed the text.
static inline void wlx_backend_draw_text(WLX_Context *ctx,
        const char *text, size_t len, float x, float y, WLX_Text_Style style) {
    ctx->backend.draw_text(text, len, x, y, wlx_style_at_boundary(ctx, style), ctx->backend.user);
}

// Public: measure a byte span, the canonical entry; the C-string
// wlx_measure_text is a one-strlen shim around it. This is the one place the
// core calls measure_text. NULL text is an empty span. The backend always
// gets local output floats, so it may write both; a NULL output here is
// simply not written.
WLXDEF void wlx_measure_text_slice(WLX_Context *ctx,
        const char *text, size_t len,
        WLX_Text_Style style, float *out_w, float *out_h) {
    if (text == NULL) { text = ""; len = 0; }
    float w = 0.0f, h = 0.0f;
    WLX_PERF_HOOK(text_measure, ctx, len);
    ctx->backend.measure_text(text, len, wlx_style_at_boundary(ctx, style), &w, &h, ctx->backend.user);
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
}

// Public: record a byte span for the replay. The C-string wlx_draw_text is
// a one-strlen shim around it. NULL text is an empty span.
WLXDEF void wlx_draw_text_slice(WLX_Context *ctx,
        const char *text, size_t len, float x, float y, WLX_Text_Style style) {
    if (text == NULL) { text = ""; len = 0; }
    wlx_cmd_record_text_span(ctx, text, len, x, y, style);
}

WLXDEF void wlx_measure_text(WLX_Context *ctx, const char *text, WLX_Text_Style style, float *out_w, float *out_h) {
    if (text == NULL) text = "";
    wlx_measure_text_slice(ctx, text, strlen(text), style, out_w, out_h);
}

WLXDEF void wlx_draw_text(WLX_Context *ctx, const char *text, float x, float y, WLX_Text_Style style) {
    if (text == NULL) text = "";
    wlx_draw_text_slice(ctx, text, strlen(text), x, y, style);
}

static inline void wlx_draw_rect(WLX_Context *ctx, WLX_Rect rect, WLX_Color color) {
    wlx_cmd_record_rect(ctx, rect, color);
}

// Sub-pixel outline rule: backends get a 1 px line with the alpha scaled
// by the requested thickness, so a faint outline looks the same everywhere.
static inline void wlx_outline_subpixel(float *thick, WLX_Color *color) {
    if (*thick < 1.0f) {
        *color = wlx_color_apply_opacity(*color, *thick);
        *thick = 1.0f;
    }
}

static inline void wlx_draw_rect_lines(WLX_Context *ctx, WLX_Rect rect, float thick, WLX_Color color) {
    wlx_outline_subpixel(&thick, &color);
    wlx_cmd_record_rect_lines(ctx, rect, thick, color);
}

static inline void wlx_draw_rect_rounded(WLX_Context *ctx, WLX_Rect rect, float roundness, int segments, WLX_Color color) {
    if (roundness >= 1.0f && fabsf(rect.w - rect.h) < 0.5f
            && ctx->backend.draw_circle) {
        float r = rect.w * 0.5f;
        wlx_cmd_record_circle(ctx, rect.x + r, rect.y + r, r, segments, color);
        return;
    }
    wlx_cmd_record_rect_rounded(ctx, rect, roundness, segments, color);
}

static inline void wlx_draw_rect_rounded_lines(WLX_Context *ctx, WLX_Rect rect, float roundness, int segments, float thick, WLX_Color color) {
    if (roundness >= 1.0f && fabsf(rect.w - rect.h) < 0.5f
            && ctx->backend.draw_ring) {
        float r = rect.w * 0.5f;
        wlx_cmd_record_ring(ctx, rect.x + r, rect.y + r, r - thick, r,
                            segments, color);
        return;
    }
    wlx_outline_subpixel(&thick, &color);
    wlx_cmd_record_rect_rounded_lines(ctx, rect, roundness, segments, thick, color);
}

static inline void wlx_draw_line(WLX_Context *ctx, float x1, float y1, float x2, float y2, float thick, WLX_Color color) {
    wlx_cmd_record_line(ctx, x1, y1, x2, y2, thick, color);
}

static inline void wlx_draw_texture(WLX_Context *ctx, WLX_Texture texture, WLX_Rect src, WLX_Rect dst, WLX_Color tint) {
    wlx_cmd_record_texture(ctx, texture, src, dst, tint);
}

// Frame delta seconds: the per-frame sample taken in wlx_begin. All reads
// within one frame agree; the backend is never called here.
WLXDEF float wlx_frame_time(const WLX_Context *ctx) {
    return ctx->frame_dt;
}

static inline void wlx_begin_scissor(WLX_Context *ctx, WLX_Rect rect) {
    wlx_cmd_record_scissor_begin(ctx, rect);
}

static inline void wlx_end_scissor(WLX_Context *ctx) {
    wlx_cmd_record_scissor_end(ctx);
}

static inline void wlx_assert_backend_ready(WLX_Context *ctx) {
    assert(ctx != NULL && "WLX_Context must not be NULL");
    // No table means no frame: reported first, so the text reaches the
    // handler and the sink, then fatal. Readiness compares pointers only, so
    // it is safe on a table of any version, and a zeroed context learns what
    // is missing instead of meeting the version text below.
    if (!WLX_CONTRACT(ctx, wlx_backend_is_ready(ctx), WLX_ERR_BACKEND,
            "WLX_Backend is not initialized: set ctx->backend before wlx_begin "
            "(e.g. wlx_context_init_raylib(ctx))")) {
        WLX_HARD_ASSERT(false, "no usable WLX_Backend table; the frame cannot run");
    }
    // Contract-version check, live in every build and before any callback
    // runs: a table of another version compiles on compilers that only warn
    // about the callback signatures, and calling it through these signatures
    // is memory-unsafe.
    WLX_HARD_ASSERT(ctx->backend.contract_version == WLX_BACKEND_CONTRACT_VERSION,
        "WLX_Backend contract v3 required: set .contract_version = "
        "WLX_BACKEND_CONTRACT_VERSION; draw_text / measure_text take (text, len) "
        "spans, and every callback a trailing void *user parameter");
}

// ============================================================================
// Scissor scopes
//
// Opening and closing clip scopes, intersected with the enclosing clip, and
// re-arming an enclosing scope after a nested one ends.
// ============================================================================

typedef struct {
    bool parent_active;
    WLX_Rect parent_rect;
} WLX_Scissor_Scope;

// Begin a scissor on rect intersected with this layer's enclosing draw
// clip, so a nested clip never widens the visible region.
static inline void wlx_begin_scissor_clipped(WLX_Context *ctx, WLX_Rect rect) {
    WLX_Rect enclosing;
    if (wlx_active_scissor_rect(ctx, &enclosing)) rect = wlx_rect_intersect(rect, enclosing);
    wlx_begin_scissor(ctx, rect);
}

// Re-arm this layer's enclosing draw clip (an explicit scissor scope, else
// a parent panel, a .clip layout, or a popup's own rect; never a base-layer
// clip from inside an overlay) after a scissor ends. Backends end clipping
// by disabling the scissor test outright (raylib's EndScissorMode) rather
// than popping to the previous region, so without this, content drawn
// after a nested clip escapes the enclosing one.
static inline void wlx_rearm_enclosing_scissor(WLX_Context *ctx) {
    WLX_Rect enclosing;
    if (wlx_active_scissor_rect(ctx, &enclosing)) wlx_begin_scissor(ctx, enclosing);
}

// Opt-in clip for the layout just pushed by a begin call: flag it and begin
// a scissor on its content rect, intersected with the active clip so nested
// clips never widen the visible region (e.g. inside a scroll panel). The
// chrome (background or border) was already recorded by
// wlx_layout_open, so it is never cropped. wlx_layout_end owns the
// matching release via clip_active. Shared by the counted and the
// auto-counted begin.
static inline void wlx_layout_clip_begin(WLX_Context *ctx) {
    WLX_Layout *top = wlx_layout_top(ctx);
    wlx_begin_scissor_clipped(ctx, top->rect);
    top->clip_active = true;
    top->clip_rect = top->rect;   // the walkers intersect with it themselves
}

static inline WLX_Scissor_Scope wlx_scissor_scope_begin(WLX_Context *ctx, WLX_Rect rect) {
    WLX_Scissor_Scope scope = {0};
    WLX_Rect clip = rect;

    WLX_HARD_ASSERT(ctx->scissor_stack_count < WLX_SCISSOR_STACK_MAX,
        "scissor scope stack overflow - nesting deeper than WLX_SCISSOR_STACK_MAX");

    scope.parent_active = wlx_active_scissor_rect(ctx, &scope.parent_rect);
    if (scope.parent_active) clip = wlx_rect_intersect(clip, scope.parent_rect);

    ctx->scissor_stack[ctx->scissor_stack_count++] = clip;
    wlx_begin_scissor(ctx, clip);
    return scope;
}

static inline void wlx_scissor_scope_end(WLX_Context *ctx, WLX_Scissor_Scope scope) {
    assert(ctx->scissor_stack_count > 0 && "wlx_scissor_scope_end without matching begin");
    if (ctx->scissor_stack_count > 0) ctx->scissor_stack_count--;
    wlx_end_scissor(ctx);
    if (scope.parent_active) wlx_begin_scissor(ctx, scope.parent_rect);
}

// ============================================================================
// Box drawing
//
// Borders per side, the box style a widget or container draws with,
// gradients, corner radii, the fill under an opaque border, the shadow and
// glow effects, and a slot's decoration.
// ============================================================================

// The border colour a container's box draws with (a layout's decor or a
// slot's): its own, or the theme's when the box has a fill and asks for a
// border without giving a colour.
static inline WLX_Color wlx_container_border_color(const WLX_Context *ctx,
    WLX_Color back_color, WLX_Color border_color, bool has_border)
{
    return (!wlx_color_is_zero(back_color) && has_border && wlx_color_is_zero(border_color))
        ? ctx->theme->border : border_color;
}

// ----------------------------------------------------------------------------
// Soft-effect software fallback geometry / alpha. Pure functions (no backend,
// no context). The replay dispatcher runs these when a backend
// leaves draw_shadow / draw_glow NULL.
// ----------------------------------------------------------------------------

// Shadow layer `i` (1..layers, 1 = innermost/closest, layers = outermost):
// the element rect shifted by a fraction t = i/layers of the offset.
static inline WLX_Rect wlx_shadow_layer_rect(WLX_Rect rect, float ox, float oy, int layers, int i) {
    if (layers < 1) layers = 1;
    if (i < 1) i = 1;
    if (i > layers) i = layers;
    float t = (float)i / (float)layers;
    return (WLX_Rect){ rect.x + ox * t, rect.y + oy * t, rect.w, rect.h };
}

// Shadow layer `i` premultiplied alpha = base_a * i / (layers*layers). Alpha
// grows with `i`: the layer closest to the element (i=1, smallest offset) is
// faintest, the fully-offset outermost layer (i=layers) is the most opaque.
static inline uint8_t wlx_shadow_layer_alpha(uint8_t base_a, int layers, int i) {
    if (layers < 1) layers = 1;
    if (i < 1) i = 1;
    if (i > layers) i = layers;
    float a = (float)base_a * (float)i / ((float)layers * (float)layers);
    return wlx_clamp_u8((int)(a + 0.5f));
}

// Glow ring `i` (0..rings-1, 0 = innermost/smallest, rings-1 = outermost):
// the element rect grown outward by grow = spread * (i+1)/rings on every side.
static inline WLX_Rect wlx_glow_ring_rect(WLX_Rect rect, float spread, int rings, int i) {
    if (rings < 1) rings = 1;
    if (i < 0) i = 0;
    if (i > rings - 1) i = rings - 1;
    float grow = spread * (float)(i + 1) / (float)rings;
    return (WLX_Rect){ rect.x - grow, rect.y - grow, rect.w + 2.0f * grow, rect.h + 2.0f * grow };
}

// Glow ring `i` premultiplied alpha = base_a * (rings - i) / rings; ring 0
// (innermost) is strongest, outermost is faintest.
static inline uint8_t wlx_glow_ring_alpha(uint8_t base_a, int rings, int i) {
    if (rings < 1) rings = 1;
    if (i < 0) i = 0;
    if (i > rings - 1) i = rings - 1;
    float a = (float)base_a * (float)(rings - i) / (float)rings;
    return wlx_clamp_u8((int)(a + 0.5f));
}

// Render one shadow: the native callback when present, else the layered
// software fallback. Called from the replay dispatcher; it calls the backend
// directly, so the sub-rects are not re-enqueued or counted.
static inline void wlx_render_shadow(WLX_Context *ctx, WLX_Rect rect, WLX_Color color,
        float ox, float oy, float blur, int layers, float roundness, int segs) {
    if (ctx->backend.draw_shadow) {
        ctx->backend.draw_shadow(rect, color, ox, oy, blur, layers, roundness, segs, ctx->backend.user);
        return;
    }
    if (layers < 1) layers = 1;
    for (int i = layers; i >= 1; i--) {
        WLX_Color lc = color;
        lc.a = wlx_shadow_layer_alpha(color.a, layers, i);
        ctx->backend.draw_rect_rounded(wlx_shadow_layer_rect(rect, ox, oy, layers, i),
                                       roundness, segs, lc, ctx->backend.user);
    }
}

// Render one glow: the native callback when present, else the concentric-ring
// software fallback. See wlx_render_shadow for the dispatch contract.
static inline void wlx_render_glow(WLX_Context *ctx, WLX_Rect rect, WLX_Color color,
        float spread, int rings, float roundness, int segs) {
    if (ctx->backend.draw_glow) {
        ctx->backend.draw_glow(rect, color, spread, rings, roundness, segs, ctx->backend.user);
        return;
    }
    if (rings < 1) rings = 1;
    for (int i = rings - 1; i >= 0; i--) {
        WLX_Color rc = color;
        rc.a = wlx_glow_ring_alpha(color.a, rings, i);
        ctx->backend.draw_rect_rounded_lines(wlx_glow_ring_rect(rect, spread, rings, i),
                                             roundness, segs, 2.0f, rc, ctx->backend.user);
    }
}

// Render one vertical two-stop gradient: the native callback when present, else
// the software stacked-band fallback (solid bands interpolating top -> bottom).
// See wlx_render_shadow for the dispatch contract. top/bottom already carry
// effective opacity; band colours derive from the dimmed stops (no re-dim).
static inline void wlx_render_gradient_v(WLX_Context *ctx, WLX_Rect rect,
        WLX_Color top, WLX_Color bottom, float roundness, int segs) {
    if (ctx->backend.draw_gradient_v) {
        ctx->backend.draw_gradient_v(rect, top, bottom, roundness, segs, ctx->backend.user);
        return;
    }
    int bands = (int)(rect.h / WLX_GRADIENT_FALLBACK_BAND_HEIGHT_PX);
    if (bands < 1) bands = 1;
    float band_h = rect.h / (float)bands;
    for (int i = 0; i < bands; i++) {
        float t = (bands == 1) ? 0.0f : (float)i / (float)(bands - 1);
        WLX_Color c = wlx_color_lerp(top, bottom, t);
        // +1.0f guards against sub-pixel seams between adjacent bands.
        WLX_Rect b = { rect.x, rect.y + (float)i * band_h, rect.w, band_h + 1.0f };
        if (roundness > 0.0f) ctx->backend.draw_rect_rounded(b, roundness, segs, c, ctx->backend.user);
        else                  ctx->backend.draw_rect(b, c, ctx->backend.user);
    }
}

// Resolved per-side border. Each edge carries a color and a width; `all_equal`
// is set when every edge shares one color and one width, letting callers route
// through the uniform rounded/sharp border path for backward parity.
typedef struct { WLX_Color color; float width; } WLX_Edge;
typedef struct { WLX_Edge top, right, bottom, left; bool all_equal; } WLX_Border_Sides;

// Resolve uniform + per-side border fields into per-edge (color, width). A
// per-side color of {0} inherits the uniform color; a negative per-side width
// inherits the uniform width (an explicit 0 switches that edge off). `all_equal`
// is set when every edge ends up with the same color and the same width.
static inline WLX_Border_Sides wlx_resolve_border_sides(
    WLX_Color uniform_color, float uniform_width,
    WLX_Color ct, WLX_Color cr, WLX_Color cb, WLX_Color cl,
    float wt, float wr, float wb, float wl)
{
    WLX_Border_Sides s;
    s.top.color    = wlx_color_is_zero(ct) ? uniform_color : ct;
    s.right.color  = wlx_color_is_zero(cr) ? uniform_color : cr;
    s.bottom.color = wlx_color_is_zero(cb) ? uniform_color : cb;
    s.left.color   = wlx_color_is_zero(cl) ? uniform_color : cl;
    s.top.width    = wlx_is_negative_unset(wt) ? uniform_width : wt;
    s.right.width  = wlx_is_negative_unset(wr) ? uniform_width : wr;
    s.bottom.width = wlx_is_negative_unset(wb) ? uniform_width : wb;
    s.left.width   = wlx_is_negative_unset(wl) ? uniform_width : wl;
    s.all_equal =
        wlx_color_eq(s.top.color, s.right.color) &&
        wlx_color_eq(s.top.color, s.bottom.color) &&
        wlx_color_eq(s.top.color, s.left.color) &&
        s.top.width == s.right.width &&
        s.top.width == s.bottom.width &&
        s.top.width == s.left.width;
    return s;
}

// Apply the disabled-brightness and opacity transforms that the uniform border
// color already received from the resolver (WLX_RESOLVE_VISUAL_STATE) to a
// single color, so an explicit per-side color stays in visual sync with it.
static inline WLX_Color wlx_color_apply_state(const WLX_Theme *theme,
    bool disabled, float opacity, WLX_Color c)
{
    if (disabled && !wlx_is_float_unset(theme->disabled_brightness))
        c = wlx_color_brightness(c, theme->disabled_brightness);
    return wlx_color_apply_opacity(c, opacity);
}

// Forward the eight per-side border fields of a widget opt into
// wlx_border_sides_for_widget, mirroring WLX_BOX_STYLE_EFFECTS. Adding a
// per-side field means extending this macro once, not every call site.
#define WLX_BORDER_SIDES_ARGS(opt) \
    (opt).border_color_top, (opt).border_color_right, \
    (opt).border_color_bottom, (opt).border_color_left, \
    (opt).border_width_top, (opt).border_width_right, \
    (opt).border_width_bottom, (opt).border_width_left

// Widget-path per-side resolution: an unset edge inherits the already-resolved
// uniform border color, while an explicit edge color receives the same
// disabled/opacity treatment and hover tint the uniform color does, so beveled
// or single-edge widgets keep hover/disabled feedback.
static inline WLX_Border_Sides wlx_border_sides_for_widget(
    const WLX_Theme *theme, bool hover, bool disabled, float opacity,
    WLX_Color uniform_color, float uniform_width,
    WLX_Color ct, WLX_Color cr, WLX_Color cb, WLX_Color cl,
    float wt, float wr, float wb, float wl)
{
    float hb = theme->hover_brightness;
    if (!wlx_color_is_zero(ct)) ct = wlx_color_hover_tint(wlx_color_apply_state(theme, disabled, opacity, ct), hover, disabled, hb);
    if (!wlx_color_is_zero(cr)) cr = wlx_color_hover_tint(wlx_color_apply_state(theme, disabled, opacity, cr), hover, disabled, hb);
    if (!wlx_color_is_zero(cb)) cb = wlx_color_hover_tint(wlx_color_apply_state(theme, disabled, opacity, cb), hover, disabled, hb);
    if (!wlx_color_is_zero(cl)) cl = wlx_color_hover_tint(wlx_color_apply_state(theme, disabled, opacity, cl), hover, disabled, hb);
    return wlx_resolve_border_sides(uniform_color, uniform_width, ct, cr, cb, cl, wt, wr, wb, wl);
}

// A widget's chrome box from its resolved options (`o` is the options
// value): the fill the widget chose, the border with its per-side
// overrides, and every decoration the border fields carry (shadow, glow,
// gradient, corner radius and corner mask). `hover` tints the per-side
// colours and `disabled` dims them, as wlx_border_sides_for_widget does.
#define WLX_WIDGET_CHROME(ctx, o, fill_color, hover, disabled) ((WLX_Box_Style){ \
    .fill             = (fill_color), \
    .border           = (o).border_color, \
    .border_width     = (o).border_width, \
    .roundness        = (o).roundness, \
    .rounded_segments = (o).rounded_segments, \
    .sides            = wlx_border_sides_for_widget((ctx)->theme, (hover), (disabled), \
                            (o).opacity, (o).border_color, (o).border_width, \
                            WLX_BORDER_SIDES_ARGS(o)), \
    .per_side         = true, \
    WLX_BOX_STYLE_EFFECTS(o), \
    WLX_BOX_STYLE_GRADIENT(o), \
    WLX_BOX_STYLE_CORNER(o) })

// Draw four independent sharp edge spans, one per side. Edges overlap at the
// corners; the draw order top, left, bottom, right keeps light edges before
// dark for a two-tone bevel look.
static inline void wlx_draw_box_edges(WLX_Context *ctx, WLX_Rect r, WLX_Border_Sides s)
{
    if (s.top.width    > 0 && !wlx_color_is_zero(s.top.color))
        wlx_draw_rect(ctx, (WLX_Rect){ r.x, r.y, r.w, s.top.width }, s.top.color);
    if (s.left.width   > 0 && !wlx_color_is_zero(s.left.color))
        wlx_draw_rect(ctx, (WLX_Rect){ r.x, r.y, s.left.width, r.h }, s.left.color);
    if (s.bottom.width > 0 && !wlx_color_is_zero(s.bottom.color))
        wlx_draw_rect(ctx, (WLX_Rect){ r.x, r.y + r.h - s.bottom.width, r.w, s.bottom.width }, s.bottom.color);
    if (s.right.width  > 0 && !wlx_color_is_zero(s.right.color))
        wlx_draw_rect(ctx, (WLX_Rect){ r.x + r.w - s.right.width, r.y, s.right.width, r.h }, s.right.color);
}

// Internal draw helper for a filled rectangle with an optional border.
// fill    - fill color; zero means no fill drawn.
// border  - border color; zero or border_width <= 0 means no border drawn.
// rounded_segments is resolved against theme->rounded_segments when <= 0.
// When per_side is true the border is taken from `sides`: equal sides collapse
// back to the uniform rounded/sharp path, differing sides draw four sharp edge
// spans (always sharp, even over a rounded fill).
typedef struct {
    WLX_Color fill;
    WLX_Color border;
    float border_width;
    float roundness;
    float corner_radius;   /* > 0 -> absolute px radius, overrides roundness; 0 -> unset */
    int   rounded_segments;
    int   rounded_corners; /* WLX_CORNERS_* mask; 0 -> all corners rounded */
    WLX_Border_Sides sides;
    bool  per_side;
    WLX_SHADOW_FIELDS;
    WLX_GLOW_FIELDS;
    WLX_GRADIENT_FIELDS;
} WLX_Box_Style;

// Forward the shadow/glow fields from a source (a widget or container opt)
// into a WLX_Box_Style designated initializer.
#define WLX_BOX_STYLE_EFFECTS(src) \
    .shadow_color = (src).shadow_color, .shadow_offset_x = (src).shadow_offset_x, \
    .shadow_offset_y = (src).shadow_offset_y, .shadow_blur = (src).shadow_blur, \
    .shadow_layers = (src).shadow_layers, .glow_color = (src).glow_color, \
    .glow_spread = (src).glow_spread, .glow_rings = (src).glow_rings

// Forward the gradient stop fields from a source (a widget opt or container
// common opt) into a WLX_Box_Style designated initializer.
#define WLX_BOX_STYLE_GRADIENT(src) \
    .gradient_top = (src).gradient_top, .gradient_bottom = (src).gradient_bottom

// Forward the absolute pixel corner radius and per-corner mask from a source (a
// widget opt or container common opt) into a WLX_Box_Style designated initializer.
#define WLX_BOX_STYLE_CORNER(src) \
    .corner_radius = (src).corner_radius, \
    .rounded_corners = (src).rounded_corners

// The visual colours a widget's border fields carry, for its resolver's
// WLX_RESOLVE_VISUAL_STATE list (`o` points at the options), so the
// disabled and opacity treatment reaches every one of them.
#define WLX_BORDER_VISUAL_COLORS(o) \
    &(o)->border_color, &(o)->shadow_color, &(o)->glow_color, \
    &(o)->gradient_top, &(o)->gradient_bottom

// The stroke group's colours, for the same treatment.
#define WLX_STROKE_VISUAL_COLORS(o) \
    &(o)->border_color, &(o)->shadow_color, &(o)->glow_color

// Record one vertical gradient fill for the replay.
static inline void wlx_draw_box_gradient(WLX_Context *ctx, WLX_Rect rect,
        WLX_Color top, WLX_Color bottom, float roundness, int segs) {
    wlx_cmd_record_gradient_v(ctx, rect, top, bottom, roundness, segs);
}

// Convert an absolute pixel corner radius to the normalized roundness fraction
// the backends consume (they map roundness back to roundness * min(w,h)/2). The
// result is clamped to [0, 1] so it never overshoots min/2. Returns a negative
// value to signal "no override" when px <= 0 or the rect is degenerate (min <= 0).
static inline float wlx_corner_radius_to_roundness(WLX_Rect rect, float px) {
    if (px <= 0.0f) return -1.0f;
    float m = (rect.w < rect.h) ? rect.w : rect.h;
    if (m <= 0.0f) return -1.0f;
    float f = 2.0f * px / m;
    return (f > 1.0f) ? 1.0f : f;
}

// Solid rounded fill with an optional per-corner mask. Callers pass roundness > 0;
// `corners` is a WLX_CORNERS_* mask (0 means all four corners). When the mask omits
// a corner, that corner is squared off by overdrawing its r x r corner box with the
// fill color, so no backend rounded-corner-mask op is needed. When the mask is all
// corners this emits exactly one rounded fill, identical to the prior path.
static inline void wlx_draw_rect_rounded_corners(WLX_Context *ctx, WLX_Rect rect,
        float roundness, int segments, WLX_Color color, int corners) {
    wlx_draw_rect_rounded(ctx, rect, roundness, segments, color);
    if (corners == 0 || corners == WLX_CORNERS_ALL) return;
    float m = (rect.w < rect.h) ? rect.w : rect.h;
    float r = ceilf(roundness * m * 0.5f);
    if (r <= 0.0f) return;
    if (r > rect.w) r = rect.w;
    if (r > rect.h) r = rect.h;
    if (!(corners & WLX_CORNER_TOP_LEFT))
        wlx_draw_rect(ctx, (WLX_Rect){ rect.x, rect.y, r, r }, color);
    if (!(corners & WLX_CORNER_TOP_RIGHT))
        wlx_draw_rect(ctx, (WLX_Rect){ rect.x + rect.w - r, rect.y, r, r }, color);
    if (!(corners & WLX_CORNER_BOTTOM_RIGHT))
        wlx_draw_rect(ctx, (WLX_Rect){ rect.x + rect.w - r, rect.y + rect.h - r, r, r }, color);
    if (!(corners & WLX_CORNER_BOTTOM_LEFT))
        wlx_draw_rect(ctx, (WLX_Rect){ rect.x, rect.y + rect.h - r, r, r }, color);
}

// The rect a fill takes under a border: under an opaque border, the rect
// inset by half the border width, with the corner radius reduced by as
// much, so the fill stops at the border's centre line. Outlines lie inside
// their rect, so a full fill would end on the border's outer edge, and an
// anti-aliased renderer blends the fill through that shared edge (a fringe
// around the border on the web's canvas). A translucent border shows what
// is beneath it, and one under 1 unit is drawn faded (the sub-pixel outline
// rule), so under those the fill stays whole; so it does under a border
// too thick for its rect, which fills the rect. Updates *roundness to the
// returned rect's.
static inline WLX_Rect wlx_fill_rect_under_border(WLX_Rect rect, float *roundness,
        float border_width, WLX_Color border) {
    if (border.a != 255 || border_width < 1.0f) return rect;
    if (rect.w - 2.0f * border_width <= 0.0f || rect.h - 2.0f * border_width <= 0.0f) return rect;
    float half = border_width * 0.5f;
    float side = rect.w < rect.h ? rect.w : rect.h;
    float ratio = *roundness < 0.0f ? 0.0f : (*roundness > 1.0f ? 1.0f : *roundness);
    float r = ratio * side * 0.5f;
    float inner_r = r > half ? r - half : 0.0f;
    // A full pill or circle stays one exactly, so a square rect keeps the
    // circle path.
    *roundness = ratio >= 1.0f ? 1.0f : 2.0f * inner_r / (side - border_width);
    return (WLX_Rect){ rect.x + half, rect.y + half,
                       rect.w - border_width, rect.h - border_width };
}

static inline void wlx_draw_box(WLX_Context *ctx, WLX_Rect rect, WLX_Box_Style style)
{
    bool has_fill = !wlx_color_is_zero(style.fill);
    // A gradient fill replaces the solid fill (never the border). gradient_top
    // is the enable gate; a zero gradient_bottom is treated as gradient_top so a
    // single-stop caller gets a uniform fill through the gradient path.
    bool has_gradient = !wlx_color_is_zero(style.gradient_top);
    WLX_Color grad_bottom = wlx_color_is_zero(style.gradient_bottom)
                          ? style.gradient_top : style.gradient_bottom;
    int segs = style.rounded_segments > 0 ? style.rounded_segments : ctx->theme->rounded_segments;

    // An absolute pixel corner radius overrides the fractional roundness once,
    // here, where the rect is finally known. The resolved fraction then feeds
    // every downstream consumer of style.roundness unchanged (shadow, glow,
    // gradient, fill, and the per-side/equal-sides border branches), and the
    // recorded command still carries a plain fraction - no backend change.
    if (style.corner_radius > 0.0f) {
        float f = wlx_corner_radius_to_roundness(rect, style.corner_radius);
        if (f >= 0.0f) style.roundness = f;
    }

    // Soft effects ride behind the element: emit them before any fill/border
    // (and before the early returns below) so an effect-only box still emits,
    // and so the effect commands precede the fill in the buffer. Numeric knobs
    // resolve to the theme value, then to a hard fallback. Colors already carry
    // effective opacity from the resolver / caller. Each records a command for
    // the replay.
    if (!wlx_color_is_zero(style.shadow_color)) {
        float blur   = style.shadow_blur   > 0 ? style.shadow_blur
                     : (ctx->theme->shadow.blur   > 0 ? ctx->theme->shadow.blur   : 8.0f);
        int   layers = style.shadow_layers > 0 ? style.shadow_layers
                     : (ctx->theme->shadow.layers > 0 ? ctx->theme->shadow.layers : 4);
        wlx_cmd_record_shadow(ctx, rect, style.shadow_color, style.shadow_offset_x,
                              style.shadow_offset_y, blur, layers, style.roundness, segs);
    }
    if (!wlx_color_is_zero(style.glow_color)) {
        float spread = style.glow_spread > 0 ? style.glow_spread
                     : (ctx->theme->glow.spread > 0 ? ctx->theme->glow.spread : 4.0f);
        int   rings  = style.glow_rings  > 0 ? style.glow_rings
                     : (ctx->theme->glow.rings  > 0 ? ctx->theme->glow.rings  : 3);
        wlx_cmd_record_glow(ctx, rect, style.glow_color, spread, rings, style.roundness, segs);
    }

    if (style.per_side && !style.sides.all_equal) {
        if (has_gradient) {
            wlx_draw_box_gradient(ctx, rect, style.gradient_top, grad_bottom, style.roundness, segs);
        } else if (has_fill) {
            if (style.roundness > 0) wlx_draw_rect_rounded_corners(ctx, rect, style.roundness, segs, style.fill, style.rounded_corners);
            else                     wlx_draw_rect(ctx, rect, style.fill);
        }
        wlx_draw_box_edges(ctx, rect, style.sides);
        return;
    }

    if (style.per_side) {
        // Equal sides: collapse the resolved per-side values back into the
        // uniform border so explicit-but-equal sides still drive this path.
        style.border       = style.sides.top.color;
        style.border_width = style.sides.top.width;
    }

    bool has_border = style.border_width > 0 && !wlx_color_is_zero(style.border);
    if (!has_fill && !has_border && !has_gradient) return;

    WLX_Rect fill_rect = rect;
    float fill_roundness = style.roundness;
    if (has_border) {
        fill_rect = wlx_fill_rect_under_border(rect, &fill_roundness,
                                               style.border_width, style.border);
    }
    if (has_gradient) {
        // The stops move in with the fill's edges, so every row inside
        // keeps the colour the whole-rect gradient gave it.
        float t = rect.h > 0.0f ? (fill_rect.y - rect.y) / rect.h : 0.0f;
        WLX_Color top = wlx_color_lerp(style.gradient_top, grad_bottom, t);
        WLX_Color bottom = wlx_color_lerp(style.gradient_top, grad_bottom, 1.0f - t);
        wlx_draw_box_gradient(ctx, fill_rect, top, bottom, fill_roundness, segs);
    }
    if (style.roundness > 0) {
        if (has_fill && !has_gradient) {
            wlx_draw_rect_rounded_corners(ctx, fill_rect, fill_roundness, segs,
                                          style.fill, style.rounded_corners);
        }
        if (has_border) wlx_draw_rect_rounded_lines(ctx, rect, style.roundness, segs, style.border_width, style.border);
    } else {
        if (has_fill && !has_gradient) wlx_draw_rect(ctx, fill_rect, style.fill);
        if (has_border) wlx_draw_rect_lines(ctx, rect, style.border_width, style.border);
    }
}

// Draw a placed slot's decor: the pending style when one carries a fill or
// a border, else the layout's slot decor.
static void wlx_layout_draw_slot_decor(WLX_Context *ctx, WLX_Layout *l, WLX_Rect slot_rect) {
    WLX_Pending_Slot_Style p = wlx_layout_take_pending(l);
    bool has_override = !wlx_color_is_zero(p.back_color) || p.border_width > 0;
    WLX_Box_Style box = {0};
    box.fill         = has_override ? p.back_color   : l->slot_back_color;
    box.border_width = has_override ? p.border_width : l->slot_border_width;
    box.border       = wlx_container_border_color(ctx, box.fill,
        has_override ? p.border_color : l->slot_border_color, box.border_width > 0);
    wlx_draw_box(ctx, slot_rect, box);
}

// ============================================================================
// Slot solver
//
// Resolving slot sizes to offsets: fixed sizes, min/max clamps and
// redistribution, weights, content scale snapping, and rect division.
// ============================================================================

// The size a slot resolves to without the flex pool: PIXELS and CONTENT
// carry their value, PERCENT a share of the distributable total, FILL a share
// of the viewport. AUTO and FLEX resolve from the remaining space instead and
// report 0 here.
static inline float wlx_slot_fixed_size(const WLX_Slot_Size *s,
                                        float adjusted_total, float viewport)
{
    switch (s->kind) {
        case WLX_SIZE_AUTO:
        case WLX_SIZE_FLEX:    return 0.0f;
        case WLX_SIZE_PIXELS:  return s->value;
        case WLX_SIZE_PERCENT: return (s->value * adjusted_total) / 100.0f;
        case WLX_SIZE_FILL:    return s->value * viewport;
        case WLX_SIZE_CONTENT: return s->value; // pre-resolved or fallback 0
        default: WLX_UNREACHABLE("Undefined slot size kind");
    }
}

// Clamp a resolved size to the slot's min / max (0 = unconstrained).
static inline float wlx_slot_clamp(const WLX_Slot_Size *s, float size) {
    if (s->min > 0 && size < s->min) size = s->min;
    if (s->max > 0 && size > s->max) size = s->max;
    return size;
}

// Device pixels per unit for the snap below: 1.0 for the standalone offsets
// callers (no context), before the first frame, and for a zeroed context.
static inline float wlx_content_scale_of(const WLX_Context *ctx) {
    return (ctx != NULL && ctx->content_scale > 0.0f) ? ctx->content_scale : 1.0f;
}

// Snap a unit coordinate to the device-pixel grid. Exact at scale 1.0: the
// multiply and the divide are identities, so the result equals
// floorf(v + 0.5f) bit for bit.
static inline float wlx_snap_unit(float v, float scale) {
    return floorf(v * scale + 0.5f) / scale;
}

// A CONTENT measure as a size for the solver: rounded up to the device-pixel
// grid. The solver snaps track boundaries to the nearest grid point, which
// keeps a whole number of device pixels exactly, so the track is never
// smaller than what it measured. A measure already on the grid, to within
// float noise, stays where it is.
static inline float wlx_content_size_on_grid(float m, float scale) {
    float px = m * scale;
    float whole = floorf(px + 0.5f);
    if (fabsf(px - whole) <= 1.0f / 1024.0f) return whole / scale;
    return ceilf(px) / scale;
}

// AUTO and FLEX slots share the remainder by weight: AUTO weighs 1, FLEX
// its value. The other kinds take a fixed size and no share.
static inline bool wlx_slot_is_weighted(const WLX_Slot_Size *s) {
    return s->kind == WLX_SIZE_AUTO || s->kind == WLX_SIZE_FLEX;
}

static inline float wlx_slot_weight(const WLX_Slot_Size *s) {
    return (s->kind == WLX_SIZE_FLEX) ? s->value : 1.0f;
}

#ifndef WLX_SLOT_SINGLE_PASS_CLAMP
// Pass 3 of the offsets math: iterative freeze-and-redistribute. Weighted
// slots that a min / max clamped are frozen at the clamp, and the space
// they freed or took is shared again among the rest, until no slot
// freezes (at most count rounds); then the offsets are rebuilt from the
// sizes, so offsets[count] == adjusted_total + the gaps. raw holds each
// slot's clamped size from pass 2, frozen the flags (all false on entry).
// Takes no context: the caller owns both buffers.
static void wlx_offsets_redistribute(float *offsets, size_t count, float adjusted_total,
                                     const WLX_Slot_Size *sizes, float gap, float scale,
                                     float *raw, bool *frozen)
{
    for (size_t iter = 0; iter < count; iter++) {
        bool changed = false;

        // Total unfrozen weight and frozen usage; fixed, percent, fill and
        // content sizes count as frozen.
        float unfrozen_weight = 0.0f;
        float frozen_total = 0.0f;
        for (size_t i = 0; i < count; i++) {
            if (frozen[i] || !wlx_slot_is_weighted(&sizes[i])) frozen_total += raw[i];
            else unfrozen_weight += wlx_slot_weight(&sizes[i]);
        }

        float unfrozen_remaining = adjusted_total - frozen_total;
        if (unfrozen_remaining < 0.0f) unfrozen_remaining = 0.0f;

        // Redistribute among unfrozen weighted slots
        for (size_t i = 0; i < count; i++) {
            if (frozen[i] || !wlx_slot_is_weighted(&sizes[i])) continue;

            float new_size = (unfrozen_weight > 0.0f)
                ? unfrozen_remaining * (wlx_slot_weight(&sizes[i]) / unfrozen_weight) : 0.0f;

            // Clamp and freeze if needed
            float clamped = wlx_slot_clamp(&sizes[i], new_size);
            if (clamped != new_size) {
                frozen[i] = true;
                raw[i] = clamped;
                changed = true;
            } else {
                raw[i] = new_size;
            }
        }

        if (!changed) break;
    }

    // Rebuild offsets from raw sizes with gap - snap to the device-pixel grid.
    float offset = 0.0f;
    for (size_t i = 0; i < count; i++) {
        offsets[i] = wlx_snap_unit(offset, scale);
        offset += raw[i];
        if (i < count - 1) offset += gap;
    }
    offsets[count] = wlx_snap_unit(offset, scale);
}
#endif

static inline void wlx_offsets_equal(float *offsets, size_t count, float total,
                                     float total_gap, float gap, float scale)
{
    // Equal division - subtract gap from distributable total, then snap
    // each boundary to the device-pixel grid to prevent sub-pixel gaps.
    float slot_total = total - total_gap;
    if (slot_total < 0.0f) slot_total = 0.0f;
    float slot_w = slot_total / (float)count;
    float offset = 0.0f;
    for (size_t i = 0; i <= count; i++) {
        offsets[i] = wlx_snap_unit(offset, scale);
        if (i < count) offset += slot_w + (i < count - 1 ? gap : 0.0f);
    }
}

#ifndef WLX_SLOT_SINGLE_PASS_CLAMP
static inline void *wlx_offsets_scratch_block(WLX_Context *ctx, size_t count, bool *heap_scratch)
{
    // One combined working block: floats first (stricter alignment),
    // bools after. Frame arena when a context is available (frame reset
    // reclaims it); heap fallback only for standalone callers without a
    // context.
    size_t bytes = count * (sizeof(float) + sizeof(bool));
    void *block;
    if (ctx != NULL) {
        block = wlx_scratch_alloc_bytes(ctx, bytes, _Alignof(float));
    } else {
        block = wlx_alloc(bytes);
        WLX_HARD_ASSERT(block != NULL, "Unable to allocate more RAM");
        *heap_scratch = true;
    }
    return block;
}
#endif

// Core offset math - fills offsets[0..count] given a total extent and
// optional per-slot sizes.  Used by both 1D layouts (single axis) and
// grid layouts (row axis + column axis).
// ctx provides the frame byte-scratch arena for the redistribution working
// buffers when count exceeds WLX_OFFSET_STACK_LIMIT; it may be NULL for
// standalone callers (the math needs no context), which then take a heap
// fallback. Callers with a context must not hold byte-scratch pointers
// across this call (the working-buffer allocation may grow the arena).
static inline void wlx_compute_offsets_ctx(WLX_Context *ctx,
                                           float *offsets, size_t count,
                                           float total, float viewport,
                                           const WLX_Slot_Size *sizes, float gap)
{
    assert(offsets != NULL);
    WLX_HARD_ASSERT(count > 0 && count <= WLX_MAX_SLOT_COUNT,
        "unreasonable slot count (negative count wrapped to size_t?)");
    const float scale = wlx_content_scale_of(ctx);

    float total_gap = gap * (float)(count > 1 ? count - 1 : 0);

    if (sizes == NULL) {
        wlx_offsets_equal(offsets, count, total, total_gap, gap, scale);
        return;
    }

    // Adjusted total: distributable space after subtracting inter-slot gaps
    float adjusted_total = total - total_gap;
    if (adjusted_total < 0.0f) adjusted_total = 0.0f;

    // Two-pass: measure fixed/percent, accumulate flex/auto weights
    float used = 0.0f;
    float total_weight = 0.0f;
    for (size_t i = 0; i < count; i++) {
        if (wlx_slot_is_weighted(&sizes[i])) total_weight += wlx_slot_weight(&sizes[i]);
        else used += wlx_slot_fixed_size(&sizes[i], adjusted_total, viewport);
    }
    float remaining = (adjusted_total - used > 0.0f) ? (adjusted_total - used) : 0.0f;

#ifndef WLX_SLOT_SINGLE_PASS_CLAMP
    // Redistribution scratch: the exact clamped size of every slot (pass 2
    // records it, so the rebuild in pass 3 is the only snapping stage and
    // each slot lands within one pixel of that size) plus the freeze flags.
    bool has_constraints = false;
    for (size_t i = 0; i < count; i++) {
        if (sizes[i].min > 0 || sizes[i].max > 0) {
            has_constraints = true;
            break;
        }
    }
    // Stack-allocate working arrays (slot counts are small, typically < 20)
    bool frozen_buf[WLX_OFFSET_STACK_LIMIT];
    float raw_buf[WLX_OFFSET_STACK_LIMIT];
    bool *frozen = frozen_buf;
    float *raw = raw_buf;
    bool heap_scratch = false;
    if (has_constraints && count > WLX_OFFSET_STACK_LIMIT) {
        void *block = wlx_offsets_scratch_block(ctx, count, &heap_scratch);
        raw = (float *)block;
        frozen = (bool *)((uint8_t *)block + count * sizeof(float));
    }
#endif

    // --- Pass 2: compute raw slot sizes and write offsets ---
    float offset = 0.0f;
    for (size_t i = 0; i < count; i++) {
        offsets[i] = offset;
        float slot_size;
        if (wlx_slot_is_weighted(&sizes[i])) {
            slot_size = (total_weight > 0.0f)
                ? remaining * (wlx_slot_weight(&sizes[i]) / total_weight) : 0.0f;
        } else {
            slot_size = wlx_slot_fixed_size(&sizes[i], adjusted_total, viewport);
        }
        slot_size = wlx_slot_clamp(&sizes[i], slot_size);
#ifndef WLX_SLOT_SINGLE_PASS_CLAMP
        if (has_constraints) {
            raw[i] = slot_size;
            frozen[i] = false;
        }
#endif
        offset += slot_size;
        if (i < count - 1) offset += gap;
        // Snap each boundary to the device-pixel grid to prevent sub-pixel gaps.
        offsets[i] = wlx_snap_unit(offsets[i], scale);
    }
    offsets[count] = wlx_snap_unit(offset, scale);

#ifndef WLX_SLOT_SINGLE_PASS_CLAMP
    // --- Pass 3: iterative freeze-and-redistribute (default) ---
    // Ensures offsets[count] == adjusted_total + total_gap by redistributing
    // surplus/deficit from clamped slots to unfrozen neighbors. Define
    // WLX_SLOT_SINGLE_PASS_CLAMP to skip this and keep the single-pass clamp.
    if (has_constraints) {
        wlx_offsets_redistribute(offsets, count, adjusted_total, sizes, gap, scale, raw, frozen);
        if (heap_scratch) wlx_free(raw);
    }
#endif // !WLX_SLOT_SINGLE_PASS_CLAMP
}

// Standalone entry: identical math without a context. Redistribution working
// buffers fall back to the heap above WLX_OFFSET_STACK_LIMIT slots; in-core
// callers use wlx_compute_offsets_ctx so frame work rides the frame arena.
static inline void wlx_compute_offsets(float *offsets, size_t count,
                                       float total, float viewport,
                                       const WLX_Slot_Size *sizes, float gap)
{
    wlx_compute_offsets_ctx(NULL, offsets, count, total, viewport, sizes, gap);
}

static inline void wlx_compute_slot_offsets(WLX_Context *ctx, WLX_Layout *l, const WLX_Slot_Size *sizes) {
    assert(l != NULL);
    assert(l->count > 0);
    float total = wlx_layout_main_extent(l);
    wlx_compute_offsets_ctx(ctx, wlx_layout_offsets(ctx, l), l->count, total, l->viewport, sizes, l->gap);
}

// The rects of `count` slots from their boundaries, as a linear layout cuts
// its slots: each spans its two boundaries less the gap that follows it.
static void wlx_rects_from_offsets(WLX_Rect r, WLX_Orient orient, size_t count,
    const float *offsets, float gap, WLX_Rect *out)
{
    for (size_t i = 0; i < count; i++) {
        float trailing = (i + 1 < count) ? gap : 0.0f;
        float len = offsets[i + 1] - offsets[i] - trailing;
        out[i] = (orient == WLX_HORZ)
            ? (WLX_Rect){ r.x + offsets[i], r.y, len, r.h }
            : (WLX_Rect){ r.x, r.y + offsets[i], r.w, len };
    }
}

// Equal division slot by slot, accumulating the boundaries exactly as the
// offsets math's equal path does, so the rects match a layout's; no buffer.
static void wlx_rect_divide_equal(WLX_Rect r, WLX_Orient orient, size_t count,
    float extent, float gap, WLX_Rect *out)
{
    float total_gap = gap * (float)(count - 1);
    float slot = extent - total_gap;
    if (slot < 0.0f) slot = 0.0f;
    slot /= (float)count;
    float offset = 0.0f;
    float a = wlx_snap_unit(offset, 1.0f);
    for (size_t i = 0; i < count; i++) {
        offset += slot + (i < count - 1 ? gap : 0.0f);
        float b = wlx_snap_unit(offset, 1.0f);
        float trailing = (i + 1 < count) ? gap : 0.0f;
        out[i] = (orient == WLX_HORZ)
            ? (WLX_Rect){ r.x + a, r.y, b - a - trailing, r.h }
            : (WLX_Rect){ r.x, r.y + a, r.w, b - a - trailing };
        a = b;
    }
}

WLXDEF void wlx_rect_divide(WLX_Rect r, WLX_Orient orient, size_t count,
    const WLX_Slot_Size *sizes, float gap, WLX_Rect *out)
{
    if (count == 0 || out == NULL) return;
    if (count > WLX_MAX_SLOT_COUNT) count = WLX_MAX_SLOT_COUNT;
    if (wlx_is_negative_unset(gap)) gap = 0.0f;
    float extent = (orient == WLX_HORZ) ? r.w : r.h;
    if (sizes == NULL) {
        wlx_rect_divide_equal(r, orient, count, extent, gap, out);
        return;
    }

    // CONTENT and FILL have nothing to resolve against here: they take a
    // FLEX(1) share (AUTO, which keeps their min and max).
    bool remap = false;
    for (size_t i = 0; i < count; i++) {
        if (sizes[i].kind == WLX_SIZE_CONTENT || sizes[i].kind == WLX_SIZE_FILL) { remap = true; break; }
    }

    // Boundaries (count + 1) and the mapped sizes: on the stack up to
    // WLX_OFFSET_STACK_LIMIT slots, one heap block above. Without memory the
    // slots divide equally.
    float offsets_buf[WLX_OFFSET_STACK_LIMIT + 1];
    WLX_Slot_Size sizes_buf[WLX_OFFSET_STACK_LIMIT];
    float *offsets = offsets_buf;
    WLX_Slot_Size *mapped = sizes_buf;
    void *block = NULL;
    if (count > WLX_OFFSET_STACK_LIMIT) {
        block = wlx_alloc(count * sizeof(WLX_Slot_Size) + (count + 1) * sizeof(float));
        if (block == NULL) {
            wlx_rect_divide_equal(r, orient, count, extent, gap, out);
            return;
        }
        mapped = (WLX_Slot_Size *)block;
        offsets = (float *)((uint8_t *)block + count * sizeof(WLX_Slot_Size));
    }
    const WLX_Slot_Size *use = sizes;
    if (remap) {
        for (size_t i = 0; i < count; i++) {
            mapped[i] = sizes[i];
            if (sizes[i].kind == WLX_SIZE_CONTENT || sizes[i].kind == WLX_SIZE_FILL) {
                mapped[i].kind = WLX_SIZE_AUTO;
                mapped[i].value = 1.0f;
            }
        }
        use = mapped;
    }
    wlx_compute_offsets(offsets, count, extent, extent, use, gap);
    wlx_rects_from_offsets(r, orient, count, offsets, gap, out);
    if (block != NULL) wlx_free(block);
}


// ============================================================================
// Layout fetch and child report
//
// Taking the next slot of an open layout (linear, grid, auto or dynamic) and
// the class it reports as, and a child's report of its size to the layout
// that holds it.
// ============================================================================

static inline WLX_Rect wlx_calc_grid_slot_rect(const WLX_Context *ctx, const WLX_Layout *l,
    size_t row, size_t col, size_t row_span, size_t col_span)
{
    assert(l != NULL);
    assert(l->kind == WLX_LAYOUT_GRID);
    assert(row + row_span <= l->grid.rows);
    assert(col + col_span <= l->grid.cols);

    const float *row_off = wlx_grid_row_offsets(ctx, l);
    const float *col_off = wlx_grid_col_offsets(ctx, l);
    float raw_w = col_off[col + col_span] - col_off[col];
    float raw_h = row_off[row + row_span] - row_off[row];
    float col_gap = (col + col_span < l->grid.cols) ? l->gap : 0.0f;
    float row_gap = (row + row_span < l->grid.rows) ? l->gap : 0.0f;

    return (WLX_Rect){
        .x = l->rect.x + col_off[col],
        .y = l->rect.y + row_off[row],
        .w = raw_w - col_gap,
        .h = raw_h - row_gap,
    };
}

static inline WLX_Rect wlx_calc_layout_slot_rect(const WLX_Context *ctx, const WLX_Layout *l, size_t cell_index, size_t span) {
    assert(l != NULL);
    assert(l->count > 0);
    assert(cell_index < l->count);
    assert((cell_index + span) <= l->count);

    WLX_Rect slot_rect = {0};
    const float *offsets = wlx_layout_offsets(ctx, l);
    float raw = offsets[cell_index + span] - offsets[cell_index];
    float trailing_gap = (cell_index + span < l->count) ? l->gap : 0.0f;

    switch (l->linear.orient) {
        case WLX_HORZ: {
            slot_rect.x = l->rect.x + offsets[cell_index];
            slot_rect.y = l->rect.y;
            slot_rect.w = raw - trailing_gap;
            slot_rect.h = l->rect.h;
            break;
        }
        case WLX_VERT: {
            slot_rect.x = l->rect.x;
            slot_rect.y = l->rect.y + offsets[cell_index];
            slot_rect.w = l->rect.w;
            slot_rect.h = raw - trailing_gap;
            break;
        }
        default:
            WLX_UNREACHABLE("Undefined orientation");
    }

    return slot_rect;
}

// The rect a slot fetch returns after it reported an overrun: zero-size on
// the main axis at the layout's far edge, so the child draws nothing
// measurable and no real child is overdrawn. The fetch leaves index and
// cursor where they were and marks the layout so the child's parent
// contribution is skipped.
static inline WLX_Rect wlx_layout_overrun_rect(const WLX_Layout *l) {
    float extent = wlx_layout_main_extent(l);
    if (l->linear.orient == WLX_HORZ) {
        return (WLX_Rect){ l->rect.x + extent, l->rect.y, 0.0f, l->rect.h };
    }
    return (WLX_Rect){ l->rect.x, l->rect.y + extent, l->rect.w, 0.0f };
}

static inline WLX_Rect wlx_grid_overrun_rect(const WLX_Context *ctx, const WLX_Layout *l) {
    const float *row_off = wlx_grid_row_offsets(ctx, l);
    return (WLX_Rect){ l->rect.x, l->rect.y + row_off[l->grid.rows], l->rect.w, 0.0f };
}

// A grid row's kind, one byte a row: pixels, a share of the grid's height
// (PERCENT, and FILL, which in a grid resolves against the grid itself), or
// flexible (FLEX and AUTO take what the other rows leave); 0 for CONTENT.
enum { WLX_GRID_ROW_PX = 1, WLX_GRID_ROW_SHARE = 2, WLX_GRID_ROW_FLEXIBLE = 3 };

// The class of one slot of a linear layout with slot sizes: pixels and FILL
// (which resolves against the visible rect) are fixed, CONTENT is the
// child's measure, and PERCENT, FLEX and AUTO are shares of the layout.
static inline WLX_Slot_Class wlx_slot_class_of_kind(WLX_Size_Kind kind) {
    switch (kind) {
        case WLX_SIZE_PIXELS:
        case WLX_SIZE_FILL:    return WLX_SLOT_CLASS_FIXED;
        case WLX_SIZE_CONTENT: return WLX_SLOT_CLASS_CONTENT;
        default:               return WLX_SLOT_CLASS_FOLLOWS;
    }
}

// The class of one-row cell `row` of grid l.
static WLX_Slot_Class wlx_grid_row_class(const WLX_Context *ctx, const WLX_Layout *l, size_t row) {
    if (l->grid.dynamic) return WLX_SLOT_CLASS_FIXED;
    if (wlx_grid_row_is_content(ctx, l, row)) return WLX_SLOT_CLASS_CONTENT;
    if (l->grid.rows_equal) return WLX_SLOT_CLASS_FOLLOWS;
    if (l->has_grid_row_kinds && row < l->grid.rows) {
        uint8_t k = wlx_pool_scratch(ctx)[l->grid_row_kinds_off + row];
        if (k == WLX_GRID_ROW_SHARE || k == WLX_GRID_ROW_FLEXIBLE) return WLX_SLOT_CLASS_FOLLOWS;
        if (k == 0) return WLX_SLOT_CLASS_CONTENT;
    }
    // A grid that recorded no row kinds has only pixel and CONTENT rows.
    return WLX_SLOT_CLASS_FIXED;
}

// Record a successful fetch: its first slot, its span, its class, and one
// more child placed.
static inline void wlx_layout_note_fetch(WLX_Layout *l, size_t first, size_t span,
                                         WLX_Slot_Class cls) {
    l->fetch_first = first;
    l->fetch_span  = span;
    l->fetch_class = cls;
    l->placed     += 1;
}

// The grid arm of the slot fetch: the explicit placement of wlx_grid_cell
// or the cursor's cell (a span counts columns), rows grown on demand in an
// auto grid, the cell's decor drawn and the cursor advanced row-major.
static WLX_Rect wlx_grid_slot_rect(WLX_Context *ctx, WLX_Layout *l, size_t span) {
    size_t row, col, rspan, cspan;

    if (l->grid.cell_set) {
        // Explicit placement via grid_cell()
        row   = l->grid.next_row;
        col   = l->grid.next_col;
        rspan = l->grid.next_row_span;
        cspan = l->grid.next_col_span;
        l->grid.cell_set = false;
    } else {
        // Auto-advance: row-major, left-to-right, top-to-bottom
        row   = l->grid.cursor_row;
        col   = l->grid.cursor_col;
        rspan = 1;
        cspan = span;  // 1D span -> col_span for grid auto-advance
    }

    // Dynamic grid: grow rows on demand when cursor/explicit placement
    // reaches beyond the current row count. A span that does not fit
    // the columns is an overrun and grows nothing.
    bool cols_ok = col + cspan <= l->grid.cols;
    if (cols_ok && l->grid.dynamic && (row + rspan) > l->grid.rows) {
        size_t rows_needed = (row + rspan) - l->grid.rows;
        size_t new_total = l->grid.rows + rows_needed;

        wlx_sub_arena_extend_to(&ctx->arena.dyn_offsets,
            l->grid.row_offsets_base + new_total + 1);

        // row_off[r] is where row r starts, as in a fixed grid: a row after
        // the first moves the boundary in front of it past the gap, so the
        // trailing-gap rule of wlx_calc_grid_slot_rect holds for every row.
        // Each boundary snaps to the device grid as it is written, as in
        // the auto linear growth.
        float *row_off = wlx_grid_row_offsets(ctx, l);
        float scale = wlx_content_scale_of(ctx);
        for (size_t r = l->grid.rows; r < new_total; r++) {
            float effective = (l->grid.next_row_size > 0.0f)
                ? l->grid.next_row_size : l->grid.row_size;
            if (r > 0) row_off[r] = wlx_snap_unit(row_off[r] + l->gap, scale);
            row_off[r + 1] = wlx_snap_unit(row_off[r] + effective, scale);
            l->grid.next_row_size = 0.0f;
        }
        l->grid.rows = new_total;
        l->count = l->grid.rows * l->grid.cols;
    }

    if (!WLX_CONTRACT(ctx, cols_ok && row + rspan <= l->grid.rows,
            WLX_ERR_GRID_BOUNDS, "grid overrun: the cell or span lies outside the grid")) {
        (void)wlx_layout_take_pending(l);
        l->slot_clamped = true;
        return wlx_grid_overrun_rect(ctx, l);
    }

    WLX_Rect slot_rect = wlx_calc_grid_slot_rect(ctx, l, row, col, rspan, cspan);
    wlx_layout_draw_slot_decor(ctx, l, slot_rect);

    l->grid.last_placed_row      = row;
    l->grid.last_placed_col      = col;
    l->grid.last_placed_row_span = rspan;
    l->grid.last_placed_col_span = cspan;
    wlx_layout_note_fetch(l, row * l->grid.cols + col, cspan,
        (rspan > 1) ? WLX_SLOT_CLASS_SPAN : wlx_grid_row_class(ctx, l, row));

    // Advance cursor past this cell (row-major order)
    l->grid.cursor_col = col + cspan;
    if (l->grid.cursor_col >= l->grid.cols) {
        l->grid.cursor_col = 0;
        l->grid.cursor_row += 1;
    }

    return slot_rect;
}

// Append span slots to an auto linear layout: the next size (from
// wlx_layout_auto_slot, else the fixed slot size; a missing size is
// reported and takes 1 px), snapped offsets past the last slot. As in a
// fixed layout, offsets[i] is where slot i starts: a slot after the first
// moves the boundary in front of it past the gap, so the trailing-gap rule
// of wlx_calc_layout_slot_rect holds. A position is reported and dropped
// (the slot is taken in sequence); returns the position to use. *cls gets
// the class of the size the slots took: a pending auto slot's kind
// (pixels, CONTENT and FILL resolve to a fixed size; PERCENT, FLEX and AUTO
// to a share of the layout), else the layout's fixed slot size.
static int wlx_layout_grow_dynamic(WLX_Context *ctx, WLX_Layout *l, int pos, size_t span,
                                   WLX_Slot_Class *cls) {
    if (!WLX_CONTRACT(ctx, pos < 0, WLX_ERR_BAD_ARGUMENT,
            "positional slot access on a dynamic layout: the slot is taken in sequence"))
        pos = -1;

    *cls = WLX_SLOT_CLASS_FIXED;
    if (l->linear.next_slot_size > 0.0f) {
        WLX_Size_Kind k = l->linear.next_slot_kind;
        if (k == WLX_SIZE_PERCENT || k == WLX_SIZE_FLEX || k == WLX_SIZE_AUTO)
            *cls = WLX_SLOT_CLASS_FOLLOWS;
    }
    float effective = (l->linear.next_slot_size > 0.0f) ? l->linear.next_slot_size : l->linear.slot_size;
    effective = wlx_contract_positive_px(ctx, effective,
        "auto layout in variable-size mode: no wlx_layout_auto_slot_px before this child; using 1 px",
        NULL, 0);
    l->linear.next_slot_size = 0.0f;

    wlx_sub_arena_extend_to(&ctx->arena.dyn_offsets,
        l->linear.slot_size_offsets_base + l->count + span + 1);
    float *offsets = wlx_layout_offsets(ctx, l);
    float scale = wlx_content_scale_of(ctx);
    for (size_t s = 0; s < span; s++) {
        size_t i = l->count + s;
        if (i > 0) offsets[i] = wlx_snap_unit(offsets[i] + l->gap, scale);
        offsets[i + 1] = wlx_snap_unit(offsets[i] + effective, scale);
    }
    l->count += span;
    return pos;
}

static WLX_Rect wlx_layout_slot_rect(WLX_Context *ctx, WLX_Layout *l, int pos, size_t span) {
    assert(l != NULL);
    l->slot_clamped = false;

    // A span is a slot count. 0 takes one slot (a zeroed option struct;
    // wlx_grid_cell reads it the same way), and a span past
    // WLX_MAX_SLOT_COUNT - a negative int converted - is reported and takes
    // one slot, before any sum below can wrap.
    if (span == 0) span = 1;
    else if (!WLX_CONTRACT(ctx, span <= WLX_MAX_SLOT_COUNT, WLX_ERR_BAD_ARGUMENT,
            "slot span exceeds WLX_MAX_SLOT_COUNT (a negative int?); using 1"))
        span = 1;

    if (l->kind == WLX_LAYOUT_GRID) return wlx_grid_slot_rect(ctx, l, span);
    WLX_Slot_Class dyn_class = WLX_SLOT_CLASS_NONE;
    if (l->linear.dynamic) pos = wlx_layout_grow_dynamic(ctx, l, pos, span, &dyn_class);

    size_t cell_index = (pos < 0) ? l->index : (size_t)pos;
    if (!l->linear.dynamic
        && !WLX_CONTRACT(ctx, cell_index + span <= l->count, WLX_ERR_SLOT_OVERRUN,
               (pos < 0) ? "slot overrun: more children than slots in this layout"
                         : "slot position past the layout's slot count")) {
        (void)wlx_layout_take_pending(l);
        l->slot_clamped = true;
        return wlx_layout_overrun_rect(l);
    }
    WLX_Rect slot_rect = wlx_calc_layout_slot_rect(ctx, l, cell_index, span);
    wlx_layout_draw_slot_decor(ctx, l, slot_rect);

    l->index = cell_index + span;
    WLX_Slot_Class cls;
    if (span > 1) {
        cls = WLX_SLOT_CLASS_SPAN;
    } else if (l->linear.dynamic) {
        cls = dyn_class;
    } else {
        const WLX_Slot_Size *sizes = wlx_layout_slot_sizes(ctx, l);
        cls = (sizes != NULL) ? wlx_slot_class_of_kind(sizes[cell_index].kind)
                              : WLX_SLOT_CLASS_FOLLOWS;
    }
    wlx_layout_note_fetch(l, cell_index, span, cls);

    return slot_rect;
}

// Widget prologue helper - consolidates the cell->scroll->resolve
// sequence shared by every widget implementation.
typedef struct {
    WLX_Rect slot_rect;  // the raw layout cell (before alignment/sizing)
    WLX_Rect rect;       // the resolved widget rect (aligned/sized within cell)
} WLX_Widget_Rect;

// Collects the layout + sizing fields passed to wlx_widget_begin.
typedef struct {
    int       pos;
    size_t    span;
    float     padding;
    float     padding_top;
    float     padding_right;
    float     padding_bottom;
    float     padding_left;
    float     width;
    float     height;
    float     min_w;
    float     min_h;
    float     max_w;
    float     max_h;
    WLX_Align align;
    bool      overflow;
    // Intrinsic (natural) width offered to a HORZ CONTENT parent slot when
    // no explicit width is set; 0 = none. Always the single-line unwrapped
    // measure: a pure function of content, so the contribution never depends
    // on the width being computed.
    float intrinsic_w;
    // A CONTENT track receives only a height that is set (wlx_slot_rect): an
    // unset one reports nothing, where a widget offers last frame's cell.
    bool given_only;
} WLX_Widget_Layout;

// Extract a WLX_Widget_Layout from any widget opt struct that uses the
// standard WLX_LAYOUT_SLOT_FIELDS + WLX_WIDGET_SIZING_FIELDS macros.
#define WLX_WIDGET_LAYOUT(opt) \
    (WLX_Widget_Layout){ \
        .pos = (opt).pos, .span = (opt).span, .padding = (opt).padding, \
        .padding_top = (opt).padding_top, .padding_right = (opt).padding_right, \
        .padding_bottom = (opt).padding_bottom, .padding_left = (opt).padding_left, \
        .width = (opt).width, .height = (opt).height, \
        .min_w = (opt).min_width, .min_h = (opt).min_height, \
        .max_w = (opt).max_width, .max_h = (opt).max_height, \
        .align = (opt).slot_align, .overflow = (opt).overflow, \
    }

// Aggregated description of a child's contribution to its parent layout's
// content tracking: measured height and (when the child has one) intrinsic
// or explicit width. Pass WLX_SLOT_SKIP for slot_index / grid_row /
// grid_col to skip the per-slot CONTENT bucket, the per-row grid buckets
// or the per-column grid bucket.
typedef struct {
    float  h_contrib;
    float  w_contrib;
    size_t slot_index;
    size_t grid_row;
    size_t grid_col;
    // A nested layout: in a CONTENT slot of a vertical layout it counts the
    // slot toward the content height, where a widget counts its own height.
    bool   counts_content_slot;
} WLX_Parent_Contribution;

// The height of slot `slot` of a vertical linear layout, without the gap
// after it. The offsets are slot boundaries, so a slot that is not the last
// spans the gap after it too; the layout's close adds the gaps once
// (l->gap * (l->placed - 1)).
static inline float wlx_layout_vert_slot_height(const WLX_Context *ctx, const WLX_Layout *l,
                                                size_t slot) {
    const float *off = wlx_layout_offsets(ctx, l);
    float h = off[slot + 1] - off[slot];
    if (slot + 1 < l->count) h -= l->gap;
    return h;
}

// Single entry point for "child contributes its measured extents to parent
// content tracking". Updates the parent's accumulated_content_height
// (HORZ max, VERT/grid sum; height-only by design - it feeds auto-height
// scroll panels; a child in one pixel slot of a vertical linear layout
// counts the slot's height there), the per-slot CONTENT bucket (which
// stores the parent's MAIN-AXIS extent: child heights for VERT parents,
// child widths for HORZ parents), and a grid parent's per-row and
// per-column buckets (the tallest one-row cell of each row, the widest
// one-column cell of each tracked CONTENT column).
static inline void wlx_contribute_to_parent_layout(
    WLX_Context *ctx, WLX_Layout *parent, WLX_Parent_Contribution c)
{
    if (wlx_layout_is_horz(parent)) {
        if (c.h_contrib > parent->accumulated_content_height)
            parent->accumulated_content_height = c.h_contrib;
    } else {
        // A child in one fixed slot of a vertical layout (WLX_SLOT_CLASS_FIXED:
        // pixels, linear FILL, an auto slot) occupies the slot, as a nested
        // layout does (wlx_layout_close): one shorter than its slot leaves
        // the rest of it, which the layout still draws, and one taller draws
        // past it, which adds nothing. Any other slot counts the child's own
        // height: a percentage or FLEX slot follows the layout's height, a
        // CONTENT slot is the child's measure, and a span of slots is left
        // to the child. The per-slot and grid buckets below keep the child's
        // own height. A nested layout (counts_content_slot) counts a CONTENT
        // slot whole too: its measure is the layout's, padding and gaps in.
        float h = c.h_contrib;
        if (parent->kind == WLX_LAYOUT_LINEAR
            && c.slot_index == parent->fetch_first && c.slot_index < parent->count
            && (parent->fetch_class == WLX_SLOT_CLASS_FIXED
                || (c.counts_content_slot && parent->fetch_class == WLX_SLOT_CLASS_CONTENT))) {
            h = wlx_layout_vert_slot_height(ctx, parent, c.slot_index);
        }
        parent->accumulated_content_height += h;
    }

    if (parent->has_content_slot_measures
        && c.slot_index < WLX_CONTENT_SLOTS_MAX && c.slot_index < parent->count) {
        float main_extent = wlx_layout_is_horz(parent) ? c.w_contrib : c.h_contrib;
        wlx_layout_content_measures(ctx, parent)[c.slot_index] += main_extent;
    }

    // A grid parent. The cell is the one the parent's last fetch placed
    // (nothing fetches from a parent while its child is open). A cell that
    // spans several rows adds nothing to the per-row heights, and one that
    // spans several columns nothing to the column widths: its extent
    // belongs to no single track. The per-row heights size CONTENT rows
    // and sum to the grid's own content height, and a widget with no
    // height reports its cell height, which over a span includes the
    // other rows: credited to the first row, they were counted twice, and
    // again on every frame wherever the rows follow that sum.
    if (parent->has_grid_row_content_heights && c.grid_row < parent->grid.rows
        && parent->grid.last_placed_row_span <= 1) {
        float *rch = wlx_grid_row_content_heights(ctx, parent);
        if (c.h_contrib > rch[c.grid_row])
            rch[c.grid_row] = c.h_contrib;
    }
    if (parent->has_grid_col_content_widths && c.grid_col < parent->grid.cols
        && parent->grid.last_placed_col_span <= 1) {
        float *ccw = wlx_grid_col_content_widths(ctx, parent);
        if (c.w_contrib > ccw[c.grid_col])
            ccw[c.grid_col] = c.w_contrib;
    }
}

// ============================================================================
// Input and clipboard
//
// Key, modifier and mouse queries over the frame's input, the clipboard
// calls, and the composition anchor a focused text field pushes to the
// backend.
// ============================================================================

WLXDEF bool wlx_is_key_down(WLX_Context *ctx, WLX_Key_Code key) {
    return key >= 0 && key < WLX_KEY_COUNT && ctx->input.keys_down[key];
}

WLXDEF bool wlx_is_key_pressed(WLX_Context *ctx, WLX_Key_Code key) {
    return key >= 0 && key < WLX_KEY_COUNT && ctx->input.keys_pressed[key];
}

WLXDEF bool wlx_is_key_actuated(WLX_Context *ctx, WLX_Key_Code key) {
    return key >= 0 && key < WLX_KEY_COUNT &&
           (ctx->input.keys_pressed[key] || ctx->input.keys_repeated[key]);
}

WLXDEF bool wlx_mod_down(WLX_Context *ctx, uint32_t mask) {
    return (ctx->input.modifiers & mask) == mask;
}

WLXDEF bool wlx_command_is_super(WLX_Context *ctx) {
#if defined(__APPLE__)
    WLX_UNUSED(ctx);
    return true;
#else
    return ctx->input.command_is_super;
#endif
}

WLXDEF bool wlx_mod_command_down(WLX_Context *ctx) {
    if (wlx_command_is_super(ctx)) return wlx_mod_down(ctx, WLX_MOD_SUPER);
    // Ctrl with Alt also down is AltGr on Windows (browsers, SDL3 and GLFW
    // all report it so), which types the layout's character: not a chord.
    return wlx_mod_down(ctx, WLX_MOD_CTRL) && !wlx_mod_down(ctx, WLX_MOD_ALT);
}

WLXDEF bool wlx_is_mouse_down(WLX_Context *ctx, WLX_Mouse_Button button) {
    switch (button) {
        case WLX_MOUSE_LEFT:   return ctx->input.mouse_down;
        case WLX_MOUSE_RIGHT:  return ctx->input.mouse_right_down;
        case WLX_MOUSE_MIDDLE: return ctx->input.mouse_middle_down;
    }
    return false;
}

WLXDEF bool wlx_is_mouse_pressed(WLX_Context *ctx, WLX_Mouse_Button button) {
    switch (button) {
        case WLX_MOUSE_LEFT:   return ctx->input.mouse_clicked;
        case WLX_MOUSE_RIGHT:  return ctx->input.mouse_right_clicked;
        case WLX_MOUSE_MIDDLE: return ctx->input.mouse_middle_clicked;
    }
    return false;
}

WLXDEF void wlx_clipboard_set_text(WLX_Context *ctx, const char *text, size_t len) {
    if (ctx->backend.clipboard_set == NULL || text == NULL) return;
    ctx->backend.clipboard_set(text, len, ctx->backend.user);
}

WLXDEF size_t wlx_clipboard_get_copy(WLX_Context *ctx, char *out, size_t out_size) {
    if (out == NULL || out_size == 0) return 0;
    out[0] = '\0';
    if (ctx->backend.clipboard_get == NULL) return 0;
    const char *src = ctx->backend.clipboard_get(ctx->backend.user);
    if (src == NULL) return 0;

    size_t src_len = strlen(src);
    size_t copy = src_len < out_size - 1 ? src_len : out_size - 1;
    // Never split a UTF-8 codepoint at the truncation boundary: back up over
    // any trailing continuation bytes (0b10xxxxxx) of an incomplete sequence.
    copy = wlx_utf8_floor(src, copy);
    memcpy(out, src, copy);
    out[copy] = '\0';
    return copy;
}

// A backend clipboard transport's C string: the span copied into a
// grow-and-reuse buffer (wlx_buf_reserve), NUL terminated, capped at
// max - 1 bytes and cut at a UTF-8 boundary there. NULL when the buffer
// cannot grow; text may be NULL when len is 0.
static inline const char *wlx_clipboard_cstr(char **buf, size_t *cap,
                                             const char *text, size_t len, size_t max) {
    if (len > max - 1) len = wlx_utf8_floor(text, max - 1);
    if (!wlx_buf_reserve(buf, cap, len + 1)) return NULL;
    if (len > 0) memcpy(*buf, text, len);
    (*buf)[len] = '\0';
    return *buf;
}

WLXDEF WLX_Text_Input_Area wlx_text_input_area(const WLX_Context *ctx) {
    return ctx->text_entry.applied;
}

WLXDEF bool wlx_text_composing(const WLX_Context *ctx) {
    return ctx->text_entry.composing_id != 0;
}

static inline bool wlx_text_input_area_equal(const WLX_Text_Input_Area *a,
    const WLX_Text_Input_Area *b)
{
    return a->active == b->active && a->multiline == b->multiline
        && a->password == b->password && a->cursor == b->cursor
        && a->line.x == b->line.x && a->line.y == b->line.y
        && a->line.w == b->line.w && a->line.h == b->line.h;
}

// The kind of field a composition anchor belongs to, as bits of the
// recorded WLX_Text_Input_Area: a multiline field takes newlines, a
// password field hides its text from the input method.
typedef enum {
    WLX_TEXT_FIELD_SINGLE_LINE = 0,
    WLX_TEXT_FIELD_MULTILINE   = 1 << 0,
    WLX_TEXT_FIELD_PASSWORD    = 1 << 1,
} WLX_Text_Field_Kind;

// Record the focused editable text widget's caret line for this frame's
// composition anchor. One widget holds focus, so the last record wins.
static inline void wlx_text_input_area_record(WLX_Context *ctx, WLX_Id id, WLX_Rect line,
    float cursor, unsigned kind)
{
    WLX_Text_Input_Area a;
    a.active = true;
    a.line = line;
    a.cursor = cursor;
    a.multiline = (kind & WLX_TEXT_FIELD_MULTILINE) != 0;
    a.password = (kind & WLX_TEXT_FIELD_PASSWORD) != 0;
    ctx->text_entry.area = a;
    ctx->text_entry.owner = id;
}

// The composition anchor and its owner are rebuilt by this frame's
// widgets; last frame's composition owner rolls into composing_prev_id.
static void wlx_text_entry_frame_begin(WLX_Context *ctx) {
    memset(&ctx->text_entry.area, 0, sizeof(ctx->text_entry.area));
    ctx->text_entry.owner = 0;
    ctx->text_entry.composing_prev_id = ctx->text_entry.composing_id;
    ctx->text_entry.composing_id = 0;
}

// Composition anchor: pushed to the backend only when it changed since
// the last push (an inactive frame after an active one pushes once).
// Focus moving straight from one text widget to another is a loss
// first: the backend gets one inactive frame, which ends the leaving
// widget's composition on the platform, and the new owner's anchor
// follows on the next frame.
static void wlx_text_entry_frame_flush(WLX_Context *ctx) {
    if (ctx->text_entry.area.active && ctx->text_entry.applied.active
            && ctx->text_entry.owner != ctx->text_entry.applied_owner) {
        memset(&ctx->text_entry.area, 0, sizeof(ctx->text_entry.area));
    }
    if (!wlx_text_input_area_equal(&ctx->text_entry.area, &ctx->text_entry.applied)) {
        ctx->text_entry.applied = ctx->text_entry.area;
        ctx->text_entry.applied_owner = ctx->text_entry.area.active ? ctx->text_entry.owner : 0;
        if (ctx->backend.set_text_input_area != NULL) {
            ctx->backend.set_text_input_area(&ctx->text_entry.applied, ctx->backend.user);
        }
    }
}

// ============================================================================
// Interaction and focus
//
// Focus traversal and the frame's arbitration of the previous frame's
// candidates, then wlx_get_interaction: hover, click, focus, drag and
// keyboard handling for one rect.
// ============================================================================

// The Tab ring's next stop. Focusable candidates on the highest layer that
// has any form the ring, in declaration (array) order; start_id is the
// current keyboard focus (or the mouse-focused field), 0 for none. Forward
// returns the first ring member after start (wrapping to the first member),
// backward the latest member before it (wrapping to the last); a start that
// is not on the ring lands on the first / last member; a ring of one returns
// that member. 0 when no candidate is focusable.
static WLX_Id wlx_focus_next_stop(const WLX_Candidate_List *prev,
                                  WLX_Id start_id, bool backward)
{
    int top = -1;
    for (size_t i = 0; i < prev->count; i++) {
        if (prev->items[i].focusable && prev->items[i].layer > top) top = prev->items[i].layer;
    }
    if (top < 0) return 0;

    bool   have_start = false, have_first = false;
    bool   have_after = false, have_before = false;
    size_t first = 0, last = 0, after = 0, before = 0;
    for (size_t i = 0; i < prev->count; i++) {
        const WLX_Interaction_Candidate *c = &prev->items[i];
        if (!c->focusable || c->layer != top) continue;
        if (!have_first) { first = i; have_first = true; }
        last = i;
        if (start_id != 0 && c->id == start_id) { have_start = true; continue; }
        if (!have_start) { before = i; have_before = true; }    // latest member before start
        else if (!have_after) { after = i; have_after = true; } // first member after start
    }
    size_t target;
    if (!have_start)   target = backward ? last : first;
    else if (backward) target = have_before ? before : last;
    else               target = have_after ? after : first;
    return prev->items[target].id;
}

// Whether a widget of the frame before is a text field.
static bool wlx_candidate_is_field(const WLX_Candidate_List *prev, WLX_Id id) {
    for (size_t i = 0; i < prev->count; i++) {
        if (prev->items[i].id == id) return prev->items[i].field;
    }
    return false;
}

// Release the typing-focus holder (inputbox / editor) at frame begin: it
// reports just_unfocused when queried this frame (focus_released_id), and
// its successor may take active_id the same frame. Clears the holder's Tab
// claim too - the next holder recomputes it when queried.
static inline void wlx_interaction_release_focus_holder(WLX_Context *ctx) {
    ctx->interaction.focus_released_id = ctx->interaction.active_id;
    ctx->interaction.active_id = 0;
    ctx->interaction.active_is_focus = false;
    ctx->interaction.active_consumes_tab = false;
}

// Blur the queried focus widget now: drop active_id and report the edge.
static inline void wlx_interaction_blur(WLX_Context *ctx, WLX_Interaction *result) {
    ctx->interaction.active_id = 0;
    result->focused = false;
    result->just_unfocused = true;
}

// Whether the widget that asked for the focus gets it in this frame. A fresh
// press decides the focus by itself and drops the request, and so does a
// widget that was not queried, or was disabled, in the frame before. A press
// held on a widget (a drag, a text selection, a button going down) finishes
// first, the frame of its release included, and the request waits. It asks for
// no frames meanwhile, since the release brings one; only when the button is up
// already (an input handler reported the press and the release in one frame)
// would nothing bring the next.
static bool wlx_focus_request_due(WLX_Context *ctx, const WLX_Candidate_List *prev, bool press_held) {
    if (ctx->interaction.focus_request_id == 0) return false;
    bool declared = false;
    for (size_t i = 0; i < prev->count && !declared; i++) {
        declared = prev->items[i].id == ctx->interaction.focus_request_id;
    }
    if (!declared || ctx->input.mouse_clicked) {
        ctx->interaction.focus_request_id = 0;
        return false;
    }
    if (press_held || (ctx->interaction.active_id != 0 && !ctx->interaction.active_is_focus)) {
        if (!ctx->input.mouse_down) wlx_request_frame(ctx);
        return false;
    }
    return true;
}

// Move the focus to the widget that asked for it. A field shows its caret and
// takes the ring only if the ring is showing, as after a click, or was showing
// when it asked: its holder may be gone since, a search field closed by Escape.
// Any other widget has nothing but the ring. One that already has the focus keeps it
// untouched.
static void wlx_focus_request_land(WLX_Context *ctx) {
    WLX_Id id = ctx->interaction.focus_request_id;
    ctx->interaction.focus_request_id = 0;
    if (ctx->interaction.active_id != 0 && ctx->interaction.active_id != id) {
        wlx_interaction_release_focus_holder(ctx);
    }
    if (!ctx->interaction.focus_request_field || ctx->interaction.focus_request_ring
            || ctx->interaction.focus_id != 0) {
        ctx->interaction.focus_id = id;
    }
    ctx->interaction.focus_gained_id = id;
}

// Keyboard focus traversal. The ring is keyboard-modal: a pointer
// press drops it, and Escape drops it when no widget is active (a
// focused field's own Escape blur runs in its handler). Tab walks
// the previous frame's focusable candidates on the highest layer
// that has any, in declaration order (Shift reverses, both ends
// wrap), unless the active widget holds Tab for itself (editor), a
// composition was held last frame (the frame is the input method's;
// wlx_begin has rolled that owner into text_entry.composing_prev_id),
// the frame has a fresh press, a press is held and the next stop is a text
// field, or a widget's request moves the focus.
static void wlx_arbitrate_focus_ring(WLX_Context *ctx, const WLX_Candidate_List *prev, bool press_held) {
    if (ctx->input.mouse_clicked) {
        ctx->interaction.focus_id = 0;
    }
    if (wlx_is_key_pressed(ctx, WLX_KEY_ESCAPE) && ctx->interaction.active_id == 0) {
        ctx->interaction.focus_id = 0;
    }
    // The input method's Tab is no widget's either: a text field that
    // takes focus by this frame's press must not insert it.
    if (ctx->text_entry.composing_prev_id != 0 && wlx_is_key_actuated(ctx, WLX_KEY_TAB)) {
        ctx->interaction.tab_consumed = true;
    }
    // A request from an earlier frame moves the focus in the walk's place,
    // and a Tab in this frame goes with the walk. A request that only waits
    // leaves both alone.
    if (wlx_focus_request_due(ctx, prev, press_held)) {
        wlx_focus_request_land(ctx);
        if (wlx_is_key_actuated(ctx, WLX_KEY_TAB)) {
            ctx->interaction.tab_consumed = true;
        }
        return;
    }
    bool tab_walks = ctx->interaction.arbitrate
            && wlx_is_key_actuated(ctx, WLX_KEY_TAB)
            && !(ctx->interaction.active_id != 0 && ctx->interaction.active_consumes_tab);
    // A fresh press wins the frame: the press owner alone decides focus
    // (walked as well, the Tab's target would acquire and blur in its own
    // query, so whichever was queried last decided), and the ring stays
    // dropped. The Tab goes with the walk it would have made: a field the
    // press focuses must not insert it, while an editor the press landed
    // on with focus kept still holds it.
    if (tab_walks && ctx->input.mouse_clicked) {
        ctx->interaction.tab_consumed = true;
    }
    if (tab_walks
            && ctx->text_entry.composing_prev_id == 0
            && !ctx->input.mouse_clicked) {
        // Start from the keyboard-focused widget, else from a mouse-focused
        // field, so Tab continues from where the user is.
        WLX_Id start_id = ctx->interaction.focus_id != 0
            ? ctx->interaction.focus_id : ctx->interaction.active_id;
        WLX_Id next_id = wlx_focus_next_stop(prev, start_id, wlx_mod_down(ctx, WLX_MOD_SHIFT));
        // A press held on a widget (a drag, a button going down) owns
        // active_id until its release, that frame included. A field would take
        // it and cut the press off, so this Tab goes nowhere. Any other stop
        // takes the ring alone, and the press goes on beside it.
        bool press_owns = ctx->interaction.active_id != 0 && !ctx->interaction.active_is_focus;
        if (press_owns && wlx_candidate_is_field(prev, next_id)) next_id = 0;
        if (next_id != 0) {
            ctx->interaction.focus_id = next_id;
            ctx->interaction.focus_gained_id = next_id;
            ctx->interaction.tab_consumed = true;
            // A typing-focus holder that lost the ring releases now, so it
            // reports just_unfocused and the target can take active_id the
            // same frame.
            if (ctx->interaction.active_id != 0
                    && ctx->interaction.active_is_focus
                    && ctx->interaction.active_id != next_id) {
                wlx_interaction_release_focus_holder(ctx);
            }
        }
    }
}

// Frame-begin ownership arbitration from the previous frame's candidate
// list: the topmost candidate under the pointer (highest layer, then latest
// query) owns hover and the cursor shape, a fresh left or right press
// latches its owner at the press point until release, a press or a
// bare Escape drops the keyboard focus ring, and Tab walks the ring unless a
// widget's request for the focus is due. A frame with no previous candidates
// (first frame of a context) has nothing to arbitrate with and falls back to
// query-time capture.
static void wlx_frame_arbitrate(WLX_Context *ctx)
{
    ctx->cand_frame ^= 1;
    ctx->cands[ctx->cand_frame & 1].count = 0;
    WLX_Candidate_List *prev = &ctx->cands[(ctx->cand_frame ^ 1) & 1];
    ctx->interaction.arbitrate = prev->count > 0;

    WLX_Id owner = 0;
    int best_layer = -1;
    uint8_t owner_cursor = WLX_CURSOR_ARROW;
    uint8_t active_cursor = WLX_CURSOR_ARROW;
    for (size_t i = 0; i < prev->count; i++) {
        if (ctx->interaction.active_id != 0
                && prev->items[i].id == ctx->interaction.active_id) {
            active_cursor = prev->items[i].cursor;
        }
        if (!wlx_rect_contains(prev->items[i].rect,
                (float)ctx->input.mouse_x, (float)ctx->input.mouse_y)) continue;
        if (prev->items[i].layer >= best_layer) {
            best_layer = prev->items[i].layer;
            owner = prev->items[i].id;
            owner_cursor = prev->items[i].cursor;
        }
    }

    ctx->interaction.pointer_layer = (best_layer >= 0) ? best_layer : 0;
    ctx->interaction.pointer_owner = owner;

    // Cursor shape follows the pointer's topmost candidate; while a
    // press is latched the active widget's shape wins, so a text
    // selection drag keeps the I-beam after leaving the rect. Pushed to
    // the backend only on change.
    {
        uint8_t shape = owner_cursor;
        if (ctx->interaction.active_id != 0 && ctx->input.mouse_down) {
            shape = active_cursor;
        }
        if (shape != ctx->cursor_applied) {
            ctx->cursor_applied = shape;
            if (ctx->backend.set_cursor != NULL) {
                ctx->backend.set_cursor((WLX_Cursor_Shape)shape, ctx->backend.user);
            }
        }
    }

    // While a widget is active (pressed or focused), only it may be
    // hot - the pre-arbitration rule, preserved.
    WLX_Id hover_owner = owner;
    if (ctx->interaction.active_id != 0
            && hover_owner != ctx->interaction.active_id) {
        hover_owner = 0;
    }
    if (ctx->interaction.arbitrate) {
        ctx->interaction.hot_id = hover_owner;
    }

    ctx->interaction.focus_released_id = 0;
    ctx->interaction.press_claimed = false;
    // Read before the latch below lets go: true through the release frame.
    bool press_held = ctx->interaction.press_owner != 0;
    if (ctx->input.mouse_clicked) {
        ctx->interaction.press_owner = owner;
        // A fresh press owned by anyone but the focused widget releases
        // focus before any widget is queried, so the same press can
        // activate its real target regardless of declaration order.
        // Drag/click holders are never released here.
        if (ctx->interaction.arbitrate
                && ctx->interaction.active_id != 0
                && ctx->interaction.active_is_focus
                && owner != ctx->interaction.active_id) {
            wlx_interaction_release_focus_holder(ctx);
        }
    } else if (!ctx->input.mouse_down) {
        ctx->interaction.press_owner = 0;
    }

    // Right-press ownership mirrors the left latch through the same
    // topmost candidate walk. A right press never releases focus,
    // never touches the left press owner, and never moves hot_id.
    if (ctx->input.mouse_right_clicked) {
        ctx->interaction.right_press_owner = owner;
    } else if (!ctx->input.mouse_right_down) {
        ctx->interaction.right_press_owner = 0;
    }

    wlx_arbitrate_focus_ring(ctx, prev, press_held);
}

static inline WLX_Id wlx_interaction_make_id(WLX_Context *ctx, const char *file, int line) {
    WLX_Id id = wlx_widget_id(ctx, file, line);
    WLX_DBG(interaction_id, ctx, id, file, line);
    return id;
}

// A widget rect clipped to the current layer's container clips - scroll
// panel viewports, .clip layouts, and the overlay root's own rect on a popup
// layer: the zone the pointer must be inside for the widget to claim it, and
// the candidate rect recorded for arbitration. Widgets scrolled or clipped
// out of view thus cannot claim the pointer, and popup content is never
// gated by the base panels it floats over.
static inline WLX_Rect wlx_interaction_clip_rect(WLX_Context *ctx, WLX_Rect rect) {
    WLX_Rect clip;
    if (wlx_enclosing_clip(ctx, WLX_CLIP_CONTAINERS, &clip)) rect = wlx_rect_intersect(rect, clip);
    return rect;
}

static inline bool wlx_interaction_mouse_over(WLX_Context *ctx, WLX_Rect rect) {
    float mx = (float)ctx->input.mouse_x, my = (float)ctx->input.mouse_y;
    if (!wlx_rect_contains(rect, mx, my)) return false;
    return wlx_rect_contains(wlx_interaction_clip_rect(ctx, rect), mx, my);
}

// Record the focus ring geometry at the focused widget's query: the rect
// clipped to the layer's containers, and the container clip itself so the
// ring drawn at frame end stays inside it.
static inline void wlx_focus_rect_record(WLX_Context *ctx, WLX_Rect rect) {
    WLX_Rect clip = {0};
    bool clipped = wlx_enclosing_clip(ctx, WLX_CLIP_CONTAINERS, &clip);
    ctx->interaction.focus_rect = clipped ? wlx_rect_intersect(rect, clip) : rect;
    ctx->interaction.focus_clip = clip;
    ctx->interaction.focus_clip_active = clipped;
}

static inline void wlx_interaction_compute_hover(WLX_Context *ctx, WLX_Id id, bool mouse_over, WLX_Interaction *result) {
    // Arbitrated frames resolve hover once at frame begin (hot_id holds the
    // owner); the query-time capture below is the bootstrap fallback.
    if (!ctx->interaction.arbitrate) {
        if (mouse_over && (ctx->interaction.active_id == 0 || ctx->interaction.active_id == id)) {
            ctx->interaction.hot_id = id;
        }
    }

    result->hover = (ctx->interaction.hot_id == id);
}

static inline void wlx_interaction_handle_click(WLX_Context *ctx, WLX_Id id, bool mouse_over, WLX_Interaction *result) {
    bool acquire = ctx->interaction.arbitrate
        ? (ctx->interaction.press_owner == id && ctx->input.mouse_clicked
           && ctx->interaction.active_id == 0)
        : (mouse_over && ctx->interaction.active_id == 0 && ctx->input.mouse_clicked);
    if (acquire) {
        ctx->interaction.active_id = id;
    }

    result->active = (ctx->interaction.active_id == id);
    result->pressed = result->active && ctx->input.mouse_down;

    if (ctx->interaction.active_id == id && !ctx->input.mouse_down) {
        if (ctx->interaction.hot_id == id) {
            result->clicked = true;
        }
        ctx->interaction.active_id = 0;
        result->active = false;
    }
}

static inline void wlx_interaction_handle_focus(WLX_Context *ctx, WLX_Id id, bool mouse_over, WLX_Interaction *result, bool hold_enter) {
    bool was_focused = (ctx->interaction.active_id == id);
    result->focused = was_focused;

    // Focus was force-released at frame begin (press outside the recorded
    // rect): deliver the blur edge the widget would have seen from its own
    // click-elsewhere branch.
    if (ctx->interaction.focus_released_id == id) {
        result->just_unfocused = true;
        ctx->interaction.focus_released_id = 0;
    }

    // Keyboard traversal or the widget's own request landed here this frame:
    // acquire exactly as a click would, so the field takes typing. One-shot, so
    // an Escape blur later is not re-acquired next frame.
    if (ctx->interaction.focus_gained_id == id) {
        ctx->interaction.focus_gained_id = 0;
        ctx->interaction.active_id = id;
        result->focused = true;
        if (!was_focused) {
            result->just_focused = true;
        }
        was_focused = true;
    }

    if (ctx->input.mouse_clicked) {
        bool acquire = ctx->interaction.arbitrate
            ? (ctx->interaction.press_owner == id)
            : mouse_over;
        if (acquire) {
            ctx->interaction.active_id = id;
            // Latched already when the frame is arbitrated; without it the
            // selection that begins here would not count as a held press.
            ctx->interaction.press_owner = id;
            result->focused = true;
            if (!was_focused) {
                result->just_focused = true;
            }
        } else if (was_focused) {
            // Arbitrated outside-presses release at frame begin; this branch
            // is the bootstrap fallback.
            wlx_interaction_blur(ctx, result);
        }
    }

    // A widget that held a composition last frame does not blur on Enter
    // or Escape: the frame belongs to the input method, which confirms or
    // cancels with those keys (the text handler runs no keys on it either).
    bool composed = ctx->text_entry.composing_prev_id != 0 && ctx->text_entry.composing_prev_id == id;

    if (result->focused && !hold_enter && !composed && wlx_is_key_pressed(ctx, WLX_KEY_ENTER)) {
        wlx_interaction_blur(ctx, result);
        // The same Enter press must not also keyboard-activate a widget
        // processed later this frame.
        ctx->interaction.enter_consumed = true;
    }

    if (result->focused && !composed && wlx_is_key_pressed(ctx, WLX_KEY_ESCAPE)) {
        wlx_interaction_blur(ctx, result);
    }

    result->active = result->focused;
}

static inline void wlx_interaction_handle_drag(WLX_Context *ctx, WLX_Id id, bool mouse_over, WLX_Interaction *result) {
    // press_owner stays latched while the button is held, so only the widget
    // the press landed on may (re)acquire the drag.
    bool acquire = ctx->interaction.arbitrate
        ? (ctx->interaction.press_owner == id && ctx->interaction.active_id == 0
           && ctx->input.mouse_down)
        : (mouse_over && ctx->interaction.active_id == 0 && ctx->input.mouse_down);
    if (acquire) {
        ctx->interaction.active_id = id;
    }

    if (ctx->interaction.active_id == id) {
        // The drag holds while the button is down.
        if (ctx->input.mouse_down) {
            result->active = true;
            result->pressed = true;
        } else {
            ctx->interaction.active_id = 0;
            result->active = false;
        }
    }
}

static inline void wlx_interaction_handle_keyboard(WLX_Context *ctx, WLX_Id id, WLX_Interaction *result) {
    // One press of Space or Enter belongs to one widget: the one the focus
    // moved to in this frame (a field shows no ring and has not taken active_id
    // before its own query), else the one with the ring, else the hovered one.
    // The pointer often rests on the button that led to the focused one.
    WLX_Id reader = ctx->interaction.hot_id;
    if (ctx->interaction.focus_id != 0) reader = ctx->interaction.focus_id;
    if (ctx->interaction.focus_gained_id != 0) reader = ctx->interaction.focus_gained_id;
    if (reader != id) return;
    // Keyboard activation is only valid when no other widget owns active_id
    // (a focused input field owns the keyboard).
    if (ctx->interaction.active_id != 0 && ctx->interaction.active_id != id) return;
    bool enter_hit = wlx_is_key_pressed(ctx, WLX_KEY_ENTER) && !ctx->interaction.enter_consumed;
    if (wlx_is_key_pressed(ctx, WLX_KEY_SPACE) || enter_hit) {
        result->clicked = true;
    }
}

// Append one interactive query to this frame's candidate list (consumed by
// next frame's ownership arbitration). Grow-and-reuse storage; a failed
// grow drops the candidate and arbitration degrades gracefully.
static inline void wlx_candidates_push(WLX_Context *ctx, WLX_Id id,
                                       WLX_Rect rect, int layer,
                                       WLX_Cursor_Shape cursor, bool focusable,
                                       bool asks_focus, bool field) {
    WLX_Candidate_List *cur = &ctx->cands[ctx->cand_frame & 1];
    if (cur->count == cur->capacity) {
        size_t new_cap = cur->capacity == 0 ? WLX_GROW_INIT_CAP : cur->capacity * 2;
        WLX_HARD_ASSERT(new_cap <= SIZE_MAX / sizeof(WLX_Interaction_Candidate),
            "candidate list size overflow");
        WLX_Interaction_Candidate *ni = (WLX_Interaction_Candidate *)
            wlx_realloc(cur->items, new_cap * sizeof(*ni));
        if (ni == NULL) return;
        cur->items = ni;
        cur->capacity = new_cap;
    }
    cur->items[cur->count++] = (WLX_Interaction_Candidate){
        .id = id, .rect = rect, .layer = layer, .cursor = (uint8_t)cursor,
        .focusable = focusable, .asks_focus = asks_focus, .field = field };
}

// A widget that can hold the focus asks for it. The flag left on is one
// request, not one a frame: a widget that asked in the frame before has asked
// already. One that was disabled or not queried then left no candidate, so it
// asks anew. The latest request replaces one that is still waiting.
static void wlx_focus_request(WLX_Context *ctx, WLX_Id id, bool field) {
    const WLX_Candidate_List *prev = &ctx->cands[(ctx->cand_frame ^ 1) & 1];
    for (size_t i = 0; i < prev->count; i++) {
        if (prev->items[i].id == id && prev->items[i].asks_focus) return;
    }
    ctx->interaction.focus_request_id = id;
    ctx->interaction.focus_request_field = field;
    ctx->interaction.focus_request_ring = ctx->interaction.focus_id != 0;
    wlx_request_frame(ctx);
}

// The query flag behind a widget's .take_focus option.
static inline uint32_t wlx_take_focus_flag(bool take_focus) {
    return take_focus ? (uint32_t)WLX_INTERACT_TAKE_FOCUS : 0u;
}

// Internal variant of wlx_get_interaction() that adds an explicit `disabled`
// gate. When `disabled` is true, the global interaction state (hot_id and
// active_id) is left untouched, all action booleans (clicked, pressed,
// focused, active, just_focused, just_unfocused) are forced false, and
// result.disabled is set. Hover is still reported when the WLX_INTERACT_HOVER
// flag is set, but only as a local rect-containment check so a disabled
// widget cannot claim hot ownership from a sibling.
static inline WLX_Interaction wlx_get_interaction_for(WLX_Context *ctx, WLX_Rect rect, uint32_t flags, bool disabled, const char *file, int line) {
    WLX_Id id = wlx_interaction_make_id(ctx, file, line);
    WLX_Interaction result = { .id = id };

    // The hit zone: the rect clipped to the layer's container clips (scroll
    // panel viewports, .clip layouts, a popup's own rect). Containment
    // against it is the mouse-over test, and it is the candidate rect
    // recorded below.
    WLX_Rect crect = wlx_interaction_clip_rect(ctx, rect);
    bool mouse_over = wlx_rect_contains(crect, (float)ctx->input.mouse_x, (float)ctx->input.mouse_y);

    if (disabled) {
        if (flags & WLX_INTERACT_HOVER) {
            result.hover = mouse_over;
        }
        result.disabled = true;
        return result;
    }

    // Record the hit candidate for next frame's ownership arbitration: the
    // same clipped zone the mouse-over test used, so scrolled-away or
    // clipped-away widgets cannot own the pointer.
    {
        bool holds_focus = !(flags & WLX_INTERACT_TAB_SKIP)
            && ((flags & WLX_INTERACT_FOCUS)
                || ((flags & (WLX_INTERACT_CLICK | WLX_INTERACT_DRAG)) && (flags & WLX_INTERACT_KEYBOARD)));
        // A Tab stop must also be visible somewhere: a widget scrolled out of
        // its panel or cropped away by a .clip layout has an empty hit zone
        // and is skipped, or keystrokes would reach an invisible widget. A
        // request may come from out there: the application chose the widget
        // and brings it into view.
        bool focusable = holds_focus && crect.w > 0.0f && crect.h > 0.0f;
        bool asks_focus = holds_focus && (flags & WLX_INTERACT_TAKE_FOCUS) != 0;
        bool field = (flags & WLX_INTERACT_FOCUS) != 0;
#ifdef WLX_DEBUG
        if ((flags & WLX_INTERACT_TAKE_FOCUS) && !holds_focus) {
            wlx_dbg_warn_once(ctx, file, line,
                "wollix: WLX_INTERACT_TAKE_FOCUS is ignored here: a widget can hold the focus "
                "with FOCUS, or with CLICK or DRAG together with KEYBOARD, and without TAB_SKIP");
        }
#endif
        wlx_candidates_push(ctx, id, crect, ctx->current_layer,
            (flags & WLX_INTERACT_TEXT_CURSOR) ? WLX_CURSOR_IBEAM : WLX_CURSOR_ARROW,
            focusable, asks_focus, field);
        if (asks_focus) wlx_focus_request(ctx, id, field);
        // The keyboard-focused widget records its rect for the focus ring
        // and proves it is still declared (GC otherwise drops the focus).
        if (ctx->interaction.focus_id != 0 && ctx->interaction.focus_id == id) {
            ctx->interaction.focus_id_seen = true;
            wlx_focus_rect_record(ctx, rect);
        }
    }

    // The press owner announced itself: an enclosing popup comparing the
    // flag before and after its subtree learns whether this frame's press
    // landed inside it, with no rect math.
    if (ctx->interaction.press_owner != 0
            && id == ctx->interaction.press_owner) {
        ctx->interaction.press_claimed = true;
    }

    // Right press is a press-frame edge resolved for every enabled query,
    // independent of the flag set: the previous frame's topmost candidate
    // under the pointer owns it; bootstrap frames fall back to direct
    // containment. Fires on the press, not the release.
    if (ctx->input.mouse_right_clicked) {
        result.right_clicked = ctx->interaction.arbitrate
            ? (ctx->interaction.right_press_owner == id)
            : mouse_over;
    }

    if (flags & WLX_INTERACT_HOVER) {
        wlx_interaction_compute_hover(ctx, id, mouse_over, &result);
    }

    if (flags & WLX_INTERACT_CLICK) {
        wlx_interaction_handle_click(ctx, id, mouse_over, &result);
    }

    if (flags & WLX_INTERACT_FOCUS) {
        wlx_interaction_handle_focus(ctx, id, mouse_over, &result,
                                     (flags & WLX_INTERACT_FOCUS_HOLD_ENTER) != 0);
    }

    if (flags & WLX_INTERACT_DRAG) {
        wlx_interaction_handle_drag(ctx, id, mouse_over, &result);
    }

    if (flags & WLX_INTERACT_KEYBOARD) {
        wlx_interaction_handle_keyboard(ctx, id, &result);
    }

    // Track whether the currently active widget was seen this frame.
    // Done AFTER handlers so newly-activated widgets are also tracked.
    if (ctx->interaction.active_id != 0 && ctx->interaction.active_id == id) {
        ctx->interaction.active_id_seen = true;
        // Record the holder's class for the frame-begin focus release and
        // for the Tab traversal gate.
        ctx->interaction.active_is_focus = (flags & WLX_INTERACT_FOCUS) != 0;
        ctx->interaction.active_consumes_tab =
            (flags & (WLX_INTERACT_FOCUS | WLX_INTERACT_FOCUS_HOLD_TAB))
            == (WLX_INTERACT_FOCUS | WLX_INTERACT_FOCUS_HOLD_TAB);
    }

    return result;
}

WLXDEF WLX_Id wlx_focused_id(WLX_Context *ctx) {
    return ctx->interaction.focus_id;
}

WLXDEF WLX_Interaction wlx_get_interaction_impl(WLX_Context *ctx, WLX_Rect rect, uint32_t flags, const char *file, int line) {
    // ID = mix(hash(file, line) ^ id_stack_hash).
    // Use wlx_push_id()/wlx_pop_id() for loop disambiguation.
    return wlx_get_interaction_for(ctx, rect, flags, false, file, line);
}


// ============================================================================
// Content padding
//
// Resolving an option struct's content padding (per side over uniform, the
// widget default, the theme's opt-in) and clamping it into a rect; layouts
// and widgets both inset their content with it.
// ============================================================================

#define WLX_RESOLVE_CONTENT_PADDING(ctx, opt) \
    wlx_resolve_content_padding((ctx)->theme, \
        (opt).content_padding, (opt).content_padding_top, (opt).content_padding_right, \
        (opt).content_padding_bottom, (opt).content_padding_left)

// Same, for a widget whose unset uniform means its own default inset.
#define WLX_RESOLVE_CONTENT_PADDING_EX(ctx, opt, widget_default) \
    wlx_resolve_content_padding_ex((ctx)->theme, (widget_default), \
        (opt).content_padding, (opt).content_padding_top, (opt).content_padding_right, \
        (opt).content_padding_bottom, (opt).content_padding_left)

// Resolved left+right content padding of a widget opt, for adding around an
// intrinsic content width (the same field spread as WLX_RESOLVE_CONTENT_PADDING).
#define WLX_INTRINSIC_PAD_LR(ctx, opt) \
    wlx_intrinsic_pad_lr((ctx), (opt).content_padding, \
        (opt).content_padding_top, (opt).content_padding_right, \
        (opt).content_padding_bottom, (opt).content_padding_left)

typedef struct {
    float top, right, bottom, left;
} WLX_Resolved_Padding;

// Internal slot-padding resolver. Resolves uniform + per-side WLX_LAYOUT_SLOT
// padding fields; per-side `>= 0` wins over the uniform, otherwise the
// uniform is returned as-is (including negative sentinels). Public widget
// padding goes through wlx_resolve_content_padding instead.
static inline WLX_Resolved_Padding wlx_resolve_padding(
    float uniform, float pt, float pr, float pb, float pl) {
    return (WLX_Resolved_Padding){
        .top    = (pt >= 0.0f) ? pt : uniform,
        .right  = (pr >= 0.0f) ? pr : uniform,
        .bottom = (pb >= 0.0f) ? pb : uniform,
        .left   = (pl >= 0.0f) ? pl : uniform,
    };
}

// Resolve content padding. Per-side values >= 0 win; otherwise the side
// falls back to the uniform. An unset uniform resolves to `widget_default`
// (0 for leaf widgets, the widget's documented inset for compound ones)
// unless it is WLX_PADDING_USE_THEME, in which case the side resolves to
// the theme's `padding` knob (0 in the bundled presets).
static inline WLX_Resolved_Padding wlx_resolve_content_padding_ex(
    const WLX_Theme *theme, float widget_default,
    float uniform, float pt, float pr, float pb, float pl) {
    bool theme_opt_in = (uniform == WLX_PADDING_USE_THEME);
    float fallback = theme_opt_in ? theme->padding : widget_default;
    float u = (uniform >= 0.0f) ? uniform : fallback;
    return (WLX_Resolved_Padding){
        .top    = (pt >= 0.0f) ? pt : u,
        .right  = (pr >= 0.0f) ? pr : u,
        .bottom = (pb >= 0.0f) ? pb : u,
        .left   = (pl >= 0.0f) ? pl : u,
    };
}

// Leaf-widget form (label, button, ...): an unset uniform is 0.
static inline WLX_Resolved_Padding wlx_resolve_content_padding(
    const WLX_Theme *theme,
    float uniform, float pt, float pr, float pb, float pl) {
    return wlx_resolve_content_padding_ex(theme, 0.0f, uniform, pt, pr, pb, pl);
}

// Clamp resolved padding so that left+right <= max_w and top+bottom <= max_h.
// Scales the opposing pair proportionally rather than clipping one side, so
// the inset stays balanced. Never produces negative values. Mirrors the
// inputbox content_padding clamp.
static inline void wlx_clamp_resolved_padding(WLX_Resolved_Padding *rp, float max_w, float max_h) {
    if (rp->left < 0.0f) rp->left = 0.0f;
    if (rp->right < 0.0f) rp->right = 0.0f;
    if (rp->top < 0.0f) rp->top = 0.0f;
    if (rp->bottom < 0.0f) rp->bottom = 0.0f;

    if (max_w < 0.0f) max_w = 0.0f;
    if (max_h < 0.0f) max_h = 0.0f;

    float hsum = rp->left + rp->right;
    if (hsum > max_w && hsum > 0.0f) {
        float s = max_w / hsum;
        rp->left  *= s;
        rp->right *= s;
    }
    float vsum = rp->top + rp->bottom;
    if (vsum > max_h && vsum > 0.0f) {
        float s = max_h / vsum;
        rp->top    *= s;
        rp->bottom *= s;
    }
}

// Resolve content padding, clamp it to widget_rect, and return the inset
// content rect. Collapses the three-line "resolve, clamp, inset" pattern
// repeated by every content-padded leaf widget. Inputbox does not use this
// helper because its min-input-width calculation needs the resolved padding
// before the inset step.
static inline WLX_Rect wlx_resolve_content_rect_full(
    const WLX_Theme *theme, WLX_Rect widget_rect,
    float content_padding,
    float content_padding_top, float content_padding_right,
    float content_padding_bottom, float content_padding_left)
{
    WLX_Resolved_Padding rp = wlx_resolve_content_padding(theme,
        content_padding, content_padding_top, content_padding_right,
        content_padding_bottom, content_padding_left);
    wlx_clamp_resolved_padding(&rp, widget_rect.w, widget_rect.h);
    return wlx_rect_inset_sides(widget_rect, rp.top, rp.right, rp.bottom, rp.left);
}

// Convenience macro for widgets that embed WLX_CONTENT_PADDING_FIELDS.
#define WLX_RESOLVE_CONTENT_RECT(ctx, opt, widget_rect) \
    wlx_resolve_content_rect_full((ctx)->theme, (widget_rect), \
        (opt).content_padding, \
        (opt).content_padding_top, (opt).content_padding_right, \
        (opt).content_padding_bottom, (opt).content_padding_left)


// A layout gap is a non-negative spacing (Rule U, unset = 0): WLX_UNSET
// and any other negative value read as 0, silently.
static inline float wlx_layout_gap(float gap) {
    return wlx_is_negative_unset(gap) ? 0.0f : gap;
}

// ============================================================================
// Layout containers
//
// The layout constructors, the begin and end family for linear, auto, grid
// and overlay layouts with their content sizing, the close sequencer, the
// auto slots, grid cells and slot styles, and the parent queries.
// ============================================================================

// The layout constructors and the slot getter the begin / end functions build
// on. They are internal: an application opens layouts with the begin macros
// and takes a slot's rect with wlx_slot_rect.
static WLX_Layout wlx_create_layout(WLX_Context *ctx, WLX_Rect r, size_t count, WLX_Orient orient, float gap) {
    gap = wlx_layout_gap(gap);
    count = wlx_contract_count(ctx, count,
        "layout slot count is 0 or exceeds WLX_MAX_SLOT_COUNT (a negative int?)", NULL, 0);

    size_t offsets_base = wlx_scratch_reserve(ctx, count + 1);

    WLX_Layout l = {
        .kind = WLX_LAYOUT_LINEAR,
        .rect = r,
        .index = 0,
        .fetch_first = WLX_SLOT_SKIP,
        .count = count,
        .gap = gap,
        .cmd_range_idx = -1,
        .linear = {
            .orient = orient,
            .slot_size_offsets_base = offsets_base,
        },
    };

    wlx_compute_slot_offsets(ctx, &l, NULL);

    return l;
}

// Create a dynamic (auto-sizing) layout.  The slot sizes buffer holds only the
// initial sentinel offset[0] = 0.  Each child widget appends one boundary via
// wlx_layout_slot_rect() so no upfront count is required.
//
// slot_px  - fixed pixel size per slot along the layout axis. (Must be >= 0)
static WLX_Layout wlx_create_layout_auto(WLX_Context *ctx, WLX_Rect r, WLX_Orient orient, float slot_px) {
    slot_px = wlx_contract_nonneg_px(ctx, slot_px,
        "auto layout slot size is negative (0 means variable-size mode); using 1 px", NULL, 0);

    size_t base = ctx->arena.dyn_offsets.count;
    wlx_sub_arena_extend_to(&ctx->arena.dyn_offsets, base + 1);
    wlx_pool_dyn_offsets(ctx)[base] = 0.0f;

    WLX_Layout l = {
        .kind         = WLX_LAYOUT_LINEAR,
        .rect         = r,
        .index        = 0,
        .fetch_first  = WLX_SLOT_SKIP,
        .count        = 0,
        .cmd_range_idx = -1,
        .linear = {
            .orient       = orient,
            .dynamic      = true,
            .slot_size    = slot_px,
            .slot_size_offsets_base = base,
        },
    };

    return l;
}

static WLX_Layout wlx_create_grid(WLX_Context *ctx, WLX_Rect r,
    size_t rows, size_t cols, const WLX_Slot_Size *row_sizes, const WLX_Slot_Size *col_sizes, float gap)
{
    gap = wlx_layout_gap(gap);
    rows = wlx_contract_count(ctx, rows,
        "grid row count is 0 or exceeds WLX_MAX_SLOT_COUNT (a negative int?)", NULL, 0);
    cols = wlx_contract_count(ctx, cols,
        "grid column count is 0 or exceeds WLX_MAX_SLOT_COUNT (a negative int?)", NULL, 0);

    // Both reservations first: the second may move the arena, so each
    // offsets array is derived from its index only after it.
    size_t row_base = wlx_scratch_reserve(ctx, rows + 1);
    size_t col_base = wlx_scratch_reserve(ctx, cols + 1);
    wlx_compute_offsets_ctx(ctx, wlx_pool_slot_size_offsets(ctx) + row_base,
        rows, r.h, r.h, row_sizes, gap);
    wlx_compute_offsets_ctx(ctx, wlx_pool_slot_size_offsets(ctx) + col_base,
        cols, r.w, r.w, col_sizes, gap);

    return (WLX_Layout){
        .kind        = WLX_LAYOUT_GRID,
        .rect        = r,
        .count       = rows * cols,
        .index       = 0,
        .fetch_first = WLX_SLOT_SKIP,
        .gap         = gap,
        .cmd_range_idx = -1,
        .grid = {
            .rows             = rows,
            .cols             = cols,
            .rows_equal       = (row_sizes == NULL),
            .row_offsets_base = row_base,
            .col_offsets_base = col_base,
        },
    };
}

static WLX_Layout wlx_create_grid_auto(WLX_Context *ctx, WLX_Rect r,
    size_t cols, float row_px, const WLX_Slot_Size *col_sizes, float gap)
{
    gap = wlx_layout_gap(gap);
    cols = wlx_contract_count(ctx, cols,
        "grid column count is 0 or exceeds WLX_MAX_SLOT_COUNT (a negative int?)", NULL, 0);
    row_px = wlx_contract_positive_px(ctx, row_px,
        "auto grid row size must be positive; using 1 px", NULL, 0);

    // Column offsets: fixed, computed immediately
    size_t col_base = wlx_scratch_reserve(ctx, cols + 1);
    wlx_compute_offsets_ctx(ctx, wlx_pool_slot_size_offsets(ctx) + col_base,
        cols, r.w, r.w, col_sizes, gap);

    // Row offsets: dynamic, starts with sentinel only (on dyn_offsets arena)
    size_t row_base = ctx->arena.dyn_offsets.count;
    wlx_sub_arena_extend_to(&ctx->arena.dyn_offsets, row_base + 1);
    wlx_pool_dyn_offsets(ctx)[row_base] = 0.0f;

    return (WLX_Layout){
        .kind  = WLX_LAYOUT_GRID,
        .rect  = r,
        .count = 0,
        .index = 0,
        .fetch_first = WLX_SLOT_SKIP,
        .gap   = gap,
        .cmd_range_idx = -1,
        .grid  = {
            .rows             = 0,
            .cols             = cols,
            .dynamic          = true,
            .row_size         = row_px,
            .row_offsets_base = row_base,
            .col_offsets_base = col_base,
        },
    };
}

// Internal common options extracted from any layout opt type.
// Use WLX_LAYOUT_COMMON_OPT(opt) to build from WLX_Layout_Opt,
// WLX_Grid_Opt, or WLX_Grid_Auto_Opt.
typedef struct {
    int pos;
    size_t span;
    float padding;
    float padding_top;
    float padding_right;
    float padding_bottom;
    float padding_left;
    WLX_CONTAINER_DECOR_FIELDS;
    WLX_SLOT_DECOR_FIELDS;
    const char *id;
} WLX_Layout_Common_Opt;

#define WLX_LAYOUT_COMMON_OPT(opt) \
    (WLX_Layout_Common_Opt){ \
        .pos = (opt).pos, .span = (opt).span, \
        .padding = (opt).padding, .padding_top = (opt).padding_top, \
        .padding_right = (opt).padding_right, .padding_bottom = (opt).padding_bottom, \
        .padding_left = (opt).padding_left, \
        WLX_CONTAINER_DECOR_COPY(opt), \
        WLX_SLOT_DECOR_COPY(opt), \
        .id = (opt).id, \
    }

// Internal per-layout-begin frame: captures common prologue results shared by
// all five layout-begin entry points.
typedef struct {
    WLX_Rect rect;                 // inset content rect (post-padding)
    WLX_Resolved_Padding padding;  // resolved padding values
    int cmd_range_idx;             // command range index for this layout
    float viewport_horz;           // horizontal viewport dimension for FILL resolution
    float viewport_vert;           // vertical viewport dimension for FILL resolution
    bool pushed_scope;          // true when co.id was non-NULL and a scope id was pushed
} WLX_Layout_Call;

// Common prologue for all layout-begin entry points: selects the slot rect or
// root rect, closes any open sibling range, opens a new command range, draws
// the container decoration, resolves padding, insets the rect, and captures
// the active viewport dimensions for WLX_SIZE_FILL resolution.
static inline WLX_Layout_Call wlx_layout_open(
    WLX_Context *ctx, WLX_Layout_Common_Opt co,
    const char *file, int line)
{
    bool pushed = wlx_scope_push(ctx, co.id);
    WLX_Rect r;
    if (ctx->arena.layouts.count <= 0) {
        r = ctx->rect;
    } else {
        ctx->site_file = file;
        ctx->site_line = line;
        r = wlx_layout_slot_rect(ctx,
            wlx_layout_top(ctx), co.pos, co.span);
        ctx->site_file = NULL;
        ctx->site_line = 0;
    }
    wlx_cmd_close_sibling_range(ctx);
    int cmd_range_idx = wlx_cmd_open_range(ctx);

    // Interaction-aware container: when co.interact is set, resolve the
    // interaction on the container rect (the scope id is already pushed, so the
    // id folds in the container scope, matching wlx_get_state's identity rule)
    // before the chrome is recorded, then select hover-variant chrome colors
    // with replace semantics - a non-zero hover twin replaces its base color
    // while hovered, a {0} twin keeps the base. The raw result is handed back
    // through co.interact_out. interact == 0 is the non-interactive default and
    // skips the query entirely, keeping the chrome path byte-identical.
    WLX_Color back = co.back_color;
    WLX_Color bcol = co.border_color;
    WLX_Color bc_t = co.border_color_top,    bc_r = co.border_color_right;
    WLX_Color bc_b = co.border_color_bottom, bc_l = co.border_color_left;
    if (co.interact != 0) {
#ifdef WLX_DEBUG
        if (co.interact & (WLX_INTERACT_FOCUS | WLX_INTERACT_DRAG)) {
            wlx_dbg_warn_once(ctx, file, line,
                "wollix: WLX_INTERACT_FOCUS / WLX_INTERACT_DRAG are not supported on "
                "containers; use HOVER / CLICK / KEYBOARD");
        }
#endif
        WLX_Interaction it = wlx_get_interaction_for(ctx, r, co.interact, false, file, line);
        if (it.hover) {
            if (!wlx_color_is_zero(co.hover_back_color))          back = co.hover_back_color;
            if (!wlx_color_is_zero(co.hover_border_color))        bcol = co.hover_border_color;
            if (!wlx_color_is_zero(co.hover_border_color_top))    bc_t = co.hover_border_color_top;
            if (!wlx_color_is_zero(co.hover_border_color_right))  bc_r = co.hover_border_color_right;
            if (!wlx_color_is_zero(co.hover_border_color_bottom)) bc_b = co.hover_border_color_bottom;
            if (!wlx_color_is_zero(co.hover_border_color_left))   bc_l = co.hover_border_color_left;
        }
        if (co.interact_out != NULL) *co.interact_out = it;
    }

    // The container's box: per-side borders resolved against the uniform
    // one (containers do not tint borders, so the sides go straight through
    // the resolver), with the theme's border for a fill that asks for one
    // without a colour.
    WLX_Border_Sides sides = wlx_resolve_border_sides(bcol, co.border_width,
        bc_t, bc_r, bc_b, bc_l,
        co.border_width_top, co.border_width_right, co.border_width_bottom, co.border_width_left);
    bool has_border = sides.top.width > 0 || sides.right.width > 0
                   || sides.bottom.width > 0 || sides.left.width > 0;
    WLX_Color border = wlx_container_border_color(ctx, back, bcol, has_border);
    if (!wlx_color_eq(border, bcol)) {
        sides = wlx_resolve_border_sides(border, co.border_width,
            bc_t, bc_r, bc_b, bc_l,
            co.border_width_top, co.border_width_right, co.border_width_bottom, co.border_width_left);
    }
    wlx_draw_box(ctx, r, (WLX_Box_Style){
        .fill             = back,
        .border           = border,
        .border_width     = co.border_width,
        .roundness        = co.roundness,
        .corner_radius    = co.corner_radius,
        .rounded_segments = co.rounded_segments,
        .rounded_corners  = co.rounded_corners,
        .sides            = sides,
        .per_side         = true,
        WLX_BOX_STYLE_EFFECTS(co),
        .gradient_top     = co.gradient_top,
        .gradient_bottom  = co.gradient_bottom,
    });
    WLX_Resolved_Padding p = wlx_resolve_padding(
        co.padding, co.padding_top, co.padding_right, co.padding_bottom, co.padding_left);
    r = wlx_rect_inset_sides(r, p.top, p.right, p.bottom, p.left);
    WLX_Rect vp = wlx_layer_viewport(ctx);
    float viewport_horz = vp.w, viewport_vert = vp.h;
    return (WLX_Layout_Call){
        .rect            = r,
        .padding         = p,
        .cmd_range_idx   = cmd_range_idx,
        .viewport_horz   = viewport_horz,
        .viewport_vert   = viewport_vert,
        .pushed_scope = pushed,
    };
}

// Applies common layout fields (padding, slot decoration, gap, command-range
// index) from co and the call to the already-created layout l.
// Viewport assignment is left to each entry point since it depends on orient.
static inline void wlx_layout_apply_common(
    WLX_Layout *l, WLX_Layout_Common_Opt co, WLX_Layout_Call call)
{
    l->padding_top       = call.padding.top;
    l->padding_bottom    = call.padding.bottom;
    l->gap               = wlx_layout_gap(co.gap);
    l->slot_back_color   = co.slot_back_color;
    l->slot_border_color = co.slot_border_color;
    l->slot_border_width = co.slot_border_width;
    l->cmd_range_idx     = call.cmd_range_idx;
}

// Returns true if any slot in sizes[0..count-1] has WLX_SIZE_CONTENT.
// Null-safe: returns false when sizes is NULL.
static inline bool wlx_has_content_sizes(const WLX_Slot_Size *sizes, size_t count) {
    if (sizes == NULL) return false;
    for (size_t i = 0; i < count; i++) {
        if (sizes[i].kind == WLX_SIZE_CONTENT) return true;
    }
    return false;
}

// Salt of the state that holds a grid's CONTENT column widths. The grid's
// CONTENT row heights keep the call site's own state, so a grid with both
// has two blocks and neither axis reads the other's measurements.
#define WLX_CONTENT_STATE_SALT_GRID_COLS ((WLX_Id)0x636f6c7357494454ull)

// Prepares CONTENT sizing for a layout or grid begin:
//  - asserts count <= WLX_CONTENT_SLOTS_MAX
//  - fetches the persistent WLX_Content_Slot_State: the call site's own
//    (state_salt 0, wlx_get_state_impl) or a second one for the same site
//    (a non-zero salt: a grid's columns)
//  - fills resolved[0..count-1] replacing CONTENT -> PX(measured)
//  - copies original sizes to the byte scratch arena and writes the copy's
//    byte offset to *out_sizes_off (an offset, never a pointer: the solver
//    the caller runs next may grow and move that arena)
// resolved must point to a caller-allocated buffer of at least WLX_CONTENT_SLOTS_MAX elements.
// Returns false (and zeroes out-params) when no CONTENT slot is found.
static inline bool wlx_prepare_content_sizes(
    WLX_Context *ctx,
    const WLX_Slot_Size *sizes, size_t count,
    const char *file, int line,
    WLX_Id state_salt,
    WLX_Content_Slot_State **out_state,
    WLX_Id *out_state_id,
    size_t *out_sizes_off,
    WLX_Slot_Size *resolved)
{
    *out_state     = NULL;
    *out_state_id  = 0;
    *out_sizes_off = 0;

    if (!wlx_has_content_sizes(sizes, count)) return false;

    // Tracking a layout past the limit would overflow the caller's resolved[]
    // buffer and the persistent measured[] array, so it is reported and not
    // tracked: its CONTENT slots size to their value (0) plus the min clamp
    // in wlx_compute_offsets.
    if (!WLX_CONTRACT_AT(ctx, count <= WLX_CONTENT_SLOTS_MAX, WLX_ERR_LIMIT,
            (state_salt == 0)
                ? "layout has more slots than WLX_CONTENT_SLOTS_MAX: CONTENT sizing is "
                  "off for it and its CONTENT slots fall back to their minimum size"
                : "grid has more columns than WLX_CONTENT_SLOTS_MAX: CONTENT sizing is "
                  "off for its columns, which fall back to their minimum size",
            file, line)) {
        return false;
    }

    WLX_State persistent = (state_salt == 0)
        ? wlx_get_state_impl(ctx, sizeof(WLX_Content_Slot_State), file, line)
        : wlx_get_state_salted(ctx, sizeof(WLX_Content_Slot_State), state_salt, file, line);
    WLX_Content_Slot_State *state = (WLX_Content_Slot_State *)persistent.data;
    *out_state = state;
    *out_state_id = persistent.id;
    for (size_t i = 0; i < count; i++) {
        resolved[i] = sizes[i];
        if (sizes[i].kind == WLX_SIZE_CONTENT) {
            // Last frame's main-axis measure (a height in VERT, a width in HORZ).
            float m = state->measured[i];
            if (m <= 0) m = (sizes[i].min > 0.0f) ? 0.0f : 1.0f;
            else        m = wlx_content_size_on_grid(m, wlx_content_scale_of(ctx));
            resolved[i].kind  = WLX_SIZE_PIXELS;
            resolved[i].value = m;
        }
    }

    size_t off = wlx_sub_arena_alloc_bytes(&ctx->arena.scratch,
        count * sizeof(WLX_Slot_Size), _Alignof(WLX_Slot_Size));
    memcpy(wlx_pool_scratch(ctx) + off, sizes, count * sizeof(WLX_Slot_Size));
    *out_sizes_off = off;

    return true;
}

// Reserves a zeroed buffer of `count` floats from the slot-size-offsets
// scratch arena and returns its starting index.
static inline size_t wlx_alloc_content_measure_buffer(WLX_Context *ctx, size_t count) {
    size_t off = wlx_scratch_reserve(ctx, count);
    wlx_zero_array(count, wlx_pool_slot_size_offsets(ctx) + off);
    return off;
}

// Writes this frame's content measurements back to persistent state: a
// linear layout's per-slot measures, a grid's CONTENT row heights, and a
// grid's CONTENT column widths (their own state).
// No-op for a layout that tracks no CONTENT slot, row or column.
//
// A grid lays out with these at its next begin and corrects nothing in the
// frame that measured them, so that frame can draw just what the last one
// drew (a widget clamped to its old cell); a track that changed asks for
// the frame that lays out with it. A linear layout needs no request: its
// replay deltas move the slots in the measuring frame itself.
static inline void wlx_write_content_measurements(WLX_Context *ctx, WLX_Layout *l) {
    bool grid_track_changed = false;
    // A grid's CONTENT columns have their own state, whether or not it has
    // a CONTENT row.
    if (l->kind == WLX_LAYOUT_GRID && l->grid_col_content_state != NULL) {
        const WLX_Slot_Size *col_sizes = wlx_grid_col_content_sizes(ctx, l);
        const float *ccw = wlx_grid_col_content_widths(ctx, l);
        for (size_t c = 0; c < l->grid.cols; c++) {
            if (col_sizes[c].kind == WLX_SIZE_CONTENT) {
                float *m = &l->grid_col_content_state->measured[c];
                if (*m != ccw[c]) grid_track_changed = true;
                *m = ccw[c];
            }
        }
    }

    const WLX_Slot_Size *sizes = wlx_layout_slot_sizes(ctx, l);
    if (l->content_state != NULL && sizes != NULL) {
        if (l->kind == WLX_LAYOUT_GRID && l->has_grid_row_content_heights) {
            const float *rch = wlx_grid_row_content_heights(ctx, l);
            for (size_t r = 0; r < l->grid.rows; r++) {
                if (sizes[r].kind == WLX_SIZE_CONTENT) {
                    float *m = &l->content_state->measured[r];
                    if (*m != rch[r]) grid_track_changed = true;
                    *m = rch[r];
                }
            }
        } else if (l->has_content_slot_measures) {
            const float *csm = wlx_layout_content_measures(ctx, l);
            for (size_t i = 0; i < l->count; i++) {
                if (sizes[i].kind == WLX_SIZE_CONTENT) {
                    l->content_state->measured[i] = csm[i];
                }
            }
        }
    }
    if (grid_track_changed) wlx_request_frame(ctx);
}

// What a grid begin resolved for its CONTENT columns; tracked is false
// when it has none (or more columns than can be tracked).
typedef struct {
    bool tracked;
    WLX_Content_Slot_State *state;
    WLX_Id state_id;
    size_t sizes_off;
} WLX_Grid_Col_Content;

// CONTENT column pre-resolution for a grid begin. Fills *cc and returns
// the column sizes to create the grid with: `resolved` (each CONTENT
// column at last frame's measured width) when a column is tracked, else
// col_sizes as given. resolved holds WLX_CONTENT_SLOTS_MAX elements.
static inline const WLX_Slot_Size *wlx_grid_col_content_prepare(
    WLX_Context *ctx, const WLX_Slot_Size *col_sizes, size_t cols,
    const char *file, int line, WLX_Grid_Col_Content *cc, WLX_Slot_Size *resolved)
{
    cc->tracked = wlx_prepare_content_sizes(ctx, col_sizes, cols, file, line,
        WLX_CONTENT_STATE_SALT_GRID_COLS,
        &cc->state, &cc->state_id, &cc->sizes_off, resolved);
    return cc->tracked ? resolved : col_sizes;
}

// Attach the column tracking to the grid record: the retained sizes, the
// persistent state and a zeroed per-column width buffer for this frame.
static inline void wlx_grid_col_content_attach(WLX_Context *ctx, WLX_Layout *l,
                                               const WLX_Grid_Col_Content *cc) {
    if (!cc->tracked) return;
    l->grid_col_content_widths_off = wlx_alloc_content_measure_buffer(ctx, l->grid.cols);
    l->has_grid_col_content_widths = true;
    l->grid_col_sizes_scratch_off  = cc->sizes_off;
    l->grid_col_content_state      = cc->state;
#ifdef WLX_DEBUG
    l->grid_col_content_state_id   = cc->state_id;
#endif
}

// Pushes a begin's finished record as the innermost open layout, with the
// scope its open pushed, and opens its debug shadow. Only a counted linear
// layout passes its slot sizes (the shadow's FLEX/FILL check); an auto
// layout and the grids pass none and inherit their parent's vert_bounded.
static inline void wlx_layout_push(WLX_Context *ctx, WLX_Layout *l, WLX_Layout_Call call,
    const WLX_Slot_Size *sizes, size_t count, WLX_Orient orient, const char *file, int line)
{
    l->pushed_scope = call.pushed_scope;
    wlx_pool_push(&ctx->arena.layouts, WLX_Layout, *l);
#ifdef WLX_DEBUG
    WLX_DBG(layout_begin, ctx, -1, sizes, count, (int)orient, file, line);
#else
    WLX_UNUSED(sizes);
    WLX_UNUSED(count);
    WLX_UNUSED(orient);
    WLX_UNUSED(file);
    WLX_UNUSED(line);
#endif
}

WLXDEF void wlx_layout_begin_impl(WLX_Context *ctx, size_t count, WLX_Orient orient, WLX_Layout_Opt opt,
                                   const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_layout_begin", "wlx_layout_opt_defaults", file, line);
    count = wlx_contract_count(ctx, count,
        "wlx_layout_begin: slot count is 0 or exceeds WLX_MAX_SLOT_COUNT (a negative int?)", file, line);
    WLX_Layout_Call call = wlx_layout_open(ctx, WLX_LAYOUT_COMMON_OPT(opt), file, line);

    WLX_Layout l = wlx_create_layout(ctx, call.rect, count, orient, opt.gap);
    l.file = file;
    l.line = line;
    wlx_layout_apply_common(&l, WLX_LAYOUT_COMMON_OPT(opt), call);
    l.viewport = (orient == WLX_HORZ) ? call.viewport_horz : call.viewport_vert;

    // --- CONTENT slot pre-resolution ---
    WLX_Content_Slot_State *cstate = NULL;
    WLX_Id cstate_id = 0;
    size_t sizes_off = 0;
    WLX_Slot_Size resolved[WLX_CONTENT_SLOTS_MAX];
    if (wlx_prepare_content_sizes(ctx, opt.sizes, count, file, line, 0,
            &cstate, &cstate_id, &sizes_off, resolved)) {
        wlx_compute_slot_offsets(ctx, &l, resolved);
        size_t slot_measures_off = wlx_alloc_content_measure_buffer(ctx, count);
        l.has_slot_sizes = true;
        l.slot_sizes_scratch_off = sizes_off;
        l.content_state = cstate;
#ifdef WLX_DEBUG
        l.content_state_id = cstate_id;
#endif
        l.content_slot_measures_off = slot_measures_off;
        l.has_content_slot_measures = true;
    } else if (opt.sizes != NULL) {
        wlx_compute_slot_offsets(ctx, &l, opt.sizes);
        // Retain a frame-local copy of the slot sizes so wlx_layout_end can read
        // each slot's kind even when no slot is CONTENT. This lets the fixed-slot
        // contribution override (which keeps PX/CONTENT slots from undercounting
        // an auto-height scroll panel's content height) apply to pure PX layouts.
        // The CONTENT-measurement machinery stays gated on content_state /
        // has_content_slot_measures, which remain unset on this path.
        WLX_Slot_Size *sizes_keep = (WLX_Slot_Size *)wlx_scratch_alloc_bytes(
            ctx, count * sizeof(WLX_Slot_Size), _Alignof(WLX_Slot_Size));
        memcpy(sizes_keep, opt.sizes, count * sizeof(WLX_Slot_Size));
        l.has_slot_sizes = true;
        l.slot_sizes_scratch_off = (size_t)((uint8_t *)sizes_keep - wlx_pool_scratch(ctx));
    }

    wlx_layout_push(ctx, &l, call, opt.sizes, count, orient, file, line);

    // Opt-in clip on the pushed layout (see wlx_layout_clip_begin).
    if (opt.clip) wlx_layout_clip_begin(ctx);

    // Diagnose slot over-allocation (debug builds only): when fixed/min slot
    // sizes resolve to a boundary past the layout extent, children overflow
    // onto their siblings. Checked after redistribution, and suppressed when an
    // active clip (this layout's own or an ancestor's) already contains it.
    WLX_DBG(slot_overflow, ctx,
        wlx_layout_top(ctx), file, line);
}

// Begin an absolutely positioned overlay subtree on the next layer. The
// chrome (fill/border) records before the body scissor so it is never
// cropped; the body is a linear layout rooted at the padded rect. The
// overlay consumes no parent slot and contributes nothing to any parent
// layout's content tracking.
WLXDEF void wlx_overlay_begin_impl(WLX_Context *ctx, size_t count, WLX_Rect rect,
    WLX_Overlay_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_overlay_begin", "wlx_overlay_opt_defaults", file, line);
    bool pushed = wlx_scope_push(ctx, opt.id);

#ifdef WLX_DEBUG
    if (ctx->current_layer + 1 >= WLX_OVERLAY_MAX_LAYERS) {
        wlx_dbg_warn_once(ctx, file, line,
            "wollix: overlay nesting exceeds WLX_OVERLAY_MAX_LAYERS; content "
            "draws on the top layer");
    }
#else
    WLX_UNUSED(file);
    WLX_UNUSED(line);
#endif
    ctx->current_layer++;   // wlx_cmd_open_range clamps at the cap

    wlx_cmd_close_sibling_range(ctx);
    int range_idx = wlx_cmd_open_range(ctx);

    // Chrome before the scissor, like every container.
    if (!wlx_color_is_zero(opt.back_color) || opt.border_width > 0.0f) {
        wlx_draw_box(ctx, rect, (WLX_Box_Style){
            .fill             = opt.back_color,
            .border           = opt.border_color,
            .border_width     = opt.border_width,
            .roundness        = opt.roundness,
            .rounded_segments = opt.rounded_segments,
        });
    }

    if (opt.clip) {
        // Deliberately NOT intersected with the active clip: escaping the
        // base layer's clipping is the point of an overlay. The matching end
        // in wlx_overlay_end records into this same range, so the layer's
        // scissors stay balanced within its replay pass.
        wlx_begin_scissor(ctx, rect);
    }

    WLX_Rect body = wlx_resolve_content_rect_full(ctx->theme, rect,
        opt.content_padding,
        opt.content_padding_top, opt.content_padding_right,
        opt.content_padding_bottom, opt.content_padding_left);

    count = wlx_contract_count(ctx, count,
        "wlx_overlay_begin: slot count is 0 or exceeds WLX_MAX_SLOT_COUNT (a negative int?)", file, line);
    WLX_Layout l = wlx_create_layout(ctx, body, count, opt.orient, opt.gap);
    l.file            = file;
    l.line            = line;
    l.cmd_range_idx   = range_idx;
    l.pushed_scope    = pushed;
    l.owner           = WLX_OWNER_OVERLAY;
    l.clip_active     = opt.clip;
    l.clip_rect       = rect;     // the full overlay rect, not the padded body
    l.viewport = (opt.orient == WLX_HORZ) ? body.w : body.h;
    if (opt.sizes != NULL) {
        wlx_compute_slot_offsets(ctx, &l, opt.sizes);
    }
    // Fresh clip context for this layer: the walkers start at the overlay
    // root (pushed next, so it is the first layout they see) and ignore
    // every base-layer panel, clip layout and scissor scope. The enclosing
    // context is saved on the root and restored by wlx_overlay_end.
    l.overlay_saved_base = ctx->clip_base;
    ctx->clip_base = (WLX_Clip_Base){
        .panels_from  = ctx->arena.scroll_panels.count,
        .layouts_from = ctx->arena.layouts.count,
        .scissor_from = ctx->scissor_stack_count,
    };
    wlx_pool_push(&ctx->arena.layouts, WLX_Layout, l);
}

// wlx_layout_begin_auto_impl - dynamic variant of wlx_layout_begin_impl.
// The layout's slot count starts at 0 and grows by one for each direct child
// widget or nested layout_begin call.  slot_px controls the fixed pixel size
// of every slot along the layout axis.
WLXDEF void wlx_layout_begin_auto_impl(WLX_Context *ctx, WLX_Orient orient, float slot_px, WLX_Layout_Opt opt,
                                       const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_layout_begin_auto", "wlx_layout_opt_defaults", file, line);
    WLX_Layout_Call call = wlx_layout_open(ctx, WLX_LAYOUT_COMMON_OPT(opt), file, line);

    slot_px = wlx_contract_nonneg_px(ctx, slot_px,
        "wlx_layout_begin_auto: slot size is negative (0 means variable-size mode); using 1 px",
        file, line);
    WLX_Layout l = wlx_create_layout_auto(ctx, call.rect, orient, slot_px);
    l.file = file;
    l.line = line;
    wlx_layout_apply_common(&l, WLX_LAYOUT_COMMON_OPT(opt), call);
    l.viewport = (orient == WLX_HORZ) ? call.viewport_horz : call.viewport_vert;

    wlx_layout_push(ctx, &l, call, NULL, 0, WLX_VERT, file, line);

    // Opt-in clip on the pushed layout, same path as the counted begin.
    if (opt.clip) wlx_layout_clip_begin(ctx);
}

// Record a grid's row kinds when one of its rows resolves from the grid's
// own height. The row total of such a grid follows the height it was
// given, so wlx_layout_close counts its content height from the rows'
// content instead. Under WLX_DEBUG, report rows whose sizes alone take
// more than the grid: they overflow it, or leave the other rows nothing.
static void wlx_grid_note_row_kinds(WLX_Context *ctx, WLX_Layout *l,
                                    const WLX_Slot_Size *row_sizes, size_t rows) {
    if (row_sizes == NULL) return;
    bool flexible = false;
    float share = 0.0f;
    size_t others = 0;
    for (size_t r = 0; r < rows; r++) {
        WLX_Size_Kind k = row_sizes[r].kind;
        if (k == WLX_SIZE_AUTO || k == WLX_SIZE_FLEX) flexible = true;
        if (k == WLX_SIZE_PERCENT) share += row_sizes[r].value / 100.0f;
        else if (k == WLX_SIZE_FILL) share += row_sizes[r].value;
        else others++;
    }
#ifdef WLX_DEBUG
    const float tol = 1.0f / 1024.0f;
    if (share > 1.0f + tol && others == 0) {
        wlx_dbg_warn_once(ctx, l->file, l->line,
            "grid rows: percentage and FILL rows take %.0f%% of the grid; "
            "the rows overflow it (a FILL row is the whole grid)",
            (double)(share * 100.0f));
    } else if (share >= 1.0f - tol && others > 0) {
        wlx_dbg_warn_once(ctx, l->file, l->line,
            "grid rows: percentage and FILL rows take %.0f%% of the grid beside %zu "
            "other row(s); the rows overflow it or leave the others nothing "
            "(a FILL row is the whole grid)",
            (double)(share * 100.0f), others);
    }
#else
    WLX_UNUSED(share);
#endif
    // A share row, or a flexible one.
    if (!flexible && others == rows) return;
    uint8_t *kinds = (uint8_t *)wlx_scratch_alloc_bytes(ctx, rows, 1);
    for (size_t r = 0; r < rows; r++) {
        WLX_Size_Kind k = row_sizes[r].kind;
        kinds[r] = (uint8_t)(k == WLX_SIZE_PIXELS ? WLX_GRID_ROW_PX
                           : (k == WLX_SIZE_PERCENT || k == WLX_SIZE_FILL) ? WLX_GRID_ROW_SHARE
                           : (k == WLX_SIZE_FLEX || k == WLX_SIZE_AUTO) ? WLX_GRID_ROW_FLEXIBLE
                           : 0);
    }
    l->grid_row_kinds_off = (size_t)(kinds - wlx_pool_scratch(ctx));
    l->has_grid_row_kinds = true;
    l->grid_has_flexible_row = flexible;
}

// Whether the open layout at stack index idx gets its height from its own
// content report: it, or a layout it takes its height from, sits where the
// height a frame gives it is the content that layout reported the frame
// before.
static bool wlx_layout_sized_by_own_report(WLX_Context *ctx, size_t idx) {
    const WLX_Layout *pool = wlx_pool_layouts(ctx);
    for (size_t i = idx; i > 0; i--) {
        const WLX_Layout *child = &pool[i];
        const WLX_Layout *parent = &pool[i - 1];
        // An overlay floats outside the slot tree; its root's size is its own.
        if (child->owner == WLX_OWNER_OVERLAY) return false;
        // An auto-height scroll panel's body is as tall as last frame's content.
        if (parent->owner == WLX_OWNER_SCROLL_PANEL) {
            size_t n = ctx->arena.scroll_panels.count;
            return n > 0 && wlx_pool_scroll_panels(ctx)[n - 1]->auto_height;
        }
        // A HORZ parent gives its children its own height.
        if (wlx_layout_is_horz(parent)) continue;
        // A VERT layout or a grid: the class of the slot this child took. A
        // CONTENT slot or row is last frame's content; a fixed one (pixels,
        // linear FILL, an auto slot, an auto grid row) is not; a share of
        // the parent (PERCENT, FLEX, AUTO, equal division, a grid share or
        // flexible row) follows the parent's height. A child over several
        // slots or rows sizes none of them: its height is theirs.
        switch (parent->fetch_class) {
            case WLX_SLOT_CLASS_CONTENT: return true;
            case WLX_SLOT_CLASS_FOLLOWS: continue;
            default:                     return false;
        }
    }
    // The root layout is the window's.
    return false;
}

WLXDEF void wlx_grid_begin_impl(WLX_Context *ctx, size_t rows, size_t cols, WLX_Grid_Opt opt,
                                const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_grid_begin", "wlx_grid_opt_defaults", file, line);
    rows = wlx_contract_count(ctx, rows,
        "wlx_grid_begin: row count is 0 or exceeds WLX_MAX_SLOT_COUNT (a negative int?)", file, line);
    cols = wlx_contract_count(ctx, cols,
        "wlx_grid_begin: column count is 0 or exceeds WLX_MAX_SLOT_COUNT (a negative int?)", file, line);
    WLX_Layout_Call call = wlx_layout_open(ctx, WLX_LAYOUT_COMMON_OPT(opt), file, line);

    // --- CONTENT row pre-resolution ---
    WLX_Content_Slot_State *cstate = NULL;
    WLX_Id cstate_id = 0;
    WLX_Slot_Size resolved[WLX_CONTENT_SLOTS_MAX];
    const WLX_Slot_Size *effective_row_sizes = opt.row_sizes;
    size_t sizes_copy_off = 0;
    if (wlx_prepare_content_sizes(ctx, opt.row_sizes, rows, file, line, 0,
            &cstate, &cstate_id, &sizes_copy_off, resolved)) {
        effective_row_sizes = resolved;
    }

    // --- CONTENT column pre-resolution ---
    WLX_Grid_Col_Content col_content;
    WLX_Slot_Size col_resolved[WLX_CONTENT_SLOTS_MAX];
    const WLX_Slot_Size *effective_col_sizes = wlx_grid_col_content_prepare(
        ctx, opt.col_sizes, cols, file, line, &col_content, col_resolved);

    WLX_Layout l = wlx_create_grid(ctx, call.rect, rows, cols,
                                         effective_row_sizes, effective_col_sizes, opt.gap);
    l.file = file;
    l.line = line;
    wlx_layout_apply_common(&l, WLX_LAYOUT_COMMON_OPT(opt), call);

    if (cstate != NULL) {
        l.has_slot_sizes = true;
        l.slot_sizes_scratch_off = sizes_copy_off;
        l.content_state = cstate;
#ifdef WLX_DEBUG
        l.content_state_id = cstate_id;
#endif
    }
    wlx_grid_col_content_attach(ctx, &l, &col_content);

    // Always allocate per-row content tracking. Used both for CONTENT-row
    // measurement write-back and for intrinsic-height contribution when
    // the grid's own rect is starved (frame-1 bootstrap inside CONTENT slot).
    // It holds the tallest one-row cell of each row; a cell that spans
    // rows is not in it.
    if (rows > 0) {
        l.grid_row_content_heights_off = wlx_alloc_content_measure_buffer(ctx, rows);
        l.has_grid_row_content_heights = true;
    }
    wlx_grid_note_row_kinds(ctx, &l, opt.row_sizes, rows);

    wlx_layout_push(ctx, &l, call, NULL, 0, WLX_VERT, file, line);
}

WLXDEF void wlx_grid_begin_auto_impl(WLX_Context *ctx, size_t cols, float row_px, WLX_Grid_Auto_Opt opt,
                                     const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_grid_begin_auto", "wlx_grid_auto_opt_defaults", file, line);
    cols = wlx_contract_count(ctx, cols,
        "wlx_grid_begin_auto: column count is 0 or exceeds WLX_MAX_SLOT_COUNT (a negative int?)", file, line);
    row_px = wlx_contract_positive_px(ctx, row_px,
        "wlx_grid_begin_auto: row size must be positive; using 1 px", file, line);
    WLX_Layout_Call call = wlx_layout_open(ctx, WLX_LAYOUT_COMMON_OPT(opt), file, line);

    // --- CONTENT column pre-resolution ---
    // The column count is fixed, so a CONTENT column works as in a fixed
    // grid: it takes the widest cell among the rows laid out this frame.
    WLX_Grid_Col_Content col_content;
    WLX_Slot_Size col_resolved[WLX_CONTENT_SLOTS_MAX];
    const WLX_Slot_Size *effective_col_sizes = wlx_grid_col_content_prepare(
        ctx, opt.col_sizes, cols, file, line, &col_content, col_resolved);

    WLX_Layout l = wlx_create_grid_auto(ctx, call.rect, cols, row_px, effective_col_sizes, opt.gap);
    l.file = file;
    l.line = line;
    wlx_layout_apply_common(&l, WLX_LAYOUT_COMMON_OPT(opt), call);
    wlx_grid_col_content_attach(ctx, &l, &col_content);
    wlx_layout_push(ctx, &l, call, NULL, 0, WLX_VERT, file, line);
}

WLXDEF void wlx_grid_begin_auto_tile_impl(WLX_Context *ctx, float tile_w, float tile_h, WLX_Grid_Auto_Opt opt,
                                          const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_grid_begin_auto_tile", "wlx_grid_auto_opt_defaults", file, line);
    tile_w = wlx_contract_positive_px(ctx, tile_w,
        "wlx_grid_begin_auto_tile: tile width must be positive; using 1 px", file, line);
    tile_h = wlx_contract_positive_px(ctx, tile_h,
        "wlx_grid_begin_auto_tile: tile height must be positive; using 1 px", file, line);

    WLX_Layout_Call call = wlx_layout_open(ctx, WLX_LAYOUT_COMMON_OPT(opt), file, line);

    size_t cols = (opt.gap > 0.0f)
        ? (size_t)((call.rect.w + opt.gap) / (tile_w + opt.gap))
        : (size_t)(call.rect.w / tile_w);
    if (cols < 1) cols = 1;

    // No CONTENT column tracking here: the column count is derived from the
    // width, so a column sized by its content would feed the count that
    // places that content. CONTENT in col_sizes resolves to its minimum.
    WLX_Layout l = wlx_create_grid_auto(ctx, call.rect, cols, tile_h, opt.col_sizes, opt.gap);
    l.file = file;
    l.line = line;
    wlx_layout_apply_common(&l, WLX_LAYOUT_COMMON_OPT(opt), call);
    wlx_layout_push(ctx, &l, call, NULL, 0, WLX_VERT, file, line);
}

// Scope-pop half of a layout call: pops the layout from the stack
// and pops the scope id if one was pushed at begin.
static inline void wlx_layout_pop(WLX_Context *ctx, WLX_Layout *l) {
    bool pop_scope = l->pushed_scope;
    ctx->arena.layouts.count -= 1;
    wlx_scope_pop(ctx, pop_scope);
}

// A grid's content height, which its parent sizes a CONTENT track or an
// auto-height scroll panel by. It overrides the per-widget accumulation
// (which sums every cell of a multi-column grid). Two measures:
// - the per-row sum: each row's tallest one-row cell, adjusted per row
//   kind below; it does not depend on the height the grid was given.
// - the row total, the rows as resolved. A share or flexible row
//   resolves from the grid's height, so where that height is the
//   grid's own last report the row total feeds it back: rows over the
//   grid grow it every frame, and a flexible row holds it at its
//   largest. Such a grid counts the per-row sum alone; every other grid
//   counts the larger of the two, so a starved first frame still
//   measures its content and an all-pixel grid keeps room for a cell
//   taller than its rows.
static void wlx_grid_content_height(WLX_Context *ctx, WLX_Layout *l) {
    const float *row_off = wlx_grid_row_offsets(ctx, l);
    float row_total = row_off[l->grid.rows];
    float intrinsic = 0.0f;
    bool own_report = false;
    if (l->has_grid_row_content_heights) {
        const float *rch = wlx_grid_row_content_heights(ctx, l);
        const uint8_t *kinds = l->has_grid_row_kinds
            ? wlx_pool_scratch(ctx) + l->grid_row_kinds_off : NULL;
        own_report = kinds != NULL
            && wlx_layout_sized_by_own_report(ctx, ctx->arena.layouts.count - 1);
        bool flexible = kinds != NULL && l->grid_has_flexible_row;
#ifdef WLX_DEBUG
        // A share row over its track, reported after the sum.
        size_t share_row = 0;
        float share_h = 0.0f, share_track = 0.0f;
        bool share_over = false;
#endif
        for (size_t r = 0; r < l->grid.rows; r++) {
            float h = rch[r];
            uint8_t kind = (kinds != NULL) ? kinds[r] : 0;
            if (kind == WLX_GRID_ROW_PX || kind == WLX_GRID_ROW_SHARE) {
                float track = row_off[r + 1] - row_off[r]
                    - ((r + 1 < l->grid.rows) ? l->gap : 0.0f);
                if (flexible) {
                    // Beside a flexible row, which takes whatever the
                    // grid is given:
                    // - a cell taller than its row would grow the grid by
                    //   its overflow on every frame, so the row counts
                    //   its track and the cell draws past it;
                    // - a pixel row with a shorter cell still draws its
                    //   whole track, so it counts the track; counting the
                    //   cell would leave the flexible row that much short;
                    // - a share row keeps its shorter cell: its track
                    //   follows the grid's height, and counting it would
                    //   feed that height back into itself.
#ifdef WLX_DEBUG
                    if (h > track && kind == WLX_GRID_ROW_PX) {
                        wlx_dbg_warn_once(ctx, l->file, l->line,
                            "grid row %zu: its content (%.0f px) is taller than the fixed "
                            "row (%.0f px) beside a flexible row; the grid does not grow "
                            "for it, and the content draws past the row",
                            r, (double)h, (double)track);
                    }
                    if (h > track && kind == WLX_GRID_ROW_SHARE && !share_over) {
                        share_row = r;
                        share_h = h;
                        share_track = track;
                        share_over = true;
                    }
#endif
                    if (h > track || kind == WLX_GRID_ROW_PX) h = track;
                } else if (own_report && kind == WLX_GRID_ROW_PX && h < track) {
                    // A pixel row draws its whole track, so the row
                    // total counts the track, not the shorter cell.
                    h = track;
                }
            }
            intrinsic += h;
        }
        if (l->gap > 0.0f && l->grid.rows > 1) {
            intrinsic += l->gap * (float)(l->grid.rows - 1);
        }
#ifdef WLX_DEBUG
        // A share track follows the grid's height, which on the grid's
        // first frames is still short of its content; only a grid that
        // holds its content has the track for good.
        if (share_over && row_total + 1.0f / 1024.0f >= intrinsic) {
            wlx_dbg_warn_once(ctx, l->file, l->line,
                "grid row %zu: its content (%.0f px) is taller than the fixed "
                "row (%.0f px) beside a flexible row; the grid does not grow "
                "for it, and the content draws past the row",
                share_row, (double)share_h, (double)share_track);
        }
#endif
    }
#ifdef WLX_DEBUG
    // Rows resolved past the grid's height draw past it. A grid that
    // does not yet hold its content (a CONTENT slot's starting frame)
    // has not taken its height, so it reports nothing.
    if (row_total > l->rect.h + 0.5f && l->rect.h + 1.0f / 1024.0f >= intrinsic) {
        wlx_dbg_warn_once(ctx, l->file, l->line,
            "grid rows resolve to %.0f px in a grid %.0f px tall; the last rows "
            "draw past the grid",
            (double)row_total, (double)l->rect.h);
    }
#endif
    l->accumulated_content_height = own_report ? intrinsic
        : (intrinsic > row_total) ? intrinsic : row_total;
}

// The CONTENT slot deltas for the replay: each child range of a
// CONTENT-tracked linear layout shifts by the move of its slot once this
// frame's measures resolve, the offset the next frame keeps. The recorder
// owns the scratch lifetime the dx/dy correction relies on (the sizes
// array itself is re-derived from its offset by wlx_layout_slot_sizes).
static void wlx_layout_shift_content_slots(WLX_Context *ctx, WLX_Layout *l) {
    const WLX_Slot_Size *own_sizes = wlx_layout_slot_sizes(ctx, l);
    if (l->cmd_range_idx >= 0 && l->content_state != NULL
        && own_sizes != NULL && l->kind == WLX_LAYOUT_LINEAR
        && l->has_content_slot_measures) {
        bool horz = wlx_layout_is_horz(l);
        const float *csm = wlx_layout_content_measures(ctx, l);
        WLX_Slot_Size resolved[WLX_CONTENT_SLOTS_MAX];
        WLX_HARD_ASSERT(l->count <= WLX_CONTENT_SLOTS_MAX,
            "CONTENT-tracked layout slot count exceeds WLX_CONTENT_SLOTS_MAX");
        for (size_t i = 0; i < l->count; i++) {
            resolved[i] = own_sizes[i];
            if (own_sizes[i].kind == WLX_SIZE_CONTENT) {
                // As the next frame's resolve will size it, so the shift
                // applied now is the one that frame keeps.
                resolved[i].kind = WLX_SIZE_PIXELS;
                resolved[i].value = (csm[i] > 0.0f)
                    ? wlx_content_size_on_grid(csm[i], wlx_content_scale_of(ctx)) : csm[i];
            }
        }
        float new_offsets[WLX_CONTENT_SLOTS_MAX + 1];
        float total = wlx_layout_main_extent(l);
        wlx_compute_offsets_ctx(ctx, new_offsets, l->count, total, l->viewport, resolved, l->gap);

        // Walk child ranges of this layout and assign per-slot deltas on the
        // layout's main axis. Child ranges appear in slot order by
        // construction.
        const float *offsets = wlx_layout_offsets(ctx, l);
        size_t slot = 0;
        for (size_t ri = 0; ri < ctx->arena.cmd_ranges.count && slot < l->count; ri++) {
            if (wlx_pool_cmd_ranges(ctx)[ri].parent_range_idx == l->cmd_range_idx) {
                float delta = new_offsets[slot] - offsets[slot];
                if (horz) wlx_pool_cmd_ranges(ctx)[ri].dx_offset = delta;
                else      wlx_pool_cmd_ranges(ctx)[ri].dy_offset = delta;
                slot++;
            }
        }
    }
}

// Reports this layout's height to its parent, through the one
// contribution path a widget and a scroll panel take:
// its height (content, gaps and padding) goes to the parent's CONTENT
// bucket for the first slot its own fetch served, to a grid parent's row
// unless the cell spans rows, and to the parent's content height, where
// a fixed or CONTENT slot of a VERT parent counts whole. A nested layout
// offers no width (elastic layouts cannot report a natural width), so a
// HORZ parent's bucket and a grid column take nothing.
// Overlay roots float outside the slot tree and contribute nothing.
// A layout whose own slot fetch reported an overrun (parent->slot_clamped,
// still set: nothing fetches from the parent while its child is open)
// occupies no slot and contributes nothing.
static void wlx_layout_report_to_parent(WLX_Context *ctx, const WLX_Layout *l) {
    if (l->owner != WLX_OWNER_OVERLAY && ctx->arena.layouts.count > 1
        && !wlx_layout_parent(ctx)->slot_clamped) {
        WLX_Layout *parent = wlx_layout_parent(ctx);
        wlx_contribute_to_parent_layout(ctx, parent, (WLX_Parent_Contribution){
            .h_contrib  = l->accumulated_content_height + l->padding_top + l->padding_bottom,
            .slot_index = parent->fetch_first,
            .grid_row   = parent->grid.last_placed_row,
            .grid_col   = WLX_SLOT_SKIP,
            .counts_content_slot = true,
        });
    }
}

// The end-of-container family. Each public end checks that the innermost
// container is the kind it closes; on a mismatch it reports
// WLX_ERR_UNBALANCED_END once and repairs the frame through these
// check-free closes, so every container is still closed by its own end.
static void wlx_layout_close(WLX_Context *ctx) {
    WLX_Layout *l = wlx_layout_top(ctx);

    // Single owner of clip scissor release: any layout (including a panel body)
    // that began a clip scissor at begin releases it here once its child range
    // has been closed.
    bool clip = l->clip_active;

    // Close any open child widget/layout ranges (may span multiple levels
    // when scroll panels sit between this layout and its children)
    while (l->cmd_range_idx >= 0
        && ctx->current_range_idx >= 0
        && ctx->current_range_idx != l->cmd_range_idx) {
        wlx_pool_cmd_ranges(ctx)[ctx->current_range_idx].end_idx = ctx->arena.commands.count;
        ctx->current_range_idx = wlx_pool_cmd_ranges(ctx)[ctx->current_range_idx].parent_range_idx;
    }

    // --- Write CONTENT slot measurements to persistent state ---
    WLX_DBG(layout_end, ctx);
    wlx_write_content_measurements(ctx, l);

    // Must run before parent contribution so parent CONTENT slots see the
    // corrected value.
    if (l->kind == WLX_LAYOUT_GRID && l->grid.rows > 0) wlx_grid_content_height(ctx, l);

    // A VERT linear layout's own gaps: one between each two placed children.
    // A child over several slots is one placement, and the gaps inside its
    // span are in its slot already. They are part of this layout's height,
    // so they go in before any report to the parent below.
    if (wlx_layout_is_vert(l) && l->gap > 0.0f && l->placed > 1) {
        l->accumulated_content_height += l->gap * (float)(l->placed - 1);
    }

    wlx_layout_report_to_parent(ctx, l);

    wlx_layout_shift_content_slots(ctx, l);

    // Close this layout's range
    if (l->cmd_range_idx >= 0) {
        assert(ctx->current_range_idx == l->cmd_range_idx);
        wlx_pool_cmd_ranges(ctx)[l->cmd_range_idx].end_idx = ctx->arena.commands.count;
        ctx->current_range_idx = wlx_pool_cmd_ranges(ctx)[l->cmd_range_idx].parent_range_idx;
    }

    // Release the clip scissor after the range is closed, so the SCISSOR_END
    // is recorded into the parent range (matching the original panel order).
    // Backends end clipping by disabling the scissor test outright (raylib's
    // EndScissorMode) rather than popping to the previously active region, so
    // after releasing this layout's clip we must re-arm the enclosing scissor
    // (an ancestor clip layout or a scroll panel). Without this, content drawn
    // after a clipped layout inside a scroll panel escapes the panel clip and
    // bleeds over neighbouring chrome (e.g. a top bar above the panel).
    if (clip) {
        wlx_end_scissor(ctx);
        l->clip_active = false;  // exclude self from the enclosing-scissor query
        wlx_rearm_enclosing_scissor(ctx);
    }

    wlx_layout_pop(ctx, l);
}

// Close the overlay: end the body scissor inside the overlay's own range,
// close the subtree like a normal layout (minus parent content
// contribution), restore the enclosing clip context, drop back to the
// previous layer. The enclosing clip needs no re-arm: the overlay's scissors
// replay in their own layer pass, so the base pass never loses its clip (a
// re-arm there emitted a stray BEGIN that only the pass-boundary drain
// closed).
static void wlx_overlay_close(WLX_Context *ctx)
{
    WLX_Layout *top = wlx_layout_top(ctx);
    assert(top->owner == WLX_OWNER_OVERLAY);
    // The body scissor ends inside the overlay's own range; clearing the
    // flag keeps wlx_layout_close from releasing it a second time.
    if (top->clip_active) {
        wlx_end_scissor(ctx);
        top->clip_active = false;
    }
    // Restore the enclosing clip context before the pop (wlx_layout_close
    // pops `top`, and an overlay root never takes its clip-release branch,
    // the only clip query in there, so nothing observes the root's rect
    // under the restored base).
    ctx->clip_base = top->overlay_saved_base;
    wlx_layout_close(ctx);
    if (ctx->current_layer > 0) ctx->current_layer--;
}

// True when the innermost container is `want`; otherwise one report.
static bool wlx_contract_closes(WLX_Context *ctx, WLX_Layout_Owner want, const char *msg) {
    const WLX_Layout *top = wlx_layout_top(ctx);
    return WLX_CONTRACT(ctx, top->owner == (uint8_t)want, WLX_ERR_UNBALANCED_END, msg);
}

static bool wlx_owner_open(const WLX_Context *ctx, WLX_Layout_Owner want) {
    for (size_t i = ctx->arena.layouts.count; i > 0; i--) {
        if (wlx_pool_layouts(ctx)[i - 1].owner == (uint8_t)want) return true;
    }
    return false;
}

static void wlx_scroll_panel_close(WLX_Context *ctx);

// Close the innermost container with its own end.
static void wlx_container_close(WLX_Context *ctx) {
    switch ((WLX_Layout_Owner)wlx_layout_top(ctx)->owner) {
    case WLX_OWNER_OVERLAY:      wlx_overlay_close(ctx); break;
    case WLX_OWNER_SCROLL_PANEL: wlx_scroll_panel_close(ctx); break;
    case WLX_OWNER_LAYOUT:
    default:                     wlx_layout_close(ctx); break;
    }
}

// Close containers until the innermost one is `want` (the caller checked
// that one is open).
static void wlx_close_until(WLX_Context *ctx, WLX_Layout_Owner want) {
    while (ctx->arena.layouts.count > 0
        && wlx_layout_top(ctx)->owner != (uint8_t)want) {
        wlx_container_close(ctx);
    }
}

WLXDEF void wlx_overlay_end(WLX_Context *ctx)
{
    // Hard guard: with an empty layout stack, count - 1 wraps to SIZE_MAX
    // (out-of-bounds read here, corrupting pool writes downstream once
    // wlx_layout_end underflows the count).
    WLX_HARD_ASSERT(ctx->arena.layouts.count > 0,
        "wlx_overlay_end without a matching begin");
    // A container opened inside the overlay and still open is closed first;
    // with no overlay open at all nothing is closed.
    bool open = wlx_owner_open(ctx, WLX_OWNER_OVERLAY);
    if (!wlx_contract_closes(ctx, WLX_OWNER_OVERLAY, open
            ? "wlx_overlay_end: a container opened inside the overlay is still open; it is closed first"
            : "wlx_overlay_end without an open overlay; nothing is closed")) {
        if (!open) return;
        wlx_close_until(ctx, WLX_OWNER_OVERLAY);
    }
    wlx_overlay_close(ctx);
}

WLXDEF void wlx_layout_end(WLX_Context *ctx) {
    if (!WLX_CONTRACT(ctx, ctx->arena.layouts.count > 0, WLX_ERR_UNBALANCED_END,
            "wlx_layout_end without a matching begin"))
        return;
    // A scroll panel or overlay that is innermost is closed with its own end:
    // exactly one container closes, as the caller asked for.
    if (!wlx_contract_closes(ctx, WLX_OWNER_LAYOUT,
            "wlx_layout_end on a scroll panel or overlay; it is closed with its own end")) {
        wlx_container_close(ctx);
        return;
    }
    wlx_layout_close(ctx);
}

WLXDEF WLX_Rect wlx_parent_rect(WLX_Context *ctx) {
    if (ctx->arena.layouts.count > 0) {
        return wlx_layout_top(ctx)->rect;
    }
    return ctx->rect;
}

WLXDEF WLX_Rect wlx_scroll_panel_viewport(WLX_Context *ctx) {
    const WLX_Scroll_Panel_State *sp = wlx_layer_scroll_panel(ctx);
    return sp != NULL ? sp->panel_rect : (WLX_Rect){0};
}

WLXDEF float wlx_scroll_panel_offset(WLX_Context *ctx) {
    const WLX_Scroll_Panel_State *sp = wlx_layer_scroll_panel(ctx);
    return sp != NULL ? sp->scroll_offset : 0.0f;
}

// Rect of the most recent widget placed this frame (any widget on the
// standard prologue: button, label, checkbox, dropdown face, ...). The
// natural anchor for wlx_tooltip_for right after the widget call:
//
//   wlx_button(&ctx, "Save");
//   wlx_tooltip_for(&ctx, wlx_last_rect(&ctx), "Write the file to disk");
//
// {0,0,0,0} before the first widget of a frame. A dropdown reports its
// face even while its list is open (the rows are internal). Inside an
// open menu body it reports the latest item; after the wlx_menu_end of a
// wlx_menu_button_begin block it reports the face again, while a
// point-anchored wlx_menu_begin leaves the last item in place.
WLXDEF WLX_Rect wlx_last_rect(WLX_Context *ctx)
{
    return ctx->last_widget_rect;
}

// Resolve a WLX_Slot_Size to pixels and set it as the next slot size in the
// innermost dynamic layout.  FLEX/AUTO are greedy (take all remaining space).
WLXDEF void wlx_layout_auto_slot(WLX_Context *ctx, WLX_Slot_Size size) {
    WLX_Layout *l = wlx_contract_layout(ctx, WLX_LAYOUT_LINEAR, true,
        "wlx_layout_auto_slot called with no layout open",
        "wlx_layout_auto_slot is only valid inside a wlx_layout_begin_auto block", NULL, 0);
    if (l == NULL) return;

    // Where the next slot starts: after the last slot and the gap in front
    // of the new one.
    float total = wlx_layout_main_extent(l);
    float used  = (l->count > 0) ? wlx_layout_offsets(ctx, l)[l->count] + l->gap : 0.0f;
    float px;

    switch (size.kind) {
        case WLX_SIZE_PIXELS:  px = size.value; break;
        case WLX_SIZE_PERCENT: px = (size.value * total) / 100.0f; break;
        case WLX_SIZE_FILL:    px = size.value * l->viewport; break;
        case WLX_SIZE_FLEX:    px = (total - used > 0.0f) ? (total - used) : 0.0f; break;
        case WLX_SIZE_AUTO:    px = (total - used > 0.0f) ? (total - used) : 0.0f; break;
        case WLX_SIZE_CONTENT: px = size.value; break;  // pre-resolved or 0
        default: px = 0.0f; break;
    }

    // Apply min/max constraints
    if (size.min > 0.0f && px < size.min) px = size.min;
    if (size.max > 0.0f && px > size.max) px = size.max;
    if (px < 1.0f) {
        WLX_DBG(auto_slot, ctx, px, size.kind, total, used);
        px = 1.0f;
    }

    l->linear.next_slot_size = px;
    l->linear.next_slot_kind = size.kind;
}

// Convenience wrapper: set the next slot to a fixed pixel size.
WLXDEF void wlx_layout_auto_slot_px(WLX_Context *ctx, float px) {
    wlx_layout_auto_slot(ctx, WLX_SLOT_PX(px));
}

WLXDEF void wlx_grid_auto_row_px(WLX_Context *ctx, float px) {
    // The kind first: a call in the wrong layout returns with one report,
    // whatever size it carried.
    WLX_Layout *l = wlx_contract_layout(ctx, WLX_LAYOUT_GRID, true,
        "wlx_grid_auto_row_px called with no layout open",
        "wlx_grid_auto_row_px is only valid inside a wlx_grid_begin_auto block", NULL, 0);
    if (l == NULL) return;
    px = wlx_contract_positive_px(ctx, px,
        "wlx_grid_auto_row_px: row size must be positive; using 1 px", NULL, 0);

    l->grid.next_row_size = px;
}

WLXDEF void wlx_grid_cell_impl(WLX_Context *ctx, int row, int col, WLX_Slot_Style_Opt opt,
                               const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_grid_cell", "wlx_slot_style_opt_defaults", file, line);
    WLX_Layout *l = wlx_contract_layout(ctx, WLX_LAYOUT_GRID, false,
        "wlx_grid_cell called with no layout open",
        "wlx_grid_cell is only valid inside a wlx_grid_begin block", file, line);
    if (l == NULL) return;

    // -1 means "use cursor position for that axis"
    size_t r = (row < 0) ? l->grid.cursor_row : (size_t)row;
    size_t c = (col < 0) ? l->grid.cursor_col : (size_t)col;

    size_t rs = (opt.row_span == 0) ? 1 : opt.row_span;
    size_t cs = (opt.col_span == 0) ? 1 : opt.col_span;
    // A span past WLX_MAX_SLOT_COUNT (a negative int converted) is reported
    // and takes one cell, before the sums below can wrap.
    if (!WLX_CONTRACT_AT(ctx, rs <= WLX_MAX_SLOT_COUNT && cs <= WLX_MAX_SLOT_COUNT,
            WLX_ERR_BAD_ARGUMENT,
            "wlx_grid_cell: a span exceeds WLX_MAX_SLOT_COUNT (a negative int?); using 1",
            file, line)) {
        if (rs > WLX_MAX_SLOT_COUNT) rs = 1;
        if (cs > WLX_MAX_SLOT_COUNT) cs = 1;
    }
    // An out-of-range placement is reported and ignored: the cursor stands.
    // On an auto grid it may name rows not grown yet, and the slot fetch
    // grows them; columns are fixed on every grid.
    size_t row_bound = l->grid.dynamic ? (size_t)WLX_MAX_SLOT_COUNT : l->grid.rows;
    if (!WLX_CONTRACT_AT(ctx, r + rs <= row_bound && c + cs <= l->grid.cols, WLX_ERR_GRID_BOUNDS,
            "wlx_grid_cell: the cell or span lies outside the grid; the placement is ignored",
            file, line))
        return;

    l->grid.cell_set      = true;
    l->grid.next_row      = r;
    l->grid.next_col      = c;
    l->grid.next_row_span = rs;
    l->grid.next_col_span = cs;

    // The cell's style is the next cell's one-shot style, as wlx_slot_style
    // sets it: it replaces any pending one, so a cell placed without a style
    // clears an earlier wlx_slot_style.
    l->pending_style = (WLX_Pending_Slot_Style){
        opt.back_color, opt.border_color, opt.border_width };
}

// A one-shot style for the next slot of the open layout: the next slot of a
// linear layout, the next cell of a grid. It replaces any style still
// pending, all three fields, zero included.
WLXDEF void wlx_slot_style_impl(WLX_Context *ctx, WLX_Slot_Style_Opt opt, const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_slot_style", "wlx_slot_style_opt_defaults", file, line);
    WLX_Layout *l = wlx_layout_top(ctx);
    if (!WLX_CONTRACT_AT(ctx, l != NULL, WLX_ERR_NO_LAYOUT,
            "wlx_slot_style called with no layout open", file, line))
        return;
    l->pending_style = (WLX_Pending_Slot_Style){
        opt.back_color, opt.border_color, opt.border_width };
}

// ============================================================================
// Widget prologue
//
// What every widget does first: its cell and rect in the slot, its intrinsic
// width, its report to the parent, and the widget call's open and close.
// ============================================================================

static inline WLX_Rect wlx_get_widget_cell_rect(WLX_Context *ctx, int pos, size_t span,
    float padding, float padding_top, float padding_right, float padding_bottom, float padding_left,
    const char *file, int line) {
    assert(ctx != NULL);
    WLX_Rect rect;
    // A widget with no layout open takes the root rect, as a root container
    // does, so the screen still shows it.
    if (!WLX_CONTRACT_AT(ctx, ctx->arena.layouts.count > 0, WLX_ERR_NO_LAYOUT,
            "widget placed with no layout open", file, line)) {
        rect = ctx->rect;
    } else {
        ctx->site_file = file;
        ctx->site_line = line;
        rect = wlx_layout_slot_rect(ctx, wlx_layout_top(ctx), pos, span);
        ctx->site_file = NULL;
        ctx->site_line = 0;
    }
    WLX_Resolved_Padding p = wlx_resolve_padding(padding, padding_top, padding_right, padding_bottom, padding_left);
    return wlx_rect_inset_sides(rect, p.top, p.right, p.bottom, p.left);
}

static inline WLX_Rect wlx_resolve_widget_rect(WLX_Rect cell_rect, float width, float height,
    float min_w, float min_h, float max_w, float max_h,
    WLX_Align align, bool overflow) {
    // Rule U: WLX_UNSET (negative) is the slot's size, 0 is a zero size.
    float w = !wlx_is_negative_unset(width)  ? width  : cell_rect.w;
    float h = !wlx_is_negative_unset(height) ? height : cell_rect.h;

    // Clamp to widget-level min/max constraints (0 = unconstrained)
    if (min_w > 0 && w < min_w) w = min_w;
    if (max_w > 0 && w > max_w) w = max_w;
    if (min_h > 0 && h < min_h) h = min_h;
    if (max_h > 0 && h > max_h) h = max_h;

    if (overflow) {
        return (WLX_Rect){
            .x = cell_rect.x,
            .y = cell_rect.y,
            .w = w,
            .h = h,
        };
    }

    WLX_Rect r = wlx_align_rect(cell_rect, w, h, align);
    // wlx_align_rect won't grow beyond parent - enforce min constraints
    if (min_w > 0 && r.w < w) r.w = w;
    if (min_h > 0 && r.h < h) r.h = h;
    return r;
}

// True when the slot this widget is about to occupy in the innermost layout
// will consume an intrinsic width: a CONTENT slot of a HORZ linear layout,
// or a one-column cell in a CONTENT column of a grid. Widgets gate their
// intrinsic measure on this, so steady-state measure traffic is unchanged
// wherever the feature is unused.
// pos: the widget's slot override (< 0 = next sequential slot).
// span: the widget's slot span (0 reads as 1); a grid cursor cell counts
// it in columns.
static inline bool wlx_parent_wants_intrinsic_width(WLX_Context *ctx, int pos, size_t span) {
    if (ctx->arena.layouts.count == 0) return false;
    const WLX_Layout *parent = wlx_layout_top(ctx);
    if (parent->kind == WLX_LAYOUT_GRID) {
        if (!parent->has_grid_col_content_widths) return false;
        // The cell the next fetch will place: the one wlx_grid_cell set,
        // else the cursor's. A cell that spans columns sizes none.
        size_t col   = parent->grid.cell_set ? parent->grid.next_col      : parent->grid.cursor_col;
        size_t cspan = parent->grid.cell_set ? parent->grid.next_col_span : span;
        return cspan <= 1 && wlx_grid_col_is_content(ctx, parent, col);
    }
    if (!wlx_layout_is_horz(parent)) return false;
    return wlx_layout_slot_is_content(ctx, parent, (pos >= 0) ? (size_t)pos : parent->index);
}

// A widget with no explicit width, in a slot that sizes to its content,
// measures its intrinsic width.
static inline bool wlx_widget_wants_intrinsic_width(WLX_Context *ctx, const WLX_Widget_Layout *wly) {
    return wlx_is_negative_unset(wly->width)
        && wlx_parent_wants_intrinsic_width(ctx, wly->pos, wly->span);
}

// Resolved left+right content padding, for adding around an intrinsic
// content width.
static inline float wlx_intrinsic_pad_lr(const WLX_Context *ctx,
    float pad, float pt, float pr, float pb, float pl)
{
    WLX_Resolved_Padding rp = wlx_resolve_content_padding(ctx->theme, pad, pt, pr, pb, pl);
    return rp.left + rp.right;
}

// Single-line (unwrapped) measured width of a widget's text span. Routes
// through wlx_measure_text_slice so intrinsic traffic hits the perf hook the
// draw path uses; callers gate on wlx_parent_wants_intrinsic_width and pass
// the length they already computed (one strlen per widget).
static inline float wlx_intrinsic_text_width_slice(WLX_Context *ctx,
    const char *text, size_t len, WLX_Text_Style ts)
{
    if (text == NULL || len == 0 || ts.font_size <= 0) return 0.0f;
    float w = 0.0f, h = 0.0f;
    wlx_measure_text_slice(ctx, text, len, ts, &w, &h);
    return w;
}

// C-string shim: one strlen, then the slice measure. For callers that do not
// already hold the length (a dropdown's per-option measures, the tooltip).
static inline float wlx_intrinsic_text_width(WLX_Context *ctx, const char *text,
    WLX_Text_Style ts)
{
    return text != NULL ? wlx_intrinsic_text_width_slice(ctx, text, strlen(text), ts) : 0.0f;
}

// Reference line height for a text style: the backend's height for a
// space, falling back to the font size when the backend reports none.
// out_space_w (optional) receives the space advance (tab stops).
static inline float wlx_text_line_height(WLX_Context *ctx, WLX_Text_Style style, float *out_space_w) {
    float w = 0.0f, h = 0.0f;
    wlx_measure_text_slice(ctx, " ", 1, style, &w, &h);
    if (out_space_w) *out_space_w = w;
    return (h > 0.0f) ? h : (float)style.font_size;
}

// A widget's report to its parent layout, for a widget whose slot fetch
// gave it `cell`: height always (the parent folds it into its content
// height, so widgets never need to know about scroll panels), width when
// explicit or intrinsic. A scroll panel reports through it too.
// A widget whose slot fetch reported an overrun occupies no slot and
// contributes nothing (the collapsed cell is not content).
static inline void wlx_widget_report(WLX_Context *ctx, WLX_Widget_Layout ly, WLX_Rect cell) {
    if (ctx->arena.layouts.count > 0
        && !wlx_layout_top(ctx)->slot_clamped) {
        WLX_Layout *parent_l = wlx_layout_top(ctx);
        // A CONTENT track holds the widget's own size plus its slot padding,
        // which sits outside that size, and at least its minimum. The slot
        // padding is the widget's, not the cell's: the cell is already inset
        // by it.
        WLX_Resolved_Padding sp = wlx_resolve_padding(ly.padding, ly.padding_top,
            ly.padding_right, ly.padding_bottom, ly.padding_left);
        float pad_x = (sp.left > 0.0f ? sp.left : 0.0f) + (sp.right > 0.0f ? sp.right : 0.0f);
        float pad_y = (sp.top > 0.0f ? sp.top : 0.0f) + (sp.bottom > 0.0f ? sp.bottom : 0.0f);

        // Height. A widget with no height of its own offers its cell, the
        // height the slot gave it last frame, which is inside the padding:
        // padding it would offer back the whole slot, and any earlier size
        // would then hold for ever. Its padded minimum is the floor instead.
        // Where the height sizes no CONTENT track (a fixed or flexible slot,
        // a fixed grid row) the slot, not the widget, sets the height, and
        // the plain value keeps the parent's content total what its slots
        // add up to: an auto-height scroll panel scrolls by that total.
        bool has_h = !wlx_is_negative_unset(ly.height);
        float h_contrib = has_h ? ly.height : (ly.min_h > cell.h) ? ly.min_h : cell.h;
        bool h_track = (parent_l->kind == WLX_LAYOUT_GRID)
            ? wlx_grid_row_is_content(ctx, parent_l, parent_l->grid.last_placed_row)
            : wlx_layout_is_vert(parent_l)
              && wlx_layout_slot_is_content(ctx, parent_l, parent_l->fetch_first);
        if (h_track) {
            float own = (has_h && ly.height > ly.min_h) ? ly.height : ly.min_h;
            h_contrib = (has_h || own + pad_y > cell.h) ? own + pad_y : cell.h;
            if (ly.given_only && !has_h) h_contrib = 0.0f;
        }

        // Width: explicit size wins, else the widget's intrinsic width; no
        // cell fallback - for a CONTENT slot the provisional cell width is
        // last frame's measurement, and feeding it back would be circular.
        // A widget with neither offers nothing, its padding included. The
        // width reaches only CONTENT tracks (a HORZ slot, a grid column).
        bool has_w = !wlx_is_negative_unset(ly.width);
        float w_contrib = 0.0f;
        if (has_w || ly.intrinsic_w > 0.0f) {
            float own = has_w ? ly.width : ly.intrinsic_w;
            if (ly.min_w > own) own = ly.min_w;
            w_contrib = own + pad_x;
        }
        // The fetch above recorded the first slot it served (fetch_first):
        // a spanning widget credits the first slot of its span.
        wlx_contribute_to_parent_layout(ctx, parent_l, (WLX_Parent_Contribution){
            .h_contrib  = h_contrib,
            .w_contrib  = w_contrib,
            .slot_index = parent_l->fetch_first,
            .grid_row   = parent_l->grid.last_placed_row,
            .grid_col   = parent_l->grid.last_placed_col,
        });
    }
}

static inline WLX_Widget_Rect wlx_widget_begin(WLX_Context *ctx, WLX_Widget_Layout ly,
                                               const char *file, int line)
{
    WLX_Rect cell = wlx_get_widget_cell_rect(ctx, ly.pos, ly.span, ly.padding,
        ly.padding_top, ly.padding_right, ly.padding_bottom, ly.padding_left, file, line);

    wlx_cmd_close_sibling_range(ctx);
    wlx_cmd_open_range(ctx);
    wlx_widget_report(ctx, ly, cell);

    // --- Widget rect resolution ---
    WLX_Rect rect = wlx_resolve_widget_rect(cell, ly.width, ly.height, ly.min_w, ly.min_h, ly.max_w, ly.max_h, ly.align, ly.overflow);
    return (WLX_Widget_Rect){ .slot_rect = cell, .rect = rect };
}

// Wraps the per-widget prologue/epilogue: push_id (if set), widget_begin, DBG.
// Two shapes use it:
//   - Leaf widgets (button, label, inputbox, ...): begin with opt.id, end
//     with the returned frame - the frame owns the widget's scope, and any
//     persistent state is fetched inside it.
//   - Compound widgets whose scope must span more than one inner frame or a
//     subtree (dropdown, menu button, menus, overlay, scroll panel): push
//     the scope themselves (wlx_scope_push(opt.id)), fetch state under it,
//     build inner frames / faces with id = NULL, and pop it last. The rule
//     is: whoever pushes the scope pops it; an inner frame under an
//     externally owned scope never pushes one.
// Store the returned frame and pass it to end: wlx_widget_close(ctx, frame).
typedef struct {
    WLX_Rect slot_rect;
    WLX_Rect rect;
    bool pushed_scope;
} WLX_Widget_Call;

static inline WLX_Widget_Call wlx_widget_open(
    WLX_Context *ctx, const char *id, WLX_Widget_Layout ly,
    const char *file, int line)
{
    bool pushed = wlx_scope_push(ctx, id);
    WLX_Widget_Rect wg = wlx_widget_begin(ctx, ly, file, line);
    WLX_DBG(widget_begin, ctx, wg.slot_rect, ly.height, ly.overflow, file, line);
    ctx->last_widget_rect = wg.rect;
    return (WLX_Widget_Call){ .slot_rect = wg.slot_rect, .rect = wg.rect, .pushed_scope = pushed };
}

static inline void wlx_widget_close(WLX_Context *ctx, WLX_Widget_Call call)
{
    wlx_scope_pop(ctx, call.pushed_scope);
}

// ============================================================================
// Frame lifecycle
//
// wlx_begin (input, arbitration, content scale, reset), frame demand and the
// frame digest, wlx_end's replay through the backend with the focus ring, the
// context setters, allocators and wlx_context_destroy.
// ============================================================================

WLXDEF void wlx_context_set_allocators(WLX_Context *ctx, const WLX_Arena_Pool_Config *cfg) {
    bool holds = false;
#define WLX_ARENA_HOLDS(name, group, item_size, alloc_group) holds = holds || ctx->arena.name.items != NULL;
    WLX_ARENA_POOL_FIELDS(WLX_ARENA_HOLDS)
#undef WLX_ARENA_HOLDS
    if (!WLX_CONTRACT(ctx, !holds, WLX_ERR_BAD_ARGUMENT,
            "wlx_context_set_allocators after the first frame: the arenas already hold memory; ignored"))
        return;
    wlx_arena_pool_init(&ctx->arena, cfg);
}

// Run the frame's input handler between the input perf marks. No handler
// means no input this frame, not a call through NULL.
static void wlx_frame_read_input(WLX_Context *ctx, WLX_Input_Handler input_handler) {
    WLX_PERF_HOOK(input_begin, ctx);
    if (WLX_CONTRACT(ctx, input_handler != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_begin: input handler must not be NULL; the frame runs with no input")) {
        input_handler(ctx);
    } else {
        memset(&ctx->input, 0, sizeof ctx->input);
    }
    WLX_PERF_HOOK(input_end, ctx);
}

// Fold the input the handler delivered, for the frame-demand comparison,
// and report whether it carries a per-frame event. Every field of
// WLX_Input_State sits on one of two sides:
//   - held state is folded: the pointer position, the three buttons' down
//     states, the keys held, the modifiers, which key is the command key, and
//     the composition string with its cursor and selection. A frame whose held
//     state differs from the previous frame's asks for the next one;
//   - a one-frame event only raises the flag: a press on any of the three
//     buttons, wheel motion on either axis, a key press or repeat, committed
//     text. The frame that carries it asks for the next frame through the
//     flag, and the frame after it does not read as changed because the
//     event is gone.
static uint64_t wlx_frame_input_digest(const WLX_Input_State *in, bool *out_event) {
    *out_event = in->mouse_clicked || in->mouse_right_clicked || in->mouse_middle_clicked
        || in->wheel_delta != 0.0f || in->wheel_delta_x != 0.0f
        || in->text_input[0] != '\0'
        || wlx_bools_any(in->keys_pressed, WLX_KEY_COUNT)
        || wlx_bools_any(in->keys_repeated, WLX_KEY_COUNT);
    uint64_t buttons = (in->mouse_down ? 1u : 0u) | (in->mouse_right_down ? 8u : 0u)
        | (in->mouse_middle_down ? 32u : 0u) | (in->command_is_super ? 64u : 0u);
    uint64_t h = WLX_FRAME_DIGEST_SEED;
    h = wlx_digest_i32(h, in->mouse_x);
    h = wlx_digest_i32(h, in->mouse_y);
    h = wlx_digest_u64(h, buttons);
    h = wlx_digest_bools(h, in->keys_down, WLX_KEY_COUNT);
    h = wlx_digest_u64(h, (uint64_t)in->modifiers);
    h = wlx_digest_cstr(h, in->preedit, sizeof in->preedit);
    h = wlx_digest_i32(h, (int)in->preedit_cursor);
    h = wlx_digest_i32(h, (int)in->preedit_sel_len);
    return h;
}

// The interaction one-shots, cleared before arbitration: this frame's
// widgets set them again.
static void wlx_frame_reset_interaction(WLX_Context *ctx) {
    ctx->interaction.hot_id = 0;
    ctx->interaction.active_id_seen = false;
    ctx->interaction.enter_consumed = false;
    ctx->interaction.focus_id_seen = false;
    ctx->interaction.focus_gained_id = 0;
    ctx->interaction.tab_consumed = false;
}

// The frame's single content-scale sample. A NaN fails both comparisons
// and is reported like any other unusable value; the frame then runs at
// 1.0. A change from the previous frame's scale bumps the generation that
// invalidates measured text.
static void wlx_frame_sample_content_scale(WLX_Context *ctx) {
    ctx->content_scale = 1.0f;
    if (ctx->backend.get_content_scale != NULL) {
        float scale = ctx->backend.get_content_scale(ctx->backend.user);
        if (WLX_CONTRACT(ctx,
                scale >= WLX_CONTENT_SCALE_MIN && scale <= WLX_CONTENT_SCALE_MAX,
                WLX_ERR_BACKEND_ANSWER,
                "wlx_begin: get_content_scale returned a value outside "
                "[WLX_CONTENT_SCALE_MIN, WLX_CONTENT_SCALE_MAX]; the frame runs at 1.0")) {
            ctx->content_scale = scale;
        }
    }
    // 1.0 before the first frame (what the accessor reports for a zeroed
    // context), so a first frame at 1.0 is not a change.
    float prev = (ctx->prev_content_scale > 0.0f) ? ctx->prev_content_scale : 1.0f;
    if (ctx->content_scale != prev) ctx->text_env_generation++;
    ctx->prev_content_scale = ctx->content_scale;
}

// The per-frame scalars, reset after arbitration.
static void wlx_frame_reset(WLX_Context *ctx, WLX_Rect r) {
    ctx->current_range_idx = -1;
    ctx->current_layer = 0;
    ctx->scissor_stack_count = 0;
    ctx->clip_base = (WLX_Clip_Base){0};
    ctx->menu_stack_count = 0;
    // A frame that left a split open (already reported) must not carry its
    // depth into this one.
    ctx->split_depth = 0;
    ctx->last_widget_rect = (WLX_Rect){0};
    ctx->rect = r;
    if (ctx->theme == NULL) ctx->theme = &wlx_theme_dark;
}

WLXDEF void wlx_begin(WLX_Context *ctx, WLX_Rect r, WLX_Input_Handler input_handler) {
    // Every build: on wasm32 address 0 is linear memory, so a NULL context
    // does not fault, it writes over the module's static data. Every call
    // in a frame follows this one, so one check here covers them.
    WLX_HARD_ASSERT(ctx != NULL, "wlx_begin requires a non-NULL context");
    // The frame starts from an empty pool, before anything here can
    // report: a layout, scope id or scroll panel the previous frame left
    // open (its wlx_end reported it) must not be named as this frame's
    // site. Lazy pool init: a zeroed context that set no allocators gets the
    // default macro-backed ones.
    if (ctx->arena.layouts.item_size == 0) {
        wlx_arena_pool_init(&ctx->arena, NULL);
    }
    wlx_arena_pool_reset(&ctx->arena);
    wlx_assert_backend_ready(ctx);
    WLX_PERF_HOOK(frame_begin, ctx);
    // Frame requests belong to the frame that made them: the previous
    // frame's are dropped here, before anything this frame can ask.
    WLX_FRAME_CHECK_HOOK(begin, ctx);
    ctx->frame_delay = (float)WLX_UNSET;
    wlx_frame_read_input(ctx, input_handler);
    ctx->prev_input_digest = ctx->input_digest;
    ctx->input_digest = wlx_frame_input_digest(&ctx->input, &ctx->input_event);
    // Before the frame index advances: an entry requested in the frame that
    // just ended is age 0, so WLX_STATE_MIN_AGE counts complete frames.
    wlx_state_frame_sweep(ctx);
    ctx->frame_index++;
    wlx_frame_reset_interaction(ctx);
    wlx_text_entry_frame_begin(ctx);
    // The frame's single backend time sample; adapters may measure time
    // since their own previous call because the core calls exactly once.
    ctx->frame_dt = ctx->backend.get_frame_time != NULL
        ? ctx->backend.get_frame_time(ctx->backend.user) : 0.0f;
    wlx_frame_sample_content_scale(ctx);
    wlx_frame_arbitrate(ctx);
    wlx_frame_reset(ctx, r);
    WLX_DBG(frame_begin, ctx);
    WLX_PERF_HOOK(begin_end, ctx);
}

WLXDEF float wlx_content_scale(const WLX_Context *ctx) {
    return wlx_content_scale_of(ctx);
}

WLXDEF float wlx_frame_delay(const WLX_Context *ctx) {
    return ctx->frame_delay;
}

WLXDEF void wlx_request_frame_after(WLX_Context *ctx, float seconds) {
    if (!(seconds > 0.0f)) seconds = 0.0f;   // non-positive and not-a-number mean now
    // A request can only bring a frame sooner, so one that never comes due
    // is no request. Past the line above only an infinite delay leaves
    // seconds - seconds not zero (it is not-a-number).
    if (seconds - seconds != 0.0f) return;
    if (ctx->frame_delay < 0.0f || seconds < ctx->frame_delay) ctx->frame_delay = seconds;
}

WLXDEF void wlx_request_frame(WLX_Context *ctx) {
    wlx_request_frame_after(ctx, 0.0f);
}

// Close the frame-demand comparison at wlx_end: the next frame is needed now
// when this one is the first, or differs from the previous one in its input
// or in what it drew. Otherwise the earliest request stands.
static void wlx_frame_demand_finish(WLX_Context *ctx) {
    bool output_changed = ctx->frame_digest != ctx->prev_frame_digest;
    bool input_active = ctx->input_digest != ctx->prev_input_digest || ctx->input_event;
    WLX_FRAME_CHECK_HOOK(finish, ctx, output_changed, input_active);
    if (!ctx->frame_seen || output_changed || input_active) {
        ctx->frame_delay = 0.0f;
    }
    ctx->prev_frame_digest = ctx->frame_digest;
    ctx->frame_seen = true;
}

static inline uint64_t wlx_digest_texture(uint64_t h, WLX_Texture t) {
#ifdef RAYLIB_H
    h = wlx_digest_u64(h, (uint64_t)t.id);
#else
    h = wlx_digest_u64(h, (uint64_t)t.handle);
#endif
    h = wlx_digest_i32(h, t.width);
    return wlx_digest_i32(h, t.height);
}

// A recorded command at its replay position: its range's offsets added to
// every coordinate it draws at (rects, centres, line ends, the text pen,
// the texture's destination). Sizes, radii, the texture's source rect and
// the shadow's own offsets are not positions and stay as recorded. The
// offsets are added unconditionally, so a coordinate comes out exactly as
// the old per-call additions produced it. The frame digest, the backend
// dispatch and the frame check all read the one translated copy. No
// default case, so a new command type cannot be added without one here.
static inline WLX_Cmd wlx_cmd_translated(const WLX_Cmd *c, float dx, float dy) {
    WLX_Cmd t = *c;
    switch (t.type) {
        case WLX_CMD_RECT:
            t.data.rect.rect = wlx_rect_offset(t.data.rect.rect, dx, dy);
            break;
        case WLX_CMD_RECT_LINES:
            t.data.rect_lines.rect = wlx_rect_offset(t.data.rect_lines.rect, dx, dy);
            break;
        case WLX_CMD_RECT_ROUNDED:
            t.data.rect_rounded.rect = wlx_rect_offset(t.data.rect_rounded.rect, dx, dy);
            break;
        case WLX_CMD_RECT_ROUNDED_LINES:
            t.data.rect_rounded_lines.rect = wlx_rect_offset(t.data.rect_rounded_lines.rect, dx, dy);
            break;
        case WLX_CMD_CIRCLE:
            t.data.circle.cx += dx;
            t.data.circle.cy += dy;
            break;
        case WLX_CMD_RING:
            t.data.ring.cx += dx;
            t.data.ring.cy += dy;
            break;
        case WLX_CMD_LINE:
            t.data.line.x1 += dx;
            t.data.line.y1 += dy;
            t.data.line.x2 += dx;
            t.data.line.y2 += dy;
            break;
        case WLX_CMD_TEXT:
            t.data.text.x += dx;
            t.data.text.y += dy;
            break;
        case WLX_CMD_TEXTURE:
            t.data.texture.dst = wlx_rect_offset(t.data.texture.dst, dx, dy);
            break;
        case WLX_CMD_SCISSOR_BEGIN:
            t.data.scissor_begin.rect = wlx_rect_offset(t.data.scissor_begin.rect, dx, dy);
            break;
        case WLX_CMD_SCISSOR_END:
            break;
        case WLX_CMD_SHADOW:
            t.data.shadow.rect = wlx_rect_offset(t.data.shadow.rect, dx, dy);
            break;
        case WLX_CMD_GLOW:
            t.data.glow.rect = wlx_rect_offset(t.data.glow.rect, dx, dy);
            break;
        case WLX_CMD_GRADIENT_V:
            t.data.gradient_v.rect = wlx_rect_offset(t.data.gradient_v.rect, dx, dy);
            break;
        case WLX_CMD_TYPE_COUNT:
            break;
    }
    return t;
}

// Fold one replayed command into the frame digest: its type and exactly the
// arguments wlx_replay_dispatch_cmd passes on for it, read from the same
// translated command (wlx_cmd_translated), so the two agree on every
// position. The command is folded on its own first, so the frame check can
// keep that value per command, and then into the frame's running digest. No
// default case, so a new command type cannot be added without one here.
static inline void wlx_frame_digest_cmd(WLX_Context *ctx, const WLX_Cmd *c) {
    uint64_t h = wlx_digest_u64(WLX_FRAME_DIGEST_SEED, (uint64_t)c->type);
    switch (c->type) {
        case WLX_CMD_RECT:
            h = wlx_digest_rect(h, c->data.rect.rect);
            h = wlx_digest_color(h, c->data.rect.color);
            break;

        case WLX_CMD_RECT_LINES:
            h = wlx_digest_rect(h, c->data.rect_lines.rect);
            h = wlx_digest_f32(h, c->data.rect_lines.thick);
            h = wlx_digest_color(h, c->data.rect_lines.color);
            break;

        case WLX_CMD_RECT_ROUNDED:
            h = wlx_digest_rect(h, c->data.rect_rounded.rect);
            h = wlx_digest_f32(h, c->data.rect_rounded.roundness);
            h = wlx_digest_i32(h, c->data.rect_rounded.segments);
            h = wlx_digest_color(h, c->data.rect_rounded.color);
            break;

        case WLX_CMD_RECT_ROUNDED_LINES:
            h = wlx_digest_rect(h, c->data.rect_rounded_lines.rect);
            h = wlx_digest_f32(h, c->data.rect_rounded_lines.roundness);
            h = wlx_digest_i32(h, c->data.rect_rounded_lines.segments);
            h = wlx_digest_f32(h, c->data.rect_rounded_lines.thick);
            h = wlx_digest_color(h, c->data.rect_rounded_lines.color);
            break;

        case WLX_CMD_CIRCLE:
            h = wlx_digest_f32(h, c->data.circle.cx);
            h = wlx_digest_f32(h, c->data.circle.cy);
            h = wlx_digest_f32(h, c->data.circle.radius);
            h = wlx_digest_i32(h, c->data.circle.segments);
            h = wlx_digest_color(h, c->data.circle.color);
            break;

        case WLX_CMD_RING:
            h = wlx_digest_f32(h, c->data.ring.cx);
            h = wlx_digest_f32(h, c->data.ring.cy);
            h = wlx_digest_f32(h, c->data.ring.inner_r);
            h = wlx_digest_f32(h, c->data.ring.outer_r);
            h = wlx_digest_i32(h, c->data.ring.segments);
            h = wlx_digest_color(h, c->data.ring.color);
            break;

        case WLX_CMD_LINE:
            h = wlx_digest_f32(h, c->data.line.x1);
            h = wlx_digest_f32(h, c->data.line.y1);
            h = wlx_digest_f32(h, c->data.line.x2);
            h = wlx_digest_f32(h, c->data.line.y2);
            h = wlx_digest_f32(h, c->data.line.thick);
            h = wlx_digest_color(h, c->data.line.color);
            break;

        case WLX_CMD_TEXT:
            h = wlx_digest_bytes(h, (const char *)&wlx_pool_scratch(ctx)[c->data.text.text_off],
                c->data.text.text_len);
            h = wlx_digest_f32(h, c->data.text.x);
            h = wlx_digest_f32(h, c->data.text.y);
            h = wlx_digest_u64(h, (uint64_t)c->data.text.style.font);
            h = wlx_digest_i32(h, c->data.text.style.font_size);
            h = wlx_digest_color(h, c->data.text.style.color);
            h = wlx_digest_i32(h, c->data.text.style.spacing);
            break;

        case WLX_CMD_TEXTURE:
            h = wlx_digest_texture(h, c->data.texture.texture);
            h = wlx_digest_rect(h, c->data.texture.src);
            h = wlx_digest_rect(h, c->data.texture.dst);
            h = wlx_digest_color(h, c->data.texture.tint);
            break;

        case WLX_CMD_SCISSOR_BEGIN:
            h = wlx_digest_rect(h, c->data.scissor_begin.rect);
            break;

        case WLX_CMD_SCISSOR_END:
            break;

        case WLX_CMD_SHADOW:
            h = wlx_digest_rect(h, c->data.shadow.rect);
            h = wlx_digest_color(h, c->data.shadow.color);
            h = wlx_digest_f32(h, c->data.shadow.offset_x);
            h = wlx_digest_f32(h, c->data.shadow.offset_y);
            h = wlx_digest_f32(h, c->data.shadow.blur);
            h = wlx_digest_i32(h, c->data.shadow.layers);
            h = wlx_digest_f32(h, c->data.shadow.roundness);
            h = wlx_digest_i32(h, c->data.shadow.rounded_segs);
            break;

        case WLX_CMD_GLOW:
            h = wlx_digest_rect(h, c->data.glow.rect);
            h = wlx_digest_color(h, c->data.glow.color);
            h = wlx_digest_f32(h, c->data.glow.spread);
            h = wlx_digest_i32(h, c->data.glow.rings);
            h = wlx_digest_f32(h, c->data.glow.roundness);
            h = wlx_digest_i32(h, c->data.glow.rounded_segs);
            break;

        case WLX_CMD_GRADIENT_V:
            h = wlx_digest_rect(h, c->data.gradient_v.rect);
            h = wlx_digest_color(h, c->data.gradient_v.top);
            h = wlx_digest_color(h, c->data.gradient_v.bottom);
            h = wlx_digest_f32(h, c->data.gradient_v.roundness);
            h = wlx_digest_i32(h, c->data.gradient_v.rounded_segs);
            break;

        case WLX_CMD_TYPE_COUNT:
            break;
    }
    ctx->frame_digest = wlx_digest_u64(ctx->frame_digest, h);
    WLX_FRAME_CHECK_HOOK(record, ctx, (int)c->type, h, wlx_frame_check_cmd_rect(c));
}

// Replay one recorded command at its range's offset: translated once, then
// folded into the frame digest and passed to the backend from that one copy.
static inline void wlx_replay_dispatch_cmd(WLX_Context *ctx, const WLX_Cmd *rec,
                                           float dx, float dy) {
    WLX_Cmd t = wlx_cmd_translated(rec, dx, dy);
    const WLX_Cmd *c = &t;
    wlx_frame_digest_cmd(ctx, c);
    WLX_PERF_HOOK(backend_callback_begin, ctx, c->type);
    switch (c->type) {
        case WLX_CMD_RECT:
            ctx->backend.draw_rect(c->data.rect.rect,
                c->data.rect.color, ctx->backend.user);
            break;

        case WLX_CMD_RECT_LINES:
            ctx->backend.draw_rect_lines(c->data.rect_lines.rect,
                c->data.rect_lines.thick, c->data.rect_lines.color, ctx->backend.user);
            break;

        case WLX_CMD_RECT_ROUNDED:
            ctx->backend.draw_rect_rounded(c->data.rect_rounded.rect,
                c->data.rect_rounded.roundness, c->data.rect_rounded.segments,
                c->data.rect_rounded.color, ctx->backend.user);
            break;

        case WLX_CMD_RECT_ROUNDED_LINES:
            ctx->backend.draw_rect_rounded_lines(
                c->data.rect_rounded_lines.rect,
                c->data.rect_rounded_lines.roundness, c->data.rect_rounded_lines.segments,
                c->data.rect_rounded_lines.thick, c->data.rect_rounded_lines.color, ctx->backend.user);
            break;

        case WLX_CMD_CIRCLE:
            ctx->backend.draw_circle(
                c->data.circle.cx, c->data.circle.cy,
                c->data.circle.radius, c->data.circle.segments,
                c->data.circle.color, ctx->backend.user);
            break;

        case WLX_CMD_RING:
            ctx->backend.draw_ring(
                c->data.ring.cx, c->data.ring.cy,
                c->data.ring.inner_r, c->data.ring.outer_r,
                c->data.ring.segments, c->data.ring.color, ctx->backend.user);
            break;

        case WLX_CMD_LINE:
            ctx->backend.draw_line(
                c->data.line.x1, c->data.line.y1,
                c->data.line.x2, c->data.line.y2,
                c->data.line.thick, c->data.line.color, ctx->backend.user);
            break;

        case WLX_CMD_TEXT:
            // The recorded style is nominal; wlx_backend_draw_text applies
            // the transform at the boundary, exactly as for the measure that
            // placed it.
            wlx_backend_draw_text(ctx,
                (const char *)&wlx_pool_scratch(ctx)[c->data.text.text_off],
                c->data.text.text_len, c->data.text.x, c->data.text.y,
                c->data.text.style);
            break;

        case WLX_CMD_TEXTURE:
            ctx->backend.draw_texture(
                c->data.texture.texture, c->data.texture.src,
                c->data.texture.dst,
                c->data.texture.tint, ctx->backend.user);
            break;

        case WLX_CMD_SCISSOR_BEGIN:
            ctx->backend.begin_scissor(c->data.scissor_begin.rect,
                ctx->backend.user);
            break;

        case WLX_CMD_SCISSOR_END:
            ctx->backend.end_scissor(ctx->backend.user);
            break;

        case WLX_CMD_SHADOW:
            wlx_render_shadow(ctx, c->data.shadow.rect, c->data.shadow.color,
                c->data.shadow.offset_x, c->data.shadow.offset_y,
                c->data.shadow.blur, c->data.shadow.layers,
                c->data.shadow.roundness, c->data.shadow.rounded_segs);
            break;

        case WLX_CMD_GLOW:
            wlx_render_glow(ctx, c->data.glow.rect, c->data.glow.color,
                c->data.glow.spread, c->data.glow.rings,
                c->data.glow.roundness, c->data.glow.rounded_segs);
            break;

        case WLX_CMD_GRADIENT_V:
            wlx_render_gradient_v(ctx, c->data.gradient_v.rect,
                c->data.gradient_v.top, c->data.gradient_v.bottom,
                c->data.gradient_v.roundness, c->data.gradient_v.rounded_segs);
            break;

        case WLX_CMD_TYPE_COUNT:
            break;
    }
    WLX_PERF_HOOK(backend_callback_end, ctx, c->type);
}

// Keyboard focus ring: one accent outline around the recorded rect of the
// widget that holds it, pushed straight to the backend on top of everything
// else. A pointer press drops the ring, so mouse-driven sessions do not see
// it, unless the application focuses a button, checkbox or slider itself.
static void wlx_focus_ring_draw(WLX_Context *ctx) {
    if (ctx->interaction.focus_id == 0 || ctx->backend.draw_rect_lines == NULL) return;
    WLX_Rect r = ctx->interaction.focus_rect;
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    float thick = WLX_FOCUS_RING_THICKNESS;
    float grow = WLX_FOCUS_RING_GAP + thick;
    WLX_Rect ring = { r.x - grow, r.y - grow, r.w + 2.0f * grow, r.h + 2.0f * grow };
    // Stay inside the container clip recorded with the rect: a widget cut by
    // a scroll panel viewport or a .clip layout gets its ring around the
    // visible part, never stroked over the neighbouring content.
    if (ctx->interaction.focus_clip_active) {
        ring = wlx_rect_intersect(ring, ctx->interaction.focus_clip);
        if (ring.w <= 0.0f || ring.h <= 0.0f) return;
    }
    const WLX_Theme *theme = ctx->theme ? ctx->theme : &wlx_theme_dark;
    WLX_Color color = theme->accent;
    wlx_outline_subpixel(&thick, &color);
    // The ring is the one draw call that does not pass through the replay,
    // so it joins the frame digest here: a ring that moves is a change.
    uint64_t h = wlx_digest_u64(WLX_FRAME_DIGEST_SEED, (uint64_t)WLX_CMD_TYPE_COUNT);
    h = wlx_digest_rect(h, ring);
    h = wlx_digest_f32(h, thick);
    h = wlx_digest_color(h, color);
    ctx->frame_digest = wlx_digest_u64(ctx->frame_digest, h);
    WLX_FRAME_CHECK_HOOK(record, ctx, (int)WLX_CMD_TYPE_COUNT, h, ring);
    ctx->backend.draw_rect_lines(ring, thick, color, ctx->backend.user);
}

// Every begin must have met its end by now; the report names the
// innermost open layout's begin site. The frame still finishes, and the
// next wlx_begin resets the pool.
static void wlx_frame_check_balance(WLX_Context *ctx) {
    if (WLX_CONTRACT(ctx, ctx->arena.layouts.count == 0, WLX_ERR_UNBALANCED_END,
            "wlx_end with a layout still open: a begin is missing its end")) {
        // An open scroll panel always has its wrapper on the layout stack.
        assert(ctx->arena.scroll_panels.count == 0);
        // Every wlx_push_id (and every scope id a begin pushed) must be
        // popped. Checked only once the layouts balanced, so a container
        // left open with a scope id reports once; the next wlx_begin resets
        // the stack.
        (void)WLX_CONTRACT(ctx, ctx->arena.id_stack.count == 0, WLX_ERR_UNBALANCED_END,
            "wlx_end with an id still pushed: a wlx_push_id is missing its wlx_pop_id");
    }
}

// The flat replay: every range on layer 0, the common case, in one walk.
static void wlx_replay_flat(WLX_Context *ctx, const float *cmd_dx, const float *cmd_dy)
{
    // The backend scissor is one state: the last BEGIN or END replayed
    // decides whether it is on.
    bool scissor_on = false;
    for (size_t i = 0; i < ctx->arena.commands.count; i++) {
        WLX_Cmd *c = &wlx_pool_commands(ctx)[i];
        if (c->type == WLX_CMD_SCISSOR_BEGIN)    scissor_on = true;
        else if (c->type == WLX_CMD_SCISSOR_END) scissor_on = false;
        wlx_replay_dispatch_cmd(ctx, c, cmd_dx[i], cmd_dy[i]);
    }
    // A clip still open at wlx_end (a layout or scroll panel the frame
    // left open, already reported) is released, as the layered passes do.
    if (scissor_on && ctx->backend.end_scissor) ctx->backend.end_scissor(ctx->backend.user);
}

// The layered replay: one ascending pass per layer, so higher layers draw
// over everything below. Each pass ends any clip it left open and skips
// ends that belong to another layer's scope, so no pass crops the next.
static void wlx_replay_layered(WLX_Context *ctx, const float *cmd_dx, const float *cmd_dy,
    uint8_t *cmd_layer, size_t cmd_count, int max_layer)
{
    memset(cmd_layer, 0, cmd_count);
    for (size_t i = 0; i < ctx->arena.cmd_ranges.count; i++) {
        WLX_Cmd_Range *r = &wlx_pool_cmd_ranges(ctx)[i];
        for (size_t ci = r->start_idx; ci < r->end_idx; ci++) {
            cmd_layer[ci] = (uint8_t)r->layer;
        }
    }
    for (int layer = 0; layer <= max_layer; layer++) {
        int scissor_depth = 0;
        for (size_t i = 0; i < ctx->arena.commands.count; i++) {
            if (cmd_layer[i] != (uint8_t)layer) continue;
            WLX_Cmd *c = &wlx_pool_commands(ctx)[i];
            if (c->type == WLX_CMD_SCISSOR_BEGIN) {
                scissor_depth++;
            } else if (c->type == WLX_CMD_SCISSOR_END) {
                if (scissor_depth == 0) continue;
                scissor_depth--;
            }
            wlx_replay_dispatch_cmd(ctx, c, cmd_dx[i], cmd_dy[i]);
        }
        while (scissor_depth-- > 0) {
            if (ctx->backend.end_scissor) ctx->backend.end_scissor(ctx->backend.user);
        }
    }
}

WLXDEF void wlx_end(WLX_Context *ctx) {
    WLX_PERF_HOOK(end_begin, ctx);
    if (ctx->interaction.active_id != 0 && !ctx->interaction.active_id_seen) {
        ctx->interaction.active_id = 0;
    }
    if (ctx->interaction.focus_id != 0 && !ctx->interaction.focus_id_seen) {
        ctx->interaction.focus_id = 0;
    }
    wlx_text_entry_frame_flush(ctx);
    wlx_frame_check_balance(ctx);

    // The frame digest starts from the text environment: text leaves through
    // the style transform and at the content scale, so a change in either
    // changes what is drawn without changing a command.
    ctx->frame_digest = wlx_digest_u64(WLX_FRAME_DIGEST_SEED, (uint64_t)ctx->text_env_generation);
    WLX_FRAME_CHECK_HOOK(replay_begin, ctx);

    if (ctx->arena.commands.count == 0) {
        wlx_focus_ring_draw(ctx);
        wlx_frame_demand_finish(ctx);
        WLX_PERF_HOOK(frame_publish, ctx);
        return;
    }

    // Accumulate nested offsets: parents appear before children by construction.
    // The same walk finds the highest layer in use (0 = no overlay this frame).
    WLX_PERF_HOOK(range_begin, ctx);
    int max_layer = 0;
    for (size_t i = 0; i < ctx->arena.cmd_ranges.count; i++) {
        int p = wlx_pool_cmd_ranges(ctx)[i].parent_range_idx;
        if (p != WLX_NO_RANGE) {
            wlx_pool_cmd_ranges(ctx)[i].dy_offset += wlx_pool_cmd_ranges(ctx)[(size_t)p].dy_offset;
            wlx_pool_cmd_ranges(ctx)[i].dx_offset += wlx_pool_cmd_ranges(ctx)[(size_t)p].dx_offset;
        }
        if (wlx_pool_cmd_ranges(ctx)[i].layer > max_layer) {
            max_layer = wlx_pool_cmd_ranges(ctx)[i].layer;
        }
    }
    WLX_PERF_HOOK(range_end, ctx);

    // Build per-command offset lookup: children overwrite parent entries,
    // so each command gets the deepest (most specific) accumulated offset.
    WLX_PERF_HOOK(offset_begin, ctx);
    // One scratch block for the per-command dx, dy and layer tables. The
    // scratch sub-arena is realloc-grown, so a second allocation here would
    // strand the first pointer; nothing below may allocate scratch until the
    // dispatch loops finish (wlx_replay_dispatch_cmd does not).
    size_t cmd_count = ctx->arena.commands.count;
    uint8_t *cmd_tables = (uint8_t *)wlx_scratch_alloc_bytes(ctx,
        cmd_count * (2 * sizeof(float) + 1), _Alignof(float));
    float   *cmd_dx    = (float *)cmd_tables;
    float   *cmd_dy    = cmd_dx + cmd_count;
    // The per-command layer tag is a byte; the overridable layer cap must fit.
    _Static_assert(WLX_OVERLAY_MAX_LAYERS <= 255, "cmd_layer stores the layer in a byte");
    uint8_t *cmd_layer = (uint8_t *)(cmd_dy + cmd_count);
    wlx_zero_array(cmd_count, cmd_dy);
    wlx_zero_array(cmd_count, cmd_dx);
    for (size_t i = 0; i < ctx->arena.cmd_ranges.count; i++) {
        WLX_Cmd_Range *r = &wlx_pool_cmd_ranges(ctx)[i];
        for (size_t ci = r->start_idx; ci < r->end_idx; ci++) {
            cmd_dy[ci] = r->dy_offset;
            cmd_dx[ci] = r->dx_offset;
        }
    }
    WLX_PERF_HOOK(offset_end, ctx);

    // Dispatch: translate x/y-coordinates and call the backend. All ranges
    // on layer 0 (no overlay) is the common case and keeps the single flat
    // walk. Layered frames replay ascending, one pass per layer, so higher
    // layers draw over everything below; each pass must leave no scissor
    // open (a dangling clip would crop the next layer), so a depth counter
    // ends any open clip at the pass boundary and skips ends that belong to
    // another layer's scope.
    WLX_PERF_HOOK(dispatch_begin, ctx);
    if (max_layer == 0) {
        wlx_replay_flat(ctx, cmd_dx, cmd_dy);
    } else {
        wlx_replay_layered(ctx, cmd_dx, cmd_dy, cmd_layer, cmd_count, max_layer);
    }
    WLX_PERF_HOOK(dispatch_end, ctx);
    // The focus ring goes on after every layer: Tab traverses the top layer
    // and any pointer press drops the ring, so topmost is always right.
    wlx_focus_ring_draw(ctx);
    wlx_frame_demand_finish(ctx);
    WLX_PERF_HOOK(frame_publish, ctx);
}

WLXDEF void wlx_context_destroy(WLX_Context *ctx) {
    WLX_PERF_HOOK(destroy, ctx);
    wlx_state_map_destroy(&ctx->states);
    // Release pool-owned per-frame buffers.
    wlx_arena_pool_destroy(&ctx->arena);
    wlx_free(ctx->cands[0].items);
    wlx_free(ctx->cands[1].items);
    wlx_free(ctx->text_line_scratch);
    wlx_free(ctx->menu_stack);
    for (size_t i = 0; i < ctx->editor_indices.count; i++)
        wlx_editor_index_release(&ctx->editor_indices.items[i]);
    wlx_free(ctx->editor_indices.items);
    for (size_t i = 0; i < ctx->text_undo.count; i++)
        wlx_text_undo_journal_release(&ctx->text_undo.items[i]);
    wlx_free(ctx->text_undo.items);
    WLX_DBG(destroy, ctx);
    WLX_FRAME_CHECK_HOOK(destroy, ctx);
    // Zero out the context so it's safe to reuse or free
    wlx_zero_struct(*ctx);
}

WLXDEF void wlx_set_style_transform(WLX_Context *ctx, WLX_Style_Transform_Fn fn, void *user) {
    ctx->style_transform = fn;
    ctx->style_transform_user = user;
    ctx->text_env_generation++;
}

WLXDEF void wlx_set_cull_offscreen(WLX_Context *ctx, bool enabled) {
    ctx->cull_offscreen = enabled;
}

// ============================================================================
// Adapter toolkit
//
// Internals the backend adapters may use besides the public API. Here: the
// C-string scratch for a platform that needs a terminated string, the
// measure-argument rule, and the text cache index with its frame counting.
// Elsewhere: the allocation wrappers and wlx_utf8_append_whole (the public
// part's internal section), wlx_color_lerp, wlx_hash_fnv1a64,
// wlx_rect_round_edges, wlx_clipboard_cstr, the text section's UTF-8 decode
// and encode helpers, and under WLX_PERF the perf scope macros and the
// backend perf helpers.
// ============================================================================

// Temporary NUL-terminated copy of a byte span, for an adapter whose
// platform draws or measures NUL-terminated text (the text callbacks receive
// spans that are not NUL-terminated at len). The span is never peeked past `len` (a slice
// at the end of an allocation must not read text[len]); the copy is always
// made. Stack buffer for short spans, heap fallback for long ones.
// wlx_cstr_tmp_begin returns NULL when the heap fallback fails;
// wlx_cstr_tmp_end releases the heap copy.
typedef struct {
    char  stack_buf[WLX_TEXT_RANGE_STACK_CAP];
    char *ptr;
    bool  heap;
} WLX_CStr_Tmp;

static inline const char *wlx_cstr_tmp_begin(WLX_CStr_Tmp *t,
        const char *text, size_t len) {
    t->ptr = t->stack_buf;
    t->heap = false;
    if (len + 1 > sizeof(t->stack_buf)) {
        t->ptr = (char *)wlx_alloc(len + 1);
        if (t->ptr == NULL) return NULL;
        t->heap = true;
    }
    if (len > 0) memcpy(t->ptr, text, len);
    t->ptr[len] = '\0';
    return t->ptr;
}

static inline void wlx_cstr_tmp_end(WLX_CStr_Tmp *t) {
    if (t->heap) wlx_free(t->ptr);
}

// The argument rule of an adapter's measure callback, one for every
// adapter: NULL outputs measure nothing (returns false), NULL text measures
// as the empty string.
static inline bool wlx_measure_args(const char **text, size_t *len,
        const float *out_w, const float *out_h) {
    if (out_w == NULL || out_h == NULL) return false;
    if (*text == NULL) { *text = ""; *len = 0; }
    return true;
}

// ---------------------------------------------------------------------------
// The adapters' cache index
// ---------------------------------------------------------------------------
// One index for the backend adapters' text caches. Each adapter owns its
// storage: a power-of-two array of slots, and its payload (a measured
// size, a retained text object) in an array parallel to it, at the same
// position. A lookup reads a window of probe_limit slots from the key's
// home and never scans the table. A miss takes the first empty
// slot in the window, else the slot used longest ago. Slots carry the frame
// of their last hit or fill, so the strings a frame repeats survive a table
// that everything measured before them filled. The adapter counts frames
// (wlx_cache_next_frame, exactly once per frame) and clears in O(1)
// (wlx_cache_clear: a slot of another generation is empty).

// The smallest power of two at or above x, for x up to 65536.
#define WLX_CACHE_POW2_GE(x) \
    ((x) <= 1u     ? 1u     : (x) <= 2u     ? 2u     : (x) <= 4u     ? 4u     : \
     (x) <= 8u     ? 8u     : (x) <= 16u    ? 16u    : (x) <= 32u    ? 32u    : \
     (x) <= 64u    ? 64u    : (x) <= 128u   ? 128u   : (x) <= 256u   ? 256u   : \
     (x) <= 512u   ? 512u   : (x) <= 1024u  ? 1024u  : (x) <= 2048u  ? 2048u  : \
     (x) <= 4096u  ? 4096u  : (x) <= 8192u  ? 8192u  : (x) <= 16384u ? 16384u : \
     (x) <= 32768u ? 32768u : 65536u)

// The slot count for a capacity of `cap` entries: the smallest power of two
// above cap * 5/3, so `cap` entries keep the table under 0.6 load (4096
// slots for 2048).
#define WLX_CACHE_SLOTS_FOR(cap) WLX_CACHE_POW2_GE((unsigned)((cap) * 5 / 3 + 1))

// A cached string's key: the bytes' hash and length, and the text style
// they were measured or shaped in.
typedef struct {
    uint64_t  hash;       // wlx_hash_fnv1a64 of the bytes
    uintptr_t font;       // the style's font handle, or the adapter's resolved font
    int32_t   size;
    int32_t   spacing;
    uint32_t  len;        // byte length
} WLX_Cache_Key;

// The one spelling of the key for every adapter: size and spacing as the
// integers WLX_Text_Style carries.
static inline WLX_Cache_Key wlx_cache_key(uintptr_t font, int size, int spacing,
        size_t len, uint64_t hash) {
    WLX_Cache_Key k;
    k.hash = hash;
    k.font = font;
    k.size = (int32_t)size;
    k.spacing = (int32_t)spacing;
    k.len = (uint32_t)len;
    return k;
}

typedef struct {
    WLX_Cache_Key key;
    uint32_t generation;   // the index's generation when filled; any other value is empty
    uint32_t used;         // the frame of its last hit or fill
} WLX_Cache_Slot;

typedef struct {
    WLX_Cache_Slot *slots;
    uint32_t slot_count;   // a power of two
    uint32_t probe_limit;  // slots a lookup reads (at most slot_count)
    uint32_t generation;   // live generation, never 0: zeroed slots are empty
    uint32_t frame;        // frames counted; ages are differences, so a wrap is harmless
    uint32_t env;          // the text environment the entries were measured under
} WLX_Cache_Index;

// The payload of a measurement cache: the size measured for the key.
typedef struct {
    float w;
    float h;
} WLX_Cache_Size;

// A static index over a static slot array: generation 1, frame 0.
#define WLX_CACHE_INDEX_INIT(slot_array, limit) \
    { (slot_array), (uint32_t)(sizeof(slot_array) / sizeof((slot_array)[0])), \
      (uint32_t)(limit), 1u, 0u, 0u }

// The slot a key's probe window starts at: the text hash, offset by a mix of
// the key's style (font, size and spacing). The core measures one string in
// many styles in every frame (a space, in each style that asks for its line
// height), and equal hashes must not share a window: a window holds
// probe_limit entries, so one string in more styles than that would evict
// its own entries every frame. The style enters as an offset rather than
// through the mix of the hash itself, so the strings of one style keep the
// placement their hash gives them: FNV-1a's low bits spread similar strings
// (numbered labels, a line's prefixes) more evenly than a random placement,
// which fills windows sooner at the same load.
static inline uint32_t wlx_cache_home(const WLX_Cache_Index *ix, const WLX_Cache_Key *k) {
    uint64_t style = ((uint64_t)(uint32_t)k->size << 32) | (uint64_t)(uint32_t)k->spacing;
    uint64_t off = ((uint64_t)k->font * 0x9E3779B97F4A7C15ull) ^ (style * 0xBF58476D1CE4E5B9ull);
    off ^= off >> 31;
    off *= 0x94D049BB133111EBull;
    off ^= off >> 29;
    return (uint32_t)(k->hash + off) & (ix->slot_count - 1u);
}

// What a lookup found, for the adapter's fill and its perf counters.
typedef struct {
    size_t   slot;        // the hit, or on a miss the slot the fill takes
    bool     hit;
    bool     evicts;      // a miss whose slot holds a live entry
    uint32_t collisions;  // live slots in the window with the key's font, size, spacing
                          // and length but another hash: a count that keeps growing
                          // points at the hash
    uint32_t steps;       // slots read
} WLX_Cache_Find;

// Look the key up in the window from its home (wlx_cache_home). A hit
// stamps its slot with the current frame. A miss names the slot to fill: the
// first empty one in the window, else the one used longest ago (the window's
// first slot on a tie), so never one this frame used while an older one is
// there.
static inline WLX_Cache_Find wlx_cache_find(WLX_Cache_Index *ix, const WLX_Cache_Key *k) {
    WLX_Cache_Find f = {0};
    uint32_t mask = ix->slot_count - 1u;
    uint32_t start = wlx_cache_home(ix, k);
    uint32_t limit = ix->probe_limit < ix->slot_count ? ix->probe_limit : ix->slot_count;
    bool target_empty = false;
    uint32_t target_age = 0;
    f.slot = start;
    for (uint32_t step = 0; step < limit; ++step) {
        uint32_t slot = (start + step) & mask;
        WLX_Cache_Slot *s = &ix->slots[slot];
        f.steps++;
        if (s->generation == ix->generation) {
            bool same_shape = s->key.font == k->font && s->key.size == k->size
                && s->key.spacing == k->spacing && s->key.len == k->len;
            if (same_shape && s->key.hash == k->hash) {
                s->used = ix->frame;
                f.slot = slot;
                f.hit = true;
                return f;
            }
            if (same_shape) f.collisions++;
            uint32_t age = ix->frame - s->used;
            if (!target_empty && age > target_age) {
                f.slot = slot;
                target_age = age;
            }
        } else if (!target_empty) {
            f.slot = slot;
            target_empty = true;
        }
    }
    f.evicts = !target_empty;
    return f;
}

// Take `slot` (a miss's) for the key, used this frame. The adapter writes
// its payload at the same position.
static inline void wlx_cache_fill(WLX_Cache_Index *ix, size_t slot, const WLX_Cache_Key *k) {
    WLX_Cache_Slot *s = &ix->slots[slot];
    s->key = *k;
    s->generation = ix->generation;
    s->used = ix->frame;
}

// Empty one slot, whose payload the adapter has released.
static inline void wlx_cache_drop(WLX_Cache_Index *ix, size_t slot) {
    ix->slots[slot].generation = 0;
}

// Empty every slot: one increment. 0 marks a slot never filled, so after
// four billion clears the generation wraps and every slot is reset once.
static inline void wlx_cache_clear(WLX_Cache_Index *ix) {
    if (++ix->generation == 0) {
        for (uint32_t i = 0; i < ix->slot_count; ++i) ix->slots[i].generation = 0;
        ix->generation = 1;
    }
}

// Count a frame, for the eviction order. The adapter calls it exactly once
// per frame.
static inline void wlx_cache_next_frame(WLX_Cache_Index *ix) {
    ix->frame++;
}

// Whether the context's text environment moved since the entries were
// measured (a font that arrived, a style transform, a content-scale
// change); it records the new one. The adapter then runs its own clear,
// which empties the index and resets the adapter's own state with it.
static inline bool wlx_cache_env_changed(WLX_Cache_Index *ix, uint32_t env) {
    if (env == ix->env) return false;
    ix->env = env;
    return true;
}

// Count one lookup in an adapter's perf counters, through its increment
// macro (a no-op without WLX_PERF).
#define WLX_CACHE_PERF_COUNT(INC, f) do { \
    INC(text_cache_lookups); \
    for (uint32_t wlx_c_ = 0; wlx_c_ < (f).collisions; ++wlx_c_) \
        INC(text_cache_collision_rejections); \
    if ((f).hit) { \
        INC(text_cache_hits); \
    } else { \
        INC(text_cache_misses); \
        if ((f).evicts) INC(text_cache_evictions); \
    } \
} while (0)

#ifdef WLX_PERF
// The cache counters every adapter's perf frame carries, zeroed in the
// frame being captured and the last one: a clear starts them over.
#define WLX_CACHE_PERF_RESET(state) do { \
    (state).current.text_cache_lookups = 0; \
    (state).current.text_cache_hits = 0; \
    (state).current.text_cache_misses = 0; \
    (state).current.text_cache_evictions = 0; \
    (state).current.text_cache_collision_rejections = 0; \
    (state).last.text_cache_lookups = 0; \
    (state).last.text_cache_hits = 0; \
    (state).last.text_cache_misses = 0; \
    (state).last.text_cache_evictions = 0; \
    (state).last.text_cache_collision_rejections = 0; \
} while (0)
#endif

// ============================================================================
// Text
//
// The text pipeline, from bytes to drawn and edited lines: T1 UTF-8, T2 units
// and line grammar, T3 records and build types, T4 measurement, T5 retained
// geometry, T6 build kernel, T7 record consumers, T8 emission, T9 text
// editing. docs/TEXT_PIPELINE_MAP.md maps it function by function and lists
// the invariants that bind the parts.
// ============================================================================

// ----------------------------------------------------------------------------
// T1 UTF-8
//
// Byte-level UTF-8 in two tiers: raw (decode, encode, counts, the word byte
// class) and validating (codepoint steps and sequence checks, where a
// malformed byte is one byte).
// ----------------------------------------------------------------------------

// The UTF-8 helpers come in two tiers; pick by whether the bytes have been
// validated:
//   raw - byte class only, no validation; for counts, slice truncation and
//     byte-class reads on text whose encoding the caller vouches for:
//     wlx_utf8_floor (with the buffer helpers), wlx_utf8_char_len,
//     wlx_utf8_decode, wlx_utf8_encode, wlx_utf8_strlen, wlx_utf8_slicelen,
//     wlx_utf8_is_word_separator;
//   validating - a sequence counts only when it is well formed and lies
//     fully in range, and any other byte is a one-byte step:
//     wlx_text_utf8_sequence_at, wlx_text_utf8_boundary,
//     wlx_text_codepoint_next / _prev.
// Caret motion, deletes and hit-tests step text units (grapheme clusters,
// wlx_text_unit_next / _prev below), which are built on the validating tier.

// This function returns how many bytes the next UTF-8 character uses, based on the first byte in s.
// UTF-8 leading-byte patterns:
//       0xxxxxxx -> 1 byte (ASCII)
//       Checked by (c & 0x80) == 0x00
//       110xxxxx -> 2 bytes
//       Checked by (c & 0xE0) == 0xC0
//       1110xxxx -> 3 bytes
//       Checked by (c & 0xF0) == 0xE0
//       11110xxx -> 4 bytes
//       Checked by (c & 0xF8) == 0xF0
//       return 1; at the end is a fallback for invalid/unsupported lead bytes.
static inline size_t wlx_utf8_char_len(const char *s) {
    unsigned char c = (unsigned char)s[0];
    if ((c & 0x80u) == 0x00u) return 1;
    if ((c & 0xE0u) == 0xC0u) return 2;
    if ((c & 0xF0u) == 0xE0u) return 3;
    if ((c & 0xF8u) == 0xF0u) return 4;
    return 1;
}

// Decode one UTF-8 codepoint from s.  Store codepoint in *cp.
// Returns number of bytes consumed (1-4).
// On invalid sequence: returns 1 and sets *cp = 0xFFFD (replacement char).
static inline size_t wlx_utf8_decode(const char *s, uint32_t *cp) {
    const unsigned char *b = (const unsigned char *)s;
    if (b[0] < 0x80) {
        *cp = b[0];
        return 1;
    }
    if ((b[0] & 0xE0) == 0xC0) {
        if ((b[1] & 0xC0) != 0x80) { *cp = 0xFFFD; return 1; }
        *cp = ((uint32_t)(b[0] & 0x1F) << 6) | (b[1] & 0x3F);
        return 2;
    }
    if ((b[0] & 0xF0) == 0xE0) {
        if ((b[1] & 0xC0) != 0x80 || (b[2] & 0xC0) != 0x80) { *cp = 0xFFFD; return 1; }
        *cp = ((uint32_t)(b[0] & 0x0F) << 12) | ((uint32_t)(b[1] & 0x3F) << 6) | (b[2] & 0x3F);
        return 3;
    }
    if ((b[0] & 0xF8) == 0xF0) {
        if ((b[1] & 0xC0) != 0x80 || (b[2] & 0xC0) != 0x80 || (b[3] & 0xC0) != 0x80) { *cp = 0xFFFD; return 1; }
        *cp = ((uint32_t)(b[0] & 0x07) << 18) | ((uint32_t)(b[1] & 0x3F) << 12)
            | ((uint32_t)(b[2] & 0x3F) << 6) | (b[3] & 0x3F);
        return 4;
    }
    *cp = 0xFFFD;
    return 1;
}

// Encode codepoint cp as UTF-8 into out[].  out must have space for 4 bytes.
// Returns number of bytes written (1-4).  Invalid codepoints write U+FFFD.
static inline size_t wlx_utf8_encode(uint32_t cp, char *out) {
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    if (cp <= 0x10FFFF) {
        out[0] = (char)(0xF0 | (cp >> 18));
        out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[3] = (char)(0x80 | (cp & 0x3F));
        return 4;
    }
    // Invalid codepoint -> encode U+FFFD
    memcpy(out, "\xEF\xBF\xBD", 3);
    return 3;
}

// Count codepoints in a UTF-8 slice.
static inline size_t wlx_utf8_slicelen(const char *s, size_t len) {
    size_t count = 0;
    size_t i = 0;
    while (i < len) {
        i += wlx_utf8_char_len(s + i);
        count++;
    }
    return count;
}

// Count codepoints in a NUL-terminated UTF-8 string. Bounded by the
// terminator: a lead byte whose sequence the terminator cuts short counts
// once, and nothing past the terminator is read.
static inline size_t wlx_utf8_strlen(const char *s) {
    return wlx_utf8_slicelen(s, strlen(s));
}

static inline bool wlx_text_utf8_is_continuation(unsigned char c) {
    return (c & 0xC0u) == 0x80u;
}

// Returns true only when off starts a valid 2-4 byte UTF-8 sequence fully
// contained in the range. ASCII and malformed bytes fall back to one-byte
// handling in the caller.
static inline bool wlx_text_utf8_sequence_at(const char *text, size_t length, size_t off, size_t *out_len) {
    if (text == NULL || off >= length) return false;
    size_t char_len = wlx_utf8_char_len(text + off);
    if (char_len <= 1 || off + char_len > length) return false;
    for (size_t i = 1; i < char_len; i++) {
        if (!wlx_text_utf8_is_continuation((unsigned char)text[off + i])) return false;
    }
    if (out_len) *out_len = char_len;
    return true;
}

// Next codepoint boundary after pos: one whole codepoint when a valid
// multibyte sequence lies fully in range, else one byte so malformed
// input still makes progress; clamps at the text end. The text unit
// (wlx_text_unit_next, a grapheme cluster) is built on this step.
static inline size_t wlx_text_codepoint_next(const char *text, size_t length, size_t pos) {
    if (pos >= length) return length;
    size_t char_len = 1;
    size_t seq_len = 0;
    if (wlx_text_utf8_sequence_at(text, length, pos, &seq_len)) char_len = seq_len;
    return pos + char_len > length ? length : pos + char_len;
}

// Previous codepoint boundary before pos: the start of the valid
// sequence ending exactly at pos, else one byte back, so the two
// codepoint steps are exact inverses over valid and malformed input
// alike. pos is clamped to the text end.
static inline size_t wlx_text_codepoint_prev(const char *text, size_t length, size_t pos) {
    if (pos == 0) return 0;
    if (pos > length) pos = length;
    size_t back = 1;
    while (back < 4 && back < pos
        && wlx_text_utf8_is_continuation((unsigned char)text[pos - back])) back++;
    size_t seq_len = 0;
    if (wlx_text_utf8_sequence_at(text, length, pos - back, &seq_len) && seq_len == back)
        return pos - back;
    return pos - 1;
}

// Byte class used by word-wise cursor motion: whitespace separates words;
// every other byte is a word byte. The separators are ASCII, which never
// occurs inside a multibyte sequence; the word steps and word bounds below
// the unit stepper read a unit's class from its first byte.
static inline bool wlx_utf8_is_word_separator(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

// A valid split point must not fall inside a valid UTF-8 multibyte sequence.
// Invalid bytes remain one-byte fallback units for layout progress.
static inline bool wlx_text_utf8_boundary(const char *text, size_t length, size_t off) {
    if (text == NULL) return off == 0;
    if (off > length) return false;
    if (off == 0 || off == length) return true;
    if (!wlx_text_utf8_is_continuation((unsigned char)text[off])) return true;

    for (size_t back = 1; back <= 3 && back <= off; back++) {
        size_t lead = off - back;
        size_t seq_len = 0;
        if (wlx_text_utf8_sequence_at(text, length, lead, &seq_len) && lead + seq_len > off) return false;
    }

    return true;
}

static inline bool wlx_text_range_is_utf8_safe(const char *text, size_t length, size_t start, size_t end) {
    if (start > end || end > length) return false;
    return wlx_text_utf8_boundary(text, length, start) && wlx_text_utf8_boundary(text, length, end);
}

// ----------------------------------------------------------------------------
// T2 Units and line grammar
//
// Text units (grapheme clusters: the one boundary predicate and the steps
// derived from it), word steps, and the separator grammar (LF, CRLF, lone CR)
// forward and backward.
// ----------------------------------------------------------------------------

//
// The text unit - the currency of caret motion, deletes, hit-tests, the
// fit and wrap steps, the geometry store and the unit budgets - is the
// grapheme cluster under a four-rule approximation of UAX #29:
//   1. a codepoint in the Extend set below (combining marks, ZWNJ, ZWJ,
//      variation selectors, emoji modifiers, tags) joins the unit before
//      it (GB9);
//   2. a pictographic codepoint joins a ZWJ before it (GB11, without the
//      check that the ZWJ itself follows a pictographic - the one
//      recorded over-join);
//   3. regional indicators join in pairs (GB12/GB13), counted back at most
//      WLX_TEXT_RI_RUN_MAX of them: further into a run each stands alone;
//   4. a control (C0, DEL, C1), a malformed byte, the text start and the
//      text end never join on either side (GB4/GB5).
// Hangul jamo composition, spacing marks, prepends and conjuncts are not
// attempted: those clusters split per codepoint, as every cluster did
// before this rule. One predicate decides every boundary and both
// steppers derive from it, so wlx_text_unit_next and wlx_text_unit_prev
// are exact inverses on valid and malformed input alike.

// Grapheme_Cluster_Break=Extend (U+200D: ZWJ) block-level ranges,
// Unicode 16.0. Every range lies inside the property, so a join made
// here is one UAX #29 makes too; the property's remaining ranges (other
// scripts' marks) are the documented gap. Sorted, closed intervals.
static const uint32_t wlx_text_extend_ranges[][2] = {
    { 0x0300u, 0x036Fu },   // Combining Diacritical Marks
    { 0x0483u, 0x0489u },   // Cyrillic combining marks
    { 0x1AB0u, 0x1AFFu },   // Combining Diacritical Marks Extended
    { 0x1DC0u, 0x1DFFu },   // Combining Diacritical Marks Supplement
    { 0x200Cu, 0x200Du },   // ZWNJ, ZWJ
    { 0x20D0u, 0x20FFu },   // Combining Diacritical Marks for Symbols
    { 0xFE00u, 0xFE0Fu },   // Variation Selectors
    { 0xFE20u, 0xFE2Fu },   // Combining Half Marks
    { 0x1F3FBu, 0x1F3FFu }, // Emoji modifiers (skin tones)
    { 0xE0020u, 0xE007Fu }, // Tags
    { 0xE0100u, 0xE01EFu }, // Variation Selectors Supplement
};

static inline bool wlx_text_cp_is_extend(uint32_t cp) {
    for (size_t i = 0; i < wlx_array_len(wlx_text_extend_ranges); i++) {
        if (cp < wlx_text_extend_ranges[i][0]) return false;
        if (cp <= wlx_text_extend_ranges[i][1]) return true;
    }
    return false;
}

// Extended_Pictographic, approximated by the two blocks that hold the
// emoji a picker emits: the right-hand test of the ZWJ rule.
static inline bool wlx_text_cp_is_pictographic(uint32_t cp) {
    return (cp >= 0x2600u && cp <= 0x27BFu) || (cp >= 0x1F000u && cp <= 0x1FAFFu);
}

static inline bool wlx_text_cp_is_regional_indicator(uint32_t cp) {
    return cp >= 0x1F1E6u && cp <= 0x1F1FFu;
}

// C0 controls, DEL and C1 controls: never part of a multi-codepoint unit.
static inline bool wlx_text_cp_is_control(uint32_t cp) {
    return cp < 0x20u || (cp >= 0x7Fu && cp <= 0x9Fu);
}

// Lead bytes under which a joining codepoint can start: every codepoint
// the three join rules test on their right-hand side encodes under one
// of these, so any other lead (and every ASCII byte) is a boundary with
// no decode.
static inline bool wlx_text_unit_lead_may_join(unsigned char lead) {
    switch (lead) {
    case 0xCCu: case 0xCDu: case 0xD2u: case 0xE1u:
    case 0xE2u: case 0xEFu: case 0xF0u: case 0xF3u:
        return true;
    default:
        return false;
    }
}

// How far back a run of regional indicators is counted to tell which of them
// pair up: without a limit every step through a run walks it from its start.
// Even, so that the pairs up to the limit stay pairs, and those past it all
// read as an even count, a boundary.
#define WLX_TEXT_RI_RUN_MAX 512

// Number of consecutive regional indicators ending exactly at pos, at most
// WLX_TEXT_RI_RUN_MAX, matched on the encoded form F0 9F 87 A6..BF without
// decoding.
static inline size_t wlx_text_ri_run_before(const char *text, size_t pos) {
    const unsigned char *b = (const unsigned char *)text;
    size_t n = 0;
    while (n < WLX_TEXT_RI_RUN_MAX && pos >= 4 && b[pos - 4] == 0xF0u && b[pos - 3] == 0x9Fu && b[pos - 2] == 0x87u
        && b[pos - 1] >= 0xA6u && b[pos - 1] <= 0xBFu) {
        n++;
        pos -= 4;
    }
    return n;
}

// True when pos is a text-unit boundary. Offsets inside a UTF-8 sequence
// are not; 0 and the text end always are. Everything else is decided by
// the codepoint at pos (n) and the one ending there (p) under the four
// rules above; the ASCII and non-joining-lead fast path decides with one
// byte compare and no decode.
static inline bool wlx_text_unit_boundary(const char *text, size_t length, size_t pos) {
    if (text == NULL || pos == 0 || pos >= length) return true;
    if (!wlx_text_utf8_boundary(text, length, pos)) return false;
    if (!wlx_text_unit_lead_may_join((unsigned char)text[pos])) return true;
    size_t n_len = 0;
    if (!wlx_text_utf8_sequence_at(text, length, pos, &n_len)) return true;
    uint32_t n = 0;
    wlx_utf8_decode(text + pos, &n);

    size_t p_start = wlx_text_codepoint_prev(text, length, pos);
    uint32_t p = 0;
    unsigned char p_lead = (unsigned char)text[p_start];
    if (p_lead < 0x80u) {
        p = p_lead;
    } else {
        size_t p_len = 0;
        if (!wlx_text_utf8_sequence_at(text, length, p_start, &p_len) || p_start + p_len != pos)
            return true;
        wlx_utf8_decode(text + p_start, &p);
    }
    if (wlx_text_cp_is_control(p)) return true;

    if (wlx_text_cp_is_extend(n)) return false;
    if (p == 0x200Du && wlx_text_cp_is_pictographic(n)) return false;
    if (wlx_text_cp_is_regional_indicator(p) && wlx_text_cp_is_regional_indicator(n)
        && (wlx_text_ri_run_before(text, pos) & 1u) == 1u) return false;
    return true;
}

// Next unit boundary after pos, clamped at the text end. The single
// stepping entry - layout walks and caret/edit motion all step through
// it (and through wlx_text_unit_prev backward), so they agree over
// every input, malformed bytes included.
static inline size_t wlx_text_unit_next(const char *text, size_t length, size_t pos) {
    if (pos >= length) return length;
    size_t next = wlx_text_codepoint_next(text, length, pos);
    while (next < length && !wlx_text_unit_boundary(text, length, next))
        next = wlx_text_codepoint_next(text, length, next);
    return next;
}

// Previous unit boundary before pos, floored at 0: the exact inverse of
// wlx_text_unit_next.
static inline size_t wlx_text_unit_prev(const char *text, size_t length, size_t pos) {
    if (pos == 0) return 0;
    if (pos > length) pos = length;
    size_t prev = wlx_text_codepoint_prev(text, length, pos);
    while (prev > 0 && !wlx_text_unit_boundary(text, length, prev))
        prev = wlx_text_codepoint_prev(text, length, prev);
    return prev;
}

// Ceil an offset to the unit boundary at or above it: an offset inside a
// cluster moves to the cluster's end. The floor is
// wlx_text_normalize_cursor_offset.
static inline size_t wlx_text_unit_ceil(const char *text, size_t length, size_t pos) {
    return wlx_text_unit_boundary(text, length, pos) ? pos : wlx_text_unit_next(text, length, pos);
}

// Count text units in [from, to), capped: far-jump checks stay bounded and
// estimate walks stay explicit. Returns cap when the walk did not reach to.
// *out_end (optional) receives where the walk stopped, at most to.
static inline size_t wlx_text_units_between(const char *text, size_t length,
    size_t from, size_t to, size_t cap, size_t *out_end)
{
    size_t n = 0;
    while (from < to && n < cap) {
        from = wlx_text_unit_next(text, length, from);
        n++;
    }
    if (out_end != NULL) *out_end = from < to ? from : to;
    return n;
}

// Start of the word before pos: skip the separator units before it, then
// the word units. A unit's class is its first byte's, so a space carrying
// a combining mark is one separator unit and the step never stops inside
// it.
static inline size_t wlx_text_word_prev(const char *text, size_t length, size_t pos) {
    if (pos > length) pos = length;
    while (pos > 0) {
        size_t p = wlx_text_unit_prev(text, length, pos);
        if (!wlx_utf8_is_word_separator(text[p])) break;
        pos = p;
    }
    while (pos > 0) {
        size_t p = wlx_text_unit_prev(text, length, pos);
        if (wlx_utf8_is_word_separator(text[p])) break;
        pos = p;
    }
    return pos;
}

// End of the word after pos: skip separators, then the word. It stops
// before a separator byte or at the end, and an ASCII byte never joins the
// unit before it, so a byte walk already lands on unit boundaries.
static inline size_t wlx_text_word_next(const char *text, size_t length, size_t pos) {
    while (pos < length && wlx_utf8_is_word_separator(text[pos])) pos++;
    while (pos < length && !wlx_utf8_is_word_separator(text[pos])) pos++;
    return pos;
}

// Floor a caret offset to the unit boundary at or below it (clamped to
// the text end): an app-set or replayed offset inside a cluster snaps
// to the cluster's start, never into it.
static inline size_t wlx_text_normalize_cursor_offset(const char *text, size_t length, size_t cursor_offset) {
    if (text == NULL) return 0;
    if (cursor_offset > length) cursor_offset = length;
    if (!wlx_text_unit_boundary(text, length, cursor_offset))
        cursor_offset = wlx_text_unit_prev(text, length, cursor_offset);
    return cursor_offset;
}

static inline bool wlx_text_newline_at(const char *text, size_t length, size_t off, size_t *out_separator_end) {
    if (text == NULL || off >= length) return false;
    if (text[off] == '\n') {
        if (out_separator_end) *out_separator_end = off + 1;
        return true;
    }
    if (text[off] == '\r') {
        size_t separator_end = (off + 1 < length && text[off + 1] == '\n') ? off + 2 : off + 1;
        if (out_separator_end) *out_separator_end = separator_end;
        return true;
    }
    return false;
}

// True when a line-ending separator starts at off; the separator-end
// out-param is discarded. The predicate form of wlx_text_newline_at for
// the many walks that only need the boundary test.
static inline bool wlx_text_at_line_break(const char *text, size_t length, size_t off) {
    size_t sep_probe = 0;
    return wlx_text_newline_at(text, length, off, &sep_probe);
}

// The newline separator ending immediately at next_start, read backward:
// fills out_sep_start with the separator's first byte and returns true
// when one ends exactly there (CRLF two bytes, LF or lone CR one; a CR
// directly before an LF is the pair's start, so nothing ends between
// them). False at offset 0 or when no separator ends at next_start.
// This is the one backward reading of the grammar wlx_text_newline_at
// owns forward; keep the two in lockstep.
static inline bool wlx_text_separator_before(const char *text, size_t length,
    size_t next_start, size_t *out_sep_start)
{
    if (text == NULL || next_start == 0 || next_start > length) return false;
    if (next_start >= 2 && text[next_start - 2] == '\r' && text[next_start - 1] == '\n') {
        if (out_sep_start) *out_sep_start = next_start - 2;
        return true;
    }
    char prev = text[next_start - 1];
    if (prev == '\n') {
        if (out_sep_start) *out_sep_start = next_start - 1;
        return true;
    }
    if (prev == '\r' && (next_start >= length || text[next_start] != '\n')) {
        if (out_sep_start) *out_sep_start = next_start - 1;
        return true;
    }
    return false;
}

// True when off is a hard line start: offset 0, or the end of a newline
// separator (the \n inside a \r\n pair is not a line start). Hard line
// starts are always UTF-8 boundaries because separators are ASCII.
static inline bool wlx_text_hard_line_start_at(const char *text, size_t length, size_t off) {
    if (off == 0) return true;
    if (text == NULL || off > length) return false;
    return wlx_text_separator_before(text, length, off, NULL);
}

// ----------------------------------------------------------------------------
// T3 Records and build types
//
// The work budgets and policy constants, the line record every geometry
// consumer reads, and the build's inputs, cursor, step and scan types.
// ----------------------------------------------------------------------------

#ifndef WLX_TEXT_RUN_MAX_UNITS
#define WLX_TEXT_RUN_MAX_UNITS 512
#endif
#ifndef WLX_TEXT_RUN_MAX_LINES
#define WLX_TEXT_RUN_MAX_LINES 128
#endif

// Per-record unit budget for truncate-and-continue line builds. Each
// non-wrap record measures at most this many text units (grapheme
// clusters; a malformed byte is its own unit). Geometry past the cap freezes
// per line and the invisible tail is skipped to the next hard line start
// without measuring. The wrapped editor has no such budget: the piece of a
// line it lays out at a time bounds its builds.
#ifndef WLX_TEXT_LINE_MAX_UNITS
#define WLX_TEXT_LINE_MAX_UNITS 1024
#endif

// A no-wrap re-entry origin snaps to a text-unit boundary, preferring the
// edge just after a space within this many bytes behind the candidate:
// word-shaped content then re-enters at a shaping-neutral edge.
#ifndef WLX_EDITOR_ORIGIN_BACKSCAN
#define WLX_EDITOR_ORIGIN_BACKSCAN 64
#endif

// Retained-geometry (geom store) policy constants. Not tuning knobs: the
// values pair with the origin policy's estimates and the suites that pin
// them.
#define WLX_TEXT_GEOM_ORIGIN_VIEW_SLACK 0.5f   // origin back margin, in view widths
#define WLX_TEXT_GEOM_ANCHOR_HEADROOM_DIV 2    // anchor headroom: unit budget / this
#define WLX_TEXT_GEOM_FAR_GAP_BUDGETS 4        // gap probes stop after this many budgets
#define WLX_TEXT_GEOM_AVG_MIN_UNITS 64         // units before an entry seeds the avg advance
#define WLX_TEXT_GEOM_FALLBACK_ADVANCE_EM 0.5f // avg-advance fallback, in line heights
#define WLX_TEXT_GEOM_STORE_SLACK 2            // store sizing: viewports of entries retained
#define WLX_TEXT_GEOM_STORE_MIN 16             // store sizing floor, in entries
#define WLX_TEXT_GEOM_ROW_ASK_SPARE 8          // wrapped row: units asked past the last row's length
#define WLX_TEXT_GEOM_ROW_ASK_EDGE 8           // and units at a fill's end that only a whole fill settles

// One visual line of a build: four byte ranges over the source slice
// (source / visible / separator / cursor - consecutive records tile
// the covered text) plus measured geometry and the draw origin the
// alignment pass fills. The record array is the pipeline's one
// geometry source; the byte-range diagram is docs/LINE_RUN_MODEL.md
// section 4.
typedef struct WLX_Text_Line_Record {
    size_t source_start;
    size_t source_end;
    size_t visible_start;
    size_t visible_end;
    size_t cursor_start;
    size_t cursor_end;
    size_t separator_start;
    size_t separator_end;
    float advance_w;
    float measured_w;
    float measured_h;
    float origin_x;
    float origin_y;
    float line_h;
    bool ended_by_newline;
    bool empty_visual;
    // The stored entry the record's geometry is kept under, by its key: the
    // hard line it was built in, or the piece of it. entry_next is 0 for a
    // build without a store.
    size_t entry_start;
    size_t entry_next;
} WLX_Text_Line_Record;

// A record's ranges and its scan's measurement; an empty visible range
// takes width 0 and the line height whatever it carries.
typedef struct WLX_Text_Line_Record_Opt {
    size_t source_start;
    size_t visible_start;
    size_t visible_end;
    size_t separator_start;
    size_t separator_end;
    float measured_w;
    float measured_h;
    float line_h;
    bool ended_by_newline;
} WLX_Text_Line_Record_Opt;

// Frame-local wrap row-count memo, direct-mapped by line and piece. rows == 0
// marks an empty slot (a counted piece always yields >= 1 row). Valid for
// one frame at one band width/style: the editor widget zeroes it each
// frame after the scrollbar strips fix the band, and edits run before
// any geometry, so nothing invalidates mid-frame.
#define WLX_WRAP_ROW_MEMO_SLOTS 8   // power of two; anchor + caret lines dominate
typedef struct {
    size_t start[WLX_WRAP_ROW_MEMO_SLOTS];   // the counted text's first byte
    size_t rows[WLX_WRAP_ROW_MEMO_SLOTS];
} WLX_Wrap_Row_Memo;

// How a build fits and continues its records, one of five:
//   LINE         display text unwrapped: a record ends at the width.
//   WRAP         display text wrapped: a space or tab that overflows the
//                width hangs on the row it follows, measured past it.
//   WRAP_STRICT  editable text wrapped (textarea, multiline inputbox): an
//                overflowing space or tab cuts the row at its latest break
//                opportunity or opens the next row, so every row measures
//                within the width and a caret in trailing whitespace stays
//                inside.
//   EDITOR_LINE  the editor unwrapped: a width- or budget-truncated record
//                does not end the build; its invisible tail is skipped to
//                the next hard line start without measuring, and the unit
//                budget resets per record (capped at
//                WLX_TEXT_LINE_MAX_UNITS instead of text_unit_cap).
//   EDITOR_WRAP  the editor wrapped, strict, without a unit budget: the
//                caller hands over one piece of text at a time, a hard line
//                or a stretch of a long one, and every byte of it gets a row.
// The editor modes batch advances, replay the retained store and skip
// the display-text probe; the predicates below are the one decode.
typedef enum {
    WLX_TEXT_BUILD_LINE,
    WLX_TEXT_BUILD_WRAP,
    WLX_TEXT_BUILD_WRAP_STRICT,
    WLX_TEXT_BUILD_EDITOR_LINE,
    WLX_TEXT_BUILD_EDITOR_WRAP,
} WLX_Text_Build_Mode;

static inline bool wlx_text_mode_wraps(WLX_Text_Build_Mode m) {
    return m == WLX_TEXT_BUILD_WRAP || m == WLX_TEXT_BUILD_WRAP_STRICT || m == WLX_TEXT_BUILD_EDITOR_WRAP;
}
static inline bool wlx_text_mode_strict_ws(WLX_Text_Build_Mode m) {
    return m == WLX_TEXT_BUILD_WRAP_STRICT || m == WLX_TEXT_BUILD_EDITOR_WRAP;
}
static inline bool wlx_text_mode_editor(WLX_Text_Build_Mode m) {
    return m == WLX_TEXT_BUILD_EDITOR_LINE || m == WLX_TEXT_BUILD_EDITOR_WRAP;
}

// Everything one line build reads: the measurement environment, the
// fit rect, the build mode, and the editor-only extensions (retained
// store, view geometry, tail-skip hint). Mode axes are
// sentinel-encoded - 0 / NULL / negative mean disabled - and the field
// comments below carry the legal combinations.
typedef struct WLX_Text_Build_Inputs {
    WLX_Context *ctx;
    const char *text;
    size_t length;
    WLX_Text_Style style;
    WLX_Rect rect;
    WLX_Text_Build_Mode mode;
    float line_h;
    size_t text_unit_cap;
    // Tab expansion: > 0 makes every '\t' advance the measured prefix to
    // the next multiple of this many pixels (next-tab-stop policy);
    // segments between tabs keep backend run metrics. 0 measures tabs as
    // whatever glyph the backend gives them (passthrough).
    float tab_advance;
    // Known start of the hard line after the one being built (or the text
    // length for the final line). When nonzero, the truncated-tail skip
    // jumps straight to it instead of scanning the tail for the newline -
    // the editor's line index already knows every line end, and the scan
    // is O(line length) per frame on a pathological single-line document.
    // 0 keeps the scan (a line's next start is never offset 0). For a piece
    // of a long wrapped line it is the piece's end, and length is too.
    size_t known_line_next;
    // Frame-local wrap row-count memo (editor wrap only); NULL disables
    // memoization.
    WLX_Wrap_Row_Memo *row_memo;
    // Retained line-geometry store (editor only); NULL disables retention.
    // Callers that set it must build at the store's environment (style,
    // tab advance, wrap band width) and, per record, supply the true
    // known_line_next - the store keys entries on that span.
    WLX_Text_Geom_Store *geom;
    // No-wrap windowed origin (editor only): the view in content space,
    // [view_x, view_x + view_w]. A positive view_w lets a retained line
    // re-enter at a measure origin near the view when the unit budget
    // cannot reach it from the line start; 0 keeps every origin at the
    // line start and reproduces the unwindowed records exactly.
    float view_x;
    float view_w;
} WLX_Text_Build_Inputs;

typedef struct WLX_Text_Build_Cursor {
    size_t text_unit_count;
    // Start of the current hard line, set when a step enters at one, or of
    // the piece of it being built, set by the caller: with known_line_next the
    // key of its stored entry. A stale value from a mid-line entry only costs
    // the store, never correctness.
    size_t line_start;
    // First '\t' at/after the current hard line's start; SIZE_MAX = none
    // seen yet. Discovered as the scan walks the bytes and reset at hard
    // line starts, so the growing-prefix measures answer their
    // contains-a-tab precheck without rescanning [start, end) per call.
    // A stale value from a mid-line entry only costs the fast path, never
    // correctness (the segment walk measures a tab-free range exactly).
    size_t line_first_tab;
} WLX_Text_Build_Cursor;

typedef struct {
    WLX_Text_Line_Record line;
    size_t next_offset;
    bool   produced;
    bool   stop_after_line;
    bool   append_trailing_empty_line;
} WLX_Text_Build_Step;

// The fit outcome of one record, written whole by whichever producer
// answers it - the no-wrap replay, the wrapped-row replay or the
// measuring scan - so a replayed record and a scanned one agree field for
// field (the replay-equals-scan invariant).
typedef struct {
    size_t visible_start;   // the record's first byte (a re-entered line's measure origin)
    size_t visible_end;     // end of the last accepted unit
    float  measured_w;      // cumulative advance at visible_end
    float  measured_h;
    size_t units;           // units accepted
    float  ink_w;           // wrapped rows: extent without the trailing whitespace
    bool   overflowed;      // wrapped rows: ended by overflow, a further row follows
    bool   cut;             // wrapped rows: rewound to the latest break opportunity
} WLX_Text_Scan;

typedef struct WLX_Text_Line_Array_Result {
    size_t text_length;
    size_t line_count;
    float line_h;
} WLX_Text_Line_Array_Result;

static inline void wlx_text_line_record_from_range(WLX_Text_Line_Record *line,
    WLX_Text_Line_Record_Opt opt) {
    assert(line != NULL);
    wlx_zero_struct(*line);
    line->source_start = opt.source_start;
    line->separator_start = opt.separator_start;
    line->separator_end = opt.separator_end;
    line->line_h = opt.line_h;
    line->ended_by_newline = opt.ended_by_newline;

    line->visible_start = opt.visible_start;
    line->visible_end = opt.visible_end;

    line->source_end = opt.ended_by_newline ? opt.separator_end : line->visible_end;
    line->cursor_start = line->source_start;
    line->cursor_end = line->visible_end;
    line->empty_visual = (line->visible_start == line->visible_end);

    if (!line->empty_visual) {
        line->measured_w = opt.measured_w;
        line->measured_h = opt.measured_h;
    } else {
        line->measured_w = 0.0f;
        line->measured_h = opt.line_h;
    }

    if (line->measured_h <= 0.0f) line->measured_h = opt.line_h;
    line->advance_w = line->measured_w;
}

// ----------------------------------------------------------------------------
// T4 Measurement
//
// Measuring and drawing a byte range, tab stops and tab-aware prefixes, the
// shared fit decision and its wrap layer, the batched advances fill, and the
// one unit fetch.
// ----------------------------------------------------------------------------

// Unit cap per measure_text_advances request. One backend call fills at
// most this many cumulative advances; longer stretches issue consecutive
// chunks spliced by adding the running base advance (the splice is a
// shaping-context seam, same class as a tab stop). Also sizes the
// stack-local batching buffers, so keep it a few hundred at most.
#ifndef WLX_TEXT_ADVANCES_CHUNK
#define WLX_TEXT_ADVANCES_CHUNK 256
#endif

// Next tab stop after x.
static inline float wlx_tab_stop_next(float x, float tab_advance) {
    return (floorf(x / tab_advance) + 1.0f) * tab_advance;
}

static inline bool wlx_measure_text_range(WLX_Context *ctx, const char *text, size_t length, size_t start, size_t end,
    WLX_Text_Style style, float *out_w, float *out_h) {
    if (out_w) *out_w = 0.0f;
    if (out_h) *out_h = 0.0f;
    if (ctx == NULL) return false;
    if (text == NULL) {
        text = "";
        length = 0;
        start = 0;
        end = 0;
    }
    if (!wlx_text_range_is_utf8_safe(text, length, start, end)) return false;

    wlx_measure_text_slice(ctx, text + start, end - start, style, out_w, out_h);
    return true;
}

static inline bool wlx_draw_text_range(WLX_Context *ctx, const char *text, size_t length, size_t start, size_t end,
    float x, float y, WLX_Text_Style style) {
    if (ctx == NULL) return false;
    if (text == NULL) {
        text = "";
        length = 0;
        start = 0;
        end = 0;
    }
    if (!wlx_text_range_is_utf8_safe(text, length, start, end)) return false;

    size_t range_len = end - start;
    if (range_len == 0) return true;

    wlx_draw_text_slice(ctx, text + start, range_len, x, y, style);
    return true;
}

// The measurement environment threaded through the prefix, advances, and
// retained-geometry walks: one build's context, slice, style, tab advance,
// and uniform line height, passed by const pointer instead of six loose
// scalars. line_h is the record-height substitute on walks that do not
// measure heights (the advances paths); callers with no such walk pass 0.
typedef struct WLX_Text_Measure_Args {
    WLX_Context *ctx;
    const char *text;
    size_t length;
    WLX_Text_Style style;
    float tab_advance;
    float line_h;
} WLX_Text_Measure_Args;

// The measurement environment of a build, copied from its inputs.
static inline WLX_Text_Measure_Args wlx_text_measure_args(const WLX_Text_Build_Inputs *in) {
    WLX_Text_Measure_Args m = { in->ctx, in->text, in->length, in->style, in->tab_advance, in->line_h };
    return m;
}

// Canonical contains-a-tab precheck over a first-tab fact: first_tab is
// the absolute offset of the first known '\t' at or after the measured
// range's start, SIZE_MAX meaning none seen. SIZE_MAX compares false
// against any real end, so the sentinel needs no separate check; an
// overestimating first_tab is safe (it only costs the tab-free fast
// path of the segment walk below).
static inline bool wlx_text_pen_has_tab(size_t first_tab, size_t next) {
    return first_tab < next;
}

// Iterate the tab-delimited segments of [*io_pos, end): each call yields
// one [start, end) segment (possibly empty between adjacent tabs) plus
// whether a '\t' delimiter follows it, returning false once the range is
// exhausted. The shared shape of tab-aware measurement and segmented
// drawing: act on the non-empty segment, then apply the per-tab action
// when tab_after is set.
typedef struct WLX_Text_Tab_Seg {
    size_t start;
    size_t end;
    bool tab_after;
} WLX_Text_Tab_Seg;

static inline bool wlx_text_tab_seg_next(const char *text, size_t end,
    size_t *io_pos, WLX_Text_Tab_Seg *out)
{
    size_t p = *io_pos;
    if (p > end) return false;
    out->start = p;
    while (p < end && text[p] != '\t') p++;
    out->end = p;
    out->tab_after = p < end;
    *io_pos = p + 1;
    return true;
}

// Measure the prefix [start, end) with optional tab expansion, given
// the caller's contains-a-tab precheck (wlx_text_pen_has_tab over a
// first-tab fact). Fills the prefix's cumulative width and the max
// segment height.
//
// With tabs expanded, the pen walks tab-delimited segments:
//
//   [ segment ]<tab>[ segment ]<tab>[ segment...
//   x += measure --^ x = next   --^
//        (one backend  tab stop
//        run each)     multiple
//
// The x after the bytes [from, to) from *x: each tab-free segment measured
// in one call, each tab rounded up to the next tab stop. *out_h, when
// given, is raised to the tallest segment. Returns false when a measure
// fails, with *x holding the segments measured before it.
static bool wlx_text_tab_walk(WLX_Context *ctx, const char *text, size_t length,
    WLX_Text_Style style, float tab_advance, size_t from, size_t to, float *x, float *out_h)
{
    size_t pos = from;
    WLX_Text_Tab_Seg seg;
    while (wlx_text_tab_seg_next(text, to, &pos, &seg)) {
        if (seg.end > seg.start) {
            float seg_w = 0.0f, seg_h = 0.0f;
            if (!wlx_measure_text_range(ctx, text, length, seg.start, seg.end, style, &seg_w, &seg_h)) return false;
            *x += seg_w;
            if (out_h != NULL && seg_h > *out_h) *out_h = seg_h;
        }
        if (seg.tab_after) *x = wlx_tab_stop_next(*x, tab_advance);
    }
    return true;
}

// A non-positive tab_advance or a tab-free precheck measures the whole
// prefix in one backend call, so run metrics (kerning, shaping) are
// exact on the existing paths. A has_tab overestimate is safe: the
// segment walk measures a tab-free range in one call too, it just
// walks the bytes to find that out. See docs/EDITOR_MODEL.md
// section 8 for the tab-stop policy.
static bool wlx_text_measure_prefix_tabs_known(const WLX_Text_Measure_Args *args,
    size_t start, size_t end, bool has_tab, float *out_w, float *out_h)
{
    WLX_Context *ctx = args->ctx;
    const char *text = args->text;
    size_t length = args->length;
    WLX_Text_Style style = args->style;
    float tab_advance = args->tab_advance;
    if (!has_tab || tab_advance <= 0.0f || text == NULL)
        return wlx_measure_text_range(ctx, text, length, start, end, style, out_w, out_h);

    float x = 0.0f;
    float h = 0.0f;
    if (!wlx_text_tab_walk(ctx, text, length, style, tab_advance, start, end, &x, &h)) return false;
    if (h <= 0.0f) {
        float empty_w = 0.0f;
        wlx_measure_text_range(ctx, text, length, start, start, style, &empty_w, &h);
    }
    if (out_w) *out_w = x;
    if (out_h) *out_h = h;
    return true;
}

// Scanning wrapper for callers without a hoisted tab fact (selection draw,
// caret x, hit tests): one [start, end) scan answers the precheck. The
// build loop calls the _known entry instead - its growing prefixes share
// their line start, and rescanning per call is O(n^2) bytes per line.
static bool wlx_text_measure_prefix_tabs(const WLX_Text_Measure_Args *args,
    size_t start, size_t end, float *out_w, float *out_h)
{
    bool has_tab = false;
    if (args->tab_advance > 0.0f && args->text != NULL) {
        for (size_t i = start; i < end; i++) {
            if (args->text[i] == '\t') { has_tab = true; break; }
        }
    }
    return wlx_text_measure_prefix_tabs_known(args, start, end, has_tab, out_w, out_h);
}

// One fit decision of the line scan, shared by every measuring walk and
// every replay: a record's first unit is always accepted (records never
// go empty), an accepted non-fitting unit ends the record, and a later
// non-fitting unit is rejected to start the next row/record. Wrapped
// rows layer the word-boundary rule on top through
// wlx_text_wrap_fit_step, which adds the fourth verdict. Replay
// correctness depends on every site sharing this exact quadruple.
typedef enum {
    WLX_TEXT_FIT_ACCEPT,      // unit joins the record; scan continues
    WLX_TEXT_FIT_ACCEPT_END,  // unit joins the record; record ends
    WLX_TEXT_FIT_REJECT,      // unit belongs to the next record/row
    WLX_TEXT_FIT_CUT          // wrap only: the row ends at its break memo;
                              // the units after the memo belong to the
                              // next row
} WLX_Text_Fit;

static inline WLX_Text_Fit wlx_text_fit_step(float advance_w, float fit_w,
    size_t record_units)
{
    if (advance_w <= fit_w) return WLX_TEXT_FIT_ACCEPT;
    return record_units == 0 ? WLX_TEXT_FIT_ACCEPT_END : WLX_TEXT_FIT_REJECT;
}

// Wrap whitespace: the units a wrapped row may break after - a space or
// a tab. The one definition of the class; a later break-opportunity
// class (ideographic break-anywhere, hyphen, soft hyphen) extends this
// function and nothing else. Separators never reach the fitter, so CR
// and LF are not members. One byte suffices: both members are ASCII and
// a unit starts on a codepoint boundary, so no multibyte sequence can
// begin with either. Callers pass a unit's start: a whitespace unit may
// end in a mark (a space carrying U+0301 is one unit).
static inline bool wlx_text_wrap_ws_at(const char *text, size_t length, size_t pos) {
    return pos < length && (text[pos] == ' ' || text[pos] == '\t');
}

// Break state of one wrapped row, reset at every row start: the row as
// it stood at its latest break opportunity (the memo - the whitespace
// unit's end, cumulative advance and height, the row's unit count
// through it, and the ink extent at that moment), the running ink
// extent (the advance at the last accepted non-whitespace unit), the
// whitespace mode, and - in hanging mode - whether an overflowing
// whitespace run is hanging past the fit width. O(1) per row; the walk
// never rescans a byte to find a cut.
typedef struct {
    bool   has_memo;
    size_t memo_end;
    float  memo_adv;
    float  memo_h;
    size_t memo_units;
    float  memo_content_adv;
    float  content_adv;
    bool   strict_ws;   // overflowing whitespace cuts or rejects, never hangs
    bool   hanging;
} WLX_Text_Wrap_Break;

static inline void wlx_text_wrap_break_reset(WLX_Text_Wrap_Break *b,
    const WLX_Text_Build_Inputs *inputs)
{
    wlx_zero_struct(*b);
    b->strict_ws = wlx_text_mode_strict_ws(inputs->mode);
}

// The wrapped row's fit decision: the base verdict for the unit ending
// at unit_end with cumulative advance advance_w, then the word-boundary
// rule over the row's break state:
//   - whitespace that fits is accepted and becomes the memo;
//   - whitespace that does not fit depends on the mode. Display builds
//     (labels, captions) accept it anyway - it hangs - and the row ends
//     with the run: the next non-whitespace unit is rejected. Editable
//     builds (editor, textarea, multiline inputbox) treat it like any
//     overflowing unit: it cuts the row at the memo (the word before it
//     moves down with it) or opens the next row, so a caret in trailing
//     whitespace always stands on a row inside the width;
//   - a non-whitespace unit that does not fit cuts the row at the memo
//     when there is one, else is rejected as in plain fitting;
//   - a first unit that does not fit still ends the row alone.
// Both wrapped walks (the measuring scan and the retained-store build)
// call this and apply the rewind on CUT to their own state, so replay
// and scan keep making identical decisions.
static inline WLX_Text_Fit wlx_text_wrap_fit_step(WLX_Text_Wrap_Break *b, bool ws,
    size_t unit_end, float advance_w, float height, float fit_w, size_t row_units)
{
    WLX_Text_Fit base = wlx_text_fit_step(advance_w, fit_w, row_units);
    if (ws) {
        if (base == WLX_TEXT_FIT_REJECT) {
            if (b->strict_ws) return b->has_memo ? WLX_TEXT_FIT_CUT : WLX_TEXT_FIT_REJECT;
            b->hanging = true;
            return WLX_TEXT_FIT_ACCEPT;
        }
        if (base == WLX_TEXT_FIT_ACCEPT) {
            b->has_memo = true;
            b->memo_end = unit_end;
            b->memo_adv = advance_w;
            b->memo_h = height;
            b->memo_units = row_units + 1;
            b->memo_content_adv = b->content_adv;
        }
        return base;
    }
    if (b->hanging) return WLX_TEXT_FIT_REJECT;
    if (base == WLX_TEXT_FIT_REJECT) {
        return b->has_memo ? WLX_TEXT_FIT_CUT : WLX_TEXT_FIT_REJECT;
    }
    b->content_adv = advance_w;
    return base;
}

// Fill cumulative unit advances for the next stretch of one record
// through the optional measure_text_advances callback: out_ends gets
// absolute unit-end offsets, out_adv the cumulative advance at each
// end in the record's frame (base_x = the advance already accumulated
// at pos). Returns the units produced; 0 means the callback is absent,
// the walk found no unit, or the backend could not fill - the caller
// picks its own fail-over.
//
// Three passes over the batch:
//   1. boundary walk - collect unit ends from pos, stopping at a
//      separator, the text end, max_units, or WLX_TEXT_ADVANCES_CHUNK;
//      updates the first-tab fact io_first_tab (absolute, SIZE_MAX =
//      none) on discovery.
//   2. backend dispatch - each tab-free stretch is one callback
//      request, and with tab expansion on each '\t' advances the
//      running x to the next tab stop exactly like the per-unit pen
//      walk (expansion off keeps tabs inside the run as backend
//      glyphs); a partial fill truncates the batch.
//   3. monotonic clamp - advances are made non-decreasing. Text geometry
//      is logical-order and left to right (every consumer maps a byte
//      offset to a non-decreasing x and back), so a backend answer in any
//      other order - a font shaped right to left reports visual-order
//      cluster edges - is clamped rather than consumed: every unit edge
//      inside the chunk collapses onto the first value below it, so the
//      run keeps one width and every caret offset inside it lands on the
//      same x. Under WLX_DEBUG a decreasing chunk is reported once as
//      WLX_ERR_BACKEND_ANSWER, except under negative tracking, where an
//      additive backend's prefix widths may legitimately dip on a unit
//      narrower than the spacing.
static size_t wlx_text_measure_advances_batch(const WLX_Text_Measure_Args *args,
    size_t pos, float base_x, size_t max_units, size_t *out_ends, float *out_adv,
    size_t *io_first_tab)
{
    WLX_Context *ctx = args->ctx;
    const char *text = args->text;
    size_t length = args->length;
    WLX_Text_Style style = wlx_style_at_boundary(ctx, args->style);
    float tab_advance = args->tab_advance;
    if (ctx->backend.measure_text_advances == NULL || text == NULL) return 0;

    size_t cap = max_units < (size_t)WLX_TEXT_ADVANCES_CHUNK
        ? max_units : (size_t)WLX_TEXT_ADVANCES_CHUNK;
    size_t n = 0;
    size_t p = pos;
    while (n < cap) {
        if (p >= length || wlx_text_at_line_break(text, length, p)) break;
        if (*io_first_tab == SIZE_MAX && text[p] == '\t') *io_first_tab = p;
        size_t next = wlx_text_unit_next(text, length, p);
        out_ends[n++] = next;
        p = next;
    }
    if (n == 0) return 0;

    float x = base_x;
    size_t i = 0;
    while (i < n) {
        size_t unit_start = i == 0 ? pos : out_ends[i - 1];
        if (tab_advance > 0.0f && text[unit_start] == '\t') {
            x = wlx_tab_stop_next(x, tab_advance);
            out_adv[i] = x;
            i++;
            continue;
        }
        size_t j = i + 1;
        while (j < n && !(tab_advance > 0.0f && text[out_ends[j - 1]] == '\t')) j++;
        size_t rel_ends[WLX_TEXT_ADVANCES_CHUNK];
        size_t run_units = j - i;
        for (size_t k = 0; k < run_units; k++) rel_ends[k] = out_ends[i + k] - unit_start;
        WLX_PERF_HOOK(text_advances, ctx, rel_ends[run_units - 1]);
        size_t filled = ctx->backend.measure_text_advances(text + unit_start,
            rel_ends[run_units - 1], style, rel_ends, run_units, out_adv + i, ctx->backend.user);
        if (filled > run_units) filled = run_units;
        for (size_t k = 0; k < filled; k++) out_adv[i + k] += x;
        if (filled < run_units) {
            n = i + filled;
            break;
        }
        x = out_adv[j - 1];
        i = j;
    }

    // A backend fills advances in logical byte order, left to right, from
    // the shaped pass it draws with; a decreasing chunk (a font shaped right
    // to left, or a lost splice) is a contract violation the clamp degrades.
    // Under WLX_DEBUG the first violation is reported before the clamp,
    // never instead of it; the default sink reports it once per
    // site. Until the first violation the run is non-decreasing, so the
    // clamped previous advance is the backend's own. Negative tracking is
    // exempt from the report: an additive backend's prefix width
    // legitimately dips on a unit narrower than the spacing, and the clamp
    // covers it (the per-unit arm of wlx_text_unit_fetch clamps the same
    // dip).
#ifdef WLX_DEBUG
    bool reported = style.spacing < 0;
#endif
    float prev = base_x;
    for (size_t k = 0; k < n; k++) {
#ifdef WLX_DEBUG
        if (!reported && !(out_adv[k] >= prev)) {
            reported = true;
            (void)WLX_CONTRACT(ctx, false, WLX_ERR_BACKEND_ANSWER,
                "measure_text_advances: the backend returned decreasing advances for a run; "
                "text geometry is logical-order, left to right, and the run is clamped");
        }
#endif
        if (out_adv[k] < prev) out_adv[k] = prev;
        prev = out_adv[k];
    }
    return n;
}

// The advance provider's one fetch entry: the next measured units from
// pos, as absolute unit ends, cumulative advances in the caller's frame
// (base_x already accumulated at pos), and per-unit heights. Two arms:
//   - batched, when the caller allows it and the backend implements the
//     advances callback: one chunked fill, heights substitute the
//     uniform line_h (advances report x geometry only - the documented
//     heights split);
//   - per-unit, otherwise: exactly one unit, measured as a whole prefix
//     from measure_base (record start, entry origin, or row start - the
//     caller's frame), height as the backend measured it.
// io_first_tab (absolute, SIZE_MAX = none) is updated on discovery and
// feeds the per-unit tab precheck. Returns the units produced; 0 means
// the batch cannot progress (a backend that cannot place a cluster - the
// SDL3 adapter on a ligature - ends its fill there), and the CALLER picks
// the fail-over policy - the build scan and the wrap store build fall to
// per-unit for the rest of the record or row, so a refused line is still
// retained, and entry extension retries per call - so no fail-over lives
// in here.
static size_t wlx_text_unit_fetch(const WLX_Text_Measure_Args *args,
    size_t pos, size_t measure_base, float base_x, size_t budget_left,
    bool batch_allowed, size_t *ends, float *advs, float *heights,
    size_t *io_first_tab)
{
    const char *text = args->text;
    size_t length = args->length;
    if (batch_allowed && args->ctx != NULL
        && args->ctx->backend.measure_text_advances != NULL) {
        size_t n = wlx_text_measure_advances_batch(args, pos, base_x,
            budget_left, ends, advs, io_first_tab);
        for (size_t i = 0; i < n; i++) heights[i] = args->line_h;
        return n;
    }
    size_t next = wlx_text_unit_next(text, length, pos);
    if (*io_first_tab == SIZE_MAX && text[pos] == '\t') *io_first_tab = pos;
    float w = 0.0f, h = args->line_h;
    bool measured = wlx_text_measure_prefix_tabs_known(args, measure_base, next,
        wlx_text_pen_has_tab(*io_first_tab, next), &w, &h);
    if (!measured) { w = 0.0f; h = args->line_h; }
    // A prefix width dips under negative tracking (an additive backend, a
    // unit narrower than the spacing); clamp it as the batched arm does,
    // so no consumer sees a decreasing array.
    if (w < base_x) w = base_x;
    ends[0] = next;
    advs[0] = w;
    heights[0] = h;
    return 1;
}

// ----------------------------------------------------------------------------
// T5 Retained geometry
//
// The editor's per-line store of measured advances and row tables, in four
// tiers (pure store, measurement driver, origin policy, consumer queries),
// with the record x and hit-test walks that read it.
// ----------------------------------------------------------------------------

// The store keeps, per hard line, the growing-prefix measurements the line
// build performs, so frames whose lines did not change replay records from
// floats instead of re-asking the backend. Misses and reach extensions
// measure through the same walk the from-scratch build uses and land in
// the store; every consumer keeps the from-scratch path as its miss
// fallback, so a dropped or evicted entry costs traffic, never geometry.
//
// In the pipeline's vocabulary this is the shaped-line cache: per hard
// line, width-independent cumulative unit advances (plus a row table
// under wrap), LRU-bounded, invalidated by measurement environment or
// edit span.

// ----------------------------------------------------------------------------
// The pure store tier: entry lifecycle, lookups, and field reads.
// Nothing in this tier touches the context or the backend, except the two
// record helpers placed here: wlx_text_record_x_at measures through m when
// no stored unit end answers, and wlx_text_record_offset_at_x is the
// measuring walk. Measurement otherwise lives in the driver tier below it,
// view and caret anchoring in the origin policy after that, and the
// entry-level consumer queries close the section.
// ----------------------------------------------------------------------------

// The entry stores its first-tab fact line-relative and uint32-packed;
// these convert to and from the absolute-offset form (SIZE_MAX = none)
// the measure walks and wlx_text_pen_has_tab consume, keeping the two
// representations from being re-derived at every boundary.
static inline size_t wlx_text_geom_first_tab_abs(const WLX_Text_Geom_Entry *e) {
    return e->first_tab_rel == UINT32_MAX
        ? SIZE_MAX : e->line_start + (size_t)e->first_tab_rel;
}

static inline void wlx_text_geom_first_tab_note(WLX_Text_Geom_Entry *e,
    size_t first_tab_abs)
{
    if (e->first_tab_rel == UINT32_MAX && first_tab_abs != SIZE_MAX)
        e->first_tab_rel = (uint32_t)(first_tab_abs - e->line_start);
}

// Absolute byte offset of the entry's measure origin (the line start
// unless the origin re-entered deeper).
static inline size_t wlx_text_geom_origin_abs(const WLX_Text_Geom_Entry *e) {
    return e->line_start + (size_t)e->origin_rel;
}

// Release one entry back to the free pool (its allocations stay for
// reuse): the consumer-side lifecycle exit for a replay that could not
// answer.
static inline void wlx_text_geom_drop(WLX_Text_Geom_Entry *e) {
    e->used = false;
}

// Invalidate everything but keep every allocation for reuse: clearing is
// the safe default on any doubt and must stay cheap enough to run freely.
static void wlx_text_geom_clear(WLX_Text_Geom_Store *s) {
    for (size_t i = 0; i < s->count; i++) s->entries[i].used = false;
}

// Free one entry's arrays; its slot stays, empty.
static void wlx_text_geom_entry_free(WLX_Text_Geom_Entry *e) {
    wlx_free(e->unit_ends);
    wlx_free(e->advances);
    wlx_free(e->heights);
    wlx_free(e->row_units);
    wlx_zero_struct(*e);
}

// Free every allocation the store owns: the terminal lifecycle exit,
// called from context destruction.
static void wlx_text_geom_store_free(WLX_Text_Geom_Store *s) {
    for (size_t i = 0; i < s->count; i++) wlx_text_geom_entry_free(&s->entries[i]);
    wlx_free(s->entries);
}

static bool wlx_text_geom_env_equal(const WLX_Text_Geom_Env *a,
    const WLX_Text_Geom_Env *b)
{
    return a->font == b->font && a->font_size == b->font_size
        && a->spacing == b->spacing && a->tab_advance == b->tab_advance
        && a->band_w == b->band_w && a->line_h == b->line_h
        && a->wrap == b->wrap
        && a->env_generation == b->env_generation;
}

// Compare the measurement environment and clear the store when any part of
// it changed; also raise the sizing target to the current viewport need. Once
// a frame, before anything reads the store: what is read after it is in use.
static WLX_EXTENSION_USED void wlx_text_geom_env_check(WLX_Text_Geom_Store *s,
    const WLX_Text_Geom_Env *env, size_t want_cap)
{
    if (!s->env_seen || !wlx_text_geom_env_equal(&s->env, env)) {
        wlx_text_geom_clear(s);
        s->env = *env;
        s->env_seen = true;
        s->avg_advance = 0.0f;
    }
    if (want_cap > s->want_cap) s->want_cap = want_cap;
    s->frame_clock = s->lru_clock;
}

// Invalidate the store precisely for one widget-applied edit: the
// pre-edit byte range [start, old_end) became [start, new_end), so
// entries touching the edit drop while entries past it keep their
// measurements and only shift their byte keys by the delta. This is
// what lets a typing frame re-measure just the edited line instead of
// clearing the store.
//
//              start             old_end
//   -------------|-----------------|--------------->  document bytes
//    [A]                                   keep: ends before start
//            [ B ]                         drop: ends exactly at start
//           [    C    ]                    drop: touches the range
//                                  [ D ]   drop: starts exactly at old_end
//                                      [ E ] shift keys by new_end - old_end
//
// The two boundary drops are deliberate: an append at B's end can
// extend its line and a deletion can eat its separator; the deletion
// may likewise have eaten the separator that made D a line start.
static WLX_EXTENSION_USED void wlx_text_geom_edit_shift(WLX_Text_Geom_Store *s,
    size_t start, size_t old_end, size_t new_end)
{
    for (size_t i = 0; i < s->count; i++) {
        WLX_Text_Geom_Entry *e = &s->entries[i];
        if (!e->used) continue;
        if (e->line_start > old_end) {
            e->line_start = e->line_start - old_end + new_end;
            e->line_next = e->line_next - old_end + new_end;
        } else if (e->line_next >= start) {
            e->used = false;
        }
    }
}

// Drop the entries that start in [lo, hi): the pieces of an edited line past the
// edit. They kept their bytes, but pieces start at distances from the line's
// start, so each begins elsewhere in the text now. Those before the edit stay;
// where one ends can move too, and it is then not found by its old end.
static WLX_EXTENSION_USED void wlx_text_geom_drop_range(WLX_Text_Geom_Store *s,
    size_t lo, size_t hi)
{
    for (size_t i = 0; i < s->count; i++) {
        WLX_Text_Geom_Entry *e = &s->entries[i];
        if (e->line_start >= lo && e->line_start < hi) e->used = false;
    }
}

// Find the live entry keyed exactly (line_start, line_next) and
// refresh its LRU stamp; NULL on a miss (the caller measures).
static WLX_Text_Geom_Entry *wlx_text_geom_find(WLX_Text_Geom_Store *s,
    size_t line_start, size_t line_next)
{
    for (size_t i = 0; i < s->count; i++) {
        WLX_Text_Geom_Entry *e = &s->entries[i];
        if (e->used && e->line_start == line_start && e->line_next == line_next) {
            e->lru = ++s->lru_clock;
            return e;
        }
    }
    return NULL;
}

// Index of the unit whose end is exactly rel (unit ends are strictly
// increasing), or SIZE_MAX when rel is not a measured unit boundary.
static size_t wlx_text_geom_unit_index(const WLX_Text_Geom_Entry *e, size_t rel) {
    size_t lo = 0, hi = e->units;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        size_t v = e->unit_ends[mid];
        if (v == rel) return mid;
        if (v < rel) lo = mid + 1; else hi = mid;
    }
    return SIZE_MAX;
}

// The entry a record's geometry is kept under; NULL when the record was built
// without one or the entry is gone. A wrapped row's own start is not the
// entry's key, so the record carries it.
static WLX_Text_Geom_Entry *wlx_text_geom_of_record(WLX_Text_Geom_Store *s,
    const WLX_Text_Line_Record *line)
{
    return line->entry_next > line->entry_start
        ? wlx_text_geom_find(s, line->entry_start, line->entry_next) : NULL;
}

// Stored cumulative advance at the unit ending exactly at line-relative
// rel; false when rel is not a measured unit boundary.
static inline bool wlx_text_geom_advance_at(const WLX_Text_Geom_Entry *e,
    size_t rel, float *out_x)
{
    size_t u = wlx_text_geom_unit_index(e, rel);
    if (u == SIZE_MAX) return false;
    *out_x = e->advances[u];
    return true;
}

// The x of off from start - a record's first byte, or an entry's measure
// origin - in the frame the entry's advances use: 0 at or before start;
// the stored advance when e holds off as a measured unit end; else, with
// m, the tab-aware prefix measure from start. A NULL m asks the store
// only. False when nothing answers (no stored unit end and no m, or the
// measure failed). The one rule every caret x, selection edge and
// hit-test walk reads.
static bool wlx_text_record_x_at(const WLX_Text_Measure_Args *m,
    const WLX_Text_Geom_Entry *e, size_t start, size_t off, float *out_x)
{
    if (off <= start) { *out_x = 0.0f; return true; }
    if (e != NULL && wlx_text_geom_advance_at(e, off - e->line_start, out_x)) return true;
    if (m == NULL) return false;
    float h = 0.0f;
    return wlx_text_measure_prefix_tabs(m, start, off, out_x, &h);
}

// Prefix widths grow with the unit count unless the tracking is negative
// (a unit narrower than a negative spacing shrinks its prefix): then the
// units that fit a width are a prefix of the record, and a midpoint rule
// over the prefixes is false up to one unit and true from it. The
// bisecting walks rest on this; under negative tracking they leave the
// record to the unit-by-unit walks.
static inline bool wlx_text_prefixes_grow(const WLX_Text_Measure_Args *m) {
    return m->style.spacing >= 0;
}

// Units a bisecting walk collects per measured stretch: a record shorter
// than this is answered from one stretch, and the stretch an answer lies
// in is bisected. Bounds the stack the walks use.
#define WLX_TEXT_PROBE_CHUNK 128

// The midpoint walk unit by unit: x is compared with origin_x plus the
// midpoint of each unit's prefix extents, and the first unit whose
// midpoint lies past x gives its start.
static size_t wlx_text_record_offset_walk(const WLX_Text_Measure_Args *m,
    const WLX_Text_Line_Record *line, float origin_x, float x)
{
    size_t off = line->visible_start;
    float prev_w = 0.0f;
    while (off < line->visible_end) {
        size_t next = wlx_text_unit_next(m->text, m->length, off);
        if (next > line->visible_end) next = line->visible_end;
        float w = 0.0f;
        if (!wlx_text_record_x_at(m, NULL, line->visible_start, next, &w)) break;
        if (x < origin_x + (prev_w + w) * 0.5f) return off;
        prev_w = w;
        off = next;
    }
    return off;
}

// The same answer by bisection, for prefixes that grow: stretches of
// units are skipped while the midpoint of their last unit lies at or
// before x, and the stretch holding the answer is bisected, two prefix
// measures per step. False when a measure fails (the unit walk answers).
static bool wlx_text_record_offset_bisect(const WLX_Text_Measure_Args *m,
    const WLX_Text_Line_Record *line, float origin_x, float x, size_t *out_off)
{
    size_t ends[WLX_TEXT_PROBE_CHUNK];
    size_t start = line->visible_start;
    size_t pos = start;
    float prev_w = 0.0f;   // the prefix at pos
    while (pos < line->visible_end) {
        size_t from = pos;
        size_t n = 0;
        while (n < WLX_TEXT_PROBE_CHUNK && pos < line->visible_end) {
            size_t next = wlx_text_unit_next(m->text, m->length, pos);
            if (next > line->visible_end) next = line->visible_end;
            ends[n++] = next;
            pos = next;
        }
        float last_w = 0.0f, before_last = prev_w;
        if (!wlx_text_record_x_at(m, NULL, start, ends[n - 1], &last_w)) return false;
        if (n > 1 && !wlx_text_record_x_at(m, NULL, start, ends[n - 2], &before_last)) return false;
        if (!(x < origin_x + (before_last + last_w) * 0.5f)) {
            prev_w = last_w;
            continue;
        }
        // The first unit of the stretch whose midpoint lies past x.
        size_t lo = 0, hi = n - 1;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            float a = prev_w, b = 0.0f;
            if (mid > 0 && !wlx_text_record_x_at(m, NULL, start, ends[mid - 1], &a)) return false;
            if (!wlx_text_record_x_at(m, NULL, start, ends[mid], &b)) return false;
            if (x < origin_x + (a + b) * 0.5f) hi = mid; else lo = mid + 1;
        }
        *out_off = lo == 0 ? from : ends[lo - 1];
        return true;
    }
    *out_off = pos;
    return true;
}

// The offset of line's visible range nearest x by the midpoint rule over
// measured unit prefixes (the editor passes origin_x 0 and a content-space
// x): bisected when the prefixes grow, else walked unit by unit. The
// measuring walk; the stored walk is wlx_text_geom_offset_at_x.
static size_t wlx_text_record_offset_at_x(const WLX_Text_Measure_Args *m,
    const WLX_Text_Line_Record *line, float origin_x, float x)
{
    size_t off = line->visible_start;
    if (wlx_text_prefixes_grow(m) && wlx_text_record_offset_bisect(m, line, origin_x, x, &off)) return off;
    return wlx_text_record_offset_walk(m, line, origin_x, x);
}

// The record's entry when it is authoritative for the record: its measured
// span [origin_rel, scan_rel) covers the visible bytes. NULL when no entry
// answers (the caller measures).
static WLX_EXTENSION_USED WLX_Text_Geom_Entry *wlx_text_geom_covering(
    WLX_Text_Geom_Store *s, const WLX_Text_Line_Record *line)
{
    WLX_Text_Geom_Entry *e = wlx_text_geom_of_record(s, line);
    if (e == NULL) return NULL;
    if (e->units == 0
        || line->visible_start - e->line_start < (size_t)e->origin_rel
        || line->visible_end - e->line_start > (size_t)e->scan_rel) return NULL;
    return e;
}

// Row count of a complete wrapped entry, 0 when the store cannot answer
// (no entry, an incomplete one, or an empty line's rows == 0 record -
// the streaming count owns those).
static WLX_EXTENSION_USED size_t wlx_text_geom_rows_of(WLX_Text_Geom_Store *s,
    size_t line_start, size_t line_next)
{
    WLX_Text_Geom_Entry *e = wlx_text_geom_find(s, line_start, line_next);
    return (e != NULL && e->complete && e->rows > 0) ? e->rows : 0;
}

// Nearest caret offset at a content-space x within [visible_start,
// visible_end) of a record, walked over the entry's stored advances by
// the midpoint rule. A record starting at the entry's measure origin
// walks from the first stored unit; a wrapped row starting mid-line
// locates its start on the previous row's last unit end. Returns false
// on any boundary mismatch (the caller's measuring walk takes over).
static WLX_EXTENSION_USED bool wlx_text_geom_offset_at_x(const WLX_Text_Geom_Entry *e,
    size_t visible_start, size_t visible_end, float content_x, size_t *out_off)
{
    if (e->units == 0) return false;
    size_t start_rel = visible_start - e->line_start;
    size_t end_rel = visible_end - e->line_start;
    size_t lo = 0;
    if (start_rel > 0 && start_rel != (size_t)e->origin_rel) {
        size_t su = wlx_text_geom_unit_index(e, start_rel);
        if (su == SIZE_MAX) return false;
        lo = su + 1;
    }
    size_t hu = wlx_text_geom_unit_index(e, end_rel);
    if (hu == SIZE_MAX || hu < lo) return false;
    size_t off = visible_start;
    float prev_w = 0.0f;
    for (size_t u = lo; u <= hu; u++) {
        size_t next = e->line_start + e->unit_ends[u];
        float w = e->advances[u];
        if (content_x < (prev_w + w) * 0.5f) { *out_off = off; return true; }
        prev_w = w;
        off = next;
    }
    *out_off = off;
    return true;
}

// Hold the store to a ceiling of WLX_TEXT_LINE_MAX_UNITS units an entry, all
// entries taken together: their number follows the rows in view, and one that
// holds a piece of a long line takes several times that room. Past the ceiling
// entries give theirs back, dropped ones first, then the one unused for
// longest. One the frame uses stays, or the next frame would measure it again.
// An unwrapped entry holds no more than its share, so only the wrapped ones
// are counted.
static void wlx_text_geom_hold_ceiling(WLX_Text_Geom_Store *s) {
    if (!s->env.wrap) return;
    size_t ceiling = s->want_cap <= SIZE_MAX / (size_t)WLX_TEXT_LINE_MAX_UNITS
        ? s->want_cap * (size_t)WLX_TEXT_LINE_MAX_UNITS : SIZE_MAX;
    size_t held = 0;
    for (size_t i = 0; i < s->count; i++) held += s->entries[i].unit_cap;
    while (held > ceiling) {
        WLX_Text_Geom_Entry *old = NULL;
        for (size_t i = 0; i < s->count; i++) {
            WLX_Text_Geom_Entry *e = &s->entries[i];
            if (e->unit_cap == 0 || (e->used && e->lru > s->frame_clock)) continue;
            if (old == NULL || (e->used == old->used ? e->lru < old->lru : old->used)) old = e;
        }
        if (old == NULL) return;
        held -= old->unit_cap;
        wlx_text_geom_entry_free(old);
    }
}

// Find-or-create the entry for one hard line, reusing a free slot's
// arrays, growing toward the sizing target, or evicting the least
// recently used entry. A found entry returns with its measurements
// intact; a created or evicted slot returns reset to an empty entry at
// (line_start, line_next). Returns NULL only when the store is unsized
// or cannot grow.
static WLX_Text_Geom_Entry *wlx_text_geom_acquire(WLX_Text_Geom_Store *s,
    size_t line_start, size_t line_next)
{
    WLX_Text_Geom_Entry *e = wlx_text_geom_find(s, line_start, line_next);
    if (e != NULL) return e;
    wlx_text_geom_hold_ceiling(s);

    WLX_Text_Geom_Entry *slot = NULL;
    for (size_t i = 0; i < s->count; i++) {
        if (!s->entries[i].used) { slot = &s->entries[i]; break; }
    }
    if (slot == NULL && s->count < s->want_cap) {
        WLX_HARD_ASSERT(s->want_cap <= SIZE_MAX / sizeof(WLX_Text_Geom_Entry),
            "geom store size overflow");
        WLX_Text_Geom_Entry *grown = (WLX_Text_Geom_Entry *)wlx_realloc(
            s->entries, s->want_cap * sizeof(WLX_Text_Geom_Entry));
        if (grown != NULL) {
            memset(grown + s->count, 0,
                (s->want_cap - s->count) * sizeof(WLX_Text_Geom_Entry));
            s->entries = grown;
            slot = &grown[s->count];
            s->count = s->want_cap;
        }
    }
    if (slot == NULL && s->count > 0) {
        slot = &s->entries[0];
        for (size_t i = 1; i < s->count; i++) {
            if (s->entries[i].lru < slot->lru) slot = &s->entries[i];
        }
    }
    if (slot == NULL) return NULL;

    slot->used = true;
    slot->line_start = line_start;
    slot->line_next = line_next;
    slot->units = 0;
    slot->rows = 0;
    slot->origin_rel = 0;
    slot->origin_x = 0.0f;
    slot->scan_rel = 0;
    slot->first_tab_rel = UINT32_MAX;
    slot->complete = false;
    slot->lru = ++s->lru_clock;
    return slot;
}

// Append one measured unit to an entry, growing the parallel arrays
// geometrically. Returns false on allocation failure.
static bool wlx_text_geom_push_unit(WLX_Text_Geom_Entry *e,
    uint32_t end_rel, float advance, float height)
{
    if (e->units == e->unit_cap) {
        size_t new_cap = e->unit_cap == 0 ? WLX_GROW_INIT_CAP : e->unit_cap * 2;
        WLX_HARD_ASSERT(new_cap <= SIZE_MAX / sizeof(uint32_t),
            "geom entry size overflow");
        uint32_t *ends = (uint32_t *)wlx_realloc(e->unit_ends, new_cap * sizeof(uint32_t));
        if (ends == NULL) return false;
        e->unit_ends = ends;
        float *adv = (float *)wlx_realloc(e->advances, new_cap * sizeof(float));
        if (adv == NULL) return false;
        e->advances = adv;
        float *hs = (float *)wlx_realloc(e->heights, new_cap * sizeof(float));
        if (hs == NULL) return false;
        e->heights = hs;
        e->unit_cap = new_cap;
    }
    e->unit_ends[e->units] = end_rel;
    e->advances[e->units] = advance;
    e->heights[e->units] = height;
    e->units++;
    return true;
}

// ----------------------------------------------------------------------------
// The measurement driver tier: the only geom functions that ask the
// backend, always through the unit fetch over WLX_Text_Measure_Args -
// never through view geometry (where to measure from is the origin
// policy's decision, below).
// ----------------------------------------------------------------------------

// Extend a no-wrap entry by its next unmeasured units through the unit
// fetch: one chunked advances batch when the backend implements the
// callback, else one whole-prefix measure from the entry's origin (the
// line start unless the origin re-entered deeper). A batch that cannot
// progress retries as a single per-unit step now and the batch again on
// the next call. Heights land as fetched: measured on the per-unit
// path, the uniform line height on the advances path. Returns false
// when nothing more can be measured (line end, unit budget, or
// allocation failure).
static bool wlx_text_geom_extend(const WLX_Text_Measure_Args *args,
    WLX_Text_Geom_Entry *e)
{
    const char *text = args->text;
    size_t length = args->length;
    if (e->complete || e->units >= (size_t)WLX_TEXT_LINE_MAX_UNITS) return false;
    size_t line_start = e->line_start;
    size_t scan_pos = line_start + e->scan_rel;
    if (scan_pos >= length || wlx_text_at_line_break(text, length, scan_pos)) {
        e->complete = true;
        return false;
    }
    size_t ends[WLX_TEXT_ADVANCES_CHUNK];
    float advs[WLX_TEXT_ADVANCES_CHUNK];
    float heights[WLX_TEXT_ADVANCES_CHUNK];
    size_t first_tab = wlx_text_geom_first_tab_abs(e);
    float base_x = e->units > 0 ? e->advances[e->units - 1] : 0.0f;
    size_t n = wlx_text_unit_fetch(args, scan_pos, line_start + e->origin_rel,
        base_x, (size_t)WLX_TEXT_LINE_MAX_UNITS - e->units, true,
        ends, advs, heights, &first_tab);
    if (n == 0) {
        n = wlx_text_unit_fetch(args, scan_pos, line_start + e->origin_rel,
            base_x, 1, false, ends, advs, heights, &first_tab);
        if (n == 0) return false;
    }
    wlx_text_geom_first_tab_note(e, first_tab);
    for (size_t i = 0; i < n; i++) {
        if (!wlx_text_geom_push_unit(e, (uint32_t)(ends[i] - line_start),
                advs[i], heights[i]))
            return false;
        // Checkpoint per pushed unit: a mid-batch allocation failure must
        // leave scan_rel at the stored prefix, or the next extension would
        // append duplicate unit ends.
        e->scan_rel = (uint32_t)(ends[i] - line_start);
    }
    return true;
}

// Extend a no-wrap entry until it can answer a fit decision at width w:
// either a stored advance exceeds w, or the line's measurable text ends.
static void wlx_text_geom_ensure_width(const WLX_Text_Measure_Args *args,
    WLX_Text_Geom_Entry *e, float w)
{
    while (e->units == 0 || e->advances[e->units - 1] <= w) {
        if (!wlx_text_geom_extend(args, e))
            break;
    }
}

// Extend a no-wrap entry until its units cover the byte offset (relative
// to the line start) or nothing more can be measured.
static void wlx_text_geom_ensure_offset(const WLX_Text_Measure_Args *args,
    WLX_Text_Geom_Entry *e, size_t offset_rel)
{
    while (e->units == 0 || (size_t)e->unit_ends[e->units - 1] < offset_rel) {
        if (!wlx_text_geom_extend(args, e))
            break;
    }
}

// ----------------------------------------------------------------------------
// No-wrap windowed origin. A line the unit budget cannot cover from its
// start re-enters at a measure origin near the view: the entry's advances
// are measured from the origin (tab stops restart there, the rule wrapped
// rows already apply at row starts) and consumers add the frozen origin_x
// to place them in content space. origin_x is exact at the line start,
// carried exactly across stitched moves, and an average-advance estimate
// only after a far jump onto unmeasured content; byte offsets are exact
// everywhere. Origins move only when the view leaves what the current
// origin can measure, so a held view never re-anchors.
// ----------------------------------------------------------------------------

// Average unit advance for origin estimates: the entry's own measurements
// first, then the store's sticky last-seen average (surviving entry drops
// and clears), then a glyph-shaped guess off the line height.
static float wlx_text_geom_avg_advance(const WLX_Text_Geom_Store *s,
    const WLX_Text_Geom_Entry *e, float line_h)
{
    if (e != NULL && e->units > 0 && e->advances[e->units - 1] > 0.0f)
        return e->advances[e->units - 1] / (float)e->units;
    if (s != NULL && s->avg_advance > 0.0f) return s->avg_advance;
    return line_h > 0.0f ? line_h * WLX_TEXT_GEOM_FALLBACK_ADVANCE_EM : 1.0f;
}

// Refresh the store's sticky average from an entry with enough units to
// be representative. No-wrap entries only: wrapped advances are
// row-relative and would understate the average.
static void wlx_text_geom_note_avg(WLX_Text_Geom_Store *s,
    const WLX_Text_Geom_Entry *e)
{
    if (s != NULL && e->rows == 0
        && e->units >= (size_t)WLX_TEXT_GEOM_AVG_MIN_UNITS
        && e->advances[e->units - 1] > 0.0f)
        s->avg_advance = e->advances[e->units - 1] / (float)e->units;
}

// Walk up to n text units forward from off, stopping at the line's
// separator or the text end. *out_steps receives the units consumed.
static size_t wlx_text_geom_units_fwd(const char *text, size_t length,
    size_t off, size_t n, size_t *out_steps)
{
    size_t steps = 0;
    while (steps < n && off < length
        && !wlx_text_at_line_break(text, length, off)) {
        off = wlx_text_unit_next(text, length, off);
        steps++;
    }
    if (out_steps) *out_steps = steps;
    return off;
}

// Walk up to n text units backward from off, flooring at the line start.
// The exact inverse of the forward walk: every step lands on a unit
// boundary the forward walk would have stepped from, malformed bytes
// included. *out_steps receives the units taken.
static size_t wlx_text_geom_units_back(const char *text, size_t length, size_t off,
    size_t floor_off, size_t n, size_t *out_steps)
{
    size_t steps = 0;
    while (steps < n && off > floor_off) {
        size_t prev = wlx_text_unit_prev(text, length, off);
        if (prev < floor_off) { off = floor_off; break; }
        off = prev;
        steps++;
    }
#ifdef WLX_DEBUG
    assert((off == floor_off || wlx_text_unit_boundary(text, length, off))
        && "geom units back: landed inside a unit");
#endif
    if (out_steps) *out_steps = steps;
    return off;
}

// Snap an origin candidate to the unit boundary just after a space
// within the backscan window, else to the unit boundary at or below the
// candidate (a space carrying a combining mark is one unit, so "after
// the space" must also be a unit boundary).
static size_t wlx_text_geom_snap_origin(const char *text, size_t length, size_t line_start,
    size_t candidate)
{
    size_t lo = candidate > (size_t)WLX_EDITOR_ORIGIN_BACKSCAN
        ? candidate - (size_t)WLX_EDITOR_ORIGIN_BACKSCAN : 0;
    if (lo < line_start) lo = line_start;
    for (size_t p = candidate; p > lo; p--) {
        if (text[p - 1] == ' ' && wlx_text_unit_boundary(text, length, p)) return p;
    }
    if (candidate > line_start && !wlx_text_unit_boundary(text, length, candidate)) {
        size_t prev = wlx_text_unit_prev(text, length, candidate);
        candidate = prev > line_start ? prev : line_start;
    }
    return candidate;
}

// A re-anchor's new origin: `n` units back from `from`, never before
// `floor`, snapped to a word start inside the backscan window. *out_steps
// gets the units walked and *out_snap the bytes the snap moved further
// back (either may be NULL); an x estimate counts both as units.
static size_t wlx_text_geom_pick_origin(const char *text, size_t length, size_t line_start,
    size_t from, size_t floor, size_t n, size_t *out_steps, size_t *out_snap)
{
    size_t steps = 0;
    size_t cand = wlx_text_geom_units_back(text, length, from, floor, n, &steps);
    size_t snapped = wlx_text_geom_snap_origin(text, length, line_start, cand);
    if (out_steps != NULL) *out_steps = steps;
    if (out_snap != NULL) *out_snap = cand - snapped;
    return snapped;
}

// The x an origin estimate puts a position at: `from_x` moved by `units`
// units of the average advance `ua` (negative units move left). Bytes may
// stand in for units here: the estimate is documented as approximate.
static inline float wlx_text_geom_estimate_x(float from_x, float ua, float units) {
    return from_x + ua * units;
}

// Move a no-wrap entry's measure origin to the line-relative offset
// new_rel and set the new origin's absolute x, dropping the stored
// units so the scan restarts at the new origin.
//
// est_x is the caller's fallback x for the new origin (an estimate);
// stitch may be true only when the old origin lies within one unit
// budget of new_rel - the stitch-back arm re-measures that span, and a
// farther origin could not reach it. Everything except the origin
// fields resets: units, rows, and the first-tab fact clear.
//
// The new origin_x is chosen by the most exact rule that applies:
//
//        0        new_rel'  old origin  [measured units]
//        |            |         |        u0   u1   u2
//   x -> +------------+---------+-------|----|----|------------
//   (1)  new_rel == 0:               origin_x = 0            exact
//   (2)  new_rel at a measured unit end (u0/u1/u2):
//            old origin_x + stored advance                   exact
//   (3)  new_rel' behind the old origin, stitch set:
//            re-measure [new_rel', old origin), subtract     exact on
//            from old origin_x                        additive metrics
//   (4)  anything else: est_x, the caller's
//            average-advance estimate                x-space estimate
//
// Byte offsets stay exact on every arm; only x carries the estimate.
// See docs/EDITOR_MODEL.md section 6 and the stitch-precondition
// invariant in docs/TEXT_PIPELINE_MAP.md.
static void wlx_text_geom_set_origin(const WLX_Text_Measure_Args *args,
    WLX_Text_Geom_Entry *e, size_t new_rel, float est_x, bool stitch)
{
    size_t old_rel = e->origin_rel;
    float old_x = e->origin_x;
    float new_x = est_x;
    bool stitch_back = false;
    if (new_rel == 0) {
        new_x = 0.0f;
    } else if (new_rel > old_rel) {
        size_t u = wlx_text_geom_unit_index(e, new_rel);
        if (u != SIZE_MAX) new_x = old_x + e->advances[u];
    } else if (new_rel < old_rel) {
        stitch_back = stitch;
    }

    e->units = 0;
    e->rows = 0;
    e->origin_rel = (uint32_t)new_rel;
    e->origin_x = new_x;
    e->scan_rel = (uint32_t)new_rel;
    e->first_tab_rel = UINT32_MAX;
    e->complete = false;

    if (stitch_back) {
        // Measure forward to the old origin and derive the new origin_x
        // from it; the units measured here are the window's own content,
        // not throwaway work. The budget can end the walk first (a very
        // deep retreat) - the estimate then stands.
        wlx_text_geom_ensure_offset(args, e, old_rel);
        size_t u = wlx_text_geom_unit_index(e, old_rel);
        if (u != SIZE_MAX) e->origin_x = old_x - e->advances[u];
    }
    if (e->origin_x < 0.0f) e->origin_x = 0.0f;
}

// The window's advance with its target inside measured coverage: pick the
// covering unit boundary (space-preferring backscan), an exact stitch.
static size_t wlx_text_geom_advance_in_coverage(const char *text, size_t line_start,
    const WLX_Text_Geom_Entry *e, float target_x, float view_x, size_t new_rel)
{
    float target_rel = target_x - e->origin_x;
    size_t lo = 0, hi = e->units;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (e->advances[mid] < target_rel) lo = mid + 1; else hi = mid;
    }
    size_t pick = lo < e->units ? lo : e->units - 1;
    // The backscan window is in bytes back from the picked unit
    // end, as at the re-entry snap (a unit is a byte on ASCII).
    size_t pick_end = (size_t)e->unit_ends[pick];
    for (size_t k = pick + 1; k > 0; k--) {
        size_t end_rel = (size_t)e->unit_ends[k - 1];
        if (pick_end - end_rel > (size_t)WLX_EDITOR_ORIGIN_BACKSCAN) break;
        size_t end_abs = line_start + end_rel;
        if (end_abs > 0 && text[end_abs - 1] == ' ') { pick = k - 1; break; }
    }
    // Never anchor right of the view's left edge: the retreat rule
    // would pull such an origin back on the next frame, and the two
    // rules would then trade the origin (and a full re-measure) back
    // and forth every frame. The covering boundary can overshoot by
    // one unit; step back to the last one the view starts at or
    // after, and hold the origin when even that overshoots.
    while (pick > 0 && e->origin_x + e->advances[pick] > view_x) pick--;
    if (e->origin_x + e->advances[pick] <= view_x)
        new_rel = e->unit_ends[pick];
    return new_rel;
}

// Make a no-wrap entry's measured coverage serve the current view,
// moving its measure origin only when the view has left what the
// current origin can reach. Runs before every replay; it is the single
// origin authority every consumer resolves the entry through, so
// geometry within a viewport window agrees by construction.
//
//      line start     origin           stored units (coverage)
//   x -> |..............|================================|
//                       |<-- back -->|<==== view ====>|
//                           margin    view_x..view_x+w
//
//   retreat: view_x crossed left of origin_x -> re-anchor half a view
//            before view_x (stitch when the old origin is in reach)
//   advance: the unit budget ran out short of the view's right edge ->
//            re-anchor half a view before view_x, but never right of
//            view_x itself (the non-oscillation rule: an origin the
//            view starts behind would be pulled straight back)
//
// A held view or a small wheel notch stays inside the back margin and
// never re-anchors - steady frames replay without measuring. See
// docs/EDITOR_MODEL.md section 6 and the origin non-oscillation
// invariant in docs/TEXT_PIPELINE_MAP.md.
static void wlx_text_geom_window_linear(const WLX_Text_Build_Inputs *inputs,
    WLX_Text_Geom_Entry *e)
{
    WLX_Text_Measure_Args margs = wlx_text_measure_args(inputs);
    const char *text = inputs->text;
    size_t length = inputs->length;
    size_t line_start = e->line_start;
    float view_x = inputs->view_x;
    float view_w = inputs->view_w;

    if (view_w > 0.0f && e->origin_rel > 0 && view_x < e->origin_x) {
        // Retreat: unmeasured content left of the origin entered the view.
        float target_x = view_x - view_w * WLX_TEXT_GEOM_ORIGIN_VIEW_SLACK;
        if (target_x <= 0.0f) {
            wlx_text_geom_set_origin(&margs, e, 0, 0.0f, false);
        } else {
            float ua = wlx_text_geom_avg_advance(inputs->geom, e, inputs->line_h);
            size_t back_n = (size_t)((e->origin_x - target_x) / ua) + 1;
            size_t steps = 0, snap = 0;
            size_t snapped = wlx_text_geom_pick_origin(text, length, line_start,
                line_start + e->origin_rel, line_start, back_n, &steps, &snap);
            float est = wlx_text_geom_estimate_x(e->origin_x, ua, -((float)steps + (float)snap));
            if (snapped <= line_start) {
                wlx_text_geom_set_origin(&margs, e, 0, 0.0f, false);
            } else if (snapped < line_start + e->origin_rel) {
                wlx_text_geom_set_origin(&margs, e, snapped - line_start, est,
                    steps <= (size_t)WLX_TEXT_LINE_MAX_UNITS);
            }
        }
    }

    wlx_text_geom_ensure_width(&margs, e, inputs->rect.w - e->origin_x);

    if (view_w > 0.0f && !e->complete
        && e->units >= (size_t)WLX_TEXT_LINE_MAX_UNITS
        && e->origin_x + e->advances[e->units - 1] < view_x + view_w) {
        // Advance: the budget ran out short of the view. Anchor half a
        // view behind the view's left edge - except when that anchor is
        // at or behind the current origin, which means a budget's units
        // do not span the view (a very wide band, a tiny font, or a
        // narrowed WLX_TEXT_LINE_MAX_UNITS): the back margin is then
        // unaffordable, and the origin aims at the view's left edge so
        // the whole budget lands inside the view.
        float cov_right = e->origin_x + e->advances[e->units - 1];
        float target_x = view_x - view_w * WLX_TEXT_GEOM_ORIGIN_VIEW_SLACK;
        if (target_x <= e->origin_x) target_x = view_x;
        size_t new_rel = e->origin_rel;
        float est_x = target_x;
        if (target_x <= cov_right) {
            new_rel = wlx_text_geom_advance_in_coverage(text, line_start, e,
                target_x, view_x, new_rel);
        } else {
            // Target beyond coverage: byte-walk the gap and estimate its
            // width from the average advance.
            float ua = wlx_text_geom_avg_advance(inputs->geom, e, inputs->line_h);
            size_t gap_n = (size_t)((target_x - cov_right) / ua) + 1;
            size_t steps = 0;
            size_t cand = wlx_text_geom_units_fwd(text, length,
                line_start + e->scan_rel, gap_n, &steps);
            est_x = wlx_text_geom_estimate_x(cov_right, ua, (float)steps);
            if (steps < gap_n) {
                // The line ended inside the gap: anchor a budget's worth
                // of units before its end so the tail stays measurable.
                size_t back_n = (size_t)WLX_TEXT_LINE_MAX_UNITS
                    / WLX_TEXT_GEOM_ANCHOR_HEADROOM_DIV;
                size_t back_steps = 0;
                cand = wlx_text_geom_units_back(text, length, cand,
                    line_start + e->scan_rel, back_n, &back_steps);
                est_x = wlx_text_geom_estimate_x(est_x, ua, -(float)back_steps);
            }
            if (est_x > view_x) {
                // Estimated landing right of the view's left edge (a target
                // clamped to that edge, or an average that overshot): the
                // retreat rule would pull it straight back next frame. Step
                // back the estimated overshoot plus a unit of slack for the
                // estimate itself, floored at the measured coverage.
                size_t over = (size_t)((est_x - view_x) / ua) + 2;
                size_t back_steps = 0;
                cand = wlx_text_geom_units_back(text, length, cand,
                    line_start + e->scan_rel, over, &back_steps);
                est_x = wlx_text_geom_estimate_x(est_x, ua, -(float)back_steps);
            }
            size_t snapped = wlx_text_geom_snap_origin(text, length, line_start, cand);
            est_x = wlx_text_geom_estimate_x(est_x, ua, -(float)(cand - snapped));
            if (snapped > line_start + e->origin_rel) new_rel = snapped - line_start;
        }
        if (new_rel > e->origin_rel) {
            wlx_text_geom_set_origin(&margs, e, new_rel, est_x, false);
            wlx_text_geom_ensure_width(&margs, e, inputs->rect.w - e->origin_x);
        }
    }
    wlx_text_geom_note_avg(inputs->geom, e);
}

// Extend or re-anchor a no-wrap entry so the caret's line-relative
// offset_rel lands inside measured coverage - the anchored-consumer
// entry point (it may move a settled measure origin; passive consumers
// must not call it). The x of a far-jump re-anchor is an estimate;
// byte offsets stay exact.
//
//   bytes -> |--------------|=========*=========|--------------|
//            line start     ^    caret (rel)    ^       line end
//                           |                   |
//                        new origin:       coverage end:
//                        caret - budget/2  origin + unit budget
//
// The caret lands mid-coverage, so motion and typing in either
// direction stay inside measured coverage before the next re-anchor.
// See docs/EDITOR_MODEL.md section 6 for the origin model.
static WLX_EXTENSION_USED void wlx_text_geom_ensure_caret(const WLX_Text_Measure_Args *args,
    WLX_Text_Geom_Store *s, WLX_Text_Geom_Entry *e, size_t offset_rel)
{
    const char *text = args->text;
    size_t length = args->length;
    float line_h = args->line_h;
    size_t line_start = e->line_start;
    size_t budget = (size_t)WLX_TEXT_LINE_MAX_UNITS;

    if (offset_rel < e->origin_rel) {
        // Retreat: the offset is behind the origin.
        size_t cand = wlx_text_geom_pick_origin(text, length, line_start, line_start + offset_rel,
            line_start, budget / WLX_TEXT_GEOM_ANCHOR_HEADROOM_DIV, NULL, NULL);
        float ua = wlx_text_geom_avg_advance(s, e, line_h);
        size_t gap = wlx_text_units_between(text, length, cand,
            line_start + e->origin_rel, WLX_TEXT_GEOM_FAR_GAP_BUDGETS * budget, NULL);
        float est = gap < WLX_TEXT_GEOM_FAR_GAP_BUDGETS * budget
            ? wlx_text_geom_estimate_x(e->origin_x, ua, -(float)gap)
            : e->origin_x * ((float)(cand - line_start) / (float)e->origin_rel);
        wlx_text_geom_set_origin(args, e,
            cand <= line_start ? 0 : cand - line_start, est,
            gap <= budget);
        // A stitched origin has measured up to the old one, past the offset;
        // an estimated one has measured nothing yet.
        wlx_text_geom_ensure_offset(args, e, offset_rel);
    } else if (offset_rel > e->origin_rel) {
        // Bounded distance probe first: measuring a budget of units only
        // to find the offset beyond them would be pure throwaway work.
        size_t dist = e->units + wlx_text_units_between(text, length,
            line_start + (e->units > 0 ? e->scan_rel : e->origin_rel),
            line_start + offset_rel, budget + 1 - (e->units < budget ? e->units : budget), NULL);
        if (dist <= budget) {
            wlx_text_geom_ensure_offset(args, e, offset_rel);
        }
        if (e->units == 0 || (size_t)e->unit_ends[e->units - 1] < offset_rel) {
            if (!e->complete && (e->units >= budget || dist > budget)) {
                // Far advance: anchor half a budget before the offset.
                float ua = wlx_text_geom_avg_advance(s, e, line_h);
                size_t cov_end = e->units > 0 ? e->scan_rel : e->origin_rel;
                float cov_right = e->units > 0
                    ? e->origin_x + e->advances[e->units - 1] : e->origin_x;
                size_t cand = wlx_text_geom_pick_origin(text, length, line_start,
                    line_start + offset_rel, line_start + cov_end,
                    budget / WLX_TEXT_GEOM_ANCHOR_HEADROOM_DIV, NULL, NULL);
                if (cand > line_start + e->origin_rel) {
                    size_t gap = wlx_text_units_between(text, length,
                        line_start + cov_end, cand, WLX_TEXT_GEOM_FAR_GAP_BUDGETS * budget, NULL);
                    float est = gap < WLX_TEXT_GEOM_FAR_GAP_BUDGETS * budget
                        ? wlx_text_geom_estimate_x(cov_right, ua, (float)gap)
                        // Past the probe cap the gap estimate counts bytes
                        // as units.
                        : wlx_text_geom_estimate_x(cov_right, ua,
                              (float)(cand - (line_start + cov_end)));
                    wlx_text_geom_set_origin(args, e, cand - line_start, est, false);
                    wlx_text_geom_ensure_offset(args, e, offset_rel);
                }
            }
        }
    }
    wlx_text_geom_note_avg(s, e);
}

// ----------------------------------------------------------------------------
// Consumer queries: the entry-level answers the editor's geometry
// consumers read instead of pattern-matching entry fields. Each keeps
// the measuring path as its miss fallback at the caller (false / NULL
// means the entry cannot answer).
// ----------------------------------------------------------------------------

// Whether a caret-x query may move the store's measure origin to answer it
// (ANCHORED: the caret the view follows) or must not (PASSIVE: the caret
// draw and other readers); the table below is the whole difference.
typedef enum { WLX_TEXT_X_PASSIVE, WLX_TEXT_X_ANCHORED } WLX_Text_X_Policy;

// Caret x in line-content space from a no-wrap entry, carrying the
// anchored/passive consumer split of the windowed origin. Returns
// false when the entry cannot answer and the caller must fall back to
// its storeless measure.
//
//   caret (rel) is...              anchored consumer   passive consumer
//   behind the measure origin      re-anchor, resolve  0 (off-view left)
//   at the origin                  origin_x            origin_x
//   in coverage, on a unit end     origin_x + advance  same (no measure)
//   in coverage, off a boundary    prefix measure      same
//   beyond coverage                extend/re-anchor,   pin to the
//                                  then resolve        coverage edge
//
// Passive extension is allowed only within the far-gap bound
// (WLX_TEXT_GEOM_FAR_GAP_BUDGETS budgets past the origin); farther
// carets pin without measuring, which is what keeps a caret parked
// off-view at zero steady-frame traffic. Anchored consumers may move
// a settled origin; the caret draw and other passive readers never do.
static WLX_EXTENSION_USED bool wlx_text_geom_x_at(const WLX_Text_Measure_Args *args,
    WLX_Text_Geom_Store *s, WLX_Text_Geom_Entry *e, size_t rel, WLX_Text_X_Policy policy,
    float *out_x)
{
    bool anchor = policy == WLX_TEXT_X_ANCHORED;
    if (anchor) {
        wlx_text_geom_ensure_caret(args, s, e, rel);
    } else if (rel < (size_t)e->origin_rel) {
        *out_x = 0.0f;
        return true;
    } else if (e->units == 0
        || rel - (size_t)e->origin_rel
            <= WLX_TEXT_GEOM_FAR_GAP_BUDGETS * (size_t)WLX_TEXT_LINE_MAX_UNITS) {
        // Extend within the current origin's budget only; a caret it
        // cannot reach (a byte gap no budget of units covers) pins to
        // the coverage edge below without measuring. An empty entry
        // still fills once - bounded, then cached - so a caret parked
        // off the vertical window keeps its zero-measure steady frames.
        wlx_text_geom_ensure_offset(args, e, rel);
    }
    if (rel == (size_t)e->origin_rel) { *out_x = e->origin_x; return true; }
    if (rel > (size_t)e->origin_rel && e->units > 0) {
        bool covered = (size_t)e->unit_ends[e->units - 1] >= rel;
        if (!covered && (!anchor || e->units >= (size_t)WLX_TEXT_LINE_MAX_UNITS)) {
            // Beyond coverage: at the per-record budget the origin
            // policy already re-anchored, so this is one window's
            // worth past the origin; a passive consumer pins here
            // unconditionally rather than measure per frame.
            *out_x = e->origin_x + e->advances[e->units - 1];
            return true;
        }
        if (covered || e->complete) {
            // A covered caret reads its stored advance, or off any
            // measured unit boundary (never the pin) the exact
            // origin-relative prefix, as does a caret inside a complete
            // line's separator (tab stops restart at the origin,
            // matching the drawn window).
            float x = 0.0f;
            if (wlx_text_record_x_at(args, e, wlx_text_geom_origin_abs(e),
                    e->line_start + rel, &x)) {
                *out_x = e->origin_x + x;
                return true;
            }
        }
    }
    return false;
}

// Produce one no-wrap record's fit outcome (visible range, measured
// width and height, unit count) from a retained entry's stored
// advances, with zero backend calls. Returns false when the entry
// cannot answer and the caller's measuring scan must take over.
//
// The origin policy runs first, so a line deeper than the unit budget
// re-enters at a measure origin near the view; the record then starts
// at that origin and its measured width is origin-relative. The fit
// walk repeats the measuring scan's decisions exactly - same
// wlx_text_fit_step, first unit always accepted, budget-capped - which
// is the replay-equals-scan invariant of docs/TEXT_PIPELINE_MAP.md.
static bool wlx_text_geom_replay_linear(const WLX_Text_Build_Inputs *inputs,
    WLX_Text_Geom_Entry *e, WLX_Text_Scan *scan)
{
    wlx_text_geom_window_linear(inputs, e);
    if (e->units == 0) return false;

    float fit_w = inputs->rect.w - e->origin_x;
    size_t fit = 0;
    while (fit < e->units) {
        if (fit >= (size_t)WLX_TEXT_LINE_MAX_UNITS) break;
        WLX_Text_Fit verdict = wlx_text_fit_step(e->advances[fit], fit_w, fit);
        if (verdict == WLX_TEXT_FIT_REJECT) break;
        fit++;
        if (verdict == WLX_TEXT_FIT_ACCEPT_END) break;
    }
    // Reject the replay when the walk ran out of stored units while
    // the line still fit: a complete line or a spent budget ends that
    // way legitimately, anything else is an under-measured entry (a
    // mid-extension allocation failure) the measuring scan must redo.
    if (fit == e->units && !e->complete
        && e->units < (size_t)WLX_TEXT_LINE_MAX_UNITS
        && e->advances[e->units - 1] <= fit_w) {
        return false;
    }

    *scan = (WLX_Text_Scan){
        .visible_start = e->line_start + e->origin_rel,
        .visible_end   = e->line_start + e->unit_ends[fit - 1],
        .measured_w    = e->advances[fit - 1],
        .measured_h    = e->heights[fit - 1],
        .units         = fit,
    };
    return true;
}

// Cuts a wrapped row at its latest break opportunity: the units stored
// past the memo are dropped and the next row opens at the memo, where they
// are re-measured. Returns the next row's start.
static size_t wlx_text_geom_cut_row(WLX_Text_Geom_Entry *e, const WLX_Text_Wrap_Break *wb,
    size_t row_first_unit, size_t line_start)
{
    size_t keep = row_first_unit + wb->memo_units;
    e->units = keep;
    size_t row_start = line_start + e->unit_ends[keep - 1];
#ifdef WLX_DEBUG
    assert(row_start == wb->memo_end && "wrap cut: row start off the memo");
#endif
    return row_start;
}

// Opens the entry's next wrapped row at its current unit count, growing
// the row table as needed; false on allocation failure.
static bool wlx_text_geom_open_row(WLX_Text_Geom_Entry *e)
{
    if (e->rows == e->row_cap) {
        size_t new_cap = e->row_cap == 0 ? 8 : e->row_cap * 2;
        WLX_HARD_ASSERT(new_cap <= SIZE_MAX / sizeof(uint32_t),
            "geom entry size overflow");
        uint32_t *grown = (uint32_t *)wlx_realloc(e->row_units, new_cap * sizeof(uint32_t));
        if (grown == NULL) return false;
        e->row_units = grown;
        e->row_cap = new_cap;
    }
    e->row_units[e->rows++] = (uint32_t)e->units;
    return true;
}

// Build a wrapped piece's full retained geometry in one pass: the same
// per-row growing-prefix scan the wrapped build runs, for every row of
// the hard line or of the piece of it the entry is for. Units arrive through
// wlx_text_unit_fetch (chunked advances batch or per-unit prefix
// measure, per backend capability, row-start measure base); a candidate
// that fits (or starts its row) is stored with its row-relative advance,
// and a rejected candidate is discarded together with the rest of its
// fetched batch and re-measured from the next row's start, exactly like
// the measuring scan; a fill the backend refuses (a cluster it cannot
// place) falls to per-unit prefix measures for the rest of that row, as
// the scan does, so the line is still retained. Returns false on
// allocation failure (the caller then falls back to the measuring
// build).
//
// A row keeps about as many units as the row before it, and the rest of a
// fill is measured for nothing. So a row asks for what the last one took and
// some more, not for a whole chunk. Shaping depends on the text that follows,
// so the last units of such a fill are not looked at; a row that reaches them
// starts over with a whole chunk and is measured in one run, as if it had
// asked for one at first. The rows are the same either way.
//
//   per piece, until its line's separator or its end:
//     row loop      [ row 0 ][ row 1 ][ row 2 ] ...
//       fetch loop    |batch of units|  (one chunked fill, or one
//                                       per-unit-measured unit)
//         unit loop     fit each unit: ACCEPT stores it with its
//                       row-relative advance; REJECT discards the
//                       batch remainder and opens the next row at
//                       that unit; CUT drops the stored units past
//                       the row's break memo and opens the next row
//                       at the memo
static bool wlx_text_geom_ensure_wrap(const WLX_Text_Build_Inputs *inputs,
    WLX_Text_Geom_Entry *e)
{
    if (e->complete) return true;
    const char *text = inputs->text;
    size_t length = inputs->length;
    size_t line_start = e->line_start;
    WLX_Text_Measure_Args margs = { inputs->ctx, inputs->text, inputs->length,
        inputs->style, inputs->tab_advance, inputs->line_h };

    e->units = 0;
    e->rows = 0;
    e->scan_rel = 0;
    e->first_tab_rel = UINT32_MAX;

    size_t ends[WLX_TEXT_ADVANCES_CHUNK];
    float advs[WLX_TEXT_ADVANCES_CHUNK];
    float heights[WLX_TEXT_ADVANCES_CHUNK];
    size_t first_tab = SIZE_MAX;

    size_t row_start = line_start;
    size_t row_ask = WLX_TEXT_ADVANCES_CHUNK;   // units the next row asks for at first
    for (;;) {
        if (row_start >= length || wlx_text_at_line_break(text, length, row_start)) break;
        if (!wlx_text_geom_open_row(e)) return false;

        size_t pos = row_start;
        size_t row_first_unit = e->units;
        size_t row_units_count = 0;
        float row_x = 0.0f;
        bool row_done = false;
        // As the measuring scan: a batch that cannot progress falls to
        // per-unit prefix measures for the rest of this row (sticky),
        // from the row start, so the stored row equals the scanned one.
        bool batch_row = true;
        size_t ask = row_ask;
        WLX_Text_Wrap_Break wb;
        wlx_text_wrap_break_reset(&wb, inputs);
        while (!row_done) {
            if (pos >= length || wlx_text_at_line_break(text, length, pos)) {
                row_start = length; // line text exhausted; outer loop ends
                break;
            }
            size_t n = wlx_text_unit_fetch(&margs, pos, row_start, row_x, ask, batch_row,
                ends, advs, heights, &first_tab);
            if (n == 0) {
                // Only a batch refuses: the per-unit arm always yields one
                // unit, so the row goes on per unit from here.
                assert(batch_row && "unit fetch: the per-unit arm refused a unit");
                batch_row = false;
                continue;
            }
            bool short_fill = ask < WLX_TEXT_ADVANCES_CHUNK && n == ask;
            size_t settled = short_fill ? n - WLX_TEXT_GEOM_ROW_ASK_EDGE : n;
            for (size_t i = 0; i < settled; i++) {
                WLX_Text_Fit fit = wlx_text_wrap_fit_step(&wb,
                    wlx_text_wrap_ws_at(text, length, pos), ends[i], advs[i],
                    heights[i], inputs->rect.w, row_units_count);
                if (fit == WLX_TEXT_FIT_CUT) {
                    row_start = wlx_text_geom_cut_row(e, &wb, row_first_unit, line_start);
                    row_done = true;
                    break;
                }
                if (fit == WLX_TEXT_FIT_REJECT) {
                    // Rejected: the unit belongs to the next row and will be
                    // re-measured from that row's start.
                    row_start = pos;
                    row_done = true;
                    break;
                }
                if (!wlx_text_geom_push_unit(e, (uint32_t)(ends[i] - line_start),
                        advs[i], heights[i]))
                    return false;
                pos = ends[i];
                row_units_count++;
                if (fit == WLX_TEXT_FIT_ACCEPT_END) {
                    row_start = pos;
                    row_done = true;
                    break;
                }
            }
            if (row_done) {
                size_t took = row_units_count + 1;   // up to the unit that ended the row
                row_ask = took + took / 16 + WLX_TEXT_GEOM_ROW_ASK_SPARE + WLX_TEXT_GEOM_ROW_ASK_EDGE;
                if (row_ask > WLX_TEXT_ADVANCES_CHUNK) row_ask = WLX_TEXT_ADVANCES_CHUNK;
            } else if (short_fill) {
                // A longer row than the last: over again from its start.
                ask = WLX_TEXT_ADVANCES_CHUNK;
                e->units = row_first_unit;
                row_units_count = 0;
                pos = row_start;
                row_x = 0.0f;
                wlx_text_wrap_break_reset(&wb, inputs);
            } else {
                row_x = advs[n - 1];
            }
        }
    }
    wlx_text_geom_first_tab_note(e, first_tab);
    e->scan_rel = e->units > 0 ? e->unit_ends[e->units - 1] : 0;
    e->complete = true;
    return true;
}

// Replay one wrapped row's scan outcome from a retained entry. The row is
// located by its byte start; a mid-line entry miss (evicted mid-stream)
// returns false and the caller's measuring scan takes over. overflowed
// reports a row another row of the same line follows, and ink_w its ink
// extent - the advance at its last non-whitespace unit, read back over
// the trailing whitespace the scan kept before a cut (the store's entries
// are built strict) - so the replayed record aligns exactly as the scanned
// one; the line's last row keeps its measured extent.
static bool wlx_text_geom_wrap_step(const WLX_Text_Build_Inputs *inputs,
    WLX_Text_Build_Cursor *cursor, size_t source_offset, WLX_Text_Scan *scan)
{
    size_t line_next = inputs->known_line_next;
    if (line_next <= source_offset || line_next > inputs->length) return false;

    WLX_Text_Geom_Entry *e = wlx_text_geom_find(inputs->geom, cursor->line_start, line_next);
    if (e == NULL) {
        if (source_offset != cursor->line_start) return false;
        e = wlx_text_geom_acquire(inputs->geom, source_offset, line_next);
        if (e == NULL) return false;
    }
    if (!e->complete && !wlx_text_geom_ensure_wrap(inputs, e)) {
        wlx_text_geom_drop(e);
        return false;
    }
    if (e->rows == 0 || e->units == 0) return false;

    size_t rel = source_offset - e->line_start;
    size_t row = SIZE_MAX;
    for (size_t r = 0; r < e->rows; r++) {
        size_t start_rel = r == 0 ? 0 : (size_t)e->unit_ends[e->row_units[r] - 1];
        if (start_rel == rel) { row = r; break; }
        if (start_rel > rel) break;
    }
    if (row == SIZE_MAX) return false;

    size_t lo = e->row_units[row];
    size_t hi = row + 1 < e->rows ? (size_t)e->row_units[row + 1] : e->units;
    if (hi <= lo) return false;

    bool row_continues = row + 1 < e->rows;
    float ink_w = e->advances[hi - 1];
    if (row_continues) {
        ink_w = 0.0f;
        for (size_t i = hi; i > lo; i--) {
            size_t unit_start_rel = i - 1 == lo ? rel : (size_t)e->unit_ends[i - 2];
            if (!wlx_text_wrap_ws_at(inputs->text, inputs->length,
                    e->line_start + unit_start_rel)) {
                ink_w = e->advances[i - 1];
                break;
            }
        }
    }
    *scan = (WLX_Text_Scan){
        .visible_start = source_offset,
        .visible_end   = e->line_start + e->unit_ends[hi - 1],
        .measured_w    = e->advances[hi - 1],
        .measured_h    = e->heights[hi - 1],
        .units         = hi - lo,
        .ink_w         = ink_w,
        .overflowed    = row_continues,
    };
    // Backfill the build cursor's first-tab fact, but only as far as
    // the replayed range would itself have discovered it: later prefix
    // prechecks see the same overestimate-safe fact the measuring scan
    // would have produced, so the replay changes no downstream result.
    size_t replayed_first_tab = wlx_text_geom_first_tab_abs(e);
    if (cursor->line_first_tab == SIZE_MAX
        && wlx_text_pen_has_tab(replayed_first_tab,
            e->line_start + (size_t)e->unit_ends[hi - 1])) {
        cursor->line_first_tab = replayed_first_tab;
    }
    return true;
}

// ----------------------------------------------------------------------------
// T6 Build kernel
//
// One line record per step by greedy fitting: the display-text probe and the
// unit walk, the record tail, and the line array builds.
// ----------------------------------------------------------------------------

// The measuring walk: one fetch-and-fit loop over the unit fetch, the
// producer of last resort. Batching is gated on editor-mode scans
// (truncate_continue), never on backend capability alone, so non-editor
// builds stay per-unit and byte-identical whatever the backend provides.
// A batch that cannot progress falls to per-unit for the rest of this
// record (sticky), still measuring whole prefixes from source_offset; a
// fit overflow ends the record outright, never switches modes. Returns
// whether a unit was accepted.
static bool wlx_text_scan_walk(const WLX_Text_Build_Inputs *inputs,
    WLX_Text_Build_Cursor *cursor, size_t source_offset, WLX_Text_Scan *scan)
{
    const char *text = inputs->text ? inputs->text : "";
    size_t length = inputs->length;
    *scan = (WLX_Text_Scan){
        .visible_start = source_offset,
        .visible_end   = source_offset,
        .measured_h    = inputs->line_h,
    };
    bool have_line = false;

    // Wrapped rows: the break state of the row being scanned, whose memo
    // a cut rewinds to and whose content advance is the row's ink extent.
    WLX_Text_Wrap_Break wb;
    wlx_text_wrap_break_reset(&wb, inputs);
    WLX_Text_Measure_Args margs = wlx_text_measure_args(inputs);
    margs.text = text;
    // Budget descriptor, resolved once: the units that count beside this
    // record's own, and the cap. Display and field builds share one budget
    // over the whole text, an unwrapped editor record has its own, and a
    // wrapped editor piece has none.
    bool editor = wlx_text_mode_editor(inputs->mode);
    size_t budget_before = editor ? 0 : cursor->text_unit_count;
    size_t budget_cap = inputs->mode == WLX_TEXT_BUILD_EDITOR_WRAP ? SIZE_MAX
        : editor ? (size_t)WLX_TEXT_LINE_MAX_UNITS : inputs->text_unit_cap;
    bool batch_rec = editor && inputs->ctx != NULL
        && inputs->ctx->backend.measure_text_advances != NULL;
    size_t scan_pos = source_offset;
    size_t sep_end = 0;
    while (scan_pos < length) {
        if (wlx_text_newline_at(text, length, scan_pos, &sep_end)) break;
        size_t units_used = budget_before + scan->units;
        if (units_used >= budget_cap) break;

        size_t ends[WLX_TEXT_ADVANCES_CHUNK];
        float advs[WLX_TEXT_ADVANCES_CHUNK];
        float heights[WLX_TEXT_ADVANCES_CHUNK];
        size_t n = wlx_text_unit_fetch(&margs, scan_pos, source_offset,
            scan->measured_w, budget_cap - units_used, batch_rec, ends, advs,
            heights, &cursor->line_first_tab);
        if (n == 0) { batch_rec = false; continue; }
        bool overflow = false;
        for (size_t i = 0; i < n; i++) {
            WLX_Text_Fit fit = wlx_text_mode_wraps(inputs->mode)
                ? wlx_text_wrap_fit_step(&wb, wlx_text_wrap_ws_at(text, length, scan_pos),
                    ends[i], advs[i], heights[i], inputs->rect.w, scan->units)
                : wlx_text_fit_step(advs[i], inputs->rect.w, scan->units);
            if (fit == WLX_TEXT_FIT_CUT) {
                // Rewind the row to its latest break opportunity; the units
                // past it are re-fetched from the next row's start.
                scan->visible_end = wb.memo_end;
                scan->measured_w = wb.memo_adv;
                scan->measured_h = wb.memo_h;
                scan->units = wb.memo_units;
                scan_pos = wb.memo_end;
                scan->cut = true;
                overflow = true;
                break;
            }
            if (fit == WLX_TEXT_FIT_REJECT) { overflow = true; break; }
            scan->visible_end = ends[i];
            scan->measured_w = advs[i];
            scan->measured_h = heights[i];
            have_line = true;
            scan_pos = ends[i];
            scan->units++;
            if (fit == WLX_TEXT_FIT_ACCEPT_END) { overflow = true; break; }
        }
        if (overflow) { scan->overflowed = wlx_text_mode_wraps(inputs->mode); break; }
    }
    if (wlx_text_mode_wraps(inputs->mode)) scan->ink_w = scan->cut ? wb.memo_content_adv : wb.content_adv;
    return have_line;
}

// One display-text probe: prefix measures from the record's first byte,
// the latest prefix known to fit, the latest measure taken, and the
// whitespace marks of the fitting units the wrapped-row rule reads.
typedef struct {
    const WLX_Text_Measure_Args *m;
    size_t start;              // the record's first byte, the measure origin
    size_t fit_units;          // units known to fit
    size_t fit_end;            // end of the last fitting unit (start = none)
    float  fit_w, fit_h;       // its prefix measure
    size_t last_end;           // the latest prefix measured (start = none)
    float  last_w, last_h;
    size_t ws_units, ws_end;   // the latest fitting whitespace unit: the break memo (0 = none)
    size_t memo_ink_units, memo_ink_end; // the latest non-whitespace unit before it
    size_t ink_units, ink_end; // the latest fitting non-whitespace unit
} WLX_Text_Probe;

// The prefix [start, end), reusing the fitting prefix or the latest one.
static bool wlx_text_probe_at(WLX_Text_Probe *p, size_t end, float *w, float *h) {
    if (end > p->start && end == p->fit_end) { *w = p->fit_w; *h = p->fit_h; return true; }
    if (end > p->start && end == p->last_end) { *w = p->last_w; *h = p->last_h; return true; }
    if (!wlx_text_measure_prefix_tabs_known(p->m, p->start, end, false, w, h)) return false;
    p->last_end = end; p->last_w = *w; p->last_h = *h;
    return true;
}

// The ink extent through `units` units ending at end: 0 for none.
static bool wlx_text_probe_ink(WLX_Text_Probe *p, size_t units, size_t end, float *ink) {
    *ink = 0.0f;
    if (units == 0) return true;
    float h = 0.0f;
    return wlx_text_probe_at(p, end, ink, &h);
}

// Take the first count units of a stretch starting at from as fitting,
// marking whitespace as the walk's break state would: a whitespace unit
// becomes the memo (with the ink extent before it), any other unit
// extends the ink.
static void wlx_text_probe_take(WLX_Text_Probe *p, size_t from, const size_t *ends, size_t count) {
    for (size_t j = 0; j < count; j++) {
        size_t unit_start = j == 0 ? from : ends[j - 1];
        size_t units = p->fit_units + j + 1;
        if (wlx_text_wrap_ws_at(p->m->text, p->m->length, unit_start)) {
            p->ws_units = units;
            p->ws_end = ends[j];
            p->memo_ink_units = p->ink_units;
            p->memo_ink_end = p->ink_end;
        } else {
            p->ink_units = units;
            p->ink_end = ends[j];
        }
    }
    p->fit_units += count;
}

// A display wrap that overflowed at whitespace: the whitespace run hangs on
// the row it follows, measured past the width, and a non-whitespace unit
// before the line end rejects the overflow. False when a tab or a failed
// measure declines the probe.
static bool wlx_text_probe_hang(WLX_Text_Probe *p, size_t over_end, size_t budget,
    WLX_Text_Scan *r)
{
    const char *text = p->m->text;
    size_t length = p->m->length;
    size_t sep_end = 0;
    size_t run_end = over_end, run_units = p->fit_units + 1;
    bool rejected = false;
    while (run_end < length && run_units < budget
        && !wlx_text_newline_at(text, length, run_end, &sep_end)) {
        if (!wlx_text_wrap_ws_at(text, length, run_end)) { rejected = true; break; }
        if (text[run_end] == '\t') return false;
        run_end = wlx_text_unit_next(text, length, run_end);
        run_units++;
    }
    if (!wlx_text_probe_at(p, run_end, &r->measured_w, &r->measured_h)) return false;
    r->visible_end = run_end;
    r->units = run_units;
    r->overflowed = rejected;
    return true;
}

// The display-text probe: the measuring walk's record for builds outside
// the editor, from a few prefix measures instead of one per unit. While
// the prefixes grow (wlx_text_prefixes_grow), the units that fit are a
// prefix of the record: a stretch whose last prefix fits is taken whole
// (a record that fits costs one measure), and the stretch that overflows
// is bisected for the last unit that fits. The fit rule then decides:
//   - every unit fits: the record is the whole stretch;
//   - the first unit does not: it ends the record alone;
//   - no wrap: the record ends at the last unit that fits;
//   - wrap, and the first unit past the width is whitespace that hangs:
//     the whitespace run joins the row, walked without measuring;
//   - wrap otherwise: the row cuts at its latest fitting whitespace, or
//     ends at the last unit that fits when there is none.
// The ink extent is the prefix at the latest non-whitespace unit of the
// row (before the memo, for a cut). The walk's tab bookkeeping is not
// reproduced, so a tab declines the probe, as does a failed measure;
// wlx_text_scan_walk then takes the record. Answers field for field what
// the walk would, which tests/test_text_probe.c holds it to.
static bool wlx_text_scan_probe(const WLX_Text_Build_Inputs *inputs,
    const WLX_Text_Measure_Args *m, size_t source_offset, size_t budget,
    WLX_Text_Scan *scan, bool *out_have_line)
{
    const char *text = m->text;
    size_t length = m->length;
    float fit_w = inputs->rect.w;
    WLX_Text_Probe p = {
        .m = m, .start = source_offset, .fit_end = source_offset,
        .last_end = source_offset, .fit_h = inputs->line_h,
    };
    size_t ends[WLX_TEXT_PROBE_CHUNK];
    size_t pos = source_offset;
    size_t sep_end = 0;
    size_t over_start = source_offset, over_end = source_offset;   // the first unit past the width
    bool overflow = false;
    for (;;) {
        size_t from = pos;
        size_t n = 0;
        while (n < WLX_TEXT_PROBE_CHUNK && p.fit_units + n < budget && pos < length
            && !wlx_text_newline_at(text, length, pos, &sep_end)) {
            if (text[pos] == '\t') return false;
            pos = wlx_text_unit_next(text, length, pos);
            ends[n++] = pos;
        }
        if (n == 0) break;
        float w = 0.0f, h = 0.0f;
        if (!wlx_text_probe_at(&p, ends[n - 1], &w, &h)) return false;
        if (w <= fit_w) {
            wlx_text_probe_take(&p, from, ends, n);
            p.fit_end = ends[n - 1];
            p.fit_w = w;
            p.fit_h = h;
            continue;
        }
        size_t lo = 0, hi = n - 1;   // units of the stretch that fit
        while (lo < hi) {
            size_t mid = lo + (hi - lo + 1) / 2;
            if (!wlx_text_probe_at(&p, ends[mid - 1], &w, &h)) return false;
            if (w <= fit_w) {
                lo = mid;
                p.fit_end = ends[mid - 1];
                p.fit_w = w;
                p.fit_h = h;
            } else {
                hi = mid - 1;
            }
        }
        wlx_text_probe_take(&p, from, ends, lo);
        over_start = lo == 0 ? from : ends[lo - 1];
        over_end = ends[lo];
        overflow = true;
        break;
    }

    WLX_Text_Scan r = *scan;
    r.overflowed = overflow && wlx_text_mode_wraps(inputs->mode);
    size_t ink_units = p.ink_units, ink_end = p.ink_end;
    if (!overflow) {
        if (p.fit_units == 0) { *out_have_line = false; return true; }
        r.visible_end = p.fit_end;
        r.measured_w = p.fit_w;
        r.measured_h = p.fit_h;
        r.units = p.fit_units;
    } else if (p.fit_units == 0) {
        if (!wlx_text_probe_at(&p, over_end, &r.measured_w, &r.measured_h)) return false;
        r.visible_end = over_end;
        r.units = 1;
        if (!wlx_text_wrap_ws_at(text, length, over_start)) { ink_units = 1; ink_end = over_end; }
    } else if (wlx_text_mode_wraps(inputs->mode) && !wlx_text_mode_strict_ws(inputs->mode)
        && wlx_text_wrap_ws_at(text, length, over_start)) {
        if (!wlx_text_probe_hang(&p, over_end, budget, &r)) return false;
    } else if (wlx_text_mode_wraps(inputs->mode) && p.ws_units > 0) {
        if (!wlx_text_probe_at(&p, p.ws_end, &r.measured_w, &r.measured_h)) return false;
        r.visible_end = p.ws_end;
        r.units = p.ws_units;
        r.cut = true;
        ink_units = p.memo_ink_units;
        ink_end = p.memo_ink_end;
    } else {
        r.visible_end = p.fit_end;
        r.measured_w = p.fit_w;
        r.measured_h = p.fit_h;
        r.units = p.fit_units;
    }
    if (wlx_text_mode_wraps(inputs->mode) && !wlx_text_probe_ink(&p, ink_units, ink_end, &r.ink_w)) return false;
    *scan = r;
    *out_have_line = true;
    return true;
}

// The measuring scan: the display-text probe for builds outside the
// editor whose prefixes grow, the unit walk for the editor's builds and
// every record the probe declines. Returns whether a unit was accepted.
static bool wlx_text_scan_measure(const WLX_Text_Build_Inputs *inputs,
    WLX_Text_Build_Cursor *cursor, size_t source_offset, WLX_Text_Scan *scan)
{
    WLX_Text_Measure_Args margs = wlx_text_measure_args(inputs);
    margs.text = inputs->text ? inputs->text : "";
    if (!wlx_text_mode_editor(inputs->mode) && wlx_text_prefixes_grow(&margs)) {
        size_t used = cursor->text_unit_count;
        size_t budget = used < inputs->text_unit_cap ? inputs->text_unit_cap - used : 0;
        *scan = (WLX_Text_Scan){
            .visible_start = source_offset,
            .visible_end   = source_offset,
            .measured_h    = inputs->line_h,
        };
        bool have_line = false;
        if (wlx_text_scan_probe(inputs, &margs, source_offset, budget, scan, &have_line))
            return have_line;
    }
    return wlx_text_scan_walk(inputs, cursor, source_offset, scan);
}

// An empty record at source_offset: the caret-addressable record after a
// final separator (separator_end == source_offset), or a blank line
// ending in the separator [source_offset, separator_end).
static void wlx_text_empty_record(const WLX_Text_Build_Inputs *inputs,
    WLX_Text_Line_Record *line, size_t source_offset, size_t separator_end,
    bool ended_by_newline)
{
    wlx_text_line_record_from_range(line, (WLX_Text_Line_Record_Opt){
        .source_start     = source_offset,
        .visible_start    = source_offset,
        .visible_end      = source_offset,
        .separator_start  = source_offset,
        .separator_end    = separator_end,
        .measured_h       = inputs->line_h,
        .line_h           = inputs->line_h,
        .ended_by_newline = ended_by_newline,
    });
}

// Where a scanned record ends after its visible range.
typedef struct {
    size_t separator_start;
    size_t separator_end;
    bool   ended_by_newline;
    bool   skip_to_eof;   // no separator follows the skipped tail: the record runs to the text end
} WLX_Text_Record_Tail;

// The record's separator: a newline at visible_end, else - for a truncated
// record, whose tail is skipped - the newline that ends the invisible tail,
// found without measuring; the record keeps the full source range, so
// offset math over the tail stays well-defined. A caller-supplied
// next-line-start hint replaces the newline scan; the separator sits
// immediately before that start (CRLF two bytes, LF/CR one, none on the
// final line). A measuring scan that stopped at a separator stopped at
// visible_end, so the first check finds it.
static WLX_Text_Record_Tail wlx_text_record_tail(const WLX_Text_Build_Inputs *inputs,
    size_t visible_end, bool skip_tail)
{
    const char *text = inputs->text ? inputs->text : "";
    size_t length = inputs->length;
    WLX_Text_Record_Tail t = { .separator_start = visible_end, .separator_end = visible_end };
    size_t separator_after = 0;
    if (wlx_text_newline_at(text, length, visible_end, &separator_after)) {
        t.ended_by_newline = true;
        t.separator_end = separator_after;
        return t;
    }
    if (!skip_tail) return t;
    size_t tail = visible_end;
    bool have_tail = false;
    size_t hint = inputs->known_line_next;
    if (hint > visible_end && hint <= length) {
        size_t sep_start = hint;
        if (!wlx_text_separator_before(text, length, hint, &sep_start))
            sep_start = hint;
        if (sep_start >= visible_end) {
            tail = sep_start;
            have_tail = true;
        }
    }
    if (!have_tail) {
        while (tail < length && !wlx_text_newline_at(text, length, tail, &separator_after)) tail++;
    }
    if (tail < length && wlx_text_newline_at(text, length, tail, &separator_after)) {
        t.ended_by_newline = true;
        t.separator_start = tail;
        t.separator_end = separator_after;
    } else {
        t.separator_start = length;
        t.separator_end = length;
        t.skip_to_eof = true;
    }
    return t;
}

// ----------------------------------------------------------------------------
// The build kernel. One step produces one line record by greedy fitting
// over cumulative unit advances drawn from one of three sources - the
// retained-store replay, the backend's batched advances callback, or the
// per-unit prefix measure - all sharing wlx_text_fit_step (and, for
// wrapped rows, the word-boundary rule of wlx_text_wrap_fit_step) so
// replayed and measured builds make identical fit decisions.
// ----------------------------------------------------------------------------

// Retained geometry replay: the editor's per-line store answers the
// scan without backend measures when it holds this line at the needed
// reach; misses and extensions measure through the scan below and
// land in the store for the frames that follow. The separator and
// tail-skip logic after the scan is shared by every producer.
static bool wlx_text_build_scan(const WLX_Text_Build_Inputs *inputs,
    WLX_Text_Build_Cursor *cursor, size_t source_offset, WLX_Text_Scan *scan)
{
    size_t length = inputs->length;
    bool have_line = false;
    if (inputs->geom != NULL && wlx_text_mode_editor(inputs->mode) && length > 0) {
        if (!wlx_text_mode_wraps(inputs->mode)) {
            if (inputs->known_line_next > source_offset
                && inputs->known_line_next <= length) {
#ifdef WLX_DEBUG
                assert(wlx_text_hard_line_start_at(inputs->text ? inputs->text : "", length, source_offset)
                    && "geom store: no-wrap records must start at hard line starts");
#endif
                WLX_Text_Geom_Entry *ge = wlx_text_geom_acquire(inputs->geom,
                    source_offset, inputs->known_line_next);
                if (ge != NULL) {
                    have_line = wlx_text_geom_replay_linear(inputs, ge, scan);
                    if (!have_line) wlx_text_geom_drop(ge);
                }
            }
        } else {
            have_line = wlx_text_geom_wrap_step(inputs, cursor, source_offset, scan);
        }
    }
    if (!have_line) have_line = wlx_text_scan_measure(inputs, cursor, source_offset, scan);
    return have_line;
}

// Produce the next line record at source_offset (a hard line start or
// a wrap/truncation continuation) and report where the following
// record begins. Advance sources are tried in order: retained-store
// replay when the inputs carry the editor's store, else the measuring
// fetch - batched or per-unit arm, gated so non-editor builds never
// batch; the separator / truncated-tail epilogue is shared by every
// outcome. trailing_empty_line appends the
// caret-addressable empty record after a final separator. See the
// build-step diagram in docs/LINE_RUN_MODEL.md section 5.
static WLX_Text_Build_Step wlx_text_build_step(const WLX_Text_Build_Inputs *inputs,
    WLX_Text_Build_Cursor *cursor, size_t source_offset, bool trailing_empty_line)
{
    WLX_Text_Build_Step step = {0};

    if (inputs == NULL || cursor == NULL) return step;

    const char *text = inputs->text ? inputs->text : "";
    size_t length = inputs->length;

    // A hard line starts here: so does its stored entry, and the first-tab
    // fact the growing-prefix measures below test against is open again.
    if (wlx_text_hard_line_start_at(text, length, source_offset)) {
        cursor->line_first_tab = SIZE_MAX;
        cursor->line_start = source_offset;
    }

    if (trailing_empty_line) {
        if (source_offset > length) return step;
        wlx_text_empty_record(inputs, &step.line, source_offset, source_offset, false);
        step.next_offset = source_offset;
        step.append_trailing_empty_line = false;
        step.produced = true;
        return step;
    }

    if (source_offset >= length) return step;

    size_t separator_end = 0;
    if (wlx_text_newline_at(text, length, source_offset, &separator_end)) {
        if (source_offset > length || separator_end > length) return step;
        wlx_text_empty_record(inputs, &step.line, source_offset, separator_end, true);
        step.next_offset = separator_end;
        step.append_trailing_empty_line = (separator_end == length);
        step.produced = true;
        return step;
    }

    bool truncate_continue = inputs->mode == WLX_TEXT_BUILD_EDITOR_LINE;

    WLX_Text_Scan scan;
    bool have_line = wlx_text_build_scan(inputs, cursor, source_offset, &scan);
    size_t visible_end = scan.visible_end;

    if (!have_line) return step;
    if (scan.units == 0 && visible_end > source_offset) return step;

    WLX_Text_Record_Tail tail = wlx_text_record_tail(inputs, visible_end, truncate_continue);

    cursor->text_unit_count += scan.units;

    wlx_text_line_record_from_range(&step.line, (WLX_Text_Line_Record_Opt){
        .source_start     = source_offset,
        .visible_start    = scan.visible_start,
        .visible_end      = visible_end,
        .separator_start  = tail.separator_start,
        .separator_end    = tail.separator_end,
        .measured_w       = scan.measured_w,
        .measured_h       = scan.measured_h,
        .line_h           = inputs->line_h,
        .ended_by_newline = tail.ended_by_newline,
    });
    step.line.entry_start = cursor->line_start;
    step.line.entry_next = inputs->known_line_next;

    step.next_offset = tail.ended_by_newline ? tail.separator_end : visible_end;
    if (tail.skip_to_eof) {
        step.line.source_end = length;
        step.next_offset = length;
    }
    // A wrap-ended row - one that overflowed and whose hard line goes on
    // in the next row - aligns and clips by its ink extent: the trailing
    // whitespace it keeps, before a cut or hanging in a display build,
    // stays out of advance_w. Every other row keeps advance_w equal to
    // measured_w.
    if (wlx_text_mode_wraps(inputs->mode) && scan.overflowed && !tail.ended_by_newline
        && step.next_offset == visible_end && visible_end < length) {
        step.line.advance_w = scan.ink_w;
#ifdef WLX_DEBUG
        assert(scan.ink_w <= scan.measured_w && "wrap: ink extent past the measured extent");
        assert((!scan.cut || wlx_text_wrap_ws_at(text, length,
                    wlx_text_unit_prev(text, length, visible_end)))
            && "wrap cut: row does not end after whitespace");
        assert((!wlx_text_mode_strict_ws(inputs->mode) || scan.units == 1
                || scan.measured_w <= inputs->rect.w)
            && "strict wrap: whitespace hangs past the width");
#endif
    }
    step.append_trailing_empty_line = tail.ended_by_newline && step.next_offset == length;
    step.stop_after_line = !wlx_text_mode_wraps(inputs->mode) && !tail.ended_by_newline && step.next_offset < length;
    step.produced = true;
    return step;
}

// Build line records starting at start_offset, which must be a hard line
// start (offset 0 or the end of a newline separator). The produced records
// match the corresponding tail of a full build over the same inputs.
static size_t wlx_text_build_lines_from(const WLX_Text_Build_Inputs *inputs, WLX_Text_Build_Cursor *cursor,
    size_t start_offset, WLX_Text_Line_Record *lines, size_t line_cap) {
    if (inputs == NULL || cursor == NULL || lines == NULL || line_cap == 0) return 0;

#ifdef WLX_DEBUG
    assert(wlx_text_hard_line_start_at(inputs->text, inputs->length, start_offset));
#endif

    size_t line_count = 0;
    size_t line_offset = start_offset;
    // A start at end-of-text after a final separator is the trailing empty
    // line; a full build reaches it with the append flag already set.
    bool append_trailing_empty_line = start_offset == inputs->length && inputs->length > 0
        && wlx_text_hard_line_start_at(inputs->text, inputs->length, start_offset);

    while (line_count < line_cap) {
        WLX_Text_Build_Step step = wlx_text_build_step(inputs, cursor, line_offset, append_trailing_empty_line);
        if (!step.produced) break;
        lines[line_count++] = step.line;
        line_offset = step.next_offset;
        append_trailing_empty_line = step.append_trailing_empty_line;
        if (step.stop_after_line) break;
    }

    return line_count;
}

static size_t wlx_text_build_lines(const WLX_Text_Build_Inputs *inputs, WLX_Text_Build_Cursor *cursor,
    WLX_Text_Line_Record *lines, size_t line_cap) {
    return wlx_text_build_lines_from(inputs, cursor, 0, lines, line_cap);
}

// ----------------------------------------------------------------------------
// T7 Record consumers
//
// Answers read from built records: the caret's row and clamps, the cursor
// position, the offset at a point, word bounds, the editor's line lookups and
// a range's extents.
// ----------------------------------------------------------------------------

// The caret rule at a soft-wrap break, one rule for every wrapped text
// widget: a break offset belongs to the row it starts, so a caret sent to a
// row's start is drawn on that row (the other way round, a caret at column
// 0 could never move down past a break). A row ended by a newline owns the
// caret up to, not past, its separator; the text's last row also owns the
// end of the text. `length` is the text's length.
static inline bool wlx_text_caret_on_row(const WLX_Text_Line_Record *rec, size_t caret, size_t length) {
    if (caret < rec->source_start) return false;
    if (rec->ended_by_newline) return caret < rec->separator_end;
    if (rec->source_end >= length) return caret <= rec->source_end;
    return caret < rec->visible_end;
}

// The last caret position on a row, where END and a click past its last
// glyph land: its cursor end, or one text unit before it when that is a
// soft break, which belongs to the next row.
static inline size_t wlx_text_row_last_caret(const char *text, size_t length,
    const WLX_Text_Line_Record *rec)
{
    size_t end = rec->cursor_end;
    if (end > rec->cursor_start && !wlx_text_caret_on_row(rec, end, length))
        end = wlx_text_unit_prev(text, length, end);
    return end;
}

// An offset resolved on a row (a hit, a vertical-motion target) kept on that
// row, so the caret is drawn where it was sent.
static inline size_t wlx_text_row_caret_clamp(const char *text, size_t length,
    const WLX_Text_Line_Record *rec, size_t off)
{
    size_t last = wlx_text_row_last_caret(text, length, rec);
    if (off > last) off = last;
    if (off < rec->cursor_start) off = rec->cursor_start;
    return off;
}

// Caret x,y for cursor_offset from prepared records: the record whose
// cursor range owns the offset gives y, and a prefix measure
// [visible_start, offset) gives x; offsets at or past visible_end (a
// truncated tail) pin to the line's measured right edge. An offset no
// record owns falls back to the last line's end; empty line_count
// answers the rect corner. Returns false only on a NULL record array.
static bool wlx_text_resolve_cursor_from_lines(WLX_Context *ctx, WLX_Rect rect, const char *text, size_t length,
    WLX_Text_Style style, const WLX_Text_Line_Record *lines, size_t line_count, size_t cursor_offset,
    float *out_x, float *out_y) {

    if (lines == NULL && line_count > 0) return false;

    if (line_count == 0) {
        if (out_x) *out_x = rect.x;
        if (out_y) *out_y = rect.y;
        return true;
    }

    WLX_Text_Measure_Args m = { ctx, text, length, style, 0.0f, 0.0f };
    for (size_t i = 0; i < line_count; i++) {
        const WLX_Text_Line_Record *line = &lines[i];
        if (wlx_text_caret_on_row(line, cursor_offset, length)) {
            float prefix_w = 0.0f;
            if (!line->empty_visual) {
                if (cursor_offset >= line->visible_end) {
                    prefix_w = line->measured_w;
                } else if (!wlx_text_record_x_at(&m, NULL, line->visible_start, cursor_offset, &prefix_w)) {
                    prefix_w = 0.0f;
                }
            }

            if (out_x) *out_x = line->origin_x + prefix_w;
            if (out_y) *out_y = line->origin_y;
            return true;
        }
    }

    const WLX_Text_Line_Record *last_line = &lines[line_count - 1];
    if (out_x) *out_x = last_line->origin_x + last_line->measured_w;
    if (out_y) *out_y = last_line->origin_y;
    return true;
}

// Map a point to the nearest cursor offset in already-prepared lines: pick
// the visual line whose vertical band contains py (clamped to the first/last
// line), then walk its unit boundaries (wlx_text_record_offset_at_x) and
// choose the boundary nearest px (midpoint rule). Inverse of
// wlx_text_resolve_cursor_from_lines, built on the same line records.
static size_t wlx_text_offset_at_point_from_lines(WLX_Context *ctx, const char *text, size_t length,
    WLX_Text_Style style, const WLX_Text_Line_Record *lines, size_t line_count, float px, float py)
{
    if (text == NULL || length == 0 || lines == NULL || line_count == 0) return 0;

    const WLX_Text_Line_Record *line = &lines[line_count - 1];
    for (size_t i = 0; i < line_count; i++) {
        if (py < lines[i].origin_y + lines[i].line_h) {
            line = &lines[i];
            break;
        }
    }

    if (line->empty_visual) return line->cursor_start;

    WLX_Text_Measure_Args m = { ctx, text, length, style, 0.0f, 0.0f };
    return wlx_text_row_caret_clamp(text, length, line,
        wlx_text_record_offset_at_x(&m, line, line->origin_x, px));
}

// Word range around a byte offset: the run of word bytes containing it, or
// the run of separators when the offset sits between words (mirrors common
// double-click behaviour). The byte runs are UTF-8 safe because the
// separators are ASCII; each end is then rounded up to a unit boundary, so
// a space carrying a combining mark goes with the separators and never
// splits.
static void wlx_text_word_bounds(const char *text, size_t length, size_t offset,
    size_t *out_start, size_t *out_end)
{
    if (length == 0) {
        if (out_start) *out_start = 0;
        if (out_end) *out_end = 0;
        return;
    }
    if (offset >= length) offset = length - 1;
    // Back off continuation bytes so the class test reads a lead/ASCII byte.
    offset = wlx_utf8_floor(text, offset);

    bool sep_class = wlx_utf8_is_word_separator(text[offset]);
    size_t start = offset;
    size_t end = offset;
    while (start > 0 && wlx_utf8_is_word_separator(text[start - 1]) == sep_class) start--;
    while (end < length && wlx_utf8_is_word_separator(text[end]) == sep_class) end++;
    start = wlx_text_unit_ceil(text, length, start);
    end = wlx_text_unit_ceil(text, length, end);
    if (out_start) *out_start = start;
    if (out_end) *out_end = end;
}

// Document line holding a byte offset: binary search over the hard line
// starts. An offset inside a separator belongs to the line the separator
// ends.
static WLX_EXTENSION_USED size_t wlx_line_index_line_of(const WLX_Line_Index *idx, size_t offset) {
    if (idx->count == 0) return 0;
    size_t lo = 0, hi = idx->count - 1;
    while (lo < hi) {
        size_t mid = lo + (hi - lo + 1) / 2;
        if (idx->offsets[mid] <= offset) lo = mid; else hi = mid - 1;
    }
    return lo;
}

// One past a line's text and separator: the next hard line start, or the
// document end for the last line. The line-next key every retained-entry
// lookup and record build derives from the index.
static inline size_t wlx_line_index_next(const WLX_Line_Index *idx,
    size_t line, size_t len)
{
    return line + 1 < idx->count ? idx->offsets[line + 1] : len;
}

// Resolve the byte range [lo, hi) of one visible record to x extents from
// the record's origin. geom is the editor's retained-geometry hook: with the
// record's entry in it, edges on measured unit boundaries resolve from the
// stored advances; otherwise (and always for the inputbox, which passes
// NULL) the prefixes measure. Returns false when the range has no width on
// this record or cannot be measured.
static bool wlx_text_range_extents(const WLX_Text_Measure_Args *m,
    WLX_Text_Geom_Store *geom, const WLX_Text_Line_Record *line, size_t lo, size_t hi,
    float *out_x0, float *out_x1)
{
    float lead_w = 0.0f, hi_w = 0.0f;
    bool replayed = false;
    if (geom != NULL && !line->empty_visual) {
        WLX_Text_Geom_Entry *e = wlx_text_geom_of_record(geom, line);
        // Both edges from the store, or both measured below.
        replayed = e != NULL && e->units > 0
            && wlx_text_record_x_at(NULL, e, line->visible_start, lo, &lead_w)
            && wlx_text_record_x_at(NULL, e, line->visible_start, hi, &hi_w);
    }
    if (!replayed) {
        if (!wlx_text_record_x_at(m, NULL, line->visible_start, lo, &lead_w)) lead_w = 0.0f;
        if (!wlx_text_record_x_at(m, NULL, line->visible_start, hi, &hi_w)) return false;
    }
    if (hi_w - lead_w <= 0.0f) return false;
    *out_x0 = lead_w;
    *out_x1 = hi_w;
    return true;
}

// ----------------------------------------------------------------------------
// T8 Emission
//
// Aligning records in a rect, emitting their draw commands, the scissor
// decision, and the prepare entry and fitted draws the widgets call.
// ----------------------------------------------------------------------------

// ----------------------------------------------------------------------------
// Alignment, emission, and the from-lines geometry consumers. Everything
// from here answers from the record arrays the build produced: caret
// position, hit testing, selection spans, word bounds, and the one draw
// call per visible line. Geometry always derives from line records,
// never from a second line-breaking pass.
// ----------------------------------------------------------------------------
static void wlx_text_align_lines(WLX_Rect rect, WLX_Align align, float line_h,
    WLX_Vertical_Metric vmetric, int font_size,
    WLX_Text_Line_Record *lines, size_t line_count) {

    if (lines == NULL || line_count == 0) return;

    float vmetric_h = (vmetric == WLX_VMETRIC_FONT_SIZE && font_size > 0)
        ? (float)font_size
        : line_h;

    float total_h = (float)line_count * vmetric_h;
    WLX_Rect vert = wlx_align_rect(rect, -1, total_h, align);
    float line_y = vert.y;

    for (size_t line_index = 0; line_index < line_count; line_index++) {
        WLX_Rect line_rect = { rect.x, line_y, rect.w, vmetric_h };
        WLX_Rect aligned = wlx_align_rect(line_rect, lines[line_index].advance_w, vmetric_h, align);
        lines[line_index].origin_x = aligned.x;
        lines[line_index].origin_y = line_y;
        line_y += vmetric_h;
    }
}

static bool wlx_text_emit_lines(WLX_Context *ctx, WLX_Rect rect, const char *text, size_t length,
    WLX_Text_Style style, const WLX_Text_Line_Record *lines, size_t line_count) {

    if (lines == NULL && line_count > 0) return false;

    for (size_t line_index = 0; line_index < line_count; line_index++) {
        const WLX_Text_Line_Record *line = &lines[line_index];
        float line_top = line->origin_y;
        float line_bottom = line_top + line->line_h;

        if (line_bottom > rect.y && line_top < rect.y + rect.h && !line->empty_visual) {
            bool drew_line = wlx_draw_text_range(ctx, text, length, line->visible_start, line->visible_end,
                line->origin_x, line->origin_y, style);
            if (!drew_line) return false;
        }
    }

    return true;
}

static bool wlx_text_lines_need_scissor(WLX_Rect rect, const WLX_Text_Line_Record *lines, size_t line_count) {
    if (lines == NULL && line_count > 0) return false;

    for (size_t line_index = 0; line_index < line_count; line_index++) {
        const WLX_Text_Line_Record *line = &lines[line_index];
        float line_top = line->origin_y;
        float line_bottom = line_top + line->line_h;

        if (line->empty_visual) continue;
        if (!(line_bottom > rect.y && line_top < rect.y + rect.h)) continue;

        if (line->origin_x < rect.x) return true;
        // The ink extent decides: whitespace hanging past the rect on a
        // display build's wrapped row draws nothing and needs no scissor.
        if (line->origin_x + line->advance_w > rect.x + rect.w) return true;
        // A single line is never clipped vertically: wlx_draw_text_lines_fitted
        // widens its clip to the line, so a line that fits horizontally would
        // get a scissor that contains it. Each scissor costs a batch flush
        // on Raylib, and labels taller than their slot are common.
        if (line_count == 1) continue;
        if (line_top < rect.y) return true;
        if (line_bottom > rect.y + rect.h) return true;
    }

    return false;
}

// Borrow the context's line-record scratch, growing it to hold at least
// min_records. Returns NULL only on allocation failure. The buffer is a
// loan, not a transfer: exactly one caller may hold it at a time, and its
// contents are invalid after the next borrower writes to it.
static WLX_Text_Line_Record *wlx_text_line_scratch(WLX_Context *ctx, size_t min_records) {
    WLX_HARD_ASSERT(min_records <= SIZE_MAX / sizeof(WLX_Text_Line_Record),
        "line scratch size overflow");
    if (ctx->text_line_scratch_cap < min_records) {
        WLX_Text_Line_Record *grown = (WLX_Text_Line_Record *)wlx_realloc(
            ctx->text_line_scratch, min_records * sizeof(WLX_Text_Line_Record));
        if (grown == NULL) return NULL;
        ctx->text_line_scratch = grown;
        ctx->text_line_scratch_cap = min_records;
    }
    return ctx->text_line_scratch;
}

// Options for preparing fitted line records. Designated-initializer
// defaults: zero-init gives no alignment, no wrap, the line-height
// vertical metric, and the standard per-run unit budget (a zero
// text_unit_cap means WLX_TEXT_RUN_MAX_UNITS - the default is nonzero,
// so 0 is the unambiguous "use the default" spelling).
typedef struct WLX_Text_Prepare_Opt {
    WLX_Align align;
    bool wrap;
    bool wrap_strict_ws;    // wrap only: overflowing whitespace cuts or
                            // opens the next row instead of hanging
                            // (editable text; see WLX_Text_Build_Inputs)
    WLX_Vertical_Metric vmetric;
    size_t text_unit_cap;   // 0 = WLX_TEXT_RUN_MAX_UNITS
} WLX_Text_Prepare_Opt;

static bool wlx_text_prepare_lines_slice(WLX_Context *ctx, WLX_Rect rect, const char *text, size_t length, WLX_Text_Style style,
    WLX_Text_Prepare_Opt opt, WLX_Text_Line_Record *lines, size_t line_cap, WLX_Text_Line_Array_Result *out_result) {

    if (lines == NULL || out_result == NULL) return false;
    wlx_zero_struct(*out_result);

    if (style.font_size <= 0) return false;
    WLX_PERF_HOOK(text_run, ctx, length);

    float line_h = wlx_text_line_height(ctx, style, NULL);

    out_result->text_length = length;
    out_result->line_h = line_h;

    if (length == 0) return true;

    WLX_Text_Build_Inputs inputs = {
        .ctx = ctx,
        .text = text,
        .length = length,
        .style = style,
        .rect = rect,
        .mode = !opt.wrap ? WLX_TEXT_BUILD_LINE
            : opt.wrap_strict_ws ? WLX_TEXT_BUILD_WRAP_STRICT : WLX_TEXT_BUILD_WRAP,
        .line_h = line_h,
        .text_unit_cap = opt.text_unit_cap > 0
            ? opt.text_unit_cap : (size_t)WLX_TEXT_RUN_MAX_UNITS,
    };
    WLX_Text_Build_Cursor cursor = { .text_unit_count = 0 };

    out_result->line_count = wlx_text_build_lines(&inputs, &cursor, lines, line_cap);
    wlx_text_align_lines(rect, opt.align, line_h, opt.vmetric, style.font_size, lines, out_result->line_count);
    return true;
}

// Caller-declared prepare-and-consume aggregate: the standard stack
// record array plus its result, filled in one call by wlx_text_prepare.
// Failure mapping stays with the caller.
typedef struct WLX_Text_Prepared {
    WLX_Text_Line_Record lines[WLX_TEXT_RUN_MAX_LINES];
    WLX_Text_Line_Array_Result result;
} WLX_Text_Prepared;

static bool wlx_text_prepare(WLX_Context *ctx, WLX_Rect rect, const char *text, size_t length,
    WLX_Text_Style style, WLX_Text_Prepare_Opt opt, WLX_Text_Prepared *p)
{
    return wlx_text_prepare_lines_slice(ctx, rect, text, length, style, opt,
        p->lines, WLX_TEXT_RUN_MAX_LINES, &p->result);
}

// Convenience wrapper over wlx_text_offset_at_point_from_lines that prepares
// the line records itself. Test seam: the widgets hit-test through their
// frame's shared records; the suites call this to probe the same geometry
// without a frame.
static inline size_t wlx_text_offset_at_point(WLX_Context *ctx, WLX_Rect rect, const char *text, size_t length,
    WLX_Text_Style style, WLX_Align align, bool wrap, float px, float py)
{
    if (text == NULL || length == 0) return 0;

    WLX_Text_Prepared p;
    if (!wlx_text_prepare(ctx, rect, text, length, style,
            (WLX_Text_Prepare_Opt){ .align = align, .wrap = wrap }, &p)) {
        return length;
    }
    return wlx_text_offset_at_point_from_lines(ctx, text, length, style,
        p.lines, p.result.line_count, px, py);
}

// Emit already-prepared lines with overflow clipping against rect.
static bool wlx_draw_text_lines_fitted(WLX_Context *ctx, WLX_Rect rect, const char *text, size_t length,
    WLX_Text_Style style, const WLX_Text_Line_Record *lines, size_t line_count) {

    if (length == 0 || lines == NULL || line_count == 0) return true;
    if (wlx_text_lines_need_scissor(rect, lines, line_count)) {
        // Clip text overflow to the rect. A single line is never clipped
        // vertically by its own rect: the rendered line can exceed the rect
        // height (leading, descenders, or a backend-side font scale), and
        // cropping it would cut ascenders/descenders. Expand the clip to the
        // line's vertical extent while keeping the horizontal bounds, so wide
        // text still clips horizontally. Multi-line text keeps clipping to the
        // rect (overflow lines are cropped), and the enclosing scissor (panel,
        // scroll viewport) still bounds the result either way.
        WLX_Rect clip = rect;
        if (line_count == 1) {
            float line_top = lines[0].origin_y;
            float line_bottom = line_top + lines[0].line_h;
            if (line_top < clip.y) { clip.h += clip.y - line_top; clip.y = line_top; }
            if (line_bottom > clip.y + clip.h) clip.h = line_bottom - clip.y;
        }
        WLX_Scissor_Scope sc = wlx_scissor_scope_begin(ctx, clip);
        bool ok = wlx_text_emit_lines(ctx, rect, text, length, style, lines, line_count);
        wlx_scissor_scope_end(ctx, sc);
        return ok;
    }

    return wlx_text_emit_lines(ctx, rect, text, length, style, lines, line_count);
}

static bool wlx_draw_text_fitted_slice(WLX_Context *ctx, WLX_Rect rect, const char *text, size_t length, WLX_Text_Style style,
    WLX_Text_Prepare_Opt opt) {

    if (!text) { text = ""; length = 0; }
    WLX_Text_Prepared p;
    if (!wlx_text_prepare(ctx, rect, text, length, style, opt, &p)) return false;

    return wlx_draw_text_lines_fitted(ctx, rect, text, p.result.text_length, style,
        p.lines, p.result.line_count);
}

// NUL-terminated adapter: one strlen, then the slice path.
static bool wlx_draw_text_fitted(WLX_Context *ctx, WLX_Rect rect, const char *text, WLX_Text_Style style,
    WLX_Align align, bool wrap) {
    if (!text) text = "";
    return wlx_draw_text_fitted_slice(ctx, rect, text, strlen(text), style,
        (WLX_Text_Prepare_Opt){ .align = align, .wrap = wrap });
}

// ----------------------------------------------------------------------------
// T9 Text editing
//
// The edit state's clocks and gestures (caret blink, multi-click, drag
// scrolling), the range drawer for selections and composition underlines, a
// password field's display offsets, the undo journal, the edit layer
// (selection, span edits, composition, keys) and the pointer driver.
// ----------------------------------------------------------------------------

// Drag-select auto-scroll: speed grows with the pointer's distance past the
// band edge (px/s per overshoot px), with the overshoot capped so a far
// fling cannot teleport the view in one frame.
static const float WLX_TEXT_DRAG_SCROLL_GAIN = 15.0f;
static const float WLX_TEXT_DRAG_SCROLL_MAX_OVERSHOOT = 60.0f;

// Whether a scroll position in [0, max_scroll] can still move toward an
// overshoot: short of its end for a positive one, past zero for a negative
// one. Within half a pixel of the end counts as there.
static inline bool wlx_text_drag_scroll_room(float scroll, float max_scroll, float over) {
    if (over > 0.0f) return scroll < max_scroll - 0.5f;
    if (over < 0.0f) return scroll > 0.5f;
    return false;
}

// The caret is a WLX_TEXT_CARET_WIDTH line centred on the cell boundary
// at its offset, the gap between two glyph cells. WLX_TEXT_CARET_PADDING
// is the room a line reserves past its text, beside the caret's width, so
// a caret at the line end stays inside wrap widths and scroll extents.
static const float WLX_TEXT_CARET_WIDTH = 2.0f;
static const float WLX_TEXT_CARET_PADDING = 2.0f;
#define WLX_TEXT_CARET_ROOM (WLX_TEXT_CARET_WIDTH + WLX_TEXT_CARET_PADDING)
static const float WLX_TEXT_CARET_BLINK_PERIOD = 1.0f;
// Alpha of the selection highlight's fallback (the theme accent) when a
// theme leaves the selection colour unset; shared by the inputbox and the
// editor.
static const float WLX_TEXT_CARET_VISIBLE_FRACTION = 0.5f;

// Maximum gap between clicks (at the same text offset) that still counts as
// part of a double/triple-click sequence.
static const float WLX_TEXT_MULTI_CLICK_SECONDS = 0.4f;
// Cap on the multi-click clock accumulator so it cannot lose float
// precision over long sessions; anything past the multi-click gap reads
// the same.
static const float WLX_TEXT_MULTI_CLICK_CLOCK_CAP = 10.0f;

// Advance the multi-click detection clock by this frame, capped so the
// accumulator cannot lose float precision over long sessions.
static inline void wlx_text_edit_tick_click_clock(WLX_Context *ctx, WLX_Text_Edit_State *st) {
    st->last_click_time += wlx_frame_time(ctx);
    if (st->last_click_time > WLX_TEXT_MULTI_CLICK_CLOCK_CAP)
        st->last_click_time = WLX_TEXT_MULTI_CLICK_CLOCK_CAP;
}

// Advance the caret blink clock by this frame. A focused widget calls it
// once a frame, before its edits run: a reset made after it (focus, a
// click, a keystroke, a caret move) then starts the blink at its visible
// edge, and the frame that made the reset adds none of its time to the new
// blink. That frame can be the one that ends a rest, whose time is the
// whole rest, which would otherwise start the blink part-way through.
// Past the bound the clock is reduced to its phase (fmodf by the period is
// exact), not capped: a cap would stop the blink, and an unbounded float
// stops it too once a frame's increment rounds away (past 2^19 s at
// 60 fps). Focus shorter than the bound is bit-identical to an unbounded
// clock.
static const float WLX_TEXT_CARET_BLINK_CLOCK_BOUND = 1024.0f;
static inline void wlx_text_edit_tick_blink(WLX_Context *ctx, WLX_Text_Edit_State *st) {
    st->cursor_blink_time += wlx_frame_time(ctx);
    if (st->cursor_blink_time >= WLX_TEXT_CARET_BLINK_CLOCK_BOUND)
        st->cursor_blink_time = fmodf(st->cursor_blink_time, WLX_TEXT_CARET_BLINK_PERIOD);
}

// The caret changes at its next blink edge whether or not input arrives:
// ask for the frame that shows it. Called where the caret is drawn, after
// the frame's edits have had their chance to reset the clock.
static inline void wlx_text_edit_request_blink_edge(WLX_Context *ctx, const WLX_Text_Edit_State *st) {
    float phase = fmodf(st->cursor_blink_time, WLX_TEXT_CARET_BLINK_PERIOD);
    float on = WLX_TEXT_CARET_BLINK_PERIOD * WLX_TEXT_CARET_VISIBLE_FRACTION;
    wlx_request_frame_after(ctx, phase < on ? on - phase : WLX_TEXT_CARET_BLINK_PERIOD - phase);
}

// Caret-follow trigger: the text changed or the caret moved since the
// last focused frame's latch.
static inline bool wlx_text_edit_caret_moved(const WLX_Text_Edit_State *st, bool changed) {
    return changed || st->cursor_pos != st->prev_cursor_pos;
}

// Latch the caret for the next frame's trigger; only a focused field
// latches.
static inline void wlx_text_edit_caret_latch(WLX_Text_Edit_State *st, bool focused) {
    if (focused) st->prev_cursor_pos = st->cursor_pos;
}

// A gesture that moves the view owns it for the frame: a held vertical
// thumb stays authoritative over a same-frame caret change (typing
// mid-drag), and a drag-select that is auto-scrolling steps the view by
// its overshoot, where revealing the caret's partly visible edge line on
// top of it would move the view a line a frame instead. A widget with
// another thumb (the editor's horizontal bar) adds it at its gate.
static inline bool wlx_text_edit_view_held(const WLX_Text_Edit_State *st) {
    return st->vbar.active || st->drag_scrolling;
}

// Caret-follow runs this frame: the field is focused, no gesture holds the
// view, and the text changed or the caret moved since the last latch, or
// the caller has a trigger of its own (`extra`: the focus frame, a caret
// move the frame's keys made).
static inline bool wlx_text_edit_follow_due(const WLX_Text_Edit_State *st, bool focused,
    bool changed, bool extra)
{
    return focused && !wlx_text_edit_view_held(st)
        && (extra || wlx_text_edit_caret_moved(st, changed));
}

// A pointer gesture ended: the button was released, the field lost focus,
// or a composition took the pointer. The selection drag and its scroll
// both stop, so neither holds the view of a later frame.
static inline void wlx_text_edit_gesture_end(WLX_Text_Edit_State *st) {
    st->mouse_selecting = false;
    st->drag_scrolling = false;
}

// Text undo journal bounds, per widget and per direction (undo, redo):
// retained entries and bytes of removed text. Whole oldest undo steps are
// evicted first; a single step larger than either cap is admitted and
// evicts everything older. WLX_TEXT_UNDO_ENTRIES 0 compiles the journal
// out (no history, the undo chords are no-ops).
#ifndef WLX_TEXT_UNDO_ENTRIES
#define WLX_TEXT_UNDO_ENTRIES 512
#endif
#ifndef WLX_TEXT_UNDO_BYTES
#define WLX_TEXT_UNDO_BYTES 262144
#endif
#if WLX_TEXT_UNDO_ENTRIES != 0 && WLX_TEXT_UNDO_ENTRIES < 8
#error "WLX_TEXT_UNDO_ENTRIES must be 0 (journal compiled out) or at least 8"
#endif
// A coalesced typing or delete run closes once it holds this many bytes,
// so one undo step stays bounded and the run's in-place growth stays cheap.
#define WLX_TEXT_UNDO_GROUP_BYTES 4096

// How a marked byte range is drawn over the line records.
typedef enum {
    WLX_TEXT_MARK_BAND,       // a filled band the line's height: a selection
    WLX_TEXT_MARK_UNDERLINE,  // a caret-width line along the row's bottom: a composition
} WLX_Text_Mark;

// Mark the byte range [lo_byte, hi_byte) over prepared line records: per
// line, intersect the range with the line's visible range; the covered span
// is the difference of two tab-aware prefix measures, so the mark lines up
// with the tab-expanded glyph positions (a zero tab_advance routes every
// measure through the single-range path for tab-free widgets). A band runs
// before the text draw so the glyphs render on top. Clipped to the band so
// wide lines cannot spill over the field chrome. See wlx_text_range_extents
// for the geom hook.
static void wlx_text_draw_range(WLX_Rect band, const WLX_Text_Measure_Args *m,
    WLX_Text_Geom_Store *geom, const WLX_Text_Line_Record *lines, size_t count,
    size_t lo_byte, size_t hi_byte, WLX_Color color, WLX_Text_Mark mark)
{
    WLX_Context *ctx = m->ctx;
    if (lo_byte >= hi_byte || m->length == 0 || color.a == 0) return;
    if (lines == NULL || count == 0) return;

    WLX_Scissor_Scope sc = wlx_scissor_scope_begin(ctx, band);
    for (size_t i = 0; i < count; i++) {
        const WLX_Text_Line_Record *line = &lines[i];
        size_t lo = lo_byte > line->visible_start ? lo_byte : line->visible_start;
        size_t hi = hi_byte < line->visible_end ? hi_byte : line->visible_end;
        if (lo >= hi) continue;
        float x0, x1;
        if (!wlx_text_range_extents(m, geom, line, lo, hi, &x0, &x1))
            continue;
        if (mark == WLX_TEXT_MARK_BAND) {
            wlx_draw_rect(ctx, (WLX_Rect){ line->origin_x + x0, line->origin_y, x1 - x0, line->line_h }, color);
        } else {
            float y = line->origin_y + line->line_h - WLX_TEXT_CARET_WIDTH * 0.5f;
            wlx_draw_line(ctx, line->origin_x + x0, y, line->origin_x + x1, y, WLX_TEXT_CARET_WIDTH, color);
        }
    }
    wlx_scissor_scope_end(ctx, sc);
}

// Password-mask offset mapping: the display text carries one byte per
// plaintext unit (grapheme cluster), so display offsets are unit indices
// and one mask char answers to one Backspace. Both directions are the
// identity when the field is not masked.
static size_t wlx_inputbox_display_offset(const char *buffer, size_t buf_len, size_t plain_off, bool password) {
    if (!password) return plain_off;
    if (plain_off > buf_len) plain_off = buf_len;
    return wlx_text_units_between(buffer, buf_len, 0, plain_off, SIZE_MAX, NULL);
}

static size_t wlx_inputbox_plain_offset(const char *buffer, size_t buf_len, size_t disp_off, bool password) {
    if (!password) return disp_off;
    size_t off = 0;
    while (disp_off > 0 && off < buf_len) {
        off = wlx_text_unit_next(buffer, buf_len, off);
        disp_off--;
    }
    return off;
}

static inline size_t wlx_text_edit_selection_min(const WLX_Text_Edit_State *st) {
    return st->selection_anchor < st->cursor_pos ? st->selection_anchor : st->cursor_pos;
}

static inline size_t wlx_text_edit_selection_max(const WLX_Text_Edit_State *st) {
    return st->selection_anchor > st->cursor_pos ? st->selection_anchor : st->cursor_pos;
}

static inline bool wlx_text_edit_has_selection(const WLX_Text_Edit_State *st) {
    return st->selection_anchor != st->cursor_pos;
}

// ---------------------------------------------------------------------------
// Text undo journal
// ---------------------------------------------------------------------------
//
// History of the mutations a text widget made through the two edit
// primitives below, kept per widget id in a context-owned cache. The
// primitives record into it (removed bytes are copied before they move),
// so every path of the shared key vocabulary is journaled by construction.
// A NULL journal means no history: compiled out, a password field, or a
// caller that keeps none.

static void wlx_text_undo_stack_free(WLX_Text_Undo_Stack *s) {
    wlx_free(s->entries);
    wlx_free(s->arena);
    wlx_zero_struct(*s);
}

// One key-handler invocation's undo transaction, on the stack of the edit
// phase that runs it (wlx_text_edit_phase) and lent to the primitives:
// the widget's journal and the scratch recording needs while the handler
// runs. Every primitive call inside records under one step; the first
// record decides whether the transaction continues the newest entry's
// step (coalescing) or opens a new one. A replay routes its recordings to
// the opposite stack and stamps the step's own caret pairs on them. A NULL
// transaction pointer keeps no history.
typedef struct {
    WLX_Text_Undo_Journal *j;
    bool first;               // the next record is the transaction's first
    uint8_t cls;              // class the current handler path declared
    uint32_t group;           // the step the transaction's records land in
    size_t caret0;            // caret pair at transaction start (re-seated by a replay)
    size_t anchor0;
    bool alloc_failed;        // a record could not be kept; the step is void
    // Replay: the direction being applied and the caret pairs its mirror
    // entries carry (the step's own, not the replay's working carets).
    bool replaying;
    bool replay_redo;
    size_t rep_caret_before;
    size_t rep_anchor_before;
    size_t rep_caret_after;
    size_t rep_anchor_after;
} WLX_Text_Undo_Txn;

#if WLX_TEXT_UNDO_ENTRIES != 0

static inline void wlx_text_undo_stack_reset(WLX_Text_Undo_Stack *s) {
    s->count = 0;
    s->arena_used = 0;
}

// Drop both directions of history and re-arm the staleness guard at the
// given document length. Allocations are kept for reuse.
static void wlx_text_undo_clear(WLX_Text_Undo_Journal *j, size_t length) {
    if (j == NULL) return;
    wlx_text_undo_stack_reset(&j->undo);
    wlx_text_undo_stack_reset(&j->redo);
    j->expected_len = length;
    j->last_was_replay = false;
}

static WLX_Text_Undo_Journal *wlx_text_undo_find(WLX_Context *ctx, WLX_Id id) {
    WLX_Text_Undo_Cache *cache = &ctx->text_undo;
    for (size_t i = 0; i < cache->count; i++) {
        if (cache->items[i].id == id) return &cache->items[i];
    }
    return NULL;
}

// Release a widget's journal outright: a field shown as password keeps no
// history, including anything recorded before the mode switched. The item
// is retired in place (id 0 marks it free for the next widget); it keeps
// its index in the cache, though the array itself moves when it grows.
static void wlx_text_undo_drop(WLX_Context *ctx, WLX_Id id) {
    WLX_Text_Undo_Journal *j = wlx_text_undo_find(ctx, id);
    if (j != NULL) wlx_text_undo_journal_release(j);
}

// Drop a widget's history when it has one, at the given document length:
// the editor's line-index probe reports in-place rewrites this way.
static inline void wlx_text_undo_clear_if_present(WLX_Context *ctx, WLX_Id id,
    size_t length)
{
    wlx_text_undo_clear(wlx_text_undo_find(ctx, id), length);
}

// Find or create the journal of a focused text widget and run the
// staleness guard: a document length or caller revision that differs from
// what the journal last saw means the buffer changed outside the widget,
// so the history is dropped before anything could apply it to bytes it
// never recorded. Returns NULL for password fields (any journal the id had
// is released) and on allocation failure.
static WLX_Text_Undo_Journal *wlx_text_undo_get(WLX_Context *ctx, WLX_Id id,
    size_t length, uint32_t revision, bool password)
{
    if (password) {
        wlx_text_undo_drop(ctx, id);
        return NULL;
    }
    WLX_Text_Undo_Cache *cache = &ctx->text_undo;
    WLX_Text_Undo_Journal *j = wlx_text_undo_find(ctx, id);
    if (j == NULL) {
        for (size_t i = 0; i < cache->count; i++) {
            if (cache->items[i].id == 0) { j = &cache->items[i]; break; }  // retired item
        }
    }
    if (j == NULL) {
        if (cache->count == cache->capacity) {
            size_t new_cap = cache->capacity == 0 ? 4 : cache->capacity * 2;
            WLX_Text_Undo_Journal *grown = (WLX_Text_Undo_Journal *)wlx_realloc(
                cache->items, new_cap * sizeof(WLX_Text_Undo_Journal));
            if (grown == NULL) return NULL;
            cache->items = grown;
            cache->capacity = new_cap;
        }
        j = &cache->items[cache->count++];
        wlx_zero_struct(*j);
    }
    if (j->id == 0) j->id = id;
    if (!j->guard_seen) {
        j->guard_seen = true;
        j->expected_len = length;
        j->revision_seen = revision;
    } else if (j->expected_len != length || j->revision_seen != revision) {
        wlx_text_undo_clear(j, length);
        j->revision_seen = revision;
    }
    return j;
}

// Make room in a stack for need_bytes more of removed text and, when
// need_entry is set, one more entry (an in-place extension of the newest
// entry pushes none, so the entry cap neither evicts nor grows for it).
// Whole oldest undo steps are evicted while either cap is exceeded
// and a step older than the one being recorded exists; once only the
// current step remains, the arrays grow past the caps for it (a single
// oversize step is admitted rather than losing the history of the edit a
// user most wants back). Returns false only on allocation failure.
static bool wlx_text_undo_make_room(WLX_Text_Undo_Stack *s, size_t need_bytes,
    uint32_t current_group, bool need_entry)
{
    while (s->count > 0 && s->entries[0].group != current_group
        && ((need_entry && s->count >= (size_t)WLX_TEXT_UNDO_ENTRIES)
            || s->arena_used + need_bytes > (size_t)WLX_TEXT_UNDO_BYTES)) {
        uint32_t oldest = s->entries[0].group;
        size_t n = 0;
        size_t bytes = 0;
        while (n < s->count && s->entries[n].group == oldest) {
            bytes += s->entries[n].removed_len;
            n++;
        }
        memmove(s->entries, s->entries + n, (s->count - n) * sizeof(*s->entries));
        s->count -= n;
        if (bytes > 0) {
            memmove(s->arena, s->arena + bytes, s->arena_used - bytes);
            s->arena_used -= bytes;
            for (size_t i = 0; i < s->count; i++) s->entries[i].arena_off -= bytes;
        }
    }
    if (need_entry && s->count == s->cap) {
        size_t new_cap = s->cap == 0 ? 16 : s->cap * 2;
        if (new_cap > (size_t)WLX_TEXT_UNDO_ENTRIES
            && s->count < (size_t)WLX_TEXT_UNDO_ENTRIES) {
            new_cap = (size_t)WLX_TEXT_UNDO_ENTRIES;
        }
        WLX_Text_Undo_Entry *grown = (WLX_Text_Undo_Entry *)wlx_realloc(
            s->entries, new_cap * sizeof(*grown));
        if (grown == NULL) return false;
        s->entries = grown;
        s->cap = new_cap;
    }
    size_t need = s->arena_used + need_bytes;
    if (need > s->arena_cap) {
        size_t new_cap = wlx_grow_cap(s->arena_cap, 256, need,
            "size_t overflow in wlx_text_undo_make_room");
        if (new_cap > (size_t)WLX_TEXT_UNDO_BYTES) {
            new_cap = need > (size_t)WLX_TEXT_UNDO_BYTES ? need : (size_t)WLX_TEXT_UNDO_BYTES;
        }
        char *grown = (char *)wlx_realloc(s->arena, new_cap);
        if (grown == NULL) return false;
        s->arena = grown;
        s->arena_cap = new_cap;
    }
    return true;
}

// Stack a recording lands on: the replay of an undo records onto the redo
// stack and the replay of a redo onto the undo stack.
static inline WLX_Text_Undo_Stack *wlx_text_undo_target(WLX_Text_Undo_Txn *t) {
    if (!t->replaying) return &t->j->undo;
    return t->replay_redo ? &t->j->undo : &t->j->redo;
}

// Open (or re-open) the transaction one key-handler invocation forms. The
// caret pair it starts from is the before-state its first record keeps
// and the continuity test for coalescing into the newest step.
static inline void wlx_text_undo_txn_begin(WLX_Text_Undo_Txn *t, size_t caret,
    size_t anchor)
{
    if (t == NULL) return;
    t->first = true;
    t->cls = WLX_TEXT_UNDO_CLS_NONE;
    t->caret0 = caret;
    t->anchor0 = anchor;
}

// Close the transaction at the document length any later history must
// find unchanged. A record that could not be kept has already dropped the
// history; the flag is spent here.
static inline void wlx_text_undo_txn_end(WLX_Text_Undo_Txn *t, size_t length) {
    if (t == NULL) return;
    t->j->expected_len = length;
    t->alloc_failed = false;
}

// Name the handler path about to mutate: the class decides which steps
// may coalesce and which always stand alone.
static inline void wlx_text_undo_set_class(WLX_Text_Undo_Txn *t, uint8_t cls) {
    if (t != NULL) t->cls = cls;
}

// Coalescing: the first record of a transaction may extend the newest
// undo entry instead of opening a new step, so a typed run, a Backspace
// run or a Delete run undoes as one. Conditions: nothing was replayed
// since that entry; the same class, and one of the three run classes; the
// caret pair this transaction started from is the pair the entry left
// behind (a click or arrow key in between breaks it without any hook); the
// new range touches the entry's range on its growing side (a typing insert
// at its inserted end, a Backspace delete ending at its start or a Delete
// at its start, the latter two on an entry that inserted nothing); and the
// entry is still below the run bound. Returns the entry to extend or NULL.
static WLX_Text_Undo_Entry *wlx_text_undo_coalesce_target(const WLX_Text_Undo_Txn *t,
    size_t start, size_t removed_len, size_t inserted_len)
{
    WLX_Text_Undo_Stack *s = &t->j->undo;
    if (t->j->last_was_replay || s->count == 0) return NULL;
    WLX_Text_Undo_Entry *e = &s->entries[s->count - 1];
    if (e->cls != t->cls) return NULL;
    if (t->caret0 != e->caret_after || t->anchor0 != e->anchor_after) return NULL;
    if (e->removed_len + e->inserted_len >= (size_t)WLX_TEXT_UNDO_GROUP_BYTES) return NULL;
    if (t->cls == WLX_TEXT_UNDO_CLS_TYPING) {
        return (removed_len == 0 && inserted_len > 0
            && start == e->start + e->inserted_len) ? e : NULL;
    }
    if (t->cls == WLX_TEXT_UNDO_CLS_BACKSPACE) {
        return (inserted_len == 0 && removed_len > 0 && e->inserted_len == 0
            && start + removed_len == e->start) ? e : NULL;
    }
    if (t->cls == WLX_TEXT_UNDO_CLS_DELETE) {
        return (inserted_len == 0 && removed_len > 0 && e->inserted_len == 0
            && start == e->start) ? e : NULL;
    }
    return NULL;
}

// Record one primitive mutation before it moves bytes: the removed_len
// original bytes at start (copied into the arena) are about to be replaced
// by inserted_len bytes. The first record of a transaction either extends
// the newest step (coalescing) or opens a new one and drops the redo
// history; a replay records the mirror entry on the opposite stack under
// the replayed step's id. Every record belongs to the open transaction of
// one key-handler invocation. On allocation failure the history is dropped
// rather than left with a gap.
static void wlx_text_undo_record(WLX_Text_Undo_Txn *t, size_t start,
    const char *removed, size_t removed_len, size_t inserted_len,
    size_t caret, size_t anchor)
{
    if (t == NULL || (removed_len == 0 && inserted_len == 0)) return;
    WLX_Text_Undo_Journal *j = t->j;
    WLX_Text_Undo_Stack *s = wlx_text_undo_target(t);
    bool first = t->first;
    t->first = false;
    if (first && !t->replaying) {
        wlx_text_undo_stack_reset(&j->redo);
        WLX_Text_Undo_Entry *e = wlx_text_undo_coalesce_target(t, start, removed_len, inserted_len);
        j->last_was_replay = false;
        if (e != NULL) {
            t->group = e->group;
            if (!wlx_text_undo_make_room(s, removed_len, e->group, false)) {
                wlx_text_undo_stack_reset(&j->undo);
                t->alloc_failed = true;
            } else {
                e = &s->entries[s->count - 1];
                if (inserted_len > 0) {
                    e->inserted_len += inserted_len;
                } else if (start + removed_len == e->start) {
                    // Backspace run: the new bytes precede the entry's run,
                    // which ends the arena.
                    memmove(s->arena + e->arena_off + removed_len,
                        s->arena + e->arena_off, e->removed_len);
                    memcpy(s->arena + e->arena_off, removed, removed_len);
                    s->arena_used += removed_len;
                    e->removed_len += removed_len;
                    e->start = start;
                } else {
                    // Delete run: the new bytes follow the entry's run.
                    memcpy(s->arena + s->arena_used, removed, removed_len);
                    s->arena_used += removed_len;
                    e->removed_len += removed_len;
                }
            }
            return;
        }
        t->group = ++j->next_group;
    }
    if (!wlx_text_undo_make_room(s, removed_len, t->group, true)) {
        wlx_text_undo_stack_reset(&j->undo);
        wlx_text_undo_stack_reset(&j->redo);
        t->alloc_failed = true;
    } else {
        WLX_Text_Undo_Entry *e = &s->entries[s->count++];
        e->group = t->group;
        e->cls = t->cls;
        e->start = start;
        e->removed_len = removed_len;
        e->inserted_len = inserted_len;
        e->arena_off = s->arena_used;
        if (t->replaying) {
            e->caret_before = t->rep_caret_before;
            e->anchor_before = t->rep_anchor_before;
            e->caret_after = t->rep_caret_after;
            e->anchor_after = t->rep_anchor_after;
        } else {
            e->caret_before = first ? t->caret0 : caret;
            e->anchor_before = first ? t->anchor0 : anchor;
            e->caret_after = caret;
            e->anchor_after = anchor;
        }
        if (removed_len > 0) {
            memcpy(s->arena + s->arena_used, removed, removed_len);
            s->arena_used += removed_len;
        }
    }
}

// Close a primitive's record: the caret pair it left behind (a replay's
// mirror entries keep the step's own pairs instead) and the document
// length any later history must find unchanged.
static void wlx_text_undo_note_caret_after(WLX_Text_Undo_Txn *t,
    size_t caret, size_t anchor, size_t length)
{
    if (t == NULL) return;
    WLX_Text_Undo_Journal *j = t->j;
    if (!t->replaying && j->undo.count > 0) {
        WLX_Text_Undo_Entry *e = &j->undo.entries[j->undo.count - 1];
        e->caret_after = caret;
        e->anchor_after = anchor;
    }
    j->expected_len = length;
}

#else  // WLX_TEXT_UNDO_ENTRIES == 0: the journal is compiled out.

static inline WLX_Text_Undo_Journal *wlx_text_undo_find(WLX_Context *ctx, WLX_Id id) {
    WLX_UNUSED(ctx); WLX_UNUSED(id);
    return NULL;
}
static inline void wlx_text_undo_clear_if_present(WLX_Context *ctx, WLX_Id id,
    size_t length)
{
    WLX_UNUSED(ctx); WLX_UNUSED(id); WLX_UNUSED(length);
}
static inline WLX_Text_Undo_Journal *wlx_text_undo_get(WLX_Context *ctx, WLX_Id id,
    size_t length, uint32_t revision, bool password)
{
    WLX_UNUSED(ctx); WLX_UNUSED(id); WLX_UNUSED(length);
    WLX_UNUSED(revision); WLX_UNUSED(password);
    return NULL;
}
static inline void wlx_text_undo_record(WLX_Text_Undo_Txn *t, size_t start,
    const char *removed, size_t removed_len, size_t inserted_len,
    size_t caret, size_t anchor)
{
    WLX_UNUSED(t); WLX_UNUSED(start); WLX_UNUSED(removed); WLX_UNUSED(removed_len);
    WLX_UNUSED(inserted_len); WLX_UNUSED(caret); WLX_UNUSED(anchor);
}
static inline void wlx_text_undo_note_caret_after(WLX_Text_Undo_Txn *t,
    size_t caret, size_t anchor, size_t length)
{
    WLX_UNUSED(t); WLX_UNUSED(caret); WLX_UNUSED(anchor); WLX_UNUSED(length);
}
static inline void wlx_text_undo_txn_begin(WLX_Text_Undo_Txn *t, size_t caret,
    size_t anchor)
{
    WLX_UNUSED(t); WLX_UNUSED(caret); WLX_UNUSED(anchor);
}
static inline void wlx_text_undo_txn_end(WLX_Text_Undo_Txn *t, size_t length) {
    WLX_UNUSED(t); WLX_UNUSED(length);
}
static inline void wlx_text_undo_set_class(WLX_Text_Undo_Txn *t, uint8_t cls) {
    WLX_UNUSED(t); WLX_UNUSED(cls);
}

#endif  // WLX_TEXT_UNDO_ENTRIES

// Byte-span report of the buffer mutations one frame's shared edit
// vocabulary applied: the pre-frame byte range [start, old_end) was
// replaced by [start, new_end) in the current buffer. Sequential edits in
// the same frame merge into one conservative range (a caller invalidating
// derived per-line state drops everything inside it and shifts everything
// past it by the byte delta).
typedef struct {
    bool edited;
    size_t start;    // first byte touched
    size_t old_end;  // end of the touched range in pre-frame coordinates
    size_t new_end;  // end of the replacement in current coordinates
} WLX_Text_Edit_Span;

// Merge one edit (current-coordinate range [start, old_end) replaced by
// [start, new_end)) into the running frame span.
static void wlx_text_edit_span_add(WLX_Text_Edit_Span *span, size_t start,
    size_t old_end, size_t new_end)
{
    if (span == NULL) return;
    if (!span->edited) {
        span->edited = true;
        span->start = start;
        span->old_end = old_end;
        span->new_end = new_end;
        return;
    }
    // The running span maps pre-frame [S, OE) to current [S, NE); the new
    // edit is expressed in current coordinates. Bytes it touches beyond NE
    // map back through the running delta; the merged current end tracks
    // the new edit's shift of everything at or past it. The shifted end
    // is negative when the edit deletes more bytes past NE than NE's
    // offset (typed text, then Delete near the document start), so the
    // max compares signed; the result is never below new_end.
    ptrdiff_t run_delta = (ptrdiff_t)span->new_end - (ptrdiff_t)span->old_end;
    ptrdiff_t edit_delta = (ptrdiff_t)new_end - (ptrdiff_t)old_end;
    if (start < span->start) span->start = start;
    if (old_end > span->new_end) {
        size_t mapped = (size_t)((ptrdiff_t)old_end - run_delta);
        if (mapped > span->old_end) span->old_end = mapped;
    }
    ptrdiff_t shifted = (ptrdiff_t)span->new_end + edit_delta;
    span->new_end = (ptrdiff_t)new_end > shifted ? new_end : (size_t)shifted;
}

// Remove the byte range [min(*cursor, *anchor), max(*cursor, *anchor)) from
// a length-explicit buffer, collapsing caret and anchor to the range start.
// The buffer is treated as a byte slice: no NUL is read or written. The
// removed bytes are journaled before they move. The range bound is this
// primitive's own, not its callers': an end past the length is fatal.
// Returns true when bytes were removed.
static bool wlx_text_edit_delete_selection(char *buffer, size_t *length, size_t *cursor,
    size_t *anchor, WLX_Text_Edit_Span *span, WLX_Text_Undo_Txn *undo) {
    size_t sel_min = *cursor < *anchor ? *cursor : *anchor;
    size_t sel_max = *cursor > *anchor ? *cursor : *anchor;
    WLX_HARD_ASSERT(sel_max <= *length,
        "text edit delete: selection end past the document length");
    if (sel_min == sel_max) return false;

    wlx_text_undo_record(undo, sel_min, &buffer[sel_min], sel_max - sel_min, 0,
        *cursor, *anchor);
    memmove(&buffer[sel_min], &buffer[sel_max], *length - sel_max);
    *length -= sel_max - sel_min;
    *cursor = sel_min;
    *anchor = sel_min;
    wlx_text_edit_span_add(span, sel_min, sel_max, sel_min);
    wlx_text_undo_note_caret_after(undo, *cursor, *anchor, *length);
    return true;
}

// Insert a byte slice at the caret into a length-explicit buffer bounded by
// buffer_cap, truncating on a unit boundary of the slice so only whole
// units (grapheme clusters) land. No NUL is read or written. The insert is
// journaled by position and length only (the bytes live in the document).
// The caret bound is this primitive's own, not its callers': a caret past
// the length is fatal. Returns the number of bytes inserted.
static size_t wlx_text_edit_insert(char *buffer, size_t buffer_cap, size_t *length,
    size_t *cursor, size_t *anchor, const char *text, size_t len,
    WLX_Text_Edit_Span *span, WLX_Text_Undo_Txn *undo)
{
    WLX_HARD_ASSERT(*cursor <= *length,
        "text edit insert: caret past the document length");
    size_t room = buffer_cap > *length ? buffer_cap - *length : 0;
    size_t ins = len < room ? len : room;
    ins = wlx_text_normalize_cursor_offset(text, len, ins);
    if (ins == 0) return 0;

    wlx_text_undo_record(undo, *cursor, NULL, 0, ins, *cursor, *anchor);
    memmove(&buffer[*cursor + ins], &buffer[*cursor], *length - *cursor);
    memcpy(&buffer[*cursor], text, ins);
    wlx_text_edit_span_add(span, *cursor, *cursor, *cursor + ins);
    *cursor += ins;
    *anchor = *cursor;
    *length += ins;
    wlx_text_undo_note_caret_after(undo, *cursor, *anchor, *length);
    return ins;
}

#if WLX_TEXT_UNDO_ENTRIES != 0
// Undo (redo = false) or redo (redo = true) the newest step of that
// direction by replaying its entries through the edit primitives, newest
// first: delete what the entry inserted, insert what it removed. The
// replay records the mirror entries onto the opposite stack under the same
// step id, so the reverse chord is the mirror image and the frame span
// reports the bytes exactly as a keystroke would. A step applies
// all-or-nothing: every entry is validated against the live length and the
// capacity before any byte moves, and a step that cannot apply (the buffer
// changed under the journal) drops the history instead. The caret pair is
// restored to the step's before-state (undo) or after-state (redo); on
// either exit it is then bounded to the length and becomes the open
// transaction's before-pair. Returns true when the buffer changed.
static bool wlx_text_undo_apply(WLX_Text_Undo_Txn *t, bool redo,
    WLX_Text_Edit_State *st, char *buffer, size_t buffer_cap, size_t *length,
    WLX_Text_Edit_Span *span)
{
    WLX_Text_Undo_Journal *j = t->j;
    WLX_Text_Undo_Stack *src = redo ? &j->redo : &j->undo;
    if (src->count == 0) return false;
    uint32_t group = src->entries[src->count - 1].group;
    size_t first = src->count;
    while (first > 0 && src->entries[first - 1].group == group) first--;

    size_t len = *length;
    for (size_t i = src->count; i-- > first;) {
        const WLX_Text_Undo_Entry *e = &src->entries[i];
        if (e->start > len || e->inserted_len > len - e->start
            || len - e->inserted_len + e->removed_len > buffer_cap) {
            wlx_text_undo_clear(j, *length);
            return false;
        }
        len = len - e->inserted_len + e->removed_len;
    }

    t->rep_caret_before = src->entries[first].caret_before;
    t->rep_anchor_before = src->entries[first].anchor_before;
    t->rep_caret_after = src->entries[src->count - 1].caret_after;
    t->rep_anchor_after = src->entries[src->count - 1].anchor_after;
    t->replaying = true;
    t->replay_redo = redo;
    t->first = false;
    t->group = group;
    t->cls = WLX_TEXT_UNDO_CLS_REPLAY;
    bool changed = false;
    bool intact = true;
    while (src->count > first && intact) {
        // Pop first: the entry's bytes end the source arena and stay in
        // place until this replay has read them (nothing writes the source
        // stack while its mirror records on the other one).
        WLX_Text_Undo_Entry e = src->entries[src->count - 1];
        src->count--;
        src->arena_used -= e.removed_len;
        size_t cur = e.start;
        size_t anc = e.start + e.inserted_len;
        if (e.inserted_len > 0
            && wlx_text_edit_delete_selection(buffer, length, &cur, &anc, span, t)) {
            changed = true;
        }
        if (e.removed_len > 0) {
            cur = e.start;
            anc = e.start;
            size_t ins = wlx_text_edit_insert(buffer, buffer_cap, length, &cur, &anc,
                src->arena + e.arena_off, e.removed_len, span, t);
            if (ins > 0) changed = true;
            if (ins != e.removed_len) intact = false;
        }
        if (t->alloc_failed) intact = false;
    }
    t->replaying = false;
    // A later record in this same transaction opens a step of its own.
    t->first = true;
    if (intact) {
        st->cursor_pos = redo ? t->rep_caret_after : t->rep_caret_before;
        st->selection_anchor = redo ? t->rep_anchor_after : t->rep_anchor_before;
        j->last_was_replay = true;
    } else {
        wlx_text_undo_clear(j, *length);
        t->alloc_failed = false;
    }
    // The replay moved the document under the handler's entry clamp: bound
    // the caret pair to what is left and re-open the transaction there, so
    // a later record in this frame stamps a before-caret inside this
    // document (the replay-side twin of the composition re-open).
    if (st->cursor_pos > *length) st->cursor_pos = *length;
    if (st->selection_anchor > *length) st->selection_anchor = *length;
    t->caret0 = st->cursor_pos;
    t->anchor0 = st->selection_anchor;
    return changed;
}
#else
static inline bool wlx_text_undo_apply(WLX_Text_Undo_Txn *t, bool redo,
    WLX_Text_Edit_State *st, char *buffer, size_t buffer_cap, size_t *length,
    WLX_Text_Edit_Span *span)
{
    WLX_UNUSED(t); WLX_UNUSED(redo); WLX_UNUSED(st); WLX_UNUSED(buffer);
    WLX_UNUSED(buffer_cap); WLX_UNUSED(length); WLX_UNUSED(span);
    return false;
}
#endif

// Capability gates for the shared text-edit key vocabulary. The zero value
// is the most permissive single-line editable field: mutations allowed,
// plain unit deletes (one grapheme cluster), no newline or tab inserts,
// clipboard open.
typedef struct {
    bool read_only;       // reject every mutation; navigation/selection/copy live
    bool allow_newline;   // multiline inputbox, editor
    bool allow_tab;       // editor only (inputbox Tab reserved for focus traversal)
    bool word_delete;     // Ctrl/Alt-Backspace/Delete stretch to word granularity
    bool mask_clipboard;  // password: suppress copy AND cut (hard gate)
} WLX_Text_Edit_Caps;

// One key-handler invocation's target, built once per call by the widget:
// the caret state, the length-explicit buffer (buffer_cap bytes, *length
// in use), the capability gates, the two sinks every mutation reports to
// (the frame's edit span and the undo transaction, either NULL), and the
// widget's identity for the composition (id, see wlx_text_composing) and
// for the span's staleness guard (the caller's revision).
typedef struct {
    WLX_Text_Edit_State *st;
    char *buffer;
    size_t buffer_cap;
    size_t *length;
    WLX_Text_Edit_Caps caps;
    WLX_Text_Edit_Span *span;
    WLX_Text_Undo_Txn *undo;  // the edit phase's transaction, lent for the call
    WLX_Id id;
    uint32_t revision;
} WLX_Text_Edit;

// Step `count` codepoints forward from `from` inside a byte slice and
// snap the result forward to a text unit boundary, so a caret placed by
// codepoint count (an input method's cursor) never lands inside a
// grapheme cluster. A negative count means "the end".
static size_t wlx_text_step_codepoints(const char *text, size_t len, size_t from, int32_t count) {
    if (count < 0) return len;
    size_t at = from < len ? from : len;
    while (count > 0 && at < len) {
        at = wlx_text_codepoint_next(text, len, at);
        count--;
    }
    at = wlx_text_unit_ceil(text, len, at);
    return at;
}

// Byte offset of the composition caret inside a tentative span of `len`
// bytes, from the input method's codepoint cursor (-1 = the end).
static inline size_t wlx_preedit_cursor_bytes(const char *span, size_t len, int32_t cursor_cp) {
    return wlx_text_step_codepoints(span, len, 0, cursor_cp);
}

// Byte end of the selected clause that starts at byte `at` of a tentative
// span, from the input method's codepoint length (<= 0 = no clause).
static inline size_t wlx_preedit_clause_end(const char *span, size_t len, size_t at, int32_t sel_cp) {
    if (sel_cp <= 0) return at;
    return wlx_text_step_codepoints(span, len, at, sel_cp);
}

// Forget a tentative span without touching the buffer: the bytes stay
// where they are and stop being ours.
static inline void wlx_text_edit_forget_preedit(WLX_Text_Edit_State *st) {
    st->preedit_start = 0;
    st->preedit_len = 0;
    st->preedit_doc_len = 0;
    st->preedit_revision = 0;
}

// True while a tentative span is in the buffer: the keys and the pointer
// belong to the input method.
static inline bool wlx_text_edit_composing(const WLX_Text_Edit_State *st) {
    return st->preedit_len > 0;
}

// The byte ranges a composition decoration draws, in the buffer's plain
// space: the whole tentative span (underlined) and the input method's
// selected clause, which runs from the caret (drawn in the selection
// colour; empty when the input method reports none).
typedef struct {
    size_t span_start, span_end;
    size_t clause_start, clause_end;
} WLX_Text_Preedit_Ranges;

// Fill the decoration ranges of a focused widget's live span. False when
// nothing is to be drawn: no focus, no span, or a span or caret the text
// of `length` bytes no longer holds. Each widget maps the ranges into its
// own display space and draws them on its own record walk.
static bool wlx_text_edit_preedit_ranges(const WLX_Context *ctx, const WLX_Text_Edit_State *st,
    bool focused, const char *buffer, size_t length, WLX_Text_Preedit_Ranges *out)
{
    if (!focused || !wlx_text_edit_composing(st)) return false;
    size_t lo = st->preedit_start;
    size_t hi = lo + st->preedit_len;
    if (hi > length || st->cursor_pos < lo || st->cursor_pos > hi) return false;
    out->span_start = lo;
    out->span_end = hi;
    out->clause_start = st->cursor_pos;
    out->clause_end = lo + wlx_preedit_clause_end(buffer + lo, st->preedit_len,
        st->cursor_pos - lo, ctx->input.preedit_sel_len);
    return true;
}

// Focus arrived at a widget: a span recorded under an earlier focus is
// forgotten, never deleted. A span the widget applied last frame is the
// input method's live string - focus was taken from the field and given
// back without its composition ending (a press and a Tab on the frame a
// composition starts) - and stays for the key handler to carry on.
static inline void wlx_text_edit_preedit_on_focus(const WLX_Context *ctx,
    WLX_Text_Edit_State *st, WLX_Id id)
{
    if (ctx->text_entry.composing_prev_id != id) wlx_text_edit_forget_preedit(st);
}

// True when the recorded span still describes bytes this widget put in
// the buffer: the document is the length it was left at, the caller's
// revision is the one it was applied under, and the span fits. Anything
// else means an outside change, and no byte is deleted on that evidence.
static inline bool wlx_text_edit_preedit_intact(const WLX_Text_Edit_State *st, size_t length,
    uint32_t revision)
{
    return wlx_text_edit_composing(st) && st->preedit_doc_len == length
        && st->preedit_revision == revision
        && st->preedit_start + st->preedit_len <= length;
}

// True when an intact span already holds the staged string byte for byte,
// the input method holding its string. A loop, not memcmp: the bare-wasm
// libc shim does not provide one.
static inline bool wlx_text_edit_preedit_held(const WLX_Text_Edit_State *st, const char *buffer,
    const char *preedit, size_t pre_len)
{
    if (pre_len != st->preedit_len) return false;
    for (size_t i = 0; i < pre_len; i++) {
        if (buffer[st->preedit_start + i] != preedit[i]) return false;
    }
    return true;
}

// Bytes before the NUL of a fixed-capacity input field (text_input,
// preedit), never reading past its capacity.
static inline size_t wlx_input_field_len(const char *field, size_t cap) {
    size_t n = 0;
    while (n < cap && field[n] != '\0') n++;
    return n;
}

// How a caret step moves, as bits: its direction, its granularity (a unit,
// one grapheme cluster, unless WORD), and whether it extends the selection
// (the anchor stays) or collapses it.
typedef enum {
    WLX_TEXT_MOTION_BACKWARD = 0,
    WLX_TEXT_MOTION_FORWARD  = 1 << 0,
    WLX_TEXT_MOTION_WORD     = 1 << 1,
    WLX_TEXT_MOTION_EXTEND   = 1 << 2,
} WLX_Text_Motion;

// The caret target one unit or one word from pos, backward or forward
// (the motion's FORWARD and WORD bits); pos itself at that end of the
// slice.
static inline size_t wlx_text_edit_step(const char *buffer, size_t length, size_t pos,
    unsigned motion)
{
    bool forward = (motion & WLX_TEXT_MOTION_FORWARD) != 0;
    bool word = (motion & WLX_TEXT_MOTION_WORD) != 0;
    if (forward) {
        if (pos >= length) return pos;
        return word ? wlx_text_word_next(buffer, length, pos)
                    : wlx_text_unit_next(buffer, length, pos);
    }
    if (pos == 0) return pos;
    return word ? wlx_text_word_prev(buffer, length, pos) : wlx_text_unit_prev(buffer, length, pos);
}

// Insert the bytes with their line separators (LF, CR) left out: a field
// without newline support keeps one line however the text arrives (paste,
// typed text, a committed composition), as a browser input strips them
// from its value. The runs between the separators land one after the
// other at the caret, inside the caller's transaction, so they undo as
// one step. Returns true when bytes landed.
static bool wlx_text_edit_insert_unbroken(const WLX_Text_Edit *e, const char *bytes, size_t len) {
    WLX_Text_Edit_State *st = e->st;
    bool changed = false;
    size_t i = 0;
    while (i < len) {
        size_t run_end = i;
        while (run_end < len && bytes[run_end] != '\n' && bytes[run_end] != '\r') run_end++;
        if (run_end > i && wlx_text_edit_insert(e->buffer, e->buffer_cap, e->length,
                &st->cursor_pos, &st->selection_anchor, bytes + i, run_end - i,
                e->span, e->undo) > 0) {
            changed = true;
        }
        i = run_end;
        while (i < len && (bytes[i] == '\n' || bytes[i] == '\r')) i++;
    }
    return changed;
}

// The one journaled replace: the live selection is deleted, then `len`
// bytes land at the caret (len 0 deletes only), under journal class `cls`
// - set before the primitives on every path, because the class decides
// coalescing. A field without newline support drops the line separators
// from the bytes. Tentative (composition) edits never come through here.
// Returns true when bytes changed.
static bool wlx_text_edit_replace(const WLX_Text_Edit *e, uint8_t cls,
    const char *bytes, size_t len)
{
    WLX_Text_Edit_State *st = e->st;
    bool changed = false;
    wlx_text_undo_set_class(e->undo, cls);
    if (wlx_text_edit_delete_selection(e->buffer, e->length,
            &st->cursor_pos, &st->selection_anchor, e->span, e->undo)) {
        changed = true;
    }
    if (len > 0) {
        if (!e->caps.allow_newline) {
            if (wlx_text_edit_insert_unbroken(e, bytes, len)) changed = true;
        } else if (wlx_text_edit_insert(e->buffer, e->buffer_cap, e->length,
                &st->cursor_pos, &st->selection_anchor, bytes, len, e->span, e->undo) > 0) {
            changed = true;
        }
    }
    return changed;
}

// Backspace (forward false) or Delete (forward true): the live selection,
// else the word or unit (grapheme cluster) on that side of the caret. The
// unit and word deletes reuse the range delete by parking the anchor; each
// path keeps its own journal class. Returns true when bytes were removed.
static bool wlx_text_edit_delete_toward(const WLX_Text_Edit *e, unsigned motion) {
    WLX_Text_Edit_State *st = e->st;
    if (wlx_text_edit_replace(e, WLX_TEXT_UNDO_CLS_SELECTION, NULL, 0)) return true;
    bool forward = (motion & WLX_TEXT_MOTION_FORWARD) != 0;
    bool word = e->caps.word_delete && (motion & WLX_TEXT_MOTION_WORD) != 0;
    size_t to = wlx_text_edit_step(e->buffer, *e->length, st->cursor_pos,
        (forward ? WLX_TEXT_MOTION_FORWARD : 0u) | (word ? WLX_TEXT_MOTION_WORD : 0u));
    if (forward ? to <= st->cursor_pos : to >= st->cursor_pos) return false;
    st->selection_anchor = to;
    return wlx_text_edit_replace(e, word ? WLX_TEXT_UNDO_CLS_WORD_DELETE
        : forward ? WLX_TEXT_UNDO_CLS_DELETE : WLX_TEXT_UNDO_CLS_BACKSPACE, NULL, 0);
}

// LEFT (backward) or RIGHT (FORWARD): collapse a live selection to that
// edge, else step the caret by a unit (grapheme cluster) or a WORD; EXTEND
// keeps the anchor. Returns true when the caret pair moved.
static bool wlx_text_edit_move(const WLX_Text_Edit *e, unsigned motion) {
    WLX_Text_Edit_State *st = e->st;
    bool forward = (motion & WLX_TEXT_MOTION_FORWARD) != 0;
    bool shift = (motion & WLX_TEXT_MOTION_EXTEND) != 0;
    if (!shift && wlx_text_edit_has_selection(st)) {
        st->cursor_pos = forward ? wlx_text_edit_selection_max(st) : wlx_text_edit_selection_min(st);
        st->selection_anchor = st->cursor_pos;
        return true;
    }
    size_t to = wlx_text_edit_step(e->buffer, *e->length, st->cursor_pos,
        motion & (WLX_TEXT_MOTION_FORWARD | WLX_TEXT_MOTION_WORD));
    if (to == st->cursor_pos) return false;
    st->cursor_pos = to;
    if (!shift) st->selection_anchor = to;
    return true;
}

// Take the tentative span back out of the buffer: the shared start of
// both endings of a composition, the composing frame's drop and the adopt.
// An intact span is deleted with the journal off - after its bytes are
// copied to `keep` when one is given (WLX_INPUT_PREEDIT_BYTES bytes) - and
// the caret pair parks where it began; a span on stale evidence is
// forgotten and no byte moves. Either way no span is recorded afterwards.
// Returns the bytes taken out (0: no span, or a stale one).
static size_t wlx_text_edit_preedit_take(const WLX_Text_Edit *e, char *keep) {
    WLX_Text_Edit_State *st = e->st;
    if (!wlx_text_edit_composing(st)) return 0;
    if (!wlx_text_edit_preedit_intact(st, *e->length, e->revision)) {
        wlx_text_edit_forget_preedit(st);
        return 0;
    }
    size_t s = st->preedit_start, end = st->preedit_start + st->preedit_len;
    size_t n = st->preedit_len < WLX_INPUT_PREEDIT_BYTES ? st->preedit_len : WLX_INPUT_PREEDIT_BYTES;
    if (keep != NULL) memcpy(keep, e->buffer + s, n);
    wlx_text_edit_delete_selection(e->buffer, e->length, &s, &end, e->span, NULL);
    st->cursor_pos = st->preedit_start;
    st->selection_anchor = st->preedit_start;
    wlx_text_edit_forget_preedit(st);
    return n;
}

// A tentative span that outlives its composition (the widget holds one
// without focus) becomes ordinary text: the bytes stay and gain the
// journal step a commit would have made, the caret parks after them.
// Nothing runs on stale evidence. Returns true when the span was adopted.
static bool wlx_text_edit_adopt_preedit(const WLX_Text_Edit *e) {
    char keep[WLX_INPUT_PREEDIT_BYTES];
    size_t n = wlx_text_edit_preedit_take(e, keep);
    if (n == 0) return false;
    wlx_text_undo_txn_begin(e->undo, e->st->cursor_pos, e->st->selection_anchor);
    bool adopted = wlx_text_edit_replace(e, WLX_TEXT_UNDO_CLS_COMPOSE, keep, n);
    wlx_text_undo_txn_end(e->undo, *e->length);
    return adopted;
}

// Composition, the first stage of every key frame. A frame that begins
// with a span or carries a string is the input method's. A held string
// (the span intact, the same bytes staged, nothing committed) keeps its
// span and only re-places the caret. Otherwise: drop the previous
// tentative span (never journaled, so not recorded here either), land any
// committed text where the span began, then re-apply the input method's
// current string as the new span; on the frame the composition ends the
// commit lands and nothing else runs. A span the buffer no longer
// accounts for is forgotten, never deleted. Returns true when the frame
// is the input method's: the key vocabulary does not run. *moved reports
// a caret placement that resets the blink (every one but a held string's
// unmoved caret).
static bool wlx_text_edit_compose(WLX_Context *ctx, const WLX_Text_Edit *e,
    bool *changed, bool *moved)
{
    WLX_Text_Edit_State *st = e->st;
    size_t pre_len = wlx_input_field_len(ctx->input.preedit, sizeof(ctx->input.preedit));
    // A string another widget applied last frame is that widget's
    // composition: focus moved here in mid-composition and the backend
    // learns of it at this frame's end. It is not this widget's to show.
    if (ctx->text_entry.composing_prev_id != 0 && ctx->text_entry.composing_prev_id != e->id) pre_len = 0;
    // A held string: the input method stages the bytes the span already
    // holds and commits nothing. The span stays (no byte moves, nothing
    // changed) and the caret follows the input method's cursor inside it,
    // as a caret move would.
    if (ctx->input.text_input[0] == '\0' && !e->caps.read_only
        && wlx_text_edit_preedit_intact(st, *e->length, e->revision)
        && wlx_text_edit_preedit_held(st, e->buffer, ctx->input.preedit, pre_len)) {
        size_t caret = st->preedit_start + wlx_preedit_cursor_bytes(
            e->buffer + st->preedit_start, pre_len, ctx->input.preedit_cursor);
        if (caret != st->cursor_pos || caret != st->selection_anchor) {
            st->cursor_pos = caret;
            st->selection_anchor = caret;
            *moved = true;
        }
        ctx->text_entry.composing_id = e->id;
        return true;
    }
    bool had_span = wlx_text_edit_preedit_take(e, NULL) > 0;
    if (had_span) {
        *changed = true;
        // The transaction re-opens at the real caret: a commit's
        // before-caret must not point inside bytes that are gone.
        wlx_text_undo_txn_begin(e->undo, st->cursor_pos, st->selection_anchor);
    }
    if (!had_span && (pre_len == 0 || e->caps.read_only)) return false;
    // Every caret placement from here on resets the blink.
    *moved = true;
    // A read-only field never composes: ending a span it still held is
    // all this frame does.
    if (e->caps.read_only) return true;

    // Committed text in a composition frame is the previous clause landing
    // where its span began: one step of its own, never coalesced into a
    // typed run on either side.
    size_t type_len = wlx_input_field_len(ctx->input.text_input, sizeof(ctx->input.text_input));
    if (type_len > 0
        && wlx_text_edit_replace(e, WLX_TEXT_UNDO_CLS_COMPOSE, ctx->input.text_input, type_len)) {
        *changed = true;
    }
    // The frame a composition ends on is the input method's too: the key
    // that confirmed or cancelled it is not the widget's.
    if (pre_len == 0) return true;

    // Composing over a selection replaces it, as typing would; the delete
    // stands as its own step so a cancelled composition still undoes it.
    if (wlx_text_edit_has_selection(st)
        && wlx_text_edit_replace(e, WLX_TEXT_UNDO_CLS_SELECTION, NULL, 0)) {
        *changed = true;
    }
    // The string itself is tentative: inserted with the journal off. With
    // no room for it no span is applied, and finish normalizes the caret
    // as a keystroke's (a commit that filled the buffer can end inside a
    // cluster it joins, in front of a combining mark).
    size_t start = st->cursor_pos;
    size_t ins = wlx_text_edit_insert(e->buffer, e->buffer_cap, e->length,
        &st->cursor_pos, &st->selection_anchor, ctx->input.preedit, pre_len, e->span, NULL);
    if (ins > 0) {
        size_t at = wlx_preedit_cursor_bytes(e->buffer + start, ins, ctx->input.preedit_cursor);
        st->preedit_start = start;
        st->preedit_len = ins;
        st->preedit_doc_len = *e->length;
        st->preedit_revision = e->revision;
        st->cursor_pos = start + at;
        st->selection_anchor = st->cursor_pos;
        ctx->text_entry.composing_id = e->id;
        *changed = true;
    }
    return true;
}

// Editing shortcuts on the platform command modifier: undo, redo, copy,
// cut, paste and select-all. Returns true when the text mutated; *moved
// is set by select-all.
static bool wlx_text_edit_chords(WLX_Context *ctx, const WLX_Text_Edit *e, bool shift, bool *moved) {
    WLX_Text_Edit_State *st = e->st;
    bool changed = false;
    // Undo and redo come first, so a chord frame never also copies or
    // pastes in an ambiguous order: command+Z steps back, command+Shift+Z
    // and command+Y step forward, and a held chord keeps stepping. Both
    // are mutations, so a read-only field rejects them like any other.
    if (e->undo != NULL && !e->caps.read_only) {
        bool stepped = false;
        if (wlx_is_key_actuated(ctx, WLX_KEY_Z)) {
            stepped = wlx_text_undo_apply(e->undo, shift, st, e->buffer, e->buffer_cap,
                e->length, e->span);
        } else if (wlx_is_key_actuated(ctx, WLX_KEY_Y)) {
            stepped = wlx_text_undo_apply(e->undo, true, st, e->buffer, e->buffer_cap,
                e->length, e->span);
        }
        if (stepped) changed = true;
    }

    size_t sel_min = wlx_text_edit_selection_min(st);
    size_t sel_max = wlx_text_edit_selection_max(st);

    // Copy: selected bytes only; an empty selection copies nothing.
    // mask_clipboard suppresses copy AND cut entirely: a silent
    // cut-delete would suggest the plaintext reached the clipboard.
    if (wlx_is_key_pressed(ctx, WLX_KEY_C) && sel_max > sel_min && !e->caps.mask_clipboard) {
        wlx_clipboard_set_text(ctx, e->buffer + sel_min, sel_max - sel_min);
    }

    // Cut: copy, then remove the selection.
    if (wlx_is_key_pressed(ctx, WLX_KEY_X) && sel_max > sel_min
        && !e->caps.mask_clipboard && !e->caps.read_only) {
        wlx_clipboard_set_text(ctx, e->buffer + sel_min, sel_max - sel_min);
        if (wlx_text_edit_replace(e, WLX_TEXT_UNDO_CLS_CUT, NULL, 0)) changed = true;
    }

    // Paste: replace the selection with the clipboard bytes. The insert
    // primitive truncates to the buffer capacity on a unit boundary and
    // takes the borrowed backend string directly, so paste length is not
    // limited by the per-frame text_input ring.
    if (wlx_is_key_pressed(ctx, WLX_KEY_V) && !e->caps.read_only
        && ctx->backend.clipboard_get != NULL) {
        const char *clip = ctx->backend.clipboard_get(ctx->backend.user);
        size_t clip_len = clip ? strlen(clip) : 0;
        if (clip_len > 0 && wlx_text_edit_replace(e, WLX_TEXT_UNDO_CLS_PASTE, clip, clip_len)) {
            changed = true;
        }
    }

    // Select all: anchor at the start, caret at the end.
    if (wlx_is_key_pressed(ctx, WLX_KEY_A)) {
        st->selection_anchor = 0;
        st->cursor_pos = *e->length;
        *moved = true;
    }
    return changed;
}

// The handler's one exit. A frame that leaves a tentative span in place
// keeps the caret where the input method put it: on a unit boundary of
// the string, which need not be one of the buffer (a string whose edge
// joins the text beside it, a leading mark or a trailing ZWJ, has no
// buffer boundary there), so only that is checked. Every other frame
// normalizes the caret pair onto buffer unit boundaries. Any caret or
// text change resets the blink and drops the sticky UP/DOWN column -
// every caret change here is horizontal (motion, edit, select-all). The
// frame's undo transaction closes here.
static void wlx_text_edit_finish(const WLX_Text_Edit *e, bool moved, bool changed) {
    WLX_Text_Edit_State *st = e->st;
    if (wlx_text_edit_composing(st)) {
#ifdef WLX_DEBUG
        assert(st->cursor_pos >= st->preedit_start
            && st->cursor_pos - st->preedit_start <= st->preedit_len
            && wlx_text_unit_boundary(e->buffer + st->preedit_start, st->preedit_len,
                st->cursor_pos - st->preedit_start)
            && "text edit: composition caret off a unit boundary");
#endif
    } else {
        size_t normalized = wlx_text_normalize_cursor_offset(e->buffer, *e->length, st->cursor_pos);
        if (normalized != st->cursor_pos) moved = true;
        st->cursor_pos = normalized;
        st->selection_anchor = wlx_text_normalize_cursor_offset(e->buffer, *e->length,
            st->selection_anchor);
#ifdef WLX_DEBUG
        assert(wlx_text_unit_boundary(e->buffer, *e->length, st->cursor_pos)
            && wlx_text_unit_boundary(e->buffer, *e->length, st->selection_anchor)
            && "text edit: caret pair off a unit boundary");
#endif
    }
    if (moved || changed) {
        st->cursor_blink_time = 0.0f;
        st->preferred_x_valid = false;
    }
    wlx_text_undo_txn_end(e->undo, *e->length);
}

// Shared editing vocabulary on an explicit-length byte slice, as one
// sequence: clamp, transaction, composition, command chords, typing
// (replacing a live selection), Enter/Tab inserts, Backspace/Delete with
// word variants, LEFT/RIGHT with collapse-else-move, finish. The caller
// maintains any trailing NUL. Caret and anchor are clamped on entry and
// normalized on exit; a key that changes nothing (LEFT at the start,
// RIGHT at the end) leaves the sticky column latched. Every mutation
// records into the undo journal when one is given (NULL keeps no
// history), and one invocation is one undo transaction. A composition
// string in the input applies as a tentative span (see
// WLX_Text_Edit_State) and hands the keyboard to the input method: the
// vocabulary does not run that frame, nor on the frame the composition
// ends (one that begins with a span); a held string keeps its span and
// reports no change. Returns true when the text mutated.
static bool wlx_text_edit_handle_keys(WLX_Context *ctx, const WLX_Text_Edit *e)
{
    WLX_Text_Edit_State *st = e->st;
    bool changed = false;
    bool moved = false;

    if (st->cursor_pos > *e->length) st->cursor_pos = *e->length;
    if (st->selection_anchor > *e->length) st->selection_anchor = *e->length;

    // One handler invocation is one undo transaction: every mutation below
    // records under one step, so typing over a selection undoes as a unit.
    wlx_text_undo_txn_begin(e->undo, st->cursor_pos, st->selection_anchor);

    // While a span exists the keys and the mouse belong to the input
    // method: its frames place the caret and end here.
    if (wlx_text_edit_compose(ctx, e, &changed, &moved)) {
        wlx_text_edit_finish(e, moved, changed);
        return changed;
    }

    // SHIFT keeps the anchor in place so caret motion extends the selection;
    // Ctrl or Alt stretches motion and deletes to word granularity (Alt
    // covers Apple platforms, Ctrl the rest; accepting both keeps one path).
    bool shift = wlx_mod_down(ctx, WLX_MOD_SHIFT);
    bool word_motion = wlx_mod_down(ctx, WLX_MOD_CTRL) || wlx_mod_down(ctx, WLX_MOD_ALT);
    unsigned by = word_motion ? WLX_TEXT_MOTION_WORD : 0u;
    unsigned extend = shift ? WLX_TEXT_MOTION_EXTEND : 0u;

    // The chords run before every other mutation path and before the
    // motion keys, so a shortcut frame cannot also move the caret.
    if (wlx_mod_command_down(ctx) && wlx_text_edit_chords(ctx, e, shift, &moved)) changed = true;

    if (!e->caps.read_only) {
        // Typed characters land at the caret, replacing a live selection
        // (a frame that commits a composition landed them above).
        size_t type_len = wlx_input_field_len(ctx->input.text_input, sizeof(ctx->input.text_input));
        if (type_len > 0
            && wlx_text_edit_replace(e, WLX_TEXT_UNDO_CLS_TYPING, ctx->input.text_input, type_len)) {
            changed = true;
        }

        // Enter inserts a hard newline (replacing a live selection). Actuated
        // on press and OS auto-repeat. The widget owns the press: it must
        // not double as a keyboard activation elsewhere this frame.
        if (e->caps.allow_newline && wlx_is_key_actuated(ctx, WLX_KEY_ENTER)) {
            if (wlx_text_edit_replace(e, WLX_TEXT_UNDO_CLS_NEWLINE, "\n", 1)) changed = true;
            ctx->interaction.enter_consumed = true;
        }

        // Tab inserts a literal tab character - unless keyboard traversal
        // already spent this frame's Tab landing focus here.
        if (e->caps.allow_tab && !ctx->interaction.tab_consumed
            && wlx_is_key_actuated(ctx, WLX_KEY_TAB)
            && wlx_text_edit_replace(e, WLX_TEXT_UNDO_CLS_TAB, "\t", 1)) {
            changed = true;
        }

        // Backspace and Delete, actuated on press and OS auto-repeat so
        // holding the key keeps deleting.
        if (wlx_is_key_actuated(ctx, WLX_KEY_BACKSPACE)
            && wlx_text_edit_delete_toward(e, WLX_TEXT_MOTION_BACKWARD | by)) {
            changed = true;
        }
        if (wlx_is_key_actuated(ctx, WLX_KEY_DELETE)
            && wlx_text_edit_delete_toward(e, WLX_TEXT_MOTION_FORWARD | by)) {
            changed = true;
        }
    }

    if (wlx_is_key_actuated(ctx, WLX_KEY_LEFT) && wlx_text_edit_move(e, WLX_TEXT_MOTION_BACKWARD | by | extend)) {
        moved = true;
    }
    if (wlx_is_key_actuated(ctx, WLX_KEY_RIGHT) && wlx_text_edit_move(e, WLX_TEXT_MOTION_FORWARD | by | extend)) {
        moved = true;
    }

    wlx_text_edit_finish(e, moved, changed);
    return changed;
}

// The edit phase of a text widget, the one call each entry path makes per
// frame. A focused frame settles a span recorded before the focus arrived
// (wlx_text_edit_preedit_on_focus), finds the widget's journal under the
// caller's revision (no_history keeps none and releases any the id had)
// and runs the key handler. An unfocused frame with a span still held
// adopts it under the same journal; any other frame does nothing. The
// caller fills e's state, buffer, caps, span and revision; the phase sets
// e->id to the interaction's id (it hashes the same site and id stack as
// the persistent state) and lends e->undo its own transaction for the call
// (NULL again on return). Returns true when the text mutated;
// a caller that keeps a trailing NUL writes it only then (on any other
// frame the byte at *e->length is still the terminator it was).
static bool wlx_text_edit_phase(WLX_Context *ctx, WLX_Text_Edit *e, WLX_Interaction inter,
    bool no_history)
{
    if (!inter.focused && !wlx_text_edit_composing(e->st)) return false;
    e->id = inter.id;
    if (inter.focused && inter.just_focused) wlx_text_edit_preedit_on_focus(ctx, e->st, e->id);
    WLX_Text_Undo_Txn txn = { .j = wlx_text_undo_get(ctx, e->id, *e->length,
                                                     e->revision, no_history) };
    e->undo = txn.j != NULL ? &txn : NULL;
    bool changed = inter.focused ? wlx_text_edit_handle_keys(ctx, e)
                                 : wlx_text_edit_adopt_preedit(e);
    e->undo = NULL;
    return changed;
}

// Widget-specific hooks for the shared pointer driver. The driver owns the
// click bookkeeping and widening (1 = caret, 2 = word, 3 = select all), the
// mouse_selecting lifecycle, and the overshoot computation; hit resolution
// and drag auto-scroll differ per widget and come through here.
typedef struct {
    void *user;
    // Pointer position -> byte offset in the widget's plain text space. The
    // y is pre-clamped to the band; x is pre-clamped only during a drag
    // with clamp_drag_x set. The inputbox resolves via its line records
    // plus the password display->plain mapping; the editor via index
    // arithmetic (wrap or linear).
    size_t (*hit)(void *user, float x, float y);
    // Word bounds around a hit offset, in the same plain space (the
    // inputbox computes display-space bounds and maps back; the editor is
    // direct).
    void (*word_bounds)(void *user, size_t hit, size_t *start, size_t *end);
    // Drag auto-scroll for a pointer past the band edge; each overshoot is
    // pre-clamped to +/- WLX_TEXT_DRAG_SCROLL_MAX_OVERSHOOT per axis. The
    // inputbox shifts its scroll (scroll_y for a multiline field, scroll_x
    // for a single-line row) plus the line origins; the editor steps the
    // wrap anchor or the pixel offsets (both axes). Returns whether the
    // view, before this step, had room to move toward the pointer on an
    // axis with overshoot (wlx_text_drag_scroll_room): false when nothing
    // is past the edge, the view cannot scroll, or it is already at its end.
    bool (*auto_scroll)(void *user, float over_x, float over_y, float dt);
    // Clamp the drag hit x to the band: a widget that auto-scrolls toward
    // the pointer on x sets it so the hit stays at the band edge while the
    // view moves (the editor always, the inputbox while its row overflows);
    // a band that cannot scroll on x leaves it clear and lets the hit run
    // past the edge to reach clipped text.
    bool clamp_drag_x;
} WLX_Text_Mouse_Ops;

// One press/multi-click/drag caret gesture over a text band. press is this
// frame's caret-placing click, with the widget-specific exclusions
// (scrollbar strips, gutter, live thumb drags, the widget rect test)
// already applied by the caller; while the press is held, dragging keeps
// extending the selection with edge auto-scroll. Returns true when the
// caret or the selection changed.
static bool wlx_text_edit_handle_mouse(WLX_Context *ctx, WLX_Text_Edit_State *st,
    WLX_Rect band, size_t text_len, bool shift, bool press,
    const WLX_Text_Mouse_Ops *ops)
{
    float mx = (float)ctx->input.mouse_x;
    float my = (float)ctx->input.mouse_y;
    bool changed = false;

    if (press) {
        // The band's bottom edge maps to the first line past the window: a
        // press below the text must land on the last visible line, not
        // teleport the caret - and the view with it - offscreen.
        float hit_y = my;
        if (hit_y > band.y + band.h - 1.0f) hit_y = band.y + band.h - 1.0f;
        if (hit_y < band.y) hit_y = band.y;
        size_t hit = ops->hit(ops->user, mx, hit_y);

        bool multi = st->last_click_time <= WLX_TEXT_MULTI_CLICK_SECONDS
            && hit == st->last_click_pos;
        st->click_count = multi ? st->click_count + 1 : 1;
        st->last_click_time = 0.0f;
        st->last_click_pos = hit;

        if (st->click_count >= 3) {
            st->selection_anchor = 0;
            st->cursor_pos = text_len;
            st->mouse_selecting = false;
            st->click_count = 0;
        } else if (st->click_count == 2) {
            size_t word_start = 0, word_end = 0;
            ops->word_bounds(ops->user, hit, &word_start, &word_end);
            st->selection_anchor = word_start;
            st->cursor_pos = word_end;
            st->mouse_selecting = false;
        } else {
            st->cursor_pos = hit;
            if (!shift) st->selection_anchor = hit;
            st->mouse_selecting = true;
        }
        st->drag_scrolling = false;
        st->cursor_blink_time = 0.0f;
        st->preferred_x_valid = false;
        changed = true;
    } else if (st->mouse_selecting) {
        if (ctx->input.mouse_down) {
            // Dragging past a band edge auto-scrolls toward the pointer on
            // that axis so a selection can grow beyond one viewport; speed
            // scales with the overshoot (capped). The hit point is then
            // clamped to the band so the selection only ever extends to the
            // edge and grows as the view scrolls.
            float over_x = 0.0f, over_y = 0.0f;
            if (mx < band.x) over_x = mx - band.x;
            else if (mx > band.x + band.w) over_x = mx - (band.x + band.w);
            if (my < band.y) over_y = my - band.y;
            else if (my > band.y + band.h) over_y = my - (band.y + band.h);
            over_x = wlx_clampf(over_x, -WLX_TEXT_DRAG_SCROLL_MAX_OVERSHOOT, WLX_TEXT_DRAG_SCROLL_MAX_OVERSHOOT);
            over_y = wlx_clampf(over_y, -WLX_TEXT_DRAG_SCROLL_MAX_OVERSHOOT, WLX_TEXT_DRAG_SCROLL_MAX_OVERSHOOT);
            // The first frame past the edge steps nothing: its frame time
            // can be a whole rest, which would land in one jump. From the
            // next frame on the step follows the frame time.
            float scroll_dt = st->drag_scrolling ? wlx_frame_time(ctx) : 0.0f;
            st->drag_scrolling = ops->auto_scroll(ops->user, over_x, over_y, scroll_dt);
            // While the view can still move toward a pointer held past the
            // band, the next frame scrolls it further with no pointer
            // motion: ask for it. A view at its end, or one that cannot
            // scroll, asks for nothing.
            if (st->drag_scrolling) wlx_request_frame(ctx);

            // The band's far edges map to the line or character past the
            // window, as for a press: clamp to the last pixel inside, so
            // the caret stays on what the band shows.
            float hit_x = mx;
            if (ops->clamp_drag_x) {
                hit_x = wlx_clampf(hit_x, band.x, band.x + band.w - 1.0f);
            }
            float hit_y = my;
            hit_y = wlx_clampf(hit_y, band.y, band.y + band.h - 1.0f);
            size_t hit = ops->hit(ops->user, hit_x, hit_y);
            if (hit != st->cursor_pos) {
                st->cursor_pos = hit;
                st->cursor_blink_time = 0.0f;
                st->preferred_x_valid = false;
                changed = true;
            }
        } else {
            wlx_text_edit_gesture_end(st);
        }
    }
    return changed;
}





// ============================================================================
// Widgets
//
// Every widget, in the order the public part declares them: W1 resolve and
// chrome helpers (the theme presets and fallbacks, opacity, visual state), W2
// image content, W3 leaf widgets, W4 text-field shared code, W5 inputbox, W6
// scroll panels, W7 popups, W8 compound widgets.
// ============================================================================

// ----------------------------------------------------------------------------
// W1 Resolve and chrome helpers
//
// The theme presets and the fallbacks for knobs a theme leaves unset, then
// opacity, the disabled and hover visual state, roundness, typography and
// border resolution, and the face macro the button-like widgets share.
// ----------------------------------------------------------------------------

// Shared default for disabled-state alpha multiplier across built-in presets.
// A custom theme that leaves `disabled_opacity` at 0 gets no multiply; the
// built-in presets opt into this dim treatment.
#define WLX_DEFAULT_DISABLED_OPACITY 0.55f

const WLX_Theme wlx_theme_dark = {
    .background       = { 27,  27,  27, 255},
    .foreground       = {200, 200, 200, 255},
    .surface          = { 40,  40,  40, 255},
    .border           = { 60,  60,  60, 255},
    .border_width     = 0,
    .accent           = { 90, 140, 210, 255},
    .font              = WLX_FONT_DEFAULT,
    .font_size        = 16,
    .padding          = 0,
    .roundness        = 0,
    .rounded_segments = 0,
    .min_rounded_segments = 16,
    .hover_brightness = 0.08f,
    .disabled_brightness = -0.35f,
    .opacity          = WLX_UNSET,
    .disabled_opacity = WLX_DEFAULT_DISABLED_OPACITY,
    .input = {
        .border_focus = { 90, 140, 210, 255},
        .cursor       = {200, 200, 200, 255},
        .selection    = { 90, 140, 210,  90},
        .border_width = 0.5f,
    },
    .slider = {
        .track        = { 50,  50,  50, 255},
        .thumb        = {170, 170, 170, 255},
        .label        = {200, 200, 200, 255},
        .track_height = 6.0f,
        .thumb_width  = 14.0f,
    },
    .checkbox = {
        .check  = {170, 170, 170, 255},
        .border = { 60,  60,  60, 255},
        .border_width = 0.5f,
    },
    .toggle = {
        .track        = {0},
        .track_active = { 90, 140, 210, 255},
        .thumb        = {0},
    },
    .radio = {
        .ring         = {0},
        .fill         = {0},
        .label        = {0},
        .border_width = 1.5f,
    },
    .progress = {
        .track        = { 50,  50,  50, 255},
        .fill         = { 90, 140, 210, 255},
        .track_height = 6.0f,
    },
    .scrollbar = {
        .bar   = { 50,  50,  50, 255},
        .width = 10.0f,
    },
};

const WLX_Theme wlx_theme_light = {
    .background       = {245, 246, 250, 255},
    .foreground       = { 30,  35,  50, 255},
    .surface          = {255, 255, 255, 255},
    .border           = {185, 190, 210, 255},
    .border_width     = 0,
    .accent           = { 55,  80, 190, 255},
    .font              = WLX_FONT_DEFAULT,
    .font_size        = 16,
    .padding          = 0,
    .roundness        = 0,
    .rounded_segments = 0,
    .min_rounded_segments = 16,
    .hover_brightness = -0.08f,
    .disabled_brightness = 0.30f,
    .opacity          = WLX_UNSET,
    .disabled_opacity = WLX_DEFAULT_DISABLED_OPACITY,
    .input = {
        .border_focus = { 55,  80, 190, 255},
        .cursor       = { 30,  35,  50, 255},
        .selection    = { 55,  80, 190,  60},
        .border_width = 0.5f,
    },
    .slider = {
        .track        = {210, 215, 225, 255},
        .thumb        = { 55,  80, 190, 255},
        .label        = { 30,  35,  50, 255},
        .track_height = 6.0f,
        .thumb_width  = 14.0f,
    },
    .checkbox = {
        .check  = { 55,  80, 190, 255},
        .border = {185, 190, 210, 255},
        .border_width = 0.5f,
    },
    .toggle = {
        .track        = {0},
        .track_active = { 55,  80, 190, 255},
        .thumb        = {0},
    },
    .radio = {
        .ring         = {0},
        .fill         = {0},
        .label        = {0},
        .border_width = 1.5f,
    },
    .progress = {
        .track        = {210, 215, 225, 255},
        .fill         = { 55,  80, 190, 255},
        .track_height = 6.0f,
    },
    .scrollbar = {
        .bar   = {200, 205, 220, 255},
        .width = 10.0f,
    },
};

const WLX_Theme wlx_theme_glass = {
    .background       = {  6,   8,  20, 255},
    .foreground       = {210, 215, 235, 255},
    .surface          = { 14,  18,  35, 220},
    .border           = { 50,  60, 100, 180},
    .border_width     = 0,
    .accent           = { 90, 110, 200, 255},
    .font             = WLX_FONT_DEFAULT,
    .font_size        = 16,
    .padding          = 0,
    .roundness        = 0,
    .rounded_segments = 0,
    .min_rounded_segments = 16,
    .hover_brightness = 0.05f,
    .disabled_brightness = -0.25f,
    .opacity          = WLX_UNSET,
    .disabled_opacity = WLX_DEFAULT_DISABLED_OPACITY,
    .input = {
        .border_focus = { 90, 110, 200, 255},
        .cursor       = {210, 215, 235, 255},
        .selection    = { 90, 110, 200, 100},
        .border_width = 1.2f,
    },
    .slider = {
        .track        = { 20,  28,  60, 200},
        .thumb        = {210, 215, 235, 255},
        .label        = {190, 195, 215, 255},
        .track_height = 6.0f,
        .thumb_width  = 14.0f,
    },
    .checkbox = {
        .check  = {210, 215, 235, 255},
        .border = { 50,  60, 100, 180},
        .border_width = 1.2f,
    },
    .toggle = {
        .track        = {0},
        .track_active = { 90, 110, 200, 255},
        .thumb        = {0},
    },
    .radio = {
        .ring         = {0},
        .fill         = {0},
        .label        = {0},
        .border_width = 1.5f,
    },
    .progress = {
        .track        = { 20,  28,  60, 200},
        .fill         = { 90, 110, 200, 255},
        .track_height = 6.0f,
    },
    .scrollbar = {
        .bar   = { 30,  38,  65, 200},
        .width = 10.0f,
    },
};

// The theme's per-widget overrides that fall back to a global or a fixed
// size: a zero colour or a size <= 0 takes the fallback the field's comment
// names. Read through these at every use rather than resolved once, since
// the theme pointer may change within a frame.
static const float WLX_THEME_SLIDER_TRACK_HEIGHT = 6.0f;
static const float WLX_THEME_SLIDER_THUMB_WIDTH  = 14.0f;
// Scrollbar strip width when the theme leaves its knob unset.
static const float WLX_SCROLLBAR_FALLBACK_WIDTH  = 10.0f;
// Toggle track width as a multiple of its height, and the thumb's inset as
// a fraction of the track height, when the theme leaves them unset.
static const float WLX_TOGGLE_TRACK_RATIO_FALLBACK = 2.0f;
static const float WLX_TOGGLE_THUMB_INSET_FALLBACK = 0.15f;
// The selected radio's fill inset, as a fraction of the ring size, when the
// theme leaves it unset.
static const float WLX_RADIO_SELECTED_INSET_FALLBACK = 0.25f;
// Gap between progress segments, in px, when the theme leaves it unset.
static const float WLX_PROGRESS_SEGMENT_GAP_FALLBACK = 2.0f;
// Alpha of the accent a text selection falls back to on a custom theme that
// predates the selection colour, so the highlight is never invisible.
static const uint8_t WLX_TEXT_SELECTION_FALLBACK_ALPHA = 90;

// The gap between a widget's glyph or image and its label, as a fraction of
// the font size ("half an em"): the glyph row's label gap, the image-text
// gap, the slider's label gap.
static const float WLX_TEXT_GAP_EM = 0.5f;
// A secondary part's hover tint (a toggle's thumb, a slider's thumb, a text
// field's fill) as a fraction of the widget's hover brightness.
static const float WLX_SUBTLE_HOVER_FACTOR = 0.5f;

static inline WLX_Color wlx_theme_input_border_focus(const WLX_Theme *t) {
    return wlx_color_or(t->input.border_focus, t->accent);
}
static inline WLX_Color wlx_theme_input_cursor(const WLX_Theme *t) {
    return wlx_color_or(t->input.cursor, t->foreground);
}
// Midway between the surface the track sits on and the border colour.
static inline WLX_Color wlx_theme_slider_track(const WLX_Theme *t) {
    return wlx_color_is_zero(t->slider.track)
        ? wlx_color_lerp(t->surface, t->border, 0.5f) : t->slider.track;
}
static inline WLX_Color wlx_theme_slider_thumb(const WLX_Theme *t) {
    return wlx_color_or(t->slider.thumb, t->foreground);
}
static inline WLX_Color wlx_theme_slider_label(const WLX_Theme *t) {
    return wlx_color_or(t->slider.label, t->foreground);
}
static inline float wlx_theme_slider_track_height(const WLX_Theme *t) {
    return t->slider.track_height > 0.0f ? t->slider.track_height : WLX_THEME_SLIDER_TRACK_HEIGHT;
}
static inline float wlx_theme_slider_thumb_width(const WLX_Theme *t) {
    return t->slider.thumb_width > 0.0f ? t->slider.thumb_width : WLX_THEME_SLIDER_THUMB_WIDTH;
}
static inline WLX_Color wlx_theme_checkbox_check(const WLX_Theme *t) {
    return wlx_color_or(t->checkbox.check, t->foreground);
}
static inline WLX_Color wlx_theme_radio_label(const WLX_Theme *t) {
    return wlx_color_or(t->radio.label, t->foreground);
}
static inline float wlx_theme_scrollbar_width(const WLX_Theme *t) {
    return t->scrollbar.width > 0.0f ? t->scrollbar.width : WLX_SCROLLBAR_FALLBACK_WIDTH;
}
static inline WLX_Color wlx_theme_toggle_track(const WLX_Theme *t) {
    return wlx_color_or(t->toggle.track, wlx_theme_slider_track(t));
}
static inline WLX_Color wlx_theme_toggle_track_active(const WLX_Theme *t) {
    return wlx_color_or(t->toggle.track_active, t->accent);
}
static inline WLX_Color wlx_theme_toggle_thumb(const WLX_Theme *t) {
    return wlx_color_or(t->toggle.thumb, t->foreground);
}
static inline float wlx_theme_toggle_track_ratio(const WLX_Theme *t) {
    return t->toggle.track_to_height_ratio > 0.0f ? t->toggle.track_to_height_ratio
                                                  : WLX_TOGGLE_TRACK_RATIO_FALLBACK;
}
static inline float wlx_theme_toggle_thumb_inset(const WLX_Theme *t) {
    return t->toggle.thumb_inset_ratio > 0.0f ? t->toggle.thumb_inset_ratio
                                              : WLX_TOGGLE_THUMB_INSET_FALLBACK;
}
static inline WLX_Color wlx_theme_radio_ring(const WLX_Theme *t) {
    return wlx_color_or(t->radio.ring, t->border);
}
static inline WLX_Color wlx_theme_radio_fill(const WLX_Theme *t) {
    return wlx_color_or(t->radio.fill, t->accent);
}
static inline float wlx_theme_radio_selected_inset(const WLX_Theme *t) {
    return t->radio.selected_inset_ratio > 0.0f ? t->radio.selected_inset_ratio
                                                : WLX_RADIO_SELECTED_INSET_FALLBACK;
}
static inline WLX_Color wlx_theme_progress_track(const WLX_Theme *t) {
    return wlx_color_or(t->progress.track, wlx_theme_slider_track(t));
}
static inline WLX_Color wlx_theme_progress_fill(const WLX_Theme *t) {
    return wlx_color_or(t->progress.fill, t->accent);
}
static inline float wlx_theme_progress_track_height(const WLX_Theme *t) {
    return t->progress.track_height > 0 ? t->progress.track_height
                                        : wlx_theme_slider_track_height(t);
}
static inline float wlx_theme_progress_segment_gap(const WLX_Theme *t) {
    return t->progress.segment_gap > 0 ? t->progress.segment_gap
                                       : WLX_PROGRESS_SEGMENT_GAP_FALLBACK;
}
// A custom theme that predates the selection colour falls back to a
// translucent accent.
static inline WLX_Color wlx_theme_input_selection(const WLX_Theme *t) {
    if (!wlx_color_is_zero(t->input.selection)) return t->input.selection;
    WLX_Color c = t->accent;
    c.a = WLX_TEXT_SELECTION_FALLBACK_ALPHA;
    return c;
}

// Resolve widget opacity: if the per-widget value is unset (< 0), default to
// fully opaque; then multiply by theme-level and context-stack opacity.
static inline float wlx_resolve_opacity(float opt_opacity, float theme_opacity, float ctx_opacity) {
    if (opt_opacity < 0.0f) opt_opacity = 1.0f;
    float t = (theme_opacity < 0.0f) ? 1.0f : theme_opacity;
    return opt_opacity * t * ctx_opacity;
}

// Convenience wrapper: reads theme->opacity and context opacity stack automatically.
static inline float wlx_resolve_opacity_for(const WLX_Context *ctx, float opt_opacity) {
    return wlx_resolve_opacity(opt_opacity, ctx->theme->opacity, wlx_opacity(ctx));
}

// Apply a resolved opacity value to a variadic list of WLX_Color pointers.
#define WLX_APPLY_OPACITY(opacity, /*WLX_Color* args*/ ...) do { \
    WLX_Color *_cs[] = { __VA_ARGS__ };                          \
    for (size_t _i = 0; _i < sizeof(_cs)/sizeof(_cs[0]); ++_i)  \
        *_cs[_i] = wlx_color_apply_opacity(*_cs[_i], (opacity)); \
} while (0)

// Apply disabled-state visual transforms in place when `disabled` is true.
// Each color is shifted by `theme->disabled_brightness` (skipped when the
// theme value is WLX_UNSET; a {0} color means none and stays {0}, or a
// brightening theme would turn an unset gradient or shadow into a
// transparent one), and `*opacity_ptr` is multiplied by
// `theme->disabled_opacity` (skipped when the theme value is negative).
// Intended to run after opacity resolution and before WLX_APPLY_OPACITY so
// the adjusted opacity is premultiplied into color alphas downstream.
#define WLX_APPLY_DISABLED(theme, disabled, opacity_ptr, /*WLX_Color* args*/ ...) do { \
    if (disabled) {                                                                    \
        const WLX_Theme *_wd_t = (theme);                                              \
        float _wd_b = _wd_t->disabled_brightness;                                      \
        if (!wlx_is_float_unset(_wd_b)) {                                              \
            WLX_Color *_wd_cs[] = { __VA_ARGS__ };                                     \
            for (size_t _wd_i = 0; _wd_i < sizeof(_wd_cs)/sizeof(_wd_cs[0]); ++_wd_i)  \
                if (!wlx_color_is_zero(*_wd_cs[_wd_i]))                                \
                    *_wd_cs[_wd_i] = wlx_color_brightness(*_wd_cs[_wd_i], _wd_b);      \
        }                                                                              \
        float _wd_o = _wd_t->disabled_opacity;                                         \
        if (_wd_o >= 0.0f && (opacity_ptr) != NULL) {                                  \
            *(opacity_ptr) = *(opacity_ptr) * _wd_o;                                   \
        }                                                                              \
    }                                                                                  \
} while (0)

// Unified resolver tail: resolve opacity, apply disabled-state transforms,
// then premultiply opacity into the color list. The color list is named
// exactly once, eliminating the "added a color to one list but forgot the
// other" drift target. Pass `disabled = false` for purely decorative
// resolvers (label, progress, image, widget, scroll-panel) so the call
// shape is symmetric across all widgets.
#define WLX_RESOLVE_VISUAL_STATE(ctx, opt_ptr, disabled, /*WLX_Color* args*/ ...) do { \
    (opt_ptr)->opacity = wlx_resolve_opacity_for((ctx), (opt_ptr)->opacity);           \
    WLX_APPLY_DISABLED((ctx)->theme, (disabled), &(opt_ptr)->opacity, __VA_ARGS__);    \
    WLX_APPLY_OPACITY((opt_ptr)->opacity, __VA_ARGS__);                                \
} while (0)

static inline void wlx_resolve_roundness(const WLX_Theme *theme,
                                          float *roundness,
                                          int *segments)
{
    if (wlx_is_negative_unset(*roundness)) *roundness = theme->roundness;
    if (*segments < 0)                     *segments  = theme->rounded_segments;
}

// Resolve common text/font fields against theme defaults.
// min_height is set to font_size if still unset after font_size resolution.
static inline void wlx_resolve_typography(const WLX_Theme *theme,
    WLX_Font *font, int *font_size, float *min_height)
{
    if (*font      == WLX_FONT_DEFAULT) *font      = theme->font;
    if (*font_size <= 0)                *font_size = theme->font_size;
    if (*min_height <= 0)               *min_height = (float)*font_size;
}

// Resolve common border/roundness fields against theme defaults.
// Wraps wlx_resolve_roundness so callers need only one call for all four.
static inline void wlx_resolve_border(const WLX_Theme *theme,
    WLX_Color *border_color, float *border_width,
    float *roundness, int *rounded_segments)
{
    if (wlx_color_is_zero(*border_color))       *border_color = theme->border;
    if (wlx_is_negative_unset(*border_width))  *border_width = theme->border_width;
    wlx_resolve_roundness(theme, roundness, rounded_segments);
}

static void wlx_resolve_opt_widget(const WLX_Context *ctx, WLX_Widget_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;
    wlx_resolve_border(theme, &opt->border_color, &opt->border_width, &opt->roundness, &opt->rounded_segments);
    WLX_RESOLVE_VISUAL_STATE(ctx, opt, false,
        &opt->back_color, WLX_BORDER_VISUAL_COLORS(opt));
}

// The face fallbacks the button-like widgets share - the button, the
// dropdown and the menu button: front and back colours, typography, border
// and hover brightness. Not for the menu or the tooltip, which have no
// sizing fields (their min_height is a throwaway).
#define WLX_RESOLVE_FACE(theme, opt) do { \
    if (wlx_color_is_zero((opt)->front_color)) (opt)->front_color = (theme)->foreground; \
    if (wlx_color_is_zero((opt)->back_color))  (opt)->back_color  = (theme)->surface;    \
    wlx_resolve_typography((theme), &(opt)->font, &(opt)->font_size, &(opt)->min_height); \
    wlx_resolve_border((theme), &(opt)->border_color, &(opt)->border_width,              \
        &(opt)->roundness, &(opt)->rounded_segments);                                    \
    if (wlx_is_float_unset((opt)->hover_brightness))                                     \
        (opt)->hover_brightness = (theme)->hover_brightness;                             \
} while (0)

// ----------------------------------------------------------------------------
// W2 Image content
//
// A widget's image-and-text content: where the image goes, how it scales into
// its box, and drawing it clipped to the content rect.
// ----------------------------------------------------------------------------

// Content payload for image-capable text widgets (label, button): everything
// wlx_draw_widget_content needs to emit the image and/or text block into a
// content rect.
typedef struct {
    WLX_Texture         texture;
    WLX_Rect            texture_src;
    WLX_Image_Scale     texture_scale;
    WLX_Color           texture_tint;
    WLX_Image_Placement image_placement;
    float               image_size;
    float               image_text_gap;
    int                 font_size;  // auto-image-size basis: the resolved
                                    // widget font size, which may differ from
                                    // ts.font_size when a style aggregate wins
    WLX_Align           align;
    bool                wrap;
    WLX_Vertical_Metric vmetric;
} WLX_Widget_Content;

// Shared resolver tail for image-capable text widgets: default tint and
// font-relative image/text gap. image_size <= 0 stays unresolved; it is
// resolved against the content rect at draw time.
static inline void wlx_resolve_widget_content(WLX_Color *texture_tint,
    float *image_text_gap, int font_size)
{
    if (wlx_color_is_zero(*texture_tint)) *texture_tint = WLX_WHITE;
    if (wlx_is_negative_unset(*image_text_gap)) *image_text_gap = (float)font_size * WLX_TEXT_GAP_EM;
}

// Resolve drawing rects for an image fitted into a target rect using the
// given scale mode and alignment. Inputs: target rect to fit into and a
// normalized source rect (w, h > 0). Outputs: source rect to sample (FILL
// may crop) and destination rect to draw into. Shared between wlx_image
// and the image branch of wlx_button.
static void wlx_resolve_image_fit(
    WLX_Rect target,
    WLX_Rect src,
    WLX_Image_Scale scale,
    WLX_Align align,
    WLX_Rect *out_src,
    WLX_Rect *out_dst)
{

    WLX_Rect s = src;
    WLX_Rect dst = target;
    switch (scale) {
        case WLX_IMAGE_SCALE_STRETCH:
            dst = target;
            break;

        case WLX_IMAGE_SCALE_NONE:
            dst = wlx_align_rect(target, s.w, s.h, align);
            break;

        case WLX_IMAGE_SCALE_FIT: {
            float sx = target.w / s.w;
            float sy = target.h / s.h;
            float k  = sx < sy ? sx : sy;
            dst = wlx_align_rect(target, s.w * k, s.h * k, align);
            break;
        }

        case WLX_IMAGE_SCALE_FILL: {
            // Narrow s to match target's aspect; align selects which edge survives.
            if (target.h > 0 && s.h > 0) {
                float t_aspect = target.w / target.h;
                float s_aspect = s.w  / s.h;
                if (s_aspect > t_aspect) {
                    float new_w = s.h * t_aspect;
                    switch (align) {
                        case WLX_LEFT: case WLX_TOP_LEFT: case WLX_BOTTOM_LEFT:
                            break;
                        case WLX_RIGHT: case WLX_TOP_RIGHT: case WLX_BOTTOM_RIGHT:
                            s.x += (s.w - new_w);
                            break;
                        default:
                            s.x += (s.w - new_w) * 0.5f;
                            break;
                    }
                    s.w = new_w;
                } else if (s_aspect < t_aspect) {
                    float new_h = s.w / t_aspect;
                    switch (align) {
                        case WLX_TOP: case WLX_TOP_LEFT: case WLX_TOP_RIGHT: case WLX_TOP_CENTER:
                            break;
                        case WLX_BOTTOM: case WLX_BOTTOM_LEFT: case WLX_BOTTOM_RIGHT: case WLX_BOTTOM_CENTER:
                            s.y += (s.h - new_h);
                            break;
                        default:
                            s.y += (s.h - new_h) * 0.5f;
                            break;
                    }
                    s.h = new_h;
                }
            }
            dst = target;
            break;
        }
    }
    *out_src = s;
    *out_dst = dst;
}

// True when a widget option carries a drawable texture.
static inline bool wlx_widget_has_image(WLX_Texture texture) {
    return texture.width > 0 && texture.height > 0;
}

// Resolve a widget's image source rect. An unset texture_src (w/h <= 0)
// means use the full texture.
static inline WLX_Rect wlx_widget_image_src(WLX_Texture texture, WLX_Rect texture_src) {
    WLX_Rect s = texture_src;
    if (s.w <= 0 || s.h <= 0) {
        s = (WLX_Rect){ 0, 0, (float)texture.width, (float)texture.height };
    }
    return s;
}

// Compute a reserved square size for a widget's image content.
//   image_size > 0      -> caller-specified, used as-is.
//   has_text + horiz    -> derived from font_size, clamped to widget height.
//   has_text + vert     -> derived from font_size, clamped to widget width.
//   image-only          -> smaller of widget width/height.
static inline float wlx_widget_auto_image_size(
    float image_size,
    WLX_Image_Placement placement,
    WLX_Rect widget_rect,
    float font_size,
    bool has_text)
{
    if (image_size > 0) return image_size;

    if (!has_text) {
        float m = widget_rect.w < widget_rect.h ? widget_rect.w : widget_rect.h;
        return m > 0 ? m : 0;
    }
    float s = font_size * 1.5f;

    bool horizontal = (placement == WLX_IMAGE_PLACEMENT_LEFT || placement == WLX_IMAGE_PLACEMENT_RIGHT);

    float clamp = horizontal ? widget_rect.h : widget_rect.w;
    if (clamp > 0 && s > clamp) s = clamp;

    return s > 0 ? s : 0;
}

// Intrinsic content width of an image-capable text widget: measured text
// plus the image band for side placements, or the wider of the two for
// TOP/BOTTOM (the image stacks over the text column there). Callers add
// resolved padding.
static inline float wlx_intrinsic_text_image_width(WLX_Context *ctx,
    const char *text, size_t len, WLX_Text_Style ts,
    WLX_Texture texture, WLX_Rect texture_src, float image_size,
    WLX_Image_Placement image_placement, float image_text_gap)
{
    float text_w = wlx_intrinsic_text_width_slice(ctx, text, len, ts);
    float img_w = 0.0f;
    if (texture.width > 0) {
        // With text, the face reserves the auto band (image_size, else a
        // font-derived band) - a zero rect disables the draw-time clamp, so
        // the result stays a pure function of content. Without text the
        // face fills the cell; the texture is the only content-derived
        // width an intrinsic can report.
        img_w = (text_w > 0.0f)
            ? wlx_widget_auto_image_size(image_size, image_placement,
                                         (WLX_Rect){0}, (float)ts.font_size, true)
            : ((image_size > 0.0f) ? image_size
               : (texture_src.w > 0.0f) ? texture_src.w : (float)texture.width);
    }
    if (img_w <= 0.0f) return text_w;
    if (image_placement == WLX_IMAGE_PLACEMENT_TOP
        || image_placement == WLX_IMAGE_PLACEMENT_BOTTOM) {
        return text_w > img_w ? text_w : img_w;
    }
    return text_w + ((text_w > 0.0f) ? image_text_gap : 0.0f) + img_w;
}

// Compute image and text rects for an image+text widget. The combined block
// (image + gap + text) is aligned inside widget_rect using `align`; the
// reserved image rect is square (image_size x image_size) and centered on
// the cross axis within the block.
static inline void wlx_widget_layout_image_text(
    WLX_Rect widget_rect,
    WLX_Image_Placement placement,
    float image_size,
    float gap,
    float text_w,
    float text_h,
    WLX_Align align,
    WLX_Rect *out_image_rect,
    WLX_Rect *out_text_rect)
{
    bool horizontal = (placement == WLX_IMAGE_PLACEMENT_LEFT || placement == WLX_IMAGE_PLACEMENT_RIGHT);

    float block_w, block_h;
    if (horizontal) {
        block_w = image_size + gap + text_w;
        block_h = image_size > text_h ? image_size : text_h;
    } else {
        block_w = image_size > text_w ? image_size : text_w;
        block_h = image_size + gap + text_h;
    }
    if (block_w > widget_rect.w) block_w = widget_rect.w;
    if (block_h > widget_rect.h) block_h = widget_rect.h;
    if (block_w < 0) block_w = 0;
    if (block_h < 0) block_h = 0;

    WLX_Rect block = wlx_align_rect(widget_rect, block_w, block_h, align);

    WLX_Rect img, txt;
    if (horizontal) {
        float img_y = block.y + (block.h - image_size) * 0.5f;
        if (img_y < block.y) img_y = block.y;
        float available_text_w = block.w - image_size - gap;
        if (available_text_w < 0) available_text_w = 0;
        if (placement == WLX_IMAGE_PLACEMENT_LEFT) {
            img = (WLX_Rect){ block.x, img_y, image_size, image_size };
            txt = (WLX_Rect){ block.x + image_size + gap, block.y, available_text_w, block.h };
        } else {
            txt = (WLX_Rect){ block.x, block.y, available_text_w, block.h };
            img = (WLX_Rect){ block.x + available_text_w + gap, img_y, image_size, image_size };
        }
    } else {
        float img_x = block.x + (block.w - image_size) * 0.5f;
        if (img_x < block.x) img_x = block.x;
        float available_text_h = block.h - image_size - gap;
        if (available_text_h < 0) available_text_h = 0;
        if (placement == WLX_IMAGE_PLACEMENT_TOP) {
            img = (WLX_Rect){ img_x, block.y, image_size, image_size };
            txt = (WLX_Rect){ block.x, block.y + image_size + gap, block.w, available_text_h };
        } else {
            txt = (WLX_Rect){ block.x, block.y, block.w, available_text_h };
            img = (WLX_Rect){ img_x, block.y + available_text_h + gap, image_size, image_size };
        }
    }

    *out_image_rect = img;
    *out_text_rect = txt;
}

// Crop a textured blit (src -> dst) to `bounds` geometrically, without a
// scissor: intersect dst with bounds, then narrow src proportionally so the
// surviving destination still samples the matching sub-rectangle of the
// source. Returns false when dst falls fully outside bounds (nothing to draw).
// This lets a fixed-size image keep its requested size and crop at the widget
// edge when the widget is squeezed below it, instead of scaling the image down.
// A blit already inside bounds is left untouched (intersection is a no-op).
static bool wlx_clip_textured_blit(WLX_Rect bounds, WLX_Rect *src, WLX_Rect *dst) {
    float x0 = dst->x > bounds.x ? dst->x : bounds.x;
    float y0 = dst->y > bounds.y ? dst->y : bounds.y;
    float dx1 = dst->x + dst->w, dy1 = dst->y + dst->h;
    float bx1 = bounds.x + bounds.w, by1 = bounds.y + bounds.h;
    float x1 = dx1 < bx1 ? dx1 : bx1;
    float y1 = dy1 < by1 ? dy1 : by1;
    // Strict: a zero-extent overlap (edge-touching, or a degenerate zero-size
    // destination already inside bounds) still draws as a harmless no-op, the
    // same as before clipping; only a strictly negative overlap (dst entirely
    // past an edge) is dropped, which would otherwise flip the rect.
    if (x1 < x0 || y1 < y0) return false;

    if (dst->w > 0) {
        float sx = src->w / dst->w;
        src->x += (x0 - dst->x) * sx;
        src->w  = (x1 - x0) * sx;
    }
    if (dst->h > 0) {
        float sy = src->h / dst->h;
        src->y += (y0 - dst->y) * sy;
        src->h  = (y1 - y0) * sy;
    }
    dst->x = x0; dst->y = y0;
    dst->w = x1 - x0; dst->h = y1 - y0;
    return true;
}

// Emit the content of an image-capable text widget into its content rect.
// Three branches: image + text (measure text, auto-size the image, lay out
// the combined block, fit, draw both), image only, text only. No text and no
// image draws nothing; the chrome-only contract stays with the caller. In the
// image + text branch the image keeps its requested size and is cropped to
// content_rect on overflow (widget drawing is not scissored), so a squeezed
// control clips its glyph at the edge rather than shrinking it.
static void wlx_draw_widget_content(WLX_Context *ctx, WLX_Rect content_rect,
    const char *text, size_t text_len, WLX_Text_Style ts, WLX_Widget_Content c)
{
    bool has_text  = text_len > 0;
    bool has_image = wlx_widget_has_image(c.texture);

    if (has_image && has_text) {
        float text_w = 0.0f, text_h = 0.0f;
        wlx_measure_text_slice(ctx, text, text_len, ts, &text_w, &text_h);

        float image_size = wlx_widget_auto_image_size(c.image_size, c.image_placement,
            content_rect, (float)c.font_size, true);

        WLX_Rect image_rect, text_rect;
        wlx_widget_layout_image_text(content_rect, c.image_placement, image_size,
            c.image_text_gap, text_w, text_h, c.align, &image_rect, &text_rect);

        WLX_Rect src = wlx_widget_image_src(c.texture, c.texture_src);
        WLX_Rect tex_src, tex_dst;
        wlx_resolve_image_fit(image_rect, src, c.texture_scale, WLX_CENTER, &tex_src, &tex_dst);
        if (wlx_clip_textured_blit(content_rect, &tex_src, &tex_dst))
            wlx_draw_texture(ctx, c.texture, tex_src, tex_dst, c.texture_tint);

        wlx_draw_text_fitted_slice(ctx, text_rect, text, text_len, ts,
            (WLX_Text_Prepare_Opt){ .align = c.align, .wrap = c.wrap, .vmetric = c.vmetric });
    } else if (has_image) {
        // image-only sizes its target through wlx_align_rect, which already
        // clamps to content_rect, so the draw cannot overflow the widget and
        // needs no extra crop.
        WLX_Rect target = (c.image_size > 0)
            ? wlx_align_rect(content_rect, c.image_size, c.image_size, c.align)
            : content_rect;
        WLX_Rect src = wlx_widget_image_src(c.texture, c.texture_src);
        WLX_Rect tex_src, tex_dst;
        wlx_resolve_image_fit(target, src, c.texture_scale, c.align, &tex_src, &tex_dst);
        wlx_draw_texture(ctx, c.texture, tex_src, tex_dst, c.texture_tint);
    } else if (has_text) {
        wlx_draw_text_fitted_slice(ctx, content_rect, text, text_len, ts,
            (WLX_Text_Prepare_Opt){ .align = c.align, .wrap = c.wrap, .vmetric = c.vmetric });
    }
}

// ----------------------------------------------------------------------------
// W3 Leaf widgets
//
// The generic widget and the slot rect; label and button; the glyph-widget
// frame checkbox, toggle and radio share; then slider, progress, separator
// and image.
// ----------------------------------------------------------------------------

WLXDEF void wlx_widget_impl(WLX_Context *ctx, WLX_Widget_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_widget", "wlx_widget_opt_defaults", file, line);
    wlx_resolve_opt_widget(ctx, &opt);

    // Prologue: open the widget call and resolve its interaction
    WLX_Widget_Call call = wlx_widget_open(ctx, opt.id, WLX_WIDGET_LAYOUT(opt), file, line);
    WLX_Rect wr = call.rect;

    // wlx_widget intentionally does not carry .disabled (the coverage
    // table under "Disabled state" in WIDGETS.md); the _for form with
    // disabled=false keeps the call shape consistent with the
    // disabled-aware widgets and makes a future opt-in a one-line
    // change.
    WLX_Interaction inter = wlx_get_interaction_for(
        ctx,
        wr,
        WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD
            | WLX_INTERACT_TAB_SKIP,
        false,
        file, line
    );

    opt.back_color = wlx_color_hover_tint(
        opt.back_color, inter.hover, inter.disabled, ctx->theme->hover_brightness);
    opt.border_color = wlx_color_hover_tint(
        opt.border_color, inter.hover, inter.disabled, ctx->theme->hover_brightness);

    wlx_draw_box(ctx, wr, WLX_WIDGET_CHROME(ctx, opt, opt.back_color, inter.hover, inter.disabled));

    // Epilogue: close the widget call
    wlx_widget_close(ctx, call);
}

// wlx_widget's slot handling with nothing drawn and no interaction: the
// frame takes the slot and reports the given size.
WLXDEF WLX_Rect wlx_slot_rect_impl(WLX_Context *ctx, WLX_Slot_Rect_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_slot_rect", "wlx_slot_rect_opt_defaults", file, line);
    WLX_Widget_Layout ly = {
        .pos = opt.pos, .span = opt.span, .padding = opt.padding,
        .padding_top = opt.padding_top, .padding_right = opt.padding_right,
        .padding_bottom = opt.padding_bottom, .padding_left = opt.padding_left,
        .width = opt.width, .height = opt.height,
        .align = WLX_LEFT, .overflow = false, .given_only = true,
    };
    WLX_Widget_Call call = wlx_widget_open(ctx, NULL, ly, file, line);
    wlx_widget_close(ctx, call);
    return call.rect;
}

static void wlx_resolve_opt_label(const WLX_Context *ctx, WLX_Label_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;
    // .style is a second spelling of the typography fields: when it is set
    // (font_size > 0) it replaces them here, so the minimum height, the
    // intrinsic width, the image gap and the draw all read one set. A zero
    // style colour leaves front_color as it is.
    if (opt->style.font_size > 0) {
        opt->font      = opt->style.font;
        opt->font_size = opt->style.font_size;
        opt->spacing   = opt->style.spacing;
        if (!wlx_color_is_zero(opt->style.color)) opt->front_color = opt->style.color;
    }
    if (wlx_color_is_zero(opt->front_color)) opt->front_color = theme->foreground;
    if (wlx_color_is_zero(opt->back_color))  opt->back_color  = theme->surface;
    wlx_resolve_typography(theme, &opt->font, &opt->font_size, &opt->min_height);
    wlx_resolve_border(theme, &opt->border_color, &opt->border_width, &opt->roundness, &opt->rounded_segments);

    wlx_resolve_widget_content(&opt->texture_tint, &opt->image_text_gap, opt->font_size);

    WLX_RESOLVE_VISUAL_STATE(ctx, opt, false,
        &opt->front_color, &opt->back_color, &opt->texture_tint, WLX_BORDER_VISUAL_COLORS(opt));
}

WLXDEF void wlx_label_impl(WLX_Context *ctx, const char *text, WLX_Label_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_label", "wlx_label_opt_defaults", file, line);
#ifdef WLX_DEBUG
    int _wlx_label_user_font_size = opt.font_size;
#endif
    wlx_resolve_opt_label(ctx, &opt);

    size_t text_len = (text != NULL) ? strlen(text) : 0;
    WLX_Widget_Layout wly = WLX_WIDGET_LAYOUT(opt);
    if (wlx_widget_wants_intrinsic_width(ctx, &wly)) {
        // Single-line unwrapped measure even under .wrap: the contribution
        // is a pure function of content, so a fit slot sized to it renders
        // the text unwrapped (a MAX clamp wraps inside the clamp, stably).
        WLX_Text_Style mts = { .font = opt.font, .font_size = opt.font_size,
                               .spacing = opt.spacing };
        wly.intrinsic_w = wlx_intrinsic_text_image_width(ctx, text, text_len, mts,
                opt.texture, opt.texture_src, opt.image_size,
                opt.image_placement, opt.image_text_gap)
            + WLX_INTRINSIC_PAD_LR(ctx, opt);
    }

    // Prologue: open the widget call and resolve its interaction
    WLX_Widget_Call call = wlx_widget_open(ctx, opt.id, wly, file, line);
    WLX_Rect wr = call.rect;

    WLX_Rect content_rect = WLX_RESOLVE_CONTENT_RECT(ctx, opt, wr);

    // wlx_label intentionally does not carry .disabled (the coverage
    // table under "Disabled state" in WIDGETS.md); the _for form with
    // disabled=false keeps the call shape consistent with the
    // disabled-aware widgets and makes a future opt-in a one-line
    // change.
    WLX_Interaction inter = wlx_get_interaction_for(
        ctx,
        wr,
        WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD
            | WLX_INTERACT_TAB_SKIP,
        false,
        file, line
    );

    WLX_Border_Sides label_sides = wlx_border_sides_for_widget(
        ctx->theme, false, false, opt.opacity,
        opt.border_color, opt.border_width,
        WLX_BORDER_SIDES_ARGS(opt));
    bool label_has_border = label_sides.top.width > 0 || label_sides.right.width > 0
                         || label_sides.bottom.width > 0 || label_sides.left.width > 0;
    // A gradient is a fill request of its own: it draws the box without
    // show_background.
    if (opt.show_background || label_has_border || !wlx_color_is_zero(opt.gradient_top)) {
        WLX_Color bg = opt.show_background
            ? wlx_color_hover_tint(opt.back_color, inter.hover, inter.disabled, ctx->theme->hover_brightness)
            : (WLX_Color){0};
        wlx_draw_box(ctx, wr, WLX_WIDGET_CHROME(ctx, opt, bg, false, false));
    }

#ifdef WLX_DEBUG
    if (opt.style.font_size > 0 && _wlx_label_user_font_size > 0) {
        WLX_DBG(warn_once, ctx, file, line,
            "wlx_label: .style and .font_size both set; .style wins");
    }
#endif
    WLX_Text_Style ts = {
        .font      = opt.font,
        .font_size = opt.font_size,
        .color     = opt.front_color,
        .spacing   = opt.spacing,
    };

    // No text and no image: chrome-only (if configured); label remains non-interactive.
    wlx_draw_widget_content(ctx, content_rect, text, text_len, ts, (WLX_Widget_Content){
        .texture         = opt.texture,
        .texture_src     = opt.texture_src,
        .texture_scale   = opt.texture_scale,
        .texture_tint    = opt.texture_tint,
        .image_placement = opt.image_placement,
        .image_size      = opt.image_size,
        .image_text_gap  = opt.image_text_gap,
        .font_size       = opt.font_size,
        .align           = opt.content_align,
        .wrap            = opt.wrap,
        .vmetric         = opt.vertical_metric,
    });

    // Epilogue: close the widget call
    wlx_widget_close(ctx, call);
}

static void wlx_resolve_opt_button(const WLX_Context *ctx, WLX_Button_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;

    WLX_RESOLVE_FACE(theme, opt);

    wlx_resolve_widget_content(&opt->texture_tint, &opt->image_text_gap, opt->font_size);

    WLX_RESOLVE_VISUAL_STATE(ctx, opt, opt->disabled,
        &opt->front_color, &opt->back_color, &opt->texture_tint, WLX_BORDER_VISUAL_COLORS(opt));
}

// The button face for an already-resolved WLX_Button_Opt: widget call,
// HOVER|CLICK|KEYBOARD query, hover tint, per-side border, box, text/image
// content, frame end. Shared by wlx_button, the dropdown face and the
// menu-button face, so a face feature lands once. It never resolves -
// every caller resolves exactly once beforehand (a second
// WLX_RESOLVE_VISUAL_STATE would dim a disabled face twice). `id` is the
// frame's scope id: the button's own, NULL for the popups (their scope is
// already pushed). Returns the interaction; `out_rect` (optional) receives
// the widget rect.
static WLX_Interaction wlx_button_face(WLX_Context *ctx,
    const char *text, size_t text_len, const WLX_Button_Opt *opt,
    WLX_Widget_Layout wly, const char *id, WLX_Rect *out_rect,
    const char *file, int line)
{
    WLX_Widget_Call call = wlx_widget_open(ctx, id, wly, file, line);
    WLX_Rect wr = call.rect;
    WLX_Rect content_rect = WLX_RESOLVE_CONTENT_RECT(ctx, *opt, wr);

    WLX_Interaction inter = wlx_get_interaction_for(
        ctx,
        wr,
        WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD
            | wlx_take_focus_flag(opt->take_focus),
        opt->disabled,
        file, line
    );

    // Per-call hover override: an explicit hover_back_color replaces the fill
    // while hovered; otherwise the resolved hover_brightness drives the tint
    // (a negative value darkens, e.g. for an already-bright accent fill).
    WLX_Color bg;
    if (!wlx_color_is_zero(opt->hover_back_color) && inter.hover && !inter.disabled) {
        bg = opt->hover_back_color;
    } else {
        bg = wlx_color_hover_tint(
            opt->back_color, inter.hover, inter.disabled, opt->hover_brightness);
    }

    wlx_draw_box(ctx, wr, WLX_WIDGET_CHROME(ctx, *opt, bg, false, inter.disabled));

    WLX_Text_Style ts = {
        .font      = opt->font,
        .font_size = opt->font_size,
        .color     = opt->front_color,
        .spacing   = opt->spacing,
    };

    // No text and no image: chrome-only; click contract preserved.
    // Face text centers on the line-height metric; the cap-height knob
    // (.vertical_metric) is a label-only presentation option.
    wlx_draw_widget_content(ctx, content_rect, text, text_len, ts, (WLX_Widget_Content){
        .texture         = opt->texture,
        .texture_src     = opt->texture_src,
        .texture_scale   = opt->texture_scale,
        .texture_tint    = opt->texture_tint,
        .image_placement = opt->image_placement,
        .image_size      = opt->image_size,
        .image_text_gap  = opt->image_text_gap,
        .font_size       = opt->font_size,
        .align           = opt->content_align,
        .wrap            = opt->wrap,
        .vmetric         = WLX_VMETRIC_LINE_HEIGHT,
    });

    wlx_widget_close(ctx, call);
    if (out_rect != NULL) *out_rect = wr;
    return inter;
}

WLXDEF bool wlx_button_impl(WLX_Context *ctx, const char *text, WLX_Button_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_button", "wlx_button_opt_defaults", file, line);
    wlx_resolve_opt_button(ctx, &opt);

    size_t text_len = (text != NULL) ? strlen(text) : 0;
    WLX_Widget_Layout wly = WLX_WIDGET_LAYOUT(opt);
    if (wlx_widget_wants_intrinsic_width(ctx, &wly)) {
        WLX_Text_Style mts = { .font = opt.font, .font_size = opt.font_size,
                               .spacing = opt.spacing };
        wly.intrinsic_w = wlx_intrinsic_text_image_width(ctx, text, text_len, mts,
                opt.texture, opt.texture_src, opt.image_size,
                opt.image_placement, opt.image_text_gap)
            + WLX_INTRINSIC_PAD_LR(ctx, opt);
    }

    return wlx_button_face(ctx, text, text_len, &opt, wly, opt.id, NULL, file, line).clicked;
}

// A glyph widget's glyph (checkbox box, toggle track, radio ring) is
// font-sized; in a content rect shorter than the font it shrinks to this
// fraction of the content height.
static const float WLX_GLYPH_SIZE_RATIO = 0.8f;

// Width of a glyph + label block: the glyph, then gap + label when the row
// keeps label space (reserve_empty_label, or a label that measured wider
// than zero).
static inline float wlx_glyph_row_block_w(float glyph_w, float label_w, float padding, bool reserve_empty_label) {
    bool has_label_space = reserve_empty_label || label_w > 0.0f;
    return glyph_w + (has_label_space ? padding + label_w : 0.0f);
}

// Intrinsic width of a glyph+label row (checkbox/toggle/radio): glyph box,
// label gap, single-line label measure - the same shape wlx_layout_glyph_row
// produces at draw time. reserve_empty_label mirrors that helper's contract.
// Callers add resolved padding.
static inline float wlx_intrinsic_glyph_row_width(WLX_Context *ctx,
    float glyph_w, const char *label, size_t label_len, WLX_Text_Style ts,
    bool reserve_empty_label)
{
    float label_w = wlx_intrinsic_text_width_slice(ctx, label, label_len, ts);
    float padding = (float)ts.font_size * WLX_TEXT_GAP_EM;
    return wlx_glyph_row_block_w(glyph_w, label_w, padding, reserve_empty_label);
}
static const float WLX_CHECKBOX_CHECK_PADDING_RATIO = 0.2f;
static const float WLX_CHECKBOX_CHECK_THICKNESS_RATIO = 0.12f;
static const float WLX_CHECKBOX_CHECK_GLOW_RATIO = 0.2f;
static const float WLX_CHECKBOX_CHECK_GLOW_ALPHA = 0.25f;

// Row geometry produced by wlx_layout_glyph_row for glyph + label compounds.
typedef struct {
    WLX_Rect glyph;   // glyph cell at the left edge of the aligned block
    WLX_Rect text;    // trailing label rect (right of the glyph + padding)
    WLX_Rect block;   // combined block (glyph + padding + label), aligned
    float label_w;    // measured label extents (0 when not measured)
    float label_h;
} WLX_Glyph_Row;

// Shared row layout for glyph + label compound widgets (checkbox, toggle,
// radio): measures the label, sizes the combined block (glyph + padding +
// label) against the tallest part, aligns it inside content_rect, and splits
// it into the glyph and trailing text rects.
//   reserve_empty_label - measure even a missing label and keep the label
//       padding in the block (checkbox's historical row shape); when false
//       the label space collapses for empty labels (toggle, radio).
//   center_glyph - center the glyph vertically in the block (toggle, radio);
//       when false the glyph keeps the block's top edge (checkbox).
static WLX_Glyph_Row wlx_layout_glyph_row(WLX_Context *ctx, WLX_Rect content_rect,
    float glyph_w, float glyph_h, const char *label, size_t label_len,
    WLX_Text_Style ts, WLX_Align align, bool reserve_empty_label, bool center_glyph)
{
    WLX_Glyph_Row row = {0};
    float padding = (float)ts.font_size * WLX_TEXT_GAP_EM;

    if (reserve_empty_label || (label != NULL && ts.font_size > 0)) {
        wlx_measure_text_slice(ctx, label, label_len, ts, &row.label_w, &row.label_h);
    }

    float block_w = wlx_glyph_row_block_w(glyph_w, row.label_w, padding, reserve_empty_label);
    float block_h = glyph_h > row.label_h ? glyph_h : row.label_h;
    row.block = wlx_align_rect(content_rect, block_w, block_h, align);

    row.glyph = (WLX_Rect){
        row.block.x,
        center_glyph ? row.block.y + (row.block.h - glyph_h) / 2.0f : row.block.y,
        glyph_w,
        glyph_h,
    };
    row.text = (WLX_Rect){
        row.block.x + glyph_w + padding,
        row.block.y,
        row.block.w - glyph_w - padding,
        row.block.h,
    };
    return row;
}

// What a glyph widget (checkbox, toggle, radio) hands the shared frame:
// its typography, alignment and state, and the row shape it keeps as its own.
typedef struct {
    WLX_Font  font;
    int       font_size;
    int       spacing;
    WLX_Color front_color;
    WLX_Align align;
    bool      wrap;
    bool      disabled;
    bool      take_focus;
    float     glyph_aspect;         // glyph width over its height: 1 for a box or a ring
    bool      reserve_empty_label;  // see wlx_layout_glyph_row
    bool      center_glyph;         // see wlx_layout_glyph_row
    bool      hit_block;            // hit-test the aligned block, not the whole widget
} WLX_Glyph_Widget_Spec;

// The typography, alignment and state fields of a glyph widget's options, for a
// WLX_Glyph_Widget_Spec designated initializer.
#define WLX_GLYPH_WIDGET_TEXT(o) \
    .font = (o).font, .font_size = (o).font_size, .spacing = (o).spacing, \
    .front_color = (o).front_color, .align = (o).content_align, \
    .wrap = (o).wrap, .disabled = (o).disabled, .take_focus = (o).take_focus

// An open glyph widget, between wlx_glyph_widget_begin and _end. The widget
// draws its glyph in row.glyph and acts on inter.
typedef struct {
    WLX_Widget_Call call;
    WLX_Rect         content;   // the widget rect less its content padding
    WLX_Glyph_Row    row;
    WLX_Interaction  inter;
    WLX_Text_Style   ts;
    const char      *label;
    size_t           label_len;
    bool             wrap;
} WLX_Glyph_Widget;

// Opens a glyph widget: the frame, the content rect, the glyph clamped to
// the content height, the row, and the interaction. `padding` is the
// widget's resolved (unclamped) content padding.
static WLX_Glyph_Widget wlx_glyph_widget_begin(WLX_Context *ctx, const char *id,
    WLX_Widget_Layout wly, WLX_Resolved_Padding padding, const WLX_Glyph_Widget_Spec *spec,
    const char *label, size_t label_len, const char *file, int line)
{
    WLX_Glyph_Widget gw = {0};
    gw.call = wlx_widget_open(ctx, id, wly, file, line);
    WLX_Rect wr = gw.call.rect;
    wlx_clamp_resolved_padding(&padding, wr.w, wr.h);
    gw.content = wlx_rect_inset_sides(wr, padding.top, padding.right, padding.bottom, padding.left);

    float font_px = (float)spec->font_size;
    float glyph_h = gw.content.h > font_px ? font_px : gw.content.h * WLX_GLYPH_SIZE_RATIO;
    gw.ts = (WLX_Text_Style){ .font = spec->font, .font_size = spec->font_size,
                              .color = spec->front_color, .spacing = spec->spacing };
    gw.row = wlx_layout_glyph_row(ctx, gw.content, glyph_h * spec->glyph_aspect, glyph_h,
        label, label_len, gw.ts, spec->align, spec->reserve_empty_label, spec->center_glyph);
    gw.inter = wlx_get_interaction_for(ctx, spec->hit_block ? gw.row.block : wr,
        WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD
            | wlx_take_focus_flag(spec->take_focus),
        spec->disabled, file, line);
    gw.label = label;
    gw.label_len = label_len;
    gw.wrap = spec->wrap;
    return gw;
}

// Closes a glyph widget: draws the label, which may wrap into the full
// content height below the block's top edge, not only the block's height.
static void wlx_glyph_widget_end(WLX_Context *ctx, const WLX_Glyph_Widget *gw) {
    if (gw->label != NULL && gw->row.label_w > 0.0f) {
        WLX_Rect text_rect = gw->row.text;
        text_rect.h = gw->content.y + gw->content.h - gw->row.block.y;
        wlx_draw_text_fitted_slice(ctx, text_rect, gw->label, gw->label_len, gw->ts,
            (WLX_Text_Prepare_Opt){ .align = WLX_ALIGN_NONE, .wrap = gw->wrap });
    }
    wlx_widget_close(ctx, gw->call);
}

// True when both checkbox state textures are drawable. Texture mode is
// gated on this so a half-configured checkbox cannot draw a partial
// texture path; if either state is missing, the native path runs instead.
static inline bool wlx_checkbox_texture_mode_active(WLX_Texture checked, WLX_Texture unchecked) {
    return wlx_widget_has_image(checked) && wlx_widget_has_image(unchecked);
}

static void wlx_resolve_opt_checkbox(const WLX_Context *ctx, WLX_Checkbox_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;

    if (wlx_color_is_zero(opt->front_color)) opt->front_color = theme->foreground;
    if (wlx_color_is_zero(opt->back_color))  opt->back_color  = theme->surface;
    if (wlx_color_is_zero(opt->check_color)) opt->check_color = wlx_theme_checkbox_check(theme);
    if (wlx_is_float_unset(opt->hover_brightness)) opt->hover_brightness = theme->hover_brightness;
    if (wlx_color_is_zero(opt->tex_checked_tint))   opt->tex_checked_tint   = WLX_WHITE;
    if (wlx_color_is_zero(opt->tex_unchecked_tint)) opt->tex_unchecked_tint = WLX_WHITE;
    // Widget-specific border fallbacks before common helper
    if (wlx_color_is_zero(opt->border_color))         opt->border_color = theme->checkbox.border;
    if (wlx_is_negative_unset(opt->border_width)) opt->border_width = theme->checkbox.border_width;

    wlx_resolve_typography(theme, &opt->font, &opt->font_size, &opt->min_height);
    wlx_resolve_border(theme, &opt->border_color, &opt->border_width, &opt->roundness, &opt->rounded_segments);

    WLX_RESOLVE_VISUAL_STATE(ctx, opt, opt->disabled,
        &opt->front_color, &opt->back_color, &opt->check_color, &opt->tex_checked_tint, &opt->tex_unchecked_tint,
        WLX_BORDER_VISUAL_COLORS(opt));
}

WLXDEF bool wlx_checkbox_impl(WLX_Context *ctx, const char *text, bool *checked, WLX_Checkbox_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_checkbox", "wlx_checkbox_opt_defaults", file, line);
    bool stand_in = false;   // see wlx_inputbox: a missing pointer runs disabled on a stand-in
    if (!WLX_CONTRACT_AT(ctx, checked != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_checkbox: checked must not be NULL; drawn disabled", file, line)) {
        checked = &stand_in;
        opt.disabled = true;
    }
    wlx_resolve_opt_checkbox(ctx, &opt);

    size_t text_len = (text != NULL) ? strlen(text) : 0;
    WLX_Widget_Layout wly = WLX_WIDGET_LAYOUT(opt);
    if (wlx_widget_wants_intrinsic_width(ctx, &wly)) {
        // font_size is the glyph's upper bound (the drawn box clamps to
        // the content height), so the slot is never undersized.
        WLX_Text_Style mts = { .font = opt.font, .font_size = opt.font_size,
                               .spacing = opt.spacing };
        wly.intrinsic_w = wlx_intrinsic_glyph_row_width(ctx,
                (float)opt.font_size, text, text_len, mts, true)
            + WLX_INTRINSIC_PAD_LR(ctx, opt);
    }

    // The box keeps the row's top edge and the label's space even when it
    // is empty (the checkbox's row shape).
    WLX_Glyph_Widget gw = wlx_glyph_widget_begin(ctx, opt.id, wly,
        WLX_RESOLVE_CONTENT_PADDING(ctx, opt),
        &(WLX_Glyph_Widget_Spec){ WLX_GLYPH_WIDGET_TEXT(opt), .glyph_aspect = 1.0f,
            .reserve_empty_label = true, .center_glyph = false,
            .hit_block = !opt.full_slot_hit },
        text, text_len, file, line);
    WLX_Interaction inter = gw.inter;
    WLX_Rect checkbox_rect = gw.row.glyph;
    float checkbox_size = checkbox_rect.h;

    if (inter.clicked) {
        *checked = !(*checked);
    }

    WLX_Color checkbox_bg = wlx_color_hover_tint(
        opt.back_color, inter.hover, inter.disabled, opt.hover_brightness);

    if (wlx_checkbox_texture_mode_active(opt.tex_checked, opt.tex_unchecked)) {
        bool        is_checked   = *checked;
        WLX_Texture current_tex  = is_checked ? opt.tex_checked      : opt.tex_unchecked;
        WLX_Rect    current_src  = is_checked ? opt.tex_checked_src  : opt.tex_unchecked_src;
        WLX_Color   current_tint = is_checked ? opt.tex_checked_tint : opt.tex_unchecked_tint;
        WLX_Rect    src          = wlx_widget_image_src(current_tex, current_src);
        wlx_draw_texture(
            ctx,
            current_tex,
            src,
            (WLX_Rect){checkbox_rect.x, checkbox_rect.y, checkbox_rect.w, checkbox_rect.h},
            current_tint
        );
    } else {
        // Native mode - draw box + checkmark lines
        wlx_draw_box(ctx, checkbox_rect,
            WLX_WIDGET_CHROME(ctx, opt, checkbox_bg, false, inter.disabled));

        if (*checked) {
            float check_padding = checkbox_size * WLX_CHECKBOX_CHECK_PADDING_RATIO;
            float thick = checkbox_size * WLX_CHECKBOX_CHECK_THICKNESS_RATIO;
            if (thick < 1.0f) thick = 1.0f;
            float glow_thick = checkbox_size * WLX_CHECKBOX_CHECK_GLOW_RATIO;
            if (glow_thick < thick + 1.0f) glow_thick = thick + 1.0f;
            float x0 = checkbox_rect.x + check_padding;
            float y0 = checkbox_rect.y + checkbox_size / 2;
            float x1 = checkbox_rect.x + checkbox_size / 2;
            float y1 = checkbox_rect.y + checkbox_size - check_padding;
            float x2 = checkbox_rect.x + checkbox_size - check_padding;
            float y2 = checkbox_rect.y + check_padding;
            WLX_Color glow = opt.check_color;
            glow.a = (unsigned char)(glow.a * WLX_CHECKBOX_CHECK_GLOW_ALPHA);
            wlx_draw_line(ctx, x0, y0, x1, y1, glow_thick, glow);
            wlx_draw_line(ctx, x1, y1, x2, y2, glow_thick, glow);
            wlx_draw_line(ctx, x0, y0, x1, y1, thick, opt.check_color);
            wlx_draw_line(ctx, x1, y1, x2, y2, thick, opt.check_color);
        }
    }

    wlx_glyph_widget_end(ctx, &gw);
    return inter.clicked;
}

static void wlx_resolve_opt_toggle(const WLX_Context *ctx, WLX_Toggle_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;
    opt->track_color        = wlx_color_or(opt->track_color,        wlx_theme_toggle_track(theme));
    opt->track_active_color = wlx_color_or(opt->track_active_color, wlx_theme_toggle_track_active(theme));
    opt->thumb_color        = wlx_color_or(opt->thumb_color,        wlx_theme_toggle_thumb(theme));
    if (wlx_color_is_zero(opt->front_color))       opt->front_color      = theme->foreground;
    if (wlx_is_float_unset(opt->hover_brightness))  opt->hover_brightness = theme->hover_brightness;
    wlx_resolve_typography(theme, &opt->font, &opt->font_size, &opt->min_height);
    // A toggle is a pill unless asked otherwise: an unset roundness is 1.0,
    // not the theme's generic corner roundness.
    if (wlx_is_negative_unset(opt->roundness)) opt->roundness = 1.0f;
    wlx_resolve_border(theme, &opt->border_color, &opt->border_width, &opt->roundness, &opt->rounded_segments);
    WLX_RESOLVE_VISUAL_STATE(ctx, opt, opt->disabled,
        &opt->track_color, &opt->track_active_color, &opt->thumb_color, &opt->front_color,
        WLX_STROKE_VISUAL_COLORS(opt));
}

WLXDEF bool wlx_toggle_impl(WLX_Context *ctx, const char *label, bool *value, WLX_Toggle_Opt opt, const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_toggle", "wlx_toggle_opt_defaults", file, line);
    bool stand_in = false;   // see wlx_inputbox: a missing pointer runs disabled on a stand-in
    if (!WLX_CONTRACT_AT(ctx, value != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_toggle: value must not be NULL; drawn disabled", file, line)) {
        value = &stand_in;
        opt.disabled = true;
    }

    wlx_resolve_opt_toggle(ctx, &opt);

    size_t label_len = (label != NULL) ? strlen(label) : 0;
    WLX_Widget_Layout wly = WLX_WIDGET_LAYOUT(opt);
    if (wlx_widget_wants_intrinsic_width(ctx, &wly)) {
        float thr_i = wlx_theme_toggle_track_ratio(ctx->theme);
        WLX_Text_Style mts = { .font = opt.font, .font_size = opt.font_size,
                               .spacing = opt.spacing };
        wly.intrinsic_w = wlx_intrinsic_glyph_row_width(ctx,
                (float)opt.font_size * thr_i, label, label_len, mts, false)
            + WLX_INTRINSIC_PAD_LR(ctx, opt);
    }

    float thr = wlx_theme_toggle_track_ratio(ctx->theme);
    WLX_Glyph_Widget gw = wlx_glyph_widget_begin(ctx, opt.id, wly,
        WLX_RESOLVE_CONTENT_PADDING(ctx, opt),
        &(WLX_Glyph_Widget_Spec){ WLX_GLYPH_WIDGET_TEXT(opt), .glyph_aspect = thr,
            .reserve_empty_label = false, .center_glyph = true, .hit_block = false },
        label, label_len, file, line);
    WLX_Interaction inter = gw.inter;
    WLX_Rect track_rect = gw.row.glyph;
    float track_h = track_rect.h;
    float track_w = track_rect.w;

    int segs = opt.rounded_segments;
    if (segs < ctx->theme->min_rounded_segments) segs = ctx->theme->min_rounded_segments;

    if (inter.clicked) {
        *value = !(*value);
    }

    bool on = *value;

    WLX_Color color_track = on ? opt.track_active_color : opt.track_color;
    color_track = wlx_color_hover_tint(
        color_track, inter.hover, inter.disabled, opt.hover_brightness);
    WLX_Rect track_fill = track_rect;
    float track_fill_roundness = opt.roundness;
    if (opt.border_width > 0) {
        track_fill = wlx_fill_rect_under_border(track_rect, &track_fill_roundness,
                                                opt.border_width, opt.border_color);
    }
    wlx_draw_rect_rounded(ctx, track_fill, track_fill_roundness, segs, color_track);

    if (opt.border_width > 0) {
        wlx_draw_rect_rounded_lines(ctx, track_rect, opt.roundness,
            segs, opt.border_width, opt.border_color);
    }

    float tir = wlx_theme_toggle_thumb_inset(ctx->theme);
    float thumb_inset = track_h * tir;
    float thumb_size = track_h - thumb_inset * 2.0f;
    float thumb_x = on
        ? track_rect.x + track_w - thumb_inset - thumb_size
        : track_rect.x + thumb_inset;
    float thumb_y = track_rect.y + thumb_inset;
    WLX_Rect thumb_rect = { thumb_x, thumb_y, thumb_size, thumb_size };

    WLX_Color color_thumb = opt.thumb_color;
    color_thumb = wlx_color_hover_tint(
        color_thumb, inter.hover, inter.disabled, opt.hover_brightness * WLX_SUBTLE_HOVER_FACTOR);
    // Soft effect rides behind the thumb: emit before the thumb fill so the
    // glow/shadow sits under it, matching the thumb curvature. Gated on a
    // non-zero effect color.
    if (!wlx_color_is_zero(opt.glow_color) || !wlx_color_is_zero(opt.shadow_color)) {
        wlx_draw_box(ctx, thumb_rect, (WLX_Box_Style){
            .roundness        = opt.roundness,
            .rounded_segments = segs,
            WLX_BOX_STYLE_EFFECTS(opt),
        });
    }
    wlx_draw_rect_rounded(ctx, thumb_rect, opt.roundness, segs, color_thumb);

    wlx_glyph_widget_end(ctx, &gw);
    return inter.clicked;
}

static void wlx_resolve_opt_radio(const WLX_Context *ctx, WLX_Radio_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;
    opt->ring_color  = wlx_color_or(opt->ring_color,  wlx_theme_radio_ring(theme));
    opt->fill_color  = wlx_color_or(opt->fill_color,  wlx_theme_radio_fill(theme));
    if (wlx_color_is_zero(opt->front_color))  opt->front_color       = wlx_theme_radio_label(theme);
    // Widget-specific ring border fallbacks (ring uses hardcoded roundness; no wlx_resolve_border)
    if (wlx_is_negative_unset(opt->ring_border_width)) opt->ring_border_width = theme->radio.border_width;
    if (wlx_is_negative_unset(opt->ring_border_width)) opt->ring_border_width = theme->border_width;
    if (wlx_is_float_unset(opt->hover_brightness))
                                              opt->hover_brightness  = theme->hover_brightness;
    wlx_resolve_typography(theme, &opt->font, &opt->font_size, &opt->min_height);
    WLX_RESOLVE_VISUAL_STATE(ctx, opt, opt->disabled,
        &opt->ring_color, &opt->fill_color, &opt->front_color);
}

WLXDEF bool wlx_radio_impl(WLX_Context *ctx, const char *label, int *active, int index, WLX_Radio_Opt opt, const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_radio", "wlx_radio_opt_defaults", file, line);
    int stand_in = ~index;   // never this option: drawn unselected, disabled (see wlx_inputbox)
    if (!WLX_CONTRACT_AT(ctx, active != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_radio: active must not be NULL; drawn disabled", file, line)) {
        active = &stand_in;
        opt.disabled = true;
    }

    wlx_resolve_opt_radio(ctx, &opt);

    size_t label_len = (label != NULL) ? strlen(label) : 0;
    WLX_Widget_Layout wly = WLX_WIDGET_LAYOUT(opt);
    if (wlx_widget_wants_intrinsic_width(ctx, &wly)) {
        WLX_Text_Style mts = { .font = opt.font, .font_size = opt.font_size,
                               .spacing = opt.spacing };
        wly.intrinsic_w = wlx_intrinsic_glyph_row_width(ctx,
                (float)opt.font_size, label, label_len, mts, false)
            + WLX_INTRINSIC_PAD_LR(ctx, opt);
    }

    WLX_Glyph_Widget gw = wlx_glyph_widget_begin(ctx, opt.id, wly,
        WLX_RESOLVE_CONTENT_PADDING(ctx, opt),
        &(WLX_Glyph_Widget_Spec){ WLX_GLYPH_WIDGET_TEXT(opt), .glyph_aspect = 1.0f,
            .reserve_empty_label = false, .center_glyph = true, .hit_block = false },
        label, label_len, file, line);
    WLX_Interaction inter = gw.inter;
    WLX_Rect ring_rect = gw.row.glyph;
    float circle_size = ring_rect.h;

    // The ring draws this frame's state as it was before the click, and a
    // click on the option already selected changes nothing.
    bool selected = (*active == index);
    bool changed = inter.clicked && !selected;
    if (inter.clicked) {
        *active = index;
    }

    int segs = ctx->theme->rounded_segments;
    if (segs < ctx->theme->min_rounded_segments) segs = ctx->theme->min_rounded_segments;

    WLX_Color color_ring = opt.ring_color;
    color_ring = wlx_color_hover_tint(
        color_ring, inter.hover, inter.disabled, opt.hover_brightness);

    if (opt.ring_border_width > 0) {
        wlx_draw_rect_rounded_lines(ctx, ring_rect, 1.0f,
            segs, opt.ring_border_width, color_ring);
    }

    if (selected) {
        float sir = wlx_theme_radio_selected_inset(ctx->theme);
        float inset = circle_size * sir;
        WLX_Rect fill_rect = {
            ring_rect.x + inset, ring_rect.y + inset,
            circle_size - inset * 2.0f, circle_size - inset * 2.0f
        };
        wlx_draw_rect_rounded(ctx, fill_rect, 1.0f,
            segs, opt.fill_color);
    }

    wlx_glyph_widget_end(ctx, &gw);
    return changed;
}

static void wlx_resolve_opt_slider(const WLX_Context *ctx, WLX_Slider_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;

    // Widget-specific fallbacks
    if (wlx_color_is_zero(opt->track_color)) opt->track_color = wlx_theme_slider_track(theme);
    if (wlx_color_is_zero(opt->thumb_color)) opt->thumb_color = wlx_theme_slider_thumb(theme);
    if (wlx_color_is_zero(opt->label_color)) opt->label_color = wlx_theme_slider_label(theme);
    if (opt->track_height <= 0)              opt->track_height = wlx_theme_slider_track_height(theme);
    if (opt->thumb_width  <= 0)              opt->thumb_width  = wlx_theme_slider_thumb_width(theme);
    if (!(opt->step > 0.0f))                 opt->step = (opt->max_value - opt->min_value) / 100.0f;

    // Common helpers (typography, border, roundness)
    wlx_resolve_typography(theme, &opt->font, &opt->font_size, &opt->min_height);
    wlx_resolve_border(theme, &opt->border_color, &opt->border_width,
                       &opt->roundness, &opt->rounded_segments);
    if (opt->rounded_segments < theme->min_rounded_segments)
        opt->rounded_segments = theme->min_rounded_segments;

    // Brightness derivations: thumb defaults to half of base hover.
    if (wlx_is_float_unset(opt->hover_brightness))
        opt->hover_brightness = theme->hover_brightness;
    if (wlx_is_float_unset(opt->thumb_hover_brightness))
        opt->thumb_hover_brightness = opt->hover_brightness * WLX_SUBTLE_HOVER_FACTOR;

    WLX_RESOLVE_VISUAL_STATE(ctx, opt, opt->disabled,
        &opt->track_color, &opt->thumb_color, &opt->label_color, WLX_STROKE_VISUAL_COLORS(opt));
}

// PageUp / PageDown move a focused slider this many steps.
static const int WLX_SLIDER_PAGE_STEPS = 10;

// The slider's geometry: [label] [track with thumb] [value text]. The
// value area is sized by its widest string, so the geometry never depends
// on the current value (a CONTENT slot would oscillate with it).
typedef struct {
    WLX_Text_Style ts;          // the label and value text style
    float label_w;              // the label's width and its gap; 0 without a label
    float value_w;              // the value area's width and its gap; 0 without show_value
    float track_x, track_y, track_w;
    float half_thumb;
    float usable_x, usable_w;   // the thumb centre's range (half a thumb in from each end)
    float thumb_y, thumb_h;
} WLX_Slider_Geom;

static WLX_Slider_Geom wlx_slider_layout(WLX_Context *ctx, const WLX_Slider_Opt *opt,
    const char *label, size_t label_len, WLX_Rect content_rect)
{
    WLX_Slider_Geom g = {0};
    float padding = (float)opt->font_size * WLX_TEXT_GAP_EM;
    g.ts = (WLX_Text_Style){ .font = opt->font, .font_size = opt->font_size, .color = opt->label_color, .spacing = opt->spacing };

    if (label != NULL && opt->font_size > 0) {
        float label_h = 0;
        wlx_measure_text_slice(ctx, label, label_len, g.ts, &g.label_w, &label_h);
        g.label_w += padding;
    }

    if (opt->show_value) {
        // Fixed-width value area: measure worst-case string so geometry
        // never depends on the current value (prevents CONTENT oscillation)
        float abs_bound = fabsf(opt->min_value);
        float abs_bound2 = fabsf(opt->max_value);
        if (abs_bound2 > abs_bound) abs_bound = abs_bound2;
        char worst_case[32];
        snprintf(worst_case, sizeof(worst_case), "%.2f", -abs_bound);
        float tmp_h = 0;
        wlx_measure_text(ctx, worst_case, g.ts, &g.value_w, &tmp_h);
        g.value_w += padding;
    }

    // Track area
    g.track_x = content_rect.x + g.label_w;
    g.track_w = content_rect.w - g.label_w - g.value_w;
    if (g.track_w < opt->thumb_width) g.track_w = opt->thumb_width;
    g.track_y = content_rect.y + (content_rect.h - opt->track_height) / 2.0f;

    // Usable range for the thumb center (half thumb on each side)
    g.half_thumb = opt->thumb_width / 2.0f;
    g.usable_x = g.track_x + g.half_thumb;
    g.usable_w = g.track_w - opt->thumb_width;
    if (g.usable_w < 1) g.usable_w = 1;

    float thumb_min_h = opt->track_height + 4.0f;
    float thumb_max_h = content_rect.h - 4.0f;
    if (thumb_max_h < opt->track_height) thumb_max_h = opt->track_height;
    g.thumb_h = opt->thumb_width;
    if (g.thumb_h < thumb_min_h) g.thumb_h = thumb_min_h;
    if (g.thumb_h > thumb_max_h) g.thumb_h = thumb_max_h;
    if (g.thumb_h < 1.0f) g.thumb_h = 1.0f;
    g.thumb_y = roundf(content_rect.y + (content_rect.h - g.thumb_h) / 2.0f);
    return g;
}

// The slider's input: while the thumb is held the value follows the
// pointer; while the slider holds the focus ring (and no other widget owns
// the keyboard) the keys move it: arrows by one step, PageUp/PageDown by
// WLX_SLIDER_PAGE_STEPS, Home/End to the ends, a held key repeating, Enter
// and Space doing nothing. Returns true when *value changed.
static bool wlx_slider_input(WLX_Context *ctx, const WLX_Slider_Opt *opt,
    const WLX_Slider_Geom *g, WLX_Interaction inter, float range, float *value)
{
    bool changed = false;
    if (inter.active) {
        float mx = (float)ctx->input.mouse_x;
        float new_t = (mx - g->usable_x) / g->usable_w;
        if (new_t < 0) new_t = 0;
        if (new_t > 1) new_t = 1;
        float new_value = opt->min_value + new_t * range;
        if (new_value != *value) {
            *value = new_value;
            changed = true;
        }
    }
    if (!inter.disabled && ctx->interaction.focus_id == inter.id
            && (ctx->interaction.active_id == 0 || ctx->interaction.active_id == inter.id)) {
        int steps = 0;
        if (wlx_is_key_actuated(ctx, WLX_KEY_RIGHT))     steps += 1;
        if (wlx_is_key_actuated(ctx, WLX_KEY_UP))        steps += 1;
        if (wlx_is_key_actuated(ctx, WLX_KEY_LEFT))      steps -= 1;
        if (wlx_is_key_actuated(ctx, WLX_KEY_DOWN))      steps -= 1;
        if (wlx_is_key_actuated(ctx, WLX_KEY_PAGE_UP))   steps += WLX_SLIDER_PAGE_STEPS;
        if (wlx_is_key_actuated(ctx, WLX_KEY_PAGE_DOWN)) steps -= WLX_SLIDER_PAGE_STEPS;
        float v = *value + (float)steps * opt->step;
        if (wlx_is_key_actuated(ctx, WLX_KEY_HOME)) v = opt->min_value;
        if (wlx_is_key_actuated(ctx, WLX_KEY_END))  v = opt->max_value;
        if (v < opt->min_value) v = opt->min_value;
        if (v > opt->max_value) v = opt->max_value;
        if (v != *value) {
            *value = v;
            changed = true;
        }
    }
    return changed;
}

// Draws the slider: its label, the track with its border and the filled
// part under the thumb, the thumb with its effects, and the value text.
static void wlx_slider_draw(WLX_Context *ctx, const WLX_Slider_Opt *opt,
    const WLX_Slider_Geom *g, WLX_Rect content_rect, const char *label, size_t label_len,
    float value, float thumb_cx, WLX_Interaction inter)
{
    bool is_active = inter.active;
    bool is_hover = inter.hover && !inter.disabled;

    // Draw label
    if (label != NULL && opt->font_size > 0) {
        WLX_Rect label_rect = { content_rect.x, content_rect.y, g->label_w, content_rect.h };
        wlx_draw_text_fitted_slice(ctx, label_rect, label, label_len, g->ts,
            (WLX_Text_Prepare_Opt){ .align = opt->content_align });
    }

    // Draw track
    WLX_Color color_track = wlx_color_hover_tint(
        opt->track_color, is_hover || is_active, inter.disabled, opt->hover_brightness);
    WLX_Rect track_rect = { g->track_x, g->track_y, g->track_w, opt->track_height };
    WLX_Rect track_fill = track_rect;
    float track_fill_roundness = opt->roundness;
    if (opt->border_width > 0) {
        track_fill = wlx_fill_rect_under_border(track_rect, &track_fill_roundness,
                                                opt->border_width, opt->border_color);
    }
    wlx_draw_rect_rounded(ctx, track_fill, track_fill_roundness, opt->rounded_segments, color_track);

    // Draw track border
    if (opt->border_width > 0) {
        wlx_draw_rect_rounded_lines(ctx, track_rect, opt->roundness, opt->rounded_segments, opt->border_width, opt->border_color);
    }

    // Draw filled portion of track (extends under the thumb so the
    // rounded right corner is hidden; the thumb is taller than the track)
    float fill_w = thumb_cx - g->track_x;
    if (fill_w > 0) {
        WLX_Color fill_color = wlx_color_brightness(opt->thumb_color, opt->fill_inactive_brightness);
        WLX_Rect fill_rect = { g->track_x, g->track_y, fill_w, opt->track_height };
        wlx_draw_rect_rounded(ctx, fill_rect, opt->roundness, opt->rounded_segments, fill_color);
    }

    // Draw thumb: active takes priority over hover; both gate disabled
    // through the helper for parity with other widgets.
    WLX_Color color_thumb = opt->thumb_color;
    if (is_active) {
        color_thumb = wlx_color_hover_tint(
            color_thumb, true, inter.disabled, opt->hover_brightness);
    } else {
        color_thumb = wlx_color_hover_tint(
            color_thumb, is_hover, inter.disabled, opt->thumb_hover_brightness);
    }
    WLX_Rect thumb_rect = { thumb_cx - g->half_thumb, g->thumb_y, opt->thumb_width, g->thumb_h };
    // Soft effect rides behind the thumb: emit before the thumb fill so the
    // glow/shadow sits under it. Gated on a non-zero effect color.
    if (!wlx_color_is_zero(opt->glow_color) || !wlx_color_is_zero(opt->shadow_color)) {
        wlx_draw_box(ctx, thumb_rect, (WLX_Box_Style){
            .roundness        = opt->roundness,
            .rounded_segments = opt->rounded_segments,
            WLX_BOX_STYLE_EFFECTS(*opt),
        });
    }
    wlx_draw_rect_rounded(ctx, thumb_rect, opt->roundness, opt->rounded_segments, color_thumb);

    // Draw value text (fixed-width area, clipped per-glyph)
    if (opt->show_value && opt->font_size > 0) {
        char value_str[32] = {0};
        snprintf(value_str, sizeof(value_str), "%.2f", value);
        float vt_x = g->track_x + g->track_w;
        WLX_Rect value_rect = { vt_x, content_rect.y, g->value_w, content_rect.h };
        wlx_draw_text_fitted(ctx, value_rect, value_str, g->ts, WLX_LEFT, false);
    }

}

WLXDEF bool wlx_slider_impl(WLX_Context *ctx, const char *label, float *value, WLX_Slider_Opt opt, const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_slider", "wlx_slider_opt_defaults", file, line);
    float stand_in = 0.0f;   // see wlx_inputbox: a missing pointer runs disabled on a stand-in
    if (!WLX_CONTRACT_AT(ctx, value != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_slider: value must not be NULL; drawn disabled", file, line)) {
        value = &stand_in;
        opt.disabled = true;
    }
    wlx_resolve_opt_slider(ctx, &opt);

    // Prologue: open the widget call and resolve its interaction
    WLX_Widget_Call call = wlx_widget_open(ctx, opt.id, WLX_WIDGET_LAYOUT(opt), file, line);
    WLX_Rect wr = call.rect;

    WLX_Rect content_rect = WLX_RESOLVE_CONTENT_RECT(ctx, opt, wr);

    bool changed = false;
    size_t label_len = (label != NULL) ? strlen(label) : 0;
    WLX_Slider_Geom g = wlx_slider_layout(ctx, &opt, label, label_len, content_rect);

    // A reversed range is a caller error no correct program makes: reported,
    // and every value takes max_value. A value outside the range is state,
    // not an error (an application that narrows the range passes one on the
    // next frame): it is clamped, NaN to min_value, and written back, and
    // the call returns true, as for any frame that changes *value.
    (void)WLX_CONTRACT_AT(ctx, opt.min_value <= opt.max_value, WLX_ERR_BAD_ARGUMENT,
        "wlx_slider: min_value is greater than max_value; the value takes max_value",
        file, line);
    float before = *value;
    if (!(*value >= opt.min_value)) *value = opt.min_value;
    if (*value > opt.max_value) *value = opt.max_value;
    if (!(*value == before)) changed = true;

    float range = opt.max_value - opt.min_value;
    if (range <= 0) range = 1;

    // Interaction via unified handler (drag mode for continuous value updates)
    WLX_Rect hit_rect = { g.track_x, content_rect.y, g.track_w, content_rect.h };

    // A Tab stop (DRAG + KEYBOARD): the slider takes the focus ring, and
    // its keys act while it holds it.
    WLX_Interaction inter = wlx_get_interaction_for(
        ctx,
        hit_rect,
        WLX_INTERACT_HOVER | WLX_INTERACT_DRAG | WLX_INTERACT_KEYBOARD
            | wlx_take_focus_flag(opt.take_focus),
        opt.disabled,
        file, line
    );

    if (wlx_slider_input(ctx, &opt, &g, inter, range, value)) changed = true;
    // The thumb follows the value the input left.
    float t = (*value - opt.min_value) / range;
    float thumb_cx = roundf(g.usable_x + t * g.usable_w);
    wlx_slider_draw(ctx, &opt, &g, content_rect, label, label_len, *value, thumb_cx, inter);

    // Epilogue: close the widget call
    wlx_widget_close(ctx, call);
    return changed;
}

// round(value * segments), clamped to [0, segments]. Maps a continuous 0..1
// progress value to a discrete count of filled cells for segmented mode. The
// lower test is written so NaN fails it too: NaN takes zero cells instead of
// reaching the int conversion.
static int wlx_progress_filled_count(float value, int segments) {
    if (segments <= 0) return 0;
    if (!(value > 0.0f)) return 0;
    if (value >= 1.0f) return segments;
    int n = (int)(value * (float)segments + 0.5f);
    if (n < 0) n = 0;
    if (n > segments) n = segments;
    return n;
}

// i-th cell rect within `track`: equal floor-rounded widths, last cell absorbs
// the sub-pixel remainder, 1px minimum. `gap` is the resolved (>0) inter-cell gap.
static WLX_Rect wlx_progress_cell_rect(WLX_Rect track, int segments,
                                       float gap, int i) {
    if (segments < 1) segments = 1;

    // Gap compression: when the inter-cell gaps alone would fill or overflow
    // the track, shrink the gap so every cell still reserves at least 1px.
    // Guarded on segments > 1 to avoid a divide-by-zero.
    if (segments > 1 && gap * (float)(segments - 1) >= track.w) {
        gap = floorf((track.w - (float)segments) / (float)(segments - 1));
        if (gap < 0.0f) gap = 0.0f;
    }

    float cell_w = floorf((track.w - gap * (float)(segments - 1)) / (float)segments);
    if (cell_w < 1.0f) cell_w = 1.0f;
    float last_w = track.w - cell_w * (float)(segments - 1)
                           - gap * (float)(segments - 1);
    if (last_w < 1.0f) last_w = 1.0f;
    float x = track.x + (float)i * (cell_w + gap);
    float w = (i == segments - 1) ? last_w : cell_w;

    // Trailing-edge clamp: never let a cell draw past the track. A cell whose
    // origin already sits at/after the track's right edge collapses to a
    // zero-width sliver pinned to that edge; otherwise the width is capped to
    // the remaining span inside the track.
    float track_right = track.x + track.w;
    if (x >= track_right) {
        x = track_right;
        w = 0.0f;
    } else if (x + w > track_right) {
        w = track_right - x;
    }
    if (w < 0.0f) w = 0.0f;

    return (WLX_Rect){ x, track.y, w, track.h };
}

static void wlx_resolve_opt_progress(const WLX_Context *ctx, WLX_Progress_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;
    if (wlx_color_is_zero(opt->track_color))  opt->track_color  = wlx_theme_progress_track(theme);
    if (wlx_color_is_zero(opt->fill_color))   opt->fill_color   = wlx_theme_progress_fill(theme);
    wlx_resolve_border(theme, &opt->border_color, &opt->border_width, &opt->roundness, &opt->rounded_segments);
    if (opt->track_height <= 0)               opt->track_height = wlx_theme_progress_track_height(theme);
    if (opt->min_height <= 0)                 opt->min_height   = opt->track_height;
    if (opt->segment_gap <= 0)                opt->segment_gap  = wlx_theme_progress_segment_gap(theme);
    WLX_RESOLVE_VISUAL_STATE(ctx, opt, false,
        &opt->track_color, &opt->fill_color, WLX_BORDER_VISUAL_COLORS(opt));
}

WLXDEF void wlx_progress_impl(WLX_Context *ctx, float value, WLX_Progress_Opt opt, const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_progress", "wlx_progress_opt_defaults", file, line);

    wlx_resolve_opt_progress(ctx, &opt);

    // Prologue: open the widget call (no interaction for a progress bar)
    WLX_Widget_Call call = wlx_widget_open(ctx, opt.id, WLX_WIDGET_LAYOUT(opt), file, line);
    WLX_Rect wr = call.rect;

    WLX_Rect content_rect = WLX_RESOLVE_CONTENT_RECT(ctx, opt, wr);

    if (!(value > 0.0f)) value = 0.0f;   // NaN fails the test too: no fill
    if (value > 1.0f) value = 1.0f;

    float th = opt.track_height > 0 ? opt.track_height : content_rect.h;
    if (th > content_rect.h) th = content_rect.h;
    WLX_Rect track = { content_rect.x, content_rect.y + (content_rect.h - th) / 2.0f, content_rect.w, th };

    // Segmented (discrete) mode: draw only N cells. The inactive cells are the
    // track and the gaps are transparent, so no continuous track box or border
    // is drawn. The continuous path below is reached only when segments == 0.
    if (opt.segments > 0) {
        int filled = wlx_progress_filled_count(value, opt.segments);
        // Soft effect rides behind the active run: one effect-only box spanning
        // the first..last filled cell, emitted before the per-cell loop so the
        // glow/shadow sits under the cells. Gated on a non-zero effect color.
        if (filled > 0 &&
            (!wlx_color_is_zero(opt.glow_color) || !wlx_color_is_zero(opt.shadow_color))) {
            WLX_Rect first = wlx_progress_cell_rect(track, opt.segments, opt.segment_gap, 0);
            WLX_Rect last  = wlx_progress_cell_rect(track, opt.segments, opt.segment_gap, filled - 1);
            WLX_Rect run   = { first.x, track.y, (last.x + last.w) - first.x, track.h };
            wlx_draw_box(ctx, run, (WLX_Box_Style){
                .roundness        = opt.roundness,
                .rounded_segments = opt.rounded_segments,
                WLX_BOX_STYLE_EFFECTS(opt),
            });
        }
        for (int i = 0; i < opt.segments; i++) {
            WLX_Rect cell = wlx_progress_cell_rect(track, opt.segments, opt.segment_gap, i);
            WLX_Color c = (i < filled) ? opt.fill_color : opt.track_color;
            wlx_draw_box(ctx, cell, (WLX_Box_Style){
                .fill             = c,
                .roundness        = opt.roundness,
                .rounded_segments = opt.rounded_segments,
            });
        }
        wlx_widget_close(ctx, call);
        return;
    }

    wlx_draw_box(ctx, track, WLX_WIDGET_CHROME(ctx, opt, opt.track_color, false, false));

    float fill_w = roundf(track.w * value);
    if (fill_w > 0) {
        WLX_Rect fill = { track.x, track.y, fill_w, track.h };
        wlx_draw_box(ctx, fill, (WLX_Box_Style){
            .fill            = opt.fill_color,
            .roundness       = opt.roundness,
            .rounded_segments = opt.rounded_segments,
        });
    }

    wlx_widget_close(ctx, call);
}

static void wlx_resolve_opt_separator(const WLX_Context *ctx, WLX_Separator_Opt *opt) {
    if (wlx_color_is_zero(opt->back_color)) opt->back_color = ctx->theme->border;
    WLX_RESOLVE_VISUAL_STATE(ctx, opt, false, &opt->back_color);
}

WLXDEF void wlx_separator_impl(WLX_Context *ctx, WLX_Separator_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_separator", "wlx_separator_opt_defaults", file, line);
    wlx_resolve_opt_separator(ctx, &opt);

    WLX_Widget_Layout wly = WLX_WIDGET_LAYOUT(opt);
    if (wlx_widget_wants_intrinsic_width(ctx, &wly)) {
        // In a width-consuming slot the separator renders as a vertical
        // divider; its natural width is the line thickness.
        wly.intrinsic_w = opt.thickness;
    }

    // Prologue: open the widget call (no interaction for a separator)
    WLX_Widget_Call call = wlx_widget_open(ctx, opt.id, wly, file, line);
    WLX_Rect wr = call.rect;

    float t = opt.thickness;
    float cx = wr.x + wr.w * 0.5f;
    float cy = wr.y + wr.h * 0.5f;

    if (wr.w >= wr.h) {
        wlx_draw_line(ctx, wr.x, cy, wr.x + wr.w, cy, t, opt.back_color);
    } else {
        wlx_draw_line(ctx, cx, wr.y, cx, wr.y + wr.h, t, opt.back_color);
    }

    // Epilogue: close the widget call
    wlx_widget_close(ctx, call);
}

static void wlx_resolve_opt_image(const WLX_Context *ctx, WLX_Image_Opt *opt) {
    if (wlx_color_is_zero(opt->tint)) opt->tint = WLX_WHITE;
    WLX_RESOLVE_VISUAL_STATE(ctx, opt, false, &opt->tint);
}

WLXDEF void wlx_image_impl(WLX_Context *ctx, WLX_Texture texture, WLX_Image_Opt opt, const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_image", "wlx_image_opt_defaults", file, line);

    wlx_resolve_opt_image(ctx, &opt);

    WLX_Widget_Layout wly = WLX_WIDGET_LAYOUT(opt);
    if (wlx_widget_wants_intrinsic_width(ctx, &wly)) {
        wly.intrinsic_w = (opt.src.w > 0.0f) ? opt.src.w : (float)texture.width;
    }

    WLX_Widget_Call call = wlx_widget_open(ctx, opt.id, wly, file, line);
    WLX_Rect wr = call.rect;

    // An unloaded texture is reported and draws nothing. The widget still
    // takes its slot, so the widgets after it keep their places and ids.
    if (!WLX_CONTRACT_AT(ctx, texture.width > 0 && texture.height > 0, WLX_ERR_BAD_ARGUMENT,
            "wlx_image: the texture is unloaded (width or height <= 0); nothing is drawn",
            file, line)) {
        wlx_widget_close(ctx, call);
        return;
    }

    WLX_Rect s = opt.src;
    if (s.w <= 0 || s.h <= 0) {
        s = (WLX_Rect){ 0, 0, (float)texture.width, (float)texture.height };
    }

    WLX_Rect dst;
    wlx_resolve_image_fit(wr, s, opt.scale, opt.content_align, &s, &dst);

    assert(s.x >= 0.0f && s.y >= 0.0f
           && s.x + s.w <= (float)texture.width  + 0.5f
           && s.y + s.h <= (float)texture.height + 0.5f
           && "wlx_image: FILL crop produced out-of-bounds src rect");

    wlx_draw_texture(ctx, texture, s, dst, opt.tint);

    wlx_widget_close(ctx, call);
}

// ----------------------------------------------------------------------------
// W4 Text-field shared code
//
// What the inputbox, textarea and editor share: scrollbar geometry and
// drawing, thumb drags, wheel consumption, the caret, and the text field's
// chrome and frame.
// ----------------------------------------------------------------------------

// Shortest thumb a scrollbar draws. A proportional thumb over a long
// document (30k lines in a 20-row band) is a fraction of a pixel: the
// length floors here (or at the track, when the track is shorter) and
// the position maps the scroll range onto the track left over, so the
// thumb stays visible and draggable and the track end still means the
// content end.
static const float WLX_SCROLLBAR_MIN_THUMB = 20.0f;

// Thumb span along one scrollbar axis: length the viewport's share of
// the content (floored), position the scroll's share of the track left
// over. The thumb gesture (wlx_thumb_drag_step) maps the pointer over
// that same leftover length onto content minus viewport, so this is its
// exact inverse at every thumb length - a held thumb never creeps.
static inline void wlx_scrollbar_thumb_span(float track_l, float view_l,
    float content_l, float scroll, float *out_pos, float *out_len)
{
    float len = content_l > 0.0f ? (view_l / content_l) * track_l : track_l;
    float min_len = WLX_SCROLLBAR_MIN_THUMB < track_l ? WLX_SCROLLBAR_MIN_THUMB : track_l;
    if (len < min_len) len = min_len;
    if (len > track_l) len = track_l;
    float max_scroll = content_l - view_l;
    *out_pos = max_scroll > 0.0f ? (scroll / max_scroll) * (track_l - len) : 0.0f;
    *out_len = len;
}

// Vertical thumb rect at the track's right edge; the track is the
// viewport (both panel_rect.h tall). Shared by scroll panels and the
// text widgets.
static inline WLX_Rect wlx_scrollbar_rect(
    WLX_Rect panel_rect, float content_height, float scroll_offset, float scrollbar_width)
{
    float bar_y, bar_h;
    wlx_scrollbar_thumb_span(panel_rect.h, panel_rect.h, content_height, scroll_offset,
        &bar_y, &bar_h);
    return (WLX_Rect){
        panel_rect.x + panel_rect.w - scrollbar_width,
        panel_rect.y + bar_y,
        scrollbar_width,
        bar_h
    };
}

// Horizontal thumb rect along a strip-tall track under a view_w-wide
// band (the editor's horizontal bar).
static inline WLX_Rect wlx_scrollbar_rect_h(
    WLX_Rect track, float view_w, float content_width, float scroll_x)
{
    float bar_x, bar_w;
    wlx_scrollbar_thumb_span(track.w, view_w, content_width, scroll_x, &bar_x, &bar_w);
    return (WLX_Rect){ track.x + bar_x, track.y, bar_w, track.h };
}

// True when the pointer belongs to the caller's layer: its topmost
// candidate (arbitrated at frame begin) sits on the layer currently being
// built, so an overlay under the pointer keeps base-layer consumers (wheel,
// tooltip, a scrollbar thumb's press) from reacting. Bootstrap frames have
// no arbitration data and gate nothing.
static inline bool wlx_pointer_on_current_layer(WLX_Context *ctx) {
    return !ctx->interaction.arbitrate
        || ctx->current_layer == ctx->interaction.pointer_layer;
}

// Whether the wheel is for this widget: the pointer is on it. A field that is
// typed in leaves no other widget hovered, but the wheel still goes where the
// pointer is, as it does over a scroll panel. A held press is its widget's, and
// the wheel with it.
static inline bool wlx_wheel_on(const WLX_Context *ctx, WLX_Interaction inter) {
    if (inter.disabled) return false;
    if (inter.hover) return true;
    return ctx->interaction.arbitrate
        && ctx->interaction.pointer_owner == inter.id
        && ctx->interaction.active_is_focus
        && !ctx->input.mouse_down;
}

// One scrollbar thumb gesture, either axis: a press on the thumb records
// the pointer's offset from the thumb start, each held frame maps the
// pointer over the track left over onto [0, max_scroll], and the end of
// the hold zeroes the gesture. The owner decides the press and the hold
// (wlx_thumb_drag_update below for a thumb on the raw mouse; a scroll
// panel's interaction query). The thumb rect doubles as the press point
// and the mapping length; a caller with a frozen drag range passes the
// frozen thumb size and max_scroll while dragging (the press only ever
// sees the live rect - the range is frozen at the press, when both
// agree). When out_track_pos is non-NULL it receives the mapped thumb
// position on a live drag frame and is left untouched otherwise. Returns
// the updated scroll offset.
static float wlx_thumb_drag_step(WLX_Context *ctx, WLX_Rect track, WLX_Rect thumb,
    bool vertical, float max_scroll, float scroll, bool press, bool held,
    WLX_Thumb_Drag *drag, float *out_track_pos)
{
    float mouse_p = vertical ? (float)ctx->input.mouse_y : (float)ctx->input.mouse_x;
    float track_p = vertical ? track.y : track.x;
    float track_l = vertical ? track.h - thumb.h : track.w - thumb.w;
    if (press) {
        drag->active = true;
        drag->offset = mouse_p - (vertical ? thumb.y : thumb.x);
        drag->from = mouse_p;
        drag->moved = false;
    }
    if (mouse_p != drag->from) drag->moved = true;
    if (drag->active && held) {
        if (track_l > 0.0f) {
            float pos = wlx_clampf(mouse_p - track_p - drag->offset, 0.0f, track_l);
            scroll = (pos / track_l) * max_scroll;
            if (out_track_pos != NULL) *out_track_pos = pos;
        }
    } else if (!held) {
        *drag = (WLX_Thumb_Drag){0};
    }
    return scroll;
}

// A text widget's thumb gesture, on the raw mouse rather than an
// interaction query: a focused text field owns active_id, which would
// starve a drag interaction of acquisition for as long as the field has
// focus (and no id also means no call-site collision). Skipping the query
// skips its arbitration too, so the press repeats it: the pointer must be
// over the thumb inside the layer's container clips (a thumb scrolled or
// clipped out of view takes nothing), and the pointer's topmost candidate
// must sit on the layer being built (an overlay over the thumb owns the
// press). The button held is the hold.
static float wlx_thumb_drag_update(WLX_Context *ctx, WLX_Rect track, WLX_Rect thumb,
    bool vertical, float max_scroll, float scroll,
    WLX_Thumb_Drag *drag, float *out_track_pos)
{
    bool press = ctx->input.mouse_clicked && wlx_interaction_mouse_over(ctx, thumb)
        && wlx_pointer_on_current_layer(ctx);
    return wlx_thumb_drag_step(ctx, track, thumb, vertical, max_scroll, scroll,
        press, ctx->input.mouse_down, drag, out_track_pos);
}

// Consume the wheel on one axis when it can move: scroll toward the delta,
// clamp to [0, max], zero the context delta so enclosing panels do not
// double-scroll (innermost scrollable wins). The caller gates on
// wlx_wheel_on; an axis without overflow leaves the delta untouched for
// the enclosing panel.
static bool wlx_wheel_consume_axis(WLX_Context *ctx, float *delta,
    float *value, float max, float speed)
{
    if (max <= 0.0f || *delta == 0.0f) return false;
    if (!wlx_pointer_on_current_layer(ctx)) return false;
    *value = wlx_clampf(*value - *delta * speed, 0.0f, max);
    *delta = 0.0f;
    return true;
}

static inline bool wlx_wheel_consume(WLX_Context *ctx, float *value, float max, float speed) {
    return wlx_wheel_consume_axis(ctx, &ctx->input.wheel_delta, value, max, speed);
}

// Horizontal-axis twin of wlx_wheel_consume, driven by wheel_delta_x.
static inline bool wlx_wheel_consume_x(WLX_Context *ctx, float *value, float max, float speed) {
    return wlx_wheel_consume_axis(ctx, &ctx->input.wheel_delta_x, value, max, speed);
}

static inline bool wlx_text_caret_blink_on(float blink_time) {
    return fmodf(blink_time, WLX_TEXT_CARET_BLINK_PERIOD)
        < WLX_TEXT_CARET_BLINK_PERIOD * WLX_TEXT_CARET_VISIBLE_FRACTION;
}

// Caret line inside a scissor clip, shared by the inputbox and both editor
// caret paths.
static void wlx_text_caret_draw(WLX_Context *ctx, WLX_Rect clip,
    float x, float top, float h, WLX_Color color)
{
    // Keep the whole caret body inside the clip: a column-0 caret lands
    // exactly on the clip's left edge, where a centered line loses half
    // its width and a one-pixel line sits at the mercy of the driver's
    // edge rounding (observed invisible on some SDL3 setups).
    if (clip.w >= WLX_TEXT_CARET_WIDTH) {
        x = wlx_clampf(x, clip.x + WLX_TEXT_CARET_WIDTH * 0.5f,
                       clip.x + clip.w - WLX_TEXT_CARET_WIDTH * 0.5f);
    }
    WLX_Scissor_Scope sc = wlx_scissor_scope_begin(ctx, clip);
    wlx_draw_line(ctx, x, top, x, top + h, WLX_TEXT_CARET_WIDTH, color);
    wlx_scissor_scope_end(ctx, sc);
}

// The composition anchor of a focused, editable text widget: its caret
// line pinned inside the text band and the caret's offset clamped to the
// band width, recorded on every frame the widget holds focus. Placement
// is geometry, not drawing: a blink-off frame, a caret scrolled out of
// view and an empty buffer all keep the anchor active. A disabled widget
// never reports focus, so focus alone is the gate.
static void wlx_text_edit_anchor(WLX_Context *ctx, WLX_Interaction inter, bool read_only,
    WLX_Rect band, float caret_x, float caret_top, float line_h, unsigned kind)
{
    if (!inter.focused || read_only) return;
    float max_top = band.y + band.h - line_h;
    if (max_top < band.y) max_top = band.y;
    float top = wlx_clampf(caret_top, band.y, max_top);
    float width = band.w > 0.0f ? band.w : 0.0f;
    float cursor = wlx_clampf(caret_x - band.x, 0.0f, width);
    wlx_text_input_area_record(ctx, inter.id, (WLX_Rect){ band.x, top, band.w, line_h },
        cursor, kind);
}

// Thumb fill, brightened while hovered or dragged; shared by every
// scrollbar (the text widgets pass the theme's colours, a scroll panel its
// options').
static void wlx_scrollbar_thumb_draw(WLX_Context *ctx, WLX_Rect thumb, bool dragging,
    WLX_Color color, float hover_brightness)
{
    bool hover = wlx_interaction_mouse_over(ctx, thumb);
    WLX_Color c = (dragging || hover) ? wlx_color_brightness(color, hover_brightness) : color;
    wlx_draw_rect(ctx, thumb, c);
}

// Extra height guaranteed above the font plus vertical content padding when
// clamping a text field's requested height.
static const float WLX_TEXT_FIELD_MIN_HEIGHT_SLACK = 4.0f;
// Minimum field interior width in font_size units: a long label gives width
// back rather than starving the field to nothing.
static const int WLX_TEXT_FIELD_MIN_WIDTH_EM = 3;

// Box chrome inputs for a text field, lifted from the widget opt
// (WLX_TEXT_FIELD_CHROME below builds one): the fill, the focused border
// colour, the opacity, and every border field, decorations included.
typedef struct {
    WLX_Color back_color;
    WLX_Color border_focus_color;
    float opacity;
    WLX_BORDER_FIELDS;
} WLX_Text_Field_Chrome;

#define WLX_TEXT_FIELD_CHROME(opt) (WLX_Text_Field_Chrome){ \
    .back_color = (opt).back_color, \
    .border_focus_color = (opt).border_focus_color, \
    .opacity = (opt).opacity, \
    WLX_BORDER_COPY(opt) }

typedef struct {
    WLX_Rect input_rect;   // field interior after label + min-width giveback
    float    label_width;  // final label width (post-clamp)
    float    border_inset; // the border plus one unit, 0 without a border
} WLX_Text_Field_Frame;

// A text field's vertical scrollbar track: the field's width inside the
// border inset, over the text band's rows.
static inline WLX_Rect wlx_text_field_sb_track(WLX_Rect input_rect, float border_inset, float y, float h) {
    return (WLX_Rect){ input_rect.x + border_inset, y, input_rect.w - border_inset * 2.0f, h };
}

// Text-field frame prologue shared by the inputbox and the editor: measure
// the optional leading label, settle its width (a label that would starve
// the field gives width back, so the field keeps its minimum width), draw
// the label into the settled width, derive the field rect, and draw the box
// chrome (hover-tint suppressed under focus, focus border-color swap).
// Interaction stays at the call site - the editor insets its zone by the
// gutter.
//
// The label is drawn only after its width is settled, so it never runs
// under the field box. A label that fits keeps a one-line rect whose y
// follows the vertical component of label_align. A narrowed label is
// clipped at the field box, or, under label_wrap, wraps into rows over the
// field's content height, placed by label_align.
static WLX_Text_Field_Frame wlx_text_field_frame(WLX_Context *ctx, WLX_Rect wr,
    WLX_Resolved_Padding rp, const char *label, WLX_Text_Style ts,
    WLX_Align label_align, bool label_wrap, bool hover, bool focused, bool disabled,
    const WLX_Text_Field_Chrome *chrome)
{
    bool has_label = label != NULL && ts.font_size > 0;
    size_t label_len = 0;
    float label_width = 0;
    float label_h = 0;
    if (has_label) {
        label_len = strlen(label);
        wlx_measure_text_slice(ctx, label, label_len, ts, &label_width, &label_h);
        label_width += rp.left;
    }

    float min_input_w = (float)(ts.font_size * WLX_TEXT_FIELD_MIN_WIDTH_EM);
    float horz_pad = rp.left + rp.right;
    bool narrowed = false;
    if (label_width > 0 && (wr.w - label_width - horz_pad) < min_input_w) {
        label_width = wr.w - min_input_w - horz_pad;
        if (label_width < 0) label_width = 0;
        narrowed = true;
    }

    if (has_label && label_width > 0) {
        float label_x = wr.x + rp.left;
        WLX_Rect label_rect;
        if (narrowed && label_wrap) {
            float band_h = wr.h - rp.top - rp.bottom;
            label_rect = (WLX_Rect){ label_x, wr.y + rp.top, label_width, band_h < 0 ? 0 : band_h };
        } else {
            float label_y;
            switch (label_align) {
                case WLX_TOP: case WLX_TOP_LEFT: case WLX_TOP_CENTER: case WLX_TOP_RIGHT:
                    label_y = wr.y + rp.top;
                    break;
                case WLX_BOTTOM: case WLX_BOTTOM_LEFT: case WLX_BOTTOM_CENTER: case WLX_BOTTOM_RIGHT:
                    label_y = wr.y + wr.h - label_h - rp.bottom;
                    break;
                default:
                    label_y = wr.y + (wr.h - label_h) / 2;
                    break;
            }
            label_rect = (WLX_Rect){ label_x, label_y, label_width, label_h };
        }
        // The fitted draw clips a line wider than its rect, so a narrowed
        // label that does not wrap stops at the field box.
        wlx_draw_text_fitted_slice(ctx, label_rect, label, label_len, ts,
            (WLX_Text_Prepare_Opt){ .align = label_align, .wrap = label_wrap });
    }

    float input_x = wr.x + label_width + rp.left;
    float input_w = wr.w - label_width - horz_pad;
    input_w = input_w < 0 ? 0 : input_w;
    float input_h = wr.h - rp.top - rp.bottom;
    if (input_h < 0) input_h = 0;
    WLX_Rect input_rect = { input_x, wr.y + rp.top, input_w, input_h };

    WLX_Color bg_color = wlx_color_hover_tint(
        chrome->back_color, hover && !focused, disabled,
        ctx->theme->hover_brightness * WLX_SUBTLE_HOVER_FACTOR);
    // A focused field draws its focus colour as the border.
    WLX_Text_Field_Chrome look = *chrome;
    if (focused) look.border_color = chrome->border_focus_color;
    wlx_draw_box(ctx, input_rect, WLX_WIDGET_CHROME(ctx, look, bg_color, false, disabled));

    return (WLX_Text_Field_Frame){ .input_rect = input_rect, .label_width = label_width,
        .border_inset = chrome->border_width > 0 ? chrome->border_width + 1.0f : 0.0f };
}

// Breathing margin kept between the caret ends and the field interior edges so
// the caret never sits on the border, even when the backend's reported line
// height exceeds the (border-inset) interior of a short field. Kept at 1px so a
// cramped field still yields a caret that matches the text extent (rather than
// shrinking well below it) while staying clear of the border.
static const float WLX_INPUTBOX_CARET_MARGIN = 1.0f;
// Fixed inner x-axis inset between the input box rect and the editable text.
// Preserves the historical `content_padding / 2` visual at the default
// content_padding of 10.
static const float WLX_TEXT_FIELD_INSET = 5.0f;

// Fit width of a single-line inputbox row: unbounded for any row under
// the per-run unit budget, so the build never cuts the row at the band
// and the record ends at the budget or the text end. The row is then
// re-aligned against the band (fits) or the scrolled virtual rect.
static const float WLX_INPUTBOX_ROW_FIT_W = 1.0e9f;

// Password mask capacity: at most this many text units (one mask byte
// each) are rendered; longer plaintext keeps editing correctly but the
// visible mask stops growing.
#ifndef WLX_INPUTBOX_MASK_MAX
#define WLX_INPUTBOX_MASK_MAX 256
#endif

// ----------------------------------------------------------------------------
// W5 Inputbox
//
// The inputbox and textarea: option resolution, visual line bounds, editing,
// the mouse context, the scroll band, line building, the caret and the draw.
// ----------------------------------------------------------------------------

// Multiline inputbox text-run budget. The multiline geometry build (caret,
// hit-test, selection, scroll, draw) uses these caps instead of the global
// text-run caps, so a tall note field can hold a few kilobytes of prose
// without raising the per-run budget of every other text widget. Content
// beyond the caps stays in the buffer but drops out of geometry: the caret
// pins to the end of the last built line and the view cannot scroll past it.
#ifndef WLX_INPUTBOX_MULTILINE_MAX_UNITS
#define WLX_INPUTBOX_MULTILINE_MAX_UNITS 4096
#endif
#ifndef WLX_INPUTBOX_MULTILINE_MAX_LINES
#define WLX_INPUTBOX_MULTILINE_MAX_LINES 512
#endif

static void wlx_resolve_opt_inputbox(const WLX_Context *ctx, WLX_Inputbox_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;

    if (wlx_color_is_zero(opt->front_color))        opt->front_color        = theme->foreground;
    if (wlx_color_is_zero(opt->back_color))         opt->back_color         = theme->surface;
    // Widget-specific border_width fallback before common helper
    if (wlx_is_negative_unset(opt->border_width))   opt->border_width       = theme->input.border_width;
    if (wlx_color_is_zero(opt->border_focus_color)) opt->border_focus_color = wlx_theme_input_border_focus(theme);
    if (wlx_color_is_zero(opt->cursor_color))       opt->cursor_color       = wlx_theme_input_cursor(theme);
    if (wlx_color_is_zero(opt->selection_color))    opt->selection_color    = wlx_theme_input_selection(theme);

    wlx_resolve_typography(theme, &opt->font, &opt->font_size, &opt->min_height);
    wlx_resolve_border(theme, &opt->border_color, &opt->border_width, &opt->roundness, &opt->rounded_segments);

    // A masked field is always single-line: the mask has no meaningful line
    // structure and wrapping it would leak nothing but look broken. The same
    // reasoning excludes multiline editing.
    if (opt->password) {
        opt->wrap = false;
        opt->multiline = false;
    }

    // Wrap is a multiline option. A single-line field is one visual row
    // however wide its text: wrapped rows would fall below a band one
    // line tall with nothing to scroll them into view, so the row scrolls
    // horizontally instead (see the single-line build).
    if (!opt->multiline) opt->wrap = false;

    // Icon tint defaults to white and the icon/text gap to a font-relative
    // value. The tint is an image tint, not a chrome color, so it stays out of
    // the visual-state pass below (matching the label/button image path).
    wlx_resolve_widget_content(&opt->texture_tint, &opt->image_text_gap, opt->font_size);

    WLX_RESOLVE_VISUAL_STATE(ctx, opt, opt->disabled,
        &opt->front_color, &opt->back_color, &opt->border_focus_color, &opt->cursor_color, &opt->selection_color,
        WLX_BORDER_VISUAL_COLORS(opt));
}

// Resolve the visual line (as produced by the wrapped text layout) that holds
// cursor_offset, reporting its cursor range: line start, and line end before
// any newline separator. Runs the same line pipeline as the caret and the
// text draw, so the jump targets always match what is on screen.
static void wlx_inputbox_visual_line_bounds_from_lines(const char *text, size_t length,
    const WLX_Text_Line_Record *lines, size_t line_count, size_t cursor_offset,
    size_t *out_start, size_t *out_end)
{
    if (out_start) *out_start = 0;
    if (out_end) *out_end = length;

    if (lines == NULL || line_count == 0) {
        if (out_end) *out_end = 0;
        return;
    }

    cursor_offset = wlx_text_normalize_cursor_offset(text, length, cursor_offset);
    const WLX_Text_Line_Record *hit = &lines[line_count - 1];
    for (size_t i = 0; i < line_count; i++) {
        if (wlx_text_caret_on_row(&lines[i], cursor_offset, length)) {
            hit = &lines[i];
            break;
        }
    }
    if (out_start) *out_start = hit->cursor_start;
    if (out_end) *out_end = wlx_text_row_last_caret(text, length, hit);
}

// Test seam: the widget resolves bounds through its frame's shared
// records; the suites call this to probe the same geometry without a frame.
static inline bool wlx_inputbox_visual_line_bounds(WLX_Context *ctx, WLX_Rect rect, const char *text, size_t length,
    WLX_Text_Style style, WLX_Align align, bool wrap, size_t cursor_offset,
    size_t *out_start, size_t *out_end)
{
    if (out_start) *out_start = 0;
    if (out_end) *out_end = length;

    WLX_Text_Prepared p;
    if (!wlx_text_prepare(ctx, rect, text, length, style,
            (WLX_Text_Prepare_Opt){ .align = align, .wrap = wrap }, &p)) {
        return false;
    }
    wlx_inputbox_visual_line_bounds_from_lines(text, p.result.text_length,
        p.lines, p.result.line_count, cursor_offset, out_start, out_end);
    return true;
}

// The inputbox's edit phase over the buffer's slice view: the one strlen
// of the frame (handed back for the band), the caret parked at the end on
// the focus frame, then the shared phase (wlx_text_edit_phase). read_only
// rejects every mutation while navigation, selection, and copy keep
// working; password suppresses copy/cut and keeps no undo journal, so
// plaintext never leaves the field; multiline turns Enter into a newline
// insert. The trailing NUL is restored only when the text mutated, so a
// frame that changes no byte (an unfocused frame that adopts nothing, any
// frame of a read-only field) never writes to the caller's buffer.
// *io_len carries the buffer's length in, already bounded by buffer_size
// at the widget's entry, and the length after the edit out.
// Returns true when the buffer text was mutated (insert or delete);
// cursor-only movement resets the blink but reports false.
static bool wlx_inputbox_edit(WLX_Context *ctx, const WLX_Inputbox_Opt *opt,
    WLX_Inputbox_State *state, WLX_Interaction inter, char *buffer, size_t buffer_size,
    size_t *io_len)
{
    size_t len = *io_len;
    if (inter.focused && inter.just_focused) {
        state->caret.cursor_pos = len;
        state->caret.selection_anchor = len;
        state->caret.cursor_blink_time = 0.0f;
        state->caret.preferred_x_valid = false;
    }
    WLX_Text_Edit edit = {
        .st = &state->caret, .buffer = buffer, .buffer_cap = buffer_size - 1, .length = &len,
        .caps = { .read_only = opt->read_only, .allow_newline = opt->multiline,
                  .word_delete = true, .mask_clipboard = opt->password },
        .revision = opt->revision,
    };
    bool changed = wlx_text_edit_phase(ctx, &edit, inter, opt->password);
    if (changed) buffer[len] = '\0';
    *io_len = len;
    return changed;
}

// Pointer-driver hooks for the inputbox: hits resolve through the frame's
// line records on the display text (mask under password), then map to the
// plain space; auto-scroll shifts the scroll (scroll_y for a multiline
// field, scroll_x for a single-line row) together with the
// already-positioned records so the post-scroll hit lands on the shifted
// geometry.
typedef struct {
    WLX_Context *ctx;
    WLX_Inputbox_State *state;
    const char *buffer;      // plain text
    size_t buf_len;
    const char *disp_text;   // display text (mask under password)
    size_t disp_len;
    WLX_Text_Style ts;
    WLX_Text_Line_Record *lines;
    size_t line_count;
    float max_scroll;
    float max_scroll_x;
    bool password;
} WLX_Inputbox_Mouse_Ctx;

static size_t wlx_inputbox_mouse_hit(void *user, float x, float y) {
    WLX_Inputbox_Mouse_Ctx *mc = (WLX_Inputbox_Mouse_Ctx *)user;
    size_t hit_disp = wlx_text_offset_at_point_from_lines(mc->ctx, mc->disp_text, mc->disp_len,
        mc->ts, mc->lines, mc->line_count, x, y);
    return wlx_inputbox_plain_offset(mc->buffer, mc->buf_len, hit_disp, mc->password);
}

static void wlx_inputbox_mouse_word_bounds(void *user, size_t hit, size_t *start, size_t *end) {
    WLX_Inputbox_Mouse_Ctx *mc = (WLX_Inputbox_Mouse_Ctx *)user;
    size_t hit_disp = wlx_inputbox_display_offset(mc->buffer, mc->buf_len, hit, mc->password);
    size_t word_start = 0, word_end = 0;
    wlx_text_word_bounds(mc->disp_text, mc->disp_len, hit_disp, &word_start, &word_end);
    *start = wlx_inputbox_plain_offset(mc->buffer, mc->buf_len, word_start, mc->password);
    *end = wlx_inputbox_plain_offset(mc->buffer, mc->buf_len, word_end, mc->password);
}

// Move one axis of the inputbox view by `delta`, clamped to [0, max_scroll],
// and shift the frame's already-placed records with it so everything the
// rest of the frame reads from them (hits, caret, anchor, draw) is the
// scrolled geometry. The caret-follow and the drag auto-scroll on either
// axis come through here. Returns the delta applied.
static float wlx_inputbox_scroll_by(float *scroll, float max_scroll, float delta,
    bool axis_x, WLX_Text_Line_Record *lines, size_t line_count)
{
    float new_scroll = wlx_clampf(*scroll + delta, 0.0f, max_scroll);
    float applied = new_scroll - *scroll;
    if (applied == 0.0f) return 0.0f;
    *scroll = new_scroll;
    for (size_t i = 0; i < line_count; i++) {
        if (axis_x) lines[i].origin_x -= applied;
        else lines[i].origin_y -= applied;
    }
    return applied;
}

static bool wlx_inputbox_mouse_auto_scroll(void *user, float over_x, float over_y, float dt) {
    WLX_Inputbox_Mouse_Ctx *mc = (WLX_Inputbox_Mouse_Ctx *)user;
    bool room = false;
    if (over_x != 0.0f && mc->max_scroll_x > 0.0f) {
        room = wlx_text_drag_scroll_room(mc->state->scroll_x, mc->max_scroll_x, over_x);
        wlx_inputbox_scroll_by(&mc->state->scroll_x, mc->max_scroll_x,
            over_x * WLX_TEXT_DRAG_SCROLL_GAIN * dt, true, mc->lines, mc->line_count);
    }
    if (over_y != 0.0f && mc->max_scroll > 0.0f) {
        room = wlx_text_drag_scroll_room(mc->state->scroll_y, mc->max_scroll, over_y) || room;
        wlx_inputbox_scroll_by(&mc->state->scroll_y, mc->max_scroll,
            over_y * WLX_TEXT_DRAG_SCROLL_GAIN * dt, false, mc->lines, mc->line_count);
    }
    return room;
}

// Per-frame band and display-text resolve: the text band placed by the
// vertical component of opt.content_align (inset by the caller's icon band), and
// the password mask.
typedef struct {
    WLX_Rect text_rect;     // text band inside the field interior
    float line_h;           // backend-reported line height (fallback font_size)
    size_t buf_len;         // plaintext length
    const char *disp_text;  // display text (mask under password)
    size_t disp_len;
} WLX_Inputbox_Band;

static WLX_Inputbox_Band wlx_inputbox_resolve_band(WLX_Context *ctx,
    const WLX_Inputbox_Opt *opt, const char *buffer, size_t buf_len, WLX_Rect input_rect,
    WLX_Text_Style ts, float border_inset, float icon_band, bool icon_leading,
    char *mask_buf, size_t mask_cap)
{
    // Size the text band by the backend's reported line height, not by
    // opt.font_size. Leading, descenders, and any backend-side font scaling
    // make the rendered line taller than the nominal size; a band shorter
    // than the line gets clipped by the fitted-text scissor (cropped
    // descenders). The band is at least one line tall so a single line is
    // never clipped, and it is placed within the box interior by the
    // vertical component of opt.content_align: WLX_LEFT (default) centers, the
    // WLX_TOP_* family top-anchors (for tall multi-line note fields), and
    // the WLX_BOTTOM_* family bottom-anchors.
    float line_h = wlx_text_line_height(ctx, ts, NULL);

    float interior_h = input_rect.h - border_inset * 2.0f;
    if (interior_h < 0.0f) interior_h = 0.0f;
    float text_h = line_h > interior_h ? line_h : interior_h;

    float band_slack = interior_h - text_h;
    float band_off;
    switch (opt->content_align) {
        case WLX_TOP: case WLX_TOP_LEFT: case WLX_TOP_CENTER: case WLX_TOP_RIGHT:
            band_off = 0.0f; break;
        case WLX_BOTTOM: case WLX_BOTTOM_LEFT: case WLX_BOTTOM_CENTER: case WLX_BOTTOM_RIGHT:
            band_off = band_slack; break;
        default:
            band_off = band_slack * 0.5f; break;
    }

    // A leading icon pushes the text start right; a trailing icon only
    // narrows the band. Either way the band width drops by icon_band, and
    // the width is clamped so a narrow field can't produce a negative
    // width or push the caret clamp out of bounds.
    float text_lead_inset = WLX_TEXT_FIELD_INSET + (icon_leading ? icon_band : 0.0f);
    float text_w = input_rect.w - WLX_TEXT_FIELD_INSET - WLX_TEXT_CARET_ROOM - icon_band;
    if (text_w < 0.0f) text_w = 0.0f;

    WLX_Rect text_rect = {
        .x = input_rect.x + text_lead_inset,
        .y = input_rect.y + border_inset + band_off,
        .w = text_w,
        .h = text_h
    };

    // Password mode renders a mask (one byte per plaintext unit, a
    // grapheme cluster) while the buffer keeps the plaintext. Every
    // geometry query below (hit test, line bounds, caret, highlight,
    // draw) runs on the display text; offsets map between the domains
    // via the unit index.
    const char *disp_text = buffer;
    size_t disp_len = buf_len;
    if (opt->password) {
        disp_len = 0;
        size_t mask_off = 0;
        while (mask_off < buf_len && disp_len < mask_cap - 1) {
            mask_buf[disp_len++] = '*';
            mask_off = wlx_text_unit_next(buffer, buf_len, mask_off);
        }
        mask_buf[disp_len] = '\0';
        disp_text = mask_buf;
    }

    return (WLX_Inputbox_Band){
        .text_rect = text_rect, .line_h = line_h,
        .buf_len = buf_len, .disp_text = disp_text, .disp_len = disp_len,
    };
}

// The frame's line records plus the scroll state resolved around them:
// scratch build with the scrollbar-width prediction, the strip decision
// and one rebuild at the final width, the wheel, the thumb gesture, and
// the virtual re-anchor for a scrolled run.
typedef struct {
    WLX_Text_Line_Record *lines;   // NULL on scratch allocation failure
    size_t line_count;
    WLX_Text_Line_Array_Result line_array;
    WLX_Rect text_rect;            // narrowed when the scrollbar shows
    WLX_Rect sb_track;
    float sb_w;
    bool sb_visible;
    float content_h;
    float max_scroll;
    float max_scroll_x;            // single-line: max(0, row width + caret room - band w)
} WLX_Inputbox_Lines;

// The multiline field's vertical scroll: the range content taller than
// the band leaves, the wheel and the scrollbar thumb drag, then the
// records re-anchored to the virtual rect scroll_y above the band.
static void wlx_inputbox_scroll_y(WLX_Context *ctx, const WLX_Inputbox_Opt *opt,
    WLX_Inputbox_State *state, WLX_Interaction inter, int font_size, WLX_Inputbox_Lines *r)
{
    r->max_scroll = 0.0f;
    if (opt->multiline && r->content_h > r->text_rect.h) r->max_scroll = r->content_h - r->text_rect.h;
    state->scroll_y = wlx_clampf(state->scroll_y, 0.0f, r->max_scroll);

    // Wheel scrolling: the field under the pointer, with scrollable overflow,
    // owns the wheel; the consume helper leaves the delta to the enclosing
    // panel when nothing can move.
    if (wlx_wheel_on(ctx, inter)) {
        wlx_wheel_consume(ctx, &state->scroll_y, r->max_scroll,
            WLX_WHEEL_SCROLL_SPEED);
    }

    // Scrollbar thumb drag on raw mouse primitives. Runs before the
    // caret mouse block below, which skips presses on the bar strip so
    // a thumb press never places the caret or starts a selection.
    if (r->sb_visible && !inter.disabled) {
        WLX_Rect sb_rect = wlx_scrollbar_rect(r->sb_track, r->content_h, state->scroll_y, r->sb_w);
        state->scroll_y = wlx_thumb_drag_update(ctx, r->sb_track, sb_rect, true,
            r->max_scroll, state->scroll_y, &state->caret.vbar, NULL);
    } else {
        state->caret.vbar = (WLX_Thumb_Drag){0};
    }

    if (r->max_scroll > 0.0f) {
        WLX_Rect virt_rect = { r->text_rect.x, r->text_rect.y - state->scroll_y, r->text_rect.w, r->content_h };
        wlx_text_align_lines(virt_rect, opt->content_align, r->line_array.line_h,
            WLX_VMETRIC_LINE_HEIGHT, font_size, r->lines, r->line_count);
    }
}

// A single-line row wider than the band scrolls horizontally: the
// content extent is the row's measured width plus the caret room
// past its last glyph, so the scroll range reaches the row end with
// the caret there inside the band (the caret-follow keeps the same
// room past the caret). The record was built at an
// unbounded width, so it is placed here: against the band while
// the row fits (the band alignment applies untouched; scroll_x
// clamps to zero) and against a virtual rect scroll_x pixels left
// of the band while it overflows (the horizontal alignment yields
// to the scroll; the vertical placement is unchanged). An unfocused
// field shows the start of its text.
static void wlx_inputbox_place_row(WLX_Context *ctx, const WLX_Inputbox_Opt *opt,
    WLX_Inputbox_State *state, WLX_Interaction inter, int font_size, WLX_Inputbox_Lines *r)
{
    r->max_scroll_x = 0.0f;
    if (!opt->multiline) {
        float caret_margin = WLX_TEXT_CARET_ROOM;
        float content_w = (r->line_count > 0 ? r->lines[0].measured_w : 0.0f) + caret_margin;
        if (content_w > r->text_rect.w) r->max_scroll_x = content_w - r->text_rect.w;
        if (!inter.focused) state->scroll_x = 0.0f;
        // The horizontal wheel moves a hovered, focused row with
        // scrollable overflow (an unfocused row is pinned at its start,
        // so it leaves the delta to the enclosing panel, as the consume
        // helper does whenever nothing can move).
        if (inter.hover && inter.focused && !inter.disabled) {
            wlx_wheel_consume_x(ctx, &state->scroll_x, r->max_scroll_x,
                WLX_WHEEL_SCROLL_SPEED);
        }
        state->scroll_x = wlx_clampf(state->scroll_x, 0.0f, r->max_scroll_x);
        WLX_Rect row_rect = r->text_rect;
        if (r->max_scroll_x > 0.0f && r->line_count > 0) {
            // Exactly as wide as the row's alignment width, so the
            // horizontal alignment has no slack to apply: the row starts
            // at the virtual rect's left edge, scroll_x pixels left of
            // the band, whatever content_align says.
            row_rect.x = r->text_rect.x - state->scroll_x;
            row_rect.w = r->lines[0].advance_w;
        }
        wlx_text_align_lines(row_rect, opt->content_align, r->line_array.line_h,
            WLX_VMETRIC_LINE_HEIGHT, font_size, r->lines, r->line_count);
    } else {
        state->scroll_x = 0.0f;
    }
}

static WLX_Inputbox_Lines wlx_inputbox_build_lines(WLX_Context *ctx,
    const WLX_Inputbox_Opt *opt, WLX_Inputbox_State *state, WLX_Interaction inter,
    const char *disp_text, size_t disp_len, WLX_Text_Style ts, WLX_Rect text_rect,
    WLX_Rect input_rect, float border_inset)
{
    // One line-record build serves every geometry consumer below (mouse
    // hit-test, HOME/END and UP/DOWN line lookups, caret, selection
    // highlight, and the text draw). It runs after the key handling, so
    // every text mutation of this frame is already in the buffer and the
    // records cannot go stale mid-frame. On allocation failure the
    // consumers degrade to their empty-line behavior. Multiline fields
    // run on their own (larger) text-run budget; single-line fields
    // keep the global caps.
    size_t build_line_cap = opt->multiline
        ? WLX_INPUTBOX_MULTILINE_MAX_LINES : WLX_TEXT_RUN_MAX_LINES;
    size_t build_unit_cap = opt->multiline
        ? WLX_INPUTBOX_MULTILINE_MAX_UNITS : WLX_TEXT_RUN_MAX_UNITS;
    WLX_Text_Line_Record *lines = wlx_text_line_scratch(ctx, build_line_cap);
    WLX_Text_Line_Array_Result line_array = {0};

    // The scrollbar reserves a strip of the band when the run overflows,
    // but the run must be built at some width before the overflow is
    // known. In wrap mode content height is monotonic in width (a
    // narrower band only adds wrap lines), so last frame's visibility
    // picks this frame's probe width: a correct guess costs one build
    // instead of two, and a wrong one is caught below and rebuilt once
    // at the final width. Content that overflows the narrowed band while
    // fitting the full one keeps its scrollbar (sticky hysteresis; the
    // bar stays scrollable). Non-wrap fields never predict: their build
    // stops at the first width-truncated line, which makes content
    // height anti-monotonic in width and would let a narrow probe flip
    // the decision every frame.
    float sb_w = wlx_theme_scrollbar_width(ctx->theme);
    WLX_Rect sb_track = wlx_text_field_sb_track(input_rect, border_inset, text_rect.y, text_rect.h);
    bool predict_sb = opt->multiline && opt->wrap && opt->show_scrollbar
        && state->sb_was_visible;
    WLX_Rect probe_rect = text_rect;
    if (predict_sb) {
        probe_rect.w -= sb_w;
        if (probe_rect.w < 0.0f) probe_rect.w = 0.0f;
    }
    // A single-line field builds its one row at an unbounded fit width
    // (the resolve step forced wrap off): the record covers the whole
    // row up to the unit budget, and the horizontal block below places
    // it against the band or the scrolled virtual rect.
    if (!opt->multiline) probe_rect.w = WLX_INPUTBOX_ROW_FIT_W;
    if (lines != NULL) {
        wlx_text_prepare_lines_slice(ctx, probe_rect, disp_text, disp_len, ts,
            (WLX_Text_Prepare_Opt){ .align = opt->content_align, .wrap = opt->wrap,
                                    .wrap_strict_ws = true,
                                    .text_unit_cap = build_unit_cap },
            lines, build_line_cap, &line_array);
    }
    size_t line_count = lines != NULL ? line_array.line_count : 0;

    // Multiline content taller than the band scrolls: the line records
    // are re-anchored to a virtual rect starting scroll_y pixels above
    // the band, so every consumer below (hit-test, caret, selection,
    // draw) sees the shifted geometry and the band-clipping draws crop
    // it to the visible window. The virtual rect is exactly content
    // tall, which top-anchors the run regardless of the vertical align
    // component; when content fits, scroll_y clamps to zero and the
    // band alignment applies untouched.
    float content_h = (float)line_count * line_array.line_h;

    bool sb_visible = opt->multiline && opt->show_scrollbar && content_h > text_rect.h;
    if (sb_visible) {
        text_rect.w -= sb_w;
        if (text_rect.w < 0.0f) text_rect.w = 0.0f;
    }
    if (sb_visible != predict_sb && lines != NULL) {
        wlx_text_prepare_lines_slice(ctx, text_rect, disp_text, disp_len, ts,
            (WLX_Text_Prepare_Opt){ .align = opt->content_align, .wrap = opt->wrap,
                                    .wrap_strict_ws = true,
                                    .text_unit_cap = build_unit_cap },
            lines, build_line_cap, &line_array);
        line_count = line_array.line_count;
        content_h = (float)line_count * line_array.line_h;
    }
    state->sb_was_visible = sb_visible;

    WLX_Inputbox_Lines r = {
        .lines = lines, .line_count = line_count, .line_array = line_array,
        .text_rect = text_rect, .sb_track = sb_track, .sb_w = sb_w,
        .sb_visible = sb_visible, .content_h = content_h,
    };
    wlx_inputbox_scroll_y(ctx, opt, state, inter, ts.font_size, &r);
    wlx_inputbox_place_row(ctx, opt, state, inter, ts.font_size, &r);
    return r;
}

// UP/DOWN move the caret to the adjacent visual line, aiming at a
// sticky column: the first vertical move latches the caret x and
// later moves keep aiming at it across shorter lines, until a
// horizontal caret change invalidates it. UP on the first line
// clamps to the line start, DOWN on the last line to the line end
// (and the clamp drops the latched column). SHIFT extends the
// selection; without it the anchor follows the caret.
static void wlx_inputbox_caret_vertical(WLX_Context *ctx, const WLX_Inputbox_Opt *opt,
    WLX_Inputbox_State *state, const char *buffer, const WLX_Inputbox_Band *ib,
    const WLX_Inputbox_Lines *il, WLX_Text_Style ts, bool shift)
{
    const char *disp_text = ib->disp_text;
    size_t disp_len = ib->disp_len;
    size_t buf_len = ib->buf_len;
    WLX_Text_Line_Record *lines = il->lines;
    size_t line_count = il->line_count;
    WLX_Rect text_rect = il->text_rect;
    bool up_hit   = opt->multiline && wlx_is_key_actuated(ctx, WLX_KEY_UP);
    bool down_hit = opt->multiline && wlx_is_key_actuated(ctx, WLX_KEY_DOWN);
    if (up_hit != down_hit && line_count > 0) {
        size_t disp_cursor = wlx_text_normalize_cursor_offset(disp_text, il->line_array.text_length,
            wlx_inputbox_display_offset(buffer, buf_len, state->caret.cursor_pos, opt->password));

        size_t line_idx = line_count - 1;
        for (size_t i = 0; i < line_count; i++) {
            if (wlx_text_caret_on_row(&lines[i], disp_cursor, disp_len)) { line_idx = i; break; }
        }

        if (!state->caret.preferred_x_valid) {
            float caret_x = text_rect.x;
            float caret_y = text_rect.y;
            wlx_text_resolve_cursor_from_lines(ctx, text_rect, disp_text, disp_len, ts,
                lines, line_count, disp_cursor, &caret_x, &caret_y);
            state->caret.preferred_x = caret_x;
            state->caret.preferred_x_valid = true;
        }

        size_t target_disp;
        if (up_hit && line_idx == 0) {
            target_disp = lines[0].cursor_start;
            state->caret.preferred_x_valid = false;
        } else if (down_hit && line_idx == line_count - 1) {
            target_disp = lines[line_idx].cursor_end;
            state->caret.preferred_x_valid = false;
        } else {
            size_t target_idx = up_hit ? line_idx - 1 : line_idx + 1;
            target_disp = wlx_text_offset_at_point_from_lines(ctx, disp_text, disp_len, ts,
                lines, line_count, state->caret.preferred_x,
                lines[target_idx].origin_y + lines[target_idx].line_h * 0.5f);
        }

        state->caret.cursor_pos = wlx_inputbox_plain_offset(buffer, buf_len, target_disp, opt->password);
        if (!shift) state->caret.selection_anchor = state->caret.cursor_pos;
        state->caret.cursor_blink_time = 0.0f;
    }
}

// Pointer and line-based caret input for a focused inputbox, resolved
// against the frame's line records (the same records the caret and draw
// use, so the jump targets always match what is on screen): the pointer
// driver behind the scrollbar-strip exclusion, HOME/END on the visual
// line (command modifier stretches to the whole buffer), and UP/DOWN
// visual-line motion with the sticky column.
static void wlx_inputbox_caret_input(WLX_Context *ctx, const WLX_Inputbox_Opt *opt,
    WLX_Inputbox_State *state, WLX_Interaction inter, const char *buffer,
    const WLX_Inputbox_Band *ib, const WLX_Inputbox_Lines *il, WLX_Text_Style ts,
    WLX_Rect input_rect)
{
    if (!inter.focused || inter.disabled) return;
    // While a composition string is in the buffer the keys and the pointer
    // belong to the input method: no caret placement, no drag.
    if (wlx_text_edit_composing(&state->caret)) {
        wlx_text_edit_gesture_end(&state->caret);
        return;
    }

    const char *disp_text = ib->disp_text;
    size_t disp_len = ib->disp_len;
    size_t buf_len = ib->buf_len;
    WLX_Text_Line_Record *lines = il->lines;
    size_t line_count = il->line_count;
    WLX_Rect text_rect = il->text_rect;
    bool shift = wlx_mod_down(ctx, WLX_MOD_SHIFT);

    // Mouse: a click inside the field places the caret at the nearest
    // text boundary; repeated clicks on the same spot widen the
    // selection to word then all; dragging while held extends it.
    // Presses on the scrollbar strip belong to the thumb gesture and
    // must not touch the caret or the selection.
    bool sb_strip_hit = il->sb_visible && wlx_rect_contains(
        (WLX_Rect){ il->sb_track.x + il->sb_track.w - il->sb_w, il->sb_track.y,
                    il->sb_w, il->sb_track.h },
        (float)ctx->input.mouse_x, (float)ctx->input.mouse_y);
    bool press = ctx->input.mouse_clicked && !sb_strip_hit
        && !state->caret.vbar.active
        && wlx_rect_contains(input_rect,
            (float)ctx->input.mouse_x, (float)ctx->input.mouse_y);
    WLX_Inputbox_Mouse_Ctx mouse_ctx = {
        .ctx = ctx, .state = state,
        .buffer = buffer, .buf_len = buf_len,
        .disp_text = disp_text, .disp_len = disp_len,
        .ts = ts, .lines = lines, .line_count = line_count,
        .max_scroll = il->max_scroll, .max_scroll_x = il->max_scroll_x,
        .password = opt->password,
    };
    WLX_Text_Mouse_Ops mouse_ops = {
        .user = &mouse_ctx,
        .hit = wlx_inputbox_mouse_hit,
        .word_bounds = wlx_inputbox_mouse_word_bounds,
        .auto_scroll = wlx_inputbox_mouse_auto_scroll,
        // An overflowing row auto-scrolls toward the pointer, so the drag
        // hit stays at the band edge and the view, not the pointer's
        // overshoot, carries the selection on.
        .clamp_drag_x = il->max_scroll_x > 0.0f,
    };
    wlx_text_edit_handle_mouse(ctx, &state->caret, text_rect, buf_len,
        shift, press, &mouse_ops);

    // HOME/END jump within the visual line under the caret; the
    // command modifier stretches the jump to the whole buffer, and
    // SHIFT extends the selection instead of collapsing it.
    bool home_hit = wlx_is_key_actuated(ctx, WLX_KEY_HOME);
    bool end_hit  = wlx_is_key_actuated(ctx, WLX_KEY_END);
    if (home_hit || end_hit) {
        if (wlx_mod_command_down(ctx)) {
            state->caret.cursor_pos = end_hit ? buf_len : 0;
        } else {
            size_t disp_cursor = wlx_inputbox_display_offset(buffer, buf_len,
                state->caret.cursor_pos, opt->password);
            size_t line_start = 0, line_end = disp_len;
            wlx_inputbox_visual_line_bounds_from_lines(disp_text, disp_len,
                lines, line_count, disp_cursor, &line_start, &line_end);
            state->caret.cursor_pos = wlx_inputbox_plain_offset(buffer, buf_len,
                end_hit ? line_end : line_start, opt->password);
        }
        if (!shift) state->caret.selection_anchor = state->caret.cursor_pos;
        state->caret.cursor_blink_time = 0.0f;
        state->caret.preferred_x_valid = false;
    }

    wlx_inputbox_caret_vertical(ctx, opt, state, buffer, ib, il, ts, shift);
}

// Resolve the caret from the shared line records so it cannot drift from
// the wrapped lines, explicit newlines, and long buffers the draw
// renders, then caret-follow: a caret move or edit this frame, or the
// frame that focuses the field, drags the view the minimal distance that
// puts the caret line fully inside the band (multiline, scroll_y) or the
// caret plus its room inside the band (single-line, scroll_x), shifting
// the already-positioned records in place. The focus frame counts because
// a keyboard focus parks the caret where the last focused frame latched
// it, at the end of a view the blur reset to its start. Wheel scrolling
// never moves the caret, so it may park the caret outside the window; the
// next caret change snaps the view back to it.
static void wlx_inputbox_caret_resolve(WLX_Context *ctx, const WLX_Inputbox_Opt *opt,
    WLX_Inputbox_State *state, WLX_Interaction inter, bool changed, const char *buffer,
    const WLX_Inputbox_Band *ib, const WLX_Inputbox_Lines *il, WLX_Text_Style ts,
    float *out_cursor_x, float *out_cursor_y)
{
    const char *disp_text = ib->disp_text;
    size_t disp_len = ib->disp_len;
    WLX_Rect text_rect = il->text_rect;
    float cursor_x = text_rect.x;
    float cursor_y = text_rect.y;

    // An empty buffer has no line records; anchor the caret where an
    // empty run would start under this alignment.
    if (inter.focused) {
        if (disp_len == 0) {
            WLX_Rect aligned = wlx_align_rect(text_rect, 0.0f, il->line_array.line_h, opt->content_align);
            cursor_x = aligned.x;
            cursor_y = aligned.y;
        } else {
            wlx_text_resolve_cursor_from_lines(ctx, text_rect, disp_text, disp_len, ts,
                il->lines, il->line_count,
                wlx_text_normalize_cursor_offset(disp_text, disp_len,
                    wlx_inputbox_display_offset(buffer, ib->buf_len, state->caret.cursor_pos, opt->password)),
                &cursor_x, &cursor_y);
        }
    }

    // A held thumb or an auto-scrolling drag holds the view
    // (wlx_text_edit_view_held); the focus frame counts as a trigger.
    bool follow_due = wlx_text_edit_follow_due(&state->caret, inter.focused, changed,
        inter.just_focused);
    if (follow_due && il->max_scroll > 0.0f) {
        float follow = 0.0f;
        if (cursor_y < text_rect.y) {
            follow = cursor_y - text_rect.y;
        } else if (cursor_y + il->line_array.line_h > text_rect.y + text_rect.h) {
            follow = (cursor_y + il->line_array.line_h) - (text_rect.y + text_rect.h);
        }
        cursor_y -= wlx_inputbox_scroll_by(&state->scroll_y, il->max_scroll, follow,
            false, il->lines, il->line_count);
    }
    if (follow_due && il->max_scroll_x > 0.0f) {
        float caret_margin = WLX_TEXT_CARET_ROOM;
        float follow = 0.0f;
        if (cursor_x < text_rect.x) {
            follow = cursor_x - text_rect.x;
        } else if (cursor_x + caret_margin > text_rect.x + text_rect.w) {
            follow = (cursor_x + caret_margin) - (text_rect.x + text_rect.w);
        }
        cursor_x -= wlx_inputbox_scroll_by(&state->scroll_x, il->max_scroll_x, follow,
            true, il->lines, il->line_count);
    }
    wlx_text_edit_caret_latch(&state->caret, inter.focused);

    // The composition anchor: the caret's visual line and the caret's
    // offset in it, for the platform's input method. Placement, not
    // drawing, so the caret's placement records it.
    wlx_text_edit_anchor(ctx, inter, opt->read_only, il->text_rect, cursor_x, cursor_y,
        ib->line_h, (opt->multiline ? WLX_TEXT_FIELD_MULTILINE : 0u)
            | (opt->password ? WLX_TEXT_FIELD_PASSWORD : 0u));

    *out_cursor_x = cursor_x;
    *out_cursor_y = cursor_y;
}

// Draw pass over the frame's records: selection highlight between the
// field background and the text, the text run, the caret (centered on
// its line, clamped to the field interior with a breathing margin), and
// the scrollbar thumb last so it overlays the band edge. A focused,
// editable field also records the composition anchor from the caret's
// line, whatever the blink.
static void wlx_inputbox_draw_content(WLX_Context *ctx, const WLX_Inputbox_Opt *opt,
    WLX_Inputbox_State *state, WLX_Interaction inter, const char *buffer,
    const WLX_Inputbox_Band *ib, const WLX_Inputbox_Lines *il, WLX_Text_Style ts,
    WLX_Rect input_rect, float border_inset, float cursor_x, float cursor_y)
{
    const char *disp_text = ib->disp_text;
    size_t disp_len = ib->disp_len;
    WLX_Rect text_rect = il->text_rect;
    float line_h = ib->line_h;

    // The inputbox draws no tab stops: its measures are the plain range
    // measures, which a tab advance of 0 selects.
    WLX_Text_Measure_Args m = { ctx, disp_text, disp_len, ts, 0.0f, 0.0f };
    if (inter.focused && wlx_text_edit_has_selection(&state->caret)) {
        wlx_text_draw_range(text_rect, &m,
            NULL, il->lines, il->line_count,
            wlx_inputbox_display_offset(buffer, ib->buf_len, wlx_text_edit_selection_min(&state->caret), opt->password),
            wlx_inputbox_display_offset(buffer, ib->buf_len, wlx_text_edit_selection_max(&state->caret), opt->password),
            opt->selection_color, WLX_TEXT_MARK_BAND);
    }

    // A composition string in progress: underlined, its selected clause
    // in the selection colour. Display offsets, so a masked field
    // underlines its mask glyphs.
    WLX_Text_Preedit_Ranges pr;
    if (wlx_text_edit_preedit_ranges(ctx, &state->caret, inter.focused, buffer, ib->buf_len, &pr)) {
        if (pr.clause_end > pr.clause_start) {
            wlx_text_draw_range(text_rect, &m,
                NULL, il->lines, il->line_count,
                wlx_inputbox_display_offset(buffer, ib->buf_len, pr.clause_start, opt->password),
                wlx_inputbox_display_offset(buffer, ib->buf_len, pr.clause_end, opt->password),
                opt->selection_color, WLX_TEXT_MARK_BAND);
        }
        wlx_text_draw_range(text_rect, &m,
            NULL, il->lines, il->line_count,
            wlx_inputbox_display_offset(buffer, ib->buf_len, pr.span_start, opt->password),
            wlx_inputbox_display_offset(buffer, ib->buf_len, pr.span_end, opt->password),
            ts.color, WLX_TEXT_MARK_UNDERLINE);
    }

    wlx_draw_text_lines_fitted(ctx, text_rect, disp_text, disp_len, ts, il->lines, il->line_count);


    // cursor_y is the top of the line band (line_h tall). Center a
    // font_size-tall caret on the line so it tracks the vertically
    // centered text, then clamp both ends to the field interior (with a
    // small breathing margin) so a line height taller than a cramped
    // interior -- e.g. a small font in a short field, where the backend's
    // reported line_h exceeds the box interior -- can't produce a caret
    // that spans the whole box and sits on the bottom border. When the
    // interior is too tight to keep the full font_size height, the caret
    // shrinks to fit rather than overflow.
    float caret_top = cursor_y + (line_h - (float)opt->font_size) * 0.5f;
    float caret_bottom = caret_top + (float)opt->font_size;
    float caret_limit_top = input_rect.y + border_inset + WLX_INPUTBOX_CARET_MARGIN;
    float caret_limit_bottom = input_rect.y + input_rect.h - border_inset - WLX_INPUTBOX_CARET_MARGIN;
    if (caret_limit_bottom > caret_limit_top) {
        if (caret_top < caret_limit_top) caret_top = caret_limit_top;
        if (caret_bottom > caret_limit_bottom) caret_bottom = caret_limit_bottom;
    }
    float cursor_height = caret_bottom - caret_top;
    if (cursor_height < 1.0f) cursor_height = 1.0f;
    float caret_y = caret_top;
    if (inter.focused) wlx_text_edit_request_blink_edge(ctx, &state->caret);

    // Draw cursor if focused and inside the text rect on both axes. The
    // top and left checks run on the unclamped caret: a caret line
    // scrolled above the band, or a caret the wheel scrolled out past the
    // left edge, must not clamp into view as a sliver pinned to the
    // border.
    if (inter.focused && cursor_x < (text_rect.x + text_rect.w)
        && cursor_x + WLX_TEXT_CARET_WIDTH > text_rect.x
        && (cursor_y + line_h) > text_rect.y
        && (caret_y + cursor_height) <= (text_rect.y + text_rect.h + 1.0f)
        && wlx_text_caret_blink_on(state->caret.cursor_blink_time)) {
        wlx_text_caret_draw(ctx, text_rect, cursor_x, caret_y, cursor_height, opt->cursor_color);
    }

    // The thumb rect is recomputed here because wheel, drag, and
    // caret-follow may all have moved the offset since the interaction
    // pass.
    if (il->sb_visible) {
        wlx_scrollbar_thumb_draw(ctx,
            wlx_scrollbar_rect(il->sb_track, il->content_h, state->scroll_y, il->sb_w),
            state->caret.vbar.active, ctx->theme->scrollbar.bar, ctx->theme->hover_brightness);
    }
}

// Reserve an interior band for an optional leading/trailing icon and draw
// the glyph centered vertically within the field interior. The band insets
// the text and caret below so they never overlap the icon. Centering is on
// the field interior, independent of opt.content_align - a glyph is not text and
// must not follow a multi-line text band. icon_band stays 0 when no texture
// is set, so a text-only field keeps its original geometry exactly.
static float wlx_inputbox_draw_icon(WLX_Context *ctx, const WLX_Inputbox_Opt *opt,
    WLX_Rect input_rect, float border_inset, bool icon_leading)
{
    float icon_band = 0.0f;
    if (wlx_widget_has_image(opt->texture)) {
        float icon_interior_h = input_rect.h - border_inset * 2.0f;
        if (icon_interior_h < 0.0f) icon_interior_h = 0.0f;

        float icon_sz = wlx_widget_auto_image_size(
            opt->image_size, WLX_IMAGE_PLACEMENT_LEFT, input_rect,
            (float)opt->font_size, true);
        if (icon_sz > icon_interior_h) icon_sz = icon_interior_h;

        if (icon_sz > 0.0f) {
            float icon_x = icon_leading
                ? input_rect.x + WLX_TEXT_FIELD_INSET
                : input_rect.x + input_rect.w - WLX_TEXT_FIELD_INSET - icon_sz;
            float icon_y = input_rect.y + (input_rect.h - icon_sz) * 0.5f;
            WLX_Rect icon_cell = { icon_x, icon_y, icon_sz, icon_sz };

            WLX_Rect icon_src = wlx_widget_image_src(opt->texture, opt->texture_src);
            WLX_Rect fit_src, fit_dst;
            wlx_resolve_image_fit(icon_cell, icon_src, WLX_IMAGE_SCALE_FIT, WLX_CENTER,
                                  &fit_src, &fit_dst);
            wlx_draw_texture(ctx, opt->texture, fit_src, fit_dst, opt->texture_tint);

            icon_band = icon_sz + opt->image_text_gap;
        }
    }
    return icon_band;
}

WLXDEF bool wlx_inputbox_impl(WLX_Context *ctx, const char *label, char *buffer, size_t buffer_size,
    WLX_Inputbox_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_inputbox", "wlx_inputbox_opt_defaults", file, line);
    // A missing pointer is reported, and the widget runs disabled on a
    // stand-in, so it keeps its slot and the widgets after it keep theirs.
    char stand_in[2] = "";
    if (!WLX_CONTRACT_AT(ctx, buffer != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_inputbox: buffer must not be NULL; drawn disabled", file, line)) {
        buffer = stand_in;
        buffer_size = sizeof stand_in;
        opt.disabled = true;
    }
    WLX_HARD_ASSERT(buffer_size >= 2, "buffer_size must hold at least 1 char + null terminator");
    // Every later read and write stops at the buffer's NUL. A buffer with no
    // NUL inside buffer_size is the caller's error: it is terminated at its
    // last byte, so nothing reads or writes past the end.
    size_t buf_len = wlx_input_field_len(buffer, buffer_size);
    if (!WLX_CONTRACT_AT(ctx, buf_len < buffer_size, WLX_ERR_BAD_ARGUMENT,
            "wlx_inputbox: buffer is not NUL-terminated within buffer_size; "
            "it is terminated at its last byte", file, line)) {
        buf_len = buffer_size - 1;
        buffer[buf_len] = '\0';
    }
    wlx_resolve_opt_inputbox(ctx, &opt);

    WLX_Resolved_Padding rp = WLX_RESOLVE_CONTENT_PADDING_EX(ctx, opt, WLX_TEXT_FIELD_CONTENT_PADDING);

    // Ensure height can fit the font plus content padding on both sides.
    float min_h = (float)opt.font_size + rp.top + rp.bottom + WLX_TEXT_FIELD_MIN_HEIGHT_SLACK;
    if (!wlx_is_negative_unset(opt.height) && opt.height < min_h) opt.height = min_h;

    // Prologue: open the widget call and resolve its interaction
    WLX_Widget_Call call = wlx_widget_open(ctx, opt.id, WLX_WIDGET_LAYOUT(opt), file, line);
    WLX_Rect wr = call.rect;

    // Scale the resolved padding so the content rect never has negative
    // dimensions even when the layout slot constrains wr below opt.height.
    wlx_clamp_resolved_padding(&rp, wr.w, wr.h);

    WLX_Interaction inter = wlx_get_interaction_for(
        ctx,
        wr,
        WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS | WLX_INTERACT_TEXT_CURSOR
            | (opt.multiline ? WLX_INTERACT_FOCUS_HOLD_ENTER : 0)
            | wlx_take_focus_flag(opt.take_focus),
        opt.disabled,
        file, line
    );

    WLX_State persistent = wlx_get_state_impl(ctx, sizeof(WLX_Inputbox_State), file, line);
    // Per-widget persistent cursor state
    WLX_Inputbox_State *state = (WLX_Inputbox_State *)persistent.data;

    wlx_text_edit_tick_click_clock(ctx, &state->caret);
    if (inter.focused) wlx_text_edit_tick_blink(ctx, &state->caret);

    bool changed = wlx_inputbox_edit(ctx, &opt, state, inter, buffer, buffer_size, &buf_len);
    if (opt.out_focused != NULL) *opt.out_focused = inter.focused;

    WLX_Text_Style ts = { .font = opt.font, .font_size = opt.font_size, .color = opt.front_color, .spacing = opt.spacing };
    WLX_Text_Field_Chrome chrome = WLX_TEXT_FIELD_CHROME(opt);
    WLX_Text_Field_Frame field = wlx_text_field_frame(ctx, wr, rp, label, ts,
        opt.content_align, opt.label_wrap, inter.hover, inter.focused, inter.disabled, &chrome);
    WLX_Rect input_rect = field.input_rect;

    bool icon_leading = (opt.image_placement != WLX_IMAGE_PLACEMENT_RIGHT);
    float icon_band = wlx_inputbox_draw_icon(ctx, &opt, input_rect, field.border_inset,
        icon_leading);

    // Draw text content
    if (opt.font_size > 0) {
        float border_inset = field.border_inset;

        char mask_buf[WLX_INPUTBOX_MASK_MAX];
        WLX_Inputbox_Band ib = wlx_inputbox_resolve_band(ctx, &opt, buffer, buf_len, input_rect,
            ts, border_inset, icon_band, icon_leading, mask_buf, sizeof(mask_buf));

        WLX_Inputbox_Lines il = wlx_inputbox_build_lines(ctx, &opt, state, inter,
            ib.disp_text, ib.disp_len, ts, ib.text_rect, input_rect, border_inset);

        // Pointer and line-based interactions are resolved here rather than
        // with the other key handling because they need the resolved text
        // geometry (the same line records the caret and draw use below).
        wlx_inputbox_caret_input(ctx, &opt, state, inter, buffer, &ib, &il, ts, input_rect);

        float cursor_x = 0.0f, cursor_y = 0.0f;
        wlx_inputbox_caret_resolve(ctx, &opt, state, inter, changed, buffer,
            &ib, &il, ts, &cursor_x, &cursor_y);

        wlx_inputbox_draw_content(ctx, &opt, state, inter, buffer, &ib, &il, ts,
            input_rect, border_inset, cursor_x, cursor_y);
    }

    // Epilogue: close the widget call
    wlx_widget_close(ctx, call);
    return changed;
}

// ----------------------------------------------------------------------------
// W6 Scroll panels
//
// The scroll panel's frame: begin, content layout, wheel and thumb, end and
// close.
// ----------------------------------------------------------------------------

static void wlx_resolve_opt_scroll_panel(const WLX_Context *ctx, WLX_Scroll_Panel_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;
    // A transparent panel keeps a zero back_color so wlx_draw_box draws no fill and
    // the container surface shows through; otherwise a zero back_color defaults to
    // the theme background.
    if (!opt->transparent_background && wlx_color_is_zero(opt->back_color))
                                                  opt->back_color                 = theme->background;
    if (wlx_color_is_zero(opt->scrollbar_color))  opt->scrollbar_color            = theme->scrollbar.bar;
    // Square unless asked: an unset roundness is 0, not the theme's. The
    // scissor stays rectangular, so scrolled content can draw past a
    // rounded corner.
    if (wlx_is_negative_unset(opt->roundness)) opt->roundness = 0.0f;
    wlx_resolve_border(theme, &opt->border_color, &opt->border_width, &opt->roundness, &opt->rounded_segments);
    if (wlx_is_float_unset(opt->scrollbar_hover_brightness)) opt->scrollbar_hover_brightness = theme->hover_brightness;
    if (wlx_is_negative_unset(opt->scrollbar_width))       opt->scrollbar_width            = wlx_theme_scrollbar_width(theme);
    WLX_RESOLVE_VISUAL_STATE(ctx, opt, false,
        &opt->back_color, &opt->scrollbar_color, WLX_BORDER_VISUAL_COLORS(opt));
}

// Helper: set up scissor clipping, draw the scrollbar bar, and push the content layout.
static inline void wlx_scroll_panel_begin_content_layout(
    WLX_Context *ctx, WLX_Scroll_Panel_State *state, const WLX_Scroll_Panel_Opt *opt,
    WLX_Rect wr, float content_height, bool sb_visible, WLX_Rect sb_rect,
    const char *file, int line)
{
    // Contain nested content inside this layer's enclosing draw clip.
    wlx_begin_scissor_clipped(ctx, wr);

    // Draw scrollbar bar (interaction was already handled before this call).
    if (sb_visible) {
        wlx_scrollbar_thumb_draw(ctx, sb_rect, state->vbar.active,
            opt->scrollbar_color, opt->scrollbar_hover_brightness);
    }

    // Push the single-slot VERT layout that the scroll panel content fills.
    WLX_Rect content_rect = {
        .x = wr.x,
        .y = wr.y - state->scroll_offset,
        .w = wr.w - (opt->show_scrollbar && content_height > wr.h ? opt->scrollbar_width : 0),
        .h = content_height
    };
    WLX_Layout l = wlx_create_layout(ctx, content_rect, 1, WLX_VERT, 0.0f);
    l.file = file;
    l.line = line;
    l.owner = WLX_OWNER_SCROLL_PANEL;
    wlx_pool_push(&ctx->arena.layouts, WLX_Layout, l);
    // layout_begin: scroll panel - vb_force=!auto_height (bounded when not auto-sizing)
    WLX_DBG(layout_begin, ctx, !state->auto_height, NULL, 0, 0, NULL, 0);
}

// Prologue result for wlx_scroll_panel_begin_impl, analogous to WLX_Layout_Call.
// Returned by wlx_scroll_panel_open; passed by value through begin_impl.
typedef struct {
    WLX_Rect                rect;           // resolved panel widget rect
    WLX_Scroll_Panel_State *state;          // persistent state for this panel
    float                   content_height; // resolved content height for this frame
    float                   max_scroll;     // content_height - rect.h, clamped >= 0
} WLX_Scroll_Panel_Call;

// Common prologue for wlx_scroll_panel_begin_impl: pushes id, resolves opt, resolves
// rects, fetches and initialises persistent state, contributes to parent, saves and
// updates auto-scroll context, detects hover, and pushes onto the scroll-panel stack.
// opt is modified in-place by wlx_resolve_opt_scroll_panel before returning.
static inline WLX_Scroll_Panel_Call wlx_scroll_panel_open(
    WLX_Context *ctx, float content_height, WLX_Scroll_Panel_Opt *opt,
    const char *file, int line)
{
    bool pushed = wlx_scope_push(ctx, opt->id);

    wlx_resolve_opt_scroll_panel(ctx, opt);

    // The panel takes its slot as a widget does. It skips the widget
    // prologue's command range: its content gets ranges of its own.
    WLX_Widget_Layout ly = WLX_WIDGET_LAYOUT(*opt);
    WLX_Rect r = wlx_get_widget_cell_rect(ctx, ly.pos, ly.span, ly.padding,
        ly.padding_top, ly.padding_right, ly.padding_bottom, ly.padding_left, file, line);
    WLX_Rect wr = wlx_resolve_widget_rect(r, ly.width, ly.height, ly.min_w, ly.min_h,
        ly.max_w, ly.max_h, ly.align, ly.overflow);

    WLX_State persistent = wlx_get_state_impl(ctx, sizeof(WLX_Scroll_Panel_State), file, line);
    WLX_Scroll_Panel_State *state = (WLX_Scroll_Panel_State *)persistent.data;

    // Initialize content_height on first frame (when calloc'd to 0).
    if (state->content_height == 0.0f) {
        state->content_height = (content_height < 0) ? wr.h : content_height;
    }

    state->auto_height = (content_height < 0);
    state->panel_rect = wr;
    state->wheel_scroll_speed = opt->wheel_scroll_speed;

    // The panel reports its viewport to its parent as a widget reports
    // itself: its height, or its cell, with its slot padding where the
    // height sizes a CONTENT slot; its explicit width, if any (a panel
    // without .width offers none, since its viewport width would be
    // circular for a CONTENT-sized slot).
    wlx_widget_report(ctx, ly, r);

    // For auto height: keep previous frame's measured content_height (stored in state).
    // For explicit height: update directly.
    if (!state->auto_height) {
        state->content_height = content_height;
    }

    float ch = state->content_height;
    float max_scroll = ch - wr.h;
    if (max_scroll < 0) max_scroll = 0;

    // Panel-level hover for the wheel (consumed in wlx_scroll_panel_end): the
    // viewport clipped to the enclosing containers, so a panel cropped by a
    // .clip layout or scrolled out of an outer panel does not take the wheel
    // through its invisible part. Computed before this panel is pushed, so
    // its own viewport is not in the walk.
    state->hovered = wlx_rect_contains(wlx_interaction_clip_rect(ctx, wr),
        (float)ctx->input.mouse_x, (float)ctx->input.mouse_y);

    // Record whether an id was pushed so wlx_scroll_panel_end can pop it.
    state->pushed_scope = pushed;

    // Push onto scroll panel stack so wlx_scroll_panel_end can handle wheel events.
    wlx_pool_push(&ctx->arena.scroll_panels, WLX_Scroll_Panel_State *, state);

    return (WLX_Scroll_Panel_Call){
        .rect           = wr,
        .state          = state,
        .content_height = ch,
        .max_scroll     = max_scroll,
    };
}

WLXDEF void wlx_scroll_panel_begin_impl(WLX_Context *ctx, float content_height, WLX_Scroll_Panel_Opt opt, const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_scroll_panel_begin", "wlx_scroll_panel_opt_defaults", file, line);
    // Prologue: resolve opt, rects, state, contribute to parent, push scroll panel stack.
    WLX_Scroll_Panel_Call call = wlx_scroll_panel_open(ctx, content_height, &opt, file, line);

    // Scrollbar geometry.
    bool sb_visible = opt.show_scrollbar && call.content_height > call.rect.h;
    WLX_Rect sb_rect = {0};
    if (sb_visible) {
        sb_rect = wlx_scrollbar_rect(call.rect, call.content_height, call.state->scroll_offset, opt.scrollbar_width);
    }

    // Scrollbar drag. A panel holds no focus, so unlike a text field's
    // thumb it takes the press through an interaction query: the query
    // arbitrates the press, records the bar as a candidate (hover, cursor),
    // and holds active_id for the drag, so nothing else hovers meanwhile.
    if (sb_visible) {
        WLX_Interaction sb_inter = wlx_get_interaction_impl(
            ctx, sb_rect, WLX_INTERACT_HOVER | WLX_INTERACT_DRAG, file, line);
        call.state->scroll_offset = wlx_thumb_drag_step(ctx, call.rect, sb_rect, true,
            call.max_scroll, call.state->scroll_offset,
            sb_inter.active && !call.state->vbar.active, sb_inter.active,
            &call.state->vbar, NULL);
    } else {
        call.state->vbar = (WLX_Thumb_Drag){0};
    }

    // Clamp scroll offset.
    if (call.state->scroll_offset < 0) call.state->scroll_offset = 0;
    if (call.state->scroll_offset > call.max_scroll) call.state->scroll_offset = call.max_scroll;

    // Recompute scrollbar position after drag may have changed scroll_offset.
    if (sb_visible) {
        sb_rect = wlx_scrollbar_rect(call.rect, call.content_height, call.state->scroll_offset, opt.scrollbar_width);
    }

    // Draw panel background and border.
    wlx_draw_box(ctx, call.rect, WLX_WIDGET_CHROME(ctx, opt, opt.back_color, false, false));

    // Scissor, scrollbar bar draw, content layout.
    // The scope id (if any) remains pushed until wlx_scroll_panel_end so descendants
    // can see the panel's id scope.
    wlx_scroll_panel_begin_content_layout(ctx, call.state, &opt, call.rect, call.content_height, sb_visible, sb_rect,
        file, line);
}

// Scope-pop half of a scroll panel call: pops the scope id if one
// was pushed at begin.
static inline void wlx_scroll_panel_pop(WLX_Context *ctx, WLX_Scroll_Panel_State *state) {
    wlx_scope_pop(ctx, state->pushed_scope);
}

WLXDEF void wlx_scroll_panel_end(WLX_Context *ctx) {
    // Both stacks are checked before either is touched: an unmatched end
    // must not pop whatever layout happens to be innermost.
    if (!WLX_CONTRACT(ctx, ctx->arena.scroll_panels.count > 0 && ctx->arena.layouts.count > 0,
            WLX_ERR_UNBALANCED_END, "wlx_scroll_panel_end without a matching wlx_scroll_panel_begin"))
        return;
    // A container opened inside the panel and still open is closed first.
    // An open panel always has its wrapper on the layout stack.
    if (!wlx_contract_closes(ctx, WLX_OWNER_SCROLL_PANEL,
            "wlx_scroll_panel_end: a container opened inside the panel is still open; it is closed first"))
        wlx_close_until(ctx, WLX_OWNER_SCROLL_PANEL);
    wlx_scroll_panel_close(ctx);
}

static void wlx_scroll_panel_close(WLX_Context *ctx) {
    assert(ctx->arena.scroll_panels.count > 0 && ctx->arena.layouts.count > 0
        && wlx_layout_top(ctx)->owner == WLX_OWNER_SCROLL_PANEL);
    // The wrapper layout's accumulated_content_height now contains the
    // fully-aggregated content tree height, propagated up from all nested
    // layouts via wlx_layout_end.  This is the single authoritative source
    // for auto-scroll content measurement.
    float measured_h = wlx_layout_top(ctx)->accumulated_content_height;
    ctx->arena.layouts.count -= 1;

    // Pop scroll panel from the stack.
    WLX_Scroll_Panel_State *state_sp = wlx_pool_scroll_panels(ctx)[--ctx->arena.scroll_panels.count];

    // Update auto-height scroll panel with measured content height FIRST,
    // before wheel handling, so max_scroll uses the fresh measurement.
    // Without this ordering, fast wheel scrolling oscillates because wheel
    // deltas are clamped to the stale (previous-frame) content_height, then
    // the content_height changes, and next frame's clamp snaps the offset
    // to a different value - producing visible flicker.
    if (state_sp->auto_height && measured_h > 0) {
        // The scrollbar is drawn from this height at the next begin. The
        // frame that measures a new height can draw nothing new itself (a
        // blank spacer, rows culled below the viewport), so it asks for the
        // frame that draws the scrollbar for it.
        if (measured_h != state_sp->content_height) wlx_request_frame(ctx);
        state_sp->content_height = measured_h;
    }

    // Handle wheel scrolling with the up-to-date content_height.
    // Only consume the wheel event when this panel actually has scrollable
    // content (max_scroll > 0).  When content fits the viewport, let the
    // event bubble up to the parent scroll panel.
    if (state_sp->hovered) {
        float max_scroll = state_sp->content_height - state_sp->panel_rect.h;
        float scroll_speed = state_sp->wheel_scroll_speed;
        if (scroll_speed <= 0.0f) scroll_speed = WLX_WHEEL_SCROLL_SPEED;
        wlx_wheel_consume(ctx, &state_sp->scroll_offset, max_scroll, scroll_speed);
    }

    // Re-clamp scroll offset to (possibly updated) content height
    {
        float max_scroll = state_sp->content_height - state_sp->panel_rect.h;
        if (max_scroll < 0) max_scroll = 0;
        if (state_sp->scroll_offset > max_scroll) state_sp->scroll_offset = max_scroll;
        if (state_sp->scroll_offset < 0) state_sp->scroll_offset = 0;
    }


    wlx_end_scissor(ctx);
    wlx_rearm_enclosing_scissor(ctx);

    wlx_scroll_panel_pop(ctx, state_sp);
}

// ----------------------------------------------------------------------------
// W7 Popups
//
// The overlay chrome the popups share, then the dropdown, the tooltip, and
// the menu family (menu, menu button, submenu, menu item).
// ----------------------------------------------------------------------------

// Default popup row height: the font size plus this much vertical room.
static const float WLX_POPUP_ROW_HEIGHT_PAD = 12.0f;
// Point-anchored menu width when none is given.
static const float WLX_MENU_DEFAULT_WIDTH = 180.0f;
// Left/right text inset of a menu item row.
static const float WLX_MENU_ITEM_PADDING = 8.0f;

// Overlay chrome for a popup panel (list background and border); `clip`
// per the popup's own rule (lists clip, menus leave it off because their
// chrome lags the item list by one frame).
static inline WLX_Overlay_Opt wlx_overlay_chrome_opt(WLX_Color back, WLX_Color border,
        float border_width, float roundness, int rounded_segments, bool clip) {
    WLX_Overlay_Opt lopt = wlx_default_overlay_opt();
    lopt.back_color       = back;
    lopt.border_color     = border;
    lopt.border_width     = border_width;
    lopt.roundness        = roundness;
    lopt.rounded_segments = rounded_segments;
    lopt.clip             = clip;
    return lopt;
}

// The face of a button-anchored popup (dropdown, menu button): a text-only
// button built from the button defaults, carrying the popup's resolved face
// fields, so a button default reaches both faces.
#define WLX_POPUP_FACE_OPT(opt) \
    wlx_default_button_opt( \
        WLX_LAYOUT_SLOT_COPY(opt), WLX_WIDGET_SIZING_COPY(opt), \
        WLX_WIDGET_STATE_COPY(opt), WLX_TEXT_TYPOGRAPHY_COPY(opt), \
        WLX_TEXT_COLOR_COPY(opt), WLX_BORDER_COPY(opt), \
        WLX_CONTENT_PADDING_COPY(opt), \
        .hover_brightness = (opt).hover_brightness, \
        .hover_back_color = (opt).hover_back_color, \
        .wrap             = false)

// The list styling of a button-anchored popup (dropdown, menu button) as a
// WLX_Menu_Opt, so its rows and chrome go through the same helpers a menu
// uses. `opt` carries the popup's resolved face and list_* fields; the
// rows' front colour is the caller's, taken before the popup resolved its
// visual state (the rows resolve their own; see wlx_popup_row_opt).
#define WLX_POPUP_LIST_OPT(opt, width_, item_padding_, row_front_) \
    ((WLX_Menu_Opt){ \
        .width = (width_), .row_height = (opt).row_height, \
        .item_padding = (item_padding_), \
        WLX_TEXT_TYPOGRAPHY_COPY(opt), \
        .front_color = (row_front_), .back_color = (opt).list_back_color, \
        .border_color = (opt).list_border_color, .border_width = (opt).list_border_width, \
        .roundness = (opt).roundness, .rounded_segments = (opt).rounded_segments, \
        .hover_brightness = (opt).hover_brightness, \
        .hover_back_color = (opt).hover_back_color, \
    })

// A popup row: a flat button on the list background, styled from the list's
// WLX_Menu_Opt. Callers add their own text inset (the dropdown its face
// content padding, the menu item its item_padding); front_override ({0} =
// none) recolors one row. A row is an ordinary button and resolves its
// visual state once, so the style's front colour is the opener's own,
// before its visual state, and opacity is the opener's unresolved opacity
// (WLX_UNSET for a menu): the rows fade with the popup, once.
static inline WLX_Button_Opt wlx_popup_row_opt(const WLX_Menu_Opt *style,
        bool disabled, WLX_Color front_override, float opacity) {
    return wlx_default_button_opt(
        .height           = style->row_height,
        WLX_TEXT_TYPOGRAPHY_COPY(*style),
        .wrap             = false,
        .disabled         = disabled,
        .opacity          = opacity,
        .front_color      = wlx_color_is_zero(front_override) ? style->front_color : front_override,
        .back_color       = style->back_color,
        .border_width     = 0,
        .roundness        = 0,
        .hover_brightness = style->hover_brightness,
        .hover_back_color = style->hover_back_color,
    );
}

// True when this frame's press landed outside a popup: arbitration is live,
// a press happened, and no query inside the popup's subtree claimed it
// (claim_before is the press_claimed snapshot taken before that subtree).
// Bootstrap frames cannot arbitrate ownership, so they never report one.
static inline bool wlx_popup_outside_press(const WLX_Context *ctx, bool claim_before) {
    bool press_inside = ctx->interaction.press_claimed && !claim_before;
    return ctx->interaction.arbitrate && ctx->input.mouse_clicked && !press_inside;
}

// Id-stack salt separating the list subtree (overlay, scroll panel, rows)
// from the face and its persistent state at the same call site.
enum { WLX_DROPDOWN_LIST_SALT = 0x64726F70 };

static void wlx_resolve_opt_dropdown(const WLX_Context *ctx, WLX_Dropdown_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;

    WLX_RESOLVE_FACE(theme, opt);

    if (opt->row_height <= 0.0f) opt->row_height = (float)opt->font_size + WLX_POPUP_ROW_HEIGHT_PAD;
    if (opt->max_list_height <= 0.0f) opt->max_list_height = WLX_DROPDOWN_MAX_LIST_HEIGHT;
    if (wlx_color_is_zero(opt->list_back_color))   opt->list_back_color = theme->background;
    if (wlx_color_is_zero(opt->list_border_color)) opt->list_border_color = opt->border_color;
    if (wlx_is_negative_unset(opt->list_border_width)) opt->list_border_width = opt->border_width;

    WLX_RESOLVE_VISUAL_STATE(ctx, opt, opt->disabled,
        &opt->front_color, &opt->back_color, WLX_BORDER_VISUAL_COLORS(opt));
}

// The open dropdown's rows, stacked in their own layout over the list's
// one content slot (count slots over count * row_height). A clicked row
// becomes the selection; returns true when one was.
static bool wlx_dropdown_rows(WLX_Context *ctx, const char **options, size_t count,
    WLX_Button_Opt ropt, int *selected, const char *file, int line)
{
    bool clicked = false;
    wlx_layout_begin_impl(ctx, count, WLX_VERT, wlx_default_layout_opt(), file, line);
    for (size_t i = 0; i < count; i++) {
        wlx_push_id(ctx, i + 1);
        bool row_clicked = wlx_button_impl(ctx, options[i], ropt, file, line);
        wlx_pop_id(ctx);
        if (row_clicked) {
            *selected = (int)i;
            clicked = true;
        }
    }
    wlx_layout_end(ctx);
    return clicked;
}

// The widest option (or the label) decides the dropdown's intrinsic face
// width, so the face does not resize when the selection changes.
static float wlx_dropdown_intrinsic_w(WLX_Context *ctx, const WLX_Dropdown_Opt *opt,
    const char *label, const char **options, size_t count)
{
    WLX_Text_Style mts = { .font = opt->font, .font_size = opt->font_size,
                           .spacing = opt->spacing };
    float w = wlx_intrinsic_text_width(ctx, label, mts);
    for (size_t i = 0; i < count; i++) {
        float ow = wlx_intrinsic_text_width(ctx, options[i], mts);
        if (ow > w) w = ow;
    }
    return w + WLX_INTRINSIC_PAD_LR(ctx, *opt);
}

WLXDEF bool wlx_dropdown_impl(WLX_Context *ctx, const char *label,
    int *selected, const char **options, size_t count,
    WLX_Dropdown_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_dropdown", "wlx_dropdown_opt_defaults", file, line);
    int stand_in = 0;   // see wlx_inputbox: a missing pointer runs disabled on a stand-in
    if (!WLX_CONTRACT_AT(ctx, selected != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_dropdown: selected must not be NULL; drawn disabled", file, line)) {
        selected = &stand_in;
        opt.disabled = true;
    }
    if (!WLX_CONTRACT_AT(ctx, count == 0 || options != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_dropdown: options is NULL with a nonzero count; showing no options", file, line))
        count = 0;
    // The rows resolve their own visual state from the caller's colour and
    // opacity (wlx_popup_row_opt).
    WLX_Color row_front = opt.front_color;
    float row_opacity = opt.opacity;
    wlx_resolve_opt_dropdown(ctx, &opt);

    bool scope_pushed = wlx_scope_push(ctx, opt.id);
    WLX_State persistent = wlx_get_state_impl(ctx, sizeof(WLX_Dropdown_State), file, line);
    WLX_Dropdown_State *state = (WLX_Dropdown_State *)persistent.data;
    if (opt.disabled) state->open = false;

    // Presses claimed between here and the end of the call belong to this
    // dropdown when deciding whether a press landed outside it.
    bool claim_before = ctx->interaction.press_claimed;

    const char *face_text = (*selected >= 0 && (size_t)*selected < count)
        ? options[*selected] : label;

    WLX_Widget_Layout wly = WLX_WIDGET_LAYOUT(opt);
    if (wlx_widget_wants_intrinsic_width(ctx, &wly)) {
        wly.intrinsic_w = wlx_dropdown_intrinsic_w(ctx, &opt, label, options, count);
    }

    // The face is a button drawn from the resolved dropdown options
    // (text-only: the image fields keep their inert defaults).
    WLX_Button_Opt face = WLX_POPUP_FACE_OPT(opt);
    size_t face_len = (face_text != NULL) ? strlen(face_text) : 0;
    WLX_Rect wr;
    WLX_Interaction inter = wlx_button_face(ctx, face_text, face_len, &face, wly,
                                            NULL, &wr, file, line);

    if (inter.clicked) state->open = !state->open;
    if (state->open && wlx_is_key_pressed(ctx, WLX_KEY_ESCAPE)) state->open = false;
    // A dropdown with no options has no list to show and nothing to close it
    // from: it stays closed, so a face click does not leave it open for
    // options that arrive later.
    if (count == 0) state->open = false;

    bool changed = false;
    if (state->open && count > 0) {
        float list_h = opt.row_height * (float)count;
        if (list_h > opt.max_list_height) list_h = opt.max_list_height;
        WLX_Rect list_rect = { wr.x, wr.y + wr.h, wr.w, list_h };

        WLX_Menu_Opt list = WLX_POPUP_LIST_OPT(opt, wr.w, 0.0f, row_front);
        WLX_Overlay_Opt lopt = wlx_overlay_chrome_opt(list.back_color, list.border_color,
            list.border_width, list.roundness, list.rounded_segments, true);

        // Rows inherit the face's content padding (all five fields).
        WLX_Button_Opt ropt = wlx_popup_row_opt(&list, false, (WLX_Color){0}, row_opacity);
        ropt.content_padding        = opt.content_padding;
        ropt.content_padding_top    = opt.content_padding_top;
        ropt.content_padding_right  = opt.content_padding_right;
        ropt.content_padding_bottom = opt.content_padding_bottom;
        ropt.content_padding_left   = opt.content_padding_left;

        WLX_Scroll_Panel_Opt popt = wlx_default_scroll_panel_opt();
        popt.transparent_background = true;
        popt.border_width      = 0;
        popt.wheel_scroll_speed = opt.row_height;   // one notch, one row

        wlx_push_id(ctx, WLX_DROPDOWN_LIST_SALT);
        wlx_overlay_begin_impl(ctx, 1, list_rect, lopt, file, line);
        wlx_scroll_panel_begin_impl(ctx, opt.row_height * (float)count, popt, file, line);
        if (wlx_dropdown_rows(ctx, options, count, ropt, selected, file, line)) {
            changed = true;
            state->open = false;
        }
        wlx_scroll_panel_end(ctx);
        wlx_overlay_end(ctx);
        wlx_pop_id(ctx);

        // A press this frame that no query inside this dropdown claimed
        // happened outside it: close.
        if (wlx_popup_outside_press(ctx, claim_before)) state->open = false;
    }

    wlx_scope_pop(ctx, scope_pushed);
    // The dropdown is one widget: its rows are internal, so the last-rect
    // query reports the face, not the final row of an open list.
    ctx->last_widget_rect = wr;
    return changed;
}

static const float WLX_TOOLTIP_DEFAULT_DELAY   = 0.5f;  // seconds hovered before the tip shows
static const float WLX_TOOLTIP_FLIP_GAP_X      = 4.0f;  // pointer-to-tip gap when flipped to the left
static const float WLX_TOOLTIP_FLIP_GAP_Y      = 6.0f;  // ... and when flipped above

static void wlx_resolve_opt_tooltip(const WLX_Context *ctx, WLX_Tooltip_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;
    float min_height = 0.0f;

    if (wlx_color_is_zero(opt->front_color)) opt->front_color = theme->foreground;
    if (wlx_color_is_zero(opt->back_color))  opt->back_color  = theme->background;

    wlx_resolve_typography(theme, &opt->font, &opt->font_size, &min_height);
    wlx_resolve_border(theme, &opt->border_color, &opt->border_width, &opt->roundness, &opt->rounded_segments);

    if (wlx_is_negative_unset(opt->delay)) opt->delay = WLX_TOOLTIP_DEFAULT_DELAY;
}

WLXDEF bool wlx_tooltip_for_impl(WLX_Context *ctx, WLX_Rect anchor,
    const char *text, WLX_Tooltip_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_tooltip_for", "wlx_tooltip_opt_defaults", file, line);
    wlx_resolve_opt_tooltip(ctx, &opt);

    bool scope_pushed = wlx_scope_push(ctx, opt.id);
    WLX_State persistent = wlx_get_state_impl(ctx, sizeof(WLX_Tooltip_State), file, line);
    WLX_Tooltip_State *state = (WLX_Tooltip_State *)persistent.data;

    // A frame that skipped this call (the anchor was not built) ends the
    // hover as a pointer that leaves does: when the anchor comes back, its
    // first frame is an arrival, whatever that frame's time.
    if ((uint32_t)(ctx->frame_index - state->last_frame) > 1u) {
        state->hover_time = 0.0f;
        state->hovering = false;
    }
    state->last_frame = ctx->frame_index;

    // The timer runs while the pointer rests on the anchor with the button
    // up, and only when the pointer actually belongs to the anchor's layer
    // (an overlay covering the anchor suppresses its tooltip). The anchor
    // test is the widget query's own container-clipped containment, so an
    // anchor scrolled or clipped out of view cannot light a tip from under the
    // chrome that covers it.
    bool over = wlx_interaction_mouse_over(ctx, anchor)
        && !ctx->input.mouse_down
        && wlx_pointer_on_current_layer(ctx);
    if (!over) {
        state->hover_time = 0.0f;
        state->hovering = false;
        wlx_scope_pop(ctx, scope_pushed);
        return false;
    }

    // The frame the pointer arrives on starts the timer and adds nothing to
    // it: that frame can end a rest, and its time is then the whole rest,
    // none of it spent over the anchor.
    if (state->hovering) state->hover_time += wlx_frame_time(ctx);
    state->hovering = true;
    if (state->hover_time < opt.delay) {
        // The tip appears when the delay runs out over a resting pointer:
        // ask for the frame that shows it.
        wlx_request_frame_after(ctx, opt.delay - state->hover_time);
        wlx_scope_pop(ctx, scope_pushed);
        return false;
    }

    // The text fades with the theme and the opacity stack, as every widget's
    // text does; the tip's chrome, like all container chrome, does not.
    WLX_Text_Style ts = {
        .font      = opt.font,
        .font_size = opt.font_size,
        .color     = wlx_color_apply_opacity(opt.front_color,
                         wlx_resolve_opacity_for(ctx, WLX_UNSET)),
        .spacing   = opt.spacing,
    };
    size_t text_len = (text != NULL) ? strlen(text) : 0;
    float text_w = 0.0f, text_h = 0.0f;
    wlx_measure_text_slice(ctx, text, text_len, ts, &text_w, &text_h);
    float line_h = wlx_text_line_height(ctx, ts, NULL);

    WLX_Resolved_Padding rp = WLX_RESOLVE_CONTENT_PADDING_EX(ctx, opt, WLX_TOOLTIP_CONTENT_PADDING);
    WLX_Rect tip = {
        (float)ctx->input.mouse_x + opt.offset_x,
        (float)ctx->input.mouse_y + opt.offset_y,
        text_w + rp.left + rp.right,
        line_h + rp.top + rp.bottom,
    };
    // Keep the tip on screen: flip to the other side of the pointer when it
    // would run past the right or bottom edge.
    if (tip.x + tip.w > ctx->rect.x + ctx->rect.w)
        tip.x = (float)ctx->input.mouse_x - tip.w - WLX_TOOLTIP_FLIP_GAP_X;
    if (tip.y + tip.h > ctx->rect.y + ctx->rect.h)
        tip.y = (float)ctx->input.mouse_y - tip.h - WLX_TOOLTIP_FLIP_GAP_Y;
    if (tip.x < ctx->rect.x) tip.x = ctx->rect.x;
    if (tip.y < ctx->rect.y) tip.y = ctx->rect.y;

    WLX_Overlay_Opt lopt = wlx_overlay_chrome_opt(opt.back_color, opt.border_color,
        opt.border_width, opt.roundness, opt.rounded_segments, true);

    // Draw-only by construction: nothing between begin and end queries
    // interaction, so the tip never appends candidates and can never own
    // hover or a press.
    wlx_overlay_begin_impl(ctx, 1, tip, lopt, file, line);
    WLX_Rect trect = { tip.x + rp.left, tip.y + rp.top,
                       tip.w - rp.left - rp.right, tip.h - rp.top - rp.bottom };
    wlx_draw_widget_content(ctx, trect, text, text_len, ts, (WLX_Widget_Content){
        .font_size = opt.font_size,
        .align     = WLX_LEFT,
        .wrap      = false,
        .vmetric   = WLX_VMETRIC_LINE_HEIGHT,
    });
    wlx_overlay_end(ctx);

    wlx_scope_pop(ctx, scope_pushed);
    return true;
}

// One open wlx_menu_begin/end pair. Item calls read row geometry and styling
// from the innermost entry; the submenu inherits from its parent entry.
struct WLX_Menu_Call {
    bool           *open;
    WLX_Menu_State *state;
    WLX_Rect        rect;          // panel rect: x, y from the caller; w, h from style + item count
    WLX_Menu_Opt    style;         // resolved list styling (rows, chrome, submenu inheritance)
    int             row_cursor;    // items emitted so far this frame
    bool            claim_before;  // press-claim snapshot taken before the menu subtree
    bool            item_clicked;  // a leaf in this chain was activated this frame
    bool            first_frame;   // body built this frame after being closed
    bool            scope_pushed;
    bool            restore_last_rect;  // wlx_menu_end re-publishes anchor_rect as the last widget rect
    WLX_Rect        anchor_rect;        // the opener's face (menu button); a menu is one widget
    float           row_opacity;        // the opener's unresolved opacity its rows carry (WLX_UNSET for a menu)
};

// Shared closed-menu exit for the three begins: record the closed state,
// release the scope, report "no body this frame".
static inline bool wlx_menu_closed(WLX_Context *ctx, WLX_Menu_State *state, bool scope_pushed) {
    state->was_open = false;
    wlx_scope_pop(ctx, scope_pushed);
    return false;
}

static void wlx_resolve_opt_menu(const WLX_Context *ctx, WLX_Menu_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;
    float min_height = 0.0f;

    if (wlx_color_is_zero(opt->front_color)) opt->front_color = theme->foreground;
    if (wlx_color_is_zero(opt->back_color))  opt->back_color  = theme->background;

    wlx_resolve_typography(theme, &opt->font, &opt->font_size, &min_height);
    wlx_resolve_border(theme, &opt->border_color, &opt->border_width, &opt->roundness, &opt->rounded_segments);

    if (wlx_is_float_unset(opt->hover_brightness))
        opt->hover_brightness = theme->hover_brightness;

    if (wlx_is_negative_unset(opt->width))        opt->width = WLX_MENU_DEFAULT_WIDTH;
    if (opt->row_height <= 0.0f)   opt->row_height = (float)opt->font_size + WLX_POPUP_ROW_HEIGHT_PAD;
    if (wlx_is_negative_unset(opt->item_padding)) opt->item_padding = WLX_MENU_ITEM_PADDING;
}

// Shared open-body tail for wlx_menu_begin, wlx_menu_button_begin and
// wlx_submenu_begin: panel overlay + auto item layout + menu-stack entry.
// (x, y) anchor the panel; its size comes from `style` (resolved list
// styling) and last frame's item count, so the chrome adapts one frame
// after the item list changes. claim_before is the caller's press-claim
// snapshot (taken before the opener face for the button variant, so a
// press on the face counts as inside the menu). Returns false - with the
// scope released and the state marked closed - only when the stack cannot
// be allocated; the caller then reports a closed menu for this frame.
static bool wlx_menu_frame_push(WLX_Context *ctx, bool *open,
    WLX_Menu_State *state, float x, float y, const WLX_Menu_Opt *style,
    float row_opacity, bool claim_before, bool scope_pushed, const char *file, int line)
{
    // A menu past the nesting cap would write past the stack: it is
    // reported and stays closed, as when the stack cannot be allocated.
    if (!WLX_CONTRACT_AT(ctx, ctx->menu_stack_count < WLX_MENU_STACK_MAX, WLX_ERR_LIMIT,
            "wlx_menu_begin: menu nesting exceeds WLX_MENU_STACK_MAX; the menu stays closed",
            file, line))
        return wlx_menu_closed(ctx, state, scope_pushed);
    if (ctx->menu_stack == NULL) {
        ctx->menu_stack = (WLX_Menu_Call *)wlx_calloc(WLX_MENU_STACK_MAX, sizeof(WLX_Menu_Call));
        if (ctx->menu_stack == NULL) return wlx_menu_closed(ctx, state, scope_pushed);
    }

    int rows = state->item_count > 0 ? state->item_count : 1;
    WLX_Rect rect = { x, y, style->width, style->row_height * (float)rows };

    WLX_Overlay_Opt lopt = wlx_overlay_chrome_opt(style->back_color, style->border_color,
        style->border_width, style->roundness, style->rounded_segments, false);
    wlx_overlay_begin_impl(ctx, 1, rect, lopt, file, line);
    wlx_layout_begin_auto_impl(ctx, WLX_VERT, style->row_height, wlx_default_layout_opt(), file, line);

    WLX_Menu_Call *mf = &ctx->menu_stack[ctx->menu_stack_count++];
    mf->open              = open;
    mf->state             = state;
    mf->rect              = rect;
    mf->style             = *style;
    mf->row_cursor        = 0;
    mf->claim_before      = claim_before;
    mf->item_clicked      = false;
    mf->first_frame       = !state->was_open;
    mf->scope_pushed      = scope_pushed;
    mf->restore_last_rect = false;
    mf->anchor_rect       = (WLX_Rect){0};
    mf->row_opacity       = row_opacity;
    state->was_open = true;
    return true;
}

WLXDEF bool wlx_menu_begin_impl(WLX_Context *ctx, bool *open, float x, float y,
    WLX_Menu_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_menu_begin", "wlx_menu_opt_defaults", file, line);
    if (!WLX_CONTRACT_AT(ctx, open != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_menu_begin: open must not be NULL; the menu is closed", file, line))
        return false;
    wlx_resolve_opt_menu(ctx, &opt);

    bool scope_pushed = wlx_scope_push(ctx, opt.id);
    WLX_State persistent = wlx_get_state_impl(ctx, sizeof(WLX_Menu_State), file, line);
    WLX_Menu_State *state = (WLX_Menu_State *)persistent.data;

    if (!*open) return wlx_menu_closed(ctx, state, scope_pushed);

    // The chrome takes last frame's item count; items themselves lay out in
    // an auto-growing layout, so a changed item list overflows or underfills
    // the panel for one frame only. clip stays off for the same reason.
    return wlx_menu_frame_push(ctx, open, state, x, y, &opt,
        WLX_UNSET, ctx->interaction.press_claimed, scope_pushed, file, line);
}

static void wlx_resolve_opt_menu_button(const WLX_Context *ctx, WLX_Menu_Button_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;

    WLX_RESOLVE_FACE(theme, opt);

    if (opt->row_height <= 0.0f)  opt->row_height = (float)opt->font_size + WLX_POPUP_ROW_HEIGHT_PAD;
    if (wlx_is_negative_unset(opt->item_padding)) opt->item_padding = WLX_MENU_ITEM_PADDING;
    if (wlx_color_is_zero(opt->list_back_color))   opt->list_back_color = theme->background;
    if (wlx_color_is_zero(opt->list_border_color)) opt->list_border_color = opt->border_color;
    if (wlx_is_negative_unset(opt->list_border_width)) opt->list_border_width = opt->border_width;

    WLX_RESOLVE_VISUAL_STATE(ctx, opt, opt->disabled,
        &opt->front_color, &opt->back_color, WLX_BORDER_VISUAL_COLORS(opt));
}

WLXDEF bool wlx_menu_button_begin_impl(WLX_Context *ctx, const char *label,
    bool *open, WLX_Menu_Button_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_menu_button_begin", "wlx_menu_button_opt_defaults", file, line);
    bool stand_in = false;   // closed; see wlx_inputbox: a missing pointer runs disabled on a stand-in
    if (!WLX_CONTRACT_AT(ctx, open != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_menu_button_begin: open must not be NULL; the face is drawn disabled", file, line)) {
        open = &stand_in;
        opt.disabled = true;
    }
    // The items resolve their own visual state from the caller's colour and
    // opacity (wlx_popup_row_opt).
    WLX_Color row_front = opt.front_color;
    float row_opacity = opt.opacity;
    wlx_resolve_opt_menu_button(ctx, &opt);

    bool scope_pushed = wlx_scope_push(ctx, opt.id);
    WLX_State persistent = wlx_get_state_impl(ctx, sizeof(WLX_Menu_State), file, line);
    WLX_Menu_State *state = (WLX_Menu_State *)persistent.data;
    if (opt.disabled) *open = false;

    // The face belongs to the menu: snapshotting the press claim before
    // its query makes a press on the face an inside press, so the release
    // toggle closes cleanly instead of fighting an outside-close.
    bool claim_before = ctx->interaction.press_claimed;

    size_t label_len = (label != NULL) ? strlen(label) : 0;
    WLX_Widget_Layout wly = WLX_WIDGET_LAYOUT(opt);
    if (wlx_widget_wants_intrinsic_width(ctx, &wly)) {
        WLX_Text_Style mts = { .font = opt.font, .font_size = opt.font_size,
                               .spacing = opt.spacing };
        wly.intrinsic_w = wlx_intrinsic_text_width_slice(ctx, label, label_len, mts)
            + WLX_INTRINSIC_PAD_LR(ctx, opt);
    }

    // The face is a button drawn from the resolved menu-button options
    // (text-only: the image fields keep their inert defaults).
    WLX_Button_Opt face = WLX_POPUP_FACE_OPT(opt);
    WLX_Rect wr;
    WLX_Interaction inter = wlx_button_face(ctx, label, label_len, &face, wly,
                                            NULL, &wr, file, line);

    if (inter.clicked) *open = !*open;

    if (!*open) return wlx_menu_closed(ctx, state, scope_pushed);

    // List styling flows through the shared frame push as a resolved
    // point-anchored opt; the anchor is the face's bottom edge.
    WLX_Menu_Opt mo = WLX_POPUP_LIST_OPT(opt,
        wlx_is_negative_unset(opt.list_width) ? wr.w : opt.list_width, opt.item_padding, row_front);

    if (!wlx_menu_frame_push(ctx, open, state, wr.x, wr.y + wr.h, &mo,
            row_opacity, claim_before, scope_pushed, file, line)) {
        return false;
    }
    // A menu button is one widget: after wlx_menu_end the last-rect query
    // reports the face, not the final item row (the dropdown rule).
    WLX_Menu_Call *mf = &ctx->menu_stack[ctx->menu_stack_count - 1];
    mf->restore_last_rect = true;
    mf->anchor_rect = wr;
    return true;
}

// Every unset field falls back to the parent frame's resolved value, so a
// submenu matches its parent's styling without repeating options.
static void wlx_resolve_opt_submenu(const WLX_Menu_Call *parent, WLX_Menu_Opt *opt) {
    const WLX_Menu_Opt *ps = &parent->style;
    if (wlx_is_negative_unset(opt->width))        opt->width = ps->width;
    if (opt->row_height <= 0.0f)  opt->row_height = ps->row_height;
    if (wlx_is_negative_unset(opt->item_padding)) opt->item_padding = ps->item_padding;

    // align and spacing have no "unset" sentinel (WLX_LEFT / 0 are real
    // values), so they inherit whenever left at their defaults.
    if (opt->font == WLX_FONT_DEFAULT) opt->font = ps->font;
    if (opt->font_size <= 0)           opt->font_size = ps->font_size;
    if (opt->spacing == 0)             opt->spacing = ps->spacing;
    if (opt->content_align == WLX_LEFT) opt->content_align = ps->content_align;

    if (wlx_color_is_zero(opt->front_color))  opt->front_color = ps->front_color;
    if (wlx_color_is_zero(opt->back_color))   opt->back_color = ps->back_color;
    if (wlx_color_is_zero(opt->border_color)) opt->border_color = ps->border_color;
    if (wlx_is_negative_unset(opt->border_width)) opt->border_width = ps->border_width;
    if (wlx_is_negative_unset(opt->roundness))    opt->roundness = ps->roundness;
    if (opt->rounded_segments < 0)     opt->rounded_segments = ps->rounded_segments;

    if (wlx_is_float_unset(opt->hover_brightness))
        opt->hover_brightness = ps->hover_brightness;
    if (wlx_color_is_zero(opt->hover_back_color))
        opt->hover_back_color = ps->hover_back_color;
}

WLXDEF bool wlx_submenu_begin_impl(WLX_Context *ctx, bool *open,
    WLX_Menu_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_submenu_begin", "wlx_menu_opt_defaults", file, line);
    if (!WLX_CONTRACT_AT(ctx, open != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_submenu_begin: open must not be NULL; the submenu is closed", file, line))
        return false;
    // Outside a menu body there is no parent frame to read: reported, and
    // the submenu is closed.
    if (!WLX_CONTRACT_AT(ctx, ctx->menu_stack_count > 0, WLX_ERR_NO_LAYOUT,
            "wlx_submenu_begin outside a menu body; the submenu is closed", file, line))
        return false;
    WLX_Menu_Call *parent = &ctx->menu_stack[ctx->menu_stack_count - 1];
    wlx_resolve_opt_submenu(parent, &opt);

    // A submenu never survives its parent's close: an ancestor leaf
    // activated earlier this frame (the parent already carries item_clicked)
    // or a parent that is re-opening (first_frame) both clear a stale
    // caller-owned flag, whichever side of the submenu the leaf is declared.
    if (parent->item_clicked || parent->first_frame) *open = false;

    bool scope_pushed = wlx_scope_push(ctx, opt.id);
    WLX_State persistent = wlx_get_state_impl(ctx, sizeof(WLX_Menu_State), file, line);
    WLX_Menu_State *state = (WLX_Menu_State *)persistent.data;

    if (!*open) return wlx_menu_closed(ctx, state, scope_pushed);

    // Anchor beside the last emitted item - the trigger - flush to the
    // parent panel's right edge at that row.
    int trigger_row = parent->row_cursor > 0 ? parent->row_cursor - 1 : 0;
    float x = parent->rect.x + parent->rect.w;
    float y = parent->rect.y + (float)trigger_row * parent->style.row_height;

    // The submenu shares the parent's press scope: a press anywhere in the
    // parent subtree (its trigger item included) is an inside press, so
    // the trigger's release toggle closes cleanly instead of fighting an
    // outside-close on the press.
    return wlx_menu_frame_push(ctx, open, state, x, y, &opt,
        parent->row_opacity, parent->claim_before, scope_pushed, file, line);
}

WLXDEF bool wlx_menu_item_impl(WLX_Context *ctx, const char *text,
    WLX_Menu_Item_Opt opt, const char *file, int line)
{
    // No from_defaults check: every default of WLX_Menu_Item_Opt is zero,
    // so a zero-initialised struct is the defaults.
    // Outside a menu body there is no frame to count the row in: reported,
    // and the item is neither drawn nor clicked.
    if (!WLX_CONTRACT_AT(ctx, ctx->menu_stack_count > 0, WLX_ERR_NO_LAYOUT,
            "wlx_menu_item outside wlx_menu_begin/wlx_menu_end; nothing is drawn", file, line))
        return false;
    WLX_Menu_Call *mf = &ctx->menu_stack[ctx->menu_stack_count - 1];
    mf->row_cursor++;

    WLX_Button_Opt ropt = wlx_popup_row_opt(&mf->style, opt.disabled, opt.front_color,
        mf->row_opacity);
    ropt.content_padding_left  = mf->style.item_padding;
    ropt.content_padding_right = mf->style.item_padding;
    ropt.take_focus            = opt.take_focus;

    bool clicked = wlx_button_impl(ctx, text, ropt, file, line);
    if (clicked && !opt.keep_open) {
        // A leaf activation dismisses the whole open menu chain: every
        // frame on the stack is an ancestor of this item's menu, and each
        // wlx_menu_end on the way out clears its own open flag.
        for (int i = 0; i < ctx->menu_stack_count; i++) {
            ctx->menu_stack[i].item_clicked = true;
        }
    }
    return clicked;
}

WLXDEF void wlx_menu_end(WLX_Context *ctx)
{
    // An unmatched end has no frame to close: reported, and nothing is
    // touched.
    if (!WLX_CONTRACT(ctx, ctx->menu_stack_count > 0, WLX_ERR_UNBALANCED_END,
            "wlx_menu_end without a matching menu begin; ignored"))
        return;
    WLX_Menu_Call *mf = &ctx->menu_stack[--ctx->menu_stack_count];
    mf->state->item_count = mf->row_cursor;

    wlx_layout_end(ctx);
    wlx_overlay_end(ctx);

    if (mf->item_clicked) *mf->open = false;
    if (wlx_is_key_pressed(ctx, WLX_KEY_ESCAPE)) *mf->open = false;
    if (mf->restore_last_rect) ctx->last_widget_rect = mf->anchor_rect;

    // A press this frame that no query inside this menu claimed happened
    // outside it. The frame the caller opened the menu on is exempt: a
    // press-triggered open would otherwise close itself immediately.
    if (!mf->first_frame && wlx_popup_outside_press(ctx, mf->claim_before)) {
        *mf->open = false;
    }

    wlx_scope_pop(ctx, mf->scope_pushed);
}

// ----------------------------------------------------------------------------
// W8 Compound widgets
//
// Widgets built from layouts and scroll panels: the list clipper, the split
// panel and the titled panel.
// ----------------------------------------------------------------------------

WLXDEF float wlx_list_clipper_height(size_t item_count, float row_height, const float *item_offsets) {
    if (item_count == 0 || item_count > (size_t)PTRDIFF_MAX) return 0.0f;
    if (item_offsets != NULL) return item_offsets[item_count];
    if (row_height < 1.0f) row_height = 1.0f;
    return (float)item_count * row_height;
}

// Reserve an off-screen band of `px` height as a single empty auto slot. The
// child layout paints nothing, so it adds no draw commands; it only advances
// the content layout so the visible rows land at the right scroll position.
static inline void wlx_list_clipper_spacer(WLX_Context *ctx, float px) {
    if (px <= 0.0f) return;
    wlx_layout_auto_slot_px(ctx, px);
    wlx_layout_begin(ctx, 1, WLX_VERT);
    wlx_layout_end(ctx);
}

WLXDEF WLX_List_Clipper wlx_list_clipper_begin_impl(WLX_Context *ctx, size_t item_count,
        float row_height, WLX_List_Clipper_Opt opt, const char *file, int line) {
    // No from_defaults check: every default of WLX_List_Clipper_Opt is
    // zero, so a zero-initialised struct is the defaults.
    if (!WLX_CONTRACT_AT(ctx, item_count <= (size_t)PTRDIFF_MAX, WLX_ERR_BAD_ARGUMENT,
            "wlx_list_clipper_begin: item_count exceeds PTRDIFF_MAX (a negative int?); no rows are built",
            file, line)) {
        item_count = 0;
    }
    if (row_height < 1.0f) row_height = 1.0f;

    // Outside a scroll panel there is no viewport to clip against: reported,
    // and the parent rect stands in at offset 0, so the rows that fit it are
    // built (not every row, which could be a cost cliff, and not none).
    WLX_Rect vp;
    float off;
    if (WLX_CONTRACT_AT(ctx, wlx_layer_scroll_panel(ctx) != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_list_clipper_begin outside a scroll panel; the rows that fit the parent are built",
            file, line)) {
        vp = wlx_scroll_panel_viewport(ctx);
        off = wlx_scroll_panel_offset(ctx);
    } else {
        vp = wlx_parent_rect(ctx);
        off = 0.0f;
    }
    float top = off - opt.overscan;
    float bottom = off + vp.h + opt.overscan;
    if (top < 0.0f) top = 0.0f;

    size_t first = 0, last = item_count;
    float before = 0.0f, after = 0.0f;
    float total = wlx_list_clipper_height(item_count, row_height, opt.item_offsets);

    if (item_count > 0) {
        if (opt.item_offsets != NULL) {
            const float *o = opt.item_offsets;
            first = 0;
            while (first < item_count && o[first + 1] <= top) first++;
            last = first;
            while (last < item_count && o[last] < bottom) last++;
            before = o[first];
            after  = total - o[last];
        } else {
            // Clamped before the conversion, compared in double so a
            // count past 2^24 stays exact: first into [0, item_count]
            // (top is never negative), last into [first, item_count].
            float first_f = floorf(top / row_height);
            float last_f  = ceilf(bottom / row_height);
            first = first_f < (double)item_count ? (size_t)first_f : item_count;
            last  = !(last_f > (double)first) ? first
                  : last_f < (double)item_count ? (size_t)last_f : item_count;
            before = (float)first * row_height;
            after  = total - (float)last * row_height;
        }
    }
    if (before < 0.0f) before = 0.0f;
    if (after < 0.0f) after = 0.0f;

    // Content layout the visible rows fill; default slot height is row_height so
    // fixed-pitch callers need no per-row sizing call. It records the
    // caller's site, so its reports name the clipper's line.
    wlx_layout_begin_auto_impl(ctx, WLX_VERT, row_height, wlx_default_layout_opt(.id = opt.id),
        file, line);
    wlx_list_clipper_spacer(ctx, before);

    WLX_List_Clipper clip = {
        .first = first, .last = last,
        .count = item_count, .row_height = row_height,
        .offsets = opt.item_offsets, .before = before, .after = after,
    };
    return clip;
}

WLXDEF void wlx_list_clipper_end(WLX_Context *ctx, WLX_List_Clipper *clip) {
    assert(ctx != NULL && clip != NULL);
    wlx_list_clipper_spacer(ctx, clip->after);
    wlx_layout_end(ctx);  // close the content auto layout
}

WLXDEF float wlx_list_clipper_item_height(const WLX_List_Clipper *clip, size_t i) {
    assert(clip != NULL);
    if (clip->offsets != NULL && i < clip->count) {
        return clip->offsets[i + 1] - clip->offsets[i];
    }
    return clip->row_height;
}

// The split pairing contract, in every build: begin, next, end, with the
// next naming the second pane. A stray or missing call is reported here;
// the structural damage it does is reported by the scroll-panel and
// layout ends it unbalances.
static void wlx_split_track_begin(WLX_Context *ctx) {
    if (ctx->split_depth < WLX_SPLIT_TRACK_DEPTH_MAX) {
        ctx->split_next_called[ctx->split_depth] = false;
    }
    ctx->split_depth++;
}

static void wlx_split_track_next(WLX_Context *ctx, const char *file, int line) {
    int d = ctx->split_depth;
    if (!WLX_CONTRACT_AT(ctx, d > 0, WLX_ERR_UNBALANCED_END,
            "wlx_split_next without a matching wlx_split_begin", file, line))
        return;
    if (d <= WLX_SPLIT_TRACK_DEPTH_MAX) ctx->split_next_called[d - 1] = true;
}

static void wlx_split_track_end(WLX_Context *ctx) {
    int d = ctx->split_depth;
    if (!WLX_CONTRACT(ctx, d > 0, WLX_ERR_UNBALANCED_END,
            "wlx_split_end without a matching wlx_split_begin"))
        return;
    if (d <= WLX_SPLIT_TRACK_DEPTH_MAX) {
        (void)WLX_CONTRACT(ctx, ctx->split_next_called[d - 1], WLX_ERR_UNBALANCED_END,
            "wlx_split_end without wlx_split_next: the second pane was never opened");
    }
    ctx->split_depth = d - 1;
}

WLXDEF void wlx_split_begin_impl(WLX_Context *ctx, WLX_Split_Opt opt,
                                  const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_split_begin", "wlx_split_opt_defaults", file, line);
    WLX_Resolved_Padding rp = WLX_RESOLVE_CONTENT_PADDING_EX(ctx, opt, WLX_SPLIT_CONTENT_PADDING);

    wlx_split_track_begin(ctx);
    WLX_DBG(split_begin, ctx);

    // [1] Outer VERT wrapper (viewport-fill)
    WLX_DBG(split_suppress_warn, ctx, true);
    WLX_Slot_Size fill_sizes[] = { opt.fill_size };
    wlx_layout_begin_impl(ctx, 1, WLX_VERT,
        wlx_default_layout_opt(.sizes = fill_sizes, .id = opt.id), file, line);

    // [2] HORZ split with two pane slots
    WLX_Slot_Size split_sizes[] = { opt.first_size, opt.second_size };
    wlx_layout_begin_impl(ctx, 2, WLX_HORZ,
        wlx_default_layout_opt(.sizes = split_sizes,
            .padding_top = rp.top, .padding_right = rp.right,
            .padding_bottom = rp.bottom, .padding_left = rp.left,
            .gap = opt.gap),
        file, line);
    WLX_DBG(split_suppress_warn, ctx, false);

    // [3] First pane scroll panel (auto-height)
    wlx_scroll_panel_begin_impl(ctx, WLX_SCROLL_AUTO_HEIGHT,
        wlx_default_scroll_panel_opt(.back_color = opt.first_back_color),
        file, line);
}

WLXDEF void wlx_split_next_impl(WLX_Context *ctx, WLX_Split_Next_Opt opt,
                                 const char *file, int line) {
    // No from_defaults check: every default of WLX_Split_Next_Opt is zero,
    // so a zero-initialised struct is the defaults.
    wlx_split_track_next(ctx, file, line);

    // Close first pane scroll panel
    wlx_scroll_panel_end(ctx);

    // [5] Open second pane scroll panel (auto-height)
    wlx_scroll_panel_begin_impl(ctx, WLX_SCROLL_AUTO_HEIGHT,
        wlx_default_scroll_panel_opt(.back_color = opt.back_color),
        file, line);
}

WLXDEF void wlx_split_end(WLX_Context *ctx) {
    wlx_split_track_end(ctx);

    // Close second pane scroll panel
    wlx_scroll_panel_end(ctx);

    // Close HORZ split layout
    wlx_layout_end(ctx);

    // Close outer VERT wrapper
    wlx_layout_end(ctx);
}

// The panel's defaults for a title font size, title height or capacity
// left at 0.
static const int   WLX_PANEL_DEFAULT_TITLE_FONT_SIZE = 18;
static const float WLX_PANEL_DEFAULT_TITLE_HEIGHT = 32.0f;
static const int   WLX_PANEL_DEFAULT_CAPACITY = 32;

WLXDEF void wlx_panel_begin_impl(WLX_Context *ctx, WLX_Panel_Opt opt,
                                  const char *file, int line) {
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_panel_begin", "wlx_panel_opt_defaults", file, line);
    // Resolve sentinel defaults
    if (opt.title_font_size <= 0) opt.title_font_size = WLX_PANEL_DEFAULT_TITLE_FONT_SIZE;
    if (opt.title_height <= 0)    opt.title_height = WLX_PANEL_DEFAULT_TITLE_HEIGHT;
    if (opt.capacity <= 0)        opt.capacity = WLX_PANEL_DEFAULT_CAPACITY;
    // Theme-inherited chrome, matching widget resolution: unset width,
    // roundness and segments take the theme values, zero color takes
    // theme->border. An explicit 0 width stays borderless, an explicit 0
    // roundness stays sharp.
    wlx_resolve_border(ctx->theme, &opt.border_color, &opt.border_width,
                       &opt.roundness, &opt.rounded_segments);

    WLX_Resolved_Padding rp = WLX_RESOLVE_CONTENT_PADDING_EX(ctx, opt, WLX_PANEL_CONTENT_PADDING);

    // Capacity includes the title slot (if present)
    int total = opt.capacity;
    if (opt.title != NULL) total++;  // reserve one extra slot for heading

    // Clamp to content-slots maximum
    if (total > WLX_CONTENT_SLOTS_MAX)
        total = WLX_CONTENT_SLOTS_MAX;

    // Build all-CONTENT slot sizes array on the stack. Safe because
    // wlx_layout_begin_impl copies content_sizes into the byte scratch
    // arena, so this array does not need to outlive this function.
    WLX_Slot_Size sizes[WLX_CONTENT_SLOTS_MAX];
    for (int i = 0; i < total; i++) {
        sizes[i] = (WLX_Slot_Size){ .kind = WLX_SIZE_CONTENT };
    }

    // Create VERT layout with all-CONTENT slots, forwarding body frame options.
    // The panel body clips through the shared layout clip path: when opt.clip
    // is set, wlx_layout_begin_impl begins the scissor on the post-padding
    // content rect (the correct boundary: content stays within the padded area
    // and does not overlap the border) and wlx_layout_end releases it.
    wlx_layout_begin_impl(ctx, (size_t)total, WLX_VERT,
        wlx_default_layout_opt(.sizes = sizes,
            .padding_top = rp.top, .padding_right = rp.right,
            .padding_bottom = rp.bottom, .padding_left = rp.left,
            .id = opt.id,
            .clip = opt.clip,
            WLX_CONTAINER_DECOR_COPY(opt),
            WLX_SLOT_DECOR_COPY(opt)),
        file, line);

    // Emit heading label if title is provided
    if (opt.title != NULL) {
        wlx_label_impl(ctx, opt.title,
            wlx_default_label_opt(
                .font_size = opt.title_font_size,
                .height = opt.title_height,
                .content_align = opt.title_align,
                .show_background = true,
                .back_color = opt.title_back_color),
            file, line);
    }
}

WLXDEF void wlx_panel_end(WLX_Context *ctx) {
    // The panel body is a clip-capable layout: wlx_panel_begin sets clip_active
    // when opt.clip is requested, and wlx_layout_end is the single owner of the
    // scissor release.
    wlx_layout_end(ctx);
}


// ============================================================================
// Perf implementation (WLX_PERF only)
//
// The perf counters: the backend perf scaffolding the adapters share, the
// phase timer, the per-frame capture of commands, text and arenas, and
// wlx_perf_get_last_frame. Compiled in only under WLX_PERF.
// ============================================================================
#ifdef WLX_PERF

// ----------------------------------------------------------------------------
// Shared backend-adapter perf scaffolding. The core defines it; the adapter
// headers (included after wollix.h in the same TU) consume it. Each adapter
// keeps only its own frame extras, its timestamp source, and thin typed
// wrappers over the clock.
// ----------------------------------------------------------------------------

// One backend perf frame prefix, shared by the three adapters. Field names
// stay flat because demos read the frame structs by name; adapter extras
// (cache counters and the like) follow the macro in each frame struct.
#define WLX_PERF_BACKEND_COMMON_FIELDS \
    uint64_t frame_index; \
    bool timer_available; \
    uint64_t draw_text_calls; \
    uint64_t measure_text_calls; \
    uint64_t draw_rect_calls; \
    uint64_t draw_rect_lines_calls; \
    uint64_t draw_rect_rounded_calls; \
    uint64_t draw_rect_rounded_lines_calls; \
    uint64_t draw_circle_calls; \
    uint64_t draw_ring_calls; \
    uint64_t draw_line_calls; \
    uint64_t draw_texture_calls; \
    uint64_t begin_scissor_calls; \
    uint64_t end_scissor_calls; \
    uint64_t geometry_submit_calls; \
    uint64_t clip_change_calls; \
    uint64_t text_draw_ns; \
    uint64_t text_measure_ns; \
    uint64_t geometry_ns; \
    uint64_t scissor_ns; \
    uint64_t texture_ns; \
    uint64_t present_ns

// Capture gate and timer of one adapter's perf collector. `timestamp` NULL
// (or timer_available false) disables every duration accumulator while the
// call counters keep counting.
typedef struct {
    bool capturing;
    bool timer_available;
    uint64_t present_start_ns;
    WLX_Perf_Timestamp_Fn timestamp;
    void *timestamp_user;
} WLX_Perf_Backend_Clock;

static inline uint64_t wlx_perf_backend_now(const WLX_Perf_Backend_Clock *c) {
    return c->timestamp != NULL ? c->timestamp(c->timestamp_user) : 0;
}

static inline void wlx_perf_backend_inc(const WLX_Perf_Backend_Clock *c, uint64_t *counter) {
    if (!c->capturing) return;
    (*counter)++;
}

static inline uint64_t wlx_perf_backend_time_begin(const WLX_Perf_Backend_Clock *c) {
    if (!c->capturing || !c->timer_available) return 0;
    return wlx_perf_backend_now(c);
}

static inline void wlx_perf_backend_time_end(const WLX_Perf_Backend_Clock *c,
        uint64_t start_ns, uint64_t *total_ns) {
    if (!c->capturing || !c->timer_available) return;
    uint64_t end_ns = wlx_perf_backend_now(c);
    if (end_ns >= start_ns) *total_ns += end_ns - start_ns;
}

static inline void wlx_perf_backend_present_begin(WLX_Perf_Backend_Clock *c) {
    c->present_start_ns = wlx_perf_backend_time_begin(c);
}

static inline void wlx_perf_backend_present_end(WLX_Perf_Backend_Clock *c, uint64_t *total_ns) {
    wlx_perf_backend_time_end(c, c->present_start_ns, total_ns);
    c->present_start_ns = 0;
}

static inline void wlx_perf_backend_frame_begin(WLX_Perf_Backend_Clock *c) {
    c->capturing = true;
    c->present_start_ns = 0;
}

static inline void wlx_perf_backend_frame_end(WLX_Perf_Backend_Clock *c) {
    c->capturing = false;
    c->present_start_ns = 0;
}

typedef struct WLX_Perf_Context {
    WLX_Perf_Timestamp_Fn timestamp_fn;
    void *timer_user;
    WLX_Perf_Frame current;
    WLX_Perf_Frame last;
    uint64_t frame_start_ns;
    uint64_t begin_start_ns;
    uint64_t input_start_ns;
    uint64_t build_start_ns;
    uint64_t end_start_ns;
    uint64_t range_start_ns;
    uint64_t offset_start_ns;
    uint64_t dispatch_start_ns;
    uint64_t callback_start_ns;
    size_t frame_start_grows[WLX_ARENA_GROUP_COUNT];   // each sub-arena's grows at frame begin
    bool capturing;
} WLX_Perf_Context;

static inline uint64_t wlx_perf_now(WLX_Context *ctx) {
    if (!ctx || !ctx->perf || !ctx->perf->timestamp_fn) return 0;
    return ctx->perf->timestamp_fn(ctx->perf->timer_user);
}

static inline uint64_t wlx_perf_elapsed(uint64_t start, uint64_t end) {
    return (end >= start) ? (end - start) : 0;
}

static inline void wlx_perf_init(WLX_Context *ctx) {
    WLX_Perf_Allocator_Stats *saved_sink;

    if (!ctx || ctx->perf) return;
    saved_sink = wlx_perf_allocator_sink;
    wlx_perf_allocator_sink = NULL;
    ctx->perf = (WLX_Perf_Context *)wlx_calloc(1, sizeof(WLX_Perf_Context));
    wlx_perf_allocator_sink = saved_sink;
}

// Each sub-arena's growth count at frame begin; the frame's grow_count is
// what it adds by frame end.
static inline void wlx_perf_capture_start_capacities(WLX_Context *ctx) {
    WLX_Perf_Context *perf = (WLX_Perf_Context *)ctx->perf;
#define WLX_ARENA_START(name, group, item_size, alloc_group) \
    perf->frame_start_grows[WLX_ARENA_##group] = ctx->arena.name.grows;
    WLX_ARENA_POOL_FIELDS(WLX_ARENA_START)
#undef WLX_ARENA_START
}

static inline void wlx_perf_snapshot_arena(WLX_Perf_Arena_Stats *out,
    const WLX_Sub_Arena *arena, size_t start_grows)
{
    out->count = arena->count;
    out->capacity = arena->capacity;
    out->high_water = arena->high_water;
    out->grow_count = arena->grows - start_grows;
    out->bytes_used = arena->count * arena->item_size;
    out->bytes_capacity = arena->capacity * arena->item_size;
}

static inline void wlx_perf_capture_arenas(WLX_Context *ctx) {
    WLX_Perf_Context *perf = (WLX_Perf_Context *)ctx->perf;
#define WLX_ARENA_CAPTURE(name, group, item_size, alloc_group) \
    wlx_perf_snapshot_arena(&perf->current.arena[WLX_ARENA_##group], \
        &ctx->arena.name, perf->frame_start_grows[WLX_ARENA_##group]);
    WLX_ARENA_POOL_FIELDS(WLX_ARENA_CAPTURE)
#undef WLX_ARENA_CAPTURE
}

WLXDEF void wlx_perf_set_timer(WLX_Context *ctx, WLX_Perf_Timestamp_Fn timestamp_fn, void *user) {
    wlx_perf_init(ctx);
    if (!ctx->perf) return;
    ctx->perf->timestamp_fn = timestamp_fn;
    ctx->perf->timer_user = user;
}

WLXDEF const WLX_Perf_Frame *wlx_perf_get_last_frame(const WLX_Context *ctx) {
    if (!ctx || !ctx->perf) return NULL;
    return &ctx->perf->last;
}

WLXDEF void wlx_perf_reset(WLX_Context *ctx) {
    WLX_Perf_Context *perf;
    WLX_Perf_Timestamp_Fn timestamp_fn;
    void *timer_user;

    if (!ctx->perf) return;

    perf = (WLX_Perf_Context *)ctx->perf;
    timestamp_fn = perf->timestamp_fn;
    timer_user = perf->timer_user;
    if (wlx_perf_allocator_sink == &perf->current.allocator) {
        wlx_perf_allocator_sink = NULL;
    }
    wlx_zero_struct(*perf);
    perf->timestamp_fn = timestamp_fn;
    perf->timer_user = timer_user;
}

static inline void wlx_perf_frame_begin(WLX_Context *ctx) {
    WLX_Perf_Context *perf;
    uint64_t frame_index;

    wlx_perf_init(ctx);
    if (!ctx->perf) return;

    perf = (WLX_Perf_Context *)ctx->perf;
    frame_index = perf->last.frame_index + 1;
    wlx_zero_struct(perf->current);
    perf->current.frame_index = frame_index;
    perf->current.timer_available = (perf->timestamp_fn != NULL);
    perf->capturing = true;
    wlx_perf_allocator_sink = &perf->current.allocator;
    wlx_perf_capture_start_capacities(ctx);
    perf->frame_start_ns = wlx_perf_now(ctx);
    perf->begin_start_ns = perf->frame_start_ns;
}

// A frame is being captured: the hooks below record nothing otherwise.
static inline bool wlx_perf_capturing(const WLX_Context *ctx) {
    return ctx != NULL && ctx->perf != NULL && ctx->perf->capturing;
}

// One timed span of a frame phase: the begin stamps its start, the end adds
// the time since to the phase's total. Callers check wlx_perf_capturing.
static inline void wlx_perf_span_begin(WLX_Context *ctx, uint64_t *start) {
    *start = wlx_perf_now(ctx);
}

static inline void wlx_perf_span_end(WLX_Context *ctx, uint64_t start, uint64_t *total) {
    *total += wlx_perf_elapsed(start, wlx_perf_now(ctx));
}

static inline void wlx_perf_input_begin(WLX_Context *ctx) {
    if (wlx_perf_capturing(ctx)) wlx_perf_span_begin(ctx, &ctx->perf->input_start_ns);
}

static inline void wlx_perf_input_end(WLX_Context *ctx) {
    if (wlx_perf_capturing(ctx)) {
        wlx_perf_span_end(ctx, ctx->perf->input_start_ns, &ctx->perf->current.timings.input_ns);
    }
}

static inline void wlx_perf_begin_end(WLX_Context *ctx) {
    uint64_t now;
    if (!ctx || !ctx->perf || !ctx->perf->capturing) return;
    now = wlx_perf_now(ctx);
    ctx->perf->current.timings.begin_ns = wlx_perf_elapsed(ctx->perf->begin_start_ns, now);
    ctx->perf->build_start_ns = now;
}

static inline void wlx_perf_end_begin(WLX_Context *ctx) {
    uint64_t now;
    if (!ctx || !ctx->perf || !ctx->perf->capturing) return;
    now = wlx_perf_now(ctx);
    ctx->perf->end_start_ns = now;
    ctx->perf->current.timings.user_build_ns = wlx_perf_elapsed(ctx->perf->build_start_ns, now);
}

static inline void wlx_perf_range_begin(WLX_Context *ctx) {
    if (wlx_perf_capturing(ctx)) wlx_perf_span_begin(ctx, &ctx->perf->range_start_ns);
}

static inline void wlx_perf_range_end(WLX_Context *ctx) {
    if (wlx_perf_capturing(ctx)) {
        wlx_perf_span_end(ctx, ctx->perf->range_start_ns, &ctx->perf->current.timings.range_accum_ns);
    }
}

static inline void wlx_perf_offset_begin(WLX_Context *ctx) {
    if (wlx_perf_capturing(ctx)) wlx_perf_span_begin(ctx, &ctx->perf->offset_start_ns);
}

static inline void wlx_perf_offset_end(WLX_Context *ctx) {
    if (wlx_perf_capturing(ctx)) {
        wlx_perf_span_end(ctx, ctx->perf->offset_start_ns, &ctx->perf->current.timings.offset_lookup_ns);
    }
}

static inline void wlx_perf_dispatch_begin(WLX_Context *ctx) {
    if (wlx_perf_capturing(ctx)) wlx_perf_span_begin(ctx, &ctx->perf->dispatch_start_ns);
}

static inline void wlx_perf_dispatch_end(WLX_Context *ctx) {
    if (wlx_perf_capturing(ctx)) {
        wlx_perf_span_end(ctx, ctx->perf->dispatch_start_ns, &ctx->perf->current.timings.dispatch_ns);
    }
}

static inline void wlx_perf_backend_callback_begin(WLX_Context *ctx, WLX_Cmd_Type type) {
    WLX_UNUSED(type);
    if (wlx_perf_capturing(ctx)) wlx_perf_span_begin(ctx, &ctx->perf->callback_start_ns);
}

static inline void wlx_perf_backend_callback_end(WLX_Context *ctx, WLX_Cmd_Type type) {
    WLX_UNUSED(type);
    if (wlx_perf_capturing(ctx)) {
        wlx_perf_span_end(ctx, ctx->perf->callback_start_ns,
                          &ctx->perf->current.timings.backend_callback_ns);
    }
}

static inline void wlx_perf_command_record(WLX_Context *ctx, WLX_Cmd_Type type) {
    if (!ctx || !ctx->perf || !ctx->perf->capturing) return;
    if (type >= 0 && type < WLX_CMD_TYPE_COUNT) {
        ctx->perf->current.commands.by_type[type]++;
    }
    ctx->perf->current.commands.total_commands++;
}

static inline void wlx_perf_text_measure(WLX_Context *ctx, size_t bytes) {
    if (!ctx || !ctx->perf || !ctx->perf->capturing) return;
    ctx->perf->current.text.measure_calls++;
    ctx->perf->current.text.measured_bytes += (uint64_t)bytes;
}

static inline void wlx_perf_text_advances(WLX_Context *ctx, size_t bytes) {
    if (!ctx || !ctx->perf || !ctx->perf->capturing) return;
    ctx->perf->current.text.advances_calls++;
    ctx->perf->current.text.advances_bytes += (uint64_t)bytes;
}

static inline void wlx_perf_text_command(WLX_Context *ctx, size_t bytes) {
    if (!ctx || !ctx->perf || !ctx->perf->capturing) return;
    ctx->perf->current.text.emitted_text_commands++;
    ctx->perf->current.text.emitted_text_bytes += (uint64_t)bytes;
}

static inline void wlx_perf_text_run(WLX_Context *ctx, size_t bytes) {
    WLX_UNUSED(bytes);
    if (!ctx || !ctx->perf || !ctx->perf->capturing) return;
    ctx->perf->current.text.fitted_text_runs++;
}

static inline void wlx_perf_frame_publish(WLX_Context *ctx) {
    WLX_Perf_Context *perf;
    uint64_t now;

    if (!ctx || !ctx->perf || !ctx->perf->capturing) return;
    perf = (WLX_Perf_Context *)ctx->perf;
    now = wlx_perf_now(ctx);
    perf->current.timings.end_ns = wlx_perf_elapsed(perf->end_start_ns, now);
    perf->current.timings.total_ns = wlx_perf_elapsed(perf->frame_start_ns, now);
    perf->current.commands.command_ranges = ctx->arena.cmd_ranges.count;
    wlx_perf_capture_arenas(ctx);
    perf->current.state.entries = ctx->states.count;
    perf->current.state.capacity = ctx->states.capacity;
    // Live items only: a reclaimed widget's index or journal is retired in
    // place (zeroed for reuse), not removed from its array.
    perf->current.state.editor_indices = 0;
    for (size_t i = 0; i < ctx->editor_indices.count; i++)
        if (ctx->editor_indices.items[i].id != 0) perf->current.state.editor_indices++;
    perf->current.state.undo_journals = 0;
    for (size_t i = 0; i < ctx->text_undo.count; i++)
        if (ctx->text_undo.items[i].id != 0) perf->current.state.undo_journals++;
    perf->last = perf->current;
    perf->capturing = false;
    if (wlx_perf_allocator_sink == &perf->current.allocator) {
        wlx_perf_allocator_sink = NULL;
    }
}

static inline void wlx_perf_destroy(WLX_Context *ctx) {
    WLX_Perf_Allocator_Stats *saved_sink;

    if (!ctx || !ctx->perf) return;
    saved_sink = wlx_perf_allocator_sink;
    if (saved_sink == &ctx->perf->current.allocator) {
        saved_sink = NULL;
    }
    wlx_perf_allocator_sink = NULL;
    wlx_free(ctx->perf);
    ctx->perf = NULL;
    wlx_perf_allocator_sink = saved_sink;
}

#endif // WLX_PERF

// ============================================================================
// Debug implementation (WLX_DEBUG only)
//
// The debug reports: the warn sink and its once-per-site memory, the
// duplicate-id check, the opt-defaults marker check, layout, slot and widget
// warnings, the content-slot oscillation companion, and the split tracker's
// warnings. Compiled in only under WLX_DEBUG.
// ============================================================================
#ifdef WLX_DEBUG

#include <stdarg.h>

// --- Debug content-slot companion (oscillation detection) ---
typedef struct {
    float prev_measured[WLX_CONTENT_SLOTS_MAX];
    int   oscillation_count[WLX_CONTENT_SLOTS_MAX];
    bool  oscillation_warned[WLX_CONTENT_SLOTS_MAX];
} WLX_Debug_Content_Slot_State;

typedef struct {
    WLX_Id id;   // the CONTENT layout's state id
    WLX_Debug_Content_Slot_State *data;
} WLX_Debug_Companion;

typedef struct {
    bool vert_bounded;
    bool content_bootstrapping;
    const WLX_Slot_Size *sizes;  // original sizes for child vert_bounded checks
    size_t count;                // number of slots
} WLX_Debug_Layout_Shadow;

// The debug context's fixed tables. Each degrades when full, as noted.
// Widget call sites tracked per frame for the duplicate-id check (a power
// of two: the table is probed by mask). The check stops at three quarters
// full and says so once.
#define WLX_DBG_SITE_HITS_MAX 512
// Layout nesting depth the debug shadow follows; deeper layouts go
// unchecked.
#define WLX_DBG_LAYOUT_SHADOW_MAX 256
// Distinct sites a once-per-site warning remembers. Past it, one line says
// further sites are suppressed and they stay silent.
#define WLX_DBG_WARN_SITES_MAX 64
// CONTENT layouts followed for size oscillation; further ones go unchecked.
#define WLX_DBG_COMPANIONS_MAX 32
// A formatted warning's text, before its site prefix.
#define WLX_DBG_MSG_CAP 512

typedef struct WLX_Debug_Context {
    // Call-site hit tracking (detect missing wlx_push_id in loops)
    struct { WLX_Id key; const char *file; int line; bool warned; } site_hits[WLX_DBG_SITE_HITS_MAX];
    size_t site_hits_used;
    bool site_hits_full_reported;  // the check's stop was reported (once per context)

    // Layout debug shadow stack (indexed by layouts.count at push time)
    WLX_Debug_Layout_Shadow layout_shadow[WLX_DBG_LAYOUT_SHADOW_MAX];

    // Set while a split builds its own nested layouts, which would trip the
    // FLEX/FILL-in-auto-height warning.
    bool suppress_flex_fill_warn;

    // Warning dispatcher
    WLX_Debug_Warn_Fn warn_cb;   // wlx_set_debug_warn_handler; NULL prints
    void *warn_user_data;
    int  warn_count;  // total warnings this frame (for test assertions)

    // Set while the context's error handler runs; a handler that calls back
    // into the same context trips the re-entrancy assert.
    bool in_error_handler;

    // Once-per-site deduplication table (persistent across frames)
    WLX_Id warned_site_keys[WLX_DBG_WARN_SITES_MAX];
    int warned_sites_count;
    bool warned_sites_full;   // the suppression line went out

    // Content-slot oscillation companions, keyed by the layout's state id
    // and released with that state (wlx_dbg_companions_retire)
    WLX_Debug_Companion content_companions[WLX_DBG_COMPANIONS_MAX];
    int content_companions_count;
} WLX_Debug_Context;

// --- Lifecycle ---

// Every line of debug output goes out here: to the context's warn handler
// when one is installed, else as one line through WLX_ERROR_PRINT, the
// sink contract errors use (it reaches the console on bare WASM, where
// stderr does not). `file` may be NULL for a message with no site.
static inline void wlx_dbg_emit(WLX_Context *ctx, const char *file, int line, const char *msg) {
    if (ctx->dbg != NULL && ctx->dbg->warn_cb != NULL) {
        ctx->dbg->warn_cb(file, line, msg, ctx->dbg->warn_user_data);
        return;
    }
    char out[WLX_DBG_MSG_CAP + WLX_DIAG_LINE_CAP];
    if (file != NULL) snprintf(out, sizeof out, "wollix [DEBUG] %s:%d: %s", file, line, msg);
    else              snprintf(out, sizeof out, "wollix [DEBUG]: %s", msg);
    WLX_ERROR_PRINT(out);
}

static inline void wlx_dbg_init(WLX_Context *ctx) {
    if (ctx->dbg) return;  // already allocated
    ctx->dbg = (WLX_Debug_Context *)wlx_calloc(1, sizeof(WLX_Debug_Context));
    if (!ctx->dbg) {
        wlx_dbg_emit(ctx, NULL, 0, "failed to allocate debug context");
    }
}

static inline void wlx_dbg_destroy(WLX_Context *ctx) {
    if (ctx->dbg) {
        for (int i = 0; i < ctx->dbg->content_companions_count; i++) {
            wlx_free(ctx->dbg->content_companions[i].data);
        }
        wlx_free(ctx->dbg);
        ctx->dbg = NULL;
    }
}

// --- Warning dispatcher ---

static inline void wlx_dbg_warn(WLX_Context *ctx, const char *file, int line,
                                const char *fmt, ...) {
    if (!ctx->dbg) return;
    ctx->dbg->warn_count++;
    char buf[WLX_DBG_MSG_CAP];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    wlx_dbg_emit(ctx, file, line, buf);
}

static inline bool wlx_dbg_warn_once(WLX_Context *ctx, const char *file, int line,
                                     const char *fmt, ...) {
    WLX_Id site_key;

    if (!ctx->dbg) return false;
    site_key = wlx_hash_id(file != NULL ? file : "", line);

    // Check if we already warned for this file content + line.
    for (int i = 0; i < ctx->dbg->warned_sites_count; i++) {
        if (ctx->dbg->warned_site_keys[i] == site_key) {
            return false;  // already warned
        }
    }
    // A site the full table cannot remember could not be kept to once: one
    // line says so, and every further new site stays silent.
    if (ctx->dbg->warned_sites_count >= WLX_DBG_WARN_SITES_MAX) {
        if (!ctx->dbg->warned_sites_full) {
            ctx->dbg->warned_sites_full = true;
            ctx->dbg->warn_count++;
            wlx_dbg_emit(ctx, NULL, 0,
                "further warning sites suppressed (WLX_DBG_WARN_SITES_MAX reached)");
        }
        return false;
    }
    ctx->dbg->warned_site_keys[ctx->dbg->warned_sites_count++] = site_key;
    ctx->dbg->warn_count++;
    char buf[WLX_DBG_MSG_CAP];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    wlx_dbg_emit(ctx, file, line, buf);
    return true;
}

// An option struct that was not built from its defaults macro or defaults
// function reached a widget entry: a zero-initialised struct carries zeros
// where the defaults are non-zero (width, span, wrap, the sentinels). Warns
// once per call site; entries that carry no call site key on their name.
static inline void wlx_dbg_opt_defaults(WLX_Context *ctx, bool from_defaults, const char *entry,
                                        const char *defaults_fn, const char *file, int line) {
    if (from_defaults) return;
    if (file == NULL) {
        file = entry;
        line = 0;
    }
    wlx_dbg_warn_once(ctx, file, line,
        "%s: option struct not built from its defaults (a zero-initialised "
        "struct is not the defaults); start from %s()", entry, defaults_fn);
}

static inline void wlx_dbg_error_handler_enter(WLX_Context *ctx) {
    if (!ctx->dbg) return;
    assert(!ctx->dbg->in_error_handler
        && "wollix: the error handler called back into the context it was reporting for");
    ctx->dbg->in_error_handler = true;
}

static inline void wlx_dbg_error_handler_leave(WLX_Context *ctx) {
    if (!ctx->dbg) return;
    ctx->dbg->in_error_handler = false;
}

static inline void wlx_dbg_frame_begin(WLX_Context *ctx) {
    wlx_dbg_init(ctx);  // lazy init on first frame
    if (!ctx->dbg) return;
    ctx->dbg->warn_count = 0;
    // Reset per-frame site-hit tracking
    ctx->dbg->site_hits_used = 0;
    wlx_zero_array(wlx_array_len(ctx->dbg->site_hits), ctx->dbg->site_hits);
}

static inline void wlx_dbg_interaction_id(WLX_Context *ctx, WLX_Id base,
                                          const char *file, int line) {
    if (!ctx->dbg) return;
    // Track per-call-site hits to detect duplicate sites without wlx_push_id.
    // Linear probing hash table - sufficient for any realistic UI frame.
    // Past 75% load it stops tracking for the rest of the frame, and says
    // so once per context.
    size_t sites_cap = WLX_DBG_SITE_HITS_MAX;
    if (ctx->dbg->site_hits_used >= (sites_cap * 3 / 4)) {
        if (!ctx->dbg->site_hits_full_reported) {
            ctx->dbg->site_hits_full_reported = true;
            wlx_dbg_warn(ctx, file, line,
                "duplicate-id check stopped: more than %d widget sites this frame "
                "(WLX_DBG_SITE_HITS_MAX); later sites are not checked",
                (int)(sites_cap * 3 / 4));
        }
    } else {
        size_t dslot = base & (sites_cap - 1);
        for (size_t p = 0; p < sites_cap; p++) {
            size_t idx = (dslot + p) & (sites_cap - 1);
            if (ctx->dbg->site_hits[idx].key == 0) {
                // Empty slot - first hit for this site
                ctx->dbg->site_hits[idx].key = base;
                ctx->dbg->site_hits[idx].file = file;
                ctx->dbg->site_hits[idx].line = line;
                ctx->dbg->site_hits[idx].warned = false;
                ctx->dbg->site_hits_used++;
                break;
            } else if (ctx->dbg->site_hits[idx].key == base
                       && ctx->dbg->site_hits[idx].line == line
                       && ctx->dbg->site_hits[idx].file == file) {
                // Duplicate hit - same (file, line, id_stack) without push_id
                if (!ctx->dbg->site_hits[idx].warned) {
                    ctx->dbg->site_hits[idx].warned = true;
                    wlx_dbg_warn(ctx, file, line,
                        "widget hit multiple times without wlx_push_id()\n"
                        "  hint: wrap each loop iteration in "
                        "wlx_push_id(ctx, i) / wlx_pop_id(ctx)");
                }
                break;
            } else if (ctx->dbg->site_hits[idx].key == base) {
                // Same key from another site: two widgets share one id.
                if (!ctx->dbg->site_hits[idx].warned) {
                    ctx->dbg->site_hits[idx].warned = true;
                    wlx_dbg_warn(ctx, file, line,
                        "widget id collision with %s:%d\n"
                        "  hint: give one of the two sites a wlx_push_id() "
                        "or a container .id",
                        ctx->dbg->site_hits[idx].file, ctx->dbg->site_hits[idx].line);
                }
                break;
            }
        }
    }
}

// Slot sizes a debug shadow sees for layout `idx`: the layout's scratch
// copy when it retained one (re-derived per read - the scratch may have
// grown since begin), else the caller-supplied array recorded at begin.
static inline const WLX_Slot_Size *wlx_dbg_shadow_sizes(const WLX_Context *ctx, size_t idx) {
    const WLX_Slot_Size *cs = wlx_layout_slot_sizes(ctx, &wlx_pool_layouts(ctx)[idx]);
    return cs != NULL ? cs : ctx->dbg->layout_shadow[idx].sizes;
}

// True when the innermost open scroll panel, on any layer, sizes itself
// from its content: the layouts inside it measure their height rather
// than receive one.
static inline bool wlx_innermost_panel_auto_height(const WLX_Context *ctx) {
    size_t n = ctx->arena.scroll_panels.count;
    if (n == 0) return false;
    const WLX_Scroll_Panel_State *top = wlx_pool_scroll_panels(ctx)[n - 1];
    return top != NULL && top->auto_height;
}

// The debug shadow of a layout just pushed:
//   vb_force: -1 detects vert_bounded from the parent chain (the class of
//     the slot this layout took); 0 or 1 sets it;
//   sizes: the caller's slot sizes (the FLEX/FILL warning and the
//     children's vert_bounded checks);
//   count, orient: the slot count, and WLX_VERT/WLX_HORZ (only VERT
//     raises the FLEX/FILL warning);
//   file, line: the caller's site, which deduplicates warnings.
static inline void wlx_dbg_layout_begin(WLX_Context *ctx, int vb_force,
    const WLX_Slot_Size *sizes, size_t count, int orient, const char *file, int line) {
    if (!ctx->dbg) return;
    size_t idx = ctx->arena.layouts.count - 1;
    if (idx >= wlx_array_len(ctx->dbg->layout_shadow)) return;

    // --- Compute vert_bounded ---
    bool vb;
    if (vb_force >= 0) {
        vb = (bool)vb_force;
    } else if (!wlx_innermost_panel_auto_height(ctx)) {
        vb = true;  // no auto-height panel encloses it - always bounded
    } else if (idx > 0) {
        WLX_Debug_Layout_Shadow *parent_shadow = &ctx->dbg->layout_shadow[idx-1];
        vb = parent_shadow->vert_bounded;  // inherit from parent
        WLX_Layout *parent = &wlx_pool_layouts(ctx)[idx - 1];
        // A HORZ parent fully bounds its child's height (child.h ==
        // parent.h), so the child is vertically bounded iff the HORZ itself
        // is. A VERT layout or a grid bounds it by the class of the slot it
        // took: a fixed slot directly, a CONTENT slot via measurement once
        // converged (on the first frame the bootstrap path suppresses
        // warnings via shadow->content_bootstrapping); a share follows.
        if (!wlx_layout_is_horz(parent)
            && (parent->fetch_class == WLX_SLOT_CLASS_FIXED
                || parent->fetch_class == WLX_SLOT_CLASS_CONTENT)) vb = true;
    } else {
        vb = false;  // root layout inside auto-scroll with no parent
    }

    WLX_Debug_Layout_Shadow *shadow = &ctx->dbg->layout_shadow[idx];
    shadow->vert_bounded = vb;
    // Readers go through wlx_dbg_shadow_sizes, which prefers the layout's
    // scratch-arena copy when it retained one (re-derived per read).
    // Compound widgets like wlx_panel build their sizes array on the stack;
    // the user-supplied `sizes` pointer becomes dangling once the compound
    // widget's frame returns, so it is recorded only as the fallback for
    // layouts that retained no copy.
    {
        WLX_Layout *self = &wlx_pool_layouts(ctx)[idx];
        shadow->sizes = self->has_slot_sizes ? NULL : sizes;
    }
    shadow->count = count;

    bool cb = false;
    if (idx > 0) {
        WLX_Debug_Layout_Shadow *parent_shadow = &ctx->dbg->layout_shadow[idx - 1];
        const WLX_Slot_Size *psizes = wlx_dbg_shadow_sizes(ctx, idx - 1);
        if (parent_shadow->content_bootstrapping) {
            cb = true;
        } else if (psizes != NULL) {
            WLX_Layout *parent = &wlx_pool_layouts(ctx)[idx - 1];
            if (parent->kind == WLX_LAYOUT_LINEAR
                && parent->fetch_class == WLX_SLOT_CLASS_CONTENT) {
                WLX_Layout *current = &wlx_pool_layouts(ctx)[idx];
                float dim = wlx_layout_is_horz(parent) ? current->rect.w : current->rect.h;
                if (dim <= 1.0f) cb = true;
            }
        }
    }
    shadow->content_bootstrapping = cb;

    // --- Warn about FLEX/FILL slots inside auto-height scroll panels ---
    if (sizes != NULL && !vb && !cb && !ctx->dbg->suppress_flex_fill_warn
        && orient == (int)WLX_VERT) {
        for (size_t i = 0; i < count; i++) {
            if (sizes[i].kind == WLX_SIZE_FLEX) {
                wlx_dbg_warn_once(ctx, file, line,
                    "FLEX slot %zu inside auto-height scroll panel "
                    "- FLEX distributes remaining space which is unbounded "
                    "in auto-height mode. Use PX or CONTENT instead.",
                    i);
            } else if (sizes[i].kind == WLX_SIZE_FILL) {
                wlx_dbg_warn_once(ctx, file, line,
                    "FILL slot %zu inside auto-height scroll panel "
                    "- FILL resolves to viewport height which is unbounded "
                    "in auto-height mode. Use PX or CONTENT instead.",
                    i);
            }
        }
    }
}

static inline WLX_Debug_Content_Slot_State *wlx_dbg_get_companion(
    WLX_Context *ctx, WLX_Id id) {

    WLX_Debug_Companion *comps = ctx->dbg->content_companions;

    // Linear scan - content-state instances are rare (<=10 typical)
    for (int i = 0; i < ctx->dbg->content_companions_count; i++) {
        if (comps[i].id == id)
            return comps[i].data;
    }
    // Allocate new companion
    if (ctx->dbg->content_companions_count >= (int)wlx_array_len(ctx->dbg->content_companions))
        return NULL;
    WLX_Debug_Content_Slot_State *comp =
        (WLX_Debug_Content_Slot_State *)wlx_calloc(1, sizeof(WLX_Debug_Content_Slot_State));
    if (!comp) return NULL;
    int ci = ctx->dbg->content_companions_count++;
    comps[ci].id = id;
    comps[ci].data = comp;
    return comp;
}

// Release the companion of every CONTENT layout whose state was reclaimed:
// a companion follows its layout's id, so a block the reclamation hands to
// another layout brings no oscillation history with it, and dead entries
// do not fill the table.
static inline void wlx_dbg_companions_retire(WLX_Context *ctx) {
    if (!ctx->dbg) return;
    WLX_Debug_Companion *comps = ctx->dbg->content_companions;
    for (int i = 0; i < ctx->dbg->content_companions_count; ) {
        if (wlx_state_map_lookup(&ctx->states, comps[i].id) != NULL) {
            i++;
            continue;
        }
        wlx_free(comps[i].data);
        comps[i] = comps[--ctx->dbg->content_companions_count];
    }
}

// The oscillation check for one persistent CONTENT state: a tracked slot
// whose new measure differs from the stored one, yet matches the one
// before that, is bouncing between two sizes. `what` names the track in
// the report ("slot" or "column").
static inline void wlx_dbg_content_oscillation(WLX_Context *ctx,
    const WLX_Content_Slot_State *state, WLX_Id state_id,
    const WLX_Slot_Size *sizes, const float *measures, size_t slot_count,
    const char *what)
{
    WLX_Debug_Content_Slot_State *comp = wlx_dbg_get_companion(ctx, state_id);
    if (!comp) return;

    for (size_t i = 0; i < slot_count; i++) {
        if (sizes[i].kind == WLX_SIZE_CONTENT) {
            float new_val = measures[i];
            float old_val = state->measured[i];
            float prev_val = comp->prev_measured[i];
            float epsilon = 0.5f;
            bool changed = fabsf(new_val - old_val) > epsilon;
            bool bouncing = changed && (fabsf(new_val - prev_val) < epsilon);
            if (bouncing) {
                comp->oscillation_count[i]++;
                if (comp->oscillation_count[i] >= 3 && !comp->oscillation_warned[i]) {
                    comp->oscillation_warned[i] = true;
                    wlx_dbg_warn(ctx, NULL, 0,
                        "CONTENT %s %zu oscillation detected "
                        "(%.1f <-> %.1f, %d consecutive frames)",
                        what, i, old_val, new_val, comp->oscillation_count[i]);
                }
            } else {
                comp->oscillation_count[i] = 0;
                comp->oscillation_warned[i] = false;
            }
            comp->prev_measured[i] = old_val;
        }
    }
}

static inline void wlx_dbg_layout_end(WLX_Context *ctx) {
    if (!ctx->dbg) return;
    WLX_Layout *l = wlx_layout_top(ctx);

    // A grid's CONTENT columns: their own state, their own companion.
    if (l->kind == WLX_LAYOUT_GRID && l->grid_col_content_state != NULL) {
        wlx_dbg_content_oscillation(ctx, l->grid_col_content_state,
            l->grid_col_content_state_id, wlx_grid_col_content_sizes(ctx, l),
            wlx_grid_col_content_widths(ctx, l), l->grid.cols, "column");
    }

    const WLX_Slot_Size *sizes = wlx_layout_slot_sizes(ctx, l);
    if (l->content_state == NULL || sizes == NULL) return;

    // Determine iteration count and measure source based on layout kind
    // (grid rows carry heights; linear slots carry main-axis measures).
    size_t slot_count;
    float *measures;
    if (l->kind == WLX_LAYOUT_GRID && l->has_grid_row_content_heights) {
        slot_count = l->grid.rows;
        measures = wlx_grid_row_content_heights(ctx, l);
    } else if (l->has_content_slot_measures) {
        slot_count = l->count;
        measures = wlx_layout_content_measures(ctx, l);
    } else {
        return;
    }

    wlx_dbg_content_oscillation(ctx, l->content_state, l->content_state_id,
        sizes, measures, slot_count, "slot");
}

static inline void wlx_dbg_auto_slot(WLX_Context *ctx, float px, int kind,
                                     float total, float used) {
    if (!ctx->dbg) return;
    if (px <= 0.0f) {
        wlx_dbg_warn(ctx, NULL, 0,
            "wlx_layout_auto_slot resolved to %.1fpx "
            "(kind=%d, total=%.1f, used=%.1f) - clamped to 1px",
            px, kind, total, used);
    }
}

// Warn when a linear layout's slots resolve to a boundary past its own extent
// (the trailing slot overflows onto whatever follows). Quiet when an active
// clip contains the overflow; deduplicated per call-site so a resize that
// holds the layout under its floor does not spam the log.
static inline void wlx_dbg_slot_overflow(WLX_Context *ctx, const WLX_Layout *l,
                                         const char *file, int line) {
    if (!ctx->dbg) return;
    if (l->kind != WLX_LAYOUT_LINEAR || l->count == 0) return;
    WLX_Rect active;
    if (wlx_active_scissor_rect(ctx, &active)) return;  // clipped: contained
    float total = wlx_layout_main_extent(l);
    const float *offsets = wlx_layout_offsets(ctx, l);
    float resolved = offsets[l->count];
    if (resolved > total + 1.0f) {
        wlx_dbg_warn_once(ctx, file, line,
            "layout slots over-allocate: resolved %.1fpx exceeds %s %.1fpx by "
            "%.1fpx (%zu slots) - fixed/min sizes do not fit and redistribution "
            "cannot shrink them; clip the layout or reduce the sizes",
            resolved, wlx_layout_is_horz(l) ? "width" : "height",
            total, resolved - total, l->count);
    }
}

static inline bool wlx_dbg_widget_in_content_slot(WLX_Context *ctx) {
    if (!ctx->dbg) return false;
    if (ctx->arena.layouts.count == 0) return false;

    size_t idx = ctx->arena.layouts.count - 1;
    WLX_Layout *pl = &wlx_pool_layouts(ctx)[idx];

    // The slot the widget took is CONTENT, or a span whose first slot is.
    if (pl->fetch_class == WLX_SLOT_CLASS_CONTENT) return true;
    if (pl->kind == WLX_LAYOUT_LINEAR && pl->fetch_class == WLX_SLOT_CLASS_SPAN
        && wlx_layout_slot_is_content(ctx, pl, pl->fetch_first))
        return true;

    if (idx < wlx_array_len(ctx->dbg->layout_shadow)
        && ctx->dbg->layout_shadow[idx].content_bootstrapping)
        return true;

    return false;
}

static inline void wlx_dbg_widget_begin(WLX_Context *ctx, WLX_Rect cell,
                                        float height, bool overflow,
                                        const char *file, int line) {
    if (!ctx->dbg) return;
    // Warn when a widget's requested height significantly exceeds the slot
    // height, which causes silent clipping.  Skip CONTENT slots (they will
    // auto-resize on the next frame) and only warn once per call site.
    if (height > 0 && cell.h > 0 && height > cell.h * 1.5f && !overflow) {
        if (!wlx_dbg_widget_in_content_slot(ctx)) {
            wlx_dbg_warn_once(ctx, file, line,
                "widget requested height %.0f but slot is only %.0fpx "
                "- content will be clipped",
                height, cell.h);
        }
    }
}

static inline void wlx_dbg_split_begin(WLX_Context *ctx) {
    if (!ctx->dbg) return;
    // One-time explanation of split's internal structure
    static bool split_explained = false;
    if (!split_explained) {
        wlx_dbg_emit(ctx, NULL, 0,
            "wlx_split_begin creates:\n"
            "  [1] outer VERT layout (fill_size, default=FLEX(1))\n"
            "  [2] inner HORZ layout (first_size + second_size)\n"
            "  [3] auto-height scroll panel per pane\n"
            "  Do not add your own scroll panels unless nesting is intended.");
        split_explained = true;
    }
}

static inline void wlx_dbg_split_suppress_warn(WLX_Context *ctx, bool suppress) {
    if (!ctx->dbg) return;
    ctx->dbg->suppress_flex_fill_warn = suppress;
}

#endif // WLX_DEBUG

// Defined after the debug context so a WLX_DEBUG build can reach into it;
// a build without WLX_DEBUG has no warnings to route.
WLXDEF void wlx_set_debug_warn_handler(WLX_Context *ctx, WLX_Debug_Warn_Fn fn, void *user) {
#ifdef WLX_DEBUG
    // The debug context is otherwise allocated by the first frame; a
    // handler set before it needs somewhere to live.
    wlx_dbg_init(ctx);
    if (ctx->dbg == NULL) return;
    ctx->dbg->warn_cb = fn;
    ctx->dbg->warn_user_data = user;
#else
    (void)ctx; (void)fn; (void)user;
#endif
}

// ============================================================================
// Frame check implementation (WLX_FRAME_CHECK only)
//
// The frame check: each frame's output compared with what was asked for,
// and a report of any change no input or frame request explains. Compiled
// in only under WLX_FRAME_CHECK.
// ============================================================================
//
// A loop that waits on wlx_frame_delay produces a frame only when input
// arrives or a frame request comes due. Whatever else changes the picture
// is then never shown. To find such a change the application is run with
// frames produced continuously, and each frame is judged as the waiting
// loop would have seen it: a frame that came with no input, sooner than the
// previous frame's delay allowed, must draw exactly what that frame drew.
// When it does not, the first draw call that differs is reported.
#ifdef WLX_FRAME_CHECK

// One drawn command: its own digest, what it was and where it drew.
typedef struct {
    uint64_t digest;
    int      kind;     // a WLX_Cmd_Type; WLX_CMD_TYPE_COUNT stands for the focus ring
    WLX_Rect where;
} WLX_Frame_Check_Rec;

// Places reported so far, so each prints once. Past this many, new places
// are counted but no longer printed.
#define WLX_FRAME_CHECK_SITES_MAX 32

// A frame may come this much sooner than the delay asked and still count
// as due: the delay and the frame time are rounded separately.
#define WLX_FRAME_CHECK_SLACK 0.001f

typedef struct WLX_Frame_Check_Context {
    WLX_Frame_Check_Rec *now;      // this frame's draw calls, in replay order
    size_t now_count, now_cap;
    WLX_Frame_Check_Rec *prev;     // the previous frame's
    size_t prev_count, prev_cap;
    float    prev_delay;           // wlx_frame_delay as the previous frame left it
    WLX_Rect root;                 // the previous frame's root rect and scale:
    float    scale;                //   a change is the window's, not the UI's
    bool     dropped;              // a record could not be kept: no verdict
    bool     prev_dropped;
    int      reports;              // frames reported; never throttled
    uint64_t printed[WLX_FRAME_CHECK_SITES_MAX];
    int      printed_count;
} WLX_Frame_Check_Context;

static WLX_Frame_Check_Context *wlx_frame_check_get(WLX_Context *ctx) {
    if (ctx->frame_check == NULL) {
        ctx->frame_check = (WLX_Frame_Check_Context *)wlx_calloc(1, sizeof(WLX_Frame_Check_Context));
    }
    return ctx->frame_check;
}

// At wlx_begin, before the requests are cleared: keep what the previous
// frame said about when the next one was needed, later requests included.
static void wlx_frame_check_begin(WLX_Context *ctx) {
    WLX_Frame_Check_Context *fc = wlx_frame_check_get(ctx);
    if (fc != NULL) fc->prev_delay = ctx->frame_delay;
}

static void wlx_frame_check_replay_begin(WLX_Context *ctx) {
    WLX_Frame_Check_Context *fc = wlx_frame_check_get(ctx);
    if (fc == NULL) return;
    fc->now_count = 0;
    fc->dropped = false;
}

static void wlx_frame_check_record(WLX_Context *ctx, int kind, uint64_t digest, WLX_Rect where) {
    WLX_Frame_Check_Context *fc = wlx_frame_check_get(ctx);
    if (fc == NULL) return;
    if (fc->now_count == fc->now_cap) {
        size_t cap = fc->now_cap != 0 ? fc->now_cap * 2 : 256;
        WLX_Frame_Check_Rec *grown =
            (WLX_Frame_Check_Rec *)wlx_realloc(fc->now, cap * sizeof(WLX_Frame_Check_Rec));
        if (grown == NULL) { fc->dropped = true; return; }
        fc->now = grown;
        fc->now_cap = cap;
    }
    WLX_Frame_Check_Rec rec = { digest, kind, where };
    fc->now[fc->now_count++] = rec;
}

// Where a command draws, for the report: its rect where it has one, the
// box around it otherwise, the pen position for text. `c` is the translated
// command the replay dispatched.
static WLX_Rect wlx_frame_check_cmd_rect(const WLX_Cmd *c) {
    switch (c->type) {
        case WLX_CMD_RECT:               return c->data.rect.rect;
        case WLX_CMD_RECT_LINES:         return c->data.rect_lines.rect;
        case WLX_CMD_RECT_ROUNDED:       return c->data.rect_rounded.rect;
        case WLX_CMD_RECT_ROUNDED_LINES: return c->data.rect_rounded_lines.rect;
        case WLX_CMD_CIRCLE: {
            float r = c->data.circle.radius;
            return (WLX_Rect){ c->data.circle.cx - r, c->data.circle.cy - r, 2.0f * r, 2.0f * r };
        }
        case WLX_CMD_RING: {
            float r = c->data.ring.outer_r;
            return (WLX_Rect){ c->data.ring.cx - r, c->data.ring.cy - r, 2.0f * r, 2.0f * r };
        }
        case WLX_CMD_LINE: {
            float x1 = c->data.line.x1, y1 = c->data.line.y1;
            float x2 = c->data.line.x2, y2 = c->data.line.y2;
            float x = x1 < x2 ? x1 : x2, y = y1 < y2 ? y1 : y2;
            return (WLX_Rect){ x, y, (x1 < x2 ? x2 : x1) - x, (y1 < y2 ? y2 : y1) - y };
        }
        case WLX_CMD_TEXT:          return (WLX_Rect){ c->data.text.x, c->data.text.y, 0.0f, 0.0f };
        case WLX_CMD_TEXTURE:       return c->data.texture.dst;
        case WLX_CMD_SCISSOR_BEGIN: return c->data.scissor_begin.rect;
        case WLX_CMD_SHADOW:        return c->data.shadow.rect;
        case WLX_CMD_GLOW:          return c->data.glow.rect;
        case WLX_CMD_GRADIENT_V:    return c->data.gradient_v.rect;
        case WLX_CMD_SCISSOR_END:
        case WLX_CMD_TYPE_COUNT:
            break;
    }
    return (WLX_Rect){ 0.0f, 0.0f, 0.0f, 0.0f };
}

static const char *wlx_frame_check_kind_name(int kind) {
    switch ((WLX_Cmd_Type)kind) {
        case WLX_CMD_RECT:               return "rect";
        case WLX_CMD_RECT_LINES:         return "rect outline";
        case WLX_CMD_RECT_ROUNDED:       return "rounded rect";
        case WLX_CMD_RECT_ROUNDED_LINES: return "rounded outline";
        case WLX_CMD_CIRCLE:             return "circle";
        case WLX_CMD_RING:               return "ring";
        case WLX_CMD_LINE:               return "line";
        case WLX_CMD_TEXT:               return "text";
        case WLX_CMD_TEXTURE:            return "texture";
        case WLX_CMD_SCISSOR_BEGIN:      return "scissor begin";
        case WLX_CMD_SCISSOR_END:        return "scissor end";
        case WLX_CMD_SHADOW:             return "shadow";
        case WLX_CMD_GLOW:               return "glow";
        case WLX_CMD_GRADIENT_V:         return "gradient";
        case WLX_CMD_TYPE_COUNT:         return "focus ring";
    }
    return "draw call";
}

// True the first time this place is reported on the context.
static bool wlx_frame_check_first_print(WLX_Frame_Check_Context *fc, const WLX_Frame_Check_Rec *r) {
    uint64_t key = wlx_digest_rect(
        wlx_digest_u64(WLX_FRAME_DIGEST_SEED, (uint64_t)(uint32_t)r->kind), r->where);
    for (int i = 0; i < fc->printed_count; i++) {
        if (fc->printed[i] == key) return false;
    }
    if (fc->printed_count == WLX_FRAME_CHECK_SITES_MAX) return false;
    fc->printed[fc->printed_count++] = key;
    return true;
}

// At wlx_end, before the frame's delay is settled: judge the frame, then
// make it the previous one.
static void wlx_frame_check_finish(WLX_Context *ctx, bool output_changed, bool input_active) {
    WLX_Frame_Check_Context *fc = wlx_frame_check_get(ctx);
    if (fc == NULL) return;

    // A resized window or a new content scale redraws by right: the window
    // event that brought it wakes a waiting loop.
    bool window_changed = ctx->rect.x != fc->root.x || ctx->rect.y != fc->root.y
        || ctx->rect.w != fc->root.w || ctx->rect.h != fc->root.h
        || ctx->content_scale != fc->scale;
    fc->root = ctx->rect;
    fc->scale = ctx->content_scale;

    // Nobody asked for this frame when the previous one left the delay
    // unset, or longer than the time that has passed since.
    bool unasked = fc->prev_delay < 0.0f
        || fc->prev_delay > ctx->frame_dt + WLX_FRAME_CHECK_SLACK;
    bool judged = ctx->frame_seen
        && !fc->dropped && !fc->prev_dropped && !window_changed;

    if (judged && output_changed && !input_active && unasked) {
        fc->reports++;
        size_t i = 0;
        while (i < fc->now_count && i < fc->prev_count
                && fc->now[i].digest == fc->prev[i].digest) i++;
        char line[WLX_DIAG_LINE_CAP];
        if (i < fc->now_count || i < fc->prev_count) {
            bool gone = i >= fc->now_count;
            const WLX_Frame_Check_Rec *r = gone ? &fc->prev[i] : &fc->now[i];
            if (wlx_frame_check_first_print(fc, r)) {
                snprintf(line, sizeof line,
                    "wollix frame check: a frame drew something new with no input and no frame "
                    "requested: draw call %u (%s) at %.0f,%.0f %.0fx%.0f %s. A timer or an "
                    "animation there needs wlx_request_frame or wlx_request_frame_after on "
                    "every frame it is pending.",
                    (unsigned)i, wlx_frame_check_kind_name(r->kind),
                    (double)r->where.x, (double)r->where.y, (double)r->where.w, (double)r->where.h,
                    gone ? "is gone" : (i >= fc->prev_count ? "is new" : "differs"));
                WLX_ERROR_PRINT(line);
            }
        } else {
            // Every draw call matches: what changed is how text is drawn.
            WLX_Frame_Check_Rec env = { 0, (int)WLX_CMD_TEXT, { 0.0f, 0.0f, 0.0f, 0.0f } };
            if (wlx_frame_check_first_print(fc, &env)) {
                snprintf(line, sizeof line,
                    "wollix frame check: the text style transform changed with no input and "
                    "no frame requested. Ask for a frame when it is set between frames.");
                WLX_ERROR_PRINT(line);
            }
        }
    }

    // This frame becomes the previous one.
    WLX_Frame_Check_Rec *recs = fc->prev;
    size_t cap = fc->prev_cap;
    fc->prev = fc->now;
    fc->prev_count = fc->now_count;
    fc->prev_cap = fc->now_cap;
    fc->now = recs;
    fc->now_count = 0;
    fc->now_cap = cap;
    fc->prev_dropped = fc->dropped;
}

static void wlx_frame_check_destroy(WLX_Context *ctx) {
    if (ctx->frame_check == NULL) return;
    wlx_free(ctx->frame_check->now);
    wlx_free(ctx->frame_check->prev);
    wlx_free(ctx->frame_check);
    ctx->frame_check = NULL;
}

#endif // WLX_FRAME_CHECK

// ============================================================================
// Implementation: option defaults as values
//
// One function per option struct returning its defaults macro's value, for
// callers that cannot use the macros (C++ and other languages).
// ============================================================================

WLXDEF WLX_Slot_Style_Opt wlx_slot_style_opt_defaults(void) { return wlx_default_slot_style_opt(); }
WLXDEF WLX_Slot_Rect_Opt wlx_slot_rect_opt_defaults(void) { return wlx_default_slot_rect_opt(); }
WLXDEF WLX_Grid_Opt wlx_grid_opt_defaults(void) { return wlx_default_grid_opt(); }
WLXDEF WLX_Grid_Auto_Opt wlx_grid_auto_opt_defaults(void) { return wlx_default_grid_auto_opt(); }
WLXDEF WLX_Layout_Opt wlx_layout_opt_defaults(void) { return wlx_default_layout_opt(); }
WLXDEF WLX_Overlay_Opt wlx_overlay_opt_defaults(void) { return wlx_default_overlay_opt(); }
WLXDEF WLX_Widget_Opt wlx_widget_opt_defaults(void) { return wlx_default_widget_opt(); }
WLXDEF WLX_Label_Opt wlx_label_opt_defaults(void) { return wlx_default_label_opt(); }
WLXDEF WLX_Button_Opt wlx_button_opt_defaults(void) { return wlx_default_button_opt(); }
WLXDEF WLX_Dropdown_Opt wlx_dropdown_opt_defaults(void) { return wlx_default_dropdown_opt(); }
WLXDEF WLX_Tooltip_Opt wlx_tooltip_opt_defaults(void) { return wlx_default_tooltip_opt(); }
WLXDEF WLX_Menu_Opt wlx_menu_opt_defaults(void) { return wlx_default_menu_opt(); }
WLXDEF WLX_Menu_Item_Opt wlx_menu_item_opt_defaults(void) { return wlx_default_menu_item_opt(); }
WLXDEF WLX_Menu_Button_Opt wlx_menu_button_opt_defaults(void) { return wlx_default_menu_button_opt(); }
WLXDEF WLX_Checkbox_Opt wlx_checkbox_opt_defaults(void) { return wlx_default_checkbox_opt(); }
WLXDEF WLX_Inputbox_Opt wlx_inputbox_opt_defaults(void) { return wlx_default_inputbox_opt(); }
WLXDEF WLX_Slider_Opt wlx_slider_opt_defaults(void) { return wlx_default_slider_opt(); }
WLXDEF WLX_Separator_Opt wlx_separator_opt_defaults(void) { return wlx_default_separator_opt(); }
WLXDEF WLX_Progress_Opt wlx_progress_opt_defaults(void) { return wlx_default_progress_opt(); }
WLXDEF WLX_Image_Opt wlx_image_opt_defaults(void) { return wlx_default_image_opt(); }
WLXDEF WLX_Toggle_Opt wlx_toggle_opt_defaults(void) { return wlx_default_toggle_opt(); }
WLXDEF WLX_Radio_Opt wlx_radio_opt_defaults(void) { return wlx_default_radio_opt(); }
WLXDEF WLX_Scroll_Panel_Opt wlx_scroll_panel_opt_defaults(void) { return wlx_default_scroll_panel_opt(); }
WLXDEF WLX_List_Clipper_Opt wlx_list_clipper_opt_defaults(void) { return wlx_default_list_clipper_opt(); }
WLXDEF WLX_Split_Opt wlx_split_opt_defaults(void) { return wlx_default_split_opt(); }
WLXDEF WLX_Split_Next_Opt wlx_split_next_opt_defaults(void) { return wlx_default_split_next_opt(); }
WLXDEF WLX_Panel_Opt wlx_panel_opt_defaults(void) { return wlx_default_panel_opt(); }

#endif // WOLLIX_IMPLEMENTATION_DONE
#endif // WOLLIX_IMPLEMENTATION
