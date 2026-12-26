# Text Pipeline Map

A code-level orientation map of Wollix's text machinery: where each
region lives, the industry name for what it implements, the editor
frame's phase order, and the registry of invariants that bind the
regions together.

Audience: contributors reading or changing `wollix.h`'s text sections
or `wollix_editor.h`. This document maps *code*; behavior stays
canonical in [LINE_RUN_MODEL.md](LINE_RUN_MODEL.md) (the shared
pipeline) and [EDITOR_MODEL.md](EDITOR_MODEL.md) (the editor's
windowed-text model). Everything named here that is not marked
`WLXDEF` is private and may change; anchors are function names, which
survive edits better than line numbers.

---

## 1. Region Map: wollix.h

The text machinery sits under the "Text" banner of the implementation,
in nine sub-sections that read in pipeline order, T1 to T9. The table
groups their names by role. One name lives outside wollix.h:
`wlx_text_draw_record_spans`, the record piece drawer, sits in
`wollix_editor.h` beside its one caller, the editor's window draw.

| Region | Key names | Role |
|---|---|---|
| T1 UTF-8, T2 units and line grammar | `wlx_utf8_*` (the raw tier: decode/encode, counts, the word byte class; codepoint-level on purpose), `wlx_text_codepoint_next` / `_prev` and `wlx_text_utf8_sequence_at` / `_boundary` (the validating tier: malformed bytes one byte), `wlx_text_extend_ranges` + `wlx_text_unit_boundary` (the one boundary predicate: the four-rule grapheme cluster), `wlx_text_unit_next` / `wlx_text_unit_prev` (the two stepping entries derived from it, exact inverses), `wlx_text_word_prev` / `_next` (word steps; the backward one walks units by their first byte's class), `wlx_text_newline_at` + `wlx_text_at_line_break` (forward grammar), `wlx_text_separator_before` (the one backward reading), `wlx_text_hard_line_start_at`, `wlx_text_normalize_cursor_offset` | Text-unit stepping by grapheme cluster, separator grammar (LF / CRLF / lone CR) with exactly one encoding per direction, boundary snapping |
| T3 Records and build types | `WLX_TEXT_RUN_MAX_*`, `WLX_TEXT_LINE_MAX_UNITS`, `WLX_TEXT_GEOM_*` constants, `WLX_Text_Line_Record`, `WLX_Text_Build_Inputs` / `_Cursor` / `_Step`, `WLX_Text_Build_Mode` (the build's regime: line, wrap or strict wrap, and the editor's two), `WLX_Text_Scan` (one record's fit outcome, written whole by each producer), `WLX_Wrap_Row_Memo` | The record type every geometry consumer reads ("layout lines"), the build configuration struct, the work caps |
| T4 Measurement | `WLX_Text_Measure_Args` (the measurement environment, passed by const pointer), `wlx_measure_text_range`, `wlx_text_measure_prefix_tabs` / `_known`, `wlx_text_pen_has_tab` (the canonical first-tab precheck), `WLX_Text_Tab_Seg` / `wlx_text_tab_seg_next` (the shared tab-segment iterator for measure and segmented draw), `wlx_text_fit_step`, `wlx_text_wrap_ws_at` + `WLX_Text_Wrap_Break` + `wlx_text_wrap_fit_step` (the wrapped rows' word-boundary rule over the row's break state, adding the `CUT` verdict; overflowing whitespace hangs in display builds and cuts or rejects in editable builds, `wrap_strict_ws`), `wlx_text_measure_advances_batch`, `wlx_text_unit_fetch` (the one measuring fetch entry: batch or per-unit arm) | Tab-aware prefix measurement, the shared fit decision and its wrap-mode layer, the batched cumulative-advance fill over the optional backend callback |
| T5 Retained geometry | `wlx_text_geom_*` family in four bannered tiers — pure store (`clear`, `env_check`, `edit_shift`, `drop_range`, `find`, `of_record`, `hold_ceiling`, `acquire`, `push_unit`, `drop`, `store_free`, the `origin_abs`/`advance_at`/`first_tab_*` reads; never touches ctx), measurement driver over the unit fetch (`extend`, `ensure_width`, `ensure_offset`, `ensure_wrap`), origin policy (`snap_origin`, `set_origin`, `window_linear`, `ensure_caret`, `avg_advance`; the sole view reader), and consumer queries (`x_at` carrying the anchored/passive policy and the far-gap bound, `offset_at_x`, `covering`, `rows_of`) plus replay (`replay_linear`, `wrap_step`); in the pure tier, the two record walks that measure: `wlx_text_record_x_at` (the one record-x rule: stored unit end, else tab-aware prefix) and `wlx_text_record_offset_at_x` (the measuring midpoint rule: `wlx_text_record_offset_bisect` while prefixes grow, else `wlx_text_record_offset_walk`) | The editor's per-hard-line cache of cumulative unit advances (under wrap per piece, plus row tables) — the "shaped-line cache"; consumers read the queries, never entry fields |
| T6 Build kernel | `wlx_text_build_step` (the sequencer), `wlx_text_scan_measure` (the measuring producer: `wlx_text_scan_probe`, the display-text bisection, in front of `wlx_text_scan_walk`, the unit walk), `wlx_text_record_tail` (separator and tail skip), `wlx_text_empty_record`, `wlx_text_build_lines_from`, `wlx_text_build_lines` | The resumable greedy fitter: one step = one line record, fitting cumulative advances from one of three sources (below) |
| T7 Record consumers | `wlx_text_caret_on_row`, `wlx_text_row_last_caret`, `wlx_text_row_caret_clamp`, `wlx_text_resolve_cursor_from_lines`, `wlx_text_offset_at_point_from_lines`, `wlx_text_word_bounds`, `wlx_line_index_line_of` and `wlx_line_index_next`, `wlx_text_range_extents` | Every geometry answer (caret, hit test, selection, word bounds), all reading the same record arrays |
| T8 Emission | `wlx_text_align_lines`, `wlx_text_emit_lines`, `wlx_text_lines_need_scissor`, the entry surface: `WLX_Text_Prepare_Opt` (options struct, zero-init = defaults), `wlx_text_prepare_lines_slice` (the one prepare core), `WLX_Text_Prepared` / `wlx_text_prepare` (stack aggregate for prepare-then-consume sites), `wlx_text_offset_at_point` (the test seam that prepares its own records), `wlx_draw_text_fitted_slice` + the NUL adapter `wlx_draw_text_fitted`, `wlx_text_line_scratch`; the one-line path of the ellipsis: `wlx_draw_text_one_line` (cut or ended by the mark, behind `wlx_draw_text_in` and the `.text_overflow` option), `wlx_measure_text_mark` (the mark's width and the gap before it), `wlx_measure_text_overflow` and `wlx_intrinsic_text_width` (the room such a text asks for); and in `wollix_editor.h`, `wlx_text_draw_record_spans` (the record piece drawer: tab boundaries plus the span-colour callback's edges, pieces from the stored advances of the caller's covering entry); a span background takes the rectangle a selection of its bytes has (`wlx_text_range_extents`) | Every draw of built records |
| T9 Text editing | the edit state's clocks and gestures (caret blink, multi-click, drag scrolling), `wlx_text_draw_range` (the selection band and the composition underline, over the T7 extents), the password field's display offsets, the undo journal ([UNDO_MODEL.md](UNDO_MODEL.md)), the edit layer (`wlx_text_edit_*`: selection, span edits, composition, keys) and the pointer driver (`wlx_text_edit_handle_mouse`) | Editing a buffer through the records: what every text widget calls |

`wollix_editor.h` consumes T1 to T9 through the companion-header
contract; its own regions are the line index, the wrap row family,
the frame-path helpers, and `wlx_editor_impl` (Section 2).

The regions and the geometry store's tiers, as a dependency sketch:

```mermaid
flowchart TD
    subgraph core["wollix.h text machinery"]
        units["T1 UTF-8, T2 units + line grammar"]
        meas["T4 measurement: unit fetch, fit step, tab segments"]
        kernel["T6 build kernel: wlx_text_build_step over line records"]
        cons["T7 record consumers, T8 emission"]
        subgraph geom["T5 retained geometry store"]
            pure["pure store tier (no ctx)"]
            driver["measurement driver tier"]
            policy["origin policy tier (sole view reader)"]
            queries["consumer queries: x_at, offset_at_x, covering, rows_of"]
        end
    end
    editor["wollix_editor.h: line index, wrap rows, frame phases"]
    units --> meas
    meas --> kernel
    kernel --> cons
    pure --> driver
    driver --> policy
    policy --> queries
    driver --> meas
    geom --> kernel
    editor --> kernel
    editor --> queries
```

### The advance provider

The kernel's fit loop consumes **cumulative unit advances** — the
measured width of the line prefix ending at each text unit. Three
sources provide them, selected per record inside
`wlx_text_build_step`; each source's producer writes the record's whole
fit outcome, a `WLX_Text_Scan`:

1. **Retained-store replay** — `wlx_text_geom_replay_linear` (no-wrap)
   or `wlx_text_geom_wrap_step` (wrap): stored floats, no backend
   traffic.
2. **Batched backend fill** — `wlx_text_measure_advances_batch` over
   the optional `measure_text_advances` callback, in
   `WLX_TEXT_ADVANCES_CHUNK` slices.
3. **Per-unit prefix measure** — `wlx_text_measure_prefix_tabs_known`,
   one growing-prefix measure per unit: the universal fallback, on
   every backend, never removed. Sources 2 and 3 feed the measuring
   walk, `wlx_text_scan_walk`.

For builds outside the editor, the measuring producer
(`wlx_text_scan_measure`) first asks `wlx_text_scan_probe`.
- **When it applies:** prefixes grow (`wlx_text_prefixes_grow`, no
  negative tracking).
- **What it measures:** the same whole prefixes as source 3, at the
  end of each `WLX_TEXT_PROBE_CHUNK` stretch and at the bisection
  points of the stretch that overflows. It reads the wrapped-row break
  and ink extent from the fitting units' whitespace marks.
- **What it writes:** the `WLX_Text_Scan` the walk would. A tab or a
  failed measure declines the probe, and the walk takes the record.

Sources 2 and 3 are the two arms of the one measuring fetch entry,
`wlx_text_unit_fetch(args, pos, measure_base, base_x, budget_left,
batch_allowed, ...)`, consumed by the build scan, entry extension
(`wlx_text_geom_extend`), and the wrap store build
(`wlx_text_geom_ensure_wrap`). The fetch is policy-free: a batch that
cannot progress returns 0 and each caller applies its own fail-over
(invariant 6 below). Replay (source 1) deliberately stays a separate
pre-step, not a fetch arm.

How much a batch asks for is the caller's too. The scan and the extension
ask for a whole `WLX_TEXT_ADVANCES_CHUNK`; the wrap store build asks for
about what the row before took, and starts a longer row over with a whole
chunk, so each row is measured in one run either way.

This is the same boundary mature layout stacks name the advance-array
contract; the core's cluster map is the four-rule grapheme approximation
of LINE_RUN_MODEL.md section 3, degrading to codepoint units only for the
residual classes of section 16.

### Vocabulary crosswalk

| Industry term (systems using it) | Wollix realization |
|---|---|
| Advance provider / advance-array contract (HarfBuzz consumers, DirectWrite) | The three cumulative-advance sources selected by `wlx_text_build_step` |
| Cluster map / grapheme segmentation (UAX #29) | `wlx_text_unit_boundary`, the four-rule approximation every unit end comes from; the backend's cluster-snap rule (below) covers only ligatures and clusters beyond it |
| Cluster-snap rule | `measure_text_advances` contract: advance at, or snapped to the cluster edge after, each requested unit end |
| Shaped-line cache, width-independent (cosmic-text `ShapeLine`) | `WLX_Text_Geom_Entry` advances + `unit_ends` per hard line |
| Per-width layout cache (cosmic-text `LayoutLine`) | The entry's row table under wrap; validity keyed by `WLX_Text_Geom_Env` |
| Layout lines / paragraph object (PangoLayout, SkParagraph, CTLine) | The `WLX_Text_Line_Record` array of a build |
| Greedy line breaker | The fit/accept loop over `wlx_text_fit_step`; under wrap, `wlx_text_wrap_fit_step`'s last-opportunity memo cuts the row back to its latest whitespace unit |
| Break-opportunity seam (UAX #14) | `wlx_text_wrap_ws_at`, the whitespace-only opportunity class (space, tab) feeding `wlx_text_wrap_fit_step` between the advance provider and the fitter; wider classes (ideographic, hyphen) extend that one function |
| Viewport formatting over a line index (Scintilla, VS Code, TextKit2) | `WLX_Line_Index` + the editor window builds |
| Single geometry authority / hit-test pair (IDWriteTextLayout) | The from-lines consumers; hit test is the exact inverse of caret positioning over the same records |
| Model line vs view line | Hard lines (the index, the only global coordinate system) vs wrapped rows (strictly window-relative) |

### Glossary

The terms the machinery's comments use without re-explaining. Function
comments use these words verbatim; the four overloaded families are
always written in their qualified forms.

- **measured reach** — how far into a line's x-extent measurement has
  actually gone so far; the **open-reach flag** (`h_reach_open`) says a
  visible line is still width-truncated, so the horizontal scroll limit
  stays open one band past the reach.
- **measure origin** — the byte offset a retained entry measures its
  advances from (line start unless re-entered deeper); distinct from a
  record's **draw origin** (`origin_x`/`origin_y`, where it is drawn).
- **coverage (window)** — the byte/x span a retained entry's stored
  units currently answer for, from its measure origin up to its scan
  edge; distinct from the editor's **viewport window** (the visible
  lines plus overscan the frame builds records for).
- **scroll anchor** — the authoritative scroll state
  `(first_line, first_piece, first_row, y_frac)`; distinct from an **anchored
  consumer**, a caller allowed to move a settled measure origin to
  reach its target, vs a **passive consumer**, which only reads
  existing coverage and never moves an origin.
- **pin** — answer with the nearest edge of existing coverage instead
  of measuring (what passive consumers do beyond coverage).
- **stitch** — carry an origin's absolute x exactly across a move by
  reading (or re-measuring) the span between old and new origin.
- **estimate** — an average-advance approximation of an x position;
  estimates are confined to x-space, byte offsets are exact always.
- **break opportunity** — the end of a wrap-whitespace unit (space or
  tab) a wrapped row may end at; the row's **break state**
  (`WLX_Text_Wrap_Break`) remembers the latest one as the **memo** the
  `CUT` verdict rewinds to.
- **hanging whitespace** — in display builds, whitespace accepted past
  the fit width on the row it follows, so the next row opens on a glyph;
  measured, drawn as nothing, outside the ink extent.
- **strict whitespace** — the editable builds' whitespace (the
  `WRAP_STRICT` and `EDITOR_WRAP` build modes: editor, textarea,
  multiline inputbox): overflowing whitespace cuts
  the row at the memo or opens the next row, never hangs, so every row
  fits the width and a caret in trailing whitespace stays inside.
- **ink extent** — a wrapped row's advance at its last non-whitespace
  unit, carried in the record's `advance_w` on rows another row
  follows; alignment and the scissor test read it, `measured_w` keeps
  the full extent.
- **budget** — an explicit cap on units measured per record or build
  (`WLX_TEXT_RUN_MAX_UNITS`, `WLX_TEXT_ONE_LINE_MAX_UNITS`,
  `WLX_TEXT_LINE_MAX_UNITS`).
- **piece** — what the wrapped editor lays out from one start: a hard
  line, or a stretch of one longer than `WLX_EDITOR_WRAP_PIECE_BYTES`
  (`WLX_Editor_Piece`; EDITOR_MODEL.md section 7). Rows are counted and
  stored per piece.
- **seam** — a point where shaping context does not carry across
  (tab stop, advances-chunk splice, origin re-entry); x-space only.
- **band** — the text rectangle after the gutter and scrollbar
  **strips** (the reserved gutter/bar edges) are removed.
- **replay** — answering geometry from stored floats with zero backend
  calls; its failure always falls back to measuring.
- **pseudo scroll** — wrapped mode's scroll value in hard-line pseudo
  pixels (the anchor line plus its row fraction, times `line_h`, as if
  nothing wrapped); its range ends at the **bottom anchor**, the cached
  anchor that bottom-aligns the document's last row.
- **lookahead** — the extra band width the linear window measures past
  the view so the thumb range stays ahead of the reach.
- **back margin** — the half-band the measure origin sits behind the
  view's left edge, giving wheel motion slack before re-anchoring.
- **first-tab fact** — the cached offset of the first known tab at or
  after a measured range's start; **overestimate-safe** means a stale
  or early value only costs the tab-free fast path, never correctness.
- **sticky** — monotone until explicitly reset: the **max-seen width**
  behind the horizontal thumb, and the caret's **sticky column** for
  vertical motion.
- **unit boundary predicate** — `wlx_text_unit_boundary`, the one
  decision of where a text unit (an approximated grapheme cluster) ends;
  both steppers derive from it, so forward and backward walks visit the
  same boundaries and no consumer needs a private stepping rule.
- **guard / probe** — the cheap staleness checks (length, revision,
  boundary-byte probe) that catch external document mutation.
- **traffic** — backend measure calls/bytes; "costs traffic, never
  geometry" means a cache miss re-measures but cannot change results.

**Comment convention** for the machinery's function headers (prose,
not tags — this is an ordering): first a plain *what* sentence
(operation, inputs, result, in glossary terms); then the *contract*
(returns, miss/fallback semantics, preconditions) where non-obvious;
then the *why* — the invariant or rationale; then a *see* pointer when
the full story lives in a model doc or this map's invariant registry.
Functions whose subject is ranges or axes may carry a small ASCII
sketch of their own local geometry only — flow-scale pictures live in
the model docs, and a sketch is updated in the same commit as any
change to the ranges it draws.

---

## 2. Editor Frame Phases: wlx_editor_impl

The editor frame is a fixed sequence; ordering comments at the
individual sites are authoritative — this list is the overview.

Phases 1-12 below are the staged prologue with explicit dataflow
(each stage feeds the next; the frame cannot exist earlier). After
stage 12 the fixed inputs are gathered into a read-mostly
`WLX_Editor_Call`, and the downstream phases (13-20) take the frame.
Those that read or write the scroll transition (scroll limits, scroll
resolve, caret input, linear caret-follow, the wrapped window build,
carets and bars) also take `WLX_Editor_Scroll`, which travels beside the
frame so writer sets stay visible in signatures. The pointer-driver callbacks close over both via
`WLX_Editor_Mouse_User`. Three shared derivations:
`wlx_editor_pseudo_scroll` (the one wrapped pseudo-scroll formula;
`wlx_editor_pseudo_scroll_y` applies it to the state's anchor),
`wlx_editor_anchor_set_scroll_y` (its inverse, the one scroll-to-anchor
decompose), and `WLX_Editor_Row_Iter` (the one streaming row walk over
a piece, used by row counting, caret-row lookup, and row
hit-testing). The wrapped steps find their pieces through
`wlx_editor_piece_at`, `_of`, `_next` and `_prev`, and narrow the frame's
wrap inputs to one through `wlx_editor_piece_inputs`.

1. Asserts, option resolve, padding, min-height clamp.
2. The widget call opens; persistent `WLX_Editor_State` fetch.
3. Wrap-mode-change scroll-state remap.
4. Interaction rect (starts after the previous frame's gutter width);
   interaction fetch.
5. Multi-click clock advance.
6. The caller's request (`.request`) is copied and zeroed
   (`wlx_editor_request_take`) and its selection applied
   (`wlx_editor_select`), ahead of the keys. Then **edits**
   (`wlx_editor_edit_stage`) — before any geometry, so
   index, window, and caret see the mutated buffer: the pre-edit index
   probe, then the shared edit phase (`wlx_text_edit_phase`: the keys
   on a focused frame, a composition span held without focus adopted);
   its report (`WLX_Editor_Edit`) carries the edit span and the
   pre-edit length and probe to step 9.
7. Label/chrome; input rect (`wlx_text_field_frame`).
8. Metrics: reference space measure gives `line_h` and the tab
   advance.
9. Line index sync (`wlx_editor_index_sync`), decided from step 6's
   report (which carries the pre-edit probe), the persistent guard and a
   probe of the edited document, and pinned row by row by
   `editor_index_sync_decision_table`. An idle frame leaves the
   index alone. On an edit-only frame, where this frame's widget edit is
   the one change, the index is patched from the edit span
   (`wlx_editor_index_patch`), with a full rescan only if the patch
   refuses, and the retained geometry shifts (`edit_shift`), the edited
   line's later pieces dropping (`drop_range`). Every other
   cause (first sight, an external length or revision change, a failed
   probe) rescans, clears the retained geometry and drops the journal
   (`wlx_text_undo_clear_if_present`). The cached wrapped bottom anchor
   shifts with an edit ending before its line and drops otherwise.
10. Band resolve (`wlx_editor_resolve_band`): gutter, scrollbar
    strips, pre-strip window band height. Whether a wrapped document at
    its top overflows takes laying out the visible text
    (`wlx_editor_wrap_overflows`), so the state keeps the answer until
    the document, the text's environment or the band's height changes.
    While there is no bar it reads and fills the retained store, whose
    width is then the one the question is about.
11. Retained-geometry environment check and store sizing
    (`wlx_editor_geom_env_sync`); an environment change also drops the
    cached bottom anchor.
12. Wrap inputs at the final band width; anchor clamp against the
    current index and the line's pieces; anchor row count.
13. Scroll limits (`wlx_editor_scroll_limits`): derives the
    frame-local `scroll_y` from the anchor, the max scrolls (wrapped:
    the range ends at the bottom anchor's pseudo scroll,
    `wlx_editor_wrap_bottom_anchor` filling the cache on a miss), and
    the horizontal thumb content width; a linear clamp change
    normalizes the anchor through `wlx_editor_anchor_set_scroll_y`.
14. Scroll resolve (`wlx_editor_scroll_resolve`): wheel and thumb
    gestures — each vertical gesture decomposes its scroll into the
    anchor at its own site (a wrapped drag to the track end anchors
    past the last row for the build's structural backfill instead).
15. Caret and selection input (`wlx_editor_caret_input` with the
    mouse callbacks); mouse auto-scroll decomposes at its site.
16. Caret-follow: `wlx_editor_reveal_wrapped` or
    `wlx_editor_reveal_linear` (both place the anchor in rows) with the
    caret as the target to bring into view, gated off while either thumb
    is held or a drag-select auto-scrolls (`wlx_text_edit_follow_due` and
    the horizontal thumb). A request's reveal runs the same function,
    ungated, with its own range, moved through step 6's edit span
    (`wlx_editor_request_target`).
17. Document-rebuilt reach release (`max_line_w`, `h_reach_open`).
18. Window build (wrapped or linear) — produces the frame's records;
    the wrapped build's bottom clamp may rewrite the anchor and the
    final `scroll_y` (the one sanctioned mid-build write). After an
    unwrapped reveal, `wlx_editor_settle` checks the build against what
    the reveal was placed on; when the horizontal bar turns out due, or a
    requested range scrolled past the content, it places and builds again
    (steps 13, 16 and 18 once more). The caller's
    view report (`.out_view`, `wlx_editor_report_view`) reads the result.
19. Span background draw (`wlx_editor_draw_backgrounds`), selection draw,
    composition decoration (`wlx_editor_draw_preedit`), text draw, gutter
    draw. The text draw hands each visible record to
    `wlx_text_draw_record_spans` with its covering entry. The span
    callbacks are asked in these two draws and nowhere else
    (`.span_back_color` in the first, for the text in the band only;
    `.span_color` in the text draw, for whole records) —
    after every geometry consumer above — and their answers are never
    retained.
20. Carets and scrollbars (`wlx_editor_draw_carets_and_bars`): on
    every focused frame the caret is placed and the composition anchor
    recorded from that placement (`wlx_text_edit_anchor`), whether or not
    the caret is drawn; the caret draws on blink-on frames inside the
    band; then the scrollbars.
21. Epilogue: the widget call closes.

The anchor is the only authoritative scroll state: `scroll_y` is a
derived view, and every writer that moves it re-derives the anchor
immediately via `wlx_editor_anchor_set_scroll_y` (the inverse of the
derive; there is no end-of-frame write-back). As a dataflow:

```mermaid
flowchart TD
    anchor["anchor (first_line, first_piece, first_row, y_frac) - THE scroll state"] --> derive["scroll limits: derive scroll_y (pseudo-pixels under wrap)"]
    derive --> wheel["wheel"]
    derive --> thumb["vertical thumb drag"]
    derive --> auto["mouse auto-scroll"]
    wheel --> dec["wlx_editor_anchor_set_scroll_y - the one decompose"]
    thumb --> dec
    auto --> dec
    dec --> anchor
    thumb -- "wrapped drag to the track end" --> bottom["anchor past the last row"]
    bottom --> clamp["wrapped build bottom clamp: structural backfill"]
    clamp --> anchor
    rowspace["wrapped wheel, wrapped auto-scroll, both reveals: move the anchor in row space directly"] --> anchor
```

### Writer/reader summary for the shared frame values

Summary only — the site-local comments carry the full rationale.

| Value | Written by (phase) | Read by |
|---|---|---|
| `scroll_y` (derived view of the anchor; pseudo-pixels under wrap) | Derived in scroll limits (13); wheel/thumb (14); mouse auto-scroll (15); linear reveal (16, derived from the anchor it placed; again in 18 when the reveal settles); wrapped window build's bottom clamp (18) — every other writer decomposes into the anchor at its site | Caret input (15), caret-follow (16), window builds (18), carets and bars (20) |
| Anchor `(first_line, first_piece, first_row, y_frac)` (persistent, THE authoritative scroll state) | Wrap-toggle remap (3); anchor clamp (12); limits clamp normalization (13); gesture-site decomposes (14, 15); both reveals (16; the linear one again in 18 when it settles); wrapped build bottom clamp (18) | Scroll limits (13), wrap hit/auto-scroll (15), wrapped caret-follow (16), window builds (18), gutter (19), linear caret placement (20) |
| `h_reach_open` (persistent, cross-frame) | Both window builds (18); rebuilt-document release (17) | Next frame: band resolve (10, bar visibility), scroll limits (13, open reach limit) |
| `max_line_w` (persistent, monotone per document generation) | Grown by the linear window build (18); zeroed by the rebuilt-document release (17) | Band resolve (10), scroll limits (13), carets and bars (20, thumb range) |
| Wrapped bottom anchor cache (persistent, end-relative) | Filled on a miss by scroll limits (13) or the wrapped build's bottom clamp (18); shifted or dropped by the index rebuild (9); dropped by the environment check (11) | Scroll limits (13, thumb range end), wrapped build bottom clamp (18) |

---

## 3. Invariant Registry

The properties a change to these regions must preserve. "Locked by"
names the instrument that catches a violation; an invariant whose
instrument is listed as *discipline* has no automated tripwire and
deserves extra review care.

1. **Replay equals scan.** The store walks
   (`wlx_text_geom_replay_linear`, `wlx_text_geom_ensure_wrap` /
   `wrap_step`) and the measuring scan (`wlx_text_scan_measure`) each
   write the whole `WLX_Text_Scan` and must make identical fit
   decisions: same `wlx_text_fit_step`, same wrap
   rule (`wlx_text_wrap_fit_step` over the row's break state in the
   same whitespace mode, and the same ink extent read back from the
   kept units), same budget caps, same first-unit-always-accepted rule. Locked by the geom-cache
   equivalence suite (including its spaced-prose case), the
   advances-parity frame streams, and `WLX_DEBUG` cross-asserts.
2. **One geometry source.** Caret, hit test, selection, word bounds,
   and draw all derive from the same record array — never a second
   line-breaking pass (LINE_RUN_MODEL.md section 10). Locked by the
   caret/hit round-trip suites.
3. **Re-entrancy at hard line starts.** A build entered at any hard
   line start reproduces the tail of a full build byte-for-byte.
   Locked by record `memcmp` parity in the editor pipeline suite. Under
   the editor's wrap the same holds at a piece's start, and every byte of a
   line belongs to one piece: locked by
   `tests/standalone/test_wrap_pieces.c`, which works the rows out by
   itself and compares them with what is drawn.
4. **The semantic batch gate.** Batched advances are used only under
   truncate-and-continue with a live context (`wlx_text_build_step`'s
   `batch_rec` gate feeding `wlx_text_unit_fetch`); non-editor widgets
   stay on the per-unit path regardless of backend capability, keeping
   them byte-identical on advances-capable backends. Locked by the
   never-batch pin (advances-callback call counting) in the editor
   pipeline suite.
5. **The heights split.** Batch fills carry the uniform `line_h` as
   the record's measured height; per-unit fills carry the
   backend-measured height. Never unify silently — it is an explicit
   property of `wlx_text_unit_fetch`'s output. Locked by the
   heights-split pin (content-dependent-height mock) in the editor
   pipeline suite.
6. **Fetch fail-over is caller policy.** A batch fill returning zero
   units (a backend that cannot place a cluster, such as the SDL3
   adapter on a ligature) is handled two ways: the build step and
   `wlx_text_geom_ensure_wrap` fall to per-unit prefix measures for the
   rest of the record or row (sticky), so a refused wrapped line is
   still retained, and `wlx_text_geom_extend` retries per call. The
   policies live at the call sites, not in the fill. Locked by
   exact-count traffic baselines, including `make perf-editor`'s
   refusing pass (an advances callback that refuses the `fi` and `fl`
   ligatures, steady frames at the idle bound) and
   `advances_refused_cluster_wrap_rows_are_retained`.
7. **First-tab overestimate safety.** `line_first_tab` /
   `first_tab_rel` may claim a tab earlier than the truth (including
   the zero init); an overestimate only costs the fast path, never
   correctness, and the fact resets at hard line starts. Preserved by
   the tab corpora in the parity and edit suites.
8. **Origin non-oscillation.** In `wlx_text_geom_window_linear`, the
   advance rule never anchors right of the view's left edge —
   otherwise the retreat rule pulls the origin back next frame and
   the two rules trade a full re-measure every frame. Locked by the
   windowed-origin hold/no-thrash assertions and the perf gate's
   steady-frame bounds.
9. **The stitch precondition.** `wlx_text_geom_set_origin`'s stitch
   arms are valid only when the old origin lies within one unit
   budget of the new one; the guarantee is established by the
   callers (`window_linear`, `ensure_caret`). Locked by the
   windowed-origin exactness sweeps under the additive mock.
10. **Byte offsets exact everywhere.** All approximations are
    confined to x-space (the far-jump origin estimate, the scrollbar
    ranges); a caret or edit offset is never approximate. Locked
    across the editor suites.
11. **The per-unit fallback is permanent.** `measure_text_advances`
    is optional; the prefix-measure path serves every backend and is
    never deleted.
12. **Miss falls back to measuring, everywhere.** Every retained-
    geometry consumer keeps the from-scratch path; a dropped or
    evicted entry costs traffic, never geometry. A caret x or
    selection edge reads both through `wlx_text_record_x_at` (a NULL
    measurement environment asks the store only); the stored hit-test
    walk (`wlx_text_geom_offset_at_x`) and the measuring one
    (`wlx_text_record_offset_at_x`) stay two walks. Locked by the
    eviction and invalidation suites.
13. **Scratch is a single-borrower loan.** `wlx_text_line_scratch`
    has no ownership tracking; two overlapping borrowers corrupt
    records silently. Locked by: *discipline*.
14. **Anchor outcomes are the contract.** The anchor triplet is the
    one authoritative scroll state; every gesture decomposes its
    scroll motion into the anchor at its own site
    (`wlx_editor_anchor_set_scroll_y`), and the wrapped window
    build's bottom clamp is the one sanctioned mid-build anchor
    write. The decomposition plumbing is implementation, free to
    change while the pinned anchor values hold. Locked by the view
    and wrap suites' exact anchor assertions.
15. **Pre-strip sizing.** The set of lines the window considers
    depends only on the scroll position, never on which scrollbars
    are visible (window band height and the wrap overflow answer use
    pre-strip geometry), preventing bar-visibility feedback. Locked
    by the bar-stability tests in the view suite.
16. **Colour never touches geometry.** The span callbacks (text colour
    and background) are consulted only in the draw phase, after every
    geometry consumer, and their answers are never retained; caret,
    hit-test, selection, wrap and measure traffic are identical with a
    hook on and off, and a `NULL` callback draws byte-for-byte what the
    tab walk drew. A background never cuts the text.
    Every piece edge is a text unit boundary (the core snaps the
    answer before any lookup), so on a covering entry every piece's x
    is a stored advance. Locked by the identity pins and the
    with/without-hook equivalence tests in the span-colour and
    span-background suites, and by the coloured and background rows of
    `make perf-editor` against the plain bounds.
17. **The pipeline has no composition concept.** An input method's
    string is a tentative span of ordinary bytes in the widget's
    buffer, applied and dropped by the shared key handler through the
    two span primitives with the journal off; no build, index,
    geometry, wrap, hit-test or measure path carries a composition
    field, flag or branch, and its decoration (the underline and the
    clause band) is a range visual on the record walk the selection
    band uses. The ranges come from one core helper
    (`wlx_text_edit_preedit_ranges`, in the buffer's plain space); each
    widget maps them into its own display space (the inputbox's mask
    under `.password`) and draws them itself, so the record walk learns
    nothing about composition. Locked by the no-composition identity pins in the IME
    suite (byte-identical draw calls and journals with an empty
    `preedit`) and by the composing rows of `make perf-editor` inside
    twice the typing bounds with no index rebuild.
18. **Bisection equals the walk.** The display-text probe
    (`wlx_text_scan_probe`) and the bisected hit test
    (`wlx_text_record_offset_bisect`) answer what the unit walks do,
    field for field and offset for offset. They rely on one property:
    a prefix never narrows as units join it.
    - That holds while the tracking is not negative, which
      `wlx_text_prefixes_grow` gates.
    - A backend whose prefixes shrink under non-negative tracking
      breaks it, and nothing detects that at run time.

    Locked by the generated-text differential tests in
    `tests/test_text_probe.c`, both fit rules and whitespace modes,
    and its measure-traffic pins.

---

## 4. Where Behavior Is Specified

- Pipeline behavior, budgets, backend contract:
  [LINE_RUN_MODEL.md](LINE_RUN_MODEL.md)
- Editor model (index, windowed build, retention, windowed origin,
  wrapped rows, tabs): [EDITOR_MODEL.md](EDITOR_MODEL.md)
- Widget API surface: [WIDGETS.md](WIDGETS.md),
  [API_REFERENCE.md](API_REFERENCE.md)
- Performance instruments: [PERFORMANCE_DIAGNOSTICS.md](PERFORMANCE_DIAGNOSTICS.md)
  and the `make perf-editor` gate.
