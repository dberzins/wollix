// Copyright (c) 2026 Dainis Berzins
// Licensed under the MIT License. See LICENSE file for full text.
//
// wollix_editor.h - wlx_editor: a windowed text editor widget over a
// caller-owned flat buffer with an explicit length in/out. Companion
// header to wollix.h: it is not part of the core and the core never
// includes it; include it AFTER wollix.h in every translation unit that
// uses the editor. The declarations below are always visible; the
// implementation expands under WOLLIX_IMPLEMENTATION in the same
// translation unit as the core implementation and calls core internals
// directly, like the backend adapter headers do. Exactly one TU defines
// WOLLIX_IMPLEMENTATION and includes the core, any backend adapter, and
// then this header:
//
//     #define WOLLIX_IMPLEMENTATION
//     #include "wollix.h"
//     #include "wollix_raylib.h"   // any backend adapter, if used
//     #include "wollix_editor.h"
//
// Every other TU includes wollix.h and this header for the declarations
// and links against wlx_editor_impl.
#ifndef WOLLIX_EDITOR_H_
#define WOLLIX_EDITOR_H_

#ifndef WOLLIX_H_
#error "Include wollix.h before wollix_editor.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Where an editor's caret is and what it shows, reported through the
// out_view option. Offsets are byte offsets into the caller's buffer as the
// call returns it, this frame's edits included; they lie within *length, on
// a grapheme cluster boundary, and hold until the buffer next changes. Lines
// are hard lines, wrapped or not, counted from 0 (the gutter counts from 1).
typedef struct {
    size_t cursor;         // the caret: the selection's moving end
    size_t anchor;         // the selection's fixed end; equals cursor when empty
    size_t line;           // the caret's line
    size_t line_start;     // that line's first byte (cursor - line_start is the byte column)
    size_t line_count;     // lines in the document, never 0 once the editor laid
                           // out its text; 0 = it did not this frame (no room
                           // for text, or no memory), and the other fields are
                           // 0 too
    size_t first_visible;  // the first and the last line with a part inside
    size_t last_visible;   // the text area
} WLX_Editor_View;

// How a request brings its range into view, on each axis by itself. A range
// that shows whole on an axis does not move the view there; one larger than
// the text area shows from its start.
typedef enum {
    WLX_EDITOR_REVEAL_NONE = 0,  // leave the view alone
    WLX_EDITOR_REVEAL_NEAREST,   // scroll the least distance that shows it whole
    WLX_EDITOR_REVEAL_CENTER,    // centre it; sideways, go back to the line's start
                                 // where that shows it too
} WLX_Editor_Reveal;

// What an application asks of an editor, through the request option: set the
// selection, bring a range into view, or both ("go to"). The two are
// independent - select never scrolls, reveal never moves the caret - and
// neither changes the focus or needs it. Offsets refer to the buffer as it
// is passed to the call; one past the end reads as the end, one inside a
// grapheme cluster as the cluster's edge. The call applies the request in
// that frame and zeroes it, so set it once for each jump. A zeroed request
// asks for nothing. A reveal in an editor that cannot lay out its text (no
// room, no memory) waits in the request, moved along with the call's edits.
typedef struct {
    bool select;               // set the selection: cursor is the caret, equal
    size_t anchor, cursor;     // offsets an empty one. It applies before this
                               // frame's keys; no effect while an input method
                               // holds a composition
    WLX_Editor_Reveal reveal;  // bring [offset, offset_end) into view; it moves
    size_t offset;             // with this frame's edits, as its text does. An
    size_t offset_end;         // end at or before offset (0, say) = that one place
} WLX_Editor_Request;

// Editor widget: a windowed text editor over a caller-owned flat buffer
// with an explicit length in/out. The widget renders and edits only the
// visible window, so frame cost is O(viewport) regardless of the document
// size; geometry rests on a context-owned per-id line index, patched from
// each widget edit's span and rebuilt by a newline scan when the document
// changes under the widget. Non-wrapping by
// default (one visual line per hard line, horizontal scrolling); .wrap
// breaks hard lines into band-wide rows instead.
typedef struct {
    // Placement
    WLX_LAYOUT_SLOT_FIELDS;

    // Sizing
    WLX_WIDGET_SIZING_FIELDS;
    WLX_CONTENT_PADDING_FIELDS;

    // State
    WLX_WIDGET_STATE_FIELDS;

    // Typography (text is always top-left; align places the optional
    // leading label)
    WLX_TEXT_TYPOGRAPHY_FIELDS;

    // Wrapped mode: hard lines break into rows at the band width; the
    // horizontal scrollbar disappears (nothing overflows sideways) and
    // the vertical thumb maps hard lines - a documented approximation,
    // since exact wrapped height would cost O(document) to measure.
    // Vertical motion and hit-tests work in visual rows. A line of any
    // length shows whole; about every WLX_EDITOR_WRAP_PIECE_BYTES bytes of
    // a longer one a row can end early.
    WLX_TEXT_WRAP_FIELDS;

    // Styles
    WLX_TEXT_COLOR_FIELDS;
    WLX_BORDER_FIELDS;
    WLX_Color border_focus_color;  // [Z]
    WLX_Color cursor_color;  // [Z]
    WLX_Color selection_color;   // [Z] {0} -> theme->input.selection

    // Optional per-span colour (syntax highlighting): asked at draw time
    // for the visible records only, never retained; NULL = one colour.
    // The application owns the tokenizer and its state. A zero colour means
    // front_color; any other takes the widget's disabled shift and opacity
    // like front_color. Every byte of a visible row is asked about, from its
    // first. A span's end inside a grapheme cluster moves forward
    // to the cluster's end, so q->offset is always a cluster boundary and no
    // cluster draws in two colours.
    WLX_Text_Span_Color_Fn span_color;  // [Z]
    void *span_color_user;  // [Z]

    // Optional per-span background (search hits): asked like span_color and
    // independent of it, drawn under the selection and the text; NULL = none.
    // A zero or fully transparent colour paints nothing; any other takes the
    // disabled shift and the opacity. Only text is painted: no line break, no
    // empty line, no fill to the right edge. A span that covers part of a
    // grapheme cluster paints the whole cluster, so a hit inside one shows;
    // q->offset is where the last answer ended, which can be inside a cluster.
    // Text out of view is not asked about: a row's first offset can lie
    // anywhere in the row, in the middle of a hit too.
    WLX_Text_Span_Color_Fn span_back_color;  // [Z]
    void *span_back_color_user;  // [Z]

    // Optional out-param: receives this frame's focus state.
    bool *out_focused;  // [Z]

    // Optional out-param: receives the caret, the selection, the caret's
    // line, the line count and the visible lines (see WLX_Editor_View). Every
    // call writes it whole, a skipped widget's included.
    WLX_Editor_View *out_view;  // [Z]

    // Optional request, applied and zeroed by the call (see
    // WLX_Editor_Request). It waits, untouched, while the editor is not
    // called. Give each editor its own: one shared by two goes to whichever
    // is called first. One made without any input needs wlx_request_frame,
    // or a loop that rests between frames does not run the frame that
    // applies it.
    WLX_Editor_Request *request;  // [Z]

    // Read-only mode: focus, selection, and copy keep working; every
    // mutation is rejected.
    bool read_only;  // [literal]

    // Draw draggable scrollbars while the content overflows the band
    // (vertical: exact from the line count; horizontal: proportional to the
    // widest line seen so far).
    bool show_scrollbar;  // [literal]

    // Line-number gutter on the leading edge. Gutter presses never touch
    // caret, selection, or focus.
    bool line_numbers;  // [literal]

    // Tab-stop width in space-advance columns for rendering '\t'.
    int tab_columns;  // [0 unset]

    // External-mutation guard: bump after mutating the buffer outside the
    // widget (same length included); the widget rebuilds its line index when
    // the revision or the document length changes (its own edits patch the
    // index from their span instead).
    uint32_t revision;  // [literal]

    // Explicit string ID (NULL = auto from call-site)
    const char *id;  // [Z]
    bool from_defaults;  // true when built from the defaults (see SENTINEL.md)
} WLX_Editor_Opt;

// Columns per tab stop when .tab_columns is left at 0 or below: the
// defaults macro's value and the resolver's fallback.
#define WLX_EDITOR_DEFAULT_TAB_COLUMNS 4

#define wlx_default_editor_opt(...) \
    (WLX_Editor_Opt) { .from_defaults = true, \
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
        /* Styles */ \
        WLX_TEXT_COLOR_DEFAULTS, \
        WLX_BORDER_DEFAULTS, \
        .border_focus_color = {0}, \
        .cursor_color = {0}, \
        .selection_color = {0}, \
        .span_color = NULL, \
        .span_color_user = NULL, \
        .span_back_color = NULL, \
        .span_back_color_user = NULL, \
        .out_focused = NULL, \
        .out_view = NULL, \
        .request = NULL, \
        .read_only = false, \
        .show_scrollbar = true, \
        .line_numbers = false, \
        .tab_columns = WLX_EDITOR_DEFAULT_TAB_COLUMNS, \
        .revision = 0, \
        __VA_ARGS__ \
    }

// buffer/length contract: *length is the authoritative document length in
// and out (the buffer need not be NUL-terminated); buffer_cap bounds every
// insert. The widget maintains a trailing NUL opportunistically when the
// capacity allows. Returns true when the text changed this frame.
WLXDEF bool wlx_editor_impl(WLX_Context *ctx, const char *label, char *buffer, size_t buffer_cap,
    size_t *length, WLX_Editor_Opt opt, const char *file, int line);

// The editor's defaults by value, exactly as wlx_default_editor_opt installs
// them (the core's wlx_*_opt_defaults family).
WLXDEF WLX_Editor_Opt wlx_editor_opt_defaults(void);
#define wlx_editor(ctx, label, buffer, buffer_cap, length, ...) \
    wlx_editor_impl((ctx), (label), (buffer), (buffer_cap), (length), \
        wlx_default_editor_opt(__VA_ARGS__), __FILE__, __LINE__)

#ifdef __cplusplus
} // extern "C"
#endif

#ifdef WOLLIX_IMPLEMENTATION

// ============================================================================
// Editor widget: windowed view over a caller-owned flat buffer
//
// A document-scale text editor over the core's text pipeline;
// docs/EDITOR_MODEL.md explains the model.
//
// One frame of wlx_editor_impl, stage by stage:
//   1. options and edits   wlx_resolve_opt_editor; wlx_editor_request_take;
//                          wlx_editor_edit_stage (a requested selection,
//                          then keys, typing, undo, composition), before
//                          any geometry, against the pre-edit line index
//   2. sync                wlx_editor_index_sync, wlx_editor_resolve_band,
//                          wlx_editor_geom_env_sync
//   3. scroll              wlx_editor_scroll_limits, wlx_editor_scroll_resolve
//   4. pointer             wlx_editor_caret_input
//   5. reveal              wlx_editor_reveal_linear / _wrapped: the caret
//                          after it moved, or a request's range
//   6. window build        wlx_editor_window_build_linear / _wrapped;
//                          wlx_editor_settle, which places a reveal again
//                          when the build changed what it was placed on;
//                          wlx_editor_report_view
//   7. draw                wlx_editor_draw_backgrounds, the selection
//                          (wlx_text_draw_range),
//                          wlx_editor_draw_preedit, wlx_editor_draw_window,
//                          wlx_editor_draw_gutter,
//                          wlx_editor_draw_carets_and_bars
//
// Two scroll spaces. The anchor is the scroll state: a line and a fraction
// of it, plus a row within the line when wrapped (and, in a long line, the
// piece the row is in), so it holds at any document height. The scrollbars,
// the wheel and the range limits work in pseudo pixels: the anchor as if
// nothing wrapped, times the line height. wlx_editor_pseudo_scroll and
// wlx_editor_anchor_set_scroll_y convert between the two.
//
// The two modes:
//                  unwrapped                    wrapped
//   anchor         (first_line, y_frac)         (first_line, first_piece,
//                                               first_row, y_frac)
//   horizontal     scroll_x over a windowed     none
//                  measure origin
//   reveal         wlx_editor_reveal_linear     wlx_editor_reveal_wrapped
//   window build   wlx_editor_window_build_     wlx_editor_window_build_
//                  linear                       wrapped
//   bottom clamp   the scroll limit             the bottom anchor, filled
//                                               backward from the last row
//
// The anchor rule: every gesture writes its scroll motion into the anchor
// at its own site - pixel motion through wlx_editor_anchor_set_scroll_y,
// wrapped row motion through wlx_editor_anchor_scroll_rows. Placements
// write the anchor whole: both reveals, the thumb's track-end
// anchor and the two anchor clamps (the unwrapped bottom, the wrapped
// line and row). The wrapped window build's bottom clamp is the one write
// made mid-build.
// ============================================================================

// ----------------------------------------------------------------------------
// State, constants and frame types
//
// The record an editor keeps between frames, its limits and tolerances, and
// the band, frame and scroll records the stages pass along.
// ----------------------------------------------------------------------------

// Persistent editor widget state. POD; the zero value is the default state.
typedef struct {
    WLX_Text_Edit_State caret;
    // Scroll anchor: index of the first (possibly partially) visible document
    // line, plus the fraction of that line already scrolled off the top. The
    // pair is resolution-independent: pixel scroll = (first_line + y_frac) *
    // line_h at whatever line height the current style measures.
    size_t first_line;
    float y_frac;
    // Horizontal scroll in pixels, and the widest measured line seen so far
    // (sticky across frames): the horizontal bar range is proportional to
    // this approximation rather than an exact document-wide maximum, which
    // would cost O(document) to know. On lines re-entered at a deep measure
    // origin the width is the origin's estimated-absolute x plus the
    // measured window - the same documented approximation class.
    float scroll_x;
    float max_line_w;
    // Horizontal scrollbar thumb drag gesture. Its frozen_range is the
    // content width at drag start: the live range's reach floor follows
    // scroll_x - the drag's own output - so a held thumb mapped through
    // the live range re-maps to a new scroll_x every frame and the view
    // creeps or oscillates near a long line's end.
    WLX_Thumb_Drag hbar;
    // True while a visible line was width-truncated by the window build (its
    // true width is unknown): the horizontal scroll limit stays open one
    // band past the current reach. Only the limit follows this flag - the
    // thumb range never does, so the thumb cannot snap when the flag flips.
    // Budget-capped lines freeze instead.
    bool h_reach_open;
    // Right edge of the line-number gutter of the previous frame (0 = no
    // gutter): shapes the interaction rect so gutter presses never focus.
    float gutter_end_x;
    // Line-index guard snapshot: the index rebuilds when the document length
    // or the caller's revision changes without a widget edit explaining it
    // (plus a sampled hard-line-start probe as backstop for in-place
    // mutations); a widget edit patches it from the edit span instead.
    // index_seen says the index is whole: an update that ran out of memory
    // clears it, and the next frame scans again.
    bool index_seen;
    size_t guard_length;
    uint32_t guard_revision;
    // Wrapped mode: the piece of the anchor line at the window top (see
    // WLX_Editor_Piece; 0 in a line of one piece) and the row of that piece,
    // both 0 outside wrap mode. The piece is kept by its number, not its
    // place: an edit further up in the line moves a piece's start by a word,
    // and a place would then lie in the piece before. Both are clamped
    // against the line's current pieces and rows on every use - the text,
    // the band width and the font may change between frames. The
    // previous frame's mode detects wrap toggles: entering wrap resets
    // scroll_x, leaving zeroes both, either drops the sticky column
    // (its x is row-relative under wrap, line-relative otherwise).
    size_t first_piece;
    size_t first_row;
    bool last_wrap;
    // Wrapped bottom anchor: the (line, piece, row, y_frac) that bottom-aligns
    // the document's last row against the band, cached across frames.
    // It ends the vertical thumb's range (its pseudo scroll) and lands
    // the window build's structural bottom clamp. Stored end-relative so
    // edits and line-count changes before the anchor line keep it valid
    // (the start byte shifts with them); an edit reaching the anchor
    // line, a measurement-environment change (band width, font, line
    // height), or a change in the band's height invalidates it, and the
    // next use walks at most a band of hard lines backward from the
    // document end.
    bool bottom_valid;
    float bottom_band_h;          // the band height it was filled for
    size_t bottom_lines_from_end; // line_count - 1 - anchor line
    size_t bottom_piece;          // anchor piece of that line
    size_t bottom_row;            // anchor row within that piece
    size_t bottom_rows;           // that piece's row count
    float bottom_y_frac;
    size_t bottom_start_off;      // anchor line's start byte, edit-shifted
    // Whether the rows of a wrapped document at its top overflow the band: the
    // vertical bar's question, kept across frames because answering it lays
    // the visible text out at the width without the bar. It
    // holds for the document, the measurement environment at that width, and
    // the band's height it was worked out for.
    bool overflow_valid;
    bool overflow;
    float overflow_band_h;
    WLX_Text_Geom_Env overflow_env;
    // The line count and the band's height the question was last asked
    // with: a view scrolled then still overflows unless the document lost
    // lines, the band grew taller, or the document changed under the widget
    // since (which sets the height to 0, for nothing seen).
    size_t overflow_seen_lines;
    float overflow_seen_band_h;
} WLX_Editor_State;

// No-wrap reach horizon, in band widths: the editor's scroll limit and
// build width extend to scroll_x plus this many bands, so measurement
// leads the view by one band past its right edge.
#define WLX_EDITOR_MEASURE_LOOKAHEAD_BANDS 2.0f

// Overscan line records built beyond the visible band so lines partially
// revealed at the bottom edge are already positioned.
#ifndef WLX_EDITOR_OVERSCAN_LINES
#define WLX_EDITOR_OVERSCAN_LINES 2
#endif

// How much of a wrapped line is laid out at a time. Where a row breaks depends
// on every row before it, so a place in a line is found by laying the line out
// from a start; a line longer than this has several, at distances the text
// alone fixes. Larger costs more for a first look, a jump and an edit, smaller
// shows more rows that end early.
#ifndef WLX_EDITOR_WRAP_PIECE_BYTES
#define WLX_EDITOR_WRAP_PIECE_BYTES 3072
#endif
// How far back from that distance a space is looked for to start after.
#define WLX_EDITOR_WRAP_PIECE_BACKSCAN 128
#if WLX_EDITOR_WRAP_PIECE_BYTES <= WLX_EDITOR_WRAP_PIECE_BACKSCAN
#error "WLX_EDITOR_WRAP_PIECE_BYTES must be larger than 128"
#endif

// Half-pixel tolerance for the row-boundary comparisons (the reveals, the
// wrapped bottom clamp, the track-end drag): row geometry accumulates
// through float fractions, so exact comparisons would flicker at
// boundaries.
static const float WLX_EDITOR_ROW_EPSILON = 0.5f;
// Caret-follow far-jump slack in rows past the band: a caret within this
// many rows below the window still walks the row counts; anything farther
// re-anchors through the backward fill.
static const size_t WLX_EDITOR_FAR_JUMP_SLACK_ROWS = 2;
// Fraction of the last row a track-end drag anchors past, so the window
// build's structural bottom clamp lands the exact bottom anchor.
static const float WLX_EDITOR_BOTTOM_ANCHOR_ROW_FRAC = 0.9f;

// Per-frame text-band geometry: the band derivation from the field
// interior, the line-number gutter strip, the scrollbar strips, and the
// tracks, resolved in one deterministic pass.
typedef struct {
    WLX_Rect band;        // text band after the gutter and scrollbar strips
    WLX_Rect gutter_rect; // gutter strip (zero when absent); height = band.h
    float    gutter_w;
    float    gutter_pad;
    float    sb_w;
    WLX_Rect sb_track;
    WLX_Rect hb_track;
    bool     sb_visible;
    bool     hb_visible;
    bool     wrap_overflow;
    // Band height before the horizontal strip: the window build sizes
    // itself from it (see the comment at the strip decision).
    float    win_band_h;
} WLX_Editor_Band;

// How the editor lays its lines out this frame, decided once from the
// wrap option and whether rows can be built:
//   LINEAR  - no wrap: one row per hard line, scrolled horizontally;
//   WRAPPED - wrap, with a line index, lines and a line height to build
//             rows from;
//   NONE    - wrap was asked for, with nothing to build rows from: no
//             rows and no horizontal scroll.
typedef enum {
    WLX_EDITOR_MODE_NONE,
    WLX_EDITOR_MODE_LINEAR,
    WLX_EDITOR_MODE_WRAPPED,
} WLX_Editor_Mode;

// The editor frame: the read-mostly per-frame values every downstream
// phase consumes, built once the edit, index-rebuild, and band-resolve
// stages have fixed them (edits mutate the buffer before any geometry,
// the index rebuild follows the edit, the band needs the rebuilt index,
// and the wrap inputs need the final band width - so the frame cannot
// exist earlier; the prologue keeps its explicit staged dataflow).
// Field writers after construction: content_h is finalized by the
// scroll-limits phase (wrapped: the bottom anchor's pseudo scroll plus
// the band); eb gains the horizontal bar's strip in wlx_editor_settle,
// after the build that found the bar due, and laid_out falls when that
// leaves no room; state is the pointee the phases mutate under their own
// rules - draw phases must treat it as read-only. wrap_inputs is
// read-only throughout (the window build walks its own copy). Everything
// else is frozen.
typedef struct WLX_Editor_Call {
    WLX_Context *ctx;
    const WLX_Editor_Opt *opt;
    WLX_Editor_State *state;
    const WLX_Line_Index *idx;
    WLX_Text_Geom_Store *geom;
    const char *doc;
    size_t doc_len;
    WLX_Text_Style ts;
    float line_h;
    float tab_advance;
    WLX_Text_Measure_Args margs;   // ctx, doc, doc_len, ts, tab_advance; line_h 0 (the x walks)
    WLX_Rect input_rect;
    WLX_Interaction inter;
    WLX_Editor_Band eb;
    const WLX_Text_Build_Inputs *wrap_inputs; // frame-stack wrap inputs; meaningful when WRAPPED
    WLX_Editor_Request request;    // the caller's, taken and zeroed before the edits
    bool laid_out;                 // a whole line index, and room for text on both axes
    WLX_Editor_Mode mode;
    size_t line_count;
    float content_h;
} WLX_Editor_Call;

// The frame's scroll transition: derived by the scroll-limits phase,
// mutated by the wheel and thumb gestures, mouse auto-scroll, the linear
// reveal, and the wrapped build's bottom clamp. scroll_y is a derived view
// of the anchor: every gesture that moves it decomposes back into the
// anchor at its own site (wlx_editor_anchor_set_scroll_y), and the linear
// reveal derives it from the anchor it placed, so the anchor stays the one
// authoritative scroll state. Passed explicitly beside the frame - never
// inside it - so each phase's writer set stays visible in its signature.
// anchor_rows is consumed by the derive and the wheel; it is not refreshed
// by later anchor writers and must not be read after the scroll-resolve
// phase.
typedef struct WLX_Editor_Scroll {
    float scroll_y;        // frame-local pixel scroll (pseudo-pixels wrapped)
    float max_scroll_y;
    float max_scroll_x;
    float h_content_w;     // horizontal thumb mapping range
    size_t anchor_rows;    // the anchor line's current row count (wrapped)
} WLX_Editor_Scroll;

