# Layout Model

Conceptual guide to `wollix.h` — everything a user needs to know before
writing code.

---

## Table of Contents

1. [Include Pattern](#1-include-pattern)
2. [Frame Loop](#2-frame-loop)
3. [Layout Stack](#3-layout-stack)
4. [Slot Sizing](#4-slot-sizing)
5. [Grid Layouts](#5-grid-layouts)
6. [Layout Capabilities](#6-layout-capabilities)
7. [Alignment](#7-alignment)
8. [Widgets & Option Structs](#8-widgets--option-structs)
9. [Interaction](#9-interaction)
10. [IDs & Persistent State](#10-ids--persistent-state)
11. [Theming](#11-theming)
12. [Backend Contract](#12-backend-contract)
13. [Deferred Drawing](#13-deferred-drawing)

---

## 1. Include Pattern

`wollix.h` is a single-header library. In **exactly one** `.c` file, define
`WOLLIX_IMPLEMENTATION` before including it:

```c
#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
```

In all other files, include without the define to get declarations only:

```c
#include "wollix.h"
```

Then include the backend adapter after `wollix.h`:

```c
#include "wollix_raylib.h"   // or wollix_sdl3.h / wollix_wasm.h
```

---

## 2. Frame Loop

Every frame follows the same structure:

```c
wlx_begin(&ctx, root_rect, input_handler);
    // ... layouts, widgets, drawing ...
wlx_end(&ctx);
```

**`wlx_begin`** resets per-frame state (hot widget, arena pool, command buffer,
debug/perf tracking), calls the input handler to populate `ctx.input`, and sets
the root rect.

**`wlx_end`** replays the deferred command buffer (see [Deferred Drawing](#13-deferred-drawing)),
then closes the frame.

The **input handler** is a callback that reads platform input and writes it to
`ctx->input`. Backend adapters provide one (e.g. `wlx_process_raylib_input`).

### Context Lifetime

```c
WLX_Context ctx = {0};              // zero-init once
wlx_context_init_raylib(&ctx);      // attach backend
ctx.theme = &wlx_theme_dark;        // optional (dark is the default)
```

The backend init helpers (`wlx_context_init_raylib`, `wlx_context_init_sdl3`,
`wlx_context_init_wasm`) populate `ctx->backend`. A zero-initialized context is
enough for default arena settings: `wlx_begin` lazily initializes the arena pool
on the first frame.

To give the arenas a custom allocator (`WLX_Arena_Pool_Config`), set it
before the first frame. It does not zero the context, so the order with the
adapter's init does not matter:

```c
WLX_Context ctx = {0};
wlx_context_init_raylib(&ctx);
wlx_context_set_allocators(&ctx, &cfg);   // before the first wlx_begin
```

When the context is no longer needed, free its buffers:

```c
wlx_context_destroy(&ctx);
```

`WLX_Context` owns dynamically-growing buffers (arena pool, command buffer,
state map, scratch offsets). Zero-init it once, then reuse across frames. The
context is not thread-safe — use one per thread if needed.

### Frames on demand

A loop that draws every frame at the display rate keeps a processor core
busy while nothing on screen changes. So `wlx_end` leaves one value
behind, [`wlx_frame_delay`](API_REFERENCE.md#wlx_frame_delay), that says
when the next frame is needed, and each adapter has a helper that waits
until then:

```c
while (!WindowShouldClose()) {
    wlx_begin(&ctx, wlx_raylib_root_rect(), wlx_process_raylib_input);
    BeginDrawing();
        // ... layouts, widgets ...
    wlx_end(&ctx);
    EndDrawing();
    wlx_raylib_wait_frame(&ctx);   // returns when a frame is needed
}
```

| Backend | Call | Where |
|---------|------|-------|
| Raylib | [`wlx_raylib_wait_frame(ctx)`](API_REFERENCE.md#wlx_raylib_wait_frame) | After `EndDrawing` |
| SDL3 | [`wlx_sdl3_wait_frame(ctx)`](API_REFERENCE.md#wlx_sdl3_wait_frame) | After `SDL_RenderPresent`, before the loop polls its events |
| Web | [`wlx_wasm_schedule_frame(ctx)`](API_REFERENCE.md#wlx_wasm_schedule_frame) | After `wlx_end`, inside the exported frame function |

Calling the helper is the whole opt-in. A loop that never calls it draws
every frame, exactly as before, and the core itself never waits, blocks
or skips the application's UI code. With the helper, an untouched
application draws no frames.

**What asks for a frame.** The value is `0` (draw the next frame now), a
positive number of seconds (no frame is needed until then unless input
arrives) or negative (nothing is scheduled: only input needs a frame).
Three things set it, and the earliest wins:

- **Input.** A frame whose held input differs from the previous frame's
  (the pointer position, a button or key held, the modifiers, the
  composition string), or that carries an event (a press, wheel motion, a
  key press or repeat, committed text), asks for the next frame. An event
  asks once: the frame after it does not count as changed because the
  event is over.
- **A change in what was drawn.** `wlx_end` compares the frame's backend
  draw calls, with their resolved positions, against the previous
  frame's. A frame that differs asks for one more. A hover highlight, a
  popup that opens, a value that changed and a CONTENT slot that settles
  a frame late all finish this way: frames continue until one repeats
  the frame before it. A focus ring that moved counts as a change too, also
  where it cannot be seen.
- **Requests.** `wlx_request_frame(ctx)` asks for the next frame now, and
  `wlx_request_frame_after(ctx, seconds)` for one no later than that.
  Wollix asks for its own timers through the same two calls: the caret's
  next blink edge, the rest of a tooltip's delay, and the next frame of
  a drag that scrolls a text widget while the view can still move. It
  also asks when an auto-height scroll panel or a grid's CONTENT column or
  row measures a new size: those lay out with it a frame late, and the
  frame that measured it can look just like the one before (a blank
  spacer added, a widget still clamped to its old cell).

A static UI is at rest a few frames after the last input. A focused text
field costs about four frames a second: each blink edge is one frame that
changes and one that confirms nothing else did.

**What needs a request.** The comparison sees what Wollix sent to the
backend, after the fact. It cannot see:

- pixels that change behind an unchanged texture handle (a video frame,
  a canvas the application repaints);
- anything the application draws itself, outside Wollix;
- data that will change what the next frame draws: the next step of an
  animation, a timer of the application's own, a reply from the network.

Each of these needs a request. `wlx_begin` clears the requests of the
frame before, so whatever is still pending asks again on every frame:

```c
if (run_left > 0.0f) wlx_request_frame(ctx);          // an animation: every frame while it runs
wlx_request_frame_after(ctx, seconds_to_next_tick);   // a clock: one frame per tick
```

`demos/frame_request.c` is the complete example, and
[Timers in a custom widget](WIDGETS.md#timers-in-a-custom-widget) covers
a widget of your own. A request made between frames, where data arrives,
is seen by a native helper when it next looks at the delay; on the web
the export that received the data also calls `wlx_wasm_schedule_frame`,
which then wakes the host at once. The requests are not thread-safe, as
the context is not. Data that arrives on another thread wakes the loop
the platform's way (on SDL3, a pushed event ends the wait), and the
request is made on the loop's thread.

**Frame time spans the rest.** The frame time Wollix reads from the
backend is the real time since the previous frame, the wait included, so
after a rest it can be seconds long. Wollix's timers are measured against
it and keep real time. The frame that ends a rest is also the frame in
which input arrives, so a timer that this input starts or resets (the
caret's blink after a click, a tooltip's delay when the pointer arrives)
must not take that frame's time: Wollix advances its own clocks before
any reset and starts them from the next frame. Read it with
[`wlx_frame_time`](API_REFERENCE.md#wlx_frame_time), and bound
the step of an animation that a long frame would overshoot.

**Install the style transform once.** `wlx_set_style_transform` changes
the text environment on every call, the same function or not, and the
frame after it differs by definition. Call it when the transform changes;
a call before every frame keeps the loop drawing.

**Ages count frames.** Persistent state ages in frames, not seconds
(`WLX_STATE_MIN_AGE`). An application at rest draws few frames, so unused
state lives longer in wall time. Nothing else changes.

**A readout that changes on every frame keeps the loop drawing.** A
frame-rate or frame-time label whose text is new on each frame makes
every frame differ from the one before it, so each asks for the next and
the application never rests. Sample such a number instead: renew it at
most a few times a second, only on a frame the previous one asked for
(its `wlx_frame_delay` was `0`, or a delay that has passed since), and
never on the frame right after a sample. A sample on a frame that merely
happened (a window event brought it, say) is a change nothing asked for.
A sample on the frame after a sample keeps a window that is presented
slowly, a hidden one for instance, drawing for ever. The dashboard's
metric cards and the gallery's frame-cost readout are sampled this way
(`dashboard_update_metrics` in `demos/dashboard/dashboard.c`). Both show
the cost of a frame in milliseconds, not a frame rate: a rate says
little once frames are drawn on demand.

**Checking.** A missed request leaves a stale picture: the animation
stands still until the pointer moves. Build with
[`WLX_FRAME_CHECK`](API_REFERENCE.md#wlx_frame_check) to find one: the
helpers then never wait, and the core reports a frame that drew something
new although no input arrived and no request was due, naming the first
draw call that differs.

---

### Units and the device grid

Every size and position in the layout is in **units**, logical
pixels that the backend maps to device pixels by its content scale (1.0 unless the
window is high-density; see the API reference's "Coordinate space"). Slot
boundaries snap to the device-pixel grid, measured from their layout's
origin, so adjacent fills never leave a seam: at 1.0 that is the unit
grid, exactly as before; at 2.0 boundaries may land on half units; at 1.5
on thirds. The gap between slots is rounded to whole device pixels as well, so
that all gaps of a layout are equally wide and a slot of whole pixels keeps
its size: at 1.5 a `.gap` of 1 is 2 device pixels, at 1.25 it is 1. In a row of
fixed sizes this adds up, by up to half a device pixel per gap, and a row that
fills its box exactly at 1.0 can come out a little longer. Give one slot
`WLX_SLOT_FLEX` where that matters; it takes the difference.

Origins are not snapped: padding, alignment and the scroll
offset move a layout's origin, and its boundaries move with it, so at 1.5
a padding of 5 units (7.5 device pixels) puts every boundary inside it on
a half device pixel. Text that lands between pixels, as centred text often
does, is rounded by the Raylib and SDL3 backends when they draw it (see
"Coordinate space"). The unit values a layout hands to widgets are what the
application sees; the scale itself is readable through `wlx_content_scale`.

## 3. Layout Stack

Layouts divide a rectangle into **slots**. Widgets and nested layouts consume
slots sequentially.

```
┌──────────────────────────┐
│  wlx_layout_begin(ctx, 3, WLX_VERT)
│  ┌──────────────────────┐│
│  │      slot 0          ││  ← first widget or nested layout
│  ├──────────────────────┤│
│  │      slot 1          ││  ← second widget
│  ├──────────────────────┤│
│  │      slot 2          ││  ← third widget
│  └──────────────────────┘│
│  wlx_layout_end(ctx)
└──────────────────────────┘
```

### Linear Layouts

```c
wlx_layout_begin(ctx, count, orient);
    // ... count children ...
wlx_layout_end(ctx);
```

- `count` — number of slots.
- `orient` — `WLX_VERT` (stack top to bottom) or `WLX_HORZ` (left to right).
- By default, all slots get equal size.

### Nesting

Layouts nest by pushing onto an internal stack. A nested layout consumes one
slot from its parent:

```c
wlx_layout_begin(ctx, 2, WLX_HORZ);          // parent: 2 columns

    wlx_layout_begin(ctx, 3, WLX_VERT);      // left column: 3 rows
        wlx_button(ctx, "A");
        wlx_button(ctx, "B");
        wlx_button(ctx, "C");
    wlx_layout_end(ctx);

    wlx_layout_begin(ctx, 2, WLX_VERT);      // right column: 2 rows
        wlx_button(ctx, "D");
        wlx_button(ctx, "E");
    wlx_layout_end(ctx);

wlx_layout_end(ctx);
```

### Dynamic (Auto) Layouts

When the number of children is unknown at layout creation time, use a dynamic
layout. Slots are created on-demand as children are added:

```c
wlx_layout_begin_auto(ctx, WLX_VERT, 40);    // each slot is 40px tall
    for (int i = 0; i < n; i++)
    wlx_button(ctx, labels[i]);
wlx_layout_end(ctx);
```

- `slot_px > 0` — fixed size per slot, in units.
- `slot_px = 0` — variable mode: call `wlx_layout_auto_slot(ctx, size)` before
  each child to set its size. Any `WLX_Slot_Size` type is accepted.

### Mixed-Size Auto Layouts

Dynamic layouts support the full range of `WLX_Slot_Size` types via
`wlx_layout_auto_slot()`. Non-pixel types are resolved to pixels immediately:

```c
wlx_layout_begin_auto(ctx, WLX_VERT, 0);
    // Fixed-size items
    for (int i = 0; i < n; i++) {
        wlx_layout_auto_slot(ctx, WLX_SLOT_PX(36));
        wlx_button(ctx, items[i], .height = 36);
    }
    // Fill remaining space
    wlx_layout_auto_slot(ctx, WLX_SLOT_FLEX(1));
    wlx_label(ctx, "Footer", .height = -1);
wlx_layout_end(ctx);
```

**Supported types and resolution:**

| Type | Resolution in auto layout |
|------|---------------------------|
| `WLX_SLOT_PX(px)` | Exact value in units |
| `WLX_SLOT_PCT(pct)` | Percentage of the layout rect |
| `WLX_SLOT_FILL` | Full viewport height/width (in a grid, the grid's own) |
| `WLX_SLOT_FILL_PCT(pct)` | Percentage of viewport (in a grid, of the grid) |
| `WLX_SLOT_FLEX(w)` | **Greedy** — takes all remaining space |
| `WLX_SLOT_AUTO` | Same as FLEX (greedy remaining) |
| `WLX_SLOT_CONTENT` | Uses `size.value` as pre-resolved pixels (0 if unset, then normal 1px floor) |

Min/max constraints work as expected:

```c
wlx_layout_auto_slot(ctx, WLX_SLOT_FLEX_MIN(1, 50));   // at least 50px
wlx_layout_auto_slot(ctx, WLX_SLOT_PCT_MINMAX(20, 80, 300)); // 20%, clamped
```

> **FLEX is greedy, not proportional.** In a dynamic layout, a FLEX slot
> consumes all remaining space at the point it is declared. Two FLEX slots
> will *not* split evenly — the first takes everything. For proportional
> multi-flex splitting, use a static layout (`wlx_layout_begin_s`).

The pixel-only convenience function `wlx_layout_auto_slot_px(ctx, px)` is
still available and equivalent to `wlx_layout_auto_slot(ctx, WLX_SLOT_PX(px))`.

### Slot Placement Options

Most layout and widget macros that consume a slot accept optional named
arguments, the `WLX_LAYOUT_SLOT_FIELDS` group:

| Field     | Default | Description |
|-----------|---------|-------------|
| `pos`     | `WLX_UNSET`    | Target slot index (unset = next sequential) |
| `span`    | `1`     | Number of consecutive slots to occupy (`0` takes one; a negative value is reported and takes one) |
| `padding` | `0`     | Uniform inset applied to the slot rect |
| `padding_top/right/bottom/left` | `WLX_UNSET` | Per-side slot inset; values `>= 0` override `padding` |

```c
wlx_layout_begin(ctx, 4, WLX_VERT, .padding = 10);
    wlx_button(ctx, "Normal");
    wlx_button(ctx, "Wide", .span = 2);       // occupies slots 1–2
    wlx_button(ctx, "At end", .pos = 3);      // jump to slot 3
wlx_layout_end(ctx);
```

---

## 4. Slot Sizing

By default, slots share space equally. Pass a `sizes` array to control
individual slot dimensions:

```c
WLX_Slot_Size sizes[] = {
    WLX_SLOT_PX(200),       // 200 units
    WLX_SLOT_PCT(30),       // 30% of parent
    WLX_SLOT_FLEX(1),       // remaining space, weight 1
    WLX_SLOT_FLEX(2),       // remaining space, weight 2
};
wlx_layout_begin(ctx, 4, WLX_HORZ, .sizes = sizes);
```

### Size Modes

| Macro | Kind | Description |
|-------|------|-------------|
| `WLX_SLOT_AUTO` | `WLX_SIZE_AUTO` | Equal share of remaining space (weight 1) |
| `WLX_SLOT_PX(px)` | `WLX_SIZE_PIXELS` | Fixed size in units |
| `WLX_SLOT_PCT(pct)` | `WLX_SIZE_PERCENT` | Percentage of parent size |
| `WLX_SLOT_FLEX(w)` | `WLX_SIZE_FLEX` | Weighted share of remaining space |
| `WLX_SLOT_FILL` | `WLX_SIZE_FILL` | Fill entire viewport (the layer's innermost scroll panel, else the window, or an overlay's body); in a grid, the grid's own height or width |
| `WLX_SLOT_FILL_PCT(pct)` | `WLX_SIZE_FILL` | Fill percentage of viewport (in a grid, of the grid) |
| `WLX_SLOT_CONTENT` | `WLX_SIZE_CONTENT` | Measured from child content (frame-delayed): main-axis extent in linear layouts (heights in VERT, intrinsic/explicit widths in HORZ), row heights and column widths in grids |

**Resolution order:** pixels and percents are subtracted from the total first.
The remaining space is distributed among flex and auto slots proportionally to
their weights (auto = weight 1).

### Min/Max Constraints

Any size mode can have min and/or max constraints:

```c
WLX_SLOT_FLEX_MIN(1, 100)         // flex weight 1, at least 100px
WLX_SLOT_FLEX_MAX(1, 300)         // flex weight 1, at most 300px
WLX_SLOT_FLEX_MINMAX(1, 100, 300) // flex weight 1, clamped to [100, 300]
WLX_SLOT_PX_MINMAX(200, 150, 250) // 200px, clamped to [150, 250]
WLX_SLOT_PCT_MINMAX(50, 100, 400) // 50%, clamped to [100, 400]
WLX_SLOT_AUTO_MIN(80)             // auto, at least 80px
WLX_SLOT_AUTO_MAX(200)            // auto, at most 200px
WLX_SLOT_FILL_MIN(100)            // fill viewport, at least 100px
WLX_SLOT_FILL_MAX(400)            // fill viewport, at most 400px
WLX_SLOT_FILL_MINMAX(100, 400)    // fill viewport, clamped to [100, 400]
```

A `0` for min or max means unconstrained.

### Advanced: Redistribute Mode

By default, clamping uses iterative freeze-and-redistribute: when a slot clamps
to its min or max, its surplus or deficit is handed to unfrozen flex/auto
siblings so the resolved boundary stays at `total` (no gap, no overflow). Define
`WLX_SLOT_SINGLE_PASS_CLAMP` before including `wollix.h` to opt out and use the
simpler O(n) single-pass clamp, which may leave a gap or overflow when min/max
fires.

Redistribution cannot remove a *physical* floor: if the fixed and min-clamped
sizes together exceed the container, there is no slack to redistribute and the
boundary still overflows. Contain that with an opt-in layout `.clip`; under
`WLX_DEBUG` an over-allocating layout emits a one-time warning unless it (or an
ancestor) clips.

---

## 5. Grid Layouts

Grids arrange children in a 2D rows × columns matrix.

### Fixed Grid

```c
wlx_grid_begin(ctx, 3, 4);              // 3 rows, 4 columns
    for (int i = 0; i < 12; i++)
    wlx_button(ctx, labels[i]);      // auto-advances left→right, top→bottom
wlx_grid_end(ctx);
```

Children fill cells left-to-right, wrapping to the next row automatically.

### Grid with Explicit Sizes

```c
WLX_Slot_Size row_sizes[] = { WLX_SLOT_PX(50), WLX_SLOT_FLEX(1), WLX_SLOT_PX(30) };
WLX_Slot_Size col_sizes[] = { WLX_SLOT_PX(200), WLX_SLOT_FLEX(1) };
wlx_grid_begin(ctx, 3, 2, .row_sizes = row_sizes, .col_sizes = col_sizes);
    // ...
wlx_grid_end(ctx);
```

### Content-Sized Rows

Grid rows support `WLX_SLOT_CONTENT` sizing. Each CONTENT row measures the
tallest widget placed in that row (across all columns) and uses that height
on the next frame. This uses the same one-frame-delay persistent state
mechanism as linear CONTENT slots.

```c
WLX_Slot_Size row_sizes[] = {
    WLX_SLOT_CONTENT,           // adapts to tallest widget in row 0
    WLX_SLOT_CONTENT_MIN(50),   // at least 50px regardless of content
    WLX_SLOT_CONTENT_MAX(30),   // capped at 30px even if content is taller
    WLX_SLOT_PX(100),           // fixed rows can be mixed freely
};
wlx_grid_begin(ctx, 4, 3, .row_sizes = row_sizes);
    // ... 12 widgets ...
wlx_grid_end(ctx);
```

Min/max constraints work as expected: `WLX_SLOT_CONTENT_MIN(px)` sets a floor,
`WLX_SLOT_CONTENT_MAX(px)` sets a ceiling, and `WLX_SLOT_CONTENT_MINMAX(lo, hi)`
sets both. CONTENT rows can be mixed with PX, FLEX, PCT, and other row types
in the same grid.

> **Note:** a grid with a CONTENT row may have at most 32 rows
> (`WLX_CONTENT_SLOTS_MAX`).

### Content-Sized Columns

Grid columns support `WLX_SLOT_CONTENT` sizing too. Each CONTENT column
takes the widest width the cells in that column offer (across all rows)
and uses it on the next frame. A cell offers its widget's explicit
`.width`, else the widget's intrinsic width: the single-line text measure
and the like, listed per widget in WIDGETS.md under "Intrinsic widths".
The cell's own width is never offered, so a column does not feed itself.

```c
WLX_Slot_Size col_sizes[] = {
    WLX_SLOT_CONTENT,           // fits the widest label in column 0
    WLX_SLOT_CONTENT_MAX(160),  // fits, but never wider than 160px
    WLX_SLOT_FLEX(1),           // the rest
};
wlx_grid_begin(ctx, 4, 3, .col_sizes = col_sizes);
    // ... 12 widgets ...
wlx_grid_end(ctx);
```

- **Clamps** work as for rows. Under `WLX_SLOT_CONTENT_MAX` the text wraps
  inside the clamp, and the measurement stays the single-line width.
- **Widgets that fill their slot** (slider, progress bar, inputbox,
  textarea, editor, scroll panel) and **nested layouts** offer no width.
  A column that holds only those takes its minimum, so give it
  `WLX_SLOT_CONTENT_MIN` or a fixed size.
- **`wlx_grid_begin_auto`** accepts CONTENT columns as well: its column
  count is fixed. The column takes the widest cell among the rows laid
  out in the frame. Under a list clipper those are the rows on screen, so
  the column can change width as the list scrolls; a minimum, a maximum
  or a fixed width prevents that.
- **`wlx_grid_begin_auto_tile`** does not: its column count comes from
  the width, so a column sized by its content would decide how many
  columns there are. CONTENT in its `col_sizes` takes its minimum.
- **Rows and columns together.** One grid may have CONTENT rows and
  CONTENT columns. Each axis keeps its own measurements.

> **Note:** a grid with a CONTENT column may have at most 32 columns
> (`WLX_CONTENT_SLOTS_MAX`). Past that the grid is reported
> (`WLX_ERR_LIMIT`) and its CONTENT columns take their minimum.

### Spanning cells and CONTENT tracks

A cell that spans several rows sizes no CONTENT row, and a cell that
spans several columns sizes no CONTENT column. Its extent belongs to no
single track, so only one-track cells size a track. The cell still counts
on the axis it does not span: a two-column cell in one row sizes that
row.

When a spanning cell holds more than the tracks under it provide, its
content overflows or clips by the widget's own options. Give one of the
spanned tracks `WLX_SLOT_CONTENT_MIN` or a fixed size to make room.

A row-spanning cell does not make the grid taller either. A grid tells
its parent how tall its content is, and a CONTENT slot or an auto-height
scroll panel around the grid sizes to that. It reports the sum of the
tallest one-row cell of each row, or its rows' total when that is larger
(except in the case below). Cells that span rows are left out of the sum,
since a widget with no height reports the height of its cell, which over
a span already includes the other rows.

So a grid whose every cell spans rows reports at most its rows' total.
When a parent sizes to such a grid, give the rows a pixel size.

A percentage, `FILL`, `FLEX` or `AUTO` row resolves from the grid's own
height. In a grid, `FILL` is a share of the grid, not of the viewport: a
`FILL` row is the grid's whole height, gaps included, and
`WLX_SLOT_FILL_PCT(p)` that share of it. Some grids get their height from
their own last report:
- a grid in a CONTENT slot or a CONTENT row;
- a grid that is an auto-height scroll panel's body;
- a grid in a percentage, `FILL`, flexible or equal slot of a layout
  that itself gets its height that way.

There, the rows' total would feed the height back: rows adding up to more
than the grid would grow it every frame, and a flexible row would hold it
at its largest, so it never shrank. Such a grid reports the sum alone, in
which a pixel row counts at least its whole height. It follows its
content both ways. Rows that add up to more than the grid (a `FILL` row
beside any other row, or percentages over 100 %) then draw past it, as
they do in a fixed slot. A `WLX_DEBUG` build reports them once, as it
reports rows that resolve past a grid's height in any slot.

A grid with a flexible row (`AUTO` or `FLEX`) beside a fixed one (pixels,
or a share: a percentage or `FILL`) counts its fixed rows by their own
heights in that sum, since the flexible row takes whatever height the
grid is given:

- A cell taller than its fixed row counts only the row; it would
  otherwise grow the grid by its overflow on every frame. The taller cell
  draws past its row instead, as it does in a grid with only fixed rows,
  and a `WLX_DEBUG` build reports the row once.
- A pixel row whose cells are shorter still counts its whole height,
  which it draws, so the flexible row gets all of its own content.
- A percentage or `FILL` row whose cells are shorter counts only its
  cells. Its height is a share of the grid's, so counting it would grow
  the grid toward it frame after frame. The flexible row then comes up
  short by the row's spare height, so beside a flexible row in a CONTENT
  slot, size the row in pixels. A `FILL` row leaves a flexible row beside
  it nothing at all.

### Widget Contribution Rule

A widget contributes to its parent's CONTENT measurement as follows.
`pad_x` and `pad_y` are its slot padding (`.padding` and the per-side
fields), left plus right and top plus bottom; the cell is the slot inset
by that padding.

- **Explicit `.height`:** contributes `max(.height, min_h) + pad_y`, so
  the slot holds the widget at its height inside its padding.
- **No explicit `.height`:** contributes `max(min_h + pad_y, cell.h)`,
  where `min_h` is the widget's declared minimum height and `cell.h` is
  the space the parent gave it last frame. The cell is already inside
  the padding, and the slot is never offered back whole, so a widget
  whose height is removed shrinks to its padded minimum.
- **Width:** an explicit `.width`, else the intrinsic width, at least
  `min_w`, plus `pad_x`. A widget with neither offers no width, its
  padding included.
- **Only CONTENT tracks take the padding.** A widget in a fixed or
  flexible slot, or in a fixed grid row, contributes its height without
  padding (`.height`, else `max(min_h, cell.h)`): the slot sets that
  height, and the parent's content total, by which an auto-height scroll
  panel scrolls, stays the sum of its slots.
- **A fixed slot of a vertical layout counts whole.** What a child
  counts toward a VERT layout's content height depends on what sizes its
  slot:

  | The slot | Kinds | A widget or scroll panel counts | A nested layout counts |
  |---|---|---|---|
  | fixed | `PX`; `FILL` (it takes the visible height, not the layout's); an auto slot sized in pixels, by its CONTENT value or by the layout's slot size | the slot | the slot |
  | CONTENT | `CONTENT` | its own height (that is the slot's measure) | the slot |
  | a share | `PERCENT`, `FLEX`, `AUTO`, equal slots, a `PERCENT` or `FLEX` auto slot | its own height | its own height |
  | a span | more than one slot | its own height | its own height |

  A shorter child in a fixed slot leaves the rest of the slot, which the
  layout still draws; a taller one draws past it, which adds nothing. So
  in a layout sized by its content (a CONTENT slot, an auto-height scroll
  panel), a `FLEX` slot beside it gets all of its content, the layout does
  not grow by the overflow, and every row of an auto layout or after a
  `FILL` slot can be scrolled to. A share counts the child's own height:
  the slot follows the layout's height, and counting it would feed that
  height back.
- **A layout's own gaps:** a VERT layout adds one gap between each two
  children it placed, and a nested layout adds its gaps and padding to
  its height before it reports it. A child over several slots is one
  placement; the gaps inside its span are in its slot already.
- **Rounding:** a measured CONTENT size is rounded up to the device-pixel
  grid before the slot or track takes it, so a slot is never narrower or
  shorter than its content, however the boundaries around it snap. A
  measure of 36.25 px gives a 37 px slot at content scale 1 and 36.5 px
  at scale 2; a whole measure is kept.
- **A span of several slots:** in a linear layout, a widget, nested layout
  or scroll panel with `.span > 1` contributes to the first slot of its
  span, and counts its own height toward the layout's content height,
  even over `PX` slots.
- **In a grid:** a cell's height counts toward its row when the cell
  spans one row: toward a CONTENT row's height, and toward the content
  height the grid reports to its own parent. Its width counts toward its
  CONTENT column when it spans one column (see "Spanning cells and
  CONTENT tracks"). The width is the explicit `.width`, else the
  intrinsic width; there is no cell-width fallback.

Built-in widgets (label, button, checkbox, inputbox, editor, slider,
stepper, toggle, radio, dropdown, menu button) default `min_height` to the resolved
`font_size` when unset; `wlx_progress` defaults it to its track height.  This guarantees CONTENT slots measure to a non-zero value on
the first frame, even when nested layouts allocate zero space due to
the frame-delayed measurement model.

The generic `wlx_widget()` does not default `min_height` -- set it
explicitly if the widget lives inside a CONTENT slot without a fixed
`.height`.

### Explicit Cell Placement

Use `wlx_grid_cell()` to place a child at a specific row/column with optional spans:

```c
wlx_grid_begin(ctx, 3, 3);
    wlx_grid_cell(ctx, 0, 0, .col_span = 2);    // row 0, cols 0–1
    wlx_label(ctx, "Wide header");

    wlx_grid_cell(ctx, 1, 2, .row_span = 2);    // rows 1–2, col 2
    wlx_label(ctx, "Tall sidebar");
wlx_grid_end(ctx);
```

### Auto-Growing Grid

When the number of rows is unknown:

```c
wlx_grid_begin_auto(ctx, 3, 40);        // 3 columns, 40px per row
    for (int i = 0; i < n; i++)
    wlx_button(ctx, items[i]);       // rows grow as needed
wlx_grid_end(ctx);
```

Use `wlx_grid_auto_row_px(ctx, px)` to override the height of the next row.

### Tile Grid

Automatically compute column count from tile dimensions:

```c
wlx_grid_begin_auto_tile(ctx, 120, 120);    // 120×120 tiles
    for (int i = 0; i < n; i++)
    wlx_widget(ctx, ...);
wlx_grid_end(ctx);
```

---

## 6. Layout Capabilities

### Sizing Support

| Layout | Axis | PX | PCT | FLEX | AUTO | FILL | CONTENT | Min/Max |
|---|---|---|---|---|---|---|---|---|
| `wlx_layout_begin` | slots (VERT/HORZ) | Yes | Yes | Yes | Yes | Yes | Yes | Yes |
| `wlx_layout_begin_s` | slots (VERT/HORZ) | Yes | Yes | Yes | Yes | Yes | Yes | Yes |
| `wlx_layout_begin_auto` (slot_px>0) | per-slot uniform | Fixed | -- | -- | -- | -- | -- | -- |
| `wlx_layout_begin_auto` (slot_px=0) | per-slot via `auto_slot` | Yes | Yes | Yes | Yes | Yes | Passthrough\* | Yes |
| `wlx_grid_begin` | rows | Yes | Yes | Yes | Yes | Yes | Yes | Yes |
| `wlx_grid_begin` | cols | Yes | Yes | Yes | Yes | Yes | Yes | Yes |
| `wlx_grid_begin_auto` | rows (dynamic) | Fixed | -- | -- | -- | -- | -- | -- |
| `wlx_grid_begin_auto` | cols | Yes | Yes | Yes | Yes | Yes | Yes | Yes |
| `wlx_grid_begin_auto_tile` | rows (dynamic) | Fixed | -- | -- | -- | -- | -- | -- |
| `wlx_grid_begin_auto_tile` | cols | Derived | -- | -- | -- | -- | -- | -- |

\* `wlx_layout_auto_slot` with CONTENT reads `size.value` as pre-resolved px.
If no value is supplied it starts at 0 and then follows the normal dynamic-slot
1px floor. No persistent measurement loop exists here - the caller must supply
the value.

In a grid, FILL resolves against the grid itself: a `FILL` row is the grid's
height and a `FILL` column its width, gaps included.

### Restrictions

| Layout | Restrictions |
|---|---|
| `wlx_layout_begin` | Slot count must be known at begin time. Max 32 slots when using CONTENT (`WLX_CONTENT_SLOTS_MAX`). CONTENT measures the main axis: child heights in VERT layouts, children's intrinsic or explicit widths in HORZ layouts (see WIDGETS.md § Intrinsic widths). Measured extents settle one frame after content changes; on the measuring frame the deferred replay shifts recorded commands to the corrected offsets on both axes (dy in VERT, dx in HORZ), scissors included, so drawn positions land correct within the frame. In a VERT layout, a child in one fixed slot (`PX`, `FILL`, an auto slot) counts the slot's height toward the layout's content height, whatever its own, and the layout adds one gap between each two children it placed. Nested layouts contribute no intrinsic width — give the slot an explicit size or MIN clamp, or place the width-defining widget directly in the slot. |
| `wlx_layout_begin_s` | Same as `wlx_layout_begin`; count derived from `WLX_SIZES()` macro. |
| `wlx_layout_begin_auto` | Sequential access only (no `pos`). Any layout nests inside the body, dynamic ones (`wlx_layout_begin_auto`, `wlx_grid_begin_auto`, a list clipper) included. When `slot_px=0`, every child must call `wlx_layout_auto_slot` before use. CONTENT via `auto_slot` is not auto-measured (caller-supplied value, or 1px after the floor). |
| `wlx_grid_begin` | Row and column count fixed at begin time. CONTENT supported in `row_sizes` (per-row max height) and in `col_sizes` (per-column max intrinsic or explicit width), both with a one-frame delay and no same-frame correction. A cell that spans several tracks on an axis sizes no CONTENT track on that axis. Beside a flexible row, a pixel row counts exactly its own height toward the grid's content height and a percentage or `FILL` row at most its own height: a taller cell draws past its row rather than growing the grid. `FILL` resolves against the grid, not the viewport. A grid that gets its height from its own content report counts its rows' content, never their total; rows over the grid's height draw past it, and `WLX_DEBUG` reports them. With a CONTENT row, at most 32 rows; with a CONTENT column, at most 32 columns (`WLX_CONTENT_SLOTS_MAX`). Max `WLX_MAX_SLOT_COUNT` rows/cols. |
| `wlx_grid_begin_auto` | Column count fixed; rows grow dynamically, also to a row a `wlx_grid_cell` placement names. Requires `row_px > 0` (no zero or content-sized rows). Per-row override via `wlx_grid_auto_row_px` consumed once. CONTENT supported in `col_sizes` (the widest cell among the rows laid out in the frame, one-frame delay; at most 32 columns). |
| `wlx_grid_begin_auto_tile` | Same as `wlx_grid_begin_auto`. Column count derived from `floor(width / tile_w)`, minimum 1. `col_sizes` in opt is accepted but column count is computed from tile width. CONTENT in `col_sizes` is not measured (it takes its minimum). |
| All layouts | CONTENT sizing uses one-frame delay (0px first frame, measured on second). Use `WLX_SLOT_CONTENT_MIN()` to avoid visual pop. |
| All layouts | Persistent state keyed by `__FILE__`/`__LINE__` — duplicate calls at same source location share state (e.g. layouts in loops). |
| All layouts | A contract violation (a child past the slot count, a grid cell outside the grid, an end without a begin or of the wrong kind, a widget with no layout open, a count of 0) is reported through the context's error handler in every build and then degrades: the child gets a zero-size rect at the layout's far edge and contributes nothing, the placement is ignored, the end returns (or, of the wrong kind, closes each container with its own end), the widget takes the root rect, the count becomes 1. Debug builds still stop at the site by default. See API_REFERENCE.md § Error Reporting. |

---

## 7. Alignment

`WLX_Align` controls where a widget is positioned within its slot when the
widget is smaller than the slot:

```
WLX_TOP_LEFT      WLX_TOP_CENTER      WLX_TOP_RIGHT
WLX_LEFT          WLX_CENTER          WLX_RIGHT
WLX_BOTTOM_LEFT   WLX_BOTTOM_CENTER   WLX_BOTTOM_RIGHT
WLX_TOP           (= WLX_TOP_CENTER)
WLX_BOTTOM        (= WLX_BOTTOM_CENTER)
WLX_LEFT          (= vertically centered, left)
WLX_RIGHT         (= vertically centered, right)
WLX_ALIGN_NONE    (= top-left, no centering)
```

Used in two places:

1. **Slot alignment** — `slot_align` in option structs positions the widget
   rect within its slot.
2. **Content alignment** — `content_align` in text-based widgets aligns text
   within the widget rect.

```c
wlx_button(ctx, "Centered", .slot_align = WLX_CENTER, .content_align = WLX_CENTER);
```

If the widget is larger than its slot, it is clamped to the slot bounds
unless the widget sets `overflow = true` (a sizing field: widgets only, a
layout or grid always stays inside its slot).

---

## 8. Widgets & Option Structs

Every widget follows the same pattern:

```c
return_value = widget_name(ctx, required_args, .option = value, ...);
```

The trailing named arguments are **optional overrides** via C99 designated
initializers. Omitted fields use sensible defaults (from the theme or
hard-coded fallbacks).

### How It Works Internally

Each widget has three parts:

1. **Option struct** — e.g. `WLX_Button_Opt`, with fields for placement, sizing,
   typography, and styling.
2. **Default macro** — e.g. `wlx_default_button_opt(...)`, fills defaults and
   applies your overrides.
3. **User macro** — e.g. `wlx_button(ctx, text, ...)`, calls the `_impl` function
   with the default-initialized option struct.

### Shared Fields

Widget option structs share these field groups, depending on widget type:

**Placement** (from `WLX_LAYOUT_SLOT_FIELDS`):

| Field | Default | Description |
|-------|---------|-------------|
| `pos` | `WLX_UNSET` | Slot index |
| `span` | `1` | Slot span |
| `padding` | `0` | Slot inset |
| `padding_top/right/bottom/left` | `WLX_UNSET` | Per-side slot inset; values `>= 0` override `padding` |

**Sizing** (from `WLX_WIDGET_SIZING_FIELDS`):

| Field | Default | Description |
|-------|---------|-------------|
| `overflow` | `false` | Allow exceeding slot bounds |
| `slot_align` | `WLX_LEFT` | Position within slot |
| `width` | `WLX_UNSET` | Widget width (unset = fill slot; `0` = zero width) |
| `height` | `WLX_UNSET` | Widget height (unset = fill slot; `0` = zero height) |
| `min_width` | `0` | Minimum width (`0` = none) |
| `min_height` | `0` | Minimum height (`0` = none) |
| `max_width` | `0` | Maximum width (`0` = none) |
| `max_height` | `0` | Maximum height (`0` = none) |
| `opacity` | `WLX_UNSET` | Opacity (unset = fully opaque) |

**State** (interactive widgets only, from `WLX_WIDGET_STATE_FIELDS`):

| Field | Default | Description |
|-------|---------|-------------|
| `disabled` | `false` | Disable click/focus/drag activation while preserving hover arbitration |
| `take_focus` | `false` | Ask for the keyboard focus, once each time it turns on. See [Focus from code](#focus-from-code) |
| `out_focused` | `NULL` | Receives whether the widget holds the focus ring, or, for a text field, takes typing |

**Typography** (text widgets, from `WLX_TEXT_TYPOGRAPHY_FIELDS`; `wrap` is a
separate opt-in field):

| Field | Default | Description |
|-------|---------|-------------|
| `font` | `WLX_FONT_DEFAULT` | Font handle |
| `font_size` | `0` | Font size (`0` = use theme) |
| `content_align` | `WLX_LEFT` | Text alignment within widget |
| `spacing` | `0` | Extra character spacing (`0` = backend default) |
| `wrap` | varies | Word-wrap long text on widgets that embed `WLX_TEXT_WRAP_FIELDS`; slider omits it |

`.text_overflow = WLX_TEXT_OVERFLOW_ELLIPSIS` ends a text that is cut with `...`, on a
label, button, checkbox, toggle, radio, dropdown, menu and menu button
([Text that does not fit](WIDGETS.md#text-that-does-not-fit-wlx_text_overflow_fields)).

**Colors** (from `WLX_TEXT_COLOR_FIELDS`):

| Field | Default | Description |
|-------|---------|-------------|
| `front_color` | `{0}` | Text color (`{0}` = use theme foreground) |
| `back_color` | `{0}` | Background color (`{0}` = use theme surface) |

**Content padding** (widgets that embed `WLX_CONTENT_PADDING_FIELDS`):

| Field | Default | Description |
|-------|---------|-------------|
| `content_padding` | `WLX_UNSET` | Uniform inset around widget content; `WLX_PADDING_USE_THEME` opts into `theme.padding` |
| `content_padding_top/right/bottom/left` | `WLX_UNSET` | Per-side content inset; values `>= 0` override the uniform value |

**Border** (bordered widgets, from `WLX_BORDER_FIELDS`):

| Field | Default | Description |
|-------|---------|-------------|
| `border_color` | `{0}` | Uniform border color (`{0}` = theme/widget fallback) |
| `border_width` | `WLX_UNSET` | Uniform border width (unset = theme default, `0` = none) |
| `roundness` / `rounded_segments` | `WLX_UNSET` | Corner roundness (fraction of shorter side) and segment count |
| `corner_radius` | `0` | Absolute corner radius in **units**; `> 0` overrides `roundness`, `0` = unset |
| `border_color_top/right/bottom/left` | `{0}` | Per-side border color; `{0}` inherits `border_color` |
| `border_width_top/right/bottom/left` | `WLX_UNSET` | Per-side border width; `< 0` inherits `border_width`, `0` switches that edge off |

### Per-side container decor

`wlx_layout_begin`, `wlx_grid_begin`, `wlx_grid_begin_auto`, and the
`WLX_Panel_Opt` body carry the same container decor (`back_color`,
`border_color`, `border_width`, `roundness`) **plus** the eight per-side fields
above. They let a container draw a two-tone bevel (per-side color) or a
single-edge accent bar (per-side width) declaratively, keeping the chrome inside
the container's own draw range (correct clip/layer/opacity ordering) instead of
reaching for raw command emitters.

Sentinels match the widget border: a per-side color `{0}` inherits
`border_color`, a per-side width `< 0` inherits `border_width`, and `0` switches
an edge off. When every edge resolves equal the uniform rounded/sharp path is
used unchanged; when any edge differs, each active edge draws as a **sharp**
span (per-side strokes do not follow corner roundness). To make a container's
own background or border react to hover, see [Interactive containers](#interactive-containers).

```c
// Glass module surface: light top/left, dark bottom/right, translucent fill.
wlx_layout_begin(ctx, 1, WLX_VERT,
    .back_color = glass_fill, .roundness = 0.10f, .rounded_segments = 8,
    .border_color_top = edge_light, .border_color_left = edge_light,
    .border_color_bottom = edge_dark, .border_color_right = edge_dark,
    .border_width_top = 1, .border_width_left = 1,
    .border_width_bottom = 1, .border_width_right = 1);
```

### Interactive containers

Containers can be made hover/click-reactive directly, without a probe widget, by
setting `interact` on the begin opt. `begin` resolves the interaction on the
container rect (using its scope id), styles its own chrome from the hover-variant
colors, and hands the raw `WLX_Interaction` back through `interact_out` for child
styling and side effects. `interact = 0` (the default) skips the query, so
non-interactive containers pay nothing.

```c
// A row that is one click target, its text included. True when it was clicked.
bool file_link(WLX_Context *ctx, const char *name, WLX_Color accent) {
    WLX_Color wash = accent;
    wash.a = 40;
    WLX_Interaction it;
    wlx_layout_begin(ctx, 1, WLX_VERT, .id = name,
        .interact = WLX_INTERACT_CLICK | WLX_INTERACT_HOVER, .interact_out = &it,
        .back_color = (WLX_Color){0}, .hover_back_color = wash,
        .border_width_left = 2, .border_color_left = (WLX_Color){0},
        .hover_border_color_left = accent);   // the bar appears on hover
        wlx_label(ctx, name, .front_color = it.hover ? accent : ctx->theme->foreground);
    wlx_layout_end(ctx);
    return it.clicked;
}
```

- **Color-only, replace semantics.** Hover twins exist for the background and
  the uniform/per-side border colors only (`hover_back_color`,
  `hover_border_color`, `hover_border_color_top/right/bottom/left`). A non-zero
  twin replaces its base color while hovered; a `{0}` twin keeps the base. There
  are no hover-variant width/gradient/shadow/glow fields — an *appearing* border
  is a constant width with a transparent base color toggled to an accent twin.
- **Supported flags.** `HOVER`, `CLICK`, `KEYBOARD`. `FOCUS`/`DRAG` are not
  supported on containers.
- **Interactive children win the press.** Ownership is topmost-wins:
  the innermost candidate under the pointer - the latest query at that point,
  so a nested `wlx_button` beats the container that wraps it - owns a press,
  and the container reports `clicked` only when the press lands on its own
  non-interactive area. Hover is resolved the same way. Keep a container's
  own `CLICK` for the composite region (the card, the row); a child button
  inside it fires its own click without stealing the container's.
- **Everything else inside is part of it:** labels, `wlx_widget` boxes, images,
  separators, progress bars and disabled widgets. A click on the text of a card
  is a click on the card.

### Absolute corner radius (`corner_radius`)

`roundness` is a fraction of the container's shorter side, so a layout of
differently sized panels rounded with one constant gets a different pixel corner
per panel. `corner_radius` declares the radius in **units** instead. It is
resolved centrally at draw time against the container's final rect with
`clamp(2 * corner_radius / min(w,h), 0, 1)`, so panels of any size share the same
pixel corner. `corner_radius > 0` overrides `roundness` for that container; the
default `0` leaves the existing fractional behavior untouched (a sharp corner is
still `roundness = 0`). Values past `min(w,h)/2` clamp to a full pill. Only the
fill follows the radius - per-side (two-tone) borders stay sharp spans. The field
is carried by every container decor path (`wlx_layout_begin`, `wlx_grid_begin`,
`wlx_grid_begin_auto`, and the `WLX_Panel_Opt` body); widget primitives that
draw their own rounded shapes ignore it in v1.

```c
// Two differently sized modules, identical 8 px corner regardless of size.
wlx_layout_begin(ctx, 1, WLX_VERT, .back_color = glass_fill, .corner_radius = 8.0f);
```

### Widget Quick Reference

**`wlx_label`** — static text display:
```c
wlx_label(ctx, "Hello", .font_size = 20, .content_align = WLX_CENTER, .wrap = true);
```

**`wlx_button`** — clickable, returns `true` on click:
```c
if (wlx_button(ctx, "OK", .height = 40, .back_color = WLX_RGBA(0, 120, 200, 255)))
    do_something();
```

`wlx_button` and `wlx_label` can also render optional image content via
`.texture`, `.texture_scale`, `.image_placement`, `.image_size`, and related
image fields.

**`wlx_checkbox`** — toggle, returns `true` when state changes:
```c
bool enabled = false;
if (wlx_checkbox(ctx, "Enable", &enabled))
    printf("toggled: %d\n", enabled);
```

**`wlx_checkbox` with texture mode** — checkbox with custom textures:
```c
wlx_checkbox(ctx, "Mute", &muted,
    .tex_checked = checked_tex, .tex_unchecked = unchecked_tex);
```

**`wlx_inputbox`** — text input field, returns `true` while focused:
```c
char name[128] = {0};
if (wlx_inputbox(ctx, "Name:", name, sizeof(name), .height = 40))
    printf("editing: %s\n", name);
```

**`wlx_slider`** — drag to set a float value, returns `true` while interacting:
```c
float vol = 0.5f;
wlx_slider(ctx, "Volume", &vol, .min_value = 0, .max_value = 1);
```

**`wlx_stepper`** / **`wlx_stepper_int`** — one value between two arrows, an entry of
a list or a whole number, returns `true` when it changes:
```c
static const char *const scales[] = { "Auto", "1x", "2x" };
int scale = 0, percent = 70;
wlx_stepper(ctx, "Scale", &scale, scales, 3);
wlx_stepper_int(ctx, "Music", &percent, .step = 10);
```

**`wlx_scroll_panel`** — scrollable container (begin/end pair):
```c
wlx_scroll_panel_begin(ctx, content_height);
    // ... child widgets ...
wlx_scroll_panel_end(ctx);
```

Pass `content_height = -1` for auto-height mode, where the library measures
content height from the first frame and applies it on subsequent frames.

**`wlx_widget`** — generic custom widget that occupies a slot without any built-in drawing:
```c
wlx_widget(ctx, .width = 100, .height = 40);
// use wlx_get_interaction() after this to handle input
```

**`wlx_separator`** — horizontal or vertical divider line:
```c
wlx_separator(ctx);
wlx_separator(ctx, .back_color = WLX_RGBA(100, 100, 100, 255), .thickness = 2.0f);
```

**`wlx_progress`** — progress bar, value in [0, 1]:
```c
wlx_progress(ctx, 0.75f);
wlx_progress(ctx, value, .fill_color = WLX_RGBA(0, 200, 80, 255), .height = 12);
```

**`wlx_image`** — draw a texture region with scale, alignment, source rect, and tint:
```c
wlx_image(ctx, texture, .scale = WLX_IMAGE_SCALE_FIT, .tint = WLX_RGBA(255, 255, 255, 255));
```

**`wlx_toggle`** — on/off toggle switch, returns `true` when state changes:
```c
bool enabled = false;
if (wlx_toggle(ctx, "Dark mode", &enabled))
    apply_theme(enabled);
```

**`wlx_radio`** — radio button in a group, returns `true` when selected:
```c
int selected = 0;
wlx_radio(ctx, "Option A", &selected, 0);
wlx_radio(ctx, "Option B", &selected, 1);
wlx_radio(ctx, "Option C", &selected, 2);
```

**`wlx_split`** — two-pane split layout with independent scroll panels:
```c
wlx_split_begin(ctx, .first_size = WLX_SLOT_PX(240));
    // first pane content (left / top)
    wlx_label(ctx, "Sidebar");
wlx_split_next(ctx);
    // second pane content (right / bottom)
    wlx_label(ctx, "Main area");
wlx_split_end(ctx);
```

**`wlx_panel`** — titled container that auto-counts its children:
```c
wlx_panel_begin(ctx, .title = "Settings", .gap = 8);
    wlx_checkbox(ctx, "Enable audio", &audio);
    wlx_slider(ctx, "Volume", &vol);
wlx_panel_end(ctx);
```

The panel counts children between `wlx_panel_begin` and `wlx_panel_end`
automatically, so no slot count is needed.

**`wlx_overlay`** — absolutely positioned subtree on the next layer
(begin/end pair). It consumes no parent slot, draws over everything on
lower layers, and its widgets win input over whatever they cover:
```c
wlx_overlay_begin(ctx, 1, ((WLX_Rect){ 200, 100, 300, 180 }),
    .back_color = panel_color, .border_width = 1);
    wlx_label(ctx, "Floating content");
wlx_overlay_end(ctx);
```

**`wlx_dropdown`** — closed face showing the selected option; clicking
toggles an overlay list below it. Returns `true` when the selection
changes. Escape or a press outside the dropdown closes the list:
```c
static int size = 1;
const char *sizes[] = { "Small", "Medium", "Large" };
if (wlx_dropdown(ctx, "size", &size, sizes, 3))
    apply_size(size);
```

**`wlx_tooltip_for`** — pointer-anchored tip for an anchor rect after a
hover delay (default 0.5 s). Draw-only: it never takes part in input:
```c
wlx_button(ctx, "Save");
wlx_tooltip_for(ctx, wlx_last_rect(ctx), "Write the file to disk");
```

**`wlx_menu`** — point-anchored menu with a caller-owned open flag; item
click, Escape, or an outside press closes it. `wlx_menu_button_begin` is
the button-anchored variant (its face toggles the menu like a dropdown),
and `wlx_submenu_begin` nests one submenu level, anchored beside its
trigger item automatically:
```c
static bool open = false;
if (wlx_button(ctx, "Menu")) open = true;
if (wlx_menu_begin(ctx, &open, x, y)) {
    if (wlx_menu_item(ctx, "Copy"))  do_copy();
    if (wlx_menu_item(ctx, "Paste")) do_paste();
    wlx_menu_end(ctx);
}
```

---

## 9. Interaction

Widgets use `wlx_get_interaction()` internally to handle mouse and keyboard
input. You typically don't call it directly — widgets do it for you. But
understanding the model helps when building custom widgets.

### Interaction Modes

Modes are flags combined with bitwise OR. Use **one** primary mode (CLICK,
FOCUS, or DRAG) optionally combined with HOVER and KEYBOARD:

| Flag | Behavior |
|------|----------|
| `WLX_INTERACT_HOVER` | Track whether the mouse is over the widget rect |
| `WLX_INTERACT_CLICK` | Button-like: activate on press, fire `clicked` on release while hovering |
| `WLX_INTERACT_FOCUS` | Input-like: click to focus, click away or press Enter to unfocus |
| `WLX_INTERACT_DRAG` | Slider-like: activate on mouse-down, stay active while held |
| `WLX_INTERACT_KEYBOARD` | Space/Enter triggers `clicked` while the widget has the focus ring, or is hot and no ring shows; not with Ctrl, Alt or Super held |
| `WLX_INTERACT_TAKE_FOCUS` | Ask for the keyboard focus. See [Focus from code](#focus-from-code) |
| `WLX_INTERACT_HOLD_LEFT_RIGHT` | Keep Left and Right in a container with `.arrow_nav`. See [Arrow keys](#arrow-keys) |

### Result Fields

`WLX_Interaction` has these fields:

| Field | Meaning |
|-------|---------|
| `id` | Generated interaction ID |
| `hover` | Mouse is currently over the widget |
| `pressed` | Mouse is down on this widget right now |
| `clicked` | Click completed (released while hovering) or keyboard-activated |
| `focused` | Widget has focus (FOCUS mode) |
| `active` | Widget is the active widget (being pressed, dragged, or focused) |
| `just_focused` | Became focused this frame |
| `just_unfocused` | Lost focus this frame |
| `disabled` | Interaction was queried through the disabled gate; active/click/focus results are forced false |
| `by_key` | `clicked` came from Enter or Space, not from the mouse |

### Layers

Every draw command and every interactive widget carries the **layer** that
was active when it was recorded. The base UI lives on layer 0;
`wlx_overlay_begin` raises the layer by one for its subtree (nesting
stacks further, up to `WLX_OVERLAY_MAX_LAYERS`). At frame end the command
buffer replays layer by layer in ascending order, so higher layers draw
over everything below them. A frame that never leaves layer 0 takes a flat
fast path identical to the pre-overlay pipeline.

Each layer also has its own **clip context**. On the base layer every open
scroll panel viewport, `.clip` layout and scissor scope applies; an overlay
starts a fresh context whose only clip is the overlay's own rect, and
`wlx_overlay_end` restores the enclosing one. Drawing (the recorded
scissors and offscreen culling) and hit-testing (`hover`, press candidates,
a nested scroll panel's scissor) all walk the current layer's context
(explicit scissor scopes affect drawing only), so a popup declared inside a
scroll panel is never cut, culled or gated by the panel it floats over, and
a widget cropped by a `.clip` layout cannot be hovered or pressed through
the cropped part. The viewport is per layer as well: inside an overlay,
`WLX_SLOT_FILL` resolves against the innermost scroll panel opened in the
overlay, else the overlay's body, and the scroll-panel getters report only
the overlay's own panels.

### Ownership Arbitration

Input follows the same layering. Each interactive query appends a **hit
candidate** (id, viewport-clipped rect, layer) to a per-frame list. At the
next `wlx_begin`, the previous frame's candidates arbitrate ownership:

- The **topmost candidate under the pointer** — highest layer first, then
  the latest query — becomes the **hover owner**. Exactly one widget
  reports `hover` per frame (one-hot), no matter how many rects overlap.
- **`wlx_label` and `wlx_widget` give way** to every other candidate under the
  pointer on their own layer, whichever came first: nothing in them can be
  operated. With nothing else there, the topmost of them is the owner. So on an
  overlay or in a menu they still stop a click from reaching what is below, but
  one drawn over a button on the same layer does not shield it. Use the button's
  `.disabled`, or put the cover on an overlay.
- A fresh press latches the hover owner as the **press owner** until the
  button releases. Only the press owner can activate, so a widget covered
  by an overlay can never steal a click aimed at the overlay.
- A press owned by anything other than the focused widget releases focus
  at frame begin, before any widget is queried — the same press can then
  activate its real target regardless of declaration order.

Because arbitration uses the previous frame's candidates, ownership for
static geometry resolves with no visible latency, and a widget appearing
for the first time cannot own a press until it has been seen for one
frame. The very first frame of a context has no candidate list and falls
back to query-time capture.

The scroll wheel belongs to the pointer's layer: a scroll panel (or the
editor) consumes wheel input only while it is being built on the same
layer as the pointer's topmost candidate, so an open popup keeps the base
UI still underneath it. Within the layer it goes to what is under the pointer,
whichever widget has the focus: a log can be scrolled while a search field is
typed in.

### Hot / Active / Focus Model

The library tracks three global widget identities:

- **`hot_id`** — the hover owner (reset each frame by arbitration).
- **`active_id`** — the widget currently being pressed, dragged, or
  typing-focused (persists across frames until released).
- **`focus_id`** — the keyboard focus ring (see below); persists until a
  pointer press, Escape with nothing active, or the widget disappears.

Only one widget can be hot and one can be active at a time. While a widget
is active, only it may become hot. A Tab-focused inputbox is both focused
and active (it receives typing); a Tab-focused button is focused only.

### Keyboard Focus Traversal

Tab and Shift-Tab move the keyboard focus through the previous frame's
**Tab stops** — the candidates recorded with `WLX_INTERACT_FOCUS`, or with
`WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD`, minus any flagged
`WLX_INTERACT_TAB_SKIP` (decoration widgets) and minus disabled widgets
(which record no candidate). A widget out of view is a stop if scrolling can show
it: if every scroll panel that hides it follows the focus (`.follow_focus`, on by
default) and no `.clip` layout crops it away. Order is declaration order; both ends wrap;
only the **highest layer that has a Tab stop** participates, so an open
menu or dropdown owns the ring. A held Tab auto-repeats through the ring.

Traversal runs in `wlx_begin`, on the same previous-frame candidate list
as hover and press arbitration, so a newly declared widget joins the ring
one frame later. Tab continues from a mouse-focused field; a field that
loses the ring is released at frame begin and reports `just_unfocused`,
and a `FOCUS`-class widget the ring lands on acquires typing focus on its
own query that frame (`just_focused`), exactly as a click would.

The panels around the new holder scroll to it in the same step, before the frame
is laid out, so the frame of the key already shows it: from the innermost panel
outwards, each as little as needed, with room for the ring. The positions are the
previous frame's. If content came or went since, the widget can still be cut off;
the next frame therefore looks once more, unless a press or the wheel comes first.
After that the focus holds no panel: the wheel, the scrollbar and new content move
the widget as they move any other.

Keyboard activation (`WLX_INTERACT_KEYBOARD`) fires on Space/Enter for one
widget: the one that holds the ring, or the hovered one while no ring shows.
Pressed with Ctrl, Alt or Super they activate nothing: the press is the
application's.
A widget queried with `WLX_INTERACT_FOCUS_HOLD_TAB` (the editor) keeps Tab for itself while
it is typing-focused - Tab inserts, traversal is skipped - and the user
leaves it with Escape, then Tab; the Tab that *enters* such a widget never
also inserts. Traversal is also skipped in a frame that follows one in
which a text widget held a composition: that Tab is the input method's.
The ring is keyboard-modal: any pointer press drops it, so mouse-driven
sessions do not see the focus ring, unless the application itself focuses a
widget that shows its focus with the ring (next section).

### Arrow keys

A container with `.arrow_nav` (a layout, a grid, a scroll panel, a titled panel, an
overlay) makes everything inside it one **group**, in which the arrows move the ring
from Tab stop to Tab stop. [Moving with the arrow keys](WIDGETS.md#moving-with-the-arrow-keys)
has the rules an application sees. In the model:

- The step runs in `wlx_begin`, beside Tab's, over the same previous-frame
  candidates. The scroll panels around the target scroll to it as they do for Tab.
- A group belongs to one layer. The ring moves on the highest layer that has a Tab
  stop, so an overlay with buttons keeps the arrows from what it covers.
- Two widgets are in the same row if more than half of the lower one's height lies
  beside the other. The nearest row is the one whose near edge comes first.
- An arrow that moved or showed the ring is taken out of the frame's input before the
  first widget is queried. The widget it lands on does not react to it.

### Focus from code

A widget queried with `WLX_INTERACT_TAKE_FOCUS` asks for the keyboard focus; the
built-in widgets do so through their `.take_focus` option. Any widget that can
hold the focus can ask; the latest one to ask gets it.
[Focusing a widget from code](WIDGETS.md#focusing-a-widget-from-code) shows how
an application uses it.

**The focus moves at the start of the next frame**, in `wlx_begin`, where Tab
moves it. The frame that asks still belongs to whatever has the focus then. The
key that made the application ask is therefore never read by the new widget: a
field opened with "/" is empty, and Escape can hand the focus back to an editor
without taking it away again. The old field reports `just_unfocused` and the new
one `just_focused` in the same frame.

**A flag left on asks once.** It asks again after it was off, or after the widget
was disabled or not drawn, for a frame. A flag that is always on thus means
"focus this when it appears".

**The user comes first:**

- A press of the left button in the frame where the focus would move decides the
  focus by itself, and the request is dropped. The right button never touches the
  focus.
- A press that is held on a widget (a slider, a text selection, a button going
  down) finishes first. The focus moves in the frame after the release. A widget
  that is disabled or not drawn meanwhile loses its request.
- Keys pressed in the frame where the focus moves go to the new widget. A Tab is
  dropped instead.

A field gets its caret and no ring, as with a click, unless the ring is showing,
or was when the field asked: then the ring moves along. A button, checkbox, slider or stepper always gets
the ring, since it has no other focus. A widget that is scrolled out of view gets the focus
too, and its panels scroll to it as they do for Tab; if it has the focus already,
they show it again. A widget that a `.clip` layout crops away, one in a panel with
`.follow_focus = false`, and one covered by an open overlay get the focus as well.
Tab skips those; here the application chose the widget, and showing it is its part.

If the widget is missing or disabled in the very frame where the focus moves,
nobody has the focus afterwards.

A dropdown and a menu move the ring in the same way: in as a key opens them, and back
to what opened them as they close. Such a move gives way to any widget that asks for
the focus in the same frame, before or after the popup's call.

### The focus ring

At `wlx_end`, while `focus_id` is non-zero, the core draws one accent
outline around the focused widget's recorded rect, on top of every layer
(`WLX_FOCUS_RING_THICKNESS` / `WLX_FOCUS_RING_GAP`; `theme->accent`).
Query the ring with `wlx_focused_id()`.

---

## 10. IDs & Persistent State

### How IDs Work

Every widget gets a unique ID derived from:

1. **Call-site** — `__FILE__` and `__LINE__` of the macro expansion.
2. **ID stack** — values pushed via `wlx_push_id()`.

Both interaction IDs and persistent state IDs use the same formula:
`mix(hash(file, line) ^ id_stack_hash)`, a full-avalanche mix of
the call site and the ID stack. This means two calls to `wlx_button()` on
different source lines automatically get different IDs with no user effort.

### Loop Disambiguation with `wlx_push_id`

When widgets are created in a loop, every iteration hits the same source line.
Use `wlx_push_id` / `wlx_pop_id` to differentiate them:

```c
for (int i = 0; i < count; i++) {
    wlx_push_id(ctx, i);
        if (wlx_button(ctx, names[i]))
            printf("clicked %d\n", i);
    wlx_pop_id(ctx);
}
```

Without the push/pop, all buttons would share the same interaction ID and
behave incorrectly.

### Persistent State

Some widgets need state that survives across frames (e.g. scroll offset, cursor
position). Use `wlx_get_state()`:

```c
typedef struct { float scroll_y; } MyState;
WLX_State handle = wlx_get_state(ctx, MyState);
MyState *state = (MyState *)handle.data;
// state->scroll_y persists across frames
```

Persistent state IDs use the same `mix(hash(file, line) ^ id_stack_hash)` formula
as interaction IDs, so they are stable across frames. Use `wlx_push_id` when
the same state call is reached multiple times.

The block is valid through the frame that returned it. It survives while
its id is requested at least once every `WLX_STATE_MIN_AGE` frames. Once the
context holds more than `WLX_STATE_EVICT_THRESHOLD` entries, state left
unrequested longer may be reclaimed, and it comes back zeroed on its next
request. State must therefore not own resources such as heap pointers or
handles. The full rule is at
[`WLX_State`](API_REFERENCE.md#wlx_state).

Built-in paths that use persistent state:
- `WLX_SIZE_CONTENT` measurement in layouts, grids and panels;
- `wlx_inputbox` (caret, selection and scroll);
- `wlx_scroll_panel` (scroll offset and drag state);
- `wlx_dropdown` (whether the list is open);
- `wlx_tooltip_for` (how long the pointer has hovered);
- `wlx_menu_begin`, `wlx_menu_button_begin` and `wlx_submenu_begin` (last
  frame's item count, and whether the menu was open);
- `wlx_editor` (caret, selection, scroll, and the wrapped-mode anchors).

### Explicit String IDs

Every widget opt struct has an optional `.id` field (a `const char *`,
default `NULL`). When set, the string is hashed and pushed onto the ID stack
for the duration of that widget call, giving it a unique, stable identity
regardless of call-site:

```c
for (int i = 0; i < count; i++) {
    if (wlx_button(ctx, names[i], .id = names[i]))
        printf("clicked %s\n", names[i]);
}
```

This is equivalent to wrapping the call in `wlx_push_id` / `wlx_pop_id` with
`wlx_hash_string(names[i])`, but more concise. The string is hashed with
`wlx_hash_string()` (FNV-1a 64) and the resulting value is pushed/popped
automatically inside the widget implementation.

Layouts, grids, panels, and splits also accept `.id`; for those container APIs,
the string scopes the descendants inside the layout body.

**When to use `.id`:**
- Widgets created in loops where each iteration has a meaningful string key.
- Dynamic widget lists whose order may change between frames.
- Any situation where `wlx_push_id` would be needed for a single widget.

**When `wlx_push_id` is still preferable:**
- Wrapping multiple related widgets that share a group identity.
- Using integer keys (loop indices) rather than string keys.

---

## 11. Theming

### Theme Struct

A `WLX_Theme` provides default colors, fonts, and widget-specific
overrides for the entire UI. Set it on the context:

```c
ctx.theme = &wlx_theme_dark;     // built-in dark theme (default)
ctx.theme = &wlx_theme_light;    // built-in light theme
ctx.theme = &wlx_theme_glass;    // built-in translucent theme
```

Or create a custom theme:

```c
WLX_Theme my_theme = wlx_theme_dark;              // start from a preset
my_theme.background = WLX_RGBA(30, 30, 50, 255);
my_theme.accent     = WLX_RGBA(0, 200, 100, 255);
my_theme.font_size  = 18;
ctx.theme = &my_theme;
```

### Theme Fields

| Field | Description |
|-------|-------------|
| `background` | Window/panel clear color |
| `foreground` | Default text color |
| `surface` | Widget background color |
| `border` | Default border color |
| `border_width` | Default border width (0 = no border) |
| `accent` | Active/focused accent color |
| `font` | Default font handle |
| `font_size` | Default font size |
| `padding` | Default content padding when widgets opt in with `WLX_PADDING_USE_THEME` |
| `roundness` | Corner radius |
| `rounded_segments` | Segment count for rounded drawing |
| `min_rounded_segments` | Minimum segment floor for fully-round widgets |
| `hover_brightness` | Brightness shift on hover |
| `disabled_brightness` | Brightness shift when disabled (`WLX_UNSET` = no shift) |
| `opacity` | Global opacity multiplier |
| `disabled_opacity` | Alpha multiplier when disabled (`< 0` = unset) |

Widget-specific overrides exist for `input` (border focus, cursor color),
`slider` (track, thumb, label), `checkbox` (check, border), `toggle` (track colors, thumb),
`radio` (ring, fill, label), `progress` (track, fill), and `scrollbar` (bar color, width).

### Theme vs. Per-Widget Overrides

Theme values are used as defaults. Any field set in a widget's option struct
takes priority. A zero/sentinel value (e.g. `{0,0,0,0}` for colors, `0` for
font size) means "use theme default."

```c
// Uses theme colors everywhere
wlx_button(ctx, "Default");

// Override just the background — text color still from theme
wlx_button(ctx, "Custom BG", .back_color = WLX_RGBA(200, 0, 0, 255));
```

---

## 12. Backend Contract

`wollix.h` does not render anything itself. It calls function pointers stored
in `WLX_Backend` to do drawing and frame-time queries. Backend adapters
(`wollix_raylib.h`, `wollix_sdl3.h`, `wollix_wasm.h`) populate these pointers
for specific graphics environments and provide input handlers separately.

### The WLX_Backend table

The table holds a contract version, a `user` pointer and 24 callbacks.
[`WLX_Backend`](API_REFERENCE.md#wlx_backend) in the API reference lists
every signature and what each callback does. This section covers how the
core uses the table.

- **Version and `user`.** `contract_version` must equal
  `WLX_BACKEND_CONTRACT_VERSION`, which is 3. Every callback takes a
  trailing `void *user`, which is the table's own `user`
  member.
  The core passes it on every call and never reads it, so an adapter can
  reach per-instance state without file-scope globals.
- **Required callbacks.** The table lists them first. A table is ready
  (`wlx_backend_is_ready`) when all eleven are set: the four rectangle
  callbacks, `draw_line`, the text pair `draw_text` and `measure_text`,
  `draw_texture`, `begin_scissor`, `end_scissor` and `get_frame_time`.
  The text pair takes byte spans `(text, len)` that are not
  NUL-terminated at `len`.
- **Optional callbacks.** Every other callback may be `NULL`, and each
  has a fallback:
  - `draw_circle` and `draw_ring` go through the rounded-rectangle
    callbacks;
  - `measure_text_advances` goes through per-unit prefix measures;
  - the shadow, glow and gradient are drawn in layers in software;
  - a missing clipboard makes copy and paste safe no-ops;
  - the core simply does not call a missing cursor, scale or anchor
    callback (below).
- **What `wlx_begin` checks.** A missing required callback is reported
  as `WLX_ERR_BACKEND` (see
  [Error Reporting](API_REFERENCE.md#error-reporting)), and then the
  program stops: there is no frame without a table. A table with any
  other contract version stops the program in every build, release
  included, before any callback runs. Calling a table of the wrong shape
  through these signatures is memory-unsafe.
- **A version 2 table** migrates by renaming `draw_text_slice` /
  `measure_text_slice` to `draw_text` / `measure_text` (a table with only
  the NUL-terminated pair wraps it, copying each span into a
  NUL-terminated buffer first) and setting `contract_version`. A v0.8
  table (no `user`, no version) also appends `void *user` to every
  callback.

Draw and measure must agree for the same text and style on each backend,
and native whole-run text rendering must keep working. The public text
model does not support embedded NUL bytes: text is cut at the first one
before it reaches the backend.

### Cursor, scale and composition anchor

Most callbacks draw or measure. Three carry a value instead:

- **`set_cursor`** is pushed. `wlx_begin` resolves the cursor shape from
  the previous frame's topmost interaction candidate under the pointer.
  While a press is held, the active widget's shape wins. The shape is
  cached on the context, and the backend is called only when it changes.
  Text-editing surfaces (the inputbox, the textarea and the editor's text
  region) ask for the I-beam. Everything else gets the arrow.
- **`get_content_scale`** is read once per frame by `wlx_begin`. It
  returns the device pixels per unit. The core uses it to snap slot
  boundaries to the device grid ([Units and the device grid](#units-and-the-device-grid))
  and to answer `wlx_content_scale`. Without the callback the scale is
  1.0.
- **`set_text_input_area`** is pushed by `wlx_end`. It carries the caret
  line of the focused editable text widget, where the platform's input
  method anchors its candidate window. It is called only when the line
  changed, and once more, as inactive, when focus leaves.

### Writing a New Backend

1. Set `.contract_version = WLX_BACKEND_CONTRACT_VERSION` and give every
    callback a trailing `void *user` parameter. Point `.user` at any
    per-instance state your callbacks need, or leave it `NULL`.
2. Implement the nine required callbacks and one form of each text
    direction (the slice forms are preferred), wrapping your graphics API.
    You can also implement `draw_circle`, `draw_ring` and
    `measure_text_advances` for native shape quality and batched text
    measurement, `clipboard_get` and `clipboard_set` for copy and paste,
    `set_cursor` for I-beam feedback over text, `get_content_scale` for
    high-density displays, and `set_text_input_area` for input-method
    composition.
3. Write an init function that populates `ctx->backend`.
4. Write an input handler that reads platform input into `ctx->input`.

See `wollix_raylib.h`, `wollix_sdl3.h`, or `wollix_wasm.h` for reference
implementations.

### Input State

The input handler fills `ctx->input`, a
[`WLX_Input_State`](API_REFERENCE.md#wlx_input_state), once per frame. The
API reference lists its fields: the pointer and its three buttons, both
wheel axes, the key and modifier states, and two text channels. The text
channels work differently. `text_input` is a stream: the handler appends
each piece of text committed this frame, and the core drains it once.
`preedit` is state: the whole composition string the platform's input
method is showing, replaced on each update and empty when no composition
is in flight. Both hold `WLX_INPUT_TEXT_BYTES` / `WLX_INPUT_PREEDIT_BYTES`
(128) bytes and only whole UTF-8 sequences.

Backends must not quantize, debounce, or clamp wheel values. The core owns
scroll speed and consumption (for each axis, the innermost scrollable
wins). A host that writes the struct by byte offset (the WASM host) relies
on fields only ever being added at the end; `wollix_wasm.h` static-asserts
the layout, so a mismatch fails the build. The SDL3 adapter and the web
host populate every field. The Raylib adapter populates every field except
the composition fields: Raylib reports no composition, so `preedit` stays
empty. The web host delivers touch as a pointer, and captures the pointer
on press, so a drag released outside the canvas still ends.

---

## 13. Deferred Drawing

By default, wollix **defers** all draw calls. Every `wlx_draw_*` helper
records a command into a per-frame buffer instead of dispatching to the
backend immediately. When `wlx_end` is called, the library replays the
entire buffer, applying accumulated translation offsets so that widgets
inside `WLX_SIZE_CONTENT` slots appear at their resolved positions from
the very first frame.

### Why deferred?

`WLX_SIZE_CONTENT` slots are measured by the children they contain. In a
single-pass model, children draw at *provisional* positions before the
parent slot is finalized. Deferral lets `wlx_layout_end` compute the
delta between provisional and resolved positions and write it into a
range table. The replay pass in `wlx_end` then shifts every command by
the correct offset.

### Demo ordering

Because `wlx_end` dispatches the draw commands, it must be called
**before** the backend presents the frame:

```c
wlx_end(&ctx);      // replay draws
EndDrawing();        // present (Raylib example)
```