// What the frame brings into view: the caret after it moved (a place, end
// equal to start), or a request's range. Offsets are the edited document's.
typedef struct {
    bool active;
    bool center;
    size_t start, end;
} WLX_Editor_Target;

// ----------------------------------------------------------------------------
// Line index
//
// Every hard line start, per widget id: fetch, growth, the newline scan,
// rebuild, patch, and the guard probe that catches outside edits.
// ----------------------------------------------------------------------------

// Find or create the line index for a widget id. Returns NULL only on
// allocation failure.
static WLX_Line_Index *wlx_editor_index_get(WLX_Context *ctx, WLX_Id id) {
    WLX_Editor_Line_Index_Cache *cache = &ctx->editor_indices;
    WLX_Line_Index *retired = NULL;
    for (size_t i = 0; i < cache->count; i++) {
        if (cache->items[i].id == id) return &cache->items[i];
        if (cache->items[i].id == 0 && retired == NULL) retired = &cache->items[i];
    }
    if (retired != NULL) {
        retired->id = id;   // zeroed when it was retired
        return retired;
    }
    if (cache->count == cache->capacity) {
        size_t new_cap = cache->capacity == 0 ? 4 : cache->capacity * 2;
        WLX_Line_Index *grown = (WLX_Line_Index *)wlx_realloc(
            cache->items, new_cap * sizeof(WLX_Line_Index));
        if (grown == NULL) return NULL;
        cache->items = grown;
        cache->capacity = new_cap;
    }
    WLX_Line_Index *idx = &cache->items[cache->count++];
    wlx_zero_struct(*idx);
    idx->id = id;
    return idx;
}

// Make room for need entries, growing the array geometrically. Returns
// false on allocation failure (the caller abandons the rebuild or the
// patch).
static bool wlx_editor_index_reserve(WLX_Line_Index *idx, size_t need) {
    if (need <= idx->cap) return true;
    size_t new_cap = wlx_grow_cap(idx->cap, 64, need, "size_t overflow in wlx_editor_index_reserve");
    WLX_HARD_ASSERT(new_cap <= SIZE_MAX / sizeof(size_t), "editor index size overflow");
    size_t *grown = (size_t *)wlx_realloc(idx->offsets, new_cap * sizeof(size_t));
    if (grown == NULL) return false;
    idx->offsets = grown;
    idx->cap = new_cap;
    return true;
}

// Append one hard-line-start offset to the index. Returns false on
// allocation failure (the caller abandons the rebuild).
static bool wlx_editor_index_push(WLX_Line_Index *idx, size_t offset) {
    if (!wlx_editor_index_reserve(idx, idx->count + 1)) return false;
    idx->offsets[idx->count++] = offset;
    return true;
}

// Word-at-a-time scan to the next separator candidate byte ('\n' or '\r' -
// exactly the bytes the shared newline predicate recognizes). Returns NULL
// when the range has none. Byte-order independent: each XOR-fold tests
// every byte lane for zero symmetrically, so the hit mask needs no
// endian-specific extraction (the per-byte re-scan finds the position).
static inline const char *wlx_editor_scan_newline(const char *p, const char *end) {
    while (p + 8 <= end) {
        uint64_t w;
        memcpy(&w, p, 8);
        uint64_t lf = w ^ 0x0A0A0A0A0A0A0A0AULL;
        uint64_t cr = w ^ 0x0D0D0D0D0D0D0D0DULL;
        uint64_t hit = ((lf - 0x0101010101010101ULL) & ~lf & 0x8080808080808080ULL)
                     | ((cr - 0x0101010101010101ULL) & ~cr & 0x8080808080808080ULL);
        if (hit != 0) {
            for (int i = 0; i < 8; i++) {
                if (p[i] == '\n' || p[i] == '\r') return p + i;
            }
        }
        p += 8;
    }
    while (p < end) {
        if (*p == '\n' || *p == '\r') return p;
        p++;
    }
    return NULL;
}

// Rebuild the hard-line-start index with one newline scan: the first
// frame, an external mutation, and a patch that refused take this path; a
// widget edit patches the index instead (wlx_editor_index_patch). The word
// scan only locates candidate bytes; wlx_text_newline_at resolves the
// separator itself (CRLF is one separator), so the scan and the line build
// can never disagree about where lines start.
static bool wlx_editor_index_rebuild(WLX_Line_Index *idx, const char *text, size_t length) {
    idx->count = 0;
    idx->rebuilds++;
    if (!wlx_editor_index_push(idx, 0)) return false;
    if (text == NULL || length == 0) return true;

    const char *end = text + length;
    const char *p = text;
    while (p < end) {
        const char *sep = wlx_editor_scan_newline(p, end);
        if (sep == NULL) break;

        size_t sep_end = 0;
        wlx_text_newline_at(text, length, (size_t)(sep - text), &sep_end);
        if (!wlx_editor_index_push(idx, sep_end)) return false;
        p = text + sep_end;
    }
    return true;
}

// Separator ends of the new text in [lo, hi), each below limit, written to
// out when out is non-NULL; returns how many. The one walk the patch runs
// twice (count, then place), on the rebuild's scan and grammar.
static size_t wlx_editor_index_scan(const char *text, size_t length, size_t lo, size_t hi,
    size_t limit, size_t *out)
{
    size_t n = 0;
    const char *p = text + lo;
    const char *end = text + hi;
    while (p < end) {
        const char *sep = wlx_editor_scan_newline(p, end);
        if (sep == NULL) break;
        size_t sep_end = 0;
        wlx_text_newline_at(text, length, (size_t)(sep - text), &sep_end);
        if (sep_end >= limit) break;
        if (out != NULL) out[n] = sep_end;
        n++;
        p = text + sep_end;
    }
    return n;
}

// Patch the index for one widget-applied edit: the pre-edit bytes
// [start, old_end) became [start, new_end) in text, whose post-edit
// length is length. The result equals a rebuild of text (a standing test
// contract). A separator's classification depends on at most the byte
// after it, so an entry (a separator end) below start cannot change and
// keeps; an entry at start may be a lone CR joined by a new LF and an
// entry at old_end + 1 the LF at old_end joined by a new CR, so entries in
// [start, old_end + 1] drop and are re-derived from the new bytes
// [start - 1, new_end + 1) with the rebuild's own scan and grammar; entries
// at or past old_end + 2 are untouched and shift by the delta. A
// re-derived separator whose end reaches the first shifted entry is that
// entry (a CR at new_end whose LF follows) and is not placed twice.
// Cost: the rescan is O(span bytes), the shift O(entries after the edit).
// Returns false when the patch cannot apply (a precondition or an
// allocation failure) with the index untouched; the caller rebuilds.
static bool wlx_editor_index_patch(WLX_Line_Index *idx, const char *text, size_t length,
    size_t start, size_t old_end, size_t new_end)
{
    if (idx->count == 0 || text == NULL || old_end < start || new_end < start
        || new_end > length) return false;
    size_t old_len = length - (new_end - start) + (old_end - start);
    if (old_end > old_len) return false;

    // Entries below start keep; offsets[0] == 0 always stays.
    size_t keep;
    {
        size_t lo = 1, hi = idx->count;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            if (idx->offsets[mid] < start) lo = mid + 1; else hi = mid;
        }
        keep = lo;
    }
    // Entries at or past old_end + 2 shift by the delta.
    size_t first_after;
    {
        size_t lo = keep, hi = idx->count;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            if (idx->offsets[mid] < old_end + 2) lo = mid + 1; else hi = mid;
        }
        first_after = lo;
    }
    size_t after = idx->count - first_after;
    size_t limit = after > 0 ? idx->offsets[first_after] - old_end + new_end : SIZE_MAX;

    // Re-derive the dirty bytes of the new text: count, make room, move
    // and shift the tail in one pass, place.
    size_t scan_lo = start > 0 ? start - 1 : 0;
    size_t scan_hi = new_end + 1 < length ? new_end + 1 : length;
    size_t m = wlx_editor_index_scan(text, length, scan_lo, scan_hi, limit, NULL);
    if (!wlx_editor_index_reserve(idx, keep + m + after)) return false;
    size_t dst = keep + m;
    if (dst < first_after) {
        for (size_t i = 0; i < after; i++)
            idx->offsets[dst + i] = idx->offsets[first_after + i] - old_end + new_end;
    } else if (dst > first_after) {
        for (size_t i = after; i > 0; i--)
            idx->offsets[dst + i - 1] = idx->offsets[first_after + i - 1] - old_end + new_end;
    } else if (new_end != old_end) {
        for (size_t i = 0; i < after; i++)
            idx->offsets[dst + i] = idx->offsets[dst + i] - old_end + new_end;
    }
    (void)wlx_editor_index_scan(text, length, scan_lo, scan_hi, limit, idx->offsets + keep);
    idx->count = keep + m + after;
    idx->patches++;
    return true;
}

// Cheap staleness backstop behind the length/revision guard: sampled indexed
// offsets must still be hard line starts of the current buffer. Catches
// in-place mutations that keep both the length and the revision.
static bool wlx_editor_index_probe_ok(const WLX_Line_Index *idx, const char *text, size_t length) {
    if (idx->count == 0) return false;
    size_t mid = idx->offsets[idx->count / 2];
    if (mid > length || !wlx_text_hard_line_start_at(text, length, mid)) return false;
    size_t last = idx->offsets[idx->count - 1];
    return last <= length && wlx_text_hard_line_start_at(text, length, last);
}

// ----------------------------------------------------------------------------
// Records and wrapped rows
//
// A record's reach, text end, caret x and hit offset, and the wrapped rows: the
// build inputs, the pieces the rows are laid out in, the row iterator and
// counts, anchor steps, the backward fill, and the caret row and hit within
// rows.
// ----------------------------------------------------------------------------

// A window record leaves the horizontal reach open when bytes exist between
// its visible end and its separator (or end-of-text): the line continues
// past the build width and its true width is unknown until scrolled to.
// The unit budget does not close the reach - a budget-capped record
// re-enters at a deeper measure origin as the view approaches, so every
// byte of the line stays reachable.
static bool wlx_editor_record_reach_open(const WLX_Text_Line_Record *line) {
    size_t tail_end = line->ended_by_newline ? line->separator_start : line->source_end;
    return tail_end > line->visible_end;
}

// End of a line's text before its newline separator (the caret's END target).
static size_t wlx_editor_line_text_end(const char *doc, size_t len,
    const WLX_Line_Index *idx, size_t line) {
    if (line + 1 >= idx->count) return len;
    size_t next = idx->offsets[line + 1];
    size_t sep_start = 0;
    if (wlx_text_separator_before(doc, len, next, &sep_start)) return sep_start;
    return next;
}

// Caret x in line-content space (pixels from the line start, tab
// stops applied) for one document line. A no-wrap retained entry
// answers through wlx_text_geom_x_at: anchor true is the anchored-
// consumer mode (motion, caret-follow - may move the measure origin
// to reach any byte, on the origin's estimated-absolute x where the
// line start is unmeasurably far), anchor false the passive mode (the
// per-frame caret draw - never moves a settled origin; 0 behind it
// and the coverage edge past it cull against the band). Without a
// store, or when the entry cannot answer, the fallback measures a
// budget-bounded prefix from the line start. The full policy is the
// decision table at wlx_text_geom_x_at.
static float wlx_editor_caret_x(const WLX_Text_Measure_Args *m, WLX_Text_Geom_Store *geom,
    size_t line_next, size_t line_start, size_t caret, WLX_Text_X_Policy policy) {
    if (caret <= line_start) return 0.0f;
    if (geom != NULL && !geom->env.wrap && line_next > line_start && line_next <= m->length) {
        WLX_Text_Geom_Entry *e = wlx_text_geom_acquire(geom, line_start, line_next);
        if (e != NULL) {
            // A store extension fills heights at the store's line height.
            WLX_Text_Measure_Args margs = *m;
            margs.line_h = geom->env.line_h;
            float x = 0.0f;
            if (wlx_text_geom_x_at(&margs, geom, e, caret - line_start, policy, &x))
                return x;
        }
    }
    size_t end = line_start;
    (void)wlx_text_units_between(m->text, m->length, line_start, caret,
        (size_t)WLX_TEXT_LINE_MAX_UNITS, &end);
    float w = 0.0f, h = 0.0f;
    if (!wlx_text_measure_prefix_tabs(m, line_start, end, &w, &h)) w = 0.0f;
    return w;
}

// Nearest caret offset at a content-space x within one line record
// (x measured from the record start, tab stops applied), by the
// midpoint rule. A retained entry answers through
// wlx_text_geom_offset_at_x over stored advances - the record's start
// (line start unwrapped, row start wrapped) matches the entry's
// advance frame by construction; any boundary miss falls back to the
// per-unit measuring walk below.
static size_t wlx_editor_offset_in_record(const WLX_Text_Measure_Args *m,
    WLX_Text_Geom_Store *geom, const WLX_Text_Line_Record *line, float content_x)
{
    if (m->text == NULL || m->length == 0) return 0;
    if (line->empty_visual) return line->cursor_start;

    if (geom != NULL) {
        WLX_Text_Geom_Entry *e = wlx_text_geom_of_record(geom, line);
        if (e != NULL) {
            size_t off = 0;
            if (wlx_text_geom_offset_at_x(e, line->visible_start,
                    line->visible_end, content_x, &off))
                return off;
        }
    }

    return wlx_text_record_offset_at_x(m, line, 0.0f, content_x);
}

// Nearest caret offset at a content-space x on one document line, resolved
// through a single on-demand line record (window-independent, so motion and
// hit-tests work on lines outside the built window too). view_w > 0 lets
// the record re-enter a budget-deep line at an origin near the target x
// (a pseudo-view centered on it - a target inside the built window then
// resolves through the window's own settled origin); the hit x maps into
// the record's origin-relative frame before the midpoint walk.
static size_t wlx_editor_offset_at_x(const WLX_Text_Measure_Args *m, float line_h,
    const WLX_Line_Index *idx, WLX_Text_Geom_Store *geom, size_t line,
    float virtual_w, float view_w, float content_x) {
    WLX_Context *ctx = m->ctx;
    const char *doc = m->text;
    size_t len = m->length;
    WLX_Text_Style ts = m->style;
    float tab_advance = m->tab_advance;
    if (idx == NULL || idx->count == 0) return 0;
    if (line >= idx->count) line = idx->count - 1;
    if (geom != NULL && geom->env.wrap) geom = NULL; // linear lookups only

    float view_x = view_w > 0.0f
        ? content_x - view_w * WLX_TEXT_GEOM_ORIGIN_VIEW_SLACK : 0.0f;
    if (view_x < 0.0f) view_x = 0.0f;
    if (virtual_w < view_x + view_w) virtual_w = view_x + view_w;

    size_t line_next = wlx_line_index_next(idx, line, len);
    WLX_Text_Line_Record rec;
    WLX_Text_Build_Inputs inputs = {
        .ctx = ctx,
        .text = doc,
        .length = len,
        .style = ts,
        .rect = { 0, 0, virtual_w, line_h },
        .mode = WLX_TEXT_BUILD_EDITOR_LINE,
        .line_h = line_h,
        .text_unit_cap = WLX_TEXT_LINE_MAX_UNITS,
        .tab_advance = tab_advance,
        .known_line_next = line_next,
        .geom = geom,
        .view_x = view_x,
        .view_w = view_w,
    };
    WLX_Text_Build_Cursor cursor = { .text_unit_count = 0 };
    size_t n = wlx_text_build_lines_from(&inputs, &cursor, idx->offsets[line], &rec, 1);
    if (n == 0) return idx->offsets[line];
    if (geom != NULL && rec.visible_start > rec.source_start) {
        WLX_Text_Geom_Entry *e = wlx_text_geom_find(geom, rec.source_start, line_next);
        if (e != NULL && rec.visible_start == wlx_text_geom_origin_abs(e)) {
            content_x -= e->origin_x;
            if (content_x < 0.0f) content_x = 0.0f;
        }
    }
    return wlx_editor_offset_in_record(m, geom, &rec, content_x);
}

// Build inputs for wrapped editor geometry: band-width rows and tab stops
// over the whole document; wlx_editor_piece_inputs narrows them to the piece
// being built. One constructor keeps every consumer (window build,
// row counting, anchor stepping, caret geometry) wrapping identically.
static WLX_Text_Build_Inputs wlx_editor_wrap_build_inputs(WLX_Context *ctx, const char *doc,
    size_t len, WLX_Text_Style ts, float band_w, float line_h, float tab_advance)
{
    return (WLX_Text_Build_Inputs){
        .ctx = ctx,
        .text = doc,
        .length = len,
        .style = ts,
        .rect = { 0, 0, band_w > 1.0f ? band_w : 1.0f, 0 },
        .mode = WLX_TEXT_BUILD_EDITOR_WRAP, // strict: the caret always stands inside the band
        .line_h = line_h,
        .tab_advance = tab_advance,
    };
}

// A piece: what the wrapped layout lays out on its own, [start, end) of one
// hard line. Every row belongs to one piece, and rows are counted from their
// piece's start. A line of up to WLX_EDITOR_WRAP_PIECE_BYTES is one piece, its
// separator included; a document that ends with a separator has an empty last
// one. A longer line is cut into several:
//
//   line start      k * WLX_EDITOR_WRAP_PIECE_BYTES      the next piece's
//   |                                |                         |
//   some words of a long line and so on until the line ends with a newline
//   [ piece 0                    ][ piece 1                  ][ piece 2     ]
//                                ^ just after the last space in the 128 bytes
//                                  before that distance, or at the start of
//                                  the character there when there is none
//
// So a piece's start is found from the text around one distance, without
// laying anything out, and it is the same at every width. The cut is a soft
// break like the others; the row before it can end early.
typedef struct {
    size_t line;    // the hard line it belongs to
    size_t number;  // its place among the line's pieces
    size_t start;
    size_t end;     // where the next piece starts (the text length for the last)
} WLX_Editor_Piece;

// Where piece k of the line at line_start starts. k pieces' length has to lie
// before the end of the line's text.
static size_t wlx_editor_piece_start(const WLX_Text_Build_Inputs *inputs,
    size_t line_start, size_t k)
{
    if (k == 0) return line_start;
    size_t target = line_start + k * (size_t)WLX_EDITOR_WRAP_PIECE_BYTES;
    for (size_t at = target; at > target - WLX_EDITOR_WRAP_PIECE_BACKSCAN; at--) {
        if (wlx_text_wrap_ws_at(inputs->text, inputs->length, at - 1)
            && wlx_text_unit_boundary(inputs->text, inputs->length, at)) return at;
    }
    size_t at = wlx_text_normalize_cursor_offset(inputs->text, inputs->length, target);
    return at > line_start ? at : line_start;
}

// The number of the piece that starts at start. Starts inside one character
// longer than a piece are one start, and one piece: it has the lowest number.
static size_t wlx_editor_piece_number(const WLX_Text_Build_Inputs *inputs,
    size_t line_start, size_t start)
{
    size_t k = (start - line_start + (size_t)WLX_EDITOR_WRAP_PIECE_BYTES - 1)
        / (size_t)WLX_EDITOR_WRAP_PIECE_BYTES;
    return wlx_editor_piece_start(inputs, line_start, k) < start ? k + 1 : k;
}

// Piece `number` of one line of the index, the line's last piece when it has
// fewer.
static WLX_Editor_Piece wlx_editor_piece_at(const WLX_Text_Build_Inputs *inputs,
    const WLX_Line_Index *idx, size_t line, size_t number)
{
    size_t line_start = idx->offsets[line];
    WLX_Editor_Piece p = {
        .line = line,
        .number = 0,
        .start = line_start,
        .end = wlx_line_index_next(idx, line, inputs->length),
    };
    if (p.end - line_start <= (size_t)WLX_EDITOR_WRAP_PIECE_BYTES) return p;
    size_t text_end = wlx_editor_line_text_end(inputs->text, inputs->length, idx, line);
    if (text_end - line_start <= (size_t)WLX_EDITOR_WRAP_PIECE_BYTES) return p;

    size_t last = (text_end - line_start - 1) / (size_t)WLX_EDITOR_WRAP_PIECE_BYTES;
    p.start = wlx_editor_piece_start(inputs, line_start, number < last ? number : last);
    p.number = wlx_editor_piece_number(inputs, line_start, p.start);
    size_t k = p.number + 1;
    size_t next = k <= last ? wlx_editor_piece_start(inputs, line_start, k) : p.end;
    if (next == p.start) {
        // One character longer than a piece: the next one starts past it.
        size_t past = wlx_text_unit_next(inputs->text, inputs->length, p.start);
        k = (past - line_start + (size_t)WLX_EDITOR_WRAP_PIECE_BYTES - 1)
            / (size_t)WLX_EDITOR_WRAP_PIECE_BYTES;
        next = k <= last ? wlx_editor_piece_start(inputs, line_start, k) : p.end;
    }
    p.end = next;
    return p;
}

// Moves to the piece after or before; false, and no move, at the document's end
// or start.
static bool wlx_editor_piece_next(const WLX_Text_Build_Inputs *inputs,
    const WLX_Line_Index *idx, WLX_Editor_Piece *p)
{
    if (p->end < wlx_line_index_next(idx, p->line, inputs->length)) {
        *p = wlx_editor_piece_at(inputs, idx, p->line,
            wlx_editor_piece_number(inputs, idx->offsets[p->line], p->end));
        return true;
    }
    if (p->line + 1 >= idx->count) return false;
    *p = wlx_editor_piece_at(inputs, idx, p->line + 1, 0);
    return true;
}

static bool wlx_editor_piece_prev(const WLX_Text_Build_Inputs *inputs,
    const WLX_Line_Index *idx, WLX_Editor_Piece *p)
{
    if (p->number > 0) {
        *p = wlx_editor_piece_at(inputs, idx, p->line, p->number - 1);
        return true;
    }
    if (p->line == 0) return false;
    *p = wlx_editor_piece_at(inputs, idx, p->line - 1, SIZE_MAX);
    return true;
}

// The piece an offset lies in. An offset where a piece starts lies in that one.
static WLX_Editor_Piece wlx_editor_piece_of(const WLX_Text_Build_Inputs *inputs,
    const WLX_Line_Index *idx, size_t offset)
{
    size_t line = wlx_line_index_line_of(idx, offset);
    WLX_Editor_Piece p = wlx_editor_piece_at(inputs, idx, line,
        (offset - idx->offsets[line]) / (size_t)WLX_EDITOR_WRAP_PIECE_BYTES);
    // The next piece starts a little before its distance, and where that is at a
    // long character the one after can too.
    while (offset >= p.end && wlx_editor_piece_next(inputs, idx, &p)) {}
    return p;
}

// The document's last piece.
static WLX_Editor_Piece wlx_editor_piece_last(const WLX_Text_Build_Inputs *inputs,
    const WLX_Line_Index *idx)
{
    return wlx_editor_piece_at(inputs, idx, idx->count - 1, SIZE_MAX);
}

// Narrows the document's inputs to the piece [start, end) and readies the
// cursor for it. A piece that ends inside its line is a text that ends there.
static void wlx_editor_piece_inputs(const WLX_Text_Build_Inputs *doc, size_t start,
    size_t end, WLX_Text_Build_Inputs *inputs, WLX_Text_Build_Cursor *cursor)
{
    inputs->known_line_next = end;
    inputs->length = wlx_text_hard_line_start_at(doc->text, doc->length, end) ? doc->length : end;
    *cursor = (WLX_Text_Build_Cursor){ .line_start = start, .line_first_tab = SIZE_MAX };
}

// Streaming row iterator over one piece: init with its start and end (the
// end is the tail-skip hint that keeps the walk free of newline scans), then
// next() yields one row record per call. After the piece's last row - the
// row ended by its newline, made no forward progress, or reached the text
// end - `done` is set and further
// calls return false, so "stop on the last row" is the explicit
// `it.done` test at the call sites instead of three hand-copied
// stop-condition lists.
typedef struct WLX_Editor_Row_Iter {
    WLX_Text_Build_Inputs in;
    WLX_Text_Build_Cursor cursor;
    size_t off;
    bool done;
} WLX_Editor_Row_Iter;

static void wlx_editor_row_iter_init(WLX_Editor_Row_Iter *it,
    const WLX_Text_Build_Inputs *inputs, size_t start, size_t end)
{
    it->in = *inputs;
    wlx_editor_piece_inputs(inputs, start, end, &it->in, &it->cursor);
    it->off = start;
    it->done = start >= inputs->length;
}

static bool wlx_editor_row_iter_next(WLX_Editor_Row_Iter *it,
    WLX_Text_Line_Record *out)
{
    if (it->done) return false;
    WLX_Text_Build_Step step = wlx_text_build_step(&it->in, &it->cursor,
        it->off, false);
    if (!step.produced) { it->done = true; return false; }
    *out = step.line;
    if (step.line.ended_by_newline || step.next_offset <= it->off
        || step.next_offset >= it->in.length) it->done = true;
    it->off = step.next_offset;
    return true;
}

// Wrapped row count of the piece [start, end) (>= 1: empty and trailing lines
// are one row). Streams build steps with a single stack record; cost is
// bounded by the piece's length.
static size_t wlx_editor_wrap_row_count(const WLX_Text_Build_Inputs *inputs,
    size_t start, size_t end)
{
    WLX_Editor_Row_Iter it;
    wlx_editor_row_iter_init(&it, inputs, start, end);
    WLX_Text_Line_Record rec;
    size_t rows = 0;
    while (wlx_editor_row_iter_next(&it, &rec)) rows++;
    return rows > 0 ? rows : 1;
}

// Row count of one piece, memoized per frame: a single wrapped frame
// asks for the anchor piece at up to five sites plus a viewport of pieces in
// caret-follow, and each recount streams the piece's bytes. The memo is
// safe because the band width, style, and document are all fixed for the
// frame by the time it exists (see WLX_Wrap_Row_Memo).
static size_t wlx_editor_wrap_piece_rows(const WLX_Text_Build_Inputs *inputs,
    const WLX_Editor_Piece *p)
{
    WLX_Wrap_Row_Memo *memo = inputs->row_memo;
    size_t slot = (p->line + p->number) & (WLX_WRAP_ROW_MEMO_SLOTS - 1);
    if (memo != NULL && memo->rows[slot] != 0 && memo->start[slot] == p->start) {
#ifdef WLX_DEBUG
        assert(memo->rows[slot] == wlx_editor_wrap_row_count(inputs, p->start, p->end)
            && "wrap row memo out of sync");
#endif
        return memo->rows[slot];
    }
    // A complete retained entry knows its row table; answering from it
    // skips the streaming recount entirely. Find-only: a miss keeps the
    // streaming path below, which populates the store as before. Empty
    // lines are rows == 0 entries and fall through (the stream counts them
    // as one row).
    size_t rows = inputs->geom != NULL
        ? wlx_text_geom_rows_of(inputs->geom, p->start, p->end) : 0;
#ifdef WLX_DEBUG
    assert((rows == 0 || rows == wlx_editor_wrap_row_count(inputs, p->start, p->end))
        && "geom row count out of sync with streaming count");
#endif
    if (rows == 0) rows = wlx_editor_wrap_row_count(inputs, p->start, p->end);
    if (memo != NULL) { memo->start[slot] = p->start; memo->rows[slot] = rows; }
    return rows;
}

// Move a place in the rows (a piece and a row of it) by a signed number of
// rows, stopping at the first and last document rows. Returns the rows left
// undone (negative: hit the top, positive: hit the last row).
static ptrdiff_t wlx_editor_wrap_anchor_step(const WLX_Text_Build_Inputs *inputs,
    const WLX_Line_Index *idx, WLX_Editor_Piece *p, size_t *row, ptrdiff_t rows)
{
    while (rows > 0) {
        if (*row + 1 < wlx_editor_wrap_piece_rows(inputs, p)) (*row)++;
        else if (wlx_editor_piece_next(inputs, idx, p)) *row = 0;
        else break;
        rows--;
    }
    while (rows < 0) {
        if (*row > 0) (*row)--;
        else if (wlx_editor_piece_prev(inputs, idx, p))
            *row = wlx_editor_wrap_piece_rows(inputs, p) - 1;
        else break;
        rows++;
    }
    return rows;
}

// The place that has rows_needed rows between it and row end_row of p,
// inclusive, walking pieces backward and summing row counts - at most
// rows_needed of them, each of bounded length. p becomes that place's piece and
// *out_row its row. Returns the rows actually available when the document
// holds fewer than rows_needed.
static size_t wlx_editor_wrap_fill_backward(const WLX_Text_Build_Inputs *inputs,
    const WLX_Line_Index *idx, WLX_Editor_Piece *p, size_t end_row,
    size_t rows_needed, size_t *out_row)
{
    size_t have = end_row + 1;
    while (have < rows_needed && wlx_editor_piece_prev(inputs, idx, p))
        have += wlx_editor_wrap_piece_rows(inputs, p);
    *out_row = have >= rows_needed ? have - rows_needed : 0;
    return have < rows_needed ? have : rows_needed;
}

// Caret row within its piece: the first streamed row that owns the
// caret under the break-belongs-to-the-next-row convention above, which
// wlx_editor_piece_of keeps too for a piece's end. Leaves the row's record
// in *out_rec.
static size_t wlx_editor_wrap_caret_row(const WLX_Text_Build_Inputs *inputs,
    const WLX_Editor_Piece *p, size_t caret, WLX_Text_Line_Record *out_rec)
{
    wlx_zero_struct(*out_rec);
    if (p->start >= inputs->length) {
        // Trailing empty line: one empty row at the document end.
        WLX_Text_Build_Inputs in = *inputs;
        in.known_line_next = p->end;
        WLX_Text_Build_Cursor cursor = { .text_unit_count = 0 };
        WLX_Text_Build_Step step = wlx_text_build_step(&in, &cursor, p->start, true);
        *out_rec = step.line;
        return 0;
    }
    WLX_Editor_Row_Iter it;
    wlx_editor_row_iter_init(&it, inputs, p->start, p->end);
    size_t row = 0;
    while (wlx_editor_row_iter_next(&it, out_rec)) {
        if (wlx_text_caret_on_row(out_rec, caret, inputs->length)) break;
        if (it.done) break; // the piece's last row keeps the caret
        row++;
    }
    return row;
}

// Row-relative caret x: tab-aware prefix measure from the row start, never
// past the row's visible end, read from the record's stored entry when it has
// one.
static float wlx_editor_wrap_caret_x(const WLX_Text_Build_Inputs *inputs,
    const WLX_Text_Line_Record *rec, size_t caret)
{
    size_t cx_end = caret < rec->visible_end ? caret : rec->visible_end;
    if (cx_end <= rec->visible_start) return 0.0f;
    const WLX_Text_Geom_Entry *e = inputs->geom != NULL
        ? wlx_text_geom_of_record(inputs->geom, rec) : NULL;
    WLX_Text_Measure_Args m = wlx_text_measure_args(inputs);
    m.line_h = 0.0f;
    float w = 0.0f;
    if (!wlx_text_record_x_at(&m, e, rec->visible_start, cx_end, &w)) w = 0.0f;
    return w;
}

// Nearest caret offset at a row-relative x on one row of a piece,
// resolved through on-demand row records (window-independent, so motion
// and hit-tests work on rows outside the built window too). A row past
// the piece's last row clamps to the last row.
static size_t wlx_editor_wrap_offset_at_row_x(const WLX_Text_Build_Inputs *inputs,
    const WLX_Editor_Piece *p, size_t row, float content_x)
{
    if (p->start >= inputs->length) return inputs->length;
    WLX_Text_Line_Record rec;
    wlx_zero_struct(rec);
    WLX_Editor_Row_Iter it;
    wlx_editor_row_iter_init(&it, inputs, p->start, p->end);
    size_t r = 0;
    while (wlx_editor_row_iter_next(&it, &rec)) {
        if (r == row || it.done) break; // target row, or clamp to the last
        r++;
    }
    WLX_Text_Measure_Args margs = wlx_text_measure_args(inputs);
    size_t off = wlx_editor_offset_in_record(&margs, inputs->geom, &rec, content_x);
    // A hit or a vertical-motion target past the row's last glyph stays on
    // the row; the row's soft break belongs to the next row.
    return wlx_text_row_caret_clamp(inputs->text, inputs->length, &rec, off);
}

// Window-relative wrapped hit: the pointer y is a row step down from the
// anchor (clamped to the document's last row by the stepper), the pointer
// x a column on that row's record.
static size_t wlx_editor_wrap_hit(const WLX_Text_Build_Inputs *inputs,
    const WLX_Line_Index *idx, WLX_Editor_Piece p, size_t row,
    float y_frac, WLX_Rect band, float line_h, float mx, float hit_y)
{
    ptrdiff_t wrow = line_h > 0.0f
        ? (ptrdiff_t)((hit_y - band.y + y_frac * line_h) / line_h) : 0;
    if (wrow < 0) wrow = 0;
    wlx_editor_wrap_anchor_step(inputs, idx, &p, &row, wrow);
    float content_x = mx - band.x;
    if (content_x < 0.0f) content_x = 0.0f;
    return wlx_editor_wrap_offset_at_row_x(inputs, &p, row, content_x);
}

// ----------------------------------------------------------------------------
// Scroll spaces
//
// The horizontal extent, the pseudo scroll of an anchor and its inverse, and
// the wrapped bottom anchor.
// ----------------------------------------------------------------------------

// Horizontal content extent the editor scrolls over: the sticky max-seen
// line width plus caret room past the last glyph (the margin caret-follow
// targets). An extent clamped to the glyph width parks an end-of-line
// caret just outside the band - visible only on caret-follow frames,
// culled and unreachable by scrolling on every frame after. The scroll
// limit and both thumb-range computations must share this extent: a range
// that omits the margin coincides with the limit 4px early and the thumb
// breathes at a long line's end.
static float wlx_editor_h_extent(const WLX_Editor_State *state) {
    if (state->max_line_w <= 0.0f) return 0.0f;
    return state->max_line_w + WLX_TEXT_CARET_ROOM;
}

// Wrapped pseudo scroll of an anchor: hard-line pseudo pixels (the
// anchor line plus its row component as a fraction of that line's rows,
// times the line height). In a line of several pieces the rows are known for
// the anchor's piece only, so the fraction follows the bytes: the piece's
// share of the line, and the row's share of the piece. The single derivation
// shared by the scroll limits, the wheel, the thumb's range end (the bottom
// anchor), and the wrapped build's final scrollbar value; its inverse is
// wlx_editor_anchor_set_scroll_y below, and the pair is the whole
// scroll-to-anchor conversion surface (the scroll dataflow diagram in
// docs/TEXT_PIPELINE_MAP.md).
static float wlx_editor_pseudo_scroll(const WLX_Editor_Call *f, const WLX_Editor_Piece *p,
    size_t row, float y_frac, size_t rows)
{
    float part = ((float)row + y_frac) / (float)rows;
    size_t line_start = f->idx->offsets[p->line];
    size_t line_len = wlx_line_index_next(f->idx, p->line, f->doc_len) - line_start;
    size_t len = p->end - p->start;
    if (len < line_len)
        part = ((float)(p->start - line_start) + part * (float)len) / (float)line_len;
    return ((float)p->line + part) * f->line_h;
}

// The piece the state's wrapped anchor counts its row in, and the way a place
// in the rows reaches the anchor.
static WLX_Editor_Piece wlx_editor_anchor_piece(const WLX_Editor_Call *f)
{
    return wlx_editor_piece_at(f->wrap_inputs, f->idx, f->state->first_line,
        f->state->first_piece);
}

static void wlx_editor_anchor_set_piece(WLX_Editor_State *state, const WLX_Editor_Piece *p)
{
    state->first_line = p->line;
    state->first_piece = p->number;
}

// The pseudo scroll of the state's scroll anchor.
static float wlx_editor_pseudo_scroll_y(const WLX_Editor_Call *f, size_t anchor_rows)
{
    WLX_Editor_Piece p = wlx_editor_anchor_piece(f);
    return wlx_editor_pseudo_scroll(f, &p, f->state->first_row, f->state->y_frac, anchor_rows);
}

// Moves the wrapped anchor by delta_px in row space, the motion of the
// wheel and of a drag's auto-scroll: whole rows step the anchor's piece
// and row through wlx_editor_wrap_anchor_step, the remainder lands in
// y_frac, and a step stopped at the document start zeroes it. Overshoot
// past the last row is left for the window build's bottom clamp.
static void wlx_editor_anchor_scroll_rows(const WLX_Editor_Call *f, float delta_px)
{
    WLX_Editor_State *state = f->state;
    float line_h = f->line_h;
    float px = state->y_frac * line_h + delta_px;
    float steps = floorf(px / line_h);
    state->y_frac = (px - steps * line_h) / line_h;
    WLX_Editor_Piece p = wlx_editor_anchor_piece(f);
    ptrdiff_t left = wlx_editor_wrap_anchor_step(f->wrap_inputs, f->idx,
        &p, &state->first_row, (ptrdiff_t)steps);
    wlx_editor_anchor_set_piece(state, &p);
    if (left < 0) state->y_frac = 0.0f;
}

// Decompose a pixel (wrapped: pseudo) scroll into the anchor - the
// inverse of the derivations above, and the way pixel scroll motion
// reaches the anchor. Each gesture that moves the scroll in pixels (the
// unwrapped wheel, the thumb drag, the unwrapped mouse auto-scroll) calls
// it at its own site, so the scroll anchor stays the one authoritative
// scroll state and the frame's scroll_y is a derived view. The linear
// reveal and clamp place the anchor in lines instead. Wrapped row motion (the
// wheel, a drag's auto-scroll) steps the anchor through
// wlx_editor_anchor_scroll_rows instead. The fractional hard line
// converts to a row of that line under wrap, in a line of several pieces to
// the piece at that share of its bytes first. See the scroll dataflow
// diagram in docs/TEXT_PIPELINE_MAP.md.
static void wlx_editor_anchor_set_scroll_y(const WLX_Editor_Call *f, float scroll_y)
{
    WLX_Editor_State *state = f->state;
    if (f->line_h <= 0.0f) return;
    float lines_scrolled = scroll_y / f->line_h;
    state->first_line = (size_t)lines_scrolled;
    float line_frac = lines_scrolled - (float)state->first_line;
    if (f->line_count > 0 && state->first_line >= f->line_count) {
        state->first_line = f->line_count - 1;
        line_frac = 0.0f;
    }
    if (f->mode == WLX_EDITOR_MODE_WRAPPED) {
        WLX_Editor_Piece p = wlx_editor_piece_at(f->wrap_inputs, f->idx, state->first_line, 0);
        size_t line_start = p.start;
        size_t line_len = wlx_line_index_next(f->idx, p.line, f->doc_len) - line_start;
        if (p.end - p.start < line_len) {
            float at = line_frac * (float)line_len;
            size_t off = (size_t)at < line_len ? (size_t)at : line_len - 1;
            p = wlx_editor_piece_of(f->wrap_inputs, f->idx, line_start + off);
            line_frac = wlx_clampf((at - (float)(p.start - line_start)) / (float)(p.end - p.start),
                0.0f, 1.0f);
        }
        wlx_editor_anchor_set_piece(state, &p);
        size_t rows = wlx_editor_wrap_piece_rows(f->wrap_inputs, &p);
        float row_pos = line_frac * (float)rows;
        state->first_row = (size_t)row_pos;
        if (state->first_row >= rows) state->first_row = rows - 1;
        state->y_frac = row_pos - (float)state->first_row;
    } else {
        state->first_piece = 0;
        state->first_row = 0;
        state->y_frac = line_frac;
    }
}

// Bottom-aligns the band on an unwrapped line: the anchor that puts the
// line's bottom on the band's bottom edge, or the document start when
// everything down to the line fits. On the last line this is the bottom
// anchor, the end of the scroll range. A band without height puts all of the
// line above it: y_frac is 1 then. Counted in lines, never in pixels from
// the document's top: a float holds those too coarsely at a million lines to
// place a row.
static void wlx_editor_linear_bottom_align(const WLX_Editor_Call *f, size_t line,
    size_t *a_line, float *y_frac)
{
    float rows = f->eb.band.h / f->line_h;
    size_t need = (size_t)ceilf(rows);
    if (need == 0) need = 1;
    *a_line = 0;
    *y_frac = 0.0f;
    if (line + 1 < need) return;
    *a_line = line + 1 - need;
    *y_frac = (float)need - rows;
}

// Keep the unwrapped anchor inside the scroll range (the document shrank,
// the band grew, a reveal centred near the end) and derive the frame's
// scroll_y from it, the range's end exactly max_scroll_y.
static void wlx_editor_linear_clamp(const WLX_Editor_Call *f, WLX_Editor_Scroll *scr)
{
    WLX_Editor_State *state = f->state;
    size_t end_line = 0;
    float end_frac = 0.0f;
    if (f->line_h <= 0.0f) { scr->scroll_y = 0.0f; return; }
    if (f->line_count > 0)
        wlx_editor_linear_bottom_align(f, f->line_count - 1, &end_line, &end_frac);
    if (state->first_line > end_line
        || (state->first_line == end_line && state->y_frac >= end_frac)) {
        state->first_line = end_line;
        state->y_frac = end_frac < 1.0f ? end_frac : 0.0f;
        scr->scroll_y = scr->max_scroll_y;
        return;
    }
    scr->scroll_y = wlx_clampf(((float)state->first_line + state->y_frac) * f->line_h,
        0.0f, scr->max_scroll_y);
}

// Bottom-aligns the band on row `row` of p: the place `need` rows up from it
// through the backward fill, and the y_frac that hides the part of the top
// row the band cannot hold (0 when the fill reached the document start
// first). p becomes the place's piece. Returns the rows the fill reached.
static size_t wlx_editor_bottom_align(const WLX_Editor_Call *f, WLX_Editor_Piece *p,
    size_t row, size_t need, size_t *a_row, float *y_frac)
{
    float band_h = f->eb.band.h;
    float line_h = f->line_h;
    size_t got = wlx_editor_wrap_fill_backward(f->wrap_inputs, f->idx, p, row, need, a_row);
    *y_frac = got >= need ? ((float)need * line_h - band_h) / line_h : 0.0f;
    if (*y_frac < 0.0f) *y_frac = 0.0f;
    return got;
}

// The wrapped bottom anchor: the (line, piece, row, y_frac) that bottom-aligns
// the document's last row against the band's bottom edge - where a
// wheel, drag, or caret-follow lands at the document end, and the end of
// the vertical thumb's range. Answered from the state's cache while it
// holds (see WLX_Editor_State); a miss fills a band of rows backward from
// the last row, touching at most a band of pieces, each of bounded
// length. A document shorter than the band anchors at the top
// with y_frac 0. Returns the anchor's piece; out_rows, its row count, is
// optional.
static WLX_Editor_Piece wlx_editor_wrap_bottom_anchor(const WLX_Editor_Call *f,
    size_t *out_row, float *out_y_frac, size_t *out_rows)
{
    WLX_Editor_State *state = f->state;
    const WLX_Line_Index *idx = f->idx;
    float band_h = f->eb.band.h;
    float line_h = f->line_h;
    size_t need = (size_t)ceilf(band_h / line_h);
    if (need == 0) need = 1;
    if (!state->bottom_valid || state->bottom_band_h != band_h
        || state->bottom_lines_from_end >= f->line_count) {
        WLX_Editor_Piece p = wlx_editor_piece_last(f->wrap_inputs, idx);
        size_t last_row = wlx_editor_wrap_piece_rows(f->wrap_inputs, &p) - 1;
        size_t a_row = 0;
        float y_frac = 0.0f;
        (void)wlx_editor_bottom_align(f, &p, last_row, need, &a_row, &y_frac);
        state->bottom_valid = true;
        state->bottom_band_h = band_h;
        state->bottom_lines_from_end = f->line_count - 1 - p.line;
        state->bottom_piece = p.number;
        state->bottom_row = a_row;
        state->bottom_rows = wlx_editor_wrap_piece_rows(f->wrap_inputs, &p);
        state->bottom_y_frac = y_frac;
        state->bottom_start_off = idx->offsets[p.line];
    }
    *out_row = state->bottom_row;
    *out_y_frac = state->bottom_y_frac;
    if (out_rows != NULL) *out_rows = state->bottom_rows;
    return wlx_editor_piece_at(f->wrap_inputs, idx,
        f->line_count - 1 - state->bottom_lines_from_end, state->bottom_piece);
}

// Pseudo scroll of the wrapped bottom anchor: the vertical thumb's range
// end. Exact at wrap factor one, where it is line_count * line_h - band.h.
static float wlx_editor_wrap_bottom_pseudo(const WLX_Editor_Call *f)
{
    size_t row = 0, rows = 1;
    float y_frac = 0.0f;
    WLX_Editor_Piece p = wlx_editor_wrap_bottom_anchor(f, &row, &y_frac, &rows);
    return wlx_editor_pseudo_scroll(f, &p, row, y_frac, rows);
}

// ----------------------------------------------------------------------------
// Stage 1: options and edits
//
// Option resolution, the caller's request, then the edit stage: motion keys,
// typing, deletion, undo and composition, run before any geometry.
// ----------------------------------------------------------------------------

static void wlx_resolve_opt_editor(const WLX_Context *ctx, WLX_Editor_Opt *opt) {
    const WLX_Theme *theme = ctx->theme;

    if (wlx_color_is_zero(opt->front_color))        opt->front_color        = theme->foreground;
    if (wlx_color_is_zero(opt->back_color))         opt->back_color         = theme->surface;
    if (wlx_is_negative_unset(opt->border_width))   opt->border_width       = theme->input.border_width;
    if (wlx_color_is_zero(opt->border_focus_color)) opt->border_focus_color = wlx_theme_input_border_focus(theme);
    if (wlx_color_is_zero(opt->cursor_color))       opt->cursor_color       = wlx_theme_input_cursor(theme);
    if (wlx_color_is_zero(opt->selection_color))    opt->selection_color    = wlx_theme_input_selection(theme);
    if (opt->tab_columns <= 0) opt->tab_columns = WLX_EDITOR_DEFAULT_TAB_COLUMNS;

    wlx_resolve_typography(theme, &opt->font, &opt->font_size, &opt->min_height);
    wlx_resolve_border(theme, &opt->border_color, &opt->border_width, &opt->roundness, &opt->rounded_segments);

    WLX_RESOLVE_VISUAL_STATE(ctx, opt, opt->disabled,
        &opt->front_color, &opt->back_color, &opt->border_focus_color, &opt->cursor_color, &opt->selection_color,
        WLX_BORDER_VISUAL_COLORS(opt));
}

// What the edit stage did to the document, and the input the index sync
// decides from: the text as the edit left it, whether it changed, the span
// the edit covered, and two facts sampled before the edit ran - the length,
// and whether the line index still matched those bytes.
typedef struct {
    const char *doc;
    size_t doc_len;
    uint32_t revision;         // the caller's revision the edit ran under
    bool changed;              // the text mutated this frame
    bool caret_changed;        // a focused frame moved the caret or the anchor
    bool caret_requested;      // a requested selection came after the edit and
                               // took its caret: the edit has none to follow
    WLX_Text_Edit_Span span;   // .edited stays false when no primitive ran
    size_t pre_len;            // the document length before the edit
    bool pre_probe_ok;         // the index matched the pre-edit bytes
} WLX_Editor_Edit;

// Take the caller's request: copied for this frame and zeroed at once, so no
// path applies it twice. A reveal the frame cannot place goes back at its
// end (wlx_editor_request_put_back).
static WLX_Editor_Request wlx_editor_request_take(const WLX_Editor_Opt *opt)
{
    WLX_Editor_Request rq;
    wlx_zero_struct(rq);
    if (opt->request == NULL) return rq;
    rq = *opt->request;
    wlx_zero_struct(*opt->request);
    return rq;
}

// Apply a requested selection. The caret is latched as already followed: the
// request moves the view only through its reveal half, whether or not the
// editor has the focus. A drag-select in progress ends, or it would pull the
// caret back to the pointer.
static void wlx_editor_select(WLX_Text_Edit_State *st, const char *doc, size_t doc_len,
    size_t anchor, size_t cursor)
{
    st->cursor_pos = wlx_text_normalize_cursor_offset(doc, doc_len, cursor);
    st->selection_anchor = wlx_text_normalize_cursor_offset(doc, doc_len, anchor);
    st->prev_cursor_pos = st->cursor_pos;
    st->preferred_x_valid = false;
    st->cursor_blink_time = 0.0f;
    wlx_text_edit_gesture_end(st);
}

// Where an offset of the request is after this frame's edits: at or past
// the edit it moves with its text, inside the replaced bytes it falls back
// to their start, before them it stays.
static size_t wlx_editor_request_offset(const WLX_Editor_Edit *ed, size_t offset)
{
    const WLX_Text_Edit_Span *sp = &ed->span;
    if (offset > ed->pre_len) offset = ed->pre_len;
    if (sp->edited) {
        if (offset >= sp->old_end) offset = offset - sp->old_end + sp->new_end;
        else if (offset > sp->start) offset = sp->start;
    }
    return offset;
}

// The range a request reveals, in the edited document. Both ends ride the
// edit, but bytes inserted right at the end do not join the range. An edge
// inside a cluster moves outward, so the range covers whole clusters.
static WLX_Editor_Target wlx_editor_request_target(const WLX_Editor_Edit *ed,
    const WLX_Editor_Request *rq)
{
    WLX_Editor_Target t = {
        .active = rq->reveal != WLX_EDITOR_REVEAL_NONE,
        .center = rq->reveal == WLX_EDITOR_REVEAL_CENTER,
    };
    t.start = wlx_text_normalize_cursor_offset(ed->doc, ed->doc_len,
        wlx_editor_request_offset(ed, rq->offset));
    t.end = t.start;
    if (rq->offset_end > rq->offset) {
        size_t end = rq->offset_end < ed->pre_len ? rq->offset_end : ed->pre_len;
        if (end > ed->span.start) end = wlx_editor_request_offset(ed, end);
        if (end > t.start) {
            t.end = wlx_text_unit_ceil(ed->doc, ed->doc_len, end);
        }
    }
    return t;
}

// Hand a reveal back to the caller: the frame had no place to show it in. It
// is moved along with the frame's edits first, so what waits refers to the
// buffer as the call returns it, like every other offset the caller holds.
static void wlx_editor_request_put_back(const WLX_Editor_Opt *opt, const WLX_Editor_Edit *ed,
    const WLX_Editor_Request *rq)
{
    if (opt->request == NULL || rq->reveal == WLX_EDITOR_REVEAL_NONE) return;
    WLX_Editor_Target t = wlx_editor_request_target(ed, rq);
    opt->request->reveal = rq->reveal;
    opt->request->offset = t.start;
    opt->request->offset_end = t.end;
}

static bool wlx_editor_motion_vertical(const WLX_Editor_Call *f,
    float motion_w, size_t page_lines, bool shift)
{
    WLX_Context *ctx = f->ctx;
    WLX_Editor_State *state = f->state;
    const WLX_Line_Index *idx = f->idx;
    WLX_Text_Geom_Store *geom = f->geom;
    const char *doc = f->doc;
    size_t len = f->doc_len;
    float line_h = f->line_h;
    float view_w = f->eb.band.w;
    const WLX_Text_Build_Inputs *wrap_inputs =
        f->mode == WLX_EDITOR_MODE_WRAPPED ? f->wrap_inputs : NULL;
    bool moved = false;

    // Vertical motion: UP/DOWN step one line, PageUp/PageDown step a
    // viewport of lines, both aiming at the sticky column. The first
    // vertical move latches the caret x; the edge clamps drop the latch.
    bool up_hit   = wlx_is_key_actuated(ctx, WLX_KEY_UP);
    bool down_hit = wlx_is_key_actuated(ctx, WLX_KEY_DOWN);
    bool pgup_hit = wlx_is_key_actuated(ctx, WLX_KEY_PAGE_UP);
    bool pgdn_hit = wlx_is_key_actuated(ctx, WLX_KEY_PAGE_DOWN);
    if ((up_hit != down_hit || pgup_hit != pgdn_hit) && idx->count > 0) {
        size_t line = wlx_line_index_line_of(idx, state->caret.cursor_pos);
        ptrdiff_t step = 0;
        if (up_hit != down_hit) step += up_hit ? -1 : 1;
        if (pgup_hit != pgdn_hit) step += pgup_hit ? -(ptrdiff_t)page_lines : (ptrdiff_t)page_lines;

        if (wrap_inputs != NULL) {
            // Visual-row motion: the sticky column is row-relative, the
            // target row found by the anchor's stepper (at most a page of
            // pieces, each of bounded length).
            WLX_Text_Line_Record rec;
            WLX_Editor_Piece p = wlx_editor_piece_of(wrap_inputs, idx, state->caret.cursor_pos);
            size_t row = wlx_editor_wrap_caret_row(wrap_inputs, &p,
                state->caret.cursor_pos, &rec);
            if (!state->caret.preferred_x_valid) {
                state->caret.preferred_x = wlx_editor_wrap_caret_x(wrap_inputs, &rec,
                    state->caret.cursor_pos);
                state->caret.preferred_x_valid = true;
            }

            ptrdiff_t left = wlx_editor_wrap_anchor_step(wrap_inputs, idx, &p, &row, step);
            if (left != 0) {
                state->caret.cursor_pos = left < 0 ? 0 : len;
                state->caret.preferred_x_valid = false;
            } else {
                state->caret.cursor_pos = wlx_editor_wrap_offset_at_row_x(wrap_inputs,
                    &p, row, state->caret.preferred_x);
            }
        } else {
            if (!state->caret.preferred_x_valid) {
                size_t text_end = wlx_editor_line_text_end(doc, len, idx, line);
                size_t cx_off = state->caret.cursor_pos < text_end ? state->caret.cursor_pos : text_end;
                state->caret.preferred_x = wlx_editor_caret_x(&f->margs, geom, wlx_line_index_next(idx, line, len),
                    idx->offsets[line], cx_off, WLX_TEXT_X_ANCHORED);
                state->caret.preferred_x_valid = true;
            }

            if (step < 0 && line == 0) {
                state->caret.cursor_pos = 0;
                state->caret.preferred_x_valid = false;
            } else if (step > 0 && line == idx->count - 1) {
                state->caret.cursor_pos = len;
                state->caret.preferred_x_valid = false;
            } else {
                ptrdiff_t target = (ptrdiff_t)line + step;
                if (target < 0) target = 0;
                if (target >= (ptrdiff_t)idx->count) target = (ptrdiff_t)idx->count - 1;
                float target_w = motion_w;
                if (target_w < state->caret.preferred_x + line_h) target_w = state->caret.preferred_x + line_h;
                state->caret.cursor_pos = wlx_editor_offset_at_x(&f->margs, line_h,
                    idx, geom, (size_t)target, target_w, view_w, state->caret.preferred_x);
            }
        }
        if (!shift) state->caret.selection_anchor = state->caret.cursor_pos;
        moved = true;
    }
    return moved;
}

// Keyboard caret/selection vocabulary for a focused editor beyond the
// shared wlx_text_edit_handle_keys set: HOME/END on the caret's line, its
// visual row under .wrap (the command modifier stretches to the document
// ends), UP/DOWN and
// PageUp/PageDown with a sticky column (content-space x, resolved through
// on-demand line records so motion works across window edges). SHIFT
// extends the selection. wrap_inputs non-NULL switches vertical motion to
// visual rows with a row-relative sticky column. Returns true when the
// caret or the selection changed.
static bool wlx_editor_handle_motion_keys(const WLX_Editor_Call *f,
    float motion_w, size_t page_lines)
{
    WLX_Context *ctx = f->ctx;
    WLX_Editor_State *state = f->state;
    const WLX_Line_Index *idx = f->idx;
    const char *doc = f->doc;
    size_t len = f->doc_len;
    const WLX_Text_Build_Inputs *wrap_inputs =
        f->mode == WLX_EDITOR_MODE_WRAPPED ? f->wrap_inputs : NULL;
    bool shift = wlx_mod_down(ctx, WLX_MOD_SHIFT);
    bool moved = false;

    // HOME/END jump within the caret's line: under .wrap its visual row,
    // through the caret rule the textarea shares (END to the row's last
    // caret position, before a soft break), otherwise its document line
    // (by index arithmetic, no window dependency). The command modifier
    // jumps to the document ends.
    bool home_hit = wlx_is_key_actuated(ctx, WLX_KEY_HOME);
    bool end_hit  = wlx_is_key_actuated(ctx, WLX_KEY_END);
    if (home_hit || end_hit) {
        if (wlx_mod_command_down(ctx)) {
            state->caret.cursor_pos = end_hit ? len : 0;
        } else if (wrap_inputs != NULL && idx->count > 0) {
            WLX_Editor_Piece p = wlx_editor_piece_of(wrap_inputs, idx, state->caret.cursor_pos);
            WLX_Text_Line_Record rec;
            (void)wlx_editor_wrap_caret_row(wrap_inputs, &p, state->caret.cursor_pos, &rec);
            state->caret.cursor_pos = end_hit
                ? wlx_text_row_last_caret(doc, len, &rec) : rec.cursor_start;
        } else {
            size_t line = wlx_line_index_line_of(idx, state->caret.cursor_pos);
            state->caret.cursor_pos = end_hit
                ? wlx_editor_line_text_end(doc, len, idx, line)
                : idx->offsets[line];
        }
        if (!shift) state->caret.selection_anchor = state->caret.cursor_pos;
        state->caret.preferred_x_valid = false;
        moved = true;
    }

    if (wlx_editor_motion_vertical(f, motion_w, page_lines, shift)) moved = true;

    size_t normalized = wlx_text_normalize_cursor_offset(doc, len, state->caret.cursor_pos);
    if (normalized != state->caret.cursor_pos) moved = true;
    state->caret.cursor_pos = normalized;
    state->caret.selection_anchor = wlx_text_normalize_cursor_offset(doc, len, state->caret.selection_anchor);
    return moved;
}

// Edit stage: runs before any geometry so this frame's index, window, and
// caret all reflect the mutated buffer. A requested selection applies first,
// so the frame's keys act on it. While a composition string is in the buffer
// the caret is the input method's: the selection then waits for the edits,
// moved along with them, and applies if they ended the composition (a
// commit, the focus gone, the document replaced under it); if the input
// method still holds a string it is dropped. The index's sampled
// hard-line-start probe reads the pre-edit bytes first: an in-place
// external mutation the length guard cannot see (a separator overwritten
// without a revision bump) must send this frame to the full rescan even
// when the widget also edits, since a patch assumes the index it starts
// from is exact. Then the shared phase (wlx_text_edit_phase): the keys on
// a focused frame (undo and redo replay through the same primitives as a
// keystroke, so the edit span covers them), a composition string held
// without focus adopted as typed text. The widget maintains a trailing
// NUL opportunistically when the capacity allows one. caret_changed
// carries the handler's caret/selection changes (arrows, collapse,
// select-all) into blink reset and caret-follow.
static WLX_Editor_Edit wlx_editor_edit_stage(WLX_Context *ctx, const WLX_Editor_Opt *opt,
    WLX_Editor_State *state, WLX_Interaction inter, const WLX_Line_Index *idx,
    const WLX_Editor_Request *request, char *buffer, size_t buffer_cap, size_t *length)
{
    WLX_Editor_Edit ed;
    memset(&ed, 0, sizeof(ed));
    bool composing = wlx_text_edit_composing(&state->caret);
    if (request->select && !composing)
        wlx_editor_select(&state->caret, buffer, *length, request->anchor, request->cursor);
    ed.revision = opt->revision;
    ed.pre_len = *length;
    ed.pre_probe_ok = idx != NULL && state->index_seen
        && wlx_editor_index_probe_ok(idx, buffer, *length);
    size_t pre_cursor = state->caret.cursor_pos;
    size_t pre_anchor = state->caret.selection_anchor;
    WLX_Text_Edit edit = {
        .st = &state->caret, .buffer = buffer, .buffer_cap = buffer_cap, .length = length,
        .caps = { .read_only = opt->read_only, .allow_newline = true, .allow_tab = true,
                  .word_delete = true },
        .span = &ed.span, .revision = opt->revision,
    };
    ed.changed = wlx_text_edit_phase(ctx, &edit, inter, false);
    if (ed.changed && *length < buffer_cap) buffer[*length] = '\0';
    ed.caret_changed = inter.focused && (pre_cursor != state->caret.cursor_pos
        || pre_anchor != state->caret.selection_anchor);
    ed.doc = buffer;
    ed.doc_len = *length;
    if (request->select && composing && !wlx_text_edit_composing(&state->caret)) {
        wlx_editor_select(&state->caret, ed.doc, ed.doc_len,
            wlx_editor_request_offset(&ed, request->anchor),
            wlx_editor_request_offset(&ed, request->cursor));
        ed.caret_changed = false;
        ed.caret_requested = true;
    }
    return ed;
}

// ----------------------------------------------------------------------------
// Stage 2: sync
//
// The line index synced to the edit, the band resolved, and the retained
// geometry's environment checked.
// ----------------------------------------------------------------------------

// Index sync: the line index rebuilt on first sight and whenever the guard
// detects a document change, patched from the span of a widget edit, and
// untouched on idle frames so no O(document) work runs outside edits. The
// retained geometry may survive an update only when the update's one cause
// is this frame's widget edit: the edit span then shifts entry keys
// precisely. Any other signal (first sight, external length/revision
// change, probe fail) clears the store outright. Returns true when the
// index was rebuilt or patched this frame (the document changed). When
// memory runs out the index keeps the lines it had room for and index_seen
// is cleared: the frame draws from it, reports no view, and the next frame
// scans again.
static bool wlx_editor_index_sync(WLX_Context *ctx, WLX_Id id, WLX_Editor_State *state,
    WLX_Line_Index *idx, const WLX_Editor_Edit *ed)
{
    if (idx == NULL) return false;
    const char *doc = ed->doc;
    size_t doc_len = ed->doc_len;
    const WLX_Text_Edit_Span *sp = &ed->span;
    bool edit_only = ed->changed && sp->edited && ed->pre_probe_ok
        && state->guard_length == ed->pre_len
        && state->guard_revision == ed->revision
        && ed->pre_len - (sp->old_end - sp->start) + (sp->new_end - sp->start) == doc_len;
    bool stale = !state->index_seen || ed->changed
        || state->guard_length != doc_len
        || state->guard_revision != ed->revision
        || !wlx_editor_index_probe_ok(idx, doc, doc_len);
    if (!stale) return false;
    state->overflow_valid = false;
    // A widget edit with a known span patches the index in place; every
    // other signal, and a patch that refuses, takes the full newline scan.
    bool indexed = edit_only
        && wlx_editor_index_patch(idx, doc, doc_len, sp->start, sp->old_end, sp->new_end);
    if (!indexed) indexed = wlx_editor_index_rebuild(idx, doc, doc_len);
    state->index_seen = indexed;
    if (!indexed) return false;
    state->guard_length = doc_len;
    state->guard_revision = ed->revision;
    if (edit_only) {
        wlx_text_geom_edit_shift(&idx->geom, sp->start, sp->old_end, sp->new_end);
        wlx_text_geom_drop_range(&idx->geom, sp->new_end,
            wlx_line_index_next(idx, wlx_line_index_line_of(idx, sp->new_end), doc_len));
        // The wrapped bottom anchor survives an edit ending before its
        // line starts: the bytes from that line to the document end are
        // untouched and its end-relative line distance still holds, so
        // only its start byte shifts by the edit's delta.
        if (state->bottom_valid && sp->old_end < state->bottom_start_off) {
            state->bottom_start_off = state->bottom_start_off - sp->old_end + sp->new_end;
        } else {
            state->bottom_valid = false;
        }
    } else {
        wlx_text_geom_clear(&idx->geom);
        state->bottom_valid = false;
        state->overflow_seen_band_h = 0.0f;
        // A rebuild the widget's own edit did not cause means the document
        // changed under the journal (the probe catches in-place rewrites
        // the length guard cannot see): its history goes with the geometry.
        wlx_text_undo_clear_if_present(ctx, id, doc_len);
    }
#ifdef WLX_DEBUG
    assert(wlx_editor_index_probe_ok(idx, doc, doc_len));
#endif
    return true;
}

// The line-number gutter's width, capped at the band: the digit count of
// the line total plus three quarters of a digit of padding per side
// (*gutter_pad). The measured reference is a run of zeros of that count,
// never the total's own digits: kerning (the "11" pair of Arial metrics)
// and proportional figures would move the text band on an edit that keeps
// the digit count. Both the width and the padding derive from the
// measured digits, never from the space advance: digit and space metrics
// diverge across backends.
static float wlx_editor_gutter_width(WLX_Context *ctx, const WLX_Editor_Opt *opt,
    WLX_Text_Style ts, size_t line_count, float band_w, float *gutter_pad)
{
    char max_num[24];
    int max_len = snprintf(max_num, sizeof(max_num), "%zu", line_count);
    if (max_len < 1) max_len = 1;
    memset(max_num, '0', (size_t)max_len);
    float max_num_w = 0.0f, max_num_h = 0.0f;
    wlx_measure_text_slice(ctx, max_num, (size_t)max_len, ts, &max_num_w, &max_num_h);
    if (max_num_w <= 0.0f) max_num_w = (float)max_len * (float)opt->font_size * 0.5f;
    *gutter_pad = (max_num_w / (float)max_len) * 0.75f;
    float gutter_w = max_num_w + 2.0f * *gutter_pad;
    if (gutter_w > band_w) gutter_w = band_w;
    return gutter_w;
}

// The horizontal bar's strip is due: the widest line measured so far does
// not fit the band, or a visible one is cut short and its width unknown.
static bool wlx_editor_hbar_due(const WLX_Editor_Opt *opt, const WLX_Editor_State *state,
    WLX_Editor_Mode mode, float band_w)
{
    return mode == WLX_EDITOR_MODE_LINEAR && opt->show_scrollbar
        && (state->max_line_w > band_w || state->h_reach_open);
}

// Text shows only in a band with room on both axes: a narrow editor's inset,
// gutter and bars can take all of one.
static bool wlx_editor_band_has_room(const WLX_Editor_Band *eb)
{
    return eb->band.w > 0.0f && eb->band.h > 0.0f;
}

// Give the horizontal bar its strip. A shorter band can newly overflow
// vertically, so the vertical bar may take its own with it, once.
static void wlx_editor_band_take_hbar(WLX_Editor_Band *eb, const WLX_Editor_Opt *opt,
    float content_h)
{
    eb->hb_visible = true;
    eb->band.h -= eb->sb_w;
    if (eb->band.h < 0.0f) eb->band.h = 0.0f;
    if (!eb->sb_visible && opt->show_scrollbar && content_h > eb->band.h) {
        eb->sb_visible = true;
        eb->band.w -= eb->sb_w;
        if (eb->band.w < 0.0f) eb->band.w = 0.0f;
    }
    eb->sb_track.h = eb->band.h;
    eb->hb_track = (WLX_Rect){ eb->band.x, eb->band.y + eb->band.h, eb->band.w, eb->sb_w };
    eb->gutter_rect.h = eb->band.h;
}

// The environment text is measured under: the text style, tab advance, band
// width, line height and layout mode. The retained geometry holds for one, and
// so does the kept overflow answer.
static WLX_Text_Geom_Env wlx_editor_geom_env(const WLX_Context *ctx, WLX_Text_Style ts,
    float tab_advance, float band_w, float line_h, WLX_Editor_Mode mode)
{
    WLX_Text_Geom_Env genv;
    memset(&genv, 0, sizeof(genv));
    genv.font = ts.font;
    genv.font_size = ts.font_size;
    genv.spacing = ts.spacing;
    genv.tab_advance = tab_advance;
    genv.band_w = band_w;
    genv.line_h = line_h;
    genv.wrap = mode != WLX_EDITOR_MODE_LINEAR;
    genv.env_generation = ctx->text_env_generation;
    return genv;
}

// Whether a wrapped document overflows a band of band_w by band_h, the width
// without the bar: it has more hard lines than the band has rows (every line
// is at least one row), the view is already scrolled and the document has
// neither lost lines nor changed under the widget, nor the band grown, since
// the last frame (each can leave the view's anchor past what now fits, before
// the anchor is clamped), or the visible lines alone wrap past the band. Measured at that width because stripping the bar
// only adds rows, so the decision cannot oscillate. The last case lays the
// text out, at most one row past the band, and its answer is kept in the state.
static bool wlx_editor_wrap_overflows(WLX_Context *ctx, WLX_Editor_State *state,
    WLX_Line_Index *idx, const char *doc, size_t doc_len, WLX_Text_Style ts,
    float line_h, float tab_advance, float band_w, float band_h)
{
    size_t band_rows = (size_t)(band_h / line_h);
    bool still_scrolled = idx->count >= state->overflow_seen_lines
        && band_h <= state->overflow_seen_band_h
        && (state->first_line > 0 || state->first_piece > 0 || state->first_row > 0
            || state->y_frac > 0.0f);
    state->overflow_seen_lines = idx->count;
    state->overflow_seen_band_h = band_h;
    if (idx->count > band_rows || still_scrolled) return true;
    WLX_Text_Geom_Env env = wlx_editor_geom_env(ctx, ts, tab_advance, band_w, line_h,
        WLX_EDITOR_MODE_WRAPPED);
    if (state->overflow_valid && state->overflow_band_h == band_h
        && wlx_text_geom_env_equal(&state->overflow_env, &env)) return state->overflow;

    // The row memo counts at the final width, so this build goes without it.
    // The store holds the last frame's width: without a bar that is this one,
    // and an edit then measures its own text alone, once.
    WLX_Text_Build_Inputs inputs = wlx_editor_wrap_build_inputs(ctx, doc, doc_len,
        ts, band_w, line_h, tab_advance);
    if (idx->geom.env_seen && wlx_text_geom_env_equal(&idx->geom.env, &env))
        inputs.geom = &idx->geom;
    WLX_Editor_Piece p = wlx_editor_piece_at(&inputs, idx, 0, 0);
    size_t rows = 0;
    do rows += wlx_editor_wrap_piece_rows(&inputs, &p);
    while (rows <= band_rows && wlx_editor_piece_next(&inputs, idx, &p));
    state->overflow_valid = true;
    state->overflow = rows > band_rows;
    state->overflow_band_h = band_h;
    state->overflow_env = env;
    return state->overflow;
}

// Resolve the frame's band geometry from the field interior: the
// line-number gutter strip, both scrollbar strips and their tracks,
// the wrapped-overflow answer, and the pre-strip window band height,
// in one deterministic pass. The visibility rules each encode a
// documented feedback failure (bar blink, probe feedback); see
// WLX_Editor_Band above and docs/EDITOR_MODEL.md section 5.
static WLX_Editor_Band wlx_editor_resolve_band(WLX_Context *ctx, const WLX_Editor_Opt *opt,
    WLX_Editor_State *state, WLX_Line_Index *idx, const char *doc, size_t doc_len,
    WLX_Text_Style ts, float line_h, float tab_advance, WLX_Rect input_rect,
    float border_inset, size_t line_count, float content_h, WLX_Editor_Mode mode)
{
    // Text band: the interior window the document scrolls behind. Always
    // top-left anchored; a partially visible line at each edge is normal.
    WLX_Rect band = {
        input_rect.x + WLX_TEXT_FIELD_INSET,
        input_rect.y + border_inset,
        input_rect.w - WLX_TEXT_FIELD_INSET - WLX_TEXT_CARET_ROOM,
        input_rect.h - border_inset * 2.0f,
    };
    if (band.w < 0.0f) band.w = 0.0f;
    if (band.h < 0.0f) band.h = 0.0f;

    // Line-number gutter on the leading edge (wlx_editor_gutter_width). The
    // band (and with it every scrollbar track) starts after the strip.
    float gutter_w = 0.0f;
    float gutter_pad = 2.0f;
    WLX_Rect gutter_rect = {0};
    if (opt->line_numbers && line_count > 0) {
        gutter_w = wlx_editor_gutter_width(ctx, opt, ts, line_count, band.w, &gutter_pad);
        gutter_rect = (WLX_Rect){ band.x, band.y, gutter_w, band.h };
        band.x += gutter_w;
        band.w -= gutter_w;
    }
    state->gutter_end_x = gutter_w > 0.0f ? gutter_rect.x + gutter_w : 0.0f;

    // Scrollbar strips. The vertical decision depends only on the line
    // count (wrapped: plus a bounded row probe of the visible lines);
    // the horizontal one on the sticky max-seen line width. A
    // horizontal bar shortens the band, which can newly overflow it
    // vertically - resolved in one deterministic pass, no oscillation.
    float sb_w = wlx_theme_scrollbar_width(ctx->theme);
    bool wrap_overflow = mode == WLX_EDITOR_MODE_WRAPPED && band.w > 0.0f
        && wlx_editor_wrap_overflows(ctx, state, idx, doc, doc_len, ts, line_h,
            tab_advance, band.w, band.h);
    bool sb_visible = opt->show_scrollbar
        && (mode != WLX_EDITOR_MODE_LINEAR ? wrap_overflow : content_h > band.h);
    if (sb_visible) {
        band.w -= sb_w;
        if (band.w < 0.0f) band.w = 0.0f;
    }
    gutter_rect.h = band.h;
    WLX_Editor_Band eb = {
        .band = band, .gutter_rect = gutter_rect,
        .gutter_w = gutter_w, .gutter_pad = gutter_pad,
        .sb_w = sb_w,
        .sb_track = wlx_text_field_sb_track(input_rect, border_inset, band.y, band.h),
        .hb_track = { band.x, band.y + band.h, band.w, sb_w },
        .sb_visible = sb_visible,
        .wrap_overflow = wrap_overflow,
        // The window build sizes itself from the pre-strip height: the
        // strip's visibility follows the window's reach flag, so a window
        // sized by the post-strip band would feed visibility back into its
        // own input and oscillate when a long line sits at the window's
        // bottom edge.
        .win_band_h = band.h,
    };
    if (wlx_editor_hbar_due(opt, state, mode, band.w))
        wlx_editor_band_take_hbar(&eb, opt, content_h);
    return eb;
}

// Retained-geometry environment: checked at the final band, before any
// consumer touches the store this frame. The sizing target is twice the
// window so scroll and caret lookups stay resident. An environment change
// also drops the wrapped bottom anchor: its row counts were taken under
// the old one. (The wrapped mode implies a store - it is embedded in the
// index the mode requires - so this is the one invalidation site.)
static void wlx_editor_geom_env_sync(WLX_Editor_State *state, WLX_Text_Geom_Store *geom,
    const WLX_Text_Geom_Env *env, float win_band_h)
{
    size_t vp_lines = env->line_h > 0.0f
        ? (size_t)(win_band_h / env->line_h) + 2 + WLX_EDITOR_OVERSCAN_LINES : 8;
    size_t want = vp_lines * WLX_TEXT_GEOM_STORE_SLACK < WLX_TEXT_GEOM_STORE_MIN
        ? (size_t)WLX_TEXT_GEOM_STORE_MIN
        : vp_lines * WLX_TEXT_GEOM_STORE_SLACK;
    if (!geom->env_seen || !wlx_text_geom_env_equal(&geom->env, env))
        state->bottom_valid = false;
    wlx_text_geom_env_check(geom, env, want);
}

// ----------------------------------------------------------------------------
// Stage 3: scroll
//
// The scroll limits from the anchor, then the wheel and thumb gestures.
// ----------------------------------------------------------------------------

// How far the unwrapped view may scroll sideways in a band of band_w: the
// scroll limit of the sketch below.
static float wlx_editor_scroll_x_limit(const WLX_Editor_State *state, float band_w)
{
    float limit_w = wlx_editor_h_extent(state);
    if (state->h_reach_open && limit_w < state->scroll_x + band_w * WLX_EDITOR_MEASURE_LOOKAHEAD_BANDS)
        limit_w = state->scroll_x + band_w * WLX_EDITOR_MEASURE_LOOKAHEAD_BANDS;
    return limit_w > band_w ? limit_w - band_w : 0.0f;
}

// Derive the frame's scroll state from the scroll anchor and the
// sticky max-seen width: scroll_y (pseudo-pixels under wrap), the
// vertical range, the horizontal scroll limit, and the horizontal
// thumb mapping range. An unwrapped anchor outside the range is put back
// into it, the one anchor write here.
//
// The two horizontal ranges (no-wrap) do different jobs:
//
//   x -> 0            measured reach          open extension
//        |==================|. . . . . . . . . . .|
//
//   scroll limit: the reach, extended to scroll_x + lookahead bands
//        while the open-reach flag holds, so the view can keep
//        moving into unmeasured content.
//   thumb range: max(reach, scroll_x + band w) - flag-free and
//        continuous in scroll_x, so the thumb cannot snap when the
//        flag flips at a long line's end.
//
// See docs/EDITOR_MODEL.md section 5 for why the split exists.
static void wlx_editor_scroll_limits(WLX_Editor_Call *f, WLX_Editor_Scroll *scr)
{
    WLX_Editor_State *state = f->state;
    const WLX_Editor_Band *eb = &f->eb;
    WLX_Editor_Mode mode = f->mode;
    size_t anchor_rows = scr->anchor_rows;
    float line_h = f->line_h;
    float *content_h = &f->content_h;
    float *scroll_y = &scr->scroll_y;
    float *max_scroll_y = &scr->max_scroll_y;
    float *max_scroll_x = &scr->max_scroll_x;
    float *h_content_w = &scr->h_content_w;
    WLX_Rect band = eb->band;

    // Wrapped mode scrolls in hard-line pseudo pixels (as if nothing
    // wrapped): thumb geometry and drag mapping stay exact at wrap
    // factor one and continuous elsewhere, while real row motion
    // (wheel, caret-follow, clamps) works on the anchor and re-derives
    // this value. The range ends at the bottom anchor's pseudo scroll,
    // not at line_count * line_h - band.h: a band of wrapped rows holds
    // fewer hard lines than a band of unwrapped ones, so that arithmetic
    // end sits lines above the real one, and a thumb ending there would
    // reach the track end with lines still below the view. Ending at the
    // anchor, the thumb hits the track end exactly at the document end
    // and leaves it on the first row back up; the thumb's content height
    // follows as range plus band.
    if (mode == WLX_EDITOR_MODE_WRAPPED) {
        *max_scroll_y = wlx_editor_wrap_bottom_pseudo(f);
        *content_h = *max_scroll_y + band.h;
    } else {
        *max_scroll_y = *content_h > band.h ? *content_h - band.h : 0.0f;
    }

    // Pixel scroll from the anchor, inside the exact content height
    // (wrapped: the pseudo scroll is a view of the anchor and clamps at
    // draw time instead, so the anchor round-trips exactly).
    if (mode == WLX_EDITOR_MODE_LINEAR) {
        wlx_editor_linear_clamp(f, scr);
    } else {
        *scroll_y = mode == WLX_EDITOR_MODE_WRAPPED
            ? wlx_editor_pseudo_scroll_y(f, anchor_rows)
            : ((float)state->first_line + state->y_frac) * line_h;
    }

    // Horizontal scroll limit: the sticky max-seen content extent,
    // extended one band past the current reach while a visible line is
    // still width-truncated (its true width is unknown until scrolled to).
    // Wrapped rows never overflow sideways: horizontal scroll is pinned
    // while the mode is on (the fields stay for toggling back).
    if (mode != WLX_EDITOR_MODE_LINEAR) state->scroll_x = 0.0f;
    *max_scroll_x = mode == WLX_EDITOR_MODE_LINEAR
        ? wlx_editor_scroll_x_limit(state, band.w) : 0.0f;
    state->scroll_x = wlx_clampf(state->scroll_x, 0.0f, *max_scroll_x);
    // Thumb range: only the content measured so far, never the open
    // extension. A reach-dependent range snaps when the flag flips at a
    // long line's end; this one is continuous in scroll_x. The window
    // build's one-band measure lookahead keeps it a band ahead of the
    // view while a line is still truncated, so the thumb always leaves
    // drag room toward unmeasured content.
    *h_content_w = wlx_editor_h_extent(state);
    if (*h_content_w < state->scroll_x + band.w)
        *h_content_w = state->scroll_x + band.w;
}

// The wheel on both axes: an overflowing editor under the pointer consumes the
// delta (wrapped: in row space through the anchor), and leaves it to the
// enclosing panel otherwise.
static void wlx_editor_scroll_wheel(const WLX_Editor_Call *f, WLX_Editor_Scroll *scr)
{
    WLX_Context *ctx = f->ctx;
    WLX_Editor_State *state = f->state;
    WLX_Interaction inter = f->inter;
    const WLX_Editor_Band *eb = &f->eb;
    WLX_Editor_Mode mode = f->mode;
    float max_scroll_y = scr->max_scroll_y;
    float max_scroll_x = scr->max_scroll_x;
    float *scroll_y = &scr->scroll_y;
    size_t *anchor_rows = &scr->anchor_rows;
    // Wheel: the editor under the pointer, with overflow on the wheel's axis,
    // owns the delta and consumes it (innermost scrollable wins); without
    // overflow the delta is left to the enclosing panel. Shift redirects the
    // wheel to the horizontal axis. The consume helper checks the delta and
    // the layer itself, and offers what the wheel would do (the input claims)
    // on frames without one too.
    if (wlx_wheel_on(ctx, inter)) {
        if (wlx_mod_down(ctx, WLX_MOD_SHIFT)) {
            wlx_wheel_consume(ctx, &state->scroll_x, max_scroll_x,
                WLX_WHEEL_SCROLL_SPEED);
        } else if (mode != WLX_EDITOR_MODE_LINEAR) {
            if (mode == WLX_EDITOR_MODE_WRAPPED && eb->wrap_overflow) {
                bool moves = ctx->input.wheel_delta != 0.0f && wlx_pointer_on_current_layer(ctx);
                if (moves) {
                    // Row-space scrolling: the wheel moves visual rows, not
                    // hard lines, so heavily wrapped regions scroll evenly.
                    // Overshoot past the last row is left for the window
                    // build's bottom clamp.
                    wlx_editor_anchor_scroll_rows(f,
                        -(ctx->input.wheel_delta * WLX_WHEEL_SCROLL_SPEED));
                    WLX_Editor_Piece p = wlx_editor_anchor_piece(f);
                    *anchor_rows = wlx_editor_wrap_piece_rows(f->wrap_inputs, &p);
                    *scroll_y = wlx_editor_pseudo_scroll_y(f, *anchor_rows);
                }
                // The pseudo scroll meets its range end exactly at the
                // document end (wlx_editor_wrap_bottom_pseudo), so the two
                // say which ways the next wheel would move the rows.
                wlx_wheel_offer(ctx, &ctx->input.wheel_delta, *scroll_y, max_scroll_y);
                if (moves) ctx->input.wheel_delta = 0.0f;
            }
        } else {
            float before = *scroll_y;
            wlx_wheel_consume(ctx, scroll_y, max_scroll_y,
                WLX_WHEEL_SCROLL_SPEED);
            if (*scroll_y != before)
                wlx_editor_anchor_set_scroll_y(f, *scroll_y);
        }
    }

    // Horizontal wheel (trackpad tilt/swipe): same ownership rule on the
    // horizontal axis; without horizontal overflow the delta is left to
    // the enclosing panel.
    if (wlx_wheel_on(ctx, inter)) {
        wlx_wheel_consume_x(ctx, &state->scroll_x, max_scroll_x,
            WLX_WHEEL_SCROLL_SPEED);
    }
}

// Frame scroll resolution: the wheel (Shift redirects to the horizontal
// axis; wrap scrolls row space through the anchor) and both scrollbar
// thumb gestures. Every gesture that moves the vertical scroll
// decomposes it into the anchor right here at its site; a wrapped drag
// to the track end anchors past the last row instead and lets the
// window build's structural backfill land the exact bottom anchor.
static void wlx_editor_scroll_resolve(const WLX_Editor_Call *f, WLX_Editor_Scroll *scr)
{
    WLX_Context *ctx = f->ctx;
    WLX_Editor_State *state = f->state;
    WLX_Interaction inter = f->inter;
    const WLX_Editor_Band *eb = &f->eb;
    WLX_Editor_Mode mode = f->mode;
    float content_h = f->content_h;
    float max_scroll_y = scr->max_scroll_y;
    float h_content_w = scr->h_content_w;
    float *scroll_y = &scr->scroll_y;
    wlx_editor_scroll_wheel(f, scr);

    // Scrollbar thumb drags on raw mouse primitives, resolved before
    // any caret handling so a thumb press never places the caret.
    if (eb->sb_visible && !inter.disabled) {
        WLX_Rect sb_rect = wlx_scrollbar_rect(eb->sb_track, content_h, *scroll_y, eb->sb_w);
        float drag_pos = -1.0f;
        *scroll_y = wlx_thumb_drag_update(ctx, eb->sb_track, sb_rect, true,
            max_scroll_y, *scroll_y, &state->caret.vbar, &drag_pos);
        // A wrapped view stays where it is under a thumb that is only pressed:
        // the thumb's place is too coarse a number to read the anchor back
        // from, once one line holds thousands of rows.
        bool pressed_only = mode == WLX_EDITOR_MODE_WRAPPED && !state->caret.vbar.moved
            && fabsf(drag_pos - (sb_rect.y - eb->sb_track.y)) < WLX_EDITOR_ROW_EPSILON;
        if (drag_pos >= 0.0f && !pressed_only) {
            if (mode == WLX_EDITOR_MODE_WRAPPED
                && drag_pos >= (eb->sb_track.h - sb_rect.h) - WLX_EDITOR_ROW_EPSILON) {
                // Track end always means the document end: anchor past
                // the last row and let the window build's structural
                // backfill land the exact bottom anchor.
                WLX_Editor_Piece p = wlx_editor_piece_last(f->wrap_inputs, f->idx);
                wlx_editor_anchor_set_piece(state, &p);
                state->first_row = wlx_editor_wrap_piece_rows(f->wrap_inputs, &p) - 1;
                state->y_frac = WLX_EDITOR_BOTTOM_ANCHOR_ROW_FRAC;
            } else if (mode != WLX_EDITOR_MODE_NONE) {
                // The drag flows through the pixel (wrapped: pseudo)
                // scroll and decomposes into the anchor here at the
                // gesture.
                wlx_editor_anchor_set_scroll_y(f, *scroll_y);
            }
        }
    } else {
        state->caret.vbar = (WLX_Thumb_Drag){0};
    }

    if (eb->hb_visible && !inter.disabled && h_content_w > 0.0f) {
        // A live drag maps through the range frozen at the press (the
        // live range follows the drag's own output: a held thumb
        // re-mapped through it makes the view creep or oscillate near a
        // long line's end); the thumb rect follows the mapping range.
        // While not dragging both ranges agree, so the press always
        // hits the live thumb.
        float map_w = h_content_w;
        if (state->hbar.active) {
            map_w = state->hbar.frozen_range;
            if (map_w < eb->band.w) map_w = eb->band.w;
        }
        WLX_Rect hb_rect = wlx_scrollbar_rect_h(eb->hb_track, eb->band.w, map_w, state->scroll_x);
        bool was_dragging = state->hbar.active;
        state->scroll_x = wlx_thumb_drag_update(ctx, eb->hb_track, hb_rect, false,
            map_w - eb->band.w, state->scroll_x, &state->hbar, NULL);
        if (!was_dragging && state->hbar.active)
            state->hbar.frozen_range = h_content_w;
    } else {
        state->hbar = (WLX_Thumb_Drag){0};
    }
}

// ----------------------------------------------------------------------------
// Stage 4: pointer
//
// Clicks and drags through the shared pointer driver: the hit, word bounds
// and drag auto-scroll.
// ----------------------------------------------------------------------------

// Pointer-driver hooks for the editor: hits resolve by index arithmetic
// (wrap: anchor-relative row walk; linear: line from the pixel scroll plus
// an on-demand record), never through the not-yet-built window, so presses
// and drags work anywhere in the document. The hooks close over the frame
// and its scroll transition.
typedef struct {
    const WLX_Editor_Call *f;
    WLX_Editor_Scroll *scr;
} WLX_Editor_Mouse_User;

static size_t wlx_editor_mouse_hit(void *user, float x, float y) {
    WLX_Editor_Mouse_User *u = (WLX_Editor_Mouse_User *)user;
    const WLX_Editor_Call *f = u->f;
    WLX_Rect band = f->eb.band;
    if (f->mode == WLX_EDITOR_MODE_WRAPPED) {
        return wlx_editor_wrap_hit(f->wrap_inputs, f->idx, wlx_editor_anchor_piece(f),
            f->state->first_row, f->state->y_frac, band, f->line_h, x, y);
    }
    ptrdiff_t hit_line = f->line_h > 0.0f
        ? (ptrdiff_t)((u->scr->scroll_y + (y - band.y)) / f->line_h) : 0;
    if (hit_line < 0) hit_line = 0;
    if (hit_line >= (ptrdiff_t)f->idx->count) hit_line = (ptrdiff_t)f->idx->count - 1;
    float content_x = x - (band.x - f->state->scroll_x);
    if (content_x < 0.0f) content_x = 0.0f;
    return wlx_editor_offset_at_x(&f->margs, f->line_h, f->idx, f->geom, (size_t)hit_line,
        f->state->scroll_x + band.w, band.w, content_x);
}

static void wlx_editor_mouse_word_bounds(void *user, size_t hit, size_t *start, size_t *end) {
    WLX_Editor_Mouse_User *u = (WLX_Editor_Mouse_User *)user;
    wlx_text_word_bounds(u->f->doc, u->f->doc_len, hit, start, end);
}

// Whether the wrapped view can still move toward an overshoot, asked of the
// anchor: it is past the document's start, or short of the bottom anchor, by
// more than half a pixel of a row. The scroll position would not do: it gives a
// line one line height however many rows the line has, and half a pixel of it
// can be hundreds of rows.
static bool wlx_editor_wrap_scroll_room(const WLX_Editor_Call *f, float over_y)
{
    const WLX_Editor_State *state = f->state;
    float slack = WLX_EDITOR_ROW_EPSILON / f->line_h;
    if (over_y < 0.0f) {
        return state->first_line > 0 || state->first_piece > 0 || state->first_row > 0
            || state->y_frac > slack;
    }
    size_t end_row = 0;
    float end_frac = 0.0f;
    WLX_Editor_Piece end = wlx_editor_wrap_bottom_anchor(f, &end_row, &end_frac, NULL);
    WLX_Editor_Piece at = wlx_editor_anchor_piece(f);
    if (at.start != end.start) return at.start < end.start;
    return (float)state->first_row + state->y_frac < (float)end_row + end_frac - slack;
}

static bool wlx_editor_mouse_auto_scroll(void *user, float over_x, float over_y, float dt) {
    WLX_Editor_Mouse_User *u = (WLX_Editor_Mouse_User *)user;
    const WLX_Editor_Call *f = u->f;
    WLX_Editor_State *state = f->state;
    bool room = false;
    if (f->mode == WLX_EDITOR_MODE_WRAPPED) {
        // Row-space auto-scroll: the overshoot accumulates through the
        // anchor fraction exactly like the wheel; overshoot past the end
        // is left for the bottom clamp.
        if (over_y != 0.0f && f->eb.wrap_overflow) {
            room = wlx_editor_wrap_scroll_room(f, over_y);
            wlx_editor_anchor_scroll_rows(f, over_y * WLX_TEXT_DRAG_SCROLL_GAIN * dt);
        }
    } else if (over_y != 0.0f && u->scr->max_scroll_y > 0.0f) {
        room = wlx_text_drag_scroll_room(u->scr->scroll_y, u->scr->max_scroll_y, over_y);
        u->scr->scroll_y += over_y * WLX_TEXT_DRAG_SCROLL_GAIN * dt;
        u->scr->scroll_y = wlx_clampf(u->scr->scroll_y, 0.0f, u->scr->max_scroll_y);
        wlx_editor_anchor_set_scroll_y(u->f, u->scr->scroll_y);
    }
    if (over_x != 0.0f && u->scr->max_scroll_x > 0.0f) {
        room = wlx_text_drag_scroll_room(state->scroll_x, u->scr->max_scroll_x, over_x) || room;
        state->scroll_x += over_x * WLX_TEXT_DRAG_SCROLL_GAIN * dt;
        state->scroll_x = wlx_clampf(state->scroll_x, 0.0f, u->scr->max_scroll_x);
    }
    return room;
}

// Caret and selection input for a focused editor: the geometry-dependent
// motion keys plus the pointer driver, gated by the scrollbar-strip and
// gutter press exclusions. All positions come from index arithmetic and
// on-demand single-line records, never from the (not yet built) window,
// so motion and hit-tests work anywhere in the document. Returns true
// when the caret or the selection changed.
static bool wlx_editor_caret_input(const WLX_Editor_Call *f, WLX_Editor_Scroll *scr)
{
    WLX_Context *ctx = f->ctx;
    WLX_Editor_State *state = f->state;
    WLX_Interaction inter = f->inter;
    const WLX_Line_Index *idx = f->idx;
    size_t doc_len = f->doc_len;
    float line_h = f->line_h;
    WLX_Rect input_rect = f->input_rect;
    const WLX_Editor_Band *eb = &f->eb;
    bool caret_moved = false;
    WLX_Rect band = eb->band;
    // While a composition string is in the buffer the keys and the pointer
    // belong to the input method.
    if (inter.focused && idx != NULL && idx->count > 0
        && !wlx_text_edit_composing(&state->caret)) {
        if (inter.just_focused) {
            state->caret.cursor_blink_time = 0.0f;
            state->caret.preferred_x_valid = false;
        }
        // The document may have changed under a held focus.
        if (state->caret.cursor_pos > doc_len) state->caret.cursor_pos = doc_len;
        if (state->caret.selection_anchor > doc_len) state->caret.selection_anchor = doc_len;

        size_t page_lines = line_h > 0.0f ? (size_t)(band.h / line_h) : 1;
        if (page_lines < 1) page_lines = 1;
        float motion_w = state->scroll_x + band.w;
        if (wlx_editor_handle_motion_keys(f, motion_w, page_lines)) {
            caret_moved = true;
        }

        // Mouse: click places the caret at the nearest boundary of the
        // line under the pointer (view arithmetic gives the line, one
        // on-demand record gives the column); repeated clicks widen to
        // word then all; dragging while held extends the selection.
        // Presses on the scrollbar strips belong to the thumb gestures.
        float mx = (float)ctx->input.mouse_x;
        float my = (float)ctx->input.mouse_y;
        bool sb_strip_hit = eb->sb_visible && wlx_rect_contains(
            (WLX_Rect){ eb->sb_track.x + eb->sb_track.w - eb->sb_w, eb->sb_track.y,
                        eb->sb_w, eb->sb_track.h }, mx, my);
        // The horizontal strip eats presses across the full widget
        // width and down to the widget's bottom edge: the corner
        // squares beside it and the border gap below it are not text,
        // and a press falling through would hit-test at the band's
        // bottom edge.
        bool hb_strip_hit = eb->hb_visible && wlx_rect_contains(
            (WLX_Rect){ input_rect.x, eb->hb_track.y, input_rect.w,
                        input_rect.y + input_rect.h - eb->hb_track.y }, mx, my);
        bool gutter_hit = eb->gutter_w > 0.0f && wlx_rect_contains(eb->gutter_rect, mx, my);
        bool press = ctx->input.mouse_clicked && !sb_strip_hit && !hb_strip_hit
            && !gutter_hit && !state->caret.vbar.active && !state->hbar.active
            && wlx_rect_contains(input_rect, mx, my);
        WLX_Editor_Mouse_User mouse_user = { .f = f, .scr = scr };
        WLX_Text_Mouse_Ops mouse_ops = {
            .user = &mouse_user,
            .hit = wlx_editor_mouse_hit,
            .word_bounds = wlx_editor_mouse_word_bounds,
            .auto_scroll = wlx_editor_mouse_auto_scroll,
            .clamp_drag_x = true,
        };
        if (wlx_text_edit_handle_mouse(ctx, &state->caret, band, doc_len,
                wlx_mod_down(ctx, WLX_MOD_SHIFT), press, &mouse_ops)) {
            caret_moved = true;
        }
    } else {
        wlx_text_edit_gesture_end(&state->caret);
    }
    return caret_moved;
}

// ----------------------------------------------------------------------------
// Stage 5: reveal
//
// Bringing a target into view, wrapped and unwrapped: the caret, after it
// moved, or a request's range.
// ----------------------------------------------------------------------------

// Whole rows the band holds, within the row tolerance: 0 when it is shorter
// than one.
static size_t wlx_editor_band_rows(const WLX_Editor_Call *f)
{
    return (size_t)((f->eb.band.h + WLX_EDITOR_ROW_EPSILON) / f->line_h);
}

// The document line and offset a target ends on: its last text unit's. An
// end at the start of a line or a row belongs to the text before it.
static size_t wlx_editor_target_last(const WLX_Editor_Call *f, const WLX_Editor_Target *t,
    size_t *last)
{
    *last = t->start;
    if (t->end > t->start) {
        *last = wlx_text_unit_prev(f->doc, f->doc_len, t->end);
        if (*last < t->start) *last = t->start;
    }
    return wlx_line_index_line_of(f->idx, *last);
}

// Bring a target into view, wrapped: rows above the window anchor to its
// top; rows below bottom-align via the backward fill, which doubles as the
// far-jump re-anchor (Ctrl+End) - the line-distance early-out keeps the walk
// O(viewport). Neither the caret nor the selection changes. The anchor row
// itself counts as above while y_frac hides part of it: the bottom anchor of
// a document a fraction of a row taller than the band is (0, 0, y_frac), and
// a Ctrl+Home onto that row would otherwise leave the first line cut off. A
// target with more rows than the band holds shows from its first; so does
// any target in a band shorter than a row, where revealing the top and
// bottom-aligning would undo each other on every caret move. (A drag that is
// auto-scrolling skips the caret's follow at the call site.) A centred
// target that does not show whole gets as many rows above it as below, the
// odd one below, again through the backward fill; the window build's bottom
// clamp covers the document's end.
static void wlx_editor_reveal_wrapped(const WLX_Editor_Call *f, const WLX_Editor_Target *t)
{
    const WLX_Text_Build_Inputs *wrap_inputs = f->wrap_inputs;
    const WLX_Line_Index *idx = f->idx;
    WLX_Editor_State *state = f->state;
    float band_h = f->eb.band.h;
    float line_h = f->line_h;
    size_t band_rows = wlx_editor_band_rows(f);
    WLX_Text_Line_Record rec;
    WLX_Editor_Piece p = wlx_editor_piece_of(wrap_inputs, idx, t->start);
    size_t row = wlx_editor_wrap_caret_row(wrap_inputs, &p, t->start, &rec);
    size_t last = 0;
    (void)wlx_editor_target_last(f, t, &last);
    WLX_Editor_Piece last_p = wlx_editor_piece_of(wrap_inputs, idx, last);
    size_t last_row = last == t->start ? row
        : wlx_editor_wrap_caret_row(wrap_inputs, &last_p, last, &rec);

    // Rows of the target, counted no further than one past the band.
    size_t rows = 1;
    if (last_p.line - p.line > band_rows) {
        rows = band_rows + 1;
    } else {
        for (WLX_Editor_Piece q = p; q.start < last_p.start && rows <= band_rows + row;
             (void)wlx_editor_piece_next(wrap_inputs, idx, &q))
            rows += wlx_editor_wrap_piece_rows(wrap_inputs, &q);
        rows = rows + last_row - row;
    }

    WLX_Editor_Piece first = wlx_editor_anchor_piece(f);
    bool above = p.start < first.start
        || (p.start == first.start
            && (row < state->first_row
                || (row == state->first_row
                    && state->y_frac * line_h > WLX_EDITOR_ROW_EPSILON)));
    bool below = false;
    if (!above) {
        size_t rows_between = 0;
        size_t reach = (size_t)(band_h / line_h) + WLX_EDITOR_FAR_JUMP_SLACK_ROWS;
        bool far = last_p.line - first.line > reach;
        for (WLX_Editor_Piece q = first; q.start < last_p.start && !far;
             (void)wlx_editor_piece_next(wrap_inputs, idx, &q)) {
            rows_between += wlx_editor_wrap_piece_rows(wrap_inputs, &q);
            far = rows_between > reach + state->first_row;
        }
        if (!far) rows_between = rows_between + last_row - state->first_row;
        float bottom = ((float)rows_between + 1.0f - state->y_frac) * line_h;
        below = far || bottom > band_h + WLX_EDITOR_ROW_EPSILON;
    }
    if (!above && !below) return;

    state->y_frac = 0.0f;
    if (rows <= band_rows && t->center) {
        (void)wlx_editor_wrap_fill_backward(wrap_inputs, idx, &p, row,
            (band_rows - rows) / 2 + 1, &state->first_row);
    } else if (rows <= band_rows && below) {
        size_t need = (size_t)ceilf(band_h / line_h);
        size_t a_row = 0;
        float y_frac = 0.0f;
        size_t got = wlx_editor_bottom_align(f, &last_p, last_row, need, &a_row, &y_frac);
        bool filled = got >= need && need > 0;
        p = filled ? last_p : wlx_editor_piece_at(wrap_inputs, idx, 0, 0);
        state->first_row = filled ? a_row : 0;
        state->y_frac = filled ? y_frac : 0.0f;
    } else {
        state->first_row = row;
    }
    wlx_editor_anchor_set_piece(state, &p);
}

// Bring a target's columns into view, unwrapped: scroll_x against the x of
// its start and of its end on the start's line, with room for a caret past
// the end. Both ends are asked of the store before either is read, the start
// last, so one measure origin serves them; an end past that origin's reach
// reads as the edge of it, and the start shows. A centred target that does
// not show whole sends the view to the line's start when it shows there, and
// is centred otherwise; wlx_editor_settle takes back what a short line does
// not fill.
static void wlx_editor_reveal_linear_x(const WLX_Editor_Call *f, const WLX_Editor_Target *t,
    size_t line)
{
    WLX_Editor_State *state = f->state;
    const WLX_Line_Index *idx = f->idx;
    float band_w = f->eb.band.w;
    size_t line_start = idx->offsets[line];
    size_t line_next = wlx_line_index_next(idx, line, f->doc_len);
    size_t text_end = wlx_editor_line_text_end(f->doc, f->doc_len, idx, line);
    size_t start = t->start < text_end ? t->start : text_end;
    size_t end = t->end < text_end ? t->end : text_end;
    if (end > start)
        (void)wlx_editor_caret_x(&f->margs, f->geom, line_next, line_start, end, WLX_TEXT_X_ANCHORED);
    float left = wlx_editor_caret_x(&f->margs, f->geom, line_next, line_start, start,
        WLX_TEXT_X_ANCHORED);
    float right = left;
    if (end > start)
        right = wlx_editor_caret_x(&f->margs, f->geom, line_next, line_start, end,
            WLX_TEXT_X_PASSIVE);
    if (right < left) right = left;
    right += WLX_TEXT_CARET_ROOM;

    if (left >= state->scroll_x && right <= state->scroll_x + band_w) return;
    float w = right - left;
    // The new scroll may exceed the current max: the measured reach opens as
    // the next build sees the deeper prefix.
    if (w >= band_w) state->scroll_x = left;
    else if (t->center) state->scroll_x = right <= band_w ? 0.0f : left - (band_w - w) * 0.5f;
    else if (left < state->scroll_x) state->scroll_x = left;
    else state->scroll_x = right - band_w;
    if (state->scroll_x < 0.0f) state->scroll_x = 0.0f;
}

// Bring a target into view, unwrapped, on both axes: the rows under the
// rules of the wrapped reveal, with a line for a row, then the columns. It
// works in lines from the anchor, not in pixels from the document's top:
// those are too coarse in a float at a million lines to tell a line that
// just shows whole from one that does not.
static void wlx_editor_reveal_linear(const WLX_Editor_Call *f, WLX_Editor_Scroll *scr,
    const WLX_Editor_Target *t)
{
    WLX_Editor_State *state = f->state;
    float line_h = f->line_h;
    size_t band_rows = wlx_editor_band_rows(f);
    size_t line = wlx_line_index_line_of(f->idx, t->start);
    size_t last = 0;
    size_t last_line = wlx_editor_target_last(f, t, &last);
    size_t rows = last_line - line + 1;

    float top = ((float)((ptrdiff_t)line - (ptrdiff_t)state->first_line)
        - state->y_frac) * line_h;
    float bottom = ((float)((ptrdiff_t)last_line - (ptrdiff_t)state->first_line)
        + 1.0f - state->y_frac) * line_h;
    bool above = top < -WLX_EDITOR_ROW_EPSILON;
    bool below = bottom > f->eb.band.h + WLX_EDITOR_ROW_EPSILON;
    if (above || below) {
        size_t lead = rows <= band_rows && t->center ? (band_rows - rows) / 2 : 0;
        if (rows <= band_rows && !t->center && !above) {
            wlx_editor_linear_bottom_align(f, last_line, &state->first_line, &state->y_frac);
        } else {
            state->first_line = line > lead ? line - lead : 0;
            state->y_frac = 0.0f;
        }
        wlx_editor_linear_clamp(f, scr);
    }
    wlx_editor_reveal_linear_x(f, t, line);
}

static void wlx_editor_reveal(const WLX_Editor_Call *f, WLX_Editor_Scroll *scr,
    const WLX_Editor_Target *t)
{
    if (!t->active) return;
    if (f->mode == WLX_EDITOR_MODE_WRAPPED) wlx_editor_reveal_wrapped(f, t);
    else if (f->mode == WLX_EDITOR_MODE_LINEAR) wlx_editor_reveal_linear(f, scr, t);
}

// ----------------------------------------------------------------------------
// Stage 6: window build
//
// The records of the visible band plus overscan, wrapped and unwrapped.
// ----------------------------------------------------------------------------

// Wrapped window build: stream rows from the anchor piece's start, discard
// the rows above first_row, and fill the band plus overscan. A second pass
// runs only when the first shows the document tail ending above the band's
// bottom edge - the anchor then moves to the bottom anchor so the last row
// lands exactly on it (the bottom clamp is structural, there being no
// exact wrapped content height to clamp against). That second pass is the
// one place the anchor
// is rewritten mid-build: everything before the build consumed the old
// anchor already, and everything after (records, gutter, caret, scrollbar)
// reads the corrected one, so the correction must happen here and nowhere
// later. Returns the row count; *out_lines receives the frame's records
// and *scroll_y the final pseudo scroll for the trailing scrollbar draw.
static size_t wlx_editor_window_build_wrapped(const WLX_Editor_Call *f,
    WLX_Editor_Scroll *scr, WLX_Text_Line_Record **out_lines)
{
    WLX_Context *ctx = f->ctx;
    WLX_Editor_State *state = f->state;
    const WLX_Line_Index *idx = f->idx;
    // The build narrows the inputs to each piece as it walks, on its own copy:
    // the frame's wrap inputs stay as the frame set them.
    WLX_Text_Build_Inputs build_inputs = *f->wrap_inputs;
    WLX_Text_Build_Inputs *wrap_inputs = &build_inputs;
    const char *doc = f->doc;
    size_t doc_len = f->doc_len;
    WLX_Rect band = f->eb.band;
    float win_band_h = f->eb.win_band_h;
    float line_h = f->line_h;
    float max_scroll_y = scr->max_scroll_y;
    float *scroll_y = &scr->scroll_y;
    size_t win_count = 0;
    bool wrap_at_bottom = false;
    size_t viewport_rows = (size_t)(win_band_h / line_h) + 2;
    size_t win_cap = viewport_rows + WLX_EDITOR_OVERSCAN_LINES;
    WLX_Text_Line_Record *lines = wlx_text_line_scratch(ctx, win_cap > 0 ? win_cap : 1);
    for (int pass = 0; lines != NULL && win_cap > 0 && pass < 2; pass++) {
        win_count = 0;
        WLX_Editor_Piece p = wlx_editor_anchor_piece(f);
        size_t line_offset = p.start;
        bool append_empty = line_offset == doc_len && doc_len > 0
            && wlx_text_hard_line_start_at(doc, doc_len, line_offset);
        size_t to_skip = state->first_row;
        WLX_Text_Build_Cursor cursor;
        wlx_editor_piece_inputs(f->wrap_inputs, p.start, p.end, wrap_inputs, &cursor);
        while (win_count < win_cap) {   // no row more: it could be a new piece's
            WLX_Text_Build_Step step = wlx_text_build_step(wrap_inputs, &cursor,
                line_offset, append_empty);
            if (!step.produced) break;
            if (to_skip > 0) to_skip--;
            else lines[win_count++] = step.line;
            line_offset = step.next_offset;
            append_empty = step.append_trailing_empty_line;
            if (line_offset >= p.end && wlx_editor_piece_next(f->wrap_inputs, idx, &p))
                wlx_editor_piece_inputs(f->wrap_inputs, p.start, p.end, wrap_inputs, &cursor);
        }

        float rows_h = (float)win_count * line_h - state->y_frac * line_h;
        bool tail_in = win_count > 0 && lines[win_count - 1].source_end >= doc_len;
        bool over_end = tail_in && rows_h < band.h - WLX_EDITOR_ROW_EPSILON;
        if (pass == 0 && over_end
            && !(state->first_line == 0 && state->first_piece == 0 && state->first_row == 0
                 && state->y_frac <= 0.0f)) {
            p = wlx_editor_wrap_bottom_anchor(f, &state->first_row, &state->y_frac, NULL);
            wlx_editor_anchor_set_piece(state, &p);
            wrap_at_bottom = true;
            continue;
        }
        wrap_at_bottom = wrap_at_bottom || (tail_in && rows_h <= band.h + WLX_EDITOR_ROW_EPSILON);
        break;
    }

    float band_top = band.y - state->y_frac * line_h;
    for (size_t i = 0; i < win_count; i++) {
        lines[i].origin_x = band.x;
        lines[i].origin_y = band_top + (float)i * line_h;
    }
    state->h_reach_open = false;

    // Final pseudo scroll for the trailing scrollbar draw; the
    // bottom anchor always reads as the track end.
    WLX_Editor_Piece anchor = wlx_editor_anchor_piece(f);
    size_t anchor_rows = wlx_editor_wrap_piece_rows(f->wrap_inputs, &anchor);
    *scroll_y = wrap_at_bottom ? max_scroll_y
        : wlx_editor_pseudo_scroll_y(f, anchor_rows);
    *scroll_y = wlx_clampf(*scroll_y, 0.0f, max_scroll_y);

    *out_lines = lines;
    return win_count;
}

// Linear window build: only the visible lines (plus overscan) become line
// records, through the from-offset truncate-and-continue pipeline, then
// re-anchored to the band. The virtual width is scroll_x plus two bands:
// one band shows, the second is measured ahead so the max-seen width stays
// a band past the view while a line is still truncated - without the
// lookahead the thumb range collapses onto the reach and the thumb fills
// the track at scroll_x 0 with no room to drag. Grows the sticky max-seen
// width and rewrites the reach flag from the built records. Returns the
// record count; *out_lines receives the frame's records.
static size_t wlx_editor_window_build_linear(const WLX_Editor_Call *f,
    WLX_Text_Line_Record **out_lines)
{
    WLX_Context *ctx = f->ctx;
    WLX_Editor_State *state = f->state;
    const WLX_Line_Index *idx = f->idx;
    WLX_Text_Geom_Store *geom = f->geom;
    const char *doc = f->doc;
    size_t doc_len = f->doc_len;
    WLX_Text_Style ts = f->ts;
    float tab_advance = f->tab_advance;
    float line_h = f->line_h;
    float content_h = f->content_h;
    WLX_Rect band = f->eb.band;
    float win_band_h = f->eb.win_band_h;
    size_t line_count = f->line_count;
    size_t win_count = 0;
    size_t viewport_lines = (size_t)(win_band_h / line_h) + 2;
    size_t win_cap = viewport_lines + WLX_EDITOR_OVERSCAN_LINES;
    size_t remaining = line_count - state->first_line;
    if (win_cap > remaining) win_cap = remaining;
    WLX_Text_Line_Record *lines = wlx_text_line_scratch(ctx, win_cap > 0 ? win_cap : 1);
    if (lines != NULL && win_cap > 0) {
        WLX_Text_Build_Inputs inputs = {
            .ctx = ctx,
            .text = doc,
            .length = doc_len,
            .style = ts,
            .rect = { 0, 0, state->scroll_x + band.w * WLX_EDITOR_MEASURE_LOOKAHEAD_BANDS, content_h },
            .mode = WLX_TEXT_BUILD_EDITOR_LINE,
            .line_h = line_h,
            .text_unit_cap = WLX_TEXT_LINE_MAX_UNITS,
            .tab_advance = tab_advance,
            .geom = geom,
            .view_x = state->scroll_x,
            .view_w = band.w,
        };
        // One record per index line: in truncate-and-continue mode every
        // step starts at a hard line start and covers the whole line, so
        // the per-line loop produces exactly the records a single
        // build-from would - and can hand each step its true next-line
        // start, which both the tail skip and the retained store key on.
        WLX_Text_Build_Cursor cursor = { .text_unit_count = 0 };
        float band_top = band.y - state->y_frac * line_h;
        float win_max_w = 0.0f;
        bool reach_open = false;
        for (size_t i = 0; i < win_cap; i++) {
            size_t line = state->first_line + i;
            size_t line_offset = idx->offsets[line];
            inputs.known_line_next = line + 1 < line_count
                ? idx->offsets[line + 1] : doc_len;
            bool trailing = line_offset == doc_len;
            WLX_Text_Build_Step step = wlx_text_build_step(&inputs, &cursor,
                line_offset, trailing);
            if (!step.produced) break;
            // A record entering its line at a deeper measure origin is
            // placed (and its width reported) at the origin's frozen
            // content-space x; everything the origin skipped counts into
            // the sticky max-seen width as that estimate, keeping the
            // monotone contract on estimated-absolute x.
            float rec_x = 0.0f;
            if (geom != NULL && step.line.visible_start > step.line.source_start) {
                WLX_Text_Geom_Entry *e = wlx_text_geom_find(geom,
                    step.line.source_start, inputs.known_line_next);
                if (e != NULL
                    && step.line.visible_start == wlx_text_geom_origin_abs(e))
                    rec_x = e->origin_x;
            }
            step.line.origin_x = band.x - state->scroll_x + rec_x;
            step.line.origin_y = band_top + (float)win_count * line_h;
            if (rec_x + step.line.measured_w > win_max_w)
                win_max_w = rec_x + step.line.measured_w;
            if (!reach_open && wlx_editor_record_reach_open(&step.line))
                reach_open = true;
            lines[win_count++] = step.line;
        }
        if (win_max_w > state->max_line_w) state->max_line_w = win_max_w;
        state->h_reach_open = reach_open;
    }
    *out_lines = lines;
    return win_count;
}

// ----------------------------------------------------------------------------
// Stage 7: draw
//
// The record piece drawer (tab boundaries and colour spans), the span
// backgrounds, the window's text, the composition, the gutter, the caret and
// the scrollbars.
// ----------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Record piece drawer: tab boundaries and colour spans
// ---------------------------------------------------------------------------
//
// Draws one visible record as pieces cut at two boundary sets: the tab
// boundaries of tab expansion and the edges of the colour spans an
// optional callback names. Per record the cheapest authoritative tier
// wins:
//
//   1. no tab and no interior span edge -> one draw call for the run
//   2. a covering entry validates every
//      tab boundary                     -> pieces drawn at the stored
//                                          advances (zero backend measures)
//   3. otherwise                        -> each span placed at the
//                                          record-x rule (the prefix
//                                          measure from the record's
//                                          start, as caret and selection),
//                                          its tab segments measured
//
// Piece x replays in the record-relative frame both wrap modes share. A
// passive consumer: reads the entry the caller found, never moves a
// measure origin, retains nothing. With no callback the record is one
// span in the record's colour, which is exactly the tab walk.
//
// A callback's answer is enforced before it is used: the end is clipped to
// the document and to the record's visible end, advanced one text unit when
// it does not progress (wlx_text_span_ask), and snapped forward to a unit
// boundary, so a grapheme cluster never draws in two colours
// (wlx_text_span_at). A zero colour draws in the
// record's style colour; a non-zero colour takes the theme's disabled
// shift and the widget's effective opacity, the two transforms the
// widget's own colours went through.

// An answer that does not advance or points past the document is an
// application bug: asserted under WLX_DEBUG, clamped in release. A test
// that exercises the clamp pre-defines the macro.
#ifndef WLX_TEXT_SPAN_ASSERT
  #ifdef WLX_DEBUG
    #define WLX_TEXT_SPAN_ASSERT(cond) assert(cond)
  #else
    #define WLX_TEXT_SPAN_ASSERT(cond) ((void)0)
  #endif
#endif

typedef struct {
    WLX_Context *ctx;
    const char *text;
    size_t len;
    const WLX_Text_Line_Record *line;
    WLX_Text_Style ts;                  // the record's style; ts.color is the base colour
    float tab_advance;
    const WLX_Text_Geom_Entry *entry;   // the covering entry, or NULL to measure
    size_t line_index;                  // hard line facts the query carries
    size_t line_start;
    size_t line_next;
    WLX_Text_Span_Color_Fn span_color;  // the callback asked; NULL -> one span, no colour
    void *span_user;
    const WLX_Theme *theme;
    bool disabled;
    float opacity;                      // the widget's effective opacity
} WLX_Text_Span_Draw_Args;

static inline WLX_Color wlx_text_span_piece_color(const WLX_Text_Span_Draw_Args *a, WLX_Color c) {
    if (wlx_color_is_zero(c)) return a->ts.color;
    if (a->disabled && a->theme != NULL && !wlx_is_float_unset(a->theme->disabled_brightness))
        c = wlx_color_brightness(c, a->theme->disabled_brightness);
    return wlx_color_apply_opacity(c, a->opacity);
}

// Record-relative x at `to` by the measuring rule from `x` at `from`:
// segment measures between tabs, next-tab-stop rounding at each tab.
static float wlx_text_span_measure_to(const WLX_Text_Span_Draw_Args *a,
    size_t from, size_t to, float x, bool has_tab)
{
    if (!has_tab) {
        float w = 0.0f, h = 0.0f;
        wlx_measure_text_range(a->ctx, a->text, a->len, from, to, a->ts, &w, &h);
        return x + w;
    }
    (void)wlx_text_tab_walk(a->ctx, a->text, a->len, a->ts, a->tab_advance, from, to, &x, NULL);
    return x;
}

// Ask the callback about the text from pos: the colour it answers, and the
// end of that span, clipped to the document and to the record's visible end.
// An end that does not advance past pos moves on by one unit. The end lies
// where the answer put it, inside a cluster too. Without a callback the
// record is one span and *color stays as it came.
static size_t wlx_text_span_ask(const WLX_Text_Span_Draw_Args *a, size_t pos, size_t ve,
    WLX_Color *color)
{
    if (a->span_color == NULL) return ve;
    const char *text = a->text;
    size_t len = a->len;
    WLX_Text_Span_Query q = {
        .text = text, .length = len, .line = a->line_index,
        .line_start = a->line_start, .line_next = a->line_next,
        .offset = pos, .limit = ve,
    };
    size_t end = ve;
    *color = a->span_color(&q, &end, a->span_user);
    WLX_TEXT_SPAN_ASSERT(end > pos && end <= len
        && "span callback: the span end must advance past the offset and stay inside the document");
    if (end > len) end = len;
    if (end <= pos) end = wlx_text_unit_next(text, len, pos);
    return end < ve ? end : ve;
}

// The span that starts at the unit boundary pos, for drawing text: its
// colour (zero without a callback) and its end snapped up to a unit
// boundary; an end that cannot advance past pos returns pos.
static size_t wlx_text_span_at(const WLX_Text_Span_Draw_Args *a, size_t pos, size_t ve,
    WLX_Color *color)
{
    size_t end = wlx_text_unit_ceil(a->text, a->len, wlx_text_span_ask(a, pos, ve, color));
    return end < ve ? end : ve;
}

static void wlx_text_draw_record_spans(const WLX_Text_Span_Draw_Args *a)
{
    WLX_Context *ctx = a->ctx;
    const WLX_Text_Line_Record *line = a->line;
    const char *text = a->text;
    size_t len = a->len;
    const WLX_Text_Geom_Entry *e = a->entry;
    size_t vs = line->visible_start;
    size_t ve = line->visible_end;
    if (vs >= ve) return;

    // Tab presence: definitive from a covering entry's first-tab fact
    // (absent when the line's first measured tab is missing or at/after
    // the record's end; a first tab before the record start, an earlier
    // wrapped row, leaves presence unknown and the segment walk below
    // degenerates to whole pieces), else a byte scan.
    bool has_tab = false;
    if (a->tab_advance > 0.0f) {
        if (e != NULL) {
            has_tab = wlx_text_pen_has_tab(wlx_text_geom_first_tab_abs(e), ve);
        } else {
            for (size_t b = vs; b < ve; b++) {
                if (text[b] == '\t') { has_tab = true; break; }
            }
        }
    }
    // Every tab's unit boundary must be a stored unit end before the
    // stored advances place anything; a mismatch measures the record.
    bool replay = e != NULL;
    if (replay && has_tab) {
        for (size_t b = vs; b < ve && replay; b++) {
            if (text[b] == '\t'
                && wlx_text_geom_unit_index(e, b + 1 - e->line_start) == SIZE_MAX)
                replay = false;
        }
    }

    WLX_Text_Measure_Args m = { ctx, text, len, a->ts, a->tab_advance, line->line_h };
    float x = 0.0f;
    size_t pos = vs;
    while (pos < ve) {
        WLX_Color color = {0};
        size_t end = wlx_text_span_at(a, pos, ve, &color);
        if (end <= pos) break;

        WLX_Text_Style pts = a->ts;
        pts.color = wlx_text_span_piece_color(a, color);
        float span_x = x;
        if (!has_tab) {
            wlx_draw_text_range(ctx, text, len, pos, end, line->origin_x + x, line->origin_y, pts);
        } else {
            // A tab is a single-byte unit, so the advance at its unit end
            // is the following segment's tab-stop start in the record's
            // frame; the validation above proved every tab's boundary.
            size_t p = pos;
            WLX_Text_Tab_Seg seg;
            while (wlx_text_tab_seg_next(text, end, &p, &seg)) {
                if (seg.end > seg.start) {
                    wlx_draw_text_range(ctx, text, len, seg.start, seg.end,
                        line->origin_x + x, line->origin_y, pts);
                    if (!replay) {
                        float seg_w = 0.0f, seg_h = 0.0f;
                        wlx_measure_text_range(ctx, text, len, seg.start, seg.end, a->ts, &seg_w, &seg_h);
                        x += seg_w;
                    }
                }
                if (seg.tab_after) {
                    if (replay) wlx_text_geom_advance_at(e, seg.end + 1 - e->line_start, &x);
                    else x = wlx_tab_stop_next(x, a->tab_advance);
                }
            }
        }
        if (end >= ve) break;
        // x at the span end for the next span: a stored unit end under
        // replay (the end is a unit boundary of the same predicate that
        // produced the entry's unit ends, so a miss is a defect), else the
        // record-x rule the caret and the selection read: the prefix
        // measure from the record's start. A sum of the spans' own widths
        // would drift from it by the kerning at each span edge.
        bool placed = replay && wlx_text_geom_advance_at(e, end - e->line_start, &x);
        if (replay && !placed) {
            WLX_TEXT_SPAN_ASSERT(false && "span edge is not a stored unit end");
            replay = false;
        }
        if (!placed && !wlx_text_record_x_at(&m, NULL, vs, end, &x)) {
            x = wlx_text_span_measure_to(a, pos, end, span_x, has_tab);
        }
        pos = end;
    }
}

// The span drawing arguments every record of the frame shares, for one
// callback (NULL = none). wlx_editor_span_record fills in the rest.
static WLX_Text_Span_Draw_Args wlx_editor_span_args(const WLX_Editor_Call *f,
    WLX_Text_Span_Color_Fn fn, void *user)
{
    WLX_Text_Span_Draw_Args args = {
        .ctx = f->ctx, .text = f->doc, .len = f->doc_len, .ts = f->ts,
        .tab_advance = f->tab_advance,
        .span_color = fn, .span_user = user,
        .theme = f->ctx->theme, .disabled = f->opt->disabled, .opacity = f->opt->opacity,
    };
    return args;
}

// Point the arguments at one window record: its hard line, and the covering
// entry its stored advances come from. The entry must span the record's
// range within its measured span ([origin_rel, scan_rel)) or its tab answer
// and advances are not authoritative for this record. False for a record
// that shows no text: an empty one, or one outside the band.
static bool wlx_editor_span_record(const WLX_Editor_Call *f,
    const WLX_Text_Line_Record *line, WLX_Text_Span_Draw_Args *args)
{
    WLX_Rect band = f->eb.band;
    const WLX_Line_Index *idx = f->idx;
    if (line->empty_visual) return false;
    if (!(line->origin_y + line->line_h > band.y && line->origin_y < band.y + band.h)) return false;

    args->line = line;
    args->entry = NULL;
    args->line_index = 0;
    args->line_start = 0;
    args->line_next = args->len;
    if (idx != NULL && idx->count > 0) {
        size_t li = wlx_line_index_line_of(idx, line->visible_start);
        args->line_index = li;
        args->line_start = idx->offsets[li];
        args->line_next = wlx_line_index_next(idx, li, args->len);
    }
    if (f->geom != NULL) args->entry = wlx_text_geom_covering(f->geom, line);
    return true;
}

// The rectangle behind the bytes [lo, hi) of the arguments' record, the one a
// selection of those bytes has: the record's height, between the two x the
// edge rule gives (wlx_text_record_x_at), both stored or both measured. False
// when the range has no width.
static bool wlx_text_span_rect(const WLX_Text_Span_Draw_Args *a, size_t lo, size_t hi,
    WLX_Rect *out)
{
    if (lo >= hi) return false;
    const WLX_Text_Line_Record *line = a->line;
    size_t start = line->visible_start;
    float x0 = 0.0f, x1 = 0.0f;
    bool stored = a->entry != NULL
        && wlx_text_record_x_at(NULL, a->entry, start, lo, &x0)
        && wlx_text_record_x_at(NULL, a->entry, start, hi, &x1);
    if (!stored) {
        WLX_Text_Measure_Args m = { a->ctx, a->text, a->len, a->ts, a->tab_advance, line->line_h };
        if (!wlx_text_record_x_at(&m, NULL, start, lo, &x0)
            || !wlx_text_record_x_at(&m, NULL, start, hi, &x1)) return false;
    }
    if (x1 <= x0) return false;
    *out = (WLX_Rect){ line->origin_x + x0, line->origin_y, x1 - x0, line->line_h };
    return true;
}

// Where the stored units that end at or before x, from the record's start, end
// themselves; the record's start when there is none. Stored advances never
// decrease, so it is looked up.
static size_t wlx_text_span_stored_at(const WLX_Text_Span_Draw_Args *a, float x)
{
    const WLX_Text_Geom_Entry *e = a->entry;
    size_t lo = 0, hi = e->units;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (e->advances[mid] <= x) lo = mid + 1; else hi = mid;
    }
    return lo > 0 ? e->line_start + e->unit_ends[lo - 1] : a->line->visible_start;
}

// The bytes of the arguments' record that show in the band, widened to whole
// units. An unwrapped record can start far left of the view and end far right
// of it, so its edges are looked up in the stored advances. A wrapped row is
// taken whole: it is about as wide as the view, and its entry holds the advances
// of all the line's rows, each from its own start. So is a record without one.
static void wlx_editor_span_in_view(const WLX_Editor_Call *f,
    const WLX_Text_Span_Draw_Args *a, size_t *start, size_t *end)
{
    const WLX_Text_Line_Record *line = a->line;
    *start = line->visible_start;
    *end = line->visible_end;
    if (f->mode != WLX_EDITOR_MODE_LINEAR || a->entry == NULL) return;
    float left = f->eb.band.x - line->origin_x;
    size_t lo = wlx_text_span_stored_at(a, left);
    size_t hi = wlx_text_unit_next(a->text, a->len, wlx_text_span_stored_at(a, left + f->eb.band.w));
    if (lo > *start) *start = lo < *end ? lo : *end;
    if (hi < *end) *end = hi;
}

// The span backgrounds of the window records, under the selection and the
// text. They are drawn by themselves, so the text is never cut at a
// background's edge and draws as it does without them. Only the text in view
// is asked about. The walk follows the callback's own ends and only the
// rectangle widens to whole clusters: a span that lies inside one still shows,
// and a cluster two spans share is painted once, by the first - the answers
// after it inside the same cluster are passed over, so a cluster's ends are
// looked up once however many spans it holds. The clip opens with the first
// rectangle, so spans that paint nothing record nothing.
static void wlx_editor_draw_backgrounds(const WLX_Editor_Call *f,
    const WLX_Text_Line_Record *lines, size_t count)
{
    WLX_Rect band = f->eb.band;
    const char *doc = f->doc;
    size_t len = f->doc_len;
    if (f->opt->span_back_color == NULL || lines == NULL || len == 0) return;

    WLX_Text_Span_Draw_Args args = wlx_editor_span_args(f,
        f->opt->span_back_color, f->opt->span_back_color_user);
    WLX_Scissor_Scope sc = {0};
    bool clipped = false;
    for (size_t i = 0; i < count; i++) {
        if (!wlx_editor_span_record(f, &lines[i], &args)) continue;
        size_t ve = lines[i].visible_end;
        size_t pos, stop;
        wlx_editor_span_in_view(f, &args, &pos, &stop);
        size_t painted = pos;   // up to here nothing more is painted; a cluster's end
        while (pos < stop) {
            WLX_Color color = {0};
            size_t from = pos;
            pos = wlx_text_span_ask(&args, from, ve, &color);
            if (pos <= from) break;
            if (color.a != 0) color = wlx_text_span_piece_color(&args, color);
            if (color.a == 0 || pos <= painted) continue;

            size_t lo = from > painted ? wlx_text_normalize_cursor_offset(doc, len, from) : painted;
            size_t hi = wlx_text_unit_ceil(doc, len, pos);
            if (hi > ve) hi = ve;
            painted = hi;
            WLX_Rect r;
            if (!wlx_text_span_rect(&args, lo, hi, &r)) continue;
            if (r.x >= band.x + band.w || r.x + r.w <= band.x) continue;
            if (!clipped) {
                sc = wlx_scissor_scope_begin(f->ctx, band);
                clipped = true;
            }
            wlx_draw_rect(f->ctx, r, color);
        }
    }
    if (clipped) wlx_scissor_scope_end(f->ctx, sc);
}

// Draw the window records clipped to the band (window content routinely
// overflows it on both axes): each visible record goes to the record
// piece drawer (above), which cuts it at tab boundaries and at the edges
// of the optional colour spans and places the pieces from the stored
// advances of the record's covering entry (measuring only without one). A
// passive consumer: reads via find only, never moves a measure origin,
// retains no colour.
static void wlx_editor_draw_window(const WLX_Editor_Call *f,
    const WLX_Text_Line_Record *lines, size_t count)
{
    if (lines == NULL || count == 0 || f->doc_len == 0) return;
    WLX_Text_Span_Draw_Args args = wlx_editor_span_args(f,
        f->opt->span_color, f->opt->span_color_user);
    WLX_Scissor_Scope sc = wlx_scissor_scope_begin(f->ctx, f->eb.band);
    for (size_t i = 0; i < count; i++) {
        if (wlx_editor_span_record(f, &lines[i], &args)) wlx_text_draw_record_spans(&args);
    }
    wlx_scissor_scope_end(f->ctx, sc);
}

// A composition string in progress, over the selection band and under
// the text: underlined, its selected clause in the selection colour, on
// the visible window records only.
static void wlx_editor_draw_preedit(const WLX_Editor_Call *f,
    const WLX_Text_Line_Record *lines, size_t win_count)
{
    WLX_Text_Preedit_Ranges pr;
    if (win_count == 0 || !wlx_text_edit_preedit_ranges(f->ctx, &f->state->caret,
            f->inter.focused, f->doc, f->doc_len, &pr)) return;
    WLX_Rect band = f->eb.band;
    if (pr.clause_end > pr.clause_start) {
        wlx_text_draw_range(band, &f->margs, f->geom, lines, win_count,
            pr.clause_start, pr.clause_end, f->opt->selection_color, WLX_TEXT_MARK_BAND);
    }
    wlx_text_draw_range(band, &f->margs, f->geom, lines, win_count,
        pr.span_start, pr.span_end, f->ts.color, WLX_TEXT_MARK_UNDERLINE);
}

// Gutter numbers: the index position of each visible record,
// right-aligned inside the gutter padding, dimmed against the text. An
// empty document still numbers its one empty line.
static void wlx_editor_draw_gutter(const WLX_Editor_Call *f,
    const WLX_Text_Line_Record *lines, size_t win_count)
{
    WLX_Context *ctx = f->ctx;
    const WLX_Editor_State *state = f->state;
    bool wrap = f->mode != WLX_EDITOR_MODE_LINEAR;
    const char *doc = f->doc;
    size_t doc_len = f->doc_len;
    WLX_Rect gutter_rect = f->eb.gutter_rect;
    float gutter_pad = f->eb.gutter_pad;
    WLX_Rect band = f->eb.band;
    float line_h = f->line_h;
    WLX_Text_Style gutter_ts = f->ts;
    gutter_ts.color.a = (unsigned char)(gutter_ts.color.a / 2);
    WLX_Scissor_Scope gutter_clip = wlx_scissor_scope_begin(ctx, gutter_rect);
    char num[24];
    if (win_count == 0 && doc_len == 0) {
        float num_w = 0.0f, num_h = 0.0f;
        wlx_measure_text_slice(ctx, "1", 1, gutter_ts, &num_w, &num_h);
        wlx_draw_text_range(ctx, "1", 1, 0, 1,
            gutter_rect.x + gutter_rect.w - gutter_pad - num_w, band.y, gutter_ts);
    }
    // Wrapped: only a hard line's first row carries its number;
    // continuation rows leave the gutter blank. Continuation rows
    // start mid-line, so the head test is the hard-line-start
    // predicate on the record's source start.
    size_t gutter_line = state->first_line
        + ((wrap && (state->first_piece > 0 || state->first_row > 0)) ? 1 : 0);
    for (size_t i = 0; i < win_count; i++) {
        bool line_head = !wrap
            || wlx_text_hard_line_start_at(doc, doc_len, lines[i].source_start);
        size_t head_line = gutter_line;
        if (line_head) gutter_line++;
        if (!line_head) continue;
        if (!(lines[i].origin_y + line_h > band.y && lines[i].origin_y < band.y + band.h)) continue;
        int num_len = snprintf(num, sizeof(num), "%zu", head_line + 1);
        if (num_len <= 0) continue;
        float num_w = 0.0f, num_h = 0.0f;
        wlx_measure_text_slice(ctx, num, (size_t)num_len, gutter_ts, &num_w, &num_h);
        wlx_draw_text_range(ctx, num, (size_t)num_len, 0, (size_t)num_len,
            gutter_rect.x + gutter_rect.w - gutter_pad - num_w,
            lines[i].origin_y, gutter_ts);
    }
    wlx_scissor_scope_end(ctx, gutter_clip);
}

// Where the caret sits this frame, whether or not it is drawn: its x and
// the top of its line. Wrapped: the first built window record that covers
// it (the same affinity as the helpers); a caret outside the window builds
// no row and lands just past the band edge on its side, at the band's left
// edge; an empty document builds no record and puts it at the band origin.
// Linear: index arithmetic against the anchor line and the horizontal
// scroll. The placement is a passive consumer: it must never move a
// settled origin, or a caret parked outside the horizontal view would
// ping-pong the origin against the window build every frame.
static void wlx_editor_caret_place(const WLX_Editor_Call *f,
    const WLX_Text_Line_Record *lines, size_t win_count, float *out_x, float *out_top)
{
    const WLX_Editor_State *state = f->state;
    const WLX_Line_Index *idx = f->idx;
    size_t doc_len = f->doc_len;
    float line_h = f->line_h;
    WLX_Rect band = f->eb.band;
    size_t caret = state->caret.cursor_pos;
    if (f->mode != WLX_EDITOR_MODE_LINEAR) {
        *out_x = band.x;
        *out_top = band.y;
        if (f->mode != WLX_EDITOR_MODE_WRAPPED || win_count == 0 || lines == NULL) return;
        for (size_t i = 0; i < win_count; i++) {
            if (!wlx_text_caret_on_row(&lines[i], caret, doc_len)) continue;
            float prefix = wlx_editor_wrap_caret_x(f->wrap_inputs, &lines[i], caret);
            *out_x = lines[i].origin_x + prefix;
            *out_top = lines[i].origin_y;
            return;
        }
        *out_top = caret < lines[0].source_start ? band.y - line_h : band.y + band.h;
        return;
    }
    size_t caret_line = wlx_line_index_line_of(idx, caret);
    size_t text_end = wlx_editor_line_text_end(f->doc, doc_len, idx, caret_line);
    size_t cx_off = caret < text_end ? caret : text_end;
    float prefix = wlx_editor_caret_x(&f->margs, f->geom, wlx_line_index_next(idx, caret_line, doc_len),
        idx->offsets[caret_line], cx_off, WLX_TEXT_X_PASSIVE);
    *out_x = band.x - state->scroll_x + prefix;
    *out_top = band.y
        + ((float)((ptrdiff_t)caret_line - (ptrdiff_t)state->first_line) - state->y_frac) * line_h;
}

// Caret and scrollbars, drawn last from the final scroll offsets. A
// focused editor places its caret every frame and records the
// composition anchor from that placement; the caret itself is drawn on
// blink-on frames when it lies inside the band.
static void wlx_editor_draw_carets_and_bars(const WLX_Editor_Call *f,
    const WLX_Text_Line_Record *lines, size_t win_count,
    const WLX_Editor_Scroll *scr)
{
    WLX_Context *ctx = f->ctx;
    const WLX_Editor_Opt *opt = f->opt;
    WLX_Editor_State *state = f->state;
    bool focused = f->inter.focused;
    const WLX_Line_Index *idx = f->idx;
    float line_h = f->line_h;
    const WLX_Editor_Band *eb = &f->eb;
    float content_h = f->content_h;
    float scroll_y = scr->scroll_y;
    WLX_Rect band = eb->band;
    if (focused) wlx_text_edit_request_blink_edge(ctx, &state->caret);
    if (focused && idx != NULL && idx->count > 0 && line_h > 0.0f) {
        float caret_px = 0.0f, caret_py = 0.0f;
        wlx_editor_caret_place(f, lines, win_count, &caret_px, &caret_py);
        wlx_text_edit_anchor(ctx, f->inter, opt->read_only, band, caret_px, caret_py,
            line_h, WLX_TEXT_FIELD_MULTILINE);
        if (wlx_text_caret_blink_on(state->caret.cursor_blink_time)
            && caret_px >= band.x && caret_px <= band.x + band.w
            && caret_py + line_h > band.y && caret_py < band.y + band.h) {
            wlx_text_caret_draw(ctx, band, caret_px,
                caret_py + (line_h - (float)opt->font_size) * 0.5f,
                (float)opt->font_size, opt->cursor_color);
        }
    }

    if (eb->sb_visible) {
        wlx_scrollbar_thumb_draw(ctx,
            wlx_scrollbar_rect(eb->sb_track, content_h, scroll_y, eb->sb_w),
            state->caret.vbar.active, ctx->theme->scrollbar.bar, ctx->theme->hover_brightness);
    }
    // The thumb range is refreshed from the post-build state: scroll_x
    // and the max-seen width may both have changed since the
    // frame-start computation, and a stale range draws the thumb one
    // frame ahead of where the next frame maps it - a visible pulse on
    // every wheel notch.
    float h_content_w = wlx_editor_h_extent(state);
    if (h_content_w < state->scroll_x + band.w)
        h_content_w = state->scroll_x + band.w;
    // A live drag draws from the gesture's frozen range so the thumb
    // stays rigid under the pointer while scroll feedback shifts the
    // live range.
    if (state->hbar.active && state->hbar.frozen_range > band.w)
        h_content_w = state->hbar.frozen_range;
    if (eb->hb_visible && h_content_w > 0.0f) {
        wlx_scrollbar_thumb_draw(ctx,
            wlx_scrollbar_rect_h(eb->hb_track, band.w, h_content_w, state->scroll_x),
            state->hbar.active, ctx->theme->scrollbar.bar, ctx->theme->hover_brightness);
    }
}

// ----------------------------------------------------------------------------
// Entry
//
// wlx_editor_impl, which runs the stages above, and the defaults function.
// ----------------------------------------------------------------------------

// Caret input, then what the frame brings into view: the pointer and the keys
// move the caret, and a caret change drags the view after it, unless a
// request names a range to show.
static WLX_Editor_Target wlx_editor_caret_stage(const WLX_Editor_Call *f, WLX_Editor_Scroll *scr,
    const WLX_Editor_Edit *ed)
{
    WLX_Editor_State *state = f->state;
    const WLX_Line_Index *idx = f->idx;
    WLX_Interaction inter = f->inter;

    // Caret and selection input. Seeded with the shared key handler's
    // caret changes so they reach caret-follow even when only the
    // anchor moved.
    bool caret_moved = ed->caret_changed;
    if (wlx_editor_caret_input(f, scr)) {
        caret_moved = true;
    }

    // Caret-follow, both axes: a caret change drags the view the minimal
    // distance that puts the caret back inside the band. It never
    // mutates the caret or the selection; wheel scrolling may park the
    // caret outside the window, and the next caret change snaps back.
    // A gesture that moves the view owns it for the frame: either
    // thumb held, or a drag-select that is auto-scrolling
    // (wlx_text_edit_view_held, plus the horizontal thumb here).
    WLX_Editor_Target target = { .start = state->caret.cursor_pos, .end = state->caret.cursor_pos };
    target.active = idx != NULL && idx->count > 0 && !state->hbar.active
        && wlx_text_edit_follow_due(&state->caret, inter.focused,
            ed->changed && !ed->caret_requested, caret_moved);
    // A request's range takes the caret's place. It asks for neither the
    // focus nor a free view, and it wins the frame over the wheel and a held
    // thumb, which have already scrolled above.
    if (f->request.reveal != WLX_EDITOR_REVEAL_NONE && f->laid_out)
        target = wlx_editor_request_target(ed, &f->request);
    wlx_text_edit_caret_latch(&state->caret, inter.focused);
    if (caret_moved || ed->changed) state->caret.cursor_blink_time = 0.0f;
    return target;
}

// Fill the caller's view report. It runs after the window build, the last
// writer of the scroll anchor. The caret pair is clamped in the report, not
// in the state: an unfocused editor leaves its caret where it was when the
// document shrinks behind it. A line counts as visible when one of its
// records shows more than the row tolerance inside the band (the records
// include overscan); an empty document, which has no records, reports the
// anchor's line. An editor that was not laid out leaves the report zeroed.
static void wlx_editor_report_view(const WLX_Editor_Call *f,
    const WLX_Text_Line_Record *lines, size_t win_count)
{
    WLX_Editor_View *view = f->opt->out_view;
    const WLX_Line_Index *idx = f->idx;
    const WLX_Editor_State *state = f->state;
    WLX_Rect band = f->eb.band;
    if (view == NULL || !f->laid_out) return;
    view->cursor = wlx_text_normalize_cursor_offset(f->doc, f->doc_len, state->caret.cursor_pos);
    view->anchor = wlx_text_normalize_cursor_offset(f->doc, f->doc_len, state->caret.selection_anchor);
    view->line = wlx_line_index_line_of(idx, view->cursor);
    view->line_start = idx->offsets[view->line];
    view->line_count = idx->count;
    size_t first = 0, last = win_count;
    while (first < win_count
        && lines[first].origin_y + f->line_h <= band.y + WLX_EDITOR_ROW_EPSILON) first++;
    while (last > first
        && lines[last - 1].origin_y >= band.y + band.h - WLX_EDITOR_ROW_EPSILON) last--;
    if (last > first) {
        view->first_visible = wlx_line_index_line_of(idx, lines[first].source_start);
        view->last_visible = wlx_line_index_line_of(idx, lines[last - 1].source_start);
    } else {
        view->first_visible = state->first_line < idx->count ? state->first_line : idx->count - 1;
        view->last_visible = view->first_visible;
    }
}

// Window build: only the visible lines (plus overscan) become line records,
// re-anchored to the band. Frame cost is O(viewport) whatever the document
// size.
static size_t wlx_editor_window_build(const WLX_Editor_Call *f, WLX_Editor_Scroll *scr,
    WLX_Text_Line_Record **lines)
{
    *lines = NULL;
    if (!wlx_editor_band_has_room(&f->eb)) return 0;
    if (f->mode == WLX_EDITOR_MODE_WRAPPED)
        return wlx_editor_window_build_wrapped(f, scr, lines);
    if (f->mode == WLX_EDITOR_MODE_LINEAR && f->idx != NULL && f->doc_len > 0
        && f->line_count > 0 && f->state->first_line < f->line_count)
        return wlx_editor_window_build_linear(f, lines);
    return 0;
}

// Where the view was before the frame's reveal moved it.
typedef struct {
    size_t first_line;
    float y_frac;
    float scroll_x;
} WLX_Editor_Place;

// Settle an unwrapped reveal against the build it led to. The build measures
// the lines it brings in, and two things the reveal was placed on can turn
// out different; left alone, the next frame would move the view or cover the
// target:
//
//   the horizontal bar is due after all: its strip takes the band's bottom
//   rows, the target's among them. The bar is counted now and the target
//   placed again, from where the view was, in the band that is left.
//
//   a requested range left the view past the content, centred near its
//   line's end or still scrolled for a wider document: the view goes back to
//   the limit, which shows the range too. (The caret's follow leaves this to
//   the next frame, as it always has.)
//
// Each rebuild replaces the records. Wrapped rows have no horizontal bar, and
// their count is final before the reveal.
static size_t wlx_editor_settle(WLX_Editor_Call *f, WLX_Editor_Scroll *scr,
    const WLX_Editor_Target *t, const WLX_Editor_Place *from, size_t win_count,
    WLX_Text_Line_Record **lines)
{
    WLX_Editor_State *state = f->state;
    if (!t->active || f->mode != WLX_EDITOR_MODE_LINEAR) return win_count;
    if (!f->eb.hb_visible && wlx_editor_hbar_due(f->opt, state, f->mode, f->eb.band.w)) {
        wlx_editor_band_take_hbar(&f->eb, f->opt, f->content_h);
        if (!wlx_editor_band_has_room(&f->eb)) f->laid_out = false;
        if (f->geom != NULL) {
            WLX_Text_Geom_Env genv = wlx_editor_geom_env(f->ctx, f->ts, f->tab_advance,
                f->eb.band.w, f->line_h, f->mode);
            wlx_editor_geom_env_sync(state, f->geom, &genv, f->eb.win_band_h);
        }
        state->first_line = from->first_line;
        state->y_frac = from->y_frac;
        state->scroll_x = from->scroll_x;
        wlx_editor_scroll_limits(f, scr);
        wlx_editor_reveal(f, scr, t);
        win_count = wlx_editor_window_build(f, scr, lines);
    }
    float limit = wlx_editor_scroll_x_limit(state, f->eb.band.w);
    if (f->request.reveal != WLX_EDITOR_REVEAL_NONE && state->scroll_x > limit) {
        state->scroll_x = limit;
        win_count = wlx_editor_window_build(f, scr, lines);
    }
    return win_count;
}

// The draw, from the window's records: the span backgrounds, the selection,
// the composition, the text, the gutter, the carets and the scrollbars.
static void wlx_editor_draw(const WLX_Editor_Call *f, const WLX_Editor_Scroll *scr,
    const WLX_Text_Line_Record *lines, size_t win_count)
{
    const WLX_Editor_Opt *opt = f->opt;
    WLX_Editor_State *state = f->state;
    WLX_Text_Geom_Store *geom = f->geom;
    WLX_Interaction inter = f->inter;
    WLX_Rect band = f->eb.band;
    float gutter_w = f->eb.gutter_w;

    wlx_editor_draw_backgrounds(f, lines, win_count);

    // Selection highlight under the text, drawn for the visible window
    // records only (their visible ranges bound every measure).
    if (win_count > 0 && inter.focused
        && wlx_text_edit_has_selection(&state->caret)) {
        size_t sel_min = wlx_text_edit_selection_min(&state->caret);
        size_t sel_max = wlx_text_edit_selection_max(&state->caret);
        wlx_text_draw_range(band, &f->margs, geom, lines, win_count,
            sel_min, sel_max, opt->selection_color, WLX_TEXT_MARK_BAND);
    }

    wlx_editor_draw_preedit(f, lines, win_count);

    if (win_count > 0) {
        wlx_editor_draw_window(f, lines, win_count);
    }

    if (gutter_w > 0.0f) {
        wlx_editor_draw_gutter(f, lines, win_count);
    }

    wlx_editor_draw_carets_and_bars(f, lines, win_count, scr);
}

// The editor's frame once its options, state, interaction and edit are
// fixed: band and geometry environment, the call record, scroll, caret
// input, the reveal, the window build, and the draw. False when the text was
// not laid out: the band has no room on an axis, or the line index ran out
// of memory. A requested reveal then has no place to go and is left to the
// caller (wlx_editor_request_put_back).
static bool wlx_editor_run(WLX_Context *ctx, const WLX_Editor_Opt *opt,
    WLX_Editor_State *state, WLX_Interaction inter, WLX_Line_Index *idx,
    const WLX_Editor_Edit *ed, const WLX_Editor_Request *request, WLX_Text_Style ts,
    WLX_Rect input_rect, float border_inset)
{
    const char *doc = ed->doc;
    size_t doc_len = ed->doc_len;

    float ref_w = 0.0f;
    float line_h = wlx_text_line_height(ctx, ts, &ref_w);

    // Next-tab-stop advance: tab_columns times the space advance.
    float tab_advance = ref_w > 0.0f
        ? (float)opt->tab_columns * ref_w
        : (float)opt->tab_columns * (float)opt->font_size * 0.5f;


    // Line index guard: patch, rescan or nothing (wlx_editor_index_sync).
    WLX_Text_Geom_Store *geom = idx != NULL ? &idx->geom : NULL;
    bool doc_rebuilt = wlx_editor_index_sync(ctx, inter.id, state, idx, ed);
    size_t line_count = idx != NULL ? idx->count : 0;
    float content_h = (float)line_count * line_h;

    // The layout mode, decided once: every phase below reads it
    // instead of the wrap option and the row prerequisites.
    WLX_Editor_Mode mode = !opt->wrap ? WLX_EDITOR_MODE_LINEAR
        : (idx != NULL && line_count > 0 && line_h > 0.0f) ? WLX_EDITOR_MODE_WRAPPED
        : WLX_EDITOR_MODE_NONE;
    WLX_Editor_Band eb = wlx_editor_resolve_band(ctx, opt, state, idx, doc, doc_len,
        ts, line_h, tab_advance, input_rect, border_inset, line_count, content_h, mode);
    WLX_Rect band = eb.band;
    float win_band_h = eb.win_band_h;

    // The retained geometry's environment, at the final band.
    if (geom != NULL) {
        WLX_Text_Geom_Env genv = wlx_editor_geom_env(ctx, ts, tab_advance, band.w, line_h, mode);
        wlx_editor_geom_env_sync(state, geom, &genv, win_band_h);
    }

    // Wrapped geometry inputs at the final band width, with the anchor
    // clamped against the current index, the anchor line's current pieces
    // and the piece's row count - all may have changed since the anchor was
    // written.
    // The row memo lives on this frame's stack: the strips above fixed
    // the band width and the edits ran before any geometry, so every
    // row count below sees one immutable (document, width, style).
    WLX_Wrap_Row_Memo row_memo = {0};
    WLX_Text_Build_Inputs wrap_inputs = {0};
    size_t anchor_rows = 1;
    if (mode == WLX_EDITOR_MODE_WRAPPED) {
        wrap_inputs = wlx_editor_wrap_build_inputs(ctx, doc, doc_len, ts, band.w,
            line_h, tab_advance);
        wrap_inputs.row_memo = &row_memo;
        wrap_inputs.geom = geom;
        if (state->first_line >= line_count) {
            state->first_line = line_count - 1;
            state->first_piece = 0;
            state->first_row = 0;
            state->y_frac = 0.0f;
        }
        WLX_Editor_Piece anchor = wlx_editor_piece_at(&wrap_inputs, idx, state->first_line,
            state->first_piece);
        state->first_piece = anchor.number;
        anchor_rows = wlx_editor_wrap_piece_rows(&wrap_inputs, &anchor);
        if (state->first_row >= anchor_rows) state->first_row = anchor_rows - 1;
    }

    // The frame: every input above is now fixed for the rest of the
    // widget, so the downstream phases read one struct. The scroll
    // transition rides beside it, phase by phase.
    WLX_Editor_Call f = {
        .ctx = ctx, .opt = opt, .state = state, .idx = idx, .geom = geom,
        .doc = doc, .doc_len = doc_len, .ts = ts, .line_h = line_h,
        .tab_advance = tab_advance, .input_rect = input_rect, .inter = inter,
        .eb = eb, .wrap_inputs = &wrap_inputs, .mode = mode,
        .line_count = line_count, .content_h = content_h,
        .request = *request,
        .laid_out = idx != NULL && state->index_seen && mode != WLX_EDITOR_MODE_NONE
            && line_h > 0.0f && wlx_editor_band_has_room(&eb),
        .margs = { ctx, doc, doc_len, ts, tab_advance, 0.0f },
    };
    WLX_Editor_Scroll scr = {0};
    scr.anchor_rows = anchor_rows;

    wlx_editor_scroll_limits(&f, &scr);

    wlx_editor_scroll_resolve(&f, &scr);

    WLX_Editor_Target target = wlx_editor_caret_stage(&f, &scr, ed);
    WLX_Editor_Place from = { state->first_line, state->y_frac, state->scroll_x };
    wlx_editor_reveal(&f, &scr, &target);

    // The document changed this frame: release the sticky width reach
    // so a deleted widest line stops holding the horizontal bar open.
    // The release sits after the scroll clamps and gestures, which run
    // against the previous reach one final time - released any earlier,
    // the clamp would see a zeroed reach, force scroll_x to zero, and
    // snap an h-scrolled view left mid-edit while the bar blinks off
    // for the frame. The window build below re-grows the reach from the
    // visible lines immediately, so the next frame's clamp and bar
    // visibility work from re-measured widths. scroll_x itself is left
    // alone: caret-follow has already re-exposed a caret deep in a long
    // line, and re-measurement decides whether the scroll still holds.
    if (doc_rebuilt) {
        state->max_line_w = 0.0f;
        state->h_reach_open = false;
    }

    WLX_Text_Line_Record *lines = NULL;
    size_t win_count = wlx_editor_window_build(&f, &scr, &lines);
    win_count = wlx_editor_settle(&f, &scr, &target, &from, win_count, &lines);
    wlx_editor_report_view(&f, lines, win_count);
    wlx_editor_draw(&f, &scr, lines, win_count);
    return f.laid_out;
}

WLXDEF bool wlx_editor_impl(WLX_Context *ctx, const char *label, char *buffer, size_t buffer_cap,
    size_t *length, WLX_Editor_Opt opt, const char *file, int line)
{
    WLX_DBG_OPT_DEFAULTS(ctx, opt, "wlx_editor", "wlx_editor_opt_defaults", file, line);
    if (opt.out_view != NULL) wlx_zero_struct(*opt.out_view);
    if (!WLX_CONTRACT_AT(ctx, buffer != NULL && length != NULL, WLX_ERR_BAD_ARGUMENT,
            "wlx_editor: buffer and length must not be NULL; the widget is skipped", file, line))
        return false;
    WLX_HARD_ASSERT(*length <= buffer_cap, "editor length exceeds buffer capacity");
    wlx_resolve_opt_editor(ctx, &opt);

    WLX_Resolved_Padding rp = WLX_RESOLVE_CONTENT_PADDING_EX(ctx, opt, WLX_TEXT_FIELD_CONTENT_PADDING);

    // Ensure height can fit the font plus content padding on both sides.
    float min_h = (float)opt.font_size + rp.top + rp.bottom + WLX_TEXT_FIELD_MIN_HEIGHT_SLACK;
    if (!wlx_is_negative_unset(opt.height) && opt.height < min_h) opt.height = min_h;

    // Prologue: open the widget call and resolve its interaction
    WLX_Widget_Call call = wlx_widget_open(ctx, opt.id, WLX_WIDGET_LAYOUT(opt), file, line);
    WLX_Rect wr = call.rect;
    wlx_clamp_resolved_padding(&rp, wr.w, wr.h);

    WLX_State persistent = wlx_get_state_impl(ctx, sizeof(WLX_Editor_State), file, line);
    WLX_Editor_State *state = (WLX_Editor_State *)persistent.data;

    // A wrap-mode change remaps the scroll state: horizontal scroll only
    // exists unwrapped, the anchor row only wrapped, and the sticky
    // column's x is relative to a different origin in each mode.
    if (opt.wrap != state->last_wrap) {
        if (opt.wrap) state->scroll_x = 0.0f;
        else state->first_piece = state->first_row = 0;
        state->caret.preferred_x_valid = false;
        state->last_wrap = opt.wrap;
    }

    // The interactive zone starts after the line-number gutter (previous
    // frame's width): gutter presses acquire no focus and place no caret.
    WLX_Rect inter_rect = wr;
    if (opt.line_numbers && state->gutter_end_x > inter_rect.x) {
        float cut = state->gutter_end_x - inter_rect.x;
        if (cut > inter_rect.w) cut = inter_rect.w;
        inter_rect.x += cut;
        inter_rect.w -= cut;
    }
    bool ring_seen_before = ctx->interaction.focus_id_seen;
    WLX_Interaction inter = wlx_get_interaction_for(
        ctx, inter_rect,
        WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS | WLX_INTERACT_FOCUS_HOLD_ENTER
            | WLX_INTERACT_FOCUS_HOLD_TAB | WLX_INTERACT_TEXT_CURSOR
            | wlx_take_focus_flag(opt.take_focus),
        opt.disabled, file, line);
    // This query holds the keyboard focus ring (focus_id_seen flipped across
    // it): recorded off the gutter-excluded hit zone above, the ring would
    // cut through the widget at the gutter edge, so re-record it over the
    // full editor rect, with the same container clip.
    if (ctx->interaction.focus_id_seen && !ring_seen_before) {
        wlx_focus_rect_record(ctx, wr);
    }

    wlx_text_edit_tick_click_clock(ctx, &state->caret);
    if (inter.focused) wlx_text_edit_tick_blink(ctx, &state->caret);

    if (opt.out_focused != NULL) *opt.out_focused = inter.focused;

    // Editing runs before any geometry (wlx_editor_edit_stage); the line
    // index is fetched first so the stage can probe the pre-edit bytes.
    // One id keys every record the editor keeps beside its state: the
    // interaction's, which also names the undo journal, the composition
    // owner and the input anchor (it equals persistent.id: both are
    // wlx_widget_id of this call site).
    WLX_Line_Index *idx = wlx_editor_index_get(ctx, inter.id);
    WLX_Editor_Request request = wlx_editor_request_take(&opt);
    WLX_Editor_Edit ed = wlx_editor_edit_stage(ctx, &opt, state, inter, idx,
        &request, buffer, buffer_cap, length);
    bool changed = ed.changed;

    // Optional leading label, placed by the vertical component of opt.content_align
    // exactly like the inputbox's (the label never wraps).
    WLX_Text_Style ts = { .font = opt.font, .font_size = opt.font_size, .color = opt.front_color, .spacing = opt.spacing };
    WLX_Text_Field_Chrome chrome = WLX_TEXT_FIELD_CHROME(opt);
    WLX_Text_Field_Frame field = wlx_text_field_frame(ctx, wr, rp, label, ts,
        opt.content_align, false, inter.hover, inter.focused, inter.disabled, &chrome);
    WLX_Rect input_rect = field.input_rect;

    bool laid_out = opt.font_size > 0 && wlx_editor_run(ctx, &opt, state, inter, idx, &ed,
        &request, ts, input_rect, field.border_inset);
    if (!laid_out) wlx_editor_request_put_back(&opt, &ed, &request);

    // Epilogue: close the widget call
    wlx_widget_close(ctx, call);
    return changed;
}

WLXDEF WLX_Editor_Opt wlx_editor_opt_defaults(void) { return wlx_default_editor_opt(); }


#endif // WOLLIX_IMPLEMENTATION

#endif // WOLLIX_EDITOR_H_
